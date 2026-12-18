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
#include "logging/detail/async_drain.h"
#include "logging/detail/log_limiters.h"

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/async.h>

#include <atomic>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <functional>
#include <string_view>
#include <unordered_map>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace vigil {

//==============================================================================
// Registry state
//==============================================================================

namespace {

// Protects the logger registry (main logger, named loggers, sinks and hooks)
// and synchronizes registry operations with initialization and shutdown.
//
// Recursive on purpose: replacing or clearing hooks destroys user callbacks while
// this lock is held, and a captured object may call LogSystem from its destructor
// (HooksTest.ACallbackDestructorMayCallLogSystem). On Emscripten the crash report
// also runs on the crashing thread and calls FlushAll().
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
uint32_t g_AsyncQueueSize = 8192;

// spdlog uses a single shared thread pool, created lazily when needed.
// Atomic: DrainAsyncLogging() reads it from the crash watchdog without g_Mutex.
std::atomic<bool> g_AsyncPoolReady{false};

// The pool's single worker. DrainAsyncLogging() must not run on it: draining
// joins the worker, so it would wait for itself.
std::atomic<std::thread::id> g_AsyncWorkerId{};

detail::HooksRegistry g_Hooks;

// Written only while holding g_Mutex, then g_MainMutex. AcquireMain() reads it under
// g_MainMutex alone, so logging through the main logger never waits on g_Mutex.
Shared<Logger> g_MainLogger;
std::mutex     g_MainMutex;

/// @brief Replaces the main logger. The caller holds g_Mutex.
void PublishMain(Shared<Logger> logger)
{
    {
        std::scoped_lock lock(g_MainMutex);
        g_MainLogger.swap(logger);
    }
    // `logger` now holds the previous main, released outside the lock. Threads
    // that took a snapshot with AcquireMain() keep it alive until they finish.
}

#if defined(__cpp_lib_generic_unordered_lookup) && __cpp_lib_generic_unordered_lookup >= 201811L
// C++20: find() takes the string_view directly, without building a std::string.
struct StringHash
{
    using is_transparent = void;
    std::size_t operator()(std::string_view text) const noexcept
    {
        return std::hash<std::string_view>{}(text);
    }
};
using NamedLoggerMap = std::unordered_map<std::string, Shared<Logger>, StringHash, std::equal_to<>>;
#else
using NamedLoggerMap = std::unordered_map<std::string, Shared<Logger>>;
#endif

NamedLoggerMap::iterator FindNamed(NamedLoggerMap& loggers, std::string_view name)
{
#if defined(__cpp_lib_generic_unordered_lookup) && __cpp_lib_generic_unordered_lookup >= 201811L
    return loggers.find(name);
#else
    return loggers.find(std::string{name});
#endif
}

// Construct-on-first-use to avoid throwing static initialization before main().
// Cleared explicitly during LogSystem::Shutdown().
NamedLoggerMap& NamedLoggers()
{
    static NamedLoggerMap loggers;
    return loggers;
}

// Shared file sink created during Init() so all loggers write to the same file.
spdlog::sink_ptr g_SharedFileSink;
spdlog::sink_ptr g_ConsoleSink;

// Base directory for relative log paths, fixed at Init().
std::filesystem::path g_LogDir;

/// @brief Lazily creates spdlog's shared background thread pool, if not already done.
void EnsureAsyncThreadPool(uint32_t queueSize)
{
    if (g_AsyncPoolReady)
        return;
    spdlog::init_thread_pool(queueSize, 1,
        [] { g_AsyncWorkerId.store(std::this_thread::get_id(), std::memory_order_release); });
    g_AsyncPoolReady = true;
}

/// @brief Checks initialization state without acquiring the registry mutex.
/// @param function Name of the calling function, used in the error message.
void ThrowIfNotInitialized(const char* function)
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

Shared<Logger> AcquireMain() noexcept
{
    std::scoped_lock lock(g_MainMutex);
    return g_MainLogger;
}

void DrainAsyncLogging() noexcept
{
    if (!g_AsyncPoolReady.load(std::memory_order_acquire))
        return;

    // On the worker itself (a crash or assertion inside OnMessage) the join would never end.
    if (std::this_thread::get_id() == g_AsyncWorkerId.load(std::memory_order_acquire))
        return;

    // Destroying spdlog's thread pool makes its worker write every queued message
    // before it exits. Does not take g_Mutex: the caller may be the crash watchdog,
    // and the crashed thread may still hold it.
    try { spdlog::shutdown(); } catch (...) {}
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

std::filesystem::path ResolveLogPath(
    const std::filesystem::path& logDir,
    const std::filesystem::path& file,
    std::string_view             loggerName)
{
    const std::filesystem::path name =
        file.empty() ? std::filesystem::path{MakeLogFileName(loggerName)} : file;

    // operator/ with an absolute rhs replaces the lhs, so absolute paths win.
    return logDir.empty() ? name : logDir / name;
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
                return CreateShared<spdlog::sinks::basic_file_sink_mt>(
                    filePath.string(), /*truncate=*/true);
            }

            // 10 MiB per file, keep up to 5 rotating files.
            // _mt: in Immediate mode this sink is shared by several loggers and threads.
            return CreateShared<spdlog::sinks::rotating_file_sink_mt>(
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

/// @brief Builds a file sink from its configuration.
spdlog::sink_ptr MakeSinkFromConfig(
    const FileSinkConfig&        cfg,
    const std::filesystem::path& logDir,
    std::string_view             loggerName)
{
    return MakeFileSink(ResolveLogPath(logDir, cfg.Path, loggerName),
                        cfg.Mode, cfg.Creation, cfg.Level);
}

/// @brief Builds an spdlog logger (sync or async) from the provided sinks.
Shared<spdlog::logger> MakeSpdLogger(
    std::string_view              name,
    std::vector<spdlog::sink_ptr> sinks,
    bool                          async,
    LogLevel                      level)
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

    logger->set_level(detail::ToSpdLevel(level));
    logger->flush_on(spdlog::level::warn);
    spdlog::register_logger(logger);

    return logger;
}

/// @brief Creates a LoggerImpl backed by @p consoleSink and optionally @p fileSink.
Shared<detail::LoggerImpl> CreateLoggerImpl(
    std::string_view name,
    const spdlog::sink_ptr& consoleSink,
    spdlog::sink_ptr fileSink,
    bool             async,
    LogLevel         level)
{
    std::vector<spdlog::sink_ptr> sinks;
    sinks.reserve(3);
    sinks.push_back(consoleSink);
    if (fileSink)
        sinks.push_back(fileSink);

    // Added before the logger exists: its sink list must not change later (see HooksRegistry).
    if (g_Hooks.MessageSink)
        sinks.push_back(g_Hooks.MessageSink);

    auto spdLogger = MakeSpdLogger(name, std::move(sinks), async, level);

    return CreateShared<detail::LoggerImpl>(
        std::move(spdLogger),
        std::move(fileSink));
}

} // namespace

//==============================================================================
// Init / Shutdown
//==============================================================================

void LogSystem::Init(const LogSystemConfig& config)
{
    std::scoped_lock lock(g_Mutex);

    if (IsInitialized()) return;

    std::string mainName;
    bool        mainRegistered = false;

    try
    {
        const LoggerConfig& main = config.Main;
        mainName = main.Name.empty() ? std::string{"Main"} : main.Name;

        g_Async          = config.Async;
        g_AsyncQueueSize = config.AsyncQueueSize;
        g_LogDir         = config.LogDir;

        const bool mainAsync = main.Async.value_or(g_Async);
        if (mainAsync)
            EnsureAsyncThreadPool(g_AsyncQueueSize);

        const LogLevel consoleLevel = config.ConsoleLevel.value_or(
        #if defined(VIGIL_BUILD_DEBUG)
            LogLevel::Trace
        #else
            LogLevel::Info
        #endif
        );
        g_ConsoleSink = MakeConsoleSink(consoleLevel);
        g_Hooks.MessageSink = CreateShared<detail::CallbackSink>(nullptr);

        g_SharedFileSink = MakeSinkFromConfig(
            main.File.value_or(FileSinkConfig{}), g_LogDir, mainName);

        auto impl    = CreateLoggerImpl(mainName, g_ConsoleSink, g_SharedFileSink,
                                        mainAsync, main.Level);
        mainRegistered = true;
        PublishMain(CreateShared<Logger>(impl));
        spdlog::set_default_logger(impl->SpdLogger());

        if (mainAsync)
            spdlog::flush_every(std::chrono::seconds(1));

        g_Initialized.store(true, std::memory_order_release);
    }
    catch (const std::exception& ex)
    {
        std::fprintf(stderr, "[Vigil] Log init failed: %s\n", ex.what());

        // Free the name for the next Init(). Only if this call registered it: on a
        // name clash the registered logger is the application's own spdlog logger.
        if (mainRegistered)
            spdlog::drop(mainName);

        PublishMain(nullptr);
        g_ConsoleSink.reset();
        g_SharedFileSink.reset();
        g_Hooks = {};
        g_LogDir.clear();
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

        // spdlog::shutdown() has drained async queues through OnMessage. Clearing the
        // callback now releases what it captured, even if a Logger outlives Shutdown().
        g_Hooks.Clear();

        PublishMain(nullptr);
        NamedLoggers().clear();
        g_ConsoleSink.reset();
        g_SharedFileSink.reset();
        g_LogDir.clear();
        g_Hooks = {};
        g_Initialized.store(false, std::memory_order_release);
        g_Async = false;
        g_AsyncPoolReady = false;
        g_AsyncQueueSize = 8192;
    }

    detail::ResetLogLimiters();
}

//==============================================================================
// Hook registration
//==============================================================================

void LogSystem::SetHooks(LogHooks hooks)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    g_Hooks.Hooks = std::move(hooks);
    g_Hooks.UpdateMessageSink();
}

