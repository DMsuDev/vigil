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

The file sink writes log messages to disk. By default, it captures all messages down to `Trace`, and named loggers share the main logger's file sink unless configured otherwise (see [Named Loggers](named-loggers.md)).

You can configure a dedicated file sink per logger via `LoggerConfig::File`, or adjust the file log level globally at runtime:

```cpp
// Dedicated file sink with a custom log level
vigil::LoggerConfig config;
config.Name = "Physics";
config.File = vigil::FileSinkConfig{
    .Path  = "physics.log",
    .Level = vigil::LogLevel::Debug,
};
vigil::LogSystem::Create(config);

// Or update the file sink filter across all loggers at runtime
vigil::LogSystem::SetGlobalFileLevel(vigil::LogLevel::Warn);
```

When using `FileOpenMode::Append` (the default), the file sink uses a rotating file policy with a maximum size of 10 MiB per file and up to five backup files. With `FileOpenMode::Truncate`, the file is cleared on open and does not rotate. Each entry uses the following format:

```text
[14:03:22] [info] MyApp: message
```

The output path is determined by `LogSystemConfig::LogDir` and `FileSinkConfig::Path`. If `Path` is empty, Vigil derives the filename from the logger name by appending `.log` (preserving any existing `.log` extension). Absolute paths ignore `LogDir`.

## File Creation

Vigil supports two file creation modes through `FileCreationMode` (alongside `FileOpenMode` for `Append` or `Truncate` behavior):

- **Immediate:** Creates the file when the file sink is initialized.
- **Lazy:** Defers file creation until the first message passes the sink's log level filter and reaches the file sink (default).

Lazy creation avoids leaving empty log files when an application produces no eligible messages. If the file cannot be opened, Vigil reports the error once to `stderr` and disables file logging for that sink while console logging continues unaffected.

## Flushing

Because file writes are buffered, loggers automatically flush their file sinks after messages at `Warn` level or above. You can also trigger a flush explicitly:

```cpp
vigil::LogSystem::Main().Flush();      // Flush the main logger
vigil::LogSystem::Flush("Network");    // Flush a named logger
vigil::LogSystem::FlushAll();          // Flush all loggers
```

> [!NOTE]
> `LogSystem::Flush(name)` only looks up named loggers. To flush the main logger, use `Main().Flush()` or `FlushAll()`.

---

Previous: [Log Levels](levels.md) | [Back to Guide](README.md) | Next: [Named Loggers](named-loggers.md)
