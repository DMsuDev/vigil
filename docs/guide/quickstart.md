# Quickstart

A five-minute tour: initialize Vigil, write your first messages, and see how the pieces of the configuration fit together. Each topic links to the page that covers it in depth.

## 1. Initialize and Shut Down

Vigil needs one `Init()` call at startup and one `Shutdown()` call before exit:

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

This prints to the console and writes `logs/MyApp.log`.

- Calling `Init()` when the system is already initialized does nothing; the first configuration wins.
- If initialization fails, Vigil prints an error to `stderr` and remains uninitialized without throwing.
- `Shutdown()` is safe to call multiple times and invalidates any `Logger&` references you obtained earlier. After it, you can call `Init()` again with a new configuration.
- `LogSystem::IsInitialized()` reports whether `Init()` has completed successfully.

## 2. Write Messages

The main logger can be used through **free functions** or **macros**; both produce the same output. For any other logger, get a `Logger` handle (or use `VIGIL_LOG_NAMED`):

```cpp
vigil::Info("Connected to {}:{}", "127.0.0.1", 5432);       // main logger, free function
VIGIL_LOG_WARN("Config file not found, using defaults.");   // main logger, macro

auto& network = vigil::LogSystem::Create("Network");        // another logger, via its handle
network.Warn("Packet loss detected: {}%", 12);
VIGIL_LOG_NAMED("Network", vigil::LogLevel::Error, "Disconnected."); // another logger, one-off
```

See [Writing Messages](writing-messages.md) for the full comparison and when to use each.

## 3. Configure What You Need

Everything is set through plain structs, and every field has a default. The example below touches each configuration type; all of them are described, with their own examples, in [Configuration](configuration.md):

| Type               | Where it appears below                      | Reference                                               |
| :----------------- | :------------------------------------------ | :------------------------------------------------------ |
| `LogSystemConfig`  | `config`: `LogDir`, `ConsoleLevel`, `Async` | [`LogSystemConfig`](configuration.md#logsystemconfig)   |
| `LoggerConfig`     | `config.Main` and `network`                 | [`LoggerConfig`](configuration.md#loggerconfig)         |
| `FileSinkConfig`   | `mainFile`                                  | [`FileSinkConfig`](configuration.md#filesinkconfig)     |
| `FileOpenMode`     | `mainFile.Mode`                             | [`FileOpenMode`](configuration.md#fileopenmode)         |
| `FileCreationMode` | `mainFile.Creation`                         | [`FileCreationMode`](configuration.md#filecreationmode) |

```cpp
#include <vigil/vigil.h>

int main()
{
    // One log file: logs/app.log, cleared on every run, created right away.
    vigil::FileSinkConfig mainFile;
    mainFile.Path     = "app.log";
    mainFile.Mode     = vigil::FileOpenMode::Truncate;
    mainFile.Creation = vigil::FileCreationMode::Immediate;
    mainFile.Level    = vigil::LogLevel::Debug;

    vigil::LogSystemConfig config;
    config.Main.Name    = "App";
    config.Main.Level   = vigil::LogLevel::Trace;
    config.Main.File    = mainFile;
    config.LogDir       = "logs";
    config.ConsoleLevel = vigil::LogLevel::Info;
    config.Async        = true;

    vigil::LogSystem::Init(config);

    // A named logger that shares the file above but only keeps warnings.
    vigil::LoggerConfig network;
    network.Name  = "Network";
    network.Level = vigil::LogLevel::Warn;
    vigil::Logger& net = vigil::LogSystem::Create(network);

    vigil::Info("Application started.");
    VIGIL_LOG_DEBUG("Only in the log file: {}", 42);
    net.Warn("Packet loss detected: {}%", 12);

    vigil::LogSystem::Shutdown();
}
```

## Next Steps

| I want to...                                  | Read                                                                |
| :-------------------------------------------- | :------------------------------------------------------------------ |
| Know every config field and enum value        | [Configuration](configuration.md)                                   |
| Choose between functions and macros           | [Writing Messages](writing-messages.md)                             |
| Filter by severity (compile time and runtime) | [Log Levels](levels.md)                                             |
| Control console and file output               | [Sinks & Flushing](sinks.md)                                        |
| Separate subsystems into their own loggers    | [Writing Messages](writing-messages.md#other-loggers-named-loggers) |

---

[Back to Guide](README.md) | Next: [Configuration](configuration.md)
