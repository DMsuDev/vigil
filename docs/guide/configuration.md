# Configuration

Vigil is configured through plain aggregate structs. Every field has a default, so you only set what you need. All of them are passed to `LogSystem::Init()` or `LogSystem::Create()`.

| Type               | Kind   | Used for                                                                     |
| :----------------- | :----- | :--------------------------------------------------------------------------- |
| `LogSystemConfig`  | struct | `LogSystem::Init()`: process-wide settings plus the main logger.             |
| `LoggerConfig`     | struct | The main logger (`LogSystemConfig::Main`) and named loggers (`Create(...)`). |
| `FileSinkConfig`   | struct | One log file, referenced by `LoggerConfig::File`.                            |
| `FileOpenMode`     | enum   | Keep or clear the file's previous content (`FileSinkConfig::Mode`).          |
| `FileCreationMode` | enum   | When the file is created on disk (`FileSinkConfig::Creation`).               |

They nest as `LogSystemConfig` → `LoggerConfig` → `FileSinkConfig`:

```text
LogSystemConfig
├── Main : LoggerConfig
│   └── File : FileSinkConfig (optional)
├── LogDir, ConsoleLevel, Async, AsyncQueueSize
```

> [!NOTE]
> Vigil builds as C++17, so the examples assign fields one by one. On C++20 you can use designated initializers instead, for example `vigil::LogSystem::Init({ .Main = { .Name = "MyApp" }, .LogDir = "logs" });`. Designated initializers must follow field declaration order.

## LogSystemConfig

Process-wide settings plus the main logger's configuration. Passed to `LogSystem::Init()`.

