# Getting Started

This guide covers system requirements, integrating Vigil into your CMake build, configuration options, presets, and troubleshooting. For API usage and features, see the [User Guide](guide/README.md).

## Contents

- [Getting Started](#getting-started)
  - [Contents](#contents)
  - [Requirements](#requirements)
  - [Adding Vigil to Your Project](#adding-vigil-to-your-project)
    - [Option 1: FetchContent (Recommended)](#option-1-fetchcontent-recommended)
    - [Option 2: Subdirectory](#option-2-subdirectory)
    - [Option 3: Installed Package](#option-3-installed-package)
  - [Verifying Your Setup](#verifying-your-setup)
  - [CMake Options](#cmake-options)
    - [Core Library](#core-library)
    - [Warnings, Tooling \& Tests](#warnings-tooling--tests)
    - [Configuration Details](#configuration-details)
  - [CMake Presets](#cmake-presets)
  - [Troubleshooting](#troubleshooting)

## Requirements

- **Language & Build System:** C++17 or newer and CMake 3.28 or newer.
- **Platforms & Compilers:** Windows (MSVC, clang-cl), Linux (GCC 13+, Clang 18+), and macOS (Xcode Clang). Validated on x86_64 and ARM64 (32-bit x86 is experimental).
- **Dependencies:** `fmt` (exposed in public headers), `spdlog` (bundled internally), `libbacktrace` (bundled on POSIX when stack traces are enabled), system threads, and `dbghelp` on Windows.

> [!NOTE]
> On Linux and macOS, the bundled `libbacktrace` builds via `configure` and `make`, which requires a POSIX shell, `make`, and a C compiler when `VIGIL_ENABLE_STACK_TRACE=ON`.

## Adding Vigil to Your Project

Always pin to a **release tag** or a specific commit hash, as the `main` branch is under active development.

### Option 1: FetchContent (Recommended)

```cmake
include(FetchContent)

FetchContent_Declare(
  vigil
  GIT_REPOSITORY https://github.com/DMsuDev/vigil.git
  GIT_TAG        v0.9.0 # Replace with your target release tag
  GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(vigil)
target_link_libraries(my_app PRIVATE vigil::vigil)
```

> [!NOTE]
> If you pin to a commit hash instead of a tag, omit `GIT_SHALLOW TRUE` because CMake only supports shallow clones for branch and tag names.

### Option 2: Subdirectory

Vendor Vigil into your repository (for example, as a Git submodule) and include it directly:

```cmake
add_subdirectory(vendor/vigil)
target_link_libraries(my_app PRIVATE vigil::vigil)
```

`fmt` and `spdlog` are built as static libraries by default. If your project already defines `fmt::fmt` or `spdlog::spdlog` before calling `add_subdirectory`, Vigil reuses your existing targets.

### Option 3: Installed Package

Build and install Vigil once, then consume it via `find_package`:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVIGIL_INSTALL=ON
cmake --build build --parallel --config Release
cmake --install build --config Release --prefix /path/to/install
```

```cmake
find_package(Vigil CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE vigil::vigil)
```

If CMake cannot locate `VigilConfig.cmake`, pass `-DCMAKE_PREFIX_PATH="/path/to/install"` when configuring your project.

> [!IMPORTANT]
> `VIGIL_INSTALL=ON` requires a system-installed `fmt` (`VIGIL_USE_SYSTEM_FMT=ON`) because `fmt` types appear in Vigil's public headers. Install `fmt` via your package manager (`libfmt-dev`, `brew install fmt`, or `vcpkg install fmt`) so `find_package(Vigil)` can resolve `find_dependency(fmt CONFIG)`.

Pre-built static archives for Linux x64, Windows x64, and macOS ARM64 are also available on the [GitHub Releases](https://github.com/DMsuDev/vigil/releases) page along with `SHA256SUMS.txt`.

> [!NOTE]
> CMake is the recommended integration method. If you consume `Vigil.pc` via `pkg-config`, you must link `fmt` and platform libraries manually and pass `/Zc:preprocessor` on MSVC.

## Verifying Your Setup

Once linked, verify that headers, formatting, and platform utilities work as expected:

```cpp
#include <vigil/vigil.h>

int main()
{
    vigil::EnableUTF8Console();

    vigil::LogSystemConfig config;
    config.Main.Name = "MyApp";
    config.LogDir    = "logs";
    vigil::LogSystem::Init(config);

    vigil::Info("Vigil {} initialized.", vigil::version::full_string);
    VIGIL_LOG_INFO("Same message through the macro form.");

    vigil::LogSystem::Shutdown();
}
```

Next, read the [Quickstart Guide](guide/quickstart.md) to explore logging, sinks, assertions, and crash handling.

## CMake Options

Pass options during configuration using `-DOPTION=VALUE`. Options marked _"when top-level"_ default to `OFF` when Vigil is included as a subproject.

### Core Library

| Option                     | Default                                       | Description                                                                                 |
| :------------------------- | :-------------------------------------------- | :------------------------------------------------------------------------------------------ |
| `VIGIL_BUILD_SHARED`       | Value of `BUILD_SHARED_LIBS`                  | Build Vigil as a shared library instead of static.                                          |
| `VIGIL_USE_SYSTEM_FMT`     | Value of `VIGIL_INSTALL`                      | Link against a system `fmt` instead of the bundled copy (required when `VIGIL_INSTALL=ON`). |
| `VIGIL_ENABLE_STACK_TRACE` | `ON`                                          | Enable cross-platform call stack capture and symbolication.                                 |
| `VIGIL_ENABLE_ASSERTS`     | `ON` in Debug/RelWithDebInfo, `OFF` otherwise | Enable runtime assertion macros (compiled out when `OFF`).                                  |
| `VIGIL_ENABLE_SCOPED_LOG`  | `ON` in Debug/RelWithDebInfo, `OFF` otherwise | Enable RAII scoped entry/exit trace logging.                                                |
| `VIGIL_INSTALL`            | `OFF`                                         | Generate install targets, `VigilConfig.cmake`, and `Vigil.pc`.                              |

### Warnings, Tooling & Tests

| Option                        | Default             | Description                                                                                      |
| :---------------------------- | :------------------ | :----------------------------------------------------------------------------------------------- |
| `VIGIL_BUILD_WARNINGS`        | `ON` when top-level | Enable strict compiler warning suites on Vigil's targets.                                        |
| `VIGIL_WARNINGS_AS_ERRORS`    | `OFF`               | Treat compiler warnings as hard errors (`VIGIL_BUILD_WARNINGS=ON`).                              |
| `VIGIL_ENABLE_CLANG_TIDY`     | `OFF`               | Run `clang-tidy` during C++ compilation (requires Ninja or Makefiles).                           |
| `VIGIL_ENABLE_COVERAGE`       | `OFF`               | Enable code coverage instrumentation (requires `VIGIL_BUILD_TESTS=ON`).                          |
| `VIGIL_BUILD_TESTS`           | `ON` when top-level | Build Vigil's unit-test suite.                                                                   |
| `VIGIL_BUILD_EXAMPLES`        | `ON` when top-level | Build Vigil's example programs.                                                                  |
| `VIGIL_CRASH_TESTS`           | `OFF`               | Enable Vigil crash integration tests.                                                            |
| `VIGIL_CONSUMER_TESTS`        | `OFF`               | Enable CMake consumer integration tests (`FetchContent`, `add_subdirectory`, `find_package`).    |
| `VIGIL_INSTALL_TESTS_CLEANUP` | `ON` when top-level | Delete generated consumer project directories after tests run (requires `VIGIL_BUILD_TESTS=ON`). |

### Configuration Details

- **Multi-config generators:** All presets in `CMakePresets.json` use multi-config generators (`Ninja Multi-Config` or `Visual Studio 18 2026`) with `Debug` and `Release` configurations. Because `VIGIL_ENABLE_ASSERTS` and `VIGIL_ENABLE_SCOPED_LOG` are evaluated at configure time, presets set them explicitly (`ON` in `dev` and `ci`, `OFF` in `package-*`).
- **Public definitions:** `VIGIL_ENABLE_STACK_TRACE`, `VIGIL_ENABLE_ASSERTS`, `VIGIL_ENABLE_SCOPED_LOG`, `VIGIL_SHARED_LIBRARY`, and `/Zc:preprocessor` (on MSVC) propagate automatically to targets linking `vigil::vigil`.
- **Compile-time log filtering:** Define `VIGIL_ACTIVE_LOG_LEVEL` on your target (from `0` Trace to `6` Off; e.g., `VIGIL_ACTIVE_LOG_LEVEL=2` for `Info` and above) to strip `VIGIL_LOG_*` calls at compile time. See [Log Levels](guide/levels.md).

## CMake Presets

`CMakePresets.json` provides ready-made presets following `<platform>-<family>` (`windows-vs`, `windows-ninja`, `linux`, `macos`), all configured as multi-config builds (`Debug` and `Release`):

| Family            | Purpose                                                                                                          |
| :---------------- | :--------------------------------------------------------------------------------------------------------------- |
| `dev`             | Day-to-day development: unit tests, examples, assertions, and scoped logging enabled.                            |
| `dev-shared`      | Same as `dev`, building Vigil as a shared library.                                                               |
| `ci`              | Same as `dev`, with warnings as errors (plus `clang-tidy` on Ninja presets).                                     |
| `package-static`  | Install configuration with system `fmt`, static library, and no tests or examples.                               |
| `package-shared`  | Install configuration with system `fmt`, shared library, and no tests or examples.                               |
| `consumer-full`   | Runs consumer (`find_package`, `FetchContent`, `add_subdirectory`) and crash tests against an installed package. |
| `consumer-source` | Runs consumer and crash tests from source without the `find_package` test.                                       |

```bash
cmake --preset linux-dev
cmake --build --preset linux-dev-debug
ctest --preset linux-dev-debug
```

`windows-ninja-*` presets invoke `cl` via `Ninja Multi-Config` and must be run from a Visual Studio Developer shell. Build outputs go to `build/<preset>` and installs to `install/<preset>`.

## Troubleshooting

- **CMake cannot find `VigilConfig.cmake`:** Pass `-DCMAKE_PREFIX_PATH=/path/to/install` (and `-DCMAKE_TOOLCHAIN_FILE=...` if using vcpkg).
- **`find_package(Vigil)` fails to locate `fmt`:** Ensure `fmt` is installed and visible in `CMAKE_PREFIX_PATH`.
- **Fatal error: `VIGIL_INSTALL=ON requires VIGIL_USE_SYSTEM_FMT=ON`:** Installing Vigil requires a system `fmt` library because `fmt` headers are included by Vigil's public headers. Enable `-DVIGIL_USE_SYSTEM_FMT=ON` or use one of the `*-package-*` presets.
- **Preprocessor errors on MSVC (`__VA_OPT__`):** Link against `vigil::vigil` via CMake, or add `/Zc:preprocessor` manually if using `pkg-config`.
- **Stack traces show addresses without file or line numbers:** Compile with debug symbols (`-g` on GCC/Clang, or generate a `.pdb` on MSVC). Stripped binaries only resolve exported symbols or raw addresses.
- **Nothing is logged and `stderr` prints a warning:** Logging was called before `LogSystem::Init()` or after `Shutdown()`. In Debug builds, this triggers an assertion failure. See [Writing Messages](guide/writing-messages.md).
- **Broken Unicode characters on Windows:** Call `vigil::EnableUTF8Console()` before writing to `stdout`. See [Utilities](guide/utilities.md).
- **Running crash or consumer tests without presets:** When configuring manually with a multi-config generator, pass the configuration explicitly when running CTest (e.g., `ctest --test-dir build -C Release -L crash`), or use the `*-consumer-*` presets directly.
