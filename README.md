<div align="center">
  <img width="740" src="docs/images/vigil-logo.svg" alt="Vigil, spelled by the lit windows of a building at night">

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

**Vigil** is a C++ library that helps you see what your program was doing, especially when it fails. A crash handler records fatal signals and unhandled exceptions with a stack trace and a report on disk. Structured logging (built on [spdlog](https://github.com/gabime/spdlog)), assertions and scoped timing cover the rest of the run. It is also the shared set of utilities behind my own projects.

<div align="center">
  <img width="740" src="docs/images/vigil-terminal.svg" alt="Vigil console output demo">
</div>

## Features

<table>
  <tr>
    <td align="center" valign="top" width="33%"><a href="docs/guide/crash-handling.md"><img src="docs/images/vigil-feature-crash.svg" width="250" alt=""><br><b>Crash handling</b></a><br><sub>Saves a crash report with a stack trace before the process dies.</sub><br><br></td>
    <td align="center" valign="top" width="33%"><a href="docs/guide/quickstart.md"><img src="docs/images/vigil-feature-logging.svg" width="250" alt=""><br><b>Structured logging</b></a><br><sub>Each subsystem can have its own logger, level and file.</sub><br><br></td>
    <td align="center" valign="top" width="33%"><a href="docs/guide/assertions.md"><img src="docs/images/vigil-feature-assertions.svg" width="250" alt=""><br><b>Assertions</b></a><br><sub>A failed check shows the expression, its location and the stack trace.</sub><br><br></td>
  </tr>
  <tr>
    <td align="center" valign="top" width="33%"><a href="docs/guide/scoped-logging.md"><img src="docs/images/vigil-feature-scoped.svg" width="250" alt=""><br><b>Scoped instrumentation</b></a><br><sub>One macro logs how long a function or block takes.</sub><br><br></td>
    <td align="center" valign="top" width="33%"><a href="docs/guide/hooks.md"><img src="docs/images/vigil-feature-hooks.svg" width="250" alt=""><br><b>Lifecycle hooks</b></a><br><sub>Run your own code on each message, level change, flush or shutdown.</sub><br><br></td>
    <td align="center" valign="top" width="33%"><a href="docs/guide/writing-messages.md#rate-limited-messages"><img src="docs/images/vigil-feature-rate-limiting.svg" width="250" alt=""><br><b>Rate limiting</b></a><br><sub>Write a repeated message once, or at most once per interval.</sub><br><br></td>
  </tr>
</table>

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

The [Getting started](docs/getting-started.md#adding-vigil-to-your-project) guide covers other ways to integrate Vigil and its CMake options.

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

**Console output:**

```text
[02:52:42] [MyApp] Application started: version 1.0
[02:52:42] [MyApp] Config file not found, using defaults.
[02:52:42] [MyApp] Listening on port 8080
```

> [!TIP]
> Call `LogSystem::Init()` once at startup and `LogSystem::Shutdown()` before exit. Free functions and `VIGIL_LOG_*` macros are equivalent. See [Writing Messages](docs/guide/writing-messages.md) and [Configuration](docs/guide/configuration.md).

## Documentation

| Document                                   | Contents                                                                                                               |
| :----------------------------------------- | :--------------------------------------------------------------------------------------------------------------------- |
| [Getting started](docs/getting-started.md) | Requirements, installation, CMake options, and troubleshooting                                                         |
| [User guide](docs/guide/README.md)         | Quickstart, configuration, logging, hooks, rate limiting, assertions, scoped logging, stack traces, and crash handling |
| [Architecture](docs/architecture.md)       | Internal layers, threading model, crash pipeline, build system, and design decisions                                   |
| [Development](docs/development.md)         | Building, testing, CI, code style, commits, and releases                                                               |

## Examples

The programs in [`examples/`](examples/) show each feature in a working build:

| Example        | Source                                                                    | Covers                                               |
| :------------- | :------------------------------------------------------------------------ | :--------------------------------------------------- |
| Crash handling | [`crash_guard_example.cpp`](examples/diagnostics/crash_guard_example.cpp) | Exception capture and OS signal handling             |
| Logging        | [`logger_example.cpp`](examples/logging/logger_example.cpp)               | Basic configuration, file sinks, rate limits, levels |
| Async logging  | [`async_example.cpp`](examples/logging/async_example.cpp)                 | Call-site latency, queue draining, mixed sync/async  |
| Assertions     | [`assert_example.cpp`](examples/diagnostics/assert_example.cpp)           | Assertion macros, failures, and CLI dispatch         |
| Scoped logging | [`scoped_example.cpp`](examples/logging/scoped_example.cpp)               | Function scopes, nested scopes, and manual markers   |
| Hooks          | [`hooks_example.cpp`](examples/logging/hooks_example.cpp)                 | Hook configuration, cleanup, and events              |

> [!NOTE]
> Examples are built with `VIGIL_BUILD_EXAMPLES=ON`.

## Contributing

Contributions are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md), then read the [development guide](docs/development.md) before opening a pull request.

## License

Vigil is licensed under the [MIT License](LICENSE).

<br>

<p align="center">
  <img src="docs/images/vigil-footer.svg" alt="Thanks for watching over your code with Vigil" width="100%">
</p>
