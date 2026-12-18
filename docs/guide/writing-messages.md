# Writing Messages

Vigil supports six active severity levels (`Trace`, `Debug`, `Info`, `Warn`, `Error`, and `Critical`), plus `Off` to disable logging. Which API you use depends on **which logger** receives the message:

| Target logger                  | Ways to write                                                                                               |
| :----------------------------- | :---------------------------------------------------------------------------------------------------------- |
| **Main** logger                | Free functions (`vigil::Info(...)`) or macros (`VIGIL_LOG_INFO(...)`). Both always use `LogSystem::Main()`. |
| **Any logger** (main or named) | The `Logger` object: `logger.Info(...)`, obtained from `Main()`, `Create()`, `Get()` or `Find()`.           |
| **Named** logger, one-off      | `VIGIL_LOG_NAMED(name, level, ...)`: looks the logger up (creating it if missing) and logs in one line.     |

Everything formats with `{fmt}` syntax. Free functions and macros are also safe to call before `Init()` or after `Shutdown()` (the message is dropped, a warning is printed once to `stderr`, and assertions fire in builds with assertions enabled). A `Logger` object can only be obtained while the system is initialized.

## Main Logger: Free Functions and Macros

These two forms are equivalent and both write to the main logger.

| Level      | Free function     | Macro                |
| :--------- | :---------------- | :------------------- |
| `Trace`    | `vigil::Trace`    | `VIGIL_LOG_TRACE`    |
| `Debug`    | `vigil::Debug`    | `VIGIL_LOG_DEBUG`    |
| `Info`     | `vigil::Info`     | `VIGIL_LOG_INFO`     |
| `Warn`     | `vigil::Warn`     | `VIGIL_LOG_WARN`     |
| `Error`    | `vigil::Error`    | `VIGIL_LOG_ERROR`    |
| `Critical` | `vigil::Critical` | `VIGIL_LOG_CRITICAL` |

### Side by Side

```cpp
#include <vigil/vigil.h>

void Connect()
{
    // Free functions: plain C++, ordinary overload resolution and namespaces.
    vigil::Info("Connected to {}:{}", "127.0.0.1", 5432);
    vigil::Warn("Config file not found, using defaults.");
    vigil::Error("Failed to open {}", "settings.toml");

    // Macros: same output, but removable at compile time via VIGIL_ACTIVE_LOG_LEVEL.
    VIGIL_LOG_INFO("Connected to {}:{}", "127.0.0.1", 5432);
    VIGIL_LOG_WARN("Config file not found, using defaults.");
    VIGIL_LOG_ERROR("Failed to open {}", "settings.toml");
}
```

### Choosing Between Them

| Aspect                  | Free functions (`vigil::Info(...)`)                                                    | Macros (`VIGIL_LOG_INFO(...)`)                                                                         |
| :---------------------- | :------------------------------------------------------------------------------------- | :----------------------------------------------------------------------------------------------------- |
| Syntax                  | Normal functions in namespace `vigil`; debugger- and IDE-friendly.                     | Preprocessor macros, no namespace needed; each expands to a `do { ... } while (0)` statement.          |
| Compile-time stripping  | No. Always compiled into your binary.                                                  | Yes. Levels below `VIGIL_ACTIVE_LOG_LEVEL` expand to nothing (`if constexpr`), with zero runtime cost. |
| Argument evaluation     | Arguments are always evaluated, even if the level is filtered out.                     | Arguments of a stripped level are **never evaluated** (see warning below).                             |
| Runtime level filtering | Yes. Formatting is skipped when the logger's level filters the message.                | Yes. Same behavior once the level survives compile-time stripping.                                     |
| Name collisions         | `Info`, `Error`, `Debug`... are generic: qualify them, avoid `using namespace vigil;`. | `VIGIL_` prefix, no collisions.                                                                        |
| Source location         | Not captured.                                                                          | Not captured. Use [Assertions](assertions.md) or [Scoped Logging](scoped-logging.md) for locations.    |

Rules of thumb:

- Use **free functions** by default: they read like normal code and behave the same in every build configuration.
- Use **macros** for hot paths or verbose `Trace`/`Debug` output that should disappear completely from release builds (for example `-DVIGIL_ACTIVE_LOG_LEVEL=2` keeps `Info` and above).
- Do not rely on a macro's arguments for side effects: they may not run.

