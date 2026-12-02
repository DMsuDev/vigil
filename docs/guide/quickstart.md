# Quickstart

## Initialization and Shutdown

Vigil requires a single initialization call at application startup and a matching shutdown call before exit:

```cpp
#include <vigil/vigil.h>

int main()
{
    vigil::LogSystemConfig config;
    config.Main.Name    = "MyApp";
    config.LogDir       = "logs";
    config.ConsoleLevel = vigil::LogLevel::Info;

    vigil::LogSystem::Init(config);

    vigil::Info("Application started");

    vigil::LogSystem::Shutdown();
}
```

### Configuration Options (`LogSystemConfig`)

| Field            | Default                            | Description                                                                                              |
| :--------------- | :--------------------------------- | :------------------------------------------------------------------------------------------------------- |
| `Main`           | logger named `"Main"`              | Main logger's `LoggerConfig`, including its name, level, file sink, and async override.                  |
| `LogDir`         | empty (current directory)          | Output directory for log files, created automatically if needed.                                         |
| `ConsoleLevel`   | `Trace` (Debug) / `Info` (Release) | Minimum severity printed to the console. See [Sinks & Flushing](sinks.md).                               |
| `Async`          | `false`                            | Offload message formatting and I/O to a background thread. See [Asynchronous Logging](async-logging.md). |
| `AsyncQueueSize` | `8192`                             | Maximum capacity of the asynchronous queue.                                                              |

A few things to keep in mind about the lifecycle:

- Calling `Init()` when the system is already initialized does nothing; the first configuration wins.
- If initialization fails, Vigil prints an error to `stderr` and remains uninitialized without throwing an exception.
- `Shutdown()` is safe to call multiple times and invalidates any `Logger&` references you obtained earlier. Once shut down, you can call `Init()` again with a new configuration.

## Writing Messages

Vigil supports six active severity levels (`Trace`, `Debug`, `Info`, `Warn`, `Error`, and `Critical`), plus `Off` to disable logging. You can log through the main logger in three ways:

```cpp
// 1. Free functions (always compiled into your binary)
vigil::Info("Connected to {}:{}", "127.0.0.1", 5432);
vigil::Warn("Config file not found, using defaults.");

// 2. Macros (can be stripped completely at compile time)
VIGIL_LOG_INFO("Build number: {:06}", 1337);
VIGIL_LOG_DEBUG("x = {}", 42);

// 3. Direct Logger object
vigil::LogSystem::Main().Error("Failed to open {}", "settings.toml");
```

Each severity level has a matching free function (`vigil::Trace`, `vigil::Debug`, `vigil::Info`, `vigil::Warn`, `vigil::Error`, `vigil::Critical`) and macro (`VIGIL_LOG_TRACE`, `VIGIL_LOG_DEBUG`, `VIGIL_LOG_INFO`, `VIGIL_LOG_WARN`, `VIGIL_LOG_ERROR`, `VIGIL_LOG_CRITICAL`). If you need to pass the level dynamically at runtime, use `vigil::Log(level, ...)` or `Logger::Log(level, ...)`.

### Formatting Behavior

- Passing a single string without extra arguments logs the text verbatim, keeping any `{}` braces intact.
- When arguments are provided, Vigil formats them using `{fmt}` syntax, skipping formatting entirely if the message is filtered out by the logger's level.
- In C++20, format strings are checked at compile time; in C++17, invalid format strings throw `fmt::format_error` at runtime.

---

[Back to Guide](README.md) | Next: [Log Levels](levels.md)
