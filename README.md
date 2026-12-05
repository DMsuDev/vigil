<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/vigil_logo_light.png">
    <source media="(prefers-color-scheme: light)" srcset="docs/images/vigil_logo_dark.png">
    <img width="320" src="docs/images/vigil_logo_light.png" alt="Vigil Logo">
  </picture>

  <p>
    <strong>Logging and Diagnostics for C++</strong><br>
    Structured Logging • Assertions • Crash Handling
  </p>

[![License MIT](https://img.shields.io/github/license/DMsuDev/vigil?style=flat&logo=open-source-initiative&logoColor=white)](https://github.com/DMsuDev/vigil/blob/main/LICENSE)
![Version](https://img.shields.io/github/v/release/DMsuDev/vigil?style=flat&label=Version&color=purple)
[![Linux Build](https://github.com/DMsuDev/vigil/actions/workflows/linux-build.yml/badge.svg)](https://github.com/DMsuDev/vigil/actions/workflows/linux-build.yml)
[![Windows Build](https://github.com/DMsuDev/vigil/actions/workflows/windows-build.yml/badge.svg)](https://github.com/DMsuDev/vigil/actions/workflows/windows-build.yml)
[![macOS Build](https://github.com/DMsuDev/vigil/actions/workflows/macos-build.yml/badge.svg)](https://github.com/DMsuDev/vigil/actions/workflows/macos-build.yml)
[![Build (Emscripten)](https://github.com/DMsuDev/vigil/actions/workflows/emscripten-build.yml/badge.svg)](https://github.com/DMsuDev/vigil/actions/workflows/emscripten-build.yml)
[![Integration Build](https://github.com/DMsuDev/vigil/actions/workflows/integration.yml/badge.svg)](https://github.com/DMsuDev/vigil/actions/workflows/integration.yml)

</div>

## Overview

**Vigil** is a C++ utility library that brings together common tools for application development, including structured logging, assertions, and crash handling. Its logging system is built on top of [spdlog](https://github.com/gabime/spdlog). Overall, the library serves as a shared set of utilities for my own projects.

Vigil supports **C++17 and later** on **Linux**, **Windows**, **macOS** and **WebAssembly (Emscripten)**.

## Features

- **Structured logging:** A flexible logging system with named loggers, configurable output levels, console and rotating file output, and support for asynchronous logging. [Learn more](docs/guide/quickstart.md)
- **Lifecycle hooks:** Keep track of logging events and integrate them with in-app consoles, monitoring tools, or automated tests. [Learn more](docs/guide/hooks.md)
- **Rate limiting:** Keep repetitive messages under control with one-time and time-based logging policies. [Learn more](docs/guide/writing-messages.md#rate-limited-messages)
- **Assertions:** Catch unexpected conditions early with clear failure messages, source information, and stack traces. [Learn more](docs/guide/assertions.md)
- **Scoped instrumentation:** Track when code sections begin and end, including how long they take to execute. [Learn more](docs/guide/scoped-logging.md)
- **Crash handling:** Capture fatal signals and unhandled exceptions, collect stack traces, and generate crash reports to help investigate failures. [Learn more](docs/guide/crash-handling.md)

## Quick start

### 1. Add Vigil to your project

```cmake
include(FetchContent)

FetchContent_Declare(
  vigil
  GIT_REPOSITORY https://github.com/DMsuDev/vigil.git
  GIT_TAG        <version> # Replace <version> with the desired release tag or commit hash
  GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(vigil)
target_link_libraries(my_app PRIVATE vigil::vigil)
```

See the [Getting started](docs/getting-started.md#adding-vigil-to-your-project) guide for additional integration options and configuration details.

### 2. Basic usage

```cpp
#include <vigil/vigil.h>

int main()
{
    vigil::LogSystemConfig config;
    config.Main.Name    = "MyApp";                // Logger name (defaults to "Main")
    config.LogDir       = "logs";                 // Base directory for log files
    config.ConsoleLevel = vigil::LogLevel::Info;  // Console shows Info and above

    // Log file: logs/myapp.log, keeps everything down to Debug
    vigil::FileSinkConfig file;
    file.Path  = "myapp.log";
    file.Level = vigil::LogLevel::Debug;
    config.Main.File = file;

    vigil::LogSystem::Init(config);

    // Free functions...
    vigil::Info("Application started: version {}.{}", 1, 0);
    vigil::Warn("Config file not found, using defaults.");

    // ...or the equivalent macros (can be stripped at compile time)
    VIGIL_LOG_INFO("Listening on port {}", 8080);
    VIGIL_LOG_DEBUG("Only in the log file: {}", 42);

    int value = 42;
    VIGIL_ASSERT_MSG(value > 0, "Expected a positive value, got {}", value); // No-op when assertions are disabled

    vigil::LogSystem::Shutdown();
}
```

```text
[02:52:42] [MyApp] Application started: version 1.0
[02:52:42] [MyApp] Config file not found, using defaults.
[02:52:42] [MyApp] Listening on port 8080
```

> [!TIP]
> Call `LogSystem::Init()` once at startup and `LogSystem::Shutdown()` before exit. Free functions and `VIGIL_LOG_*` macros are equivalent; see [Writing Messages](docs/guide/writing-messages.md) and [Configuration](docs/guide/configuration.md).

## Documentation

| Document                                   | Contents                                                                                                               |
| :----------------------------------------- | :--------------------------------------------------------------------------------------------------------------------- |
| [Getting started](docs/getting-started.md) | Requirements, installation, CMake options, and troubleshooting                                                         |
| [User guide](docs/guide/README.md)         | Quickstart, configuration, logging, hooks, rate limiting, assertions, scoped logging, stack traces, and crash handling |
| [Architecture](docs/architecture.md)       | Internal layers, threading model, crash pipeline, build system, and design decisions                                   |
| [Development](docs/development.md)         | Building, testing, CI, code style, commits, and releases                                                               |

## Examples

Fully worked examples covering the library's features are available under [`examples/`](examples/):

| Example        | Source                                                                    | Covers                                               |
| :------------- | :------------------------------------------------------------------------ | :--------------------------------------------------- |
| Logging        | [`logger_example.cpp`](examples/logging/logger_example.cpp)               | Basic configuration, file sinks, rate limits, levels |
| Async logging  | [`async_example.cpp`](examples/logging/async_example.cpp)                 | Call-site latency, queue draining, mixed sync/async  |
| Assertions     | [`assert_example.cpp`](examples/diagnostics/assert_example.cpp)           | Assertion macros, failures, and CLI dispatch         |
| Scoped logging | [`scoped_example.cpp`](examples/logging/scoped_example.cpp)               | Function scopes, nested scopes, and manual markers   |
| Hooks          | [`hooks_example.cpp`](examples/logging/hooks_example.cpp)                 | Hook configuration, cleanup, and events              |
| Crash handling | [`crash_guard_example.cpp`](examples/diagnostics/crash_guard_example.cpp) | Exception capture and OS signal handling             |

> [!NOTE]
> Examples are built with `VIGIL_BUILD_EXAMPLES=ON`.

## Contributing

Contributions are welcome! Please read [CONTRIBUTING.md](CONTRIBUTING.md) before submitting changes.

## License

Vigil is licensed under the **MIT License**. See [LICENSE](LICENSE) for details.