> [!WARNING]
> `VIGIL_LOG_DEBUG("{}", Next())` does not call `Next()` when `Debug` is compiled out, while `vigil::Debug("{}", Next())` always does. Keep log arguments free of side effects.

Compile-time stripping only affects the macros. See [Log Levels](levels.md) for how `VIGIL_ACTIVE_LOG_LEVEL` works with the runtime filters.

### Severity Chosen at Runtime

```cpp
vigil::LogLevel level = verbose ? vigil::LogLevel::Debug : vigil::LogLevel::Info;
vigil::Log(level, "Retrying in {} s", 5);   // main logger
```

## Other Loggers: Named Loggers

Besides the main logger, you can create per-subsystem **named loggers**. By default they share the main logger's console and file sinks; they can also have their own level and file. To write to one, use a `Logger` object: get the handle once and keep the reference.

```cpp
#include <vigil/vigil.h>

int main()
{
    vigil::LogSystemConfig config;
    config.Main.Name = "App";
    vigil::LogSystem::Init(config);

    // Handles: keep them, they stay valid until Remove(name) or Shutdown()
    auto& app     = vigil::LogSystem::Main();
    auto& network = vigil::LogSystem::Create("Network");   // creates it, or returns the existing one

    app.Info("Starting up");
    network.Info("Connected to {}:{}", "127.0.0.1", 5432);
    network.Warn("Packet loss detected: {}%", 12);
    network.Log(vigil::LogLevel::Error, "Severity chosen at runtime");

    // Lookup without creating
    if (auto* audio = vigil::LogSystem::Find("Audio"))   // nullptr if missing
        audio->Info("Audio ready.");

    vigil::LogSystem::Get("Network").Debug("Throws std::runtime_error if missing.");

    vigil::LogSystem::Shutdown();
}
```

Each method accepts either a plain message (logged verbatim) or a `{fmt}` format string with arguments, and skips formatting when the logger's level filters the message. They are plain method calls: **never** stripped by `VIGIL_ACTIVE_LOG_LEVEL`.

| Method               | Description                                                                 |
| :------------------- | :-------------------------------------------------------------------------- |
| `Trace` … `Critical` | Log at that severity, verbatim or with `{fmt}` arguments.                   |
| `Log(level, ...)`    | Log at a severity chosen at runtime.                                        |
| `GetName()`          | Name of the logger (`std::string_view`).                                    |
| `GetLevel()`         | Current minimum severity.                                                   |
| `SetLevel(level)`    | Changes the minimum severity (see [Log Levels](levels.md)).                 |
| `Flush()`            | Flushes this logger's sinks immediately (see [Sinks & Flushing](sinks.md)). |

### Registry: Create, Find, Remove, SetMain

| Function                          | Behavior                                                                       |
| :-------------------------------- | :----------------------------------------------------------------------------- |
| `LogSystem::Main()`               | The main logger. Throws `std::logic_error` before `Init()`.                    |
| `LogSystem::Create(name)`         | Returns the named logger, creating it (sharing the main file sink) if needed.  |
| `LogSystem::Create(LoggerConfig)` | Same, with custom settings (see below).                                        |
| `LogSystem::Get(name)`            | Returns the named logger, or throws `std::runtime_error` if it does not exist. |
| `LogSystem::Find(name)`           | Returns `Logger*`, or `nullptr` if it does not exist. Never throws.            |
| `LogSystem::Remove(name)`         | Unregisters a named logger and releases its sinks (no-op if unknown).          |
| `LogSystem::SetMain(name)`        | Promotes an existing named logger to become the main logger.                   |

`Create` and `Get` throw `std::logic_error` before `Init()`, and `Create` throws `std::invalid_argument` for an empty name.

