# Sinks & Flushing

Every logger dispatches log messages to two independent sinks: a **console sink** and a **file sink**.

Before writing a message, each sink checks it against its own minimum log level. A message must pass both the logger's global level and the target sink's level to be emitted, allowing you to keep console output concise while preserving detailed diagnostics in log files.

## Console Output

The console sink writes colored log messages to `stdout`. Its minimum log level can be set during initialization via `LogSystemConfig::ConsoleLevel` or adjusted at runtime:

```cpp
vigil::LogSystemConfig config;
config.ConsoleLevel = vigil::LogLevel::Info;
vigil::LogSystem::Init(config);

// Adjust the console filter at runtime
vigil::LogSystem::SetConsoleLevel(vigil::LogLevel::Warn);
```

Messages that pass the filter use the following format:

```text
[14:03:22] [MyApp] message
```

## File Output

The file sink writes log messages to disk. By default, it captures all messages down to `Trace`, and named loggers share the main logger's file sink unless configured otherwise (see [Named Loggers](writing-messages.md#other-loggers-named-loggers)).

Where the file goes, whether it rotates or is cleared, when it is created, and its own level are all set through `FileSinkConfig` (`Path`, `Mode`, `Creation`, `Level`); see [Configuration](configuration.md#filesinkconfig). The file level can also be changed for every file at runtime:

```cpp
vigil::LogSystem::SetGlobalFileLevel(vigil::LogLevel::Warn);
```

Each entry uses the following format:

```text
[14:03:22] [info] MyApp: message
```

## Flushing

Because file writes are buffered, loggers automatically flush their file sinks after messages at `Warn` level or above. You can also trigger a flush explicitly:

```cpp
vigil::LogSystem::Main().Flush();      // Flush the main logger
vigil::LogSystem::Flush("Network");    // Flush a named logger
vigil::LogSystem::FlushAll();          // Flush all loggers
```

> [!NOTE]
> `LogSystem::Flush(name)` only looks up named loggers. To flush the main logger, use `Main().Flush()` or `FlushAll()`.

## Asynchronous Logging

By default, Vigil writes to the console and disk synchronously on the calling thread. For latency-sensitive paths (such as a game loop, simulation step, or audio thread), you can enable asynchronous mode so formatting and file I/O happen on a background worker thread:

```cpp
#include <vigil/vigil.h>

int main()
{
    vigil::LogSystemConfig config;
    config.Main.Name      = "App";
    config.Async          = true;   // default for every logger
    config.AsyncQueueSize = 16384;  // queue capacity
    vigil::LogSystem::Init(config);

    // Mix modes: this named logger stays synchronous
    vigil::LoggerConfig audit;
    audit.Name  = "Audit";
    audit.Async = false;
    vigil::LogSystem::Create(audit);

    vigil::Info("Formatted and written on the worker thread.");

    vigil::LogSystem::Shutdown();     // drains the queue
}
```

`LogSystemConfig::Async`, `LogSystemConfig::AsyncQueueSize`, and the per-logger override `LoggerConfig::Async` (also available as `LogSystemConfig::Main.Async`) are described in [Configuration](configuration.md). All asynchronous loggers share a single background thread pool created lazily on first use.

### Queue Overflow and Shutdown

To avoid stalling your application during heavy logging bursts, Vigil uses a bounded ring buffer. `AsyncQueueSize` sets this capacity when the worker pool is first initialized (later values are ignored). If messages arrive faster than the background thread can drain them, **the oldest queued messages are overwritten**. Size the queue to handle your expected peak burst.

When the main logger runs asynchronously, Vigil flushes it automatically once per second. Calling `LogSystem::Shutdown()` drains the remaining queue completely before tearing down, ensuring no queued messages are lost on a clean exit. A crash reported by `CrashHandler` and a failed `VIGIL_ASSERT` also write the queue before the process ends.

> [!WARNING]
> Never call `LogSystem::Shutdown()` while background threads are still logging or while holding `Logger&` references. Stop all worker threads before shutting down. For asynchronous loggers, `OnMessage` hooks also execute on the background worker thread (see [Lifecycle Hooks](hooks.md)).

---

Previous: [Log Levels](levels.md) | [Back to Guide](README.md) | Next: [Lifecycle Hooks](hooks.md)
