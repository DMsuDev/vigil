# AGENTS.md

Guidance for AI coding agents working in this repository.

## Project Overview

Vigil is a C++17 logging and diagnostics library: structured logging (built on spdlog), assertions, scoped instrumentation, stack traces and crash handling. It targets Linux, Windows, macOS and WebAssembly (Emscripten). The version lives in `VERSION` (`X.Y.Z`, or `X.Y.Z-WIP` on `main`); `vigil/version.h` is generated from it at configure time.

Requirements: CMake 3.28+, a C++17 compiler (GCC 13+, Clang 18+, MSVC or Apple Clang), Ninja recommended. The first configure fetches GoogleTest, so it needs network access.

### Layout

| Path             | Contents                                                                                                |
| :--------------- | :------------------------------------------------------------------------------------------------------ |
| `include/vigil/` | Public headers. `vigil.h` is the umbrella header. `detail/` holds platform, compiler and export macros. |
| `src/`           | Implementation. `logging/detail/` wraps spdlog; `trace/detail/` has the POSIX and Win32 stack backends. |
| `tests/unit/`    | GoogleTest suite (`vigil_tests`). Sources are globbed, so a new `.cpp` needs no CMake change.           |
| `tests/crash/`   | Child processes that trigger fatal faults. Each trigger is registered in `tests/crash/CMakeLists.txt`.  |
| `tests/cmake_*`  | Consumer projects for `find_package`, `FetchContent` and `add_subdirectory`.                            |
| `examples/`      | Example programs, registered with `vigil_add_example()` in `examples/CMakeLists.txt`.                   |
| `cmake/`         | Build helpers, package config templates, and the `libbacktrace` vendor script.                          |
| `vendor/`        | Vendored `fmt`, `spdlog` and `libbacktrace`. Not our code: do not edit.                                 |
| `scripts/`       | PowerShell runners for the Windows and WSL build, test and coverage matrix.                             |
| `docs/`          | `getting-started.md`, `architecture.md`, `development.md`, and the user guide in `docs/guide/`.         |

### Architecture

- The public layer (`LogSystem`, `Logger`, `VIGIL_LOG_*` macros, assert macros, `CrashHandler`) sits on top of internal wrappers (`LoggerImpl`, `HooksRegistry`, `spd_convert`), which own the spdlog loggers and sinks.
- `spdlog` is included only under `src/` and never appears in a public header. `fmt` is the single allowed exception, because `fmt::format_string` is part of the public API.
- `LogSystem` state lives in file-level globals in `src/logging/log_system.cpp`, guarded by `g_Mutex` (recursive) and `g_LevelMutex`. Lifecycle hooks other than `OnMessage` run after the lock is released. Read the threading model in `docs/architecture.md` before touching locking.
- `include/vigil/assert.h` has separate C++17 and C++20 macro paths. Changes to macros or public headers must build under both standards.
- Crash handling runs while the process is in a bad state. Signal and exception handlers must not allocate, take locks or call non-signal-safe code; report generation belongs to the watchdog thread. See "Safety constraints" in `docs/architecture.md`.

Full design notes: `docs/architecture.md`. Day-to-day workflow: `docs/development.md`.

## Commands

Presets follow `<platform>-<family>` (`linux`, `macos`, `windows-vs`, `windows-ninja`). Build output goes to `build/<preset>/`, installs to `install/<preset>/`. `windows-ninja-*` presets must run from a Visual Studio Developer shell.

```bash
# Configure, build and test (development preset)
cmake --preset linux-dev
cmake --build --preset linux-dev-debug
ctest --preset linux-dev-debug

# Same with warnings as errors, as CI does (clang-tidy too on Ninja presets)
cmake --preset linux-ci
cmake --build --preset linux-ci-debug
ctest --preset linux-ci-debug

# Manual configure without presets
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure

# Select a suite by label, or one test by name
ctest --test-dir build -L unit
ctest --test-dir build -R "LogSystem"
./build/bin/vigil_tests --gtest_filter='*Hooks*'

# Crash and consumer suites
ctest --preset linux-consumer-full-release
```

On Windows, replace `linux` with `windows-vs` or `windows-ninja`. Other useful families: `dev-shared` (shared library), `asan`, `tsan` (Linux and macOS only), `coverage`.

PowerShell runners (Windows host, WSL for Linux):

```powershell
.\scripts\run-build-test-matrix.ps1 -Configuration Debug   # full Windows + WSL matrix
.\scripts\run-windows-build-tests.ps1 -Target All
.\scripts\run-wsl-linux-build-tests.ps1 -Target All
.\scripts\coverage.ps1 -NoOpen
```

### Formatting and linting

