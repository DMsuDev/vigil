// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#include "vigil/logging/log_system.h"
#include "vigil/core/smart_pointers.h"

#include "logging/detail/logger_impl.h"
#include "logging/detail/spd_convert.h"
#include "logging/detail/hooks_registry.h"
#include "logging/detail/hook_scope.h"
#include "logging/detail/lazy_file_sink.h"
#include "logging/detail/callback_sink.h"
#include "logging/detail/level_change.h"

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/async.h>

#include <atomic>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <unordered_map>
#include <mutex>
#include <stdexcept>

namespace vigil {

//==============================================================================
// Registry state
//==============================================================================

namespace {

// Protects the logger registry (main logger, named loggers, sinks and hooks)
// and synchronizes registry operations with initialization and shutdown.
//
// Recursive mutex is intentionally used because the engine crash handler may
// re-enter the logging subsystem on the same thread while a previous logging
// operation is still holding this lock.
std::recursive_mutex g_Mutex;

// Makes "read old level + set new level" atomic. It is separate from g_Mutex
// because OnMessage runs inside the sink lock and may change levels, so that
// path cannot take the registry lock. Lock order: g_Mutex, then g_LevelMutex.
// Never acquire the registry or sink locks while holding it.
std::mutex g_LevelMutex;

// Atomic initialization state allows lock-free status queries. Access to the
// logger registry itself must still be protected by g_Mutex.
std::atomic<bool> g_Initialized{false};

bool g_Async = false;

// spdlog only ever has one shared thread pool; it is created lazily the
// first time any logger (main or named) actually resolves to asynchronous.
bool g_AsyncPoolReady = false;

FileCreationMode g_FileCreation = FileCreationMode::Immediate;

detail::HooksRegistry g_Hooks;

Shared<Logger> g_MainLogger;
std::unordered_map<std::string, Shared<Logger>> g_NamedLoggers;

// The file sink created during Init() is kept alive here so that named loggers
// can share it (i.e. all output goes to the same log file by default).
spdlog::sink_ptr g_SharedFileSink;
spdlog::sink_ptr g_ConsoleSink;

// Directory configured at Init() time. Named loggers inherit this when their
// own LogDir is empty.
std::string g_GlobalLogDir;

/// @brief Lazily creates spdlog's shared background thread pool, if not already done.
void EnsureAsyncThreadPool(uint32_t queueSize)
{
    if (g_AsyncPoolReady)
        return;
    spdlog::init_thread_pool(queueSize, 1);
    g_AsyncPoolReady = true;
}

/// @brief Checks initialization state without acquiring the registry mutex.
/// @param function Name of the calling function, used in the error message.
void EnsureInitialized(const char* function)
{
    if (!LogSystem::IsInitialized())
        throw std::logic_error(
            std::string("[Vigil] LogSystem::") + function + "() called before Init().");
}

LogLevel UpdateLevel(detail::LoggerImpl& impl, LogLevel level)
{
    std::scoped_lock lock(g_LevelMutex);
    const LogLevel oldLevel = impl.GetLevel();
    impl.SetLevel(level);
    return oldLevel;
}

} // namespace

namespace detail {

void WarnUninitializedOnce() noexcept
{
    static std::atomic<bool> warned{false};

    if (!warned.exchange(true, std::memory_order_relaxed))
    {
        std::fputs("[vigil] warning: logging used while LogSystem is not initialized "
                   "(Init() not called, failed, or Shutdown() already ran); "
                   "messages are dropped.\n", stderr);
    }

#if defined(VIGIL_ENABLE_ASSERTS)
    VIGIL_ASSERT_MSG(false, "Vigil logging API called before Init().");
#endif
}

void ChangeLevel(LoggerImpl& impl, LogLevel level)
{
    // Inside OnMessage the sink lock is held, and g_Mutex must not be taken
    // here (lock-order inversion). Apply silently.
    if (g_InMessageCallback)
    {
        UpdateLevel(impl, level);
        return;
    }

    LevelChangeCallback callback;
    LogLevel            oldLevel;
    std::string         loggerName;
    {
        // Copy the name while locked: the view points into spdlog's storage.
        std::scoped_lock lock(g_Mutex);
        loggerName = std::string{impl.Name()};
        oldLevel   = UpdateLevel(impl, level);
        callback   = g_Hooks.Hooks.OnLevelChange; // null after Shutdown()
    }

    // Fire outside the lock so the callback can call back into LogSystem.
    detail::FireHook<detail::LevelChangeHook>(
        callback, LevelChangeEvent{ loggerName, oldLevel, level });
}

} // namespace vigil::detail

//==============================================================================
// Path helpers
//==============================================================================

namespace {

/// @brief Appends ".log" to @p stem unless it already ends with that extension.
std::string MakeLogFileName(std::string_view stem)
{
    constexpr std::string_view kExt = ".log";
    if (stem.size() >= kExt.size() &&
        stem.substr(stem.size() - kExt.size()) == kExt)
        return std::string{stem};
    return std::string{stem} + std::string{kExt};
}

// Resolves the final log file path from a directory, an explicit file name,
// and a fallback logger name.
//
// If logFile is empty, the file name is derived as MakeLogFileName(name).
// If logDir is non-empty, it is prepended and created if it does not exist.
//
//   ("",     ""          ) -> "Name.log"
//   ("logs", ""          ) -> "logs/Name.log"
//   ("",     "custom.log") -> "custom.log"
//   ("logs", "custom.log") -> "logs/custom.log"
std::filesystem::path ResolveLogPath(
    const std::string& logDir,
    const std::string& logFile,
    const std::string& name)
{
    std::filesystem::path file =
        logFile.empty() ? MakeLogFileName(name) : logFile;

    if (logDir.empty())
        return file;

    return std::filesystem::path(logDir) / file;
}

} // namespace

//==============================================================================
// Sink factories
//==============================================================================

namespace {

/// @brief Creates a console sink filtering at @p level.
Shared<spdlog::sinks::stdout_color_sink_mt> MakeConsoleSink(LogLevel level)
{
    auto sink = CreateShared<spdlog::sinks::stdout_color_sink_mt>();
    sink->set_level(detail::ToSpdLevel(level));
    sink->set_pattern("%^[%T] [%n] %v%$");
    return sink;
}

/// @brief Creates a file sink (rotating or truncating) for @p filePath, filtering at @p level.
///
/// The underlying file is not created until the first message that passes
/// @p level is actually logged, avoiding empty `.log` files.
spdlog::sink_ptr MakeFileSink(
    const std::filesystem::path& filePath,
    FileOpenMode                 fileMode,
    FileCreationMode             creation,
    LogLevel                     level)
{
    auto factory = [filePath, fileMode]() -> spdlog::sink_ptr
    {
        try
        {
            if (fileMode == FileOpenMode::Truncate)
            {
                return CreateShared<spdlog::sinks::basic_file_sink_st>(
                    filePath.string(), /*truncate=*/true);
            }

            // 10 MiB per file, keep up to 5 rotating files.
            return CreateShared<spdlog::sinks::rotating_file_sink_st>(
                filePath.string(), 1024 * 1024 * 10, 5);
        }
        catch (const std::exception& ex)
        {
            std::fprintf(stderr,
                "[Vigil] Cannot open log file '%s': %s. File logging is disabled.\n",
                filePath.string().c_str(), ex.what());
            throw;
        }
    };

    if (creation == FileCreationMode::Lazy)
    {
        // The pattern is set on the wrapper so the real sink inherits it
        // through the formatter clone in try_init_().
        auto sink = CreateShared<detail::LazyFileSink_mt>(std::move(factory));
        sink->set_pattern("[%T] [%l] %n: %v");
        sink->set_level(detail::ToSpdLevel(level));
        return sink;
    }

    try
    {
        auto sink = factory();
        sink->set_pattern("[%T] [%l] %n: %v");
        sink->set_level(detail::ToSpdLevel(level));
        return sink;
    }
    catch (...)
    {
        // Already reported by the factory. Returning nullptr keeps the
        // console and the rest of the system working.
        return nullptr;
    }
}

/// @brief Builds an spdlog logger (sync or async) from the provided sinks.
Shared<spdlog::logger> MakeSpdLogger(
    std::string_view              name,
    std::vector<spdlog::sink_ptr> sinks,
    bool                          async)
{
    Shared<spdlog::logger> logger;

    if (async)
    {
        logger = CreateShared<spdlog::async_logger>(
            std::string{name},
            sinks.begin(), sinks.end(),
            spdlog::thread_pool(),
            spdlog::async_overflow_policy::overrun_oldest);
    }
    else
    {
        logger = CreateShared<spdlog::logger>(
            std::string{name},
            sinks.begin(), sinks.end());
    }

    logger->set_level(spdlog::level::trace);
    logger->flush_on(spdlog::level::warn);
    spdlog::register_logger(logger);

    return logger;
}

/// @brief Creates a LoggerImpl backed by @p consoleSink and optionally @p fileSink.
Shared<detail::LoggerImpl> CreateLoggerImpl(
    std::string_view name,
    spdlog::sink_ptr consoleSink,
    spdlog::sink_ptr fileSink,
    bool             async)
{
    std::vector<spdlog::sink_ptr> sinks;
    sinks.reserve(fileSink ? 2 : 1);
    sinks.push_back(consoleSink);
    if (fileSink)
        sinks.push_back(fileSink);

    auto spdLogger = MakeSpdLogger(name, std::move(sinks), async);

    return CreateShared<detail::LoggerImpl>(
        std::move(spdLogger),
        std::move(consoleSink),
        std::move(fileSink));
}

} // namespace

//==============================================================================
// Miscellaneous helpers
//==============================================================================

namespace {

/// @brief Retrieves all spdlog logger handles across main and named loggers.
auto AllSpdLoggers()
{
    std::vector<Shared<spdlog::logger>> loggers;
    loggers.reserve(1 + g_NamedLoggers.size());

    if (g_MainLogger)
        loggers.push_back(g_MainLogger->Impl().SpdLogger());

    for (auto& [_, handle] : g_NamedLoggers)
        if (handle)
            loggers.push_back(handle->Impl().SpdLogger());

    return loggers;
}

} // namespace

//==============================================================================
// Init / Shutdown
//==============================================================================

void LogSystem::Init(const LogSystemConfig& config)
{
    std::scoped_lock lock(g_Mutex);

    if (IsInitialized()) return;

    try
    {
        g_Async = config.Async;
        if (g_Async)
            EnsureAsyncThreadPool(config.AsyncQueueSize);

        const LogLevel consoleLevel = config.ConsoleLevel.value_or(
        #if defined(VIGIL_BUILD_DEBUG)
            LogLevel::Trace
        #else
            LogLevel::Info
        #endif
        );

        g_ConsoleSink = MakeConsoleSink(consoleLevel);

        // Store the global log directory so named loggers can inherit it.
        g_GlobalLogDir = config.LogDir;

        g_FileCreation     = config.FileCreation;
        const auto logPath = ResolveLogPath(config.LogDir, config.LogFile, config.Name);
        g_SharedFileSink   = MakeFileSink(logPath, FileOpenMode::Append,
                                        g_FileCreation, LogLevel::Trace);

        auto impl    = CreateLoggerImpl(config.Name, g_ConsoleSink, g_SharedFileSink, g_Async);
        g_MainLogger = CreateShared<Logger>(impl);
        spdlog::set_default_logger(impl->SpdLogger());

        if (g_Async)
            spdlog::flush_every(std::chrono::seconds(1));

        g_Initialized.store(true, std::memory_order_release);
    }
    catch (const std::exception& ex)
    {
        std::fprintf(stderr, "[Vigil] Log init failed: %s\n", ex.what());

        g_MainLogger.reset();
        g_ConsoleSink.reset();
        g_SharedFileSink.reset();
        g_GlobalLogDir.clear();
        g_Async          = false;
        g_AsyncPoolReady = false;
    }
}

void LogSystem::Shutdown()
{
    LifecycleCallback shutdownCb;
    {
        std::scoped_lock lock(g_Mutex);
        if (!IsInitialized()) return;
        shutdownCb = g_Hooks.Hooks.OnShutdown;
    }

    if (shutdownCb)
    {
        detail::HookScope<detail::ShutdownHook> scope;
        if (!scope) return;   // Nested shutdown: the outer Shutdown will handle teardown
        shutdownCb();
    }

    {
        std::scoped_lock lock(g_Mutex);
        if (!IsInitialized()) return; // guard against concurrent Shutdown()

        spdlog::shutdown();
        g_MainLogger.reset();
        g_NamedLoggers.clear();
        g_ConsoleSink.reset();
        g_SharedFileSink.reset();
        g_GlobalLogDir.clear();
        g_Hooks = {};
        g_Initialized.store(false, std::memory_order_release);
        g_Async = false;
        g_AsyncPoolReady = false;
        g_FileCreation = FileCreationMode::Immediate;
    }
}

//==============================================================================
// Hook registration
//==============================================================================

void LogSystem::SetHooks(LogHooks hooks)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    g_Hooks.Hooks = std::move(hooks);
    g_Hooks.UpdateMessageSink(AllSpdLoggers());
}