| Field            | Type                      | Default                        | Description                                                                                                                                                                          |
| :--------------- | :------------------------ | :----------------------------- | :----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `Main`           | `LoggerConfig`            | default-constructed            | Main logger returned by `LogSystem::Main()`. Its `File` field configures the **shared file sink** used by every logger without a dedicated file.                                     |
| `LogDir`         | `std::filesystem::path`   | empty (current directory)      | Base directory for **relative** log file paths. Absolute `FileSinkConfig::Path` values ignore it.                                                                                    |
| `ConsoleLevel`   | `std::optional<LogLevel>` | unset: `Trace` (Debug), `Info` | Minimum severity printed to the shared console sink. Adjustable later with `LogSystem::SetConsoleLevel()`. See [Sinks & Flushing](sinks.md).                                         |
| `Async`          | `bool`                    | `false`                        | Default for all loggers: format and write on a background thread. Each logger can override it with `LoggerConfig::Async`. See [Asynchronous Logging](sinks.md#asynchronous-logging). |
| `AsyncQueueSize` | `uint32_t`                | `8192`                         | Capacity of the single shared asynchronous queue. Applied when the worker pool is first created; later values are ignored.                                                           |

The main logger always has a file sink: with defaults, messages go to `<LogDir>/<Main.Name>.log`, created on the first message. Console and file are filtered independently.

```cpp
#include <vigil/vigil.h>

int main()
{
    vigil::LogSystemConfig config;
    config.Main.Name      = "App";                      // see LoggerConfig
    config.LogDir         = "logs";                     // logs/App.log
    config.ConsoleLevel   = vigil::LogLevel::Info;      // console hides Trace and Debug
    config.Async          = true;                       // every logger is async by default
    config.AsyncQueueSize = 16384;                      // shared queue capacity

    vigil::LogSystem::Init(config);
    vigil::Info("Configured.");
    vigil::LogSystem::Shutdown();
}
```

## LoggerConfig

Configuration of a single logger. Used for the main logger (`LogSystemConfig::Main`) and for named loggers (`LogSystem::Create(config)`).

| Field   | Type                            | Default          | Description                                                                                                                                                            |
| :------ | :------------------------------ | :--------------- | :--------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `Name`  | `std::string`                   | empty            | Logger name, shown in every output line. **Required** for named loggers (`Create` throws `std::invalid_argument` if empty). For the main logger, empty means `"Main"`. |
| `Level` | `LogLevel`                      | `Trace`          | Initial minimum severity of the logger. Change it later with `Logger::SetLevel()` or `LogSystem::SetLevel()`. See [Log Levels](levels.md).                             |
| `File`  | `std::optional<FileSinkConfig>` | unset            | Dedicated file. If unset, the logger shares the main file sink. On the main logger, it configures that shared sink instead. See [`FileSinkConfig`](#filesinkconfig).   |
| `Async` | `std::optional<bool>`           | unset (inherits) | Overrides `LogSystemConfig::Async` for this logger. Unset inherits the global setting.                                                                                 |

If a logger with the same name already exists, `Create` returns it and ignores the new configuration (see [Named Loggers](writing-messages.md#other-loggers-named-loggers)).

```cpp
#include <vigil/vigil.h>

int main()
{
    vigil::LogSystem::Init({});

    vigil::LoggerConfig network;
    network.Name  = "Network";                     // required for named loggers
    network.Level = vigil::LogLevel::Warn;         // drops Trace, Debug and Info
    network.Async = false;                         // synchronous even if the global default is async
    // network.File unset: shares the main file sink

    vigil::Logger& net = vigil::LogSystem::Create(network);
    net.Info("Dropped: below the logger's level.");
    net.Warn("Kept.");

    vigil::LogSystem::Shutdown();
}
```

## FileSinkConfig

Describes one log file. Assign it to `LoggerConfig::File`: on the main logger it configures the **shared** file sink, and on a named logger it gives that logger a **dedicated** file.

| Field      | Type                    | Default  | Description                                                                                                                                                                                 |
| :--------- | :---------------------- | :------- | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `Path`     | `std::filesystem::path` | empty    | File path. Relative paths are resolved against `LogSystemConfig::LogDir`; absolute paths ignore it. If empty, the file is named `<logger name>.log` (an existing `.log` extension is kept). |
| `Mode`     | `FileOpenMode`          | `Append` | Whether previous content is kept or cleared, and whether the file rotates. See [`FileOpenMode`](#fileopenmode).                                                                             |
| `Creation` | `FileCreationMode`      | `Lazy`   | When the file appears on disk. See [`FileCreationMode`](#filecreationmode).                                                                                                                 |
| `Level`    | `LogLevel`              | `Trace`  | Minimum severity written to this file, applied after the logger's own level. Change it for all files at runtime with `LogSystem::SetGlobalFileLevel()`.                                     |

If the file cannot be opened, Vigil reports the error once to `stderr` and disables file logging for that sink while console logging continues unaffected.

```cpp
#include <vigil/vigil.h>

#include <filesystem>

int main()
{
    vigil::LogSystemConfig config;
    config.LogDir = "logs";
    vigil::LogSystem::Init(config);

    // Relative path: logs/physics.log
    vigil::FileSinkConfig physicsFile;
    physicsFile.Path     = "physics.log";
    physicsFile.Mode     = vigil::FileOpenMode::Truncate;
    physicsFile.Creation = vigil::FileCreationMode::Immediate;
    physicsFile.Level    = vigil::LogLevel::Debug;

    vigil::LoggerConfig physics;
    physics.Name = "Physics";
    physics.File = physicsFile;
    vigil::LogSystem::Create(physics).Debug("Simulation step complete.");

    // Absolute path: LogDir is ignored
    vigil::FileSinkConfig auditFile;
    auditFile.Path = std::filesystem::temp_directory_path() / "audit.log";

    vigil::LoggerConfig audit;
    audit.Name = "Audit";
    audit.File = auditFile;
    vigil::LogSystem::Create(audit).Info("Audit trail started.");

    vigil::LogSystem::Shutdown();
}
```

## FileOpenMode

Controls whether a sink's log file is preserved or reset on startup, and therefore which writer is used. Set through `FileSinkConfig::Mode`.

| Value      | Effect                                                                                                                    |
| :--------- | :------------------------------------------------------------------------------------------------------------------------ |
| `Append`   | Default. Existing content is kept and new entries are appended. Uses a **rotating** file: 10 MiB per file, up to 5 files. |
| `Truncate` | Clears the file's previous content when it is opened. Uses a plain file that does **not** rotate.                         |

```cpp
vigil::FileSinkConfig keepHistory;
keepHistory.Path = "app.log";
keepHistory.Mode = vigil::FileOpenMode::Append;     // default: history survives restarts, rotates at 10 MiB

vigil::FileSinkConfig freshEachRun;
freshEachRun.Path = "session.log";
freshEachRun.Mode = vigil::FileOpenMode::Truncate;  // starts empty on every run, never rotates
```

## FileCreationMode

Controls when the file is created on disk. Set through `FileSinkConfig::Creation`.

| Value       | Effect                                                                                                                              |
| :---------- | :---------------------------------------------------------------------------------------------------------------------------------- |
| `Lazy`      | Default. The file is created when the first message that passes the sink's level reaches it. No empty `.log` files are left behind. |
| `Immediate` | The file is created as soon as the sink is set up (at `Init()` for the main logger, at `Create()` for a named one).                 |

With `Immediate`, an unwritable path is reported at setup; with `Lazy`, on the first message.

```cpp
vigil::FileSinkConfig lazy;
lazy.Path     = "lazy.log";
lazy.Creation = vigil::FileCreationMode::Lazy;       // appears with the first message

vigil::FileSinkConfig eager;
eager.Path     = "eager.log";
eager.Creation = vigil::FileCreationMode::Immediate; // exists right after Create()/Init()
```

### Combining Mode and Creation

| `Mode` + `Creation`         | Result                                                                   |
| :-------------------------- | :----------------------------------------------------------------------- |
| `Append` + `Lazy` (default) | Rotating log, preserved between runs, created on first message.          |
| `Append` + `Immediate`      | Rotating log, preserved between runs, present on disk right after setup. |
| `Truncate` + `Lazy`         | Fresh, non-rotating log per run, created on first message.               |
| `Truncate` + `Immediate`    | Fresh, non-rotating log per run, emptied and created right after setup.  |

---

Previous: [Quickstart](quickstart.md) | [Back to Guide](README.md) | Next: [Writing Messages](writing-messages.md)
