// -----------------------------------------------------------------------------
//   _    __ __ _____ ___ __
//  | |  / /  _/ ____/  _/ /
//  | | / // // / __ / // /     Logging and Diagnostics for C++
//  | |/ // // /_/ // // /___   https://github.com/DMsuDev/vigil
//  |___/___/\____/___/_____/
//
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#pragma once

#include "vigil/logging/logger.h"
#include "vigil/logging/lifecycle_hooks.h"

#include "vigil/detail/symbol_export.h"
#include "vigil/detail/preprocessor_utils.h"

#include "vigil/assert.h"

#include <optional>
#include <utility>

// Internal guard to ensure the logging system is initialized before proceeding.
#if defined(VIGIL_ENABLE_ASSERTS)
    #define VIGIL_LOG_GUARD()                                   \
        do {                                                    \
            VIGIL_ASSERT_MSG(LogSystem::IsInitialized(),        \
                "Vigil logging API called before Init().");     \
            if (!LogSystem::IsInitialized())                    \
            {                                                   \
                LogSystem::WarnUninitializedOnce();             \
                return;                                         \
            }                                                   \
        } while (0)
#else
    #define VIGIL_LOG_GUARD()                                   \
        do {                                                    \
            if (!LogSystem::IsInitialized())                    \
            {                                                   \
                LogSystem::WarnUninitializedOnce();             \
                return;                                         \
            }                                                   \
        } while (0)
#endif

/**
 * @file log_system.h
 * @brief Main facade and entry point for Vigil's logging system.
 *
 * Provides thread-safe access to a centralized main logger and to dynamically
 * created named loggers. By default, all loggers share the same sink
 * configuration unless explicitly customized.
 *
 * ### Example
 *
 * @code{.cpp}
 * vigil::LogSystem::Init({
 *     .Name = "Editor",
 * });
 *
 * VIGIL_LOG_INFO("Application initialized successfully");
 *
 * auto& netLogger = vigil::LogSystem::Create("Network");
 * VIGIL_LOG_NAMED("Network", vigil::LogLevel::Warn, "Connection retry attempt #{}", attempt);
 * @endcode
 */

namespace vigil {

/// @brief Controls whether a sink's log file is preserved or reset on startup.
enum class FileOpenMode {
    Append,   ///< Keep existing log content; new entries are appended.
    Truncate, ///< Clear the file's previous content on open.
};

/// @brief Controls when a log file is created on disk.
enum class FileCreationMode {
    Immediate, ///< Create the file when the sink is set up (spdlog default).
    Lazy,      ///< Create the file when the first message reaches it.
};

struct LogSystemConfig
{
    /// @brief Name assigned to the main logger.
    std::string Name = "Main";

    /// @brief Directory where log files are written.
    /// Created automatically if it does not exist.
    /// Combined with @ref LogFile to form the final path: `LogDir / LogFile`.
    /// If empty, log files are written to the current working directory.
    std::string LogDir;

    /// @brief Path to the main log file. Defaults to `Name + ".log"` if left empty.
    std::string LogFile;

    /// @brief Minimum severity threshold required for messages to be printed to the console.
    std::optional<LogLevel> ConsoleLevel;

    /// @brief Enables asynchronous logging using a background thread pool to minimize call-site latency.
    bool Async = false;

    /// @brief Size of the internal queue used for asynchronous logging.
    uint32_t AsyncQueueSize = 8192;

    /// @brief When the main log file is created. Defaults to Immediate.
    FileCreationMode FileCreation = FileCreationMode::Immediate;
};

struct LogConfig
{
    /// @brief Name assigned to the logger.
    std::string Name = "New";

    /// @brief Directory where the log file is written.
    /// Created automatically if it does not exist.
    /// Combined with @ref LogFile to form the final path: `LogDir / LogFile`.
    /// If empty, inherits the directory configured in @ref LogSystemConfig, or
    /// falls back to the current working directory.
    std::string LogDir;

    /// @brief Path to the output log file. Defaults to `Name + ".log"` if left empty.
    std::string LogFile;

    /// @brief File opening mode (`Append` to retain prior contents, `Truncate` to overwrite).
    FileOpenMode FileMode = FileOpenMode::Append;

    /// @brief When this logger's file is created. Inherits the global setting when unset.
    std::optional<FileCreationMode> FileCreation;

    /// @brief Minimum severity threshold required for messages to be written to the log file.
    std::optional<LogLevel> FileLevel;