There is no `.clang-format`; match the surrounding code style by hand. Formatting and linting of other files run through pre-commit (whitespace, line endings, `markdownlint`, `yamlfmt`, `codespell`, `actionlint`):

```bash
pre-commit run --all-files
pre-commit run gitleaks --hook-stage manual --all-files   # secret scan
```

Static analysis: `-DVIGIL_ENABLE_CLANG_TIDY=ON` (uses `.clang-tidy`, Ninja or Makefiles only). Strict warnings: `-DVIGIL_BUILD_WARNINGS=ON -DVIGIL_WARNINGS_AS_ERRORS=ON`.

### Key CMake options

`VIGIL_BUILD_TESTS`, `VIGIL_BUILD_EXAMPLES`, `VIGIL_CRASH_TESTS`, `VIGIL_CONSUMER_TESTS`, `VIGIL_BUILD_SHARED`, `VIGIL_ENABLE_ASSERTS` and `VIGIL_ENABLE_SCOPED_LOG` (on in Debug, off in Release), `VIGIL_ENABLE_STACK_TRACE`, `VIGIL_ENABLE_ASAN`, `VIGIL_ENABLE_TSAN`, `VIGIL_ENABLE_COVERAGE`.

## Code Conventions

- Naming: `PascalCase` types and functions, `camelCase` locals, `m_` private members, `s_` and `g_` static and global state, `VIGIL_UPPER_SNAKE_CASE` macros.
- Public API in namespace `vigil`; internals in `vigil::detail` or anonymous namespaces.
- Mark exported symbols with `VIGIL_API`. Never add third-party types to public headers.
- Use `Scope<T>` for ownership and `Shared<T>` only for shared ownership. Use `VIGIL_PLATFORM_*` and `VIGIL_COMPILER_*` for platform checks.
- Write Doxygen comments on public declarations. Inline comments explain why, not what.
- When public symbols or `VIGIL_API` exports change, build and test both static (`*-dev`) and shared (`*-dev-shared`) presets.
- Unit tests that initialize `LogSystem` isolate state with `vigil::test::ScopedRegistry` or call `LogSystem::Shutdown()`.
- Fix warnings at the source. If a suppression is unavoidable, keep it narrow and explain why.

## Mandatory Agent Workflow and Skills

### Planning (`superpowers`)

- Start new features or architectural changes with `superpowers:brainstorming` to evaluate trade-offs.
- Before writing or modifying code, break the approved approach into verifiable steps with `superpowers:writing-plans`.
- Never implement without a plan.

### Debugging (`superpowers`)

- For bugs or unexpected failures, use `superpowers:systematic-debugging` to isolate the root cause before applying any fix.

### Code cleanup (`ponytail`)

- Apply `ponytail` strictly in `lite` mode.
- Never remove public API symbols, error-handling guards, edge-case checks, or technical comments that explain why a design choice was made.
- Always ask before deleting a public interface that looks unused.

### Documentation and prose (`humanizer`)

- Whenever you edit Markdown files or code documentation and comments, run `humanizer` to keep prose direct and natural.
- Never use em dashes (`—`) or en dashes (`–`). Use commas, parentheses or periods instead.
- Never alter code blocks, identifiers or doc tags (`@brief`, `@param`, `@return`, and so on) unless they disagree with the actual code.
- When public behavior changes, update `README.md`, `docs/` and the affected examples.

### Verification (`superpowers`)

- Before marking any task complete, use `superpowers:verification-before-completion`.
- Run the build with warnings as errors (a `*-ci` preset), `pre-commit run --all-files`, and the full test suite. Show the real command output; never claim a pass you did not see.

## Git and Human Review

- Never run `git commit` or `git push` unless the user explicitly asks for it in the current prompt.
- Leave all changes in the working tree so the user can review the diff first.
- When asked to commit, propose the files to stage and a Conventional Commit message, then wait for explicit confirmation before running anything. Allowed types: `feat`, `fix`, `perf`, `refactor`, `docs`, `test`, `build`, `ci`, `chore`, `style` (and `revert`, which the commit-msg hook also accepts). Use `!` or a `BREAKING CHANGE:` footer for breaking changes, and `docs(api)` for user-facing documentation that belongs in the changelog.
- Never edit `CHANGELOG.md` by hand; `git-cliff` generates it from commits.

## General Engineering Guardrails

- Keep changes atomic and minimal. One purpose per change.
- Preserve line endings and formatting from `.editorconfig` and `.gitattributes`: LF everywhere except `.bat`, `.cmd`, `.ps1` and Visual Studio project files (CRLF), UTF-8, final newline, 4-space indent for C++, 2-space for CMake, YAML and JSON.
- Never hardcode secrets, credentials or API keys.
- Do not modify `vendor/`, generated files (`build/`, `install/`, `version.h`) or `CHANGELOG.md`.