A logger with its own level and file is created through `LoggerConfig` (every field is described in [Configuration](configuration.md#loggerconfig)):

```cpp
vigil::FileSinkConfig physicsFile;
physicsFile.Path = "physics.log";

vigil::LoggerConfig physics;
physics.Name  = "Physics";
physics.Level = vigil::LogLevel::Debug;
physics.File  = physicsFile;                      // dedicated file; unset shares the main one
vigil::Logger& log = vigil::LogSystem::Create(physics);

vigil::LogSystem::Remove("Physics");              // frees the name; `log` is now invalid
vigil::LogSystem::SetMain("Network");             // promotes an existing named logger to main
```

Rules to keep in mind:

- **Existing names win:** `Create()` with an already registered name returns the existing logger and ignores the new configuration.
- **Dedicated vs. shared files:** `Create(name)` shares the main file sink. `Create(LoggerConfig)` opens a dedicated file only when `LoggerConfig::File` is set.
- **Reference lifetime:** `Logger&` references remain valid until `Remove(name)` or `LogSystem::Shutdown()`. `SetMain()` removes the promoted logger from the named registry and invalidates references to the previous main logger.

### `VIGIL_LOG_NAMED`

For a quick one-off message on a named logger, without keeping a handle:

```cpp
VIGIL_LOG_NAMED("Network", vigil::LogLevel::Error, "Disconnected from server.");
VIGIL_LOG_NAMED("Network", vigil::LogLevel::Warn,  "Retry {} of {}", 2, 5);
```

It takes the logger name, a `LogLevel`, then the message and optional `{fmt}` arguments. It creates the logger if it does not exist, and nothing happens if the system is not initialized. Unlike `VIGIL_LOG_INFO` and friends, the level is a value you pass, so there is one macro for all severities. It is still dropped at compile time when the level is below `VIGIL_ACTIVE_LOG_LEVEL`, and its arguments are then not evaluated.

> [!NOTE]
> `VIGIL_LOG_NAMED` performs a registry lookup under a lock on every call. In hot paths or repeated messages, get the `Logger&` once and call `logger.Info(...)` instead.

### Which One to Use

| Situation                                              | Use                                       |
| :----------------------------------------------------- | :---------------------------------------- |
| Quick message on the main logger                       | `vigil::Info(...)`                        |
| Verbose main-logger output that must vanish in Release | `VIGIL_LOG_DEBUG(...)`                    |
| A subsystem that logs often (class member, module)     | Keep `auto& log = LogSystem::Create(...)` |
| Occasional message on a named logger                   | `VIGIL_LOG_NAMED(...)`                    |
| A logger that may not exist                            | `LogSystem::Find(...)`                    |

## Rate-Limited Messages

Prevent log spam inside tight loops or recurring events without maintaining manual state variables. These helpers always write to the **main** logger and log the message verbatim, without `fmt` parsing.

```cpp
for (int i = 0; i < 1000; ++i)
{
    // Logged once per process lifetime for this key
    vigil::LogOncePolicy::LogOnce(
        "startup-notice", vigil::LogLevel::Warn, "Running without a config file.");

    // Logged at most once every 0.5 seconds for this key
    vigil::LogTTLPolicy::LogTTL(
        "heartbeat", 0.5, vigil::LogLevel::Info, "Service heartbeat OK.");
}
```

| Policy          | Signature                                 | Behavior                                                                                 |
| :-------------- | :---------------------------------------- | :--------------------------------------------------------------------------------------- |
| `LogOncePolicy` | `LogOnce(key, level, message)`            | Emits the message the first time `key` is encountered, then suppresses all future calls. |
| `LogTTLPolicy`  | `LogTTL(key, ttlSeconds, level, message)` | Emits the message at most once per `ttlSeconds` window for `key`.                        |

If you only need the check without emitting a log entry (for example to guard an expensive message), call `LogOncePolicy::ShouldLog(key)` or `LogTTLPolicy::ShouldLog(key, ttlSeconds)`. Keys are process-wide and thread-safe, so use a unique identifier per call site (such as a function or subsystem name). `LogSystem::Shutdown()` forgets every key, so after a new `Init()` each message is logged again. Once `LogTTLPolicy` tracks more than 1024 keys, it drops the ones whose window has expired.

## Formatting Behavior

- Passing a single string without extra arguments logs the text verbatim, keeping any `{}` braces intact.
- When arguments are provided, Vigil formats them using `{fmt}` syntax, skipping formatting entirely if the message is filtered out by the logger's level.
- In C++20, format strings are checked at compile time; in C++17, invalid format strings throw `fmt::format_error` at runtime.

---

Previous: [Configuration](configuration.md) | [Back to Guide](README.md) | Next: [Log Levels](levels.md)
