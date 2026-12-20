# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Conventional Commits](https://www.conventionalcommits.org/) and this project adheres to [Semantic Versioning](https://semver.org/).

## [0.12.0] - 2026-12-19

### 🚀 Features

- Record the fault address of POSIX signals ([057217e](https://github.com/DMsuDev/vigil/commit/057217ea9d0dfe78e88cdf17302b27c49095a4cc))

  Fatal signals are now installed with SA_SIGINFO, and when the kernel reports a faulting address it is added to the crash report and the log. CrashInfo::reason is unchanged.

### 🐛 Bug Fixes

- Fix sink data races and lost async logs on crash ([af925eb](https://github.com/DMsuDev/vigil/commit/af925ebd34ac25d50f71b37eed084de864e4e74e))

  Changing the OnMessage hook while other threads logged mutated spdlog's unlocked sink list (TSan data races, use-after-free). The callback sink is now attached once when each logger is built and only its callback and level change.

  The shared file sink in Immediate mode now uses the thread-safe _mt variants, since concurrent writes corrupted the file.

  Crash reports and failed assertions now drain the async queue before exiting, so queued messages are no longer lost. The drain is skipped on the async worker itself.

  Adds ConcurrencyTest, an async drain test and the vigil_crash::async_log crash test; sanitizers CI now builds in Debug.

- Keep the main logger alive while SetMain or Shutdown replace it ([9d2d5f7](https://github.com/DMsuDev/vigil/commit/9d2d5f77c2ad9cd143bff2354946d5e527588229))

  Free functions and macros logged through the reference returned by Main(), which SetMain() or Shutdown() on another thread could destroy mid-call (ASan heap-use-after-free). They now log through a shared_ptr snapshot from the new detail::AcquireMain(), and Main() no longer locks the registry.

- Write a raw crash report before symbolizing ([6516764](https://github.com/DMsuDev/vigil/commit/65167642ba228688d2c0ee45a78cf70dd8b9d2ec))

  Symbolization allocates and can hang on a corrupted heap, leaving no report when the deadline kills the process. The watchdog now writes the reason and raw frame addresses first without allocating, then rewrites the same file with the symbolized trace.

- Leave std::bad_alloc catchable unless HandleAllocationFailure is set ([34e173b](https://github.com/DMsuDev/vigil/commit/34e173ba46d59212a5a5a1f7874da94a1795f5d8))

  On Windows, Install() set a new handler that turned every failed operator new into a crash, even when the application catches std::bad_alloc. The new CrashHandlerConfig overload makes it opt-in (HandleAllocationFailure, off by default) on every platform. Uncaught C++ exceptions on Windows now reach std::terminate through the CRT filter, so reports include their what().

- Allow logging from OnMessage with synchronous loggers ([00869ca](https://github.com/DMsuDev/vigil/commit/00869cac73a9bca0415c658a0f920312738cd327))

  Logging inside OnMessage re-entered the callback sink and deadlocked on its mutex (on Windows spdlog printed a resource deadlock error instead). The sink lock is now recursive and nested messages skip the callback.

- Reset log limiters on Shutdown and bound the TTL map ([db5c8fa](https://github.com/DMsuDev/vigil/commit/db5c8fa9fdbdc37a69d7b0beebb5f715c42a6fc7))

  LogOncePolicy and LogTTLPolicy kept their keys across Shutdown() and Init(), and the TTL map grew without limit. Shutdown() now clears both, and past 1024 keys the TTL policy drops expired entries.

- Enforce the report deadline without SIGALRM on POSIX ([e60a3cf](https://github.com/DMsuDev/vigil/commit/e60a3cfcd592e34d3adac64cb7b79239c22275c0))

  The deadline relied on alarm(), so an application that blocked or handled SIGALRM could leave a hung report running forever. A deadline thread started by Install() now wakes with the watchdog and ends the process after 3 seconds.

- Hand fatal signals in forked children to the previous handler ([a7e56cc](https://github.com/DMsuDev/vigil/commit/a7e56cc76454bbb0037d80abb5a9429e309edbfe))

  A forked child has no watchdog, so a crash there ended with _exit(1) and the signal was lost. The handler now restores the action saved by Install() and re-raises the signal.

- Keep the Windows error mode and print CRT reports to stderr ([fc73557](https://github.com/DMsuDev/vigil/commit/fc73557d69c0dd1a94e2df6631c263f35e9d1d9d))

  Install() overwrote the application's error mode and silenced debug CRT asserts and errors. It now adds its flags to the existing mode and sends CRT reports to stderr.

- Free the main logger name in spdlog when Init fails ([185df74](https://github.com/DMsuDev/vigil/commit/185df74c7595b1647d95989a689577041090cb62))

  If Init() failed after registering the main logger in spdlog, the name stayed taken and every later Init() failed. It is now dropped, but only when that Init() registered it. The docs also note that Shutdown() clears spdlog's whole registry.

- Keep the main logger alive in ScopedLogger ([954da72](https://github.com/DMsuDev/vigil/commit/954da72ebcc1a950d8f1ad4bfb50a19669da7fc9))

  ScopedLogger logged through the reference returned by Main(), which SetMain() or Shutdown() on another thread could destroy (ASan heap-use-after-free). Entry and exit lines now use detail::AcquireMain(), and the constructor still throws std::logic_error before Init().

### 🚜 Refactor

- Rename the config overload of Install to InstallWith ([56e0535](https://github.com/DMsuDev/vigil/commit/56e0535a8f2ec39c96fdba0b7f164400fa08a953))

  The overload added for CrashHandlerConfig made Install({}), Install({nullptr}) and &CrashHandler::Install ambiguous, which broke code that compiles with 0.11.0. The overload is not part of any release yet, so no user code depends on its old name.

### ⚡ Performance

- Allocate thread alternate signal stacks on demand ([c1462c0](https://github.com/DMsuDev/vigil/commit/c1462c0b3e1dc45d025cc8f417a7edbc89eab187))

  The alternate signal stack was a 64 KiB thread_local array, so every thread paid for it even if it never called InstallThreadAltStack(). It is now mapped on the first call and unmapped when the thread exits. Adds the thread_stack_overflow crash test.

- Look up named loggers without a temporary string in C++20 ([51b5077](https://github.com/DMsuDev/vigil/commit/51b507797425e2533974cf694e3dc8c0c388b0eb))

  With C++20 the registry uses a transparent hash, so Get(), Find(), Remove(), SetMain(), SetLevel() and Flush() no longer build a std::string from the name. C++17 keeps the previous lookup.

### 🛠️ Build System

- Exclude repository-only SVG assets from installed docs [skip ci] ([192f81c](https://github.com/DMsuDev/vigil/commit/192f81cba62b3469148b8f9baa54d9a923d6d073))

  - Exclude vigil-icon and vigil-social-banner from install(DIRECTORY docs) in src/CMakeLists.txt
  - Filter out excluded assets from file comparison tests in tests/cmake_import/CMakeLists.txt

- Export an LCOV file from the llvm-cov target ([e04a93c](https://github.com/DMsuDev/vigil/commit/e04a93cfb74561ce441bb5299f763fde36f9a963))

  Codecov cannot read the HTML report, so the Clang backend now writes coverage.info, the same file name the GCC backend uses.

### 🔧 Maintenance

- Reorganize hook configuration ([35a1ab2](https://github.com/DMsuDev/vigil/commit/35a1ab23ab5cb7a60b4d18582a8ba98b78f687bc))

  Installs the commit-msg hook by default, extends the global excludes and makes yamlfmt write LF line endings.

- Cover LogSystem calls from callback destructors ([945de81](https://github.com/DMsuDev/vigil/commit/945de81684d2a6e883b2695e1f61b85c48eba827))

  Replacing or clearing hooks destroys user callbacks while the registry lock is held, so a destructor that calls LogSystem re-enters it on the same thread. The new test fails with a plain std::mutex, and comments and docs now give this as the reason the lock is recursive.

- Allow any inline HTML in markdownlint ([542113f](https://github.com/DMsuDev/vigil/commit/542113f916e47a200e94352f56ccb156b57c8624))

  The MD033 list of allowed elements is replaced by MD033: false, so badges, centered logos and <picture> blocks need no entry per tag.

- Upload Windows coverage to Codecov ([efb9178](https://github.com/DMsuDev/vigil/commit/efb9178de26596ebc920c5a64e0853dac3bdf6db))

  Linux coverage never compiles the Windows sources. A second job measures them and both uploads are flagged by platform.

- Keep the failing operator new call in the bad_alloc triggers ([6bf91b9](https://github.com/DMsuDev/vigil/commit/6bf91b96f44720a76c9085ef9c28dbb16464f356))

  GCC 13 at -O2 removed the ::operator new call whose result was unused, so bad_alloc_handler reached __builtin_unreachable and ran into std::terminate instead of the new handler. The triggers now store the result in a volatile global, and the fall-through calls std::abort instead of VIGIL_UNREACHABLE.

- Accept SIGBUS for thread stack overflow on macOS ([433d67f](https://github.com/DMsuDev/vigil/commit/433d67fa6ceb927d5d34f3bcaf856eba22813ea8))

  macOS raises SIGBUS, not SIGSEGV, when a secondary thread hits its stack guard page. The handler already reports it correctly; only the expected reason was too narrow.

- Install LLVM 22 for the Windows coverage job ([c691a38](https://github.com/DMsuDev/vigil/commit/c691a38eefa55266ae96aaf3c0799b7903e0463d))

  The MSVC STL on windows-latest rejects the preinstalled Clang 20 (STL1000 requires Clang 22 or newer). The job now upgrades LLVM to 22.1.8 and logs which clang++ it uses.

## [0.11.0] - 2026-12-09

### 🚀 Features

- Add GitHub Actions workflow for coverage reporting ([2b59de7](https://github.com/DMsuDev/vigil/commit/2b59de7940678b9c341fc5c76dd7d51f7525b093))

- Add ASan/UBSan and TSan sanitizer instrumentation options ([4741a89](https://github.com/DMsuDev/vigil/commit/4741a89d975ce9a49da24d8b795b3b75b8850fe1))

- Embed application icon and version metadata on Windows ([a12ba48](https://github.com/DMsuDev/vigil/commit/a12ba48b13205f03008ba34966632290cbdf59c9))

  Configure a per-target .rc resource script from resources.rc.in so each example executable embeds vigil.ico and populates its Windows Explorer version properties.

### 🐛 Bug Fixes

- Add warning for coverage support on Emscripten ([083faff](https://github.com/DMsuDev/vigil/commit/083faff47ffac95a65599aa5c9169d8145afab1d))

- Ensure unit test labels are discovered by ctest ([995d0f9](https://github.com/DMsuDev/vigil/commit/995d0f9b566bfaf5308e2369c8d1ed94ddca6945))

  Escape the semicolon in gtest_discover_tests LABELS so both 'vigil' and 'unit' tags are preserved, and use POST_BUILD discovery on native builds so CTest can resolve label filters (-L unit) before test execution.

- Fix gcov counter race conditions and lcov 2.x errors ([ad04f5c](https://github.com/DMsuDev/vigil/commit/ad04f5c1d89446a2bc37f3a879daacf5eadc7dab))

  - Enable -fprofile-update=atomic for GCC in vigil_enable_coverage
  - Return early when coverage is requested on Emscripten
  - Adjust lcov capture and extract flags in coverage workflow

- Harden crash pipeline and fix trace address lookup ([2ae1827](https://github.com/DMsuDev/vigil/commit/2ae18279980989acfea289ce1c92136646781b0e))

  - Exit immediately when a crash happens in a forked child (POSIX); the watchdog thread does not exist there, so the process used to hang forever.
  - Skip the reporting deadline while a debugger is attached.
  - Format the std::terminate reason into a fixed thread_local buffer so it never allocates with an exhausted heap.
  - Resolve return addresses at pc - 1 in the POSIX stack trace backend so frames after noreturn calls map to the call site.

- Prevent unused-variable warnings when assertions are disabled ([5570c3a](https://github.com/DMsuDev/vigil/commit/5570c3a752c0fbdadb0af7f2c9142e634dd2d4f3))

  - Introduce VIGIL_INTERNAL_ASSERT_UNUSED using an unevaluated sizeof(decltype(...)) context so disabled assertion macros reference their arguments without runtime execution, side effects, or clang-tidy sizeof-expression diagnostics.
  - Update VIGIL_ASSERT, VIGIL_ASSERT_MSG, and VIGIL_VERIFY_MSG to consume format arguments safely in non-assert builds.
  - Suppress false-positive misc-use-internal-linkage diagnostic on ReportAssertFailure definition in src/assert.cpp.

- Guard scoped_example demo helpers behind VIGIL_ENABLE_SCOPED_LOG ([a2be7ab](https://github.com/DMsuDev/vigil/commit/a2be7ab4e983ed78cfed40e77bd094346ac0587c))

  - Wrap internal Demo_* helper definitions in #if defined(VIGIL_ENABLE_SCOPED_LOG) so Release builds with scoped logging disabled do not emit MSVC C4505 unreferenced static function warnings.

- Flatten sanitizer environment variables in workflow matrix ([413b2e5](https://github.com/DMsuDev/vigil/commit/413b2e59dcef6bfaec7f31aa77d3597b9af960a6))

  - Replace the invalid nested matrix.env mapping at step level with explicit ASAN_OPTIONS, UBSAN_OPTIONS, and TSAN_OPTIONS keys in .github/workflows/sanitizers.yml.

- Allow C++ exceptions to reach std::terminate on Windows ([09a9998](https://github.com/DMsuDev/vigil/commit/09a9998618e73c97f62ffd11f4a0c67427e563da))

  Clang on Windows routes unhandled exceptions thrown from noexcept functions through the structured exception filter with code 0xE06D7363 before invoking the CRT termination handler. Ignoring this exception code in OnUnhandledException lets it propagate properly to std::terminate.

- Replace __COUNTER__ with __LINE__ in scoped logging macros ([ec66260](https://github.com/DMsuDev/vigil/commit/ec66260f0d0ebc5e53b3b08f4f440f61f5841315))

  Modern Clang emits -Wc2y-extensions under -Wpedantic when expanding __COUNTER__ in C++17 mode. Using standard __LINE__ avoids compiler warnings while preserving unique variable names per line.

- Guard DeadlineSeconds to avoid unused-const-variable warning on Web ([f624b69](https://github.com/DMsuDev/vigil/commit/f624b6912a7132b08cfe3e9c0fad29d06e06bdde))

- Propagate coverage runtime link options from static targets ([9a0d776](https://github.com/DMsuDev/vigil/commit/9a0d776f354e44eb4fe97c25a43c528ac605066b))

- Throw std::bad_alloc directly in TriggerBadAlloc for cross-platform compatibility ([95f51f7](https://github.com/DMsuDev/vigil/commit/95f51f7b64e490ceecaff5f5b17d56d609016aac))

- Fix shell variable expansion and awk syntax in coverage summary ([8ca7950](https://github.com/DMsuDev/vigil/commit/8ca795073e060eefaa06993c2853f7eb2829c7da))

- Throw std::bad_alloc on non-Windows platforms in TriggerBadAlloc ([b8446d9](https://github.com/DMsuDev/vigil/commit/b8446d9c7b18ddb756259a1a406e405c4db7504a))

- Resolve caller boundary dynamically via return address ([ae33fb9](https://github.com/DMsuDev/vigil/commit/ae33fb924bbf25a41e618fa62726d3bcc8b79a83))

  Replace hard-coded frame skip offsets with caller return-address boundary matching so stack traces remain accurate under LTO, ASan, and TSan.

  - Mark StackTrace::Capture and CaptureAndFormat as noinline to preserve a stable caller frame
  - Capture caller return addresses portably, stripping ARM64 PAC bits on Clang/GCC
  - Add SliceFromBoundary helper to trim internal and sanitizer runtime frames cleanly
  - Guard POSIX headers with platform and __has_include checks and rename Windows backend to stack_trace_win32.cpp
  - Register private trace headers in CMake internal_headers file set

- Flush gcov profile counters before abrupt process exit [skip ci] ([41ba262](https://github.com/DMsuDev/vigil/commit/41ba262e9ef620de0e8be2c04c6e965f65400d3c))

  Add __gcov_dump() and __gcov_reset() to VIGIL_FLUSH_COVERAGE() under GCC coverage builds so death tests and crash handlers persist execution counters before terminating via std::abort() or _exit().

- Match nested directories recursively in lcov extraction ([b271973](https://github.com/DMsuDev/vigil/commit/b27197324cca7862cdbe9fea88da4390f2b6a698))

  - Use '**' glob patterns for src/ and include/ in lcov --extract so lcov 2.x captures nested detail/ headers and implementation files.
  - Remove stale .info files before running tests and ignore benign gcov, empty, and inconsistent warnings during capture and extraction.

### 🚜 Refactor

- Scope clang-tidy per target via explicit helpers ([ef70d30](https://github.com/DMsuDev/vigil/commit/ef70d300f7f9015499fc7c449f6a25963c29c8d6))

  Previously, setting CMAKE_CXX_CLANG_TIDY globally caused static analysis to run on third-party dependencies unless manually cleared.

  - Add vigil_configure_clang_tidy() to validate .clang-tidy and cache the command without setting CMAKE_CXX_CLANG_TIDY.
  - Add vigil_enable_clang_tidy() and apply it only to vigil, vigil_tests, and examples.
  - Disable clang-analyzer-optin.core.EnumCastOutOfRange in .clang-tidy for MSVC std::filesystem false positives.

- Isolate third-party headers as SYSTEM without overriding flags ([32ce669](https://github.com/DMsuDev/vigil/commit/32ce669efe122a8b3c1805cab8b203d19eefc869))

  Avoid MSVC warning D9025 and ensure header-only or imported dependencies have their include paths treated as system headers by compilers and clang-tidy.

  - Promote INTERFACE_INCLUDE_DIRECTORIES to SYSTEM in vigil_disable_third_party_warnings() and remove the -w and /W0 flag overrides.
  - Clear CXX_CLANG_TIDY on compiled third-party targets.
  - Apply vigil_disable_third_party_warnings() to vigil::libbacktrace and GoogleTest.

- Apply runtime sanitizers globally across the build tree ([186083a](https://github.com/DMsuDev/vigil/commit/186083afb4d3221376dbf2304fdf2f32e4cfc83e))

  Instrument static dependencies (fmt, spdlog, gtest) alongside Vigil targets so the entire build shares the same STL ABI annotations and avoids MSVC LNK2038.

  - Replace per-target vigil_enable_sanitizers() with global vigil_configure_sanitizers() before adding subdirectories.
  - Remove per-target sanitizer calls from src/ and tests/unit/.
  - Log status messages when sanitizers or code coverage are enabled.

- Remove unused internal sink helpers ([0ddbc27](https://github.com/DMsuDev/vigil/commit/0ddbc27cdbf6aefc4f939e7219d3b1597ba0740d))

  - Remove dead CallbackSink::HasCallback() method
  - Remove unused LoggerImpl::ConsoleSink() getter and member
  - Remove unused LoggerImpl::AttachSink() test helper in favor of LogHooks

- Guard stack trace formatting headers under VIGIL_ENABLE_STACK_TRACE ([07f8624](https://github.com/DMsuDev/vigil/commit/07f86247434cf79d05b1bf2862b712eab932ae81))

- Replace format string parameter with UtcFormat enum to satisfy -Wformat-nonliteral ([957dea2](https://github.com/DMsuDev/vigil/commit/957dea2e8c2e9048feaf4c838541e4a865e63108))

- Replace throwing static globals with construct-on-first-use ([2c0fa68](https://github.com/DMsuDev/vigil/commit/2c0fa68578a1cb1616ff3fa52cc14338414b4f7d))

  Move process-wide global objects into function-local static accessors to prevent uncaught exceptions before main() and re-enable clang-tidy check.

  - Wrap g_NamedLoggers in NamedLoggers() within LogSystem
  - Wrap g_State in State() within CrashHandler while keeping its intentional leak for late crashes
  - Re-enable bugprone-throwing-static-initialization in .clang-tidy

- Store leaked CrashState as a pointer in State() ([d50a625](https://github.com/DMsuDev/vigil/commit/d50a62593dbfa39c5f6007ec501b17dc3386f060))

### 🛠️ Build System

- Add ASan and TSan presets across platforms ([e2000fc](https://github.com/DMsuDev/vigil/commit/e2000fc2d2f2324646f649d28cd8587379d7c845))

  - Declare VIGIL_ENABLE_COVERAGE, VIGIL_ENABLE_ASAN, and VIGIL_ENABLE_TSAN defaults in the base configure preset.
  - Add hidden cfg-asan and cfg-tsan mixins and expose Debug/Release configure, build, and test presets for Windows Ninja (ASan), Linux (ASan + UBSan, TSan), and macOS (ASan + UBSan, TSan).

- Add automated coverage report target for Clang and GCC ([b44c4d0](https://github.com/DMsuDev/vigil/commit/b44c4d0d442a5f2a08c7541106e3ea5826328732))

  - Define VIGIL_ENABLE_COVERAGE in vigil_enable_coverage() and register a unified coverage custom target supporting llvm-cov and lcov/genhtml
  - Propagate VIGIL_ENABLE_COVERAGE to the crash consumer test subproject and relax top-level test validation for subproject builds
  - Include CTest in root CMakeLists.txt to generate DartConfiguration.tcl

- Add PowerShell runners for Windows and WSL/Linux presets ([bf44981](https://github.com/DMsuDev/vigil/commit/bf449816694e8221882966104f3d281fcefeb004))

  - Add shared runner helpers and JUnit reporting in build-test-common.ps1
  - Add matrix, Windows, WSL/Linux, and consumer crash test runners
  - Add coverage.ps1 to generate local LLVM HTML coverage reports

### 🔧 Maintenance

- Switch from gcovr to lcov for coverage reporting ([6f284d6](https://github.com/DMsuDev/vigil/commit/6f284d63f22c095e0d27f6f3e467c46494b41cdf))

- Add ASan+UBSan and TSan GitHub Actions workflow ([6ffea10](https://github.com/DMsuDev/vigil/commit/6ffea1017a050d91b0a6442a39790d14ada0777f))

- Flush LLVM profile counters before abrupt process termination ([1fb8be7](https://github.com/DMsuDev/vigil/commit/1fb8be71617cf71c714cdd074793b50e8d8c5d86))

  Death tests and crash handlers terminate child processes via std::abort(), _exit(), or TerminateProcess(), bypassing atexit handlers where Clang normally writes profile data.

  - Add VIGIL_FLUSH_COVERAGE() macro wrapping __llvm_profile_write_file() under Clang coverage builds
  - Flush coverage data in ReportAssertFailure() before calling std::abort()
  - Flush coverage data in HardExit() before terminating crashed processes

- Expand coverage for stack traces, symbol utils, and logging edge cases ([a756dab](https://github.com/DMsuDev/vigil/commit/a756dab5eaf33f5235454a3a7452507e3c5e08ef))

  - Add white-box tests for StackTrace capture, frame skipping, symbol simplification, and boilerplate trimming
  - Add unit tests for path/symbol utilities, console/debugger queries, and pre-install CrashHandler state
  - Cover SourceLocation accessors, initialized logger assertion reports, LogLevel::ToString(), invalid file sink paths, adaptive ScopedLogger timing, and uninitialized rate limiters

- Standardize on ubuntu-24.04 runners and add coverage and sanitizer presets ([cb8a74f](https://github.com/DMsuDev/vigil/commit/cb8a74fd894efa34183ea38cf718b08e59c98ca9))

  - Pin GitHub Actions Linux jobs to ubuntu-24.04 and pass generic x86-64 tuning flags in release builds
  - Add coverage and CI sanitizer presets across Windows, Linux, and macOS in CMakePresets.json

- Use linux-coverage preset and CMake coverage target ([8243d54](https://github.com/DMsuDev/vigil/commit/8243d54f3825b791d5a01da77a32461a408abd20))

- Prevent tail-call optimization and skip symbol assertions without PDB ([4ef75a9](https://github.com/DMsuDev/vigil/commit/4ef75a9a51fd261907a07a2169eef0e1238a74ce))

- Use EXPECT_DEATH_IF_SUPPORTED for Emscripten compatibility ([2fdd6f4](https://github.com/DMsuDev/vigil/commit/2fdd6f4ed9da02ede4a8eafaed9c1a47f76a5d94))

- Compare frame count instead of return addresses in FramesToSkip test [skip ci] ([e210206](https://github.com/DMsuDev/vigil/commit/e2102062cee2462c51cf3db9791d2fc16c2e9625))

- Relax frame count assertion to EXPECT_LT in FramesToSkip test ([635d301](https://github.com/DMsuDev/vigil/commit/635d301e6f18602601bffe8fb7fb0cadbfd0c23a))

- Enhance FramesToSkip test to validate inner frame omission ([cf99099](https://github.com/DMsuDev/vigil/commit/cf9909976a0376071296985138703ae47dca472f))

- Skip frame assertion under sanitizers [skip ci] ([7736af1](https://github.com/DMsuDev/vigil/commit/7736af12c064b0f8102a7b43413c0973997486c5))

- Remove static test environment init and enable sanitizer skip tests ([570e1ee](https://github.com/DMsuDev/vigil/commit/570e1ee3a21ef500ee8402af0ed31336ceee4974))

  Replace static-init GoogleTest environment registration with an explicit main() entry point and validate frame skipping under sanitizers.

  - Add custom test_main.cpp and unlink GTest::gtest_main
  - Convert kLogDir to constexpr char[] to eliminate non-trivial static storage
  - Re-enable FramesToSkipOmitsInnermostFrames under ASan and TSan builds

- Update compiler checks for caller address definition ([62992a9](https://github.com/DMsuDev/vigil/commit/62992a916e63e784cbd18764440a1333170eaada))

- Add WSL Linux coverage runner script ([981e649](https://github.com/DMsuDev/vigil/commit/981e64926f010b7af4a36aa53ac19a170d5e7335))

## [0.10.1] - 2026-12-06

### 🐛 Bug Fixes

- Correct URLs in comments for consistency ([ffc7b11](https://github.com/DMsuDev/vigil/commit/ffc7b112f7f874b75bb80a747fc70fb877214bda))

- Enable pthreads and exceptions on the vigil target ([4aedeaa](https://github.com/DMsuDev/vigil/commit/4aedeaa18919e775db75ae01bd55ed90b8e6358e))

  Vigil throws/catches exceptions and its async logging uses std::thread, but Emscripten disables both by default. Previously the flags were only applied to test builds, so consumers got broken behavior.

  - Apply -pthread and -fexceptions as PUBLIC on the vigil target
  - Build all dependencies (fmt, spdlog, GoogleTest) with the same flags
  - Add a platform guard to VigilConfig.cmake so a native package is not picked up by an Emscripten build (and vice versa)

### 🚜 Refactor

- Group options and force stack trace off on Emscripten ([a95ef64](https://github.com/DMsuDev/vigil/commit/a95ef646ed572f3e43a7822e47a3007b012d2fc9))

  Reorganize the root option declarations into labeled sections (build and packaging, features, tests, tooling) and compact the debug-default options.

  Declare VIGIL_ENABLE_STACK_TRACE with cmake_dependent_option so it is forced OFF on Emscripten, replacing the manual default and the FATAL_ERROR check.

## [0.10.0] - 2026-12-05

### 🚀 Features

- Add Emscripten and WebAssembly support ([b35bee8](https://github.com/DMsuDev/vigil/commit/b35bee86f41c1d7d70245dc7537aee9781e751b7))

  - Detect VIGIL_PLATFORM_WEB and VIGIL_ARCH_WASM and enable GCC/Clang visibility attributes
  - Default stack traces off, enforce static builds, and skip native crash tests on Emscripten
  - Adapt CrashHandler to report synchronously via std::terminate without background threads or POSIX signals
  - Configure Emscripten flags for unit tests and skip fork-based death tests on WebAssembly

- Update branch triggers to include 'dev' for all build workflows ([df4a861](https://github.com/DMsuDev/vigil/commit/df4a86103aaf5e96bef45880aaf543c2b98ab145))

- Add Emscripten build badge to README ([77db4f4](https://github.com/DMsuDev/vigil/commit/77db4f441db3166dea6a454c48dca031aab3290c))

### 🐛 Bug Fixes

- Enable Emscripten pthread and exception flags globally for tests ([8b3194b](https://github.com/DMsuDev/vigil/commit/8b3194babcc2fca12f6c77d221bcc7f0e50b14b8))

- Remove 'dev' branch from push and pull_request triggers ([67870f4](https://github.com/DMsuDev/vigil/commit/67870f480ef5db0877de685d3d6677c5693cb8d7))

### 🔧 Maintenance

- Add Emscripten build and test workflow ([3bd0258](https://github.com/DMsuDev/vigil/commit/3bd0258a8327a129d7d87cf70724a5bac2e987f5))

  - Add .github/workflows/emscripten-build.yml targeting C++17 and C++20 in Debug and Release
  - Run unit tests under Node.js via CMAKE_CROSSCOMPILING_EMULATOR

## [0.9.1] - 2026-12-05

### 🚜 Refactor

- Support per-configuration feature defaults with AUTO mode ([eb134fa](https://github.com/DMsuDev/vigil/commit/eb134fa95632c6e6632a98e15962a9bd4517af33))

  Replace configure-time boolean resolution in `vigil_option_debug_default` with a tri-state `AUTO`/`ON`/`OFF` cache string evaluated at generate time via generator expressions. This prevents debug-only defaults (such as asserts and scoped logging) from leaking into Release builds when using multi-config generators like Visual Studio or Ninja Multi-Config.

### 🛠️ Build System

- Refine vigil_option_debug_default for multi-config support [skip ci] ([4b03c2d](https://github.com/DMsuDev/vigil/commit/4b03c2d955d94757236200682a417b0e3384e2c9))

### 📚 Documentation

- Reorganize user guide and document all config structs ([2bf727a](https://github.com/DMsuDev/vigil/commit/2bf727a176d0b91ce9d54d35a91fb88d43d4958f))

  - Add a Configuration page covering LogSystemConfig, LoggerConfig, FileSinkConfig, FileOpenMode and FileCreationMode with defaults, behavior and examples.
  - Merge writing-related topics into Writing Messages: free functions vs VIGIL_LOG_* macros, Logger handles, named loggers, VIGIL_LOG_NAMED and rate-limited messages. Merge async logging into Sinks & Flushing.
  - Rewrite Quickstart as a short walkthrough, replace C++20-only designated initializers with C++17-compatible examples, and fix outdated crash handling, version and uninitialized-use descriptions.

## [0.9.0] - 2026-12-02

### 💥 Breaking Changes

- Unify main and named logger configuration ([a61227c](https://github.com/DMsuDev/vigil/commit/a61227c8dfda89145fd6b67553964e5ece7eb030))

  Replace LogConfig and flat LogSystemConfig fields with composable LoggerConfig and FileSinkConfig structs so the main logger and named loggers share the exact same configuration model.

  Additional changes:
  - Reject empty logger names in LogSystem::Create() with std::invalid_argument.
  - Change default FileCreationMode to Lazy across all file sinks.
  - Overhaul unit tests and examples with shared helpers (example_common.h, TestConfig/NamedConfig builders) and add async_example.

> ⚠️ - `LogConfig` is removed and replaced by `LoggerConfig`.
- `LogSystemConfig::Name`, `LogFile`, and `FileCreation` moved into `LogSystemConfig::Main` (`LoggerConfig`) and `FileSinkConfig`.
- `LogSystemConfig::LogDir` and `FileSinkConfig::Path` now use `std::filesystem::path` instead of `std::string`.
- Named loggers no longer create a dedicated file automatically when `LogDir` is set; a separate file sink is created only when `LoggerConfig::File` is explicitly provided.
- `LoggerConfig::AsyncQueueSize` is removed; queue size is now configured exclusively at system level via `LogSystemConfig::AsyncQueueSize`.
- `LogSystem::Create()` now throws `std::invalid_argument` if given an empty name.

### 🚀 Features

- Notify level changes through Logger::SetLevel ([11e4745](https://github.com/DMsuDev/vigil/commit/11e47451eda180ac5770c22a847721fe8200bcc5))

  - Route direct logger level updates through the lifecycle hook mechanism.
  - Apply level changes silently inside OnMessage and OnLevelChange callbacks to prevent recursive notifications and lock issues.
  - Serialize level updates and preserve the previous level in change events.
  - Add tests for callback behavior, reentrancy, exceptions, and concurrent updates.
  - Update the logging example to demonstrate the level-setting APIs.

- Support configurable file creation modes ([ad90aaf](https://github.com/DMsuDev/vigil/commit/ad90aaf2db80bb3382177d57f3a9329dbf38b4f5))

  Add immediate and lazy file creation, with per-logger overrides and global defaults. Refine lazy sink initialization and formatter propagation, and update tests and documentation.

### 🐛 Bug Fixes

- Declare fmt as a required dependency ([d3a24e1](https://github.com/DMsuDev/vigil/commit/d3a24e178c806b70c096f0f7693284c189293dac))

  Replace the unresolved `PKG_CONFIG_REQUIRES` variable with an explicit `fmt` requirement, ensuring pkg-config correctly reports Vigil's public dependency on fmt.

- Guard rate-limited policies against uninitialized LogSystem ([9b03057](https://github.com/DMsuDev/vigil/commit/9b030572c15ba6d2c5ae476e7c72bfc40f08d400))

  - Check LogSystem initialization before processing LogOnce and LogTTL.
  - Emit a one-time warning when logging is attempted before initialization.
  - Drop messages safely when the logging system is unavailable.

- Improve assertion handling ([e065ee5](https://github.com/DMsuDev/vigil/commit/e065ee5d80943b0bc46ba6aea3a3999b5877fe29))

  - Add the missing `fmt/format.h` include to make `assert.h` self-contained.
  - Mark `ReportAssertFailure` as `noinline` to keep failure handling out of assertion call sites.

- Correctly detect prerelease builds ([7697887](https://github.com/DMsuDev/vigil/commit/7697887005d7b231a086f4e24f1e083e1a8e67a5))

  - Define `VIGIL_IS_PRERELEASE` in the generated version header.
  - Explicitly set the CMake variable to `FALSE` for stable versions.
  - Clarify the `is_prerelease` documentation.

- Write report before logging ([3576d7f](https://github.com/DMsuDev/vigil/commit/3576d7f29e7ae2d3652f4aedaf25b622ec89aa9b))

  Write the crash report before logging to prevent a blocked logging mutex from causing the watchdog deadline to expire before the report is saved.

- Support macOS watchdog semaphores ([dfa5381](https://github.com/DMsuDev/vigil/commit/dfa53816920c807b3b01c009d3c8feec955128ec))

  Use named POSIX semaphores on macOS, where `sem_init()` is unavailable. Also fix the UTF-8 conversion buffer size in the Windows invalid-parameter handler.

- Prevent recursive lifecycle hook invocation ([24e18c2](https://github.com/DMsuDev/vigil/commit/24e18c2bf48866d50a186d4eb8bf0e61b1d3e3e2))

  Add per-hook, per-thread reentrancy guards for level-change, flush, and shutdown callbacks. Preserve nested operations while suppressing recursive callbacks, and cover reentrancy, exceptions, and cross-hook interactions with tests.

  Update lifecycle hook documentation and clarify crash handling, stack traces, and build architecture.

- Handle macOS crash trigger differences [skip ci] ([e555938](https://github.com/DMsuDev/vigil/commit/e555938f7a1f1d86400441fa318e9ef0ecd824ce))

  Use `std::raise(SIGILL)` on Apple ARM64 because `__builtin_trap()` generates `SIGTRAP` instead of `SIGILL`. Also accept `SIGABRT` as a valid pure virtual termination reason, matching libc++abi behavior on macOS.

- Make level changes safe during callbacks ([ed8ddcf](https://github.com/DMsuDev/vigil/commit/ed8ddcfc31c94f20b82e5f9f41b920f90d153014))

  Protect logger updates and name access with the registry mutex, and dispatch level-change hooks after releasing it to avoid lock-order inversions and allow reentrant LogSystem calls.

- Adjust cppcoreguidelines checks for special member functions ([65109fe](https://github.com/DMsuDev/vigil/commit/65109fe8390cea3554906dd01155f4164f04bbb5))

### 🚜 Refactor

- Simplify `GoogleTest` dependency setup ([14ecfa3](https://github.com/DMsuDev/vigil/commit/14ecfa399f79630140d463fe1d0e9a0db051de24))

  Remove the obsolete `VIGIL_USE_SYSTEM_LIBS` branch and consistently use FetchContent to provide GoogleTest when its target is not already available.

- Enhance documentation for lifecycle hook event structs ([0596106](https://github.com/DMsuDev/vigil/commit/059610656e8edc3303976d44067af26bbfc07ae4))

- Move platform-specific implementation to source file ([d9abef9](https://github.com/DMsuDev/vigil/commit/d9abef99276526b38ca4fad09b4ce1534b8bd7c4))

  - Replace the inline implementation in the public header with an exported function declaration.
  - Move platform-specific debugger detection and system headers into `debugger.cpp`.
  - Reduce header dependencies and keep platform-specific details out of the interface.

- Improve symbol utility naming and signature cleanup ([c7cf065](https://github.com/DMsuDev/vigil/commit/c7cf0653e3d53ab1eaca1ee376cd392f726c7d58))

  - Remove the unused FormatPathMode enum.
  - Rename the FormatFilePath parameter from `levels` to `components` for clarity.
  - Simplify Doxygen documentation and clarify string_view lifetime requirements.
  - Separate `(void)` parameter normalization from calling convention definitions.

- Remove unused hook dispatchers ([978eff8](https://github.com/DMsuDev/vigil/commit/978eff811fc8cf791a54361db86bcd7fa061df18))

  Remove obsolete dispatch methods from `HooksRegistry`; lifecycle hooks are dispatched directly through the centralized hook utilities.

- Make initialization state atomic [skip ci] ([a5e7bff](https://github.com/DMsuDev/vigil/commit/a5e7bff3463eb0b0c31b1eff4a10e9efd24fb030))

  - Replace the mutex-protected initialization flag with `std::atomic<bool>`.
  - Use acquire/release ordering for initialization state transitions.
  - Update initialization checks to use the atomic state.
  - Document thread-safety requirements for logger references and shutdown.

- Standardize examples and tests on C++17 ([d148f05](https://github.com/DMsuDev/vigil/commit/d148f0538adbdb177bbef8a96bb01b986f7955f5))

  Remove the C++20 requirement previously assigned to examples. Replace designated initializers with C++17-compatible initialization and remove redundant CMake configuration and documentation references.

- Move initialization warning to internal detail API ([90bd425](https://github.com/DMsuDev/vigil/commit/90bd425b87979a86a56c0872db02851cf32b5991))

- Improve build configuration and scope ([7f990ec](https://github.com/DMsuDev/vigil/commit/7f990ec20327bd7e39ad78b785aaca164b32aede))

  Refine CMake configuration by separating standalone build defaults from shared-library RPATH settings, preventing unintended changes to parent projects, and improving dependency validation.

  - Move GNUInstallDirs and compile commands setup after project().
  - Require system fmt when installation is enabled.
  - Clarify build option behavior and improve helper documentation.

- Isolate vendored dependency configuration ([cb30d6f](https://github.com/DMsuDev/vigil/commit/cb30d6fcd29bfd3324268f5fdf7397c9b384cf79))

  Keep dependency build settings scoped to the vendor directory, avoid overriding existing targets and cache options, and exclude third-party targets from the default build and Vigil's warning policy.

  - Ensure static dependencies are built with PIC and reuse existing fmt targets.
  - Simplify fmt and spdlog configuration.
  - Propagate pkg-config requirements to the parent scope.

### 🛠️ Build System

- Add shared build presets and update development guidelines ([f2be783](https://github.com/DMsuDev/vigil/commit/f2be783dc643c3d581384545b121d239dfdf24ac))

### 📚 Documentation

- Reorganize user guide and update docs for v0.9.0 API ([53d66d6](https://github.com/DMsuDev/vigil/commit/53d66d67b00d29e35a4dae100b91db5d3d0f856d))

  Split user-guide.md into modular pages under docs/guide/ and update all guides, architecture docs, and README examples to match the unified `LoggerConfig` and `FileSinkConfig` API.

### 🔧 Maintenance

- Improve crash validation and portability ([8007852](https://github.com/DMsuDev/vigil/commit/80078529384edd9f8ed343f9de95b192d286aba3))

  - Validate crash reports and expected reasons through CTest.
  - Include report paths and crash reasons in the consumer callback.
  - Make SIGFPE triggering portable across architectures.

- Streamline macOS and Windows build matrices ([641bb1c](https://github.com/DMsuDev/vigil/commit/641bb1cdc1e5d631b9ae47d5af2ef63bc0a55b55))

  - Restrict macOS builds to C++17 on ARM64.
  - Drop Win32 builds and retain Windows x64 coverage.

- Decouple unit tests from internal headers and spdlog ([c2597ef](https://github.com/DMsuDev/vigil/commit/c2597efb3a9661061af06e798e19eabaaf2ae1a6))

  Migrate the unit test suite to pure black-box testing against the public API after shared-library builds failed to link due to hidden internal symbols (vigil::detail::LoggerImpl).

  - Remove spdlog::spdlog link dependency and private src/ include path from tests/unit/CMakeLists.txt.
  - Replace the white-box TestSinkMt helper with a hook-based MessageRecorder and file output assertions via ReadFile().

## [0.8.2] - 2026-11-13

### 🚀 Features

- Integrate clang-tidy static analysis ([d093351](https://github.com/DMsuDev/vigil/commit/d0933512ec1fbee2b57919aefe2811ede5d12661))

  Add optional clang-tidy integration for C++ compilation and enable it in Ninja CI presets. Introduce a project-wide configuration to enforce consistent static analysis checks across the codebase.

  - Add `.clang-tidy` with selected checks, warning policies, and naming conventions.
  - Add `VIGIL_ENABLE_CLANG_TIDY` CMake option with MSVC support.
  - Enable `compile_commands.json` generation for top-level builds.
  - Restructure CMake presets around Ninja Multi-Config and Visual Studio generators.
  - Expand build and test presets to cover Debug and Release configurations.

### 🐛 Bug Fixes

- Address clang-tidy findings across the codebase ([883d502](https://github.com/DMsuDev/vigil/commit/883d502c9f07ab372498847936e94935a678253b))

  Apply Clang-Tidy recommendations and resolve related warnings across the library, examples, and tests.

  - Improve initialization, const-correctness, and type usage.
  - Clarify macro arguments and aggregate initialization.
  - Refine class declarations and synchronization primitives.
  - Add targeted NOLINT annotations for intentional patterns.
  - Add tests for default event initialization.

### 🚜 Refactor

- Consolidate build configuration helpers ([c843fe0](https://github.com/DMsuDev/vigil/commit/c843fe01f615db48e15759dab455f5d51984284f))

  Centralize CMake configuration utilities into a dedicated helpers module, simplifying project setup and removing redundant modules.

  - Move version loading and debug-default option handling into `build_helpers.cmake`.
  - Remove the standalone `vigil_version.cmake` and `debug_default_options.cmake` modules.
  - Organize CMake helpers under `cmake/helpers/`.
  - Update the main CMake configuration to use the consolidated module.

- Update usage instructions and refine checks ([810fb8f](https://github.com/DMsuDev/vigil/commit/810fb8f985866be5cd1ada987505d7dd24e07b69))

### 🛠️ Build System

- Install documentation and verify installed files ([c3c9936](https://github.com/DMsuDev/vigil/commit/c3c9936524691948090c88f33df8b13975503276))

  Include the `docs/` directory in Vigil installations and extend the CMake import tests to verify that all documentation files are installed correctly.

  - Preserve the documentation directory structure.
  - Add individual file comparison tests for the installed documentation.

### 🔧 Maintenance

- Pin runner to ubuntu-24.04 to retain clang-18 ([9fea846](https://github.com/DMsuDev/vigil/commit/9fea846bf1c432c2915e0e81737392f796b6f6f5))

  ubuntu-latest moved to Ubuntu 26.04 which dropped Clang 18.
  Pin the runner until the build is validated against a newer toolchain.

- Add C++17 to build matrix ([620ceaf](https://github.com/DMsuDev/vigil/commit/620ceaf06a76f875593ced472751b03dfbadc9b1))

## [0.8.1] - 2026-10-10

### 🚀 Features

- Warn on uninitialized logging ([98244df](https://github.com/DMsuDev/vigil/commit/98244df89763215a102b597e5b681b9c37035ae8))

  - Introduce `WarnUninitializedOnce()` to print a single stderr message when logging before initialization.
  - Refactor `VIGIL_LOG_GUARD` and `VIGIL_LOG_NAMED` macros into `do-while` blocks to handle assertion and fallback warning cleanly.

- Improve file sink error reporting and init failure cleanup ([4479ba2](https://github.com/DMsuDev/vigil/commit/4479ba2513da728267065a5a5d660f240ce31699))

### 🐛 Bug Fixes

- Improve version format validation and error messaging ([e9ae4d9](https://github.com/DMsuDev/vigil/commit/e9ae4d9af4649b87a9678434f37df3f4cc9baa2c))

## [0.8.0] - 2026-10-08

### 🚀 Features

- Added early return in Log ([6c3e7a8](https://github.com/DMsuDev/vigil/commit/6c3e7a803bbe0f0b873b36d3a82838582a477ea6))

### 🐛 Bug Fixes

- Update debug defaults for RelWithDebInfo ([14fbdaa](https://github.com/DMsuDev/vigil/commit/14fbdaa187f6c7c55a1bf00027b202b865ebadb3))

- Improve logger lifecycle and level events ([f28bffa](https://github.com/DMsuDev/vigil/commit/f28bffa981fb92a579617b813a9f152a1bb4ef2b))

  - Reset logging state when initialization fails
  - Create dedicated file sinks for custom file levels
  - Unregister the previous main logger before replacement
  - Copy logger name before invoking level-change callbacks

- Correct POSIX inline frame detection ([ac195f0](https://github.com/DMsuDev/vigil/commit/ac195f06b3f560852e950141d531a8b2efba1d91))

  Mark all resolved frames except the final one as inlined.

- Validate and propagate release tag consistently ([98c7d11](https://github.com/DMsuDev/vigil/commit/98c7d11ebc192d0a0a86db44c820eeddea814b73))

- Prevent disabling warnings for imported third-party targets ([84181e6](https://github.com/DMsuDev/vigil/commit/84181e6312f5cec9506d895152fb63c37f8fd4b4))

### 🚜 Refactor

- Centralize Debug option defaults ([d734d18](https://github.com/DMsuDev/vigil/commit/d734d1841095855f9c047403aee7447e7070105a))

  - Add reusable `vigil_option_debug_default()` helper
  - Preserve explicit cache values in Debug builds
  - Remove duplicated scoped logging default logic

- Simplify crash triggers for pure virtual and sigill ([2acffc2](https://github.com/DMsuDev/vigil/commit/2acffc298424d0bd1fd7e17500cdb9dc7596c144))

  - Trigger pure virtual call via base constructor using `VIGIL_NOINLINE`
  - Emit explicit trap instructions (`__ud2`, `__builtin_trap`) for reliable `SIGILL`

- Consolidate build options into helper functions ([0e2c60a](https://github.com/DMsuDev/vigil/commit/0e2c60a291671a388ae97c4f4d764fe5a12f5146))

  - Replace multiple individual CMake scripts with a centralized `build_helpers.cmake` module
  - Add support for code coverage (`VIGIL_ENABLE_COVERAGE`), assertion configurations, and dead-code elimination
  - Standardize compiler configuration, warning setup, and runtime dependency handling across targets

- Remove redundant WIN32_LEAN_AND_MEAN definition ([fa0276b](https://github.com/DMsuDev/vigil/commit/fa0276bc6b3de252f8bd2a9e1c308665f44e55a2))

- Modularize presets and expand build configurations ([38e4dbe](https://github.com/DMsuDev/vigil/commit/38e4dbe23e28d0a46e4ad244cb367aab09a38a6c))

### 🛠️ Build System

- Move `templates` to subfolder and fix pkg-config path ([16873e0](https://github.com/DMsuDev/vigil/commit/16873e0d7488bf968686f7622043c64061d54535))

- Move `libbacktrace` module to `cmake/vendor` ([47d519a](https://github.com/DMsuDev/vigil/commit/47d519a26732f3d7509ac85bb25b66943325647e))

  - Add `cmake/vendor` to `CMAKE_MODULE_PATH`
  - Rename `libbacktrace_vendor.cmake` to `cmake/vendor/libbacktrace.cmake`
  - Update `include()` call in `src/CMakeLists.txt`

## [0.7.0] - 2026-09-24

### 🚀 Features

- Add crash guard subsystem ([569ee0a](https://github.com/DMsuDev/vigil/commit/569ee0adfd022846f0e272058fdbf678ff04a003))

  Implement cross-platform crash handling to intercept fatal signals and
  unhandled exceptions.

### 🐛 Bug Fixes

- Add VIGIL_API export macro to CrashHandler ([d6ac584](https://github.com/DMsuDev/vigil/commit/d6ac584eb5c1ca2f6ee321f290a4c7fa315192da))

### 🛠️ Build System

- Enable crash tests in CI presets ([05be089](https://github.com/DMsuDev/vigil/commit/05be0898f70633523c87e1e57d34ace135035437))

  - Enable `VIGIL_CRASH_TESTS` in CI configure presets.
  - Specify `Debug` configuration for the `windows-dev` test preset.

### 🔧 Maintenance

- Discover unit test sources dynamically ([2bb5659](https://github.com/DMsuDev/vigil/commit/2bb565902690744a3a32f4d1f1901fae28c6216e))

- Refine integration test labels by mechanism ([a75ed09](https://github.com/DMsuDev/vigil/commit/a75ed091395b312630eff5ee71a6d243f9156afb))

- Add crash integration test harness ([9616612](https://github.com/DMsuDev/vigil/commit/9616612ad297aae2b66a26e9c154d9ed4af4df6a))

  Add a dedicated integration test suite under `tests/crash` to validate Vigil's
  crash handling infrastructure against real runtime faults.

  Key changes:
  - Option Flag: Introduce `VIGIL_CRASH_TESTS` option in the main CMake build.
  - Standalone Consumer: Build an isolated consumer executable using CTest's
    `--build-and-test` mechanism.
  - Trigger Coverage: Register individual tests for SIGSEGV, SIGABRT, SIGFPE, SIGILL,
    std::terminate, bad_alloc, pure virtual calls, and OS-specific fault triggers.

- Restructure integration workflow to include crash tests ([e58d243](https://github.com/DMsuDev/vigil/commit/e58d243741c7e09b72e1173ffe08de381fa28417))

  Rename `install-tests.yml` to `integration.yml` and update the README badge to reflect the broader test scope.

  - Consolidate consumer tests into a single `consumer` job.
  - Add a dedicated `crash` job to run the `VIGIL_CRASH_TESTS` suite.
  - Standardize CMake variables and CTest labels across platforms.

## [0.6.1] - 2026-09-10

### 🚀 Features

- Add `ToString` function for LogLevel enumeration ([3fedf5f](https://github.com/DMsuDev/vigil/commit/3fedf5f4cc9e8ac3e132d787a4481e341fa24652))

### 🚜 Refactor

- Reorganize examples directory structure and update CMake ([5eac335](https://github.com/DMsuDev/vigil/commit/5eac33568a9593282e41e64bf1497d3c178cf941))

  - Restructure example source files into `logging/` and `diagnostics/` categories.
  - Update `vigil_add_example` CMake function to take custom source paths and categories.
  - Set IDE target folder hierarchy to `Examples/<Category>`.

- Optimize scope string handling and formatting ([14448f3](https://github.com/DMsuDev/vigil/commit/14448f373b096a5b1f1f4b6ee955eb06f814f727))

  - Replace string copy with std::string_view and internal storage
  - Remove OwnedTag tag struct and simplify constructor overloads
  - Add adaptive timing format (microseconds vs milliseconds)
  - Wrap destructor logic in try/catch to guarantee noexcept

### 📚 Documentation

- Enhance Doxygen documentation in core and logging headers ([9d73bba](https://github.com/DMsuDev/vigil/commit/9d73bba0f3802e79795d9c4d30dc160066c2ee63))

## [0.6.0] - 2026-09-08

### 💥 Breaking Changes

- Rename public logging macros and preprocessor constants ([01f6309](https://github.com/DMsuDev/vigil/commit/01f6309654df6ae77c52d14d18659968e36499db))

  - Rename main convenience macros (e.g., VIGIL_INFO, VIGIL_WARN) to use the explicit VIGIL_LOG_* prefix.
  - Standardize preprocessor severity level constants from VIGIL_LOG_LEVEL_* to VIGIL_LEVEL_*.
  - Introduce a centralized VIGIL_LOG_IMPL dispatch macro leveraging `if constexpr` for compile-time filtering.

> ⚠️ The main logging macros (such as VIGIL_INFO, VIGIL_WARN, VIGIL_ERROR, etc.) now require the VIGIL_LOG_ prefix (e.g., VIGIL_LOG_INFO), and preprocessor severity constants have been renamed from VIGIL_LOG_LEVEL_* to VIGIL_LEVEL_*, breaking backward compatibility for API consumers.

### 🚀 Features

- Add lazy file sinks and per-logger async configuration ([49ad6e9](https://github.com/DMsuDev/vigil/commit/49ad6e9a9c5c9d580f0d21dde81c4ca402ce3b17))

  - Introduce `LazyFileSink` to defer physical file creation until the first log message is written
  - Extend `LogConfig` with optional `Async` and `AsyncQueueSize` overrides for individual loggers
  - Implement lazy initialization of the global `spdlog` thread pool via `EnsureAsyncThreadPool`
  - Standardize pointer allocations across the logging subsystem using custom `SmartPointers` utilities

### 🐛 Bug Fixes

- Ensure assertion header is always included for release builds ([3a67ce5](https://github.com/DMsuDev/vigil/commit/3a67ce55083f9efd06f99e6b59805e1daac8bc73))

  - Remove the `#if defined(VIGIL_ENABLE_ASSERTS)` conditional guard around `#include "vigil/assert.h"` in `log_system.h`
  - Prevent compilation errors in `Release` builds caused by missing assertion macros required by the logging system logic

- Correct VIGIL_API placement and sink type consistency in LoggerImpl ([a5f630a](https://github.com/DMsuDev/vigil/commit/a5f630a7c53cf69031bece696e1c24c3ef7070e1))

- Add debugger.h to `VIGIL_INTERNAL_HEADERS` install set ([c6769eb](https://github.com/DMsuDev/vigil/commit/c6769eb9af19566a1d49efa04bed01bcac298e10))

- Propagate CMAKE_PREFIX_PATH in cmake_import test to include existing paths ([5da908b](https://github.com/DMsuDev/vigil/commit/5da908ba9c26a38c5ee4373078237014f3833ce1))

  - On Windows, VigilConfig.cmake calls find_dependency(fmt) but the
  cmake_import consumer project had no knowledge of the vcpkg prefix,
  causing find_package to fail.

### 🚜 Refactor

- Decouple SourceLocation from std::source_location alias in C++20 ([54d2aef](https://github.com/DMsuDev/vigil/commit/54d2aefdcbcb3b32a21f4372d7af6663310622ac))

- Encapsulate LoggerImpl members and add public accessors ([4fa69b6](https://github.com/DMsuDev/vigil/commit/4fa69b61df58fb7352ac4d2d5c7374214a500160))

  - Make `m_Logger`, `m_ConsoleSink`, and `m_FileSink` private inside `LoggerImpl` to improve data hiding
  - Expose controlled getter methods (`SpdLogger()`, `FileSink()`, `ConsoleSink()`, and `Name()`)
  - Add `AttachSink()` method to `LoggerImpl` for white-box testing support

- Streamline project configuration options and dependency flow ([49e6770](https://github.com/DMsuDev/vigil/commit/49e6770f68f0f595d33d117db75bf5061a46d825))

  - Reorganize option definitions, default values, and build-type setup logic in CMakeLists.txt.
  - Add validation rule to force system fmt configuration when installation targets are enabled.
  - Optimize `vigil_copy_runtime_dependencies` to gracefully skip execution for static libraries and non-Windows targets, relying on proper RPATH configuration on UNIX platforms.

- Organize unit tests into dedicated subdirectory structure ([1cb739f](https://github.com/DMsuDev/vigil/commit/1cb739f3d1eebcce961aabb128bd22d9e089f6a2))

  - Move unit test suite configuration and source files into `tests/unit/` folder.
  - Simplify root `tests/CMakeLists.txt` to act as a test tier orchestrator via `add_subdirectory(...)`.
  - Update test discovery labels and configuration settings to cleanly separate unit testing targets.
  - Added new test for recent new features

### 🛠️ Build System

- Optimize CMake configuration structure and option management ([84ed135](https://github.com/DMsuDev/vigil/commit/84ed13547e41ac05889badc221ac1254731365db))

  - Clean up option alignments and default values for scoped logging and build flags.
  - Reorganize module inclusion paths, target grouping, and output directory layouts.

- Enhance compiler options and optimize dead-code stripping ([2e4234a](https://github.com/DMsuDev/vigil/commit/2e4234a6f4b1fa792d0d5a68b95d1bf6235fae68))

  - Add MSVC multi-processor compilation (/MP) flag to accelerate builds.
  - Implement cross-platform dead-code stripping via compile and link options for GCC, Clang, and MSVC.
  - Scope _FORTIFY_SOURCE=2 strictly to Release builds under GCC and Clang.
  - Restructure compiler options using generator expressions.

- Correct C++ standard target for example executables to C++20 ([7894d54](https://github.com/DMsuDev/vigil/commit/7894d54fe86d6ffbad68f32b73a95e6bea804282))

### 🔧 Maintenance

- Ensure complete test and example coverage in CI ([dc01926](https://github.com/DMsuDev/vigil/commit/dc01926781d820e3e154c834eabe8dd815eaffae))

- Update git-cliff action version and adjust release name format ([9839540](https://github.com/DMsuDev/vigil/commit/98395407b2289aa3abf7e6ff5b426f18efb1a58d))

- Update workflow to trigger on workflow_dispatch and improve version handling ([796ea20](https://github.com/DMsuDev/vigil/commit/796ea2095981d69ab4ea9b8572cf9d1b4738e6f7))

  - Improve `cliff.toml` configuration

- Expand and improve test suite for assertions, async, hooks, and registry ([22a64c0](https://github.com/DMsuDev/vigil/commit/22a64c02a352bceec37f6abe03455288b19302e0))

  - Add test for `VIGIL_VERIFY`, `VIGIL_ASSERT`, and related pointer/range validation macros
  - Introduce robust asynchronous logging tests verifying delivery guarantees and configuration overrides
  - Implement dedicated unit tests for all event hooks (`OnMessage`, `OnLevelChange`, `OnFlush`, `OnShutdown`)
  - Improve test helpers with `UniqueLogPath()` to guarantee test isolation and prevent file collisions

- Add consumer integration tests for install and vendoring ([ce106fb](https://github.com/DMsuDev/vigil/commit/ce106fb4a1448f3648845d948ebbaf3265fd1fd9))

  Add a new CMake test suite tier (`VIGIL_CONSUMER_TESTS`) to validate
  different ways external consumers consume the Vigil library.

  - Add options `VIGIL_CONSUMER_TESTS` and `VIGIL_INSTALL_TESTS_CLEANUP`.
  - Add test harnesses using `ctest --build-and-test` for:
    - `cmake_add_subdirectory`: Vendoring via subfolder.
    - `cmake_fetch_content`: Consumption via CMake's FetchContent.
    - `cmake_import`: Installed package lookup via `find_package(Vigil CONFIG)`.
  - Configure test fixtures and cleanup steps using CTest properties.
  - Add preset configurations in `CMakePresets.json` to facilitate integration testing.

- Add GitHub Actions workflow for install integration tests ([9e18651](https://github.com/DMsuDev/vigil/commit/9e186510506eec4d9b4c8811d44cdfb3496811b9))

- Allow non-conventional commits in changelog generation ([a6e9f32](https://github.com/DMsuDev/vigil/commit/a6e9f324e8ea66796770be76c121b97becfeecdb))

## [0.5.1] - 2026-09-04

### 🚀 Features

- Organize header files into source groups and add MSVC preprocessor as INTERFACE option ([f9d0c44](https://github.com/DMsuDev/vigil/commit/f9d0c44ea96acfb15695a3315e75e47362b8fe4f))

- Dynamic version loading from `VERSION` file ([322e48b](https://github.com/DMsuDev/vigil/commit/322e48bec0b99d9f6bb193266fdb40b1e2b82424))

  - Read raw and plain project version from a root `VERSION` file
  - Expose `VIGIL_VERSION_FULL` and `VIGIL_IS_PRERELEASE` in CMake and `version.h`
  - Add C language support to project definition
  - Configure `CMAKE_CONFIGURE_DEPENDS` to trigger re-configure on `VERSION` change

### 🔧 Maintenance

- Add pull request template and automated prerelease workflow ([85734d4](https://github.com/DMsuDev/vigil/commit/85734d450c67fe6c0f4cf42e8d08065f1bf463c4))

  - Add `.github/PULL_REQUEST_TEMPLATE.md` to guide community contributions
  - Add `.github/workflows/pre-release.yml` to generate changelogs via `git-cliff` and publish GitHub prereleases on `v*-WIP` and `v*-dev` tags
  - Update `VERSION` format to `0.5.1.WIP`

## [0.5.0] - 2026-08-31

### 🚀 Features

- Add initialization assertions and auto-create named loggers ([c809843](https://github.com/DMsuDev/vigil/commit/c809843e81a67cf2a7aca927adcebafbe186d1a4))

  - Integrate `VIGIL_ASSERT_MSG` checks across free logging functions and
    the `VIGIL_LOG_NAMED` macro to enforce `LogSystem` initialization in Debug builds.
  - Ensure silent early return in Release builds if logging APIs are called
    prior to `LogSystem::Init()`.
  - Update `VIGIL_LOG_NAMED` to automatically create non-existent named loggers
    on demand via `LogSystem::Create()`.

- Add lifecycle hooks and per-logger level overrides ([92cfd69](https://github.com/DMsuDev/vigil/commit/92cfd69a84b5f537e1376a7df9c13c3c3d368aa0))

  - Add `LogHooks` with event structures: `LogMessageEvent`, `LevelChangeEvent`, `FlushEvent`
  - Add `HooksRegistry` for thread-safe hook management with automatic propagation to new loggers
  - Add `SetLevel` for per-logger level overrides without affecting global state
  - Expose `SetHooks/ClearHooks` on `LogSystem`
  - Invoke callbacks outside mutex bounds to prevent re-entrant deadlocks

- Add demo for `LogSystem` hooks usage ([a471ea9](https://github.com/DMsuDev/vigil/commit/a471ea95d2aa512d2fd98da8406fc2b88b44becf))

- Add manual scope macros and document ScopedLogger API ([d679169](https://github.com/DMsuDev/vigil/commit/d6791694b7a81053dc28b909037de88f64ef540d))

  Expand `scoped_logger.h` with explicit level and manual block scoping macros,
  and complete the Doxygen API reference across the header.

  - Add `VIGIL_SCOPE_BEGIN` and `VIGIL_SCOPE_END` for manual block scope tracking.
  - Add explicit-level scope macros (`VIGIL_SCOPE_LOG_*`) to bypass default info level.
  - Apply `@hideinitializer` to macro definitions to suppress internal expansion clutter in Doxygen.
  - Document `stderr` fallback behavior when `LogSystem` is uninitialized or offline.

- Add `LogDir` configuration and refactor internal path handling ([10389e9](https://github.com/DMsuDev/vigil/commit/10389e9507d2c0b8652cfb28d3cddaf7dc15691c))

  Introduce configurable log output directories across `LogSystemConfig` and `LogConfig`,
  and refactor `log_system.cpp` helper organization and path resolution.

  - Add `LogDir` field to `LogSystemConfig` and `LogConfig` for explicit directory targeting.
  - Implement `ResolveLogPath` using `std::filesystem` to handle path joining and automatic directory creation.
  - Propagate global `LogDir` inheritance to custom loggers when their local `LogDir` is empty.
  - Refactor internal path helpers and sink factory signatures to take strongly-typed `std::filesystem::path`.
  - Reorganize internal anonymous namespaces and relocate `Create()` definitions

- Add debugger detection and conditional breakpoint support for `compiler_attributes.h` ([a50007f](https://github.com/DMsuDev/vigil/commit/a50007ff29200c900411c3a414dab708ccba8f4a))

  Add `IsDebuggerAttached()` utility to query process tracing state across
  Windows, Linux, and macOS. Introduce `VIGIL_DEBUGBREAK_IF_ATTACHED()` macro
  to conditionally trigger breakpoints only when an active debugger is present.

  Suppress MSVC CRT abort dialogs in `assert.cpp` during standard runs to prevent
  blocking UI prompts upon failure.

### 🐛 Bug Fixes

- Normalize path separators and clean macro expression formatting ([20ab227](https://github.com/DMsuDev/vigil/commit/20ab2273cd3066cf310f202cfa1163e59a328aef))

  - Normalize file paths using '/' separators before trimming in `FormatFilePath`,
    ensuring consistent multi-platform (Windows/Linux) location formatting.
  - Move `VIGIL_STRINGIFY` execution to outer assert macros to avoid extra
    parentheses around assertion expressions.
  - Harmonize stderr fallback formatting with the primary LogSystem critical report.

- Include `cstddef` for std::size_t on macOS ([ccdb130](https://github.com/DMsuDev/vigil/commit/ccdb1305aaefd46ee11f7f3eded46308e2be6462))

  Explicitly include `cstddef` in `debugger.h` to ensure `std::size_t`
  is declared when building on macOS with Clang.

- Replace string::ends_with with back() for C++17 compatibility ([841c842](https://github.com/DMsuDev/vigil/commit/841c842f7b56e814249f48aadf93dc056fe9e5d9))

  Replace std::string::ends_with with result.back() in SimplifySymbol
  to ensure compatibility when compiled under C++17 consuming targets.

- Initialize string fields in LogSystemConfig and LogConfig ([047f1a6](https://github.com/DMsuDev/vigil/commit/047f1a61d060a7e73f6d5ed4a88baebb1d4dbc89))

### 🚜 Refactor

- Refactor logger_example into modular demos with hooks ([f2fa173](https://github.com/DMsuDev/vigil/commit/f2fa17332c6b6503ec0b842de94a7e3ad5a7ff14))

  Refactors logger_example.cpp into modular demo functions with clear section
  banners and isolated Init/Shutdown cycles.

  - Structure code into modular `Demo_*` functions.
  - Add `Demo_LifecycleHooks` covering `SetHooks` and event handling.
  - Modernize struct initialization with C++20 designated initializers.

- Modularize ScopedLogger demonstration suite ([8c7245b](https://github.com/DMsuDev/vigil/commit/8c7245bc3b59352e2661cd520557e75137515116))

  Restructure `scoped_example.cpp` to isolate individual `ScopedLogger` features
  into dedicated demonstration functions and improve execution flow clarity.

  - Split monolithic example into modular functions (`Demo_FunctionScope`, `Demo_ManualScope`, etc.).
  - Add explicit lifecycle control (`LogSystem::Init`/`Shutdown`) per demo block.
  - Add coverage for manual `VIGIL_SCOPE_BEGIN` / `VIGIL_SCOPE_END` nesting.

- Optimize `IsRuntimeFrame` with unordered_set and clean up `Capture function` ([c4443b1](https://github.com/DMsuDev/vigil/commit/c4443b11b76168cb8cfeae2c855b2ef4d7782156))

- Streamline example runners and assert flag dispatching ([eecc422](https://github.com/DMsuDev/vigil/commit/eecc422d336a9a46059879e15094789808f66419))

  - Introduce VIGIL_EXAMPLE_INIT helper macros across examples to reduce LogSystem initialization boilerplate and standardize log output directory structure.
  - Standardize function naming in assert_example to Snake_Case.
  - Refactor argument parsing in assert_example using a structured dispatch table with terminal-flag metadata.
  - Add pre-execution CLI flag validation and warnings for conflicting terminal options.
  - Clean up main entrypoint error handling across example targets.

- Move `FileOpenMode` enum to `log_system.h` and remove `file_mode.h` ([4d0c678](https://github.com/DMsuDev/vigil/commit/4d0c67877695b5e694e225898641693aa3e17822))

- Unify stack trace backend headers and expand inline frames ([e6f648e](https://github.com/DMsuDev/vigil/commit/e6f648e6e6f1949a64dd7f9ab1232fe30112423e))

  Consolidate the platform-specific detail headers into a single internal backend header and implement inline frame expansion support for Windows and POSIX trace backends.

  - Rename `stack_trace_win.h` and delete `stack_trace_posix.h` in favor of a unified `stack_trace_backend.h` internal header selected per-platform at build time.
  - Implement inline frame resolution on Windows via `SymAddrIncludeInlineTrace` and `SymQueryInlineTrace` (DbgHelp 6.x / Win8+).
  - Support inline frame tracking on POSIX targets within `libbacktrace` callbacks and add fallback address resolution using `backtrace_symbols()`.
  - Introduce `SimplifySymbol` in `StackTrace::Format` to clean up demangled function names (lambda operators and anonymous namespaces).
  - Update internal frame bounds, pointer parameter constness, and documentation formatting across the trace subsystem.

### 🛠️ Build System

- Add hooks_example to CMakeLists and ensure C++23 standard ([0624ff4](https://github.com/DMsuDev/vigil/commit/0624ff488dd9a21fd3475fba3614e085f7c68784))

## [0.4.1] - 2026-08-24

### 🐛 Bug Fixes

- Resolve C++17 variadic pack and VERIFY stringify issues in Assert.h ([d5e24dc](https://github.com/DMsuDev/vigil/commit/d5e24dcd76dffcf8781b807b319b7a27e1236643))

  In C++17, `VIGIL_ASSERT` expanded through `VIGIL_ASSERT_MSG` into
  `VIGIL_INTERNAL_ASSERT_IMPL` with an empty `__VA_ARGS__` pack, producing
  an ill-formed `fmt::format()` call in some fmt versions.

  `VIGIL_VERIFY` was chained through `VIGIL_ASSERT`, causing `VIGIL_STRINGIFY`
  to capture the asserted expression wrapped in an extra layer of parentheses,
  resulting in `(expr)` instead of `expr` in assertion log output.

  - Add `VIGIL_INTERNAL_ASSERT_IMPL_NO_MSG` for C++17 no-message paths,
    invoking `ReportAssertFailure` directly without a variadic argument.
  - Route `VIGIL_ASSERT` (C++17) through `_NO_MSG` to avoid an empty
    `fmt::format()` call entirely.
  - Redefine `VIGIL_VERIFY` independently of `VIGIL_ASSERT` to eliminate
    the double-wrapping that corrupted `VIGIL_STRINGIFY` output.
  - C++20 path is unchanged; `__VA_OPT__` handles the empty pack case
    cleanly without requiring a separate macro variant.

- Improve early return logging in DemoEarlyReturn function ([352200e](https://github.com/DMsuDev/vigil/commit/352200e677f2dd5f15ff8d8f94c9b84d0f789529))

### 🚜 Refactor

- Remove VIGIL_API export macro from ScopedLogger ([d9a3d13](https://github.com/DMsuDev/vigil/commit/d9a3d131e16421aedaec3417949d8274d751c5bd))

  - Prevent MSVC C4251 warning caused by exporting STL members in DLL boundary
  - ScopedLogger is fully inline/RAII and does not require binary DLL symbol export

- Remove compiler-specific diagnostic pragmas from logger_impl.h ([f4c9614](https://github.com/DMsuDev/vigil/commit/f4c961410af324ea43127ef4b09e3b79da911ec3))

- Add portable warning control macros in `compiler_attributes.h`. ([4adb8db](https://github.com/DMsuDev/vigil/commit/4adb8db14ae19916c2ee6563c527592b52d3408f))

  Replace raw `#pragma` blocks throughout the codebase with a unified
  warning suppression API. Migrate `log_level.h` as first consumer.

  - Add `VIGIL_INTERNAL_PRAGMA` and `VIGIL_INTERNAL_DIAG` as internal helpers.
  - Add `VIGIL_PRAGMA_PUSH_WARNING` / `VIGIL_PRAGMA_POP_WARNING` and the `VIGIL_DISABLE_WARNING_*` family
  - Add `VIGIL_PRAGMA_PUSH_WARNING_MSVC_SILENT` (MSVC-only, `warning(push,0)`) in `compiler_attributes.h`.
  - Migrate `log_level.h` from raw `#pragma` blocks to the new macros.

### 🛠️ Build System

- Fix warning policy propagation and adopt native warning-as-error ([6242fd9](https://github.com/DMsuDev/vigil/commit/6242fd9509442c284160dfd21a27baaa20a73cdc))

  - Ensure early return when VIGIL_BUILD_WARNINGS is disabled regardless of top-level status
  - Enable -Wdocumentation diagnostic for Clang toolchains
  - Replace manual compiler flags (/WX, -Werror) with CMake 3.24+ COMPILE_WARNING_AS_ERROR property

## [0.4.0] - 2026-08-22

### 🚀 Features

- Add security policy and vulnerability reporting guidelines ([c7f5a88](https://github.com/DMsuDev/vigil/commit/c7f5a88dae92215ed7324b61df27e106f02be86e))

- Add issue templates for bug reports and feature requests ([372f45e](https://github.com/DMsuDev/vigil/commit/372f45e38463580f4a10e6f943d2043f92136561))

- Add `VIGIL_ASSERT_MSG` and fix C++17 variadic expansion ([115c9dc](https://github.com/DMsuDev/vigil/commit/115c9dcfc689a628d940462e6c8cc3f9616144d0))

  - Add explicit `VIGIL_ASSERT_MSG` and `VIGIL_VERIFY_MSG` macros for formatted assertions.
  - Remove unused `VIGIL_INTERNAL_ASSERT_HAS_MSG` macro helpers.
  - Ensure C++17 macro expansion correctly passes a single formatted `std::string_view` to `ReportAssertFailure`.
  - Update `assert_example.cpp` to match new macro signatures and adjust range check types.

### 🐛 Bug Fixes

- Cast VIGIL_ACTIVE_LOG_LEVEL to uint8_t in IsLevelActive ([8663bab](https://github.com/DMsuDev/vigil/commit/8663bab30ff5ffd89ce6afa7ee60e9816f0fb52e))

- Centralize log level gating in VIGIL_LOG_NAMED ([bffcf1b](https://github.com/DMsuDev/vigil/commit/bffcf1b36aef7e767c4dc9423391822d1353f455))

  - Update VIGIL_LOG_NAMED to use IsLevelActive instead of raw level comparison.
  - Suppress -Wtype-limits / C4296 warnings when comparing LogLevel against compile-time gates.

### 🚜 Refactor

- Relocate symbol visibility flags and remove redundant PIC setup ([c87ccbe](https://github.com/DMsuDev/vigil/commit/c87ccbea51c21804e0fad0bf3bc62a4492710bd2))

  - Move -fvisibility flags to src target configuration where API visibility is handled
  - Remove unnecessary global `POSITION_INDEPENDENT_CODE` target property

- Refactor macros and clean up scoped logger dependencies ([fa5b263](https://github.com/DMsuDev/vigil/commit/fa5b26389aa22f12151e50ded9f9eff9bd69aad2))

  Relocate signature detection and concatenation macros to their dedicated detail headers,
  eliminating redundant local macro definitions and improving internal architectural layer separation.

  - Move `VIGIL_CURRENT_FUNCTION` from `platform_detection.h` to `compiler_attributes.h`.
  - Move `VIGIL_CONCAT` and `VIGIL_CONCAT_IMPL` from `scoped_logger.h` to `preprocessor_utils.h`.
  - Update `source_location.h` and `scoped_logger.h` includes to directly target the proper headers for attributes and preprocessor tools.
  - Replace local `VIGIL_FUNC_SIG` references in `scoped_logger.h` with `VIGIL_CURRENT_FUNCTION`.

### 🛠️ Build System

- Silence `libbacktrace` vendor output and log on failure ([ebc049e](https://github.com/DMsuDev/vigil/commit/ebc049eb8724b2d1ef65735fbc9cdd310c0d76c7))

### 🔧 Maintenance

- Add FUNDING.yml to specify GitHub funding information ([630c4d3](https://github.com/DMsuDev/vigil/commit/630c4d31644231d6249c5a99cef7a8977e42e9c2))

## [0.3.1] - 2026-08-11

### 🐛 Bug Fixes

- Properly install vendored `libbacktrace` ([a263791](https://github.com/DMsuDev/vigil/commit/a263791f0669db432b631065b80336f16bed68e5))

  - Install libbacktrace alongside Vigil on POSIX platforms
  - Fix installed libbacktrace path in VigilConfig.cmake
  - Removed `stack_trace` headers from `VIGIL_INTERNAL_HEADERS`

- Update CMake command syntax for Windows to use PowerShell style ([ae6845c](https://github.com/DMsuDev/vigil/commit/ae6845c09dcb1b05169c140ac6105e9d36a2ae42))

### ◀️ Reverts

- Enforce system fmt usage when installing Vigil ([c8ec327](https://github.com/DMsuDev/vigil/commit/c8ec32740eb620be33b4817a9e7b98a635ccc84f))

- Install fmt library for Linux, macOS, and Windows in CI workflow ([678328f](https://github.com/DMsuDev/vigil/commit/678328fce21e4a0ab36752a8aa5cacc9df4bf4ad))

## [0.3.0] - 2026-08-11

### 💥 Breaking Changes

- Replace `LoggerRegistry` with `LogSystem` ([7fca087](https://github.com/DMsuDev/vigil/commit/7fca087557eee6ce6726cdda1be302f21eb9d497))

  - Reworks the logging API around `LogSystem` and updates its consumers and tests accordingly.
  - Renames the registry implementation and related test files to reflect the new architecture.

### 🚀 Features

- Add `ScopedLogger` RAII utility and scoped log macros ([5d5e0e6](https://github.com/DMsuDev/vigil/commit/5d5e0e6e881e3d09f7bb0efd4102d7f9fbfddf02))

- Add `scoped_example` to demonstrate ScopedLogger functionality ([90c9692](https://github.com/DMsuDev/vigil/commit/90c96923754cd63a3bd7c3072f99f27573c9f684))

- Add unit tests for `ScopedLogger` functionality ([7a24f1c](https://github.com/DMsuDev/vigil/commit/7a24f1cf45d7917d2b9130a9ea7e187789f7b10c))

- Improve POSIX and Windows stack trace capture with libbacktrace and DbgHelp ([2c31c97](https://github.com/DMsuDev/vigil/commit/2c31c97ed1e7df35e1e205218a8cf48316863002))

  - Added stack trace capture functionality for POSIX platforms using libbacktrace.
  - Implemented stack trace capture for Windows using DbgHelp.
  - Introduced CaptureFromAddresses method for symbolication of raw addresses.
  - Enhanced StackFrame structure to include column information and inlined frame detection.
  - Updated documentation for stack trace methods and usage examples.

### 🐛 Bug Fixes

- Fix Autotools build commands on POSIX ([2e04d8d](https://github.com/DMsuDev/vigil/commit/2e04d8df7470ad365952cb9cfd272c0a0337ef59))

- Update file permissions for configure and install-sh scripts ([e054f2e](https://github.com/DMsuDev/vigil/commit/e054f2e7528bef1b138b0889205beb40bf8b1449))

- Reorganize badge display for better visibility ([80d9fcd](https://github.com/DMsuDev/vigil/commit/80d9fcdb8e330fcd615cff0dc213f76290b44f14))

### 🚜 Refactor

- Publish assets to existing GitHub releases ([016019a](https://github.com/DMsuDev/vigil/commit/016019a8dd877c98d73eb1bf36b6d2ad090bfca0))

  - Trigger the workflow on published releases instead of tag pushes
  - Remove unnecessary fmt system dependency installation since `VIGIL_USE_SYSTEM_FMT` is disabled

### ⚡ Performance

- Update CleanFunctionSignature calling conventions ([7502e60](https://github.com/DMsuDev/vigil/commit/7502e604a2a74a499c63aa0532208115f07dc575))

  - Adjust calling conventions used by `CleanFunctionSignature`
  - Improve performance of function signature processing
  - Preserve existing signature-cleaning behavior
  - Enable `VIGIL_ENABLE_SCOPED_LOG` by default in the `base-dev` CMake preset

### 🛠️ Build System

- Add `libbacktrace` dependency for POSIX ([fd5a7c1](https://github.com/DMsuDev/vigil/commit/fd5a7c1614897c3ac6ee460742fe3351b47e3c63))

### 🔧 Maintenance

- Remove OpenSSF Scorecard workflow file ([6921bbb](https://github.com/DMsuDev/vigil/commit/6921bbb05fa39d48cca9e2972277551fb9d4ce70))

- Restrict architecture matrix to arm64 only ([ea2f28f](https://github.com/DMsuDev/vigil/commit/ea2f28fcbaebbedc975fbe22bf0a84f3ea813b6a))

### ◀️ Reverts

- Remove unsupported installation check for vendored fmt ([5f701a4](https://github.com/DMsuDev/vigil/commit/5f701a4526393d6f442bf426c7ed7f02dba7a1fd))

## [0.1.3] - 2026-08-07

### 🐛 Bug Fixes

- Specify shell for build and install steps in publish-release workflow ([afeffe9](https://github.com/DMsuDev/vigil/commit/afeffe9a752cdcfef812677a87f30a2348bfdaca))

- Add missing permissions for scorecard job in OpenSSF workflow ([30651e6](https://github.com/DMsuDev/vigil/commit/30651e6e1c50d26ebcfecea113e643ae54d500a7))

- Refine dependency management condition for system defaults ([c97e38f](https://github.com/DMsuDev/vigil/commit/c97e38fa8f57b348cafe491f12dd1340f1d22f7e))

## [0.1.2] - 2026-08-07

### 🐛 Bug Fixes

- Add Threads package dependency and update header file inclusion ([412b2f5](https://github.com/DMsuDev/vigil/commit/412b2f5826c7c50d5b6026d915e7c9427fa7a60c))

- Update Windows dependency installation on workflow and improve CMake configuration with dynamic checkout reference for version input ([c7e1913](https://github.com/DMsuDev/vigil/commit/c7e19133cfb266d7425a1fd1fc36ad81808a5cb5))

### 🚜 Refactor

- Remove unused header includes ([85aa90c](https://github.com/DMsuDev/vigil/commit/85aa90c63280745a84f9264e0e62af47caf9f901))

### 🛠️ Build System

- Add internal headers and update fmt dependency handling ([731bdfb](https://github.com/DMsuDev/vigil/commit/731bdfb8e1cfab78d751e96ca29c5015725330aa))

- Add installation rules for spdlog target ([079900b](https://github.com/DMsuDev/vigil/commit/079900b5a64368c4113598e20f6030657934a2b9))

- Skip bump version commits in changelog ([0a192db](https://github.com/DMsuDev/vigil/commit/0a192db2b49455cc319bffe0c842b5a5d63bdf30))

### 🔧 Maintenance

- Remove spdlog installation from dependency setup ([9c19202](https://github.com/DMsuDev/vigil/commit/9c1920244fc25af37a338eadb10a4866e41e0e82))

- Refactor CMake commands for improved readability and add VIGIL_INSTALL=OFF ([76687f1](https://github.com/DMsuDev/vigil/commit/76687f115b7f4d3c48cc2ad9b301a4e662cb5029))

- Update Windows build script for fix error ([ba876d1](https://github.com/DMsuDev/vigil/commit/ba876d1c81a2bdec6ccac8ee287ce265cfaf43b4))

- Add workflow_dispatch input for release version ([780ea29](https://github.com/DMsuDev/vigil/commit/780ea292e615396fb3afff0eaef93ec9855894f2))

### ◀️ Reverts

- Remove spdlog dependency from VigilConfig ([52abc01](https://github.com/DMsuDev/vigil/commit/52abc01af0b833474f80c58430e0d800a1887b8f))

## [0.1.1] - 2026-08-06

### 🐛 Bug Fixes

- Improve dependency resolution for fmt and spdlog libraries ([922106b](https://github.com/DMsuDev/vigil/commit/922106b139379a0dc73678243967cc2a7056ded9))

- Add CMAKE_PREFIX_PATH to build configuration ([69532c3](https://github.com/DMsuDev/vigil/commit/69532c395f1a2d9171927a65a790976d651d08d6))

### 🔧 Maintenance

- Remove scheduled trigger from OpenSSF Scorecard workflow ([cc77edc](https://github.com/DMsuDev/vigil/commit/cc77edc719cffbeca309a82dbe2a4c7193e2f9f4))

## [0.1.0] - 2026-08-06

### 🏗️ Project Setup

- Bootstrap project structure ([ce84d3c](https://github.com/DMsuDev/vigil/commit/ce84d3cceb881c83894e732e71c4e2188ad9c84b))

  Initialize the Vigil repository layout, CMake build system, and
  development environment.

  This commit includes:
  - CMake build system, presets, and package installation rules
  - Formatting, linting, and pre-commit tooling
  - Vendored third-party dependencies (fmt, spdlog)
  - Initial CI workflows and repository metadata

  No core library features are included in this commit.

### 🚀 Features

- Introduce compiler abstraction and core utilities ([3a77264](https://github.com/DMsuDev/vigil/commit/3a772645e5f44a435805d1173b08bd013de6973a))

  Establish the foundational infrastructure for Vigil by introducing
  cross-platform compiler detection, attribute abstractions, and common
  core utilities.

  - detail: add platform detection, compiler feature detection, attribute
    abstractions, preprocessor helpers, and symbol visibility macros.
  - core: add smart pointer aliases, source_location wrapper, and file
    open mode definitions.

- Implement core logger system and spdlog wrapper ([2afb860](https://github.com/DMsuDev/vigil/commit/2afb8600ed7fb0718d6f243b6894b96a3396cbde))

  - Added Logger and LoggerRegistry APIs to manage logging functionality.
  - Implement the spdlog-based logging backend
  - Introduce log levels and file modes

- Add log limiting policies to prevent log spam ([35c4769](https://github.com/DMsuDev/vigil/commit/35c476984e25995b8d93affe9f442408904094df))

- Add UTF-8 console configuration utilities for Windows ([90e82b1](https://github.com/DMsuDev/vigil/commit/90e82b1754abe5692b20d43b2954fdb2f28b06c6))

- Add assertion macros with logging and source-location capture ([2777a49](https://github.com/DMsuDev/vigil/commit/2777a49881840fccb7df40b9ddf13c8bae662c38))

- Replace meta example with logging and assertion examples ([6c0d413](https://github.com/DMsuDev/vigil/commit/6c0d4131c617f769bf4654b2a30846296fba9e3e))

- Enhance CMake presets for development and packaging configurations ([f330b33](https://github.com/DMsuDev/vigil/commit/f330b33f573ed74e02047540214e96452ae735f7))

### 🚜 Refactor

- Add internal path formatting and signature cleaning helpers ([5064d83](https://github.com/DMsuDev/vigil/commit/5064d839e3e3f9670742284a4cccefce8a5aeba6))

### 🛠️ Build System

- Add runtime dependency helper on Windows and update cliff config ([3f4bd95](https://github.com/DMsuDev/vigil/commit/3f4bd954b325f22bae285a045f038bd29c02f19a))

### 🔧 Maintenance

- Add unit tests for logging functionality and test suite configuration ([a424ba3](https://github.com/DMsuDev/vigil/commit/a424ba327dfe1a5e70fdbfea8210a640b8d9adbd))

- Add unit tests for assertion macros with logging integration ([4af832c](https://github.com/DMsuDev/vigil/commit/4af832cf235e372fe027f85dcf8fe23a9e9d4bff))

- Add CI workflows for Linux, macOS, Windows builds and security analysis ([c4fbfb8](https://github.com/DMsuDev/vigil/commit/c4fbfb8071718d8c36e6eadfb4c392b0ac552c37))

<!-- generated by git-cliff -->