    /// @brief Overrides @ref LogSystemConfig::Async for this logger.
    /// Left unset, the logger inherits the global asynchronous setting.
    std::optional<bool> Async;

    /// @brief Overrides @ref LogSystemConfig::AsyncQueueSize for this logger.
    ///
    /// Only takes effect the first time the shared background thread pool is
    /// created; spdlog uses a single thread pool for all async loggers, so this
    /// is ignored once that pool already exists.
    std::optional<uint32_t> AsyncQueueSize;
};

/**
 * @brief Centralized registry and entry point for Vigil's loggers.
 *
 * `LogSystem` acts as a static registry controlling the lifecycle, setup, and
 * retrieval of named logger instances. A default "Main" logger is created upon
 * invoking @ref Init.
 *
 * Subsystem-specific loggers can be created dynamically via @ref LogSystem::Create. By default,
 * all loggers share the main file sink to consolidate output, but can be configured
 * with dedicated files or custom severity thresholds as needed.
 */
class VIGIL_API LogSystem {
public:
    /**
     * @brief Initializes the primary logging subsystem and creates the main logger.
     *
     * Configures the main logger, background processing threads (if asynchronous),
     * and default file/console sinks.
     *
     * @param config Setup configuration options. Defaults to standard settings.
     *
     * @note Must be called before issuing log operations. Subsequent invocations
     *       after initial setup are ignored.
     */
    static void Init(const LogSystemConfig& config = {});

    /// @brief Flushes all pending log messages and releases every registered logger.
    static void Shutdown();

    /// @brief True after Init() has completed successfully.
    [[nodiscard]] static bool IsInitialized() noexcept;

    /// @brief Prints a one-time warning to stderr about logging used before Init().
    /// @note Internal helper for the logging guards; subsequent calls are no-ops.
    static void WarnUninitializedOnce() noexcept;

    // =========================================================== //
    //                     HOOKS REGISTRATION                      //
    // =========================================================== //

    /**
     * @brief Registers all hooks at once, replacing any previously registered hooks.
     *
     * Equivalent to calling each individual setter in sequence. Any field left
     * as @c nullptr clears the corresponding previously registered hook.
     *
     * @param hooks Aggregate containing the hooks to register.
     * @see LogHooks
     */
    static void SetHooks(LogHooks hooks);

    /// @brief Clears all registered hooks and detaches the message sink.
    static void ClearHooks();

    /**
     * @brief Registers a callback invoked on every emitted log message.
     *
     * Replaces any previously registered message callback. The callback is
     * invoked on the logging thread.
     *
     * @param callback Function to invoke. Pass @c nullptr to clear.
     */
    static void SetOnMessage(LogMessageCallback callback);

    /**
     * @brief Registers a callback invoked when a logger's level changes.
     *
     * Changes made through @ref Logger::SetLevel inside an @c OnMessage callback
     * are applied silently and do not trigger this callback. Level changes made
     * inside this callback do not trigger recursive invocations.
     *
     * @param callback Function to invoke. Pass @c nullptr to clear.
     */
    static void SetOnLevelChange(LevelChangeCallback callback);

    /**
     * @brief Registers a callback invoked after each flush operation.
     *
     * Reentrant flushes are performed without invoking the callback again
     * on the same thread.
     *
     * @param callback Function to invoke. Pass @c nullptr to clear.
     */
    static void SetOnFlush(FlushCallback callback);

    /**
     * @brief Registers a callback invoked before shutdown teardown begins.
     *
     * Reentrant calls to @ref Shutdown return immediately. If the callback
     * throws, shutdown is aborted before teardown begins.
     *
     * @param callback Function to invoke. Pass @c nullptr to clear.
     */
    static void SetOnShutdown(LifecycleCallback callback);

    // ============================================================ //
    //                  LOGGER LIFECYCLE MANAGEMENT                 //
    // ============================================================ //

    /**
     * @brief Returns the named logger associated with @p name, creating it on
     *        first use if necessary.
     *
     * If a logger with @p name already exists, the cached instance is returned.
     * Otherwise, a new logger is created sharing the main logger's file sink.
     *
     * @param name Unique identifier for this logger.
     *
     * @return Reference to the existing or newly created logger.
     * @throws std::logic_error if called before @ref Init.
     */
    static Logger& Create(std::string_view name);

