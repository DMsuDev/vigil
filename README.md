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
[![Integration Build](https://github.com/DMsuDev/vigil/actions/workflows/integration.yml/badge.svg)](https://github.com/DMsuDev/vigil/actions/workflows/integration.yml)

</div>

## Overview

**Vigil** is a C++ logging and diagnostics library built on [spdlog](https://github.com/gabime/spdlog) that brings together three essential tools for application development: **structured logging, assertions, and crash handling**.

It provides a unified foundation for recording application events, detecting unexpected conditions, and capturing diagnostic information when failures occur.

Vigil supports **C++17 and later** on **Linux**, **Windows**, and **macOS**.

## Features

- **Structured logging:** A flexible logging system with named loggers, configurable output levels, console and rotating file output, and support for asynchronous logging. [Learn more](docs/user-guide.md#logging)
- **Lifecycle hooks:** Keep track of logging events and integrate them with in-app consoles, monitoring tools, or automated tests. [Learn more](docs/user-guide.md#lifecycle-hooks)
- **Rate limiting:** Keep repetitive messages under control with one-time and time-based logging policies. [Learn more](docs/user-guide.md#rate-limited-logging)
- **Assertions:** Catch unexpected conditions early with clear failure messages, source information, and stack traces. [Learn more](docs/user-guide.md#assertions)
- **Scoped instrumentation:** Track when code sections begin and end, including how long they take to execute. [Learn more](docs/user-guide.md#scoped-logging)
- **Crash handling:** Capture fatal signals and unhandled exceptions, collect stack traces, and generate crash reports to help investigate failures. [Learn more](docs/user-guide.md#crash-handling)

## Quick start

### 1. Add Vigil to your project

```cmake
include(FetchContent)

FetchContent_Declare(
  vigil
  GIT_REPOSITORY https://github.com/DMsuDev/vigil.git
  GIT_TAG        v0.8.2 # Pin to a release tag
  GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(vigil)
target_link_libraries(my_app PRIVATE vigil::vigil)
```

Other integration methods, including `add_subdirectory()` and installed-package (`find_package`) setups, are covered in [Getting started](docs/getting-started.md#adding-vigil-to-your-project).

### 2. Basic usage

```cpp
#include <vigil/vigil.h>

int main()
{
    vigil::LogSystemConfig config;
    config.Name = "MyApp";
    config.LogDir = "logs";

    vigil::LogSystem::Init(config);

    vigil::Info("Application started: version {}.{}", 1, 0);
    vigil::Warn("Config file not found, using defaults.");

    int value = 42;
    VIGIL_ASSERT_MSG(value > 0, "Expected a positive value, got {}", value); // No-op on release builds

    vigil::LogSystem::Shutdown();
}
```

```text
[02:52:42] [MyApp] Application started: version 1.0
[02:52:42] [MyApp] Config file not found, using defaults.
```

> [!TIP]
> Call `LogSystem::Init()` once at startup and `LogSystem::Shutdown()` before exit. Logging before `Init()` is dropped (and triggers assertions in builds with assertions enabled).

## Documentation

| Document                                   | Contents                                                                                    |
| :----------------------------------------- | :------------------------------------------------------------------------------------------ |
| [Getting started](docs/getting-started.md) | Requirements, installation, CMake options and presets, and troubleshooting                  |
| [User guide](docs/user-guide.md)           | Logging, hooks, rate limiting, assertions, scoped logging, stack traces, and crash handling |
| [Architecture](docs/architecture.md)       | Internal layers, threading model, crash pipeline, build system, and design decisions        |
| [Development](docs/development.md)         | Building, testing, CI, code style, commits, and releases                                    |

## Examples

Fully worked examples covering the library's features are available under [`examples/`](https://github.com/DMsuDev/vigil/tree/main/examples):

| Example        | Source                                                                    | Covers                                             |
| :------------- | :------------------------------------------------------------------------ | :------------------------------------------------- |
| Logging        | [`logger_example.cpp`](examples/logging/logger_example.cpp)               | Basic configuration, rate limits, and log levels   |
| Assertions     | [`assert_example.cpp`](examples/diagnostics/assert_example.cpp)           | Assertion macros, failures, and CLI dispatch       |
| Scoped logging | [`scoped_example.cpp`](examples/logging/scoped_example.cpp)               | Function scopes, nested scopes, and manual markers |
| Hooks          | [`hooks_example.cpp`](examples/logging/hooks_example.cpp)                 | Hook configuration, cleanup, and events            |
| Crash handling | [`crash_guard_example.cpp`](examples/diagnostics/crash_guard_example.cpp) | Exception capture and OS signal handling           |

> [!NOTE]
> Examples are built with `VIGIL_BUILD_EXAMPLES=ON`.

## Contributing

Contributions are welcome! Please read [CONTRIBUTING.md](https://github.com/DMsuDev/vigil/blob/main/CONTRIBUTING.md) before submitting changes.

For AI-assisted contributions, see [AGENTS.md](https://github.com/DMsuDev/vigil/blob/main/AGENTS.md).

## License

Vigil is licensed under the **MIT License**. See [LICENSE](LICENSE) for details.
