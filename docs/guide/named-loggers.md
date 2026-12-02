# Named Loggers

Create per-subsystem loggers that share the main logger's sinks, or assign them dedicated files and log levels.

```cpp
vigil::LogSystem::Init({
    .Main   = { .Name = "Engine" },
    .LogDir = "logs",
});

// 1. Simple named logger (shares the main file sink)
auto& net = vigil::LogSystem::Create("Network");
net.Info("Connected to server.");
net.Warn("Packet loss detected: {}%", 12);

// 2. Named logger with its own file and file level
vigil::LogSystem::Create({
    .Name = "Physics",
    .File = vigil::FileSinkConfig{
        .Path = "physics.log",
        .Mode = vigil::FileOpenMode::Truncate,
        .Level = vigil::LogLevel::Debug,
    },
});
vigil::LogSystem::Get("Physics").Debug("Simulation step complete.");

// 3. Macro shorthand (creates the logger on demand if missing)
VIGIL_LOG_NAMED("Network", vigil::LogLevel::Error, "Disconnected from server.");

// 4. Safe lookup without throwing
if (auto* audio = vigil::LogSystem::Find("Audio"))
    audio->Info("Audio subsystem ready.");
```

## Registry API

| Function                          | Description                                                                   |
| :-------------------------------- | :---------------------------------------------------------------------------- |
| `LogSystem::Create(name)`         | Creates or returns a named logger sharing the main file sink.                 |
| `LogSystem::Create(LoggerConfig)` | Creates or returns a named logger with custom settings.                       |
| `LogSystem::Get(name)`            | Returns a reference to the logger, or throws `std::runtime_error` if missing. |
| `LogSystem::Find(name)`           | Returns a `Logger*`, or `nullptr` if missing (never throws).                  |
| `LogSystem::Remove(name)`         | Unregisters a named logger and releases its sinks (no-op if unknown).         |
| `LogSystem::SetMain(name)`        | Promotes an existing named logger to become the main logger.                  |

`LoggerConfig` accepts `Name`, `Level`, an optional `File` sink configuration, and an optional `Async` override. `FileSinkConfig` defines `Path`, `Mode` (`Append` or `Truncate`), `Creation` (`Immediate` or `Lazy`), and `Level`.

## Key Rules

- **Existing names win:** Calling `Create()` with an already registered name returns the existing logger and ignores the new configuration.
- **Dedicated vs. shared files:** `Create(name)` shares the main file sink. `Create(LoggerConfig)` opens a dedicated file only when `LoggerConfig::File` is set; otherwise, it also shares the main sink. Relative file paths use `LogSystemConfig::LogDir`.
- **Rotation vs. truncation:** `FileOpenMode::Append` uses rotating files (see [Sinks](sinks.md)); `FileOpenMode::Truncate` clears the file on open without rotation.
- **Reference lifetime:** `Logger&` references remain valid until `Remove(name)` or `LogSystem::Shutdown()`. Promoting a logger via `SetMain()` invalidates references to the previous main logger.

---

Previous: [Sinks & Flushing](sinks.md) | [Back to Guide](README.md) | Next: [Asynchronous Logging](async-logging.md)