void LogSystem::ClearHooks()
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    g_Hooks.Clear();
}

void LogSystem::SetOnMessage(LogMessageCallback callback)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    g_Hooks.Hooks.OnMessage = std::move(callback);
    g_Hooks.UpdateMessageSink();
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
    LoggerConfig config;
    config.Name = std::string{name};
    return Create(config); // takes g_Mutex
}

Logger& LogSystem::Create(const LoggerConfig& config)
{
    std::scoped_lock lock(g_Mutex);
    ThrowIfNotInitialized("Create");

    if (config.Name.empty())
        throw std::invalid_argument(
            "[Vigil] LogSystem::Create() requires a non-empty logger name.");

    auto& namedLoggers = NamedLoggers();
    if (auto it = namedLoggers.find(config.Name); it != namedLoggers.end())
        return *it->second;

    // A dedicated file exists only if one was requested explicitly.
    spdlog::sink_ptr fileSink = g_SharedFileSink;
    if (config.File)
        fileSink = MakeSinkFromConfig(*config.File, g_LogDir, config.Name);

    const bool async = config.Async.value_or(g_Async);
    if (async)
        EnsureAsyncThreadPool(g_AsyncQueueSize);

    auto impl = CreateLoggerImpl(config.Name, g_ConsoleSink, fileSink, async, config.Level);

    auto [it, _] = namedLoggers.emplace(config.Name, CreateShared<Logger>(impl));
    return *it->second;
}

