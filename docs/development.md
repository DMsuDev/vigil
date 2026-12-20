# Development

Everything required to work on Vigil day to day: building, testing, static analysis, code style, commits, and releases. For internal design details, see [Architecture](architecture.md); for contribution guidelines, see [CONTRIBUTING.md](../CONTRIBUTING.md).

## Contents

- [Development](#development)
  - [Contents](#contents)
  - [Prerequisites](#prerequisites)
  - [Building](#building)
    - [CMake Presets](#cmake-presets)
    - [Build Checks for Contributors](#build-checks-for-contributors)
  - [Testing](#testing)
    - [Testing Guidelines](#testing-guidelines)
    - [PowerShell Runners](#powershell-runners)
  - [Static Analysis and Warnings](#static-analysis-and-warnings)
  - [Code Style](#code-style)
  - [Pre-Commit Hooks](#pre-commit-hooks)
  - [Commits and Changelog](#commits-and-changelog)
  - [Wiki](#wiki)
  - [Versioning and Releases](#versioning-and-releases)

## Prerequisites

- **Core tools:** CMake 3.28+ and a C++17 compiler (GCC 13+, Clang 18+, MSVC, or Apple Clang).
- **Ninja (recommended):** Required for `compile_commands.json` and `clang-tidy`.
- **Platform build tools:** POSIX shell, `make`, and a C compiler on Linux/macOS (for `libbacktrace`); Visual Studio C++ workload on Windows (use a Developer shell for `windows-ninja-*` presets).
- **Script helpers:** PowerShell 5.1+ on Windows. WSL is required for the Linux runners. Windows coverage requires `clang++`, `llvm-profdata`, and `llvm-cov`; WSL coverage requires GCC, `gcov`, `lcov`, and `genhtml`.
- **Optional:** [pre-commit](https://pre-commit.com) and [git-cliff](https://git-cliff.org).
- **Network access:** Needed on first configure to fetch GoogleTest via `FetchContent`.

## Building

Use a preset from `CMakePresets.json` (see [CMake Presets](#cmake-presets)):

```bash
cmake --preset linux-dev
cmake --build --preset linux-dev-debug
ctest --preset linux-dev-debug
```

Or configure manually:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### CMake Presets

`CMakePresets.json` provides ready-made presets following `<platform>-<family>` (`windows-vs`, `windows-ninja`, `linux`, `macos`), all configured as multi-config builds (`Debug` and `Release`):

| Family            | Purpose                                                                                                                            |
| :---------------- | :--------------------------------------------------------------------------------------------------------------------------------- |
| `dev`             | Day-to-day development: unit tests and examples. Assertions and scoped logging follow the per-configuration default (on in Debug). |
| `dev-shared`      | Same as `dev`, building Vigil as a shared library.                                                                                 |
| `ci`              | Same as `dev`, with warnings as errors (plus `clang-tidy` on Ninja presets).                                                       |
| `package-static`  | Install configuration with system `fmt`, static library, and no tests or examples.                                                 |
| `package-shared`  | Install configuration with system `fmt`, shared library, and no tests or examples.                                                 |
| `consumer-full`   | Runs consumer (`find_package`, `FetchContent`, `add_subdirectory`) and crash tests against an installed package.                   |
| `consumer-source` | Runs consumer and crash tests from source without the `find_package` test.                                                         |
| `asan`            | AddressSanitizer and UndefinedBehaviorSanitizer with unit tests.                                                                   |
| `tsan`            | ThreadSanitizer with unit tests on Linux and macOS.                                                                                |
| `coverage`        | LLVM/GCC coverage instrumentation; Windows Ninja also builds the `coverage` target.                                                |

Presets do not set `VIGIL_ENABLE_ASSERTS` or `VIGIL_ENABLE_SCOPED_LOG`, so each configuration keeps its own default (see [Configuration Details](getting-started.md#configuration-details)).

```bash
cmake --preset linux-dev
cmake --build --preset linux-dev-debug
ctest --preset linux-dev-debug
```

`windows-ninja-*` presets invoke `cl` via `Ninja Multi-Config` and must be run from a Visual Studio Developer shell. Build outputs go to `build/<preset>` and installs to `install/<preset>`.

### Build Checks for Contributors

- Verify both **static** (`*-dev`) and **shared** (`*-dev-shared`) builds and unit tests whenever you modify public symbols or `VIGIL_API` exports.
- Test under both **C++17** (`-DCMAKE_CXX_STANDARD=17`) and **C++20** when changing macros or public headers, as `assert.h` has distinct implementations per standard.

## Testing

| Suite    | CMake Option              | Location        | Description                                                                         |
| :------- | :------------------------ | :-------------- | :---------------------------------------------------------------------------------- |
| Unit     | `VIGIL_BUILD_TESTS=ON`    | `tests/unit/`   | GoogleTest suite covering logging, hooks, assertions, and utilities.                |
| Crash    | `VIGIL_CRASH_TESTS=ON`    | `tests/crash/`  | Child processes that trigger fatal faults and verify crash report generation.       |
| Consumer | `VIGIL_CONSUMER_TESTS=ON` | `tests/cmake_*` | End-to-end projects testing `FetchContent`, `add_subdirectory`, and `find_package`. |

Run specific suites using CTest labels:

```bash
ctest --test-dir build -L unit
ctest --test-dir build -L crash
ctest --test-dir build -L install
```

### Testing Guidelines

- Test observable behavior through the public API, callbacks, and output files rather than implementation details or private sinks.
- Unit tests that initialize `LogSystem` must isolate state via `vigil::test::ScopedRegistry` (or call `LogSystem::Shutdown()` before exiting) so tests remain independent.
- Crash test cases expect non-zero exit codes (`WILL_FAIL`); add new crash triggers in `tests/crash/` and register them in `tests/crash/CMakeLists.txt`.
- To run crash and consumer suites locally, use the `*-consumer-full` or `*-consumer-source` presets (e.g., `ctest --preset linux-consumer-full-release`). If configuring manually with a multi-config generator, pass `-C Debug` or `-C Release` to `ctest`.
- Enable coverage instrumentation with `-DVIGIL_ENABLE_COVERAGE=ON` (requires `VIGIL_BUILD_TESTS=ON`). The `coverage` target writes an HTML report to `coverage-report/` and an LCOV file, `coverage.info`, in the build directory.

### PowerShell Runners

The scripts under `scripts/` coordinate CMake presets and keep logs and JUnit
reports under `build/test-matrix/`. Run them from PowerShell on Windows; the
Linux scripts invoke WSL and select Clang or GCC inside the Linux environment.

```powershell
# Complete Windows and WSL/Linux matrix.
.\scripts\run-build-test-matrix.ps1 -Configuration Debug

# Windows static, shared, and Ninja ASan builds.
.\scripts\run-windows-build-tests.ps1 -Target All

# WSL/Linux ASan + UBSan and the regular TSan preset.
.\scripts\run-wsl-linux-build-tests.ps1 -Target All

# Consumer crash tests using linux-consumer-source.
.\scripts\run-wsl-linux-crash-tests.ps1 -Configuration Release

# Configure windows-ninja-coverage and generate the HTML report.
.\scripts\coverage.ps1 -NoOpen

# Configure linux-coverage in WSL and generate the HTML report.
.\scripts\run-wsl-linux-coverage.ps1 -NoOpen
```

Use `-Help` on any `run-*.ps1` script for its targets and options. The matrix
runners continue after individual failures and exit non-zero if any configure,
build, or test phase fails.

## Static Analysis and Warnings

- `VIGIL_BUILD_WARNINGS=ON` enables strict compiler warnings on Vigil's targets (`VIGIL_WARNINGS_AS_ERRORS=ON` in CI).
- `VIGIL_ENABLE_CLANG_TIDY=ON` runs `clang-tidy` during C++ compilation using `.clang-tidy` (requires Ninja or Makefiles).
- Fix underlying issues rather than suppressing warnings. If a suppression is unavoidable, keep its scope minimal and document why.

## Code Style

| Element                 | Convention                                                                  |
| :---------------------- | :-------------------------------------------------------------------------- |
| Types and functions     | `PascalCase`                                                                |
| Local variables         | `camelCase`                                                                 |
| Private members         | `m_` prefix (`m_Name`)                                                      |
| Static and global state | `s_` and `g_` prefixes (`g_Mutex`)                                          |
| Constants               | `constexpr` over macros; match surrounding naming                           |
| Macros                  | `VIGIL_UPPER_SNAKE_CASE`, prefixed, parenthesized arguments                 |
| Namespaces              | Public API in `vigil`; internals in `vigil::detail` or anonymous namespaces |
| Ownership               | `Scope<T>` by default; `Shared<T>` only for shared ownership                |
| Platform checks         | `VIGIL_PLATFORM_*` and `VIGIL_COMPILER_*` macros                            |
| Language                | All code, comments, docs, and commits in English                            |

Additional rules:

- Mark exported symbols with `VIGIL_API` and never introduce third-party types into public headers (beyond existing `fmt` usage).
- Write Doxygen comments on public declarations and focus inline comments on _why_, not _what_.

## Pre-Commit Hooks

`.pre-commit-config.yaml` enforces formatting, `markdownlint`, `codespell`, `actionlint`, Conventional Commits, and secret scanning (`gitleaks`):

```bash
pip install pre-commit
pre-commit install --install-hooks
pre-commit install --hook-type commit-msg
pre-commit run --all-files
```

Run `pre-commit` before opening a pull request, especially when modifying files under `docs/`.

## Commits and Changelog

Vigil uses [Conventional Commits](https://conventionalcommits.org), and `CHANGELOG.md` is generated automatically via `git-cliff` (`cliff.toml`).

```text
<type>(<optional scope>): <short imperative summary>

<optional body: explain why, not what>

<optional footer: BREAKING CHANGE: ..., Closes #123>
```

| Type       | Purpose                                    | Included in Changelog |
| :--------- | :----------------------------------------- | :-------------------- |
| `feat`     | New feature                                | Yes                   |
| `fix`      | Bug fix                                    | Yes                   |
| `perf`     | Performance improvement                    | Yes                   |
| `refactor` | Code restructuring without behavior change | Yes                   |
| `docs`     | Documentation updates                      | Only `docs(api)`      |
| `test`     | Test additions or updates                  | Maintenance           |
| `ci`       | CI workflow changes                        | Maintenance           |
| `chore`    | Tooling and maintenance                    | Maintenance           |

Indicate breaking changes with `!` (`feat(api)!: ...`) or a `BREAKING CHANGE:` footer. Use `docs(api)` for documentation updates relevant to end users; general `docs:` commits are omitted from release notes.

## Wiki

The `publish-wiki` workflow copies `docs/getting-started.md` and `docs/guide/` to the GitHub wiki on every push to `main` that changes them. Edit the files under `docs/`, because changes made in the wiki are overwritten. If you rename or delete a page, remove the old one from the wiki by hand.

## Versioning and Releases

Vigil follows [Semantic Versioning](https://semver.org) with `VERSION` as the single source of truth (`X.Y.Z` for releases, `X.Y.Z-WIP` on `main`). `vigil/version.h` is generated automatically at configure time.

1. Ensure `main` passes all CI checks.
2. Remove `-WIP` from `VERSION`, update `CHANGELOG.md` with `git-cliff`, and merge to `main`.
3. Tag and publish a GitHub Release as `vX.Y.Z` (triggers `publish-release` to build archives and `SHA256SUMS.txt`).
4. Bump `VERSION` to the next `X.Y.Z-WIP` cycle.