    /**
     * @brief Creates or retrieves a named logger using an explicit configuration.
     *
     * Unlike the simpler @ref LogSystem::Create overload, this version allows per-logger
     * customization of file mode, sink severity levels, asynchronous behavior,
     * and other configuration options.
     *
     * If a logger with the same name already exists, the existing instance is
     * returned.
     *
     * @param config Full configuration options applied to the named logger.
     *
     * @return Reference to the requested @ref Logger instance.
     *
     * @throws std::logic_error if called before @ref Init.
     */
    static Logger& Create(const LogConfig& config);

    /**
     * @brief Removes a named logger from the registry, releasing its sinks.
     *
     * Has no effect if no logger is registered under @p name. The main logger
     * cannot be removed through this function; use @ref SetMain to replace it.
     *
     * @param name Name of the logger to remove.
     */
    static void Remove(std::string_view name);

    /**
     * @brief Replaces the current main logger with an existing named logger.
     *
     * The named logger identified by @p name is promoted to become the result
     * of @ref Main and is removed from the named logger registry. The logger
     * previously returned by @ref Main is discarded.
     *
     * @param name Name of a previously created named logger (see @ref Create).
     *
     * @note Has no effect if no logger is registered under @p name.
     */
    static void SetMain(std::string_view name);

    // ============================================================ //
    //                     LOGGER GETTERS                           //
    // ============================================================ //

    /**
     * @brief Returns the default logger instance.
     *
     * Retrieves the main logger registered at startup. This instance is created
     * during @ref Init and is always valid for the lifetime of the registry.
     *
     * @throws std::logic_error if called before @ref Init.
     */
    [[nodiscard]] static Logger& Main();

    /**
     * @brief Returns a named logger with the given @p name.
     *
     * Retrieves the logger registered under @p name. This overload throws
     * if no logger with the given name exists; callers should use @ref Find()
     * when existence is not guaranteed.
     *
     * @param name The registered name of the logger.
     * @return The requested Logger associated with @p name.
     *
     * @throws std::logic_error if called before @ref Init.
     * @throws std::runtime_error if no logger is registered under @p name.
     */
    [[nodiscard]] static Logger& Get(std::string_view name);

    /**
     * @brief Finds a registered logger by @p name.
     *
     * Searches the registry for a logger associated with @p name. Unlike @ref Get(),
     * this function never asserts or throws if the logger does not exist.
     *
     * @param name Name of the registered logger.
     * @return A pointer to the logger if found, or @c nullptr if no matching logger exists.
     */
    [[nodiscard]] static Logger* Find(std::string_view name);

    // ============================================================ //
    //                  GLOBAL LOG LEVEL CONTROL                    //
    // ============================================================ //

    /**
     * @brief Sets the global minimum severity level for all loggers.
     *
     * This function overrides any per-logger level settings, effectively
     * filtering out log messages below the specified level across the entire
     * logging system.
     *
     * @param level The new global minimum severity level.
     */
    static void SetGlobalLevel(LogLevel level);

    /**
     * @brief Sets the global minimum severity level for all loggers' file sinks.
     *
     * This function overrides any per-logger file level settings, effectively
     * filtering out log messages below the specified level for all file outputs.
     *
     * @param level The new global minimum severity level for file sinks.
     */
    static void SetGlobalFileLevel(LogLevel level);

    /**
     * @brief Sets the log level for the shared console sink.
     *
     * Changes the minimum severity level of the global console sink. The new
     * level is applied to all loggers using this sink.
     *
     * @param level The minimum severity level to be displayed in the console.
     */
    static void SetConsoleLevel(LogLevel level);

    /**
     * @brief Sets the log level for a specific named logger.
     *
     * Overrides the logger's current level, filtering out messages below
     * the specified severity for that logger only.
     *
     * @param name  Name of the logger to modify.
     * @param level The new minimum severity level.
     */
    static void SetLevel(std::string_view name, LogLevel level);

    // ============================================================ //
    //                      FLUSH CONTROL                           //
    // ============================================================ //

    /**
     * @brief Flushes all registered loggers.
     *
     * Forces every logger to immediately write any buffered log messages to
     * their associated sinks.
     */
    static void FlushAll();