void LogSystem::Remove(std::string_view name)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    auto& namedLoggers = NamedLoggers();
    auto it = FindNamed(namedLoggers, name);
    if (it == namedLoggers.end()) return;

    spdlog::drop(std::string{name});
    namedLoggers.erase(it);
}

void LogSystem::SetMain(std::string_view name)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return;

    auto& namedLoggers = NamedLoggers();
    auto it = FindNamed(namedLoggers, name);
    if (it == namedLoggers.end()) return;

    // Unregister the old main so its name can be reused.
    if (g_MainLogger)
        spdlog::drop(std::string{g_MainLogger->GetName()});

    PublishMain(std::move(it->second));
    namedLoggers.erase(it);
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
    // The registry keeps its own reference, so the result stays valid until the
    // next SetMain() or Shutdown(), as before.
    if (const Shared<Logger> main = detail::AcquireMain())
        return *main;
    throw std::logic_error("[Vigil] LogSystem::Main() called before Init().");
}

Logger& LogSystem::Get(std::string_view name)
{
    std::scoped_lock lock(g_Mutex);
    ThrowIfNotInitialized("Get");

    auto& namedLoggers = NamedLoggers();
    auto it = FindNamed(namedLoggers, name);
    if (it != namedLoggers.end())
        return *it->second;

    throw std::runtime_error("[Vigil] Logger not found: " + std::string{name});
}

Logger* LogSystem::Find(std::string_view name)
{
    std::scoped_lock lock(g_Mutex);
    if (!IsInitialized()) return nullptr;

    auto& namedLoggers = NamedLoggers();
    auto it = FindNamed(namedLoggers, name);
    return it != namedLoggers.end() ? it->second.get() : nullptr;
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
        for (auto& [_, handle] : NamedLoggers())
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

    for (auto& [_, handle] : NamedLoggers())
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

        auto& namedLoggers = NamedLoggers();
        auto it = FindNamed(namedLoggers, name);
        if (it == namedLoggers.end()) return;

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

        for (auto& [name, logger] : NamedLoggers())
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

        auto& namedLoggers = NamedLoggers();
        auto it = FindNamed(namedLoggers, name);
        if (it == namedLoggers.end()) return;

        it->second->Flush();
        loggerName = it->first; // copy before lock release: string_view may dangle
        cb = g_Hooks.Hooks.OnFlush;
    }

    if (cb) detail::FireHook<detail::FlushHook>(cb, FlushEvent{ loggerName });
}

} // namespace vigil