void LogSystem::ClearHooks()
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    g_Hooks.Clear(AllSpdLoggers());
}

void LogSystem::SetOnMessage(LogMessageCallback callback)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    g_Hooks.Hooks.OnMessage = std::move(callback);
    g_Hooks.UpdateMessageSink(AllSpdLoggers());
}

void LogSystem::SetOnLevelChange(LevelChangeCallback callback)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    g_Hooks.Hooks.OnLevelChange = std::move(callback);
}

void LogSystem::SetOnFlush(FlushCallback callback)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    g_Hooks.Hooks.OnFlush = std::move(callback);
}

void LogSystem::SetOnShutdown(LifecycleCallback callback)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    g_Hooks.Hooks.OnShutdown = std::move(callback);
}

//==============================================================================
// Logger lifecycle management
//==============================================================================

Logger& LogSystem::Create(std::string_view name)
{
    std::scoped_lock lock(g_Mutex);
    EnsureInitialized("Create");

    std::string key{name};
    if (auto it = g_NamedLoggers.find(key); it != g_NamedLoggers.end())
        return *it->second;

    auto impl = CreateLoggerImpl(key, g_ConsoleSink, g_SharedFileSink, g_Async);
    g_Hooks.AttachSinkTo(impl->SpdLogger());

    auto handle      = CreateShared<Logger>(impl);
    auto [it, _]     = g_NamedLoggers.emplace(std::move(key), std::move(handle));
    return *it->second;
}

