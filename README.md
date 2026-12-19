<div align="center">
  <img width="360" src="docs/images/vigil-logo.svg" alt="Vigil logo">

  <p><strong>Keep watch over your C++.</strong></p>

<p>
  <a href="https://github.com/DMsuDev/vigil/actions/workflows/linux-build.yml"><img src="https://img.shields.io/github/actions/workflow/status/DMsuDev/vigil/linux-build.yml?branch=main&style=flat&label=Linux&logo=linux&logoColor=white&labelColor=1e293b" alt="Linux build"></a>
  <a href="https://github.com/DMsuDev/vigil/actions/workflows/windows-build.yml"><img src="https://img.shields.io/github/actions/workflow/status/DMsuDev/vigil/windows-build.yml?branch=main&style=flat&label=Windows&logo=data:image/svg%2Bxml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAyNCAyNCIgZmlsbD0iI2ZmZiI%2BPHBhdGggZD0iTTIgMmg5LjV2OS41SDJ6TTEyLjUgMkgyMnY5LjVoLTkuNXpNMiAxMi41aDkuNVYyMkgyek0xMi41IDEyLjVIMjJWMjJoLTkuNXoiLz48L3N2Zz4=&logoColor=white&labelColor=1e293b" alt="Windows build"></a>
  <a href="https://github.com/DMsuDev/vigil/actions/workflows/macos-build.yml"><img src="https://img.shields.io/github/actions/workflow/status/DMsuDev/vigil/macos-build.yml?branch=main&style=flat&label=macOS&logo=apple&logoColor=white&labelColor=1e293b" alt="macOS build"></a>
  <a href="https://github.com/DMsuDev/vigil/actions/workflows/emscripten-build.yml"><img src="https://img.shields.io/github/actions/workflow/status/DMsuDev/vigil/emscripten-build.yml?branch=main&style=flat&label=Emscripten&logo=webassembly&logoColor=white&labelColor=1e293b" alt="Emscripten build"></a>
  <a href="https://github.com/DMsuDev/vigil/actions/workflows/integration.yml"><img src="https://img.shields.io/github/actions/workflow/status/DMsuDev/vigil/integration.yml?branch=main&style=flat&label=Integration&logo=cmake&logoColor=white&labelColor=1e293b" alt="Integration build"></a>
</p>

<p>
  <a href="https://github.com/DMsuDev/vigil/releases"><img src="https://img.shields.io/github/v/release/DMsuDev/vigil?style=flat&label=release&color=0ea5e9&labelColor=1e293b" alt="Latest release"></a>
  <a href="https://codecov.io/gh/DMsuDev/vigil"><img src="https://img.shields.io/codecov/c/github/DMsuDev/vigil?token=D5WLM6Z81R&style=flat&label=coverage&labelColor=1e293b" alt="Coverage"></a>
  <img src="https://img.shields.io/badge/C%2B%2B-17-0ea5e9?style=flat&labelColor=1e293b" alt="C++17">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-0ea5e9?style=flat&labelColor=1e293b" alt="MIT license"></a>
</p>

<p>
  <a href="#quick-start"><strong>Quick start</strong></a> &nbsp;|&nbsp;
  <a href="#features"><strong>Features</strong></a> &nbsp;|&nbsp;
  <a href="docs/guide/README.md"><strong>User guide</strong></a> &nbsp;|&nbsp;
  <a href="#examples"><strong>Examples</strong></a>
</p>
</div>

## Overview

**Vigil** is a C++ utility library that brings together common tools for application development, including structured logging, assertions, and crash handling. Its logging system is built on top of [spdlog](https://github.com/gabime/spdlog). Overall, the library serves as a shared set of utilities for my own projects.

Vigil supports **C++17 and later** on **Linux**, **Windows**, **macOS** and **WebAssembly (Emscripten)**.

<div align="center">
  <img width="740" src="docs/images/vigil-terminal.svg" alt="Vigil Console Output Demo">
</div>

## Features

<div align="center">
<a href="docs/guide/crash-handling.md"><img width="400" src="docs/images/vigil-feature-crash.svg" alt="Crash handling: Catch fatal signals and unhandled exceptions, collect a stack trace and write a crash report to disk, with or without the logging system."></a>
<a href="docs/guide/quickstart.md"><img width="400" src="docs/images/vigil-feature-logging.svg" alt="Structured logging: Named loggers, configurable levels, console and rotating file output, and asynchronous logging."></a>
<a href="docs/guide/assertions.md"><img width="400" src="docs/images/vigil-feature-assertions.svg" alt="Assertions: Catch unexpected conditions early, with a failure message, source location and stack trace."></a>
<a href="docs/guide/scoped-logging.md"><img width="400" src="docs/images/vigil-feature-scoped.svg" alt="Scoped instrumentation: See when a section of code begins and ends, and how long it takes."></a>
<a href="docs/guide/hooks.md"><img width="400" src="docs/images/vigil-feature-hooks.svg" alt="Lifecycle hooks: Forward logging events to in-app consoles, monitoring tools or automated tests."></a>
<a href="docs/guide/writing-messages.md#rate-limited-messages"><img width="400" src="docs/images/vigil-feature-rate-limiting.svg" alt="Rate limiting: Log a repeated message once, or at most once per time interval."></a>
</div>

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

Contributions are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md), then read the [development guide](docs/development.md) before opening a pull request.

## License

Vigil is licensed under the [MIT License](LICENSE).

<br>

<p align="center">
  <img src="docs/images/vigil-footer.svg" alt="Vigil Footer Banner" width="100%">
</p>