    /**
     * @brief Flushes a specific named logger.
     *
     * @note The main logger cannot be addressed by name. Use
     *       @ref Logger::Flush on @ref Main, or @ref FlushAll.
     *
     * @param name Name of the logger to flush.
     */
    static void Flush(std::string_view name);
};

// ============================================================================
// Free-function logging API
// ============================================================================

/**
 * @name Free-Function Logging API
 * @brief `spdlog`-style free functions that log through @ref LogSystem::Main.
 *
 * Equivalent in behavior to the @ref VIGIL_LOG_TRACE "main logger macros", provided
 * as plain functions for call sites that prefer to avoid macros. Both forms are
 * fully supported and interchangeable.
 * @{
 */

/// @brief Logs a message verbatim at Trace severity through the main logger.
/// @param message Message to emit.
inline void Trace(std::string_view message) { VIGIL_LOG_GUARD(); LogSystem::Main().Trace(message); }

/// @brief Logs a message verbatim at Debug severity through the main logger.
/// @param message Message to emit.
inline void Debug(std::string_view message) { VIGIL_LOG_GUARD(); LogSystem::Main().Debug(message); }

/// @brief Logs a message verbatim at Info severity through the main logger.
/// @param message Message to emit.
inline void Info(std::string_view message) { VIGIL_LOG_GUARD(); LogSystem::Main().Info(message); }

/// @brief Logs a message verbatim at Warn severity through the main logger.
/// @param message Message to emit.
inline void Warn(std::string_view message) { VIGIL_LOG_GUARD(); LogSystem::Main().Warn(message); }

/// @brief Logs a message verbatim at Error severity through the main logger.
/// @param message Message to emit.
inline void Error(std::string_view message) { VIGIL_LOG_GUARD(); LogSystem::Main().Error(message); }

/// @brief Logs a message verbatim at Critical severity through the main logger.
/// @param message Message to emit.
inline void Critical(std::string_view message) { VIGIL_LOG_GUARD(); LogSystem::Main().Critical(message); }

/// @brief Logs a message verbatim at the selected severity through the main logger.
/// @param level Severity level for the message.
/// @param message Message to emit.
inline void Log(LogLevel level, std::string_view message) { VIGIL_LOG_GUARD(); LogSystem::Main().Log(level, message); }

/// @brief Formats and logs a message at Trace severity through the main logger.
/// @param message Format string.
/// @param args Values consumed by the format string.
template <typename... Args>
void Trace(detail::FormatString<Args...> message, Args&&... args)
{
    VIGIL_LOG_GUARD();
    LogSystem::Main().Trace(message, std::forward<Args>(args)...);
}

/// @brief Formats and logs a message at Debug severity through the main logger.
/// @param message Format string.
/// @param args Values consumed by the format string.
template <typename... Args>
void Debug(detail::FormatString<Args...> message, Args&&... args)
{
    VIGIL_LOG_GUARD();
    LogSystem::Main().Debug(message, std::forward<Args>(args)...);
}

/// @brief Formats and logs a message at Info severity through the main logger.
/// @param message Format string.
/// @param args Values consumed by the format string.
template <typename... Args>
void Info(detail::FormatString<Args...> message, Args&&... args)
{
    VIGIL_LOG_GUARD();
    LogSystem::Main().Info(message, std::forward<Args>(args)...);
}

/// @brief Formats and logs a message at Warn severity through the main logger.
/// @param message Format string.
/// @param args Values consumed by the format string.
template <typename... Args>
void Warn(detail::FormatString<Args...> message, Args&&... args)
{
    VIGIL_LOG_GUARD();
    LogSystem::Main().Warn(message, std::forward<Args>(args)...);
}

/// @brief Formats and logs a message at Error severity through the main logger.
/// @param message Format string.
/// @param args Values consumed by the format string.
template <typename... Args>
void Error(detail::FormatString<Args...> message, Args&&... args)
{
    VIGIL_LOG_GUARD();
    LogSystem::Main().Error(message, std::forward<Args>(args)...);
}

/// @brief Formats and logs a message at Critical severity through the main logger.
/// @param message Format string.
/// @param args Values consumed by the format string.
template <typename... Args>
void Critical(detail::FormatString<Args...> message, Args&&... args)
{
    VIGIL_LOG_GUARD();
    LogSystem::Main().Critical(message, std::forward<Args>(args)...);
}

/// @brief Formats and logs a message at the selected severity through the main logger.
/// @param level Severity level for the message.
/// @param message Format string.
/// @param args Values consumed by the format string.
template <typename... Args>
void Log(LogLevel level, detail::FormatString<Args...> message, Args&&... args)
{
    VIGIL_LOG_GUARD();
    LogSystem::Main().Log(level, message, std::forward<Args>(args)...);
}

/** @} */

} // namespace vigil