Logger& LogSystem::Create(const LogConfig& config)
{
    std::scoped_lock lock(g_Mutex);
    EnsureInitialized("Create");

    std::string key{config.Name};
    if (auto it = g_NamedLoggers.find(key); it != g_NamedLoggers.end())
        return *it->second;

    // Named loggers inherit the global log directory when their own is empty.
    const std::string& effectiveDir =
        config.LogDir.empty() ? g_GlobalLogDir : config.LogDir;

    // Give this logger its own file sink when it needs a distinct path or file-level
    // threshold; otherwise share the main sink (whose level was fixed at Init()).
    spdlog::sink_ptr fileSink = g_SharedFileSink;
    if (!config.LogFile.empty() || !effectiveDir.empty() || config.FileLevel.has_value() || config.FileCreation.has_value())
    {
        const auto logPath = ResolveLogPath(effectiveDir, config.LogFile, config.Name);
        const LogLevel fileLevel = config.FileLevel.value_or(LogLevel::Trace);
        const FileCreationMode creation = config.FileCreation.value_or(g_FileCreation);
        fileSink = MakeFileSink(logPath, config.FileMode, creation, fileLevel);
    }

    // Falls back to the global async setting when the logger doesn't override it.
    const bool effectiveAsync = config.Async.value_or(g_Async);
    if (effectiveAsync)
        EnsureAsyncThreadPool(config.AsyncQueueSize.value_or(8192));

    auto impl    = CreateLoggerImpl(key, g_ConsoleSink, fileSink, effectiveAsync);
    g_Hooks.AttachSinkTo(impl->SpdLogger());

    auto handle  = CreateShared<Logger>(impl);
    auto [it, _] = g_NamedLoggers.emplace(std::move(key), std::move(handle));
    return *it->second;
}

void LogSystem::Remove(std::string_view name)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    auto it = g_NamedLoggers.find(std::string{name});
    if (it == g_NamedLoggers.end()) return;

    spdlog::drop(std::string{name});
    g_NamedLoggers.erase(it);
}

void LogSystem::SetMain(std::string_view name)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    auto it = g_NamedLoggers.find(std::string{name});
    if (it == g_NamedLoggers.end()) return;

    // Unregister the old main so its name can be reused.
    if (g_MainLogger)
        spdlog::drop(std::string{g_MainLogger->GetName()});

    g_MainLogger = std::move(it->second);
    g_NamedLoggers.erase(it);
    spdlog::set_default_logger(g_MainLogger->Impl().SpdLogger());
}

//==============================================================================
// Global logger accessors
//==============================================================================

bool LogSystem::IsInitialized() noexcept
{
    return g_Initialized.load(std::memory_order_acquire);
}

Logger& LogSystem::Main()
{
    std::scoped_lock lock(g_Mutex);
    EnsureInitialized("Main");
    return *g_MainLogger;
}

Logger& LogSystem::Get(std::string_view name)
{
    std::scoped_lock lock(g_Mutex);
    EnsureInitialized("Get");

    auto it = g_NamedLoggers.find(std::string{name});
    if (it != g_NamedLoggers.end())
        return *it->second;

    throw std::runtime_error("[Vigil] Logger not found: " + std::string{name});
}