#undef VIGIL_LOG_GUARD

// ============================================================================
// Main Logger Macros
// ============================================================================

/**
 * @name Main Logger Macros
 * @brief Convenience macros for logging through the application's main logger.
 *
 * Provides compile-time filtering via @ref VIGIL_ACTIVE_LOG_LEVEL. Log
 * statements disabled at compile time expand to `((void)0)` with zero
 * runtime cost and no argument evaluation.
 *
 * @note These macros forward to `LogSystem::Main` via the `vigil::Log`
 *       free function. For named loggers, use @ref VIGIL_LOG_NAMED.
 * @{
 */

/**
 * @internal
 * @def VIGIL_LOG_IMPL(level_upper, level, ...)
 * @brief Internal dispatch macro. Do not use directly.
 *
 * Calls `::vigil::Log(::vigil::LogLevel::level, __VA_ARGS__)` when
 * `VIGIL_LEVEL_##level_upper >= VIGIL_ACTIVE_LOG_LEVEL`, otherwise no-ops.
 * @endinternal
 */
#define VIGIL_LOG_IMPL(level_upper, level, ...)                            \
    do {                                                                   \
        if constexpr (VIGIL_LEVEL_##level_upper >= VIGIL_ACTIVE_LOG_LEVEL) \
        {                                                                  \
            ::vigil::Log(::vigil::LogLevel::level, __VA_ARGS__);           \
        }                                                                  \
    } while (0)

/// @def VIGIL_LOG_TRACE
/// @brief Logs a Trace severity message through the main logger.
#define VIGIL_LOG_TRACE(...)    VIGIL_LOG_IMPL(TRACE,    Trace,    __VA_ARGS__)

/// @def VIGIL_LOG_DEBUG
/// @brief Logs a Debug severity message through the main logger.
#define VIGIL_LOG_DEBUG(...)    VIGIL_LOG_IMPL(DEBUG,    Debug,    __VA_ARGS__)

/// @def VIGIL_LOG_INFO
/// @brief Logs an Info severity message through the main logger.
#define VIGIL_LOG_INFO(...)     VIGIL_LOG_IMPL(INFO,     Info,     __VA_ARGS__)

/// @def VIGIL_LOG_WARN
/// @brief Logs a Warn severity message through the main logger.
#define VIGIL_LOG_WARN(...)     VIGIL_LOG_IMPL(WARN,     Warn,     __VA_ARGS__)

/// @def VIGIL_LOG_ERROR
/// @brief Logs an Error severity message through the main logger.
#define VIGIL_LOG_ERROR(...)    VIGIL_LOG_IMPL(ERROR,    Error,    __VA_ARGS__)

/// @def VIGIL_LOG_CRITICAL
/// @brief Logs a Critical severity message through the main logger.
#define VIGIL_LOG_CRITICAL(...) VIGIL_LOG_IMPL(CRITICAL, Critical, __VA_ARGS__)

/** @} */

/**
 * @name Named Logger Macros
 * @brief Convenience macros for logging through named loggers.
 * @{
 */

/**
 * @def VIGIL_LOG_NAMED(name, level, ...)
 * @brief Emits a log message through a specific named logger instance.
 *
 * Retrieves (or creates) a named logger via `LogSystem::Create` and logs
 * the message if @p level satisfies `IsLevelActive` at runtime.
 *
 * The level is a runtime value here — use `VIGIL_LOG_*` macros instead when
 * the level is known at compile time, as they eliminate the call entirely via
 * `if constexpr`.
 *
 * @param name  Unique string identifier for the target subsystem logger.
 * @param level Runtime @ref vigil::LogLevel for this entry.
 * @param ...   Format string (`fmt` syntax) followed by arguments.
 */
#define VIGIL_LOG_NAMED(name, level, ...)                                         \
    do {                                                                          \
        if (::vigil::LogSystem::IsInitialized())                                  \
        {                                                                         \
            if (::vigil::IsLevelActive(level))                                    \
                ::vigil::LogSystem::Create(name).Log(level, __VA_ARGS__);         \
        }                                                                         \
        else                                                                      \
        {                                                                         \
            VIGIL_ASSERT_MSG(false, "Vigil logging API called before Init().");   \
            ::vigil::LogSystem::WarnUninitializedOnce();                          \
        }                                                                         \
    } while (0)

/** @} */