Logger* LogSystem::Find(std::string_view name)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return nullptr;

    auto it = g_NamedLoggers.find(std::string{name});
    return it != g_NamedLoggers.end() ? it->second.get() : nullptr;
}

//==============================================================================
// Global log level control
//==============================================================================

void LogSystem::SetGlobalLevel(LogLevel level)
{
    LevelChangeCallback cb;
    LogLevel old;
    {
        std::scoped_lock lock(g_Mutex);
        if (!IsInitialized()) return;

        old = UpdateLevel(g_MainLogger->Impl(), level);
        for (auto& [_, handle] : g_NamedLoggers)
            UpdateLevel(handle->Impl(), level);

        cb = g_Hooks.Hooks.OnLevelChange;
    }

    detail::FireHook<detail::LevelChangeHook>(cb, LevelChangeEvent{ {}, old, level });
}

void LogSystem::SetGlobalFileLevel(LogLevel level)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    const auto spdLevel = detail::ToSpdLevel(level);

    if (g_SharedFileSink)
        g_SharedFileSink->set_level(spdLevel);

    for (auto& [_, handle] : g_NamedLoggers)
    {
        auto sink = handle->Impl().FileSink();
        if (sink && sink != g_SharedFileSink)
            sink->set_level(spdLevel);
    }
}

void LogSystem::SetConsoleLevel(LogLevel level)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    g_ConsoleSink->set_level(detail::ToSpdLevel(level));
}

void LogSystem::SetLevel(std::string_view name, LogLevel level)
{
    LevelChangeCallback cb;
    LogLevel old;

    // Copy before releasing the lock, as `name` is only valid for this call,
    // while the event may be consumed after the lock is released.
    std::string loggerName;
    {
        std::scoped_lock lock(g_Mutex);
        if (!IsInitialized()) return;

        auto it = g_NamedLoggers.find(std::string{name});
        if (it == g_NamedLoggers.end()) return;

        old = UpdateLevel(it->second->Impl(), level);
        loggerName = it->first;
        cb = g_Hooks.Hooks.OnLevelChange;
    }

    detail::FireHook<detail::LevelChangeHook>(cb, LevelChangeEvent{ loggerName, old, level });
}

//==============================================================================
// Flush control
//==============================================================================

void LogSystem::FlushAll()
{
    std::vector<std::string> flushedNames;
    FlushCallback cb;
    {
        std::scoped_lock lock(g_Mutex);
        if (!IsInitialized()) return;

        g_MainLogger->Flush();
        flushedNames.emplace_back(g_MainLogger->GetName());

        for (auto& [name, logger] : g_NamedLoggers)
        {
            logger->Flush();
            flushedNames.emplace_back(name);
        }

        cb = g_Hooks.Hooks.OnFlush;
    }

    if (cb)
        for (const auto& name : flushedNames)
            detail::FireHook<detail::FlushHook>(cb, FlushEvent{ name });
}

void LogSystem::Flush(std::string_view name)
{
    FlushCallback cb;
    std::string loggerName;
    {
        std::scoped_lock lock(g_Mutex);
        if (!IsInitialized()) return;

        auto it = g_NamedLoggers.find(std::string{name});
        if (it == g_NamedLoggers.end()) return;

        it->second->Flush();
        loggerName = it->first; // copy before lock release: string_view may dangle
        cb = g_Hooks.Hooks.OnFlush;
    }

    if (cb) detail::FireHook<detail::FlushHook>(cb, FlushEvent{ loggerName });
}

} // namespace vigil
