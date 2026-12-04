# Utilities

Alongside logging and diagnostics, `<vigil/vigil.h>` includes a few lightweight helpers for cross-platform applications.

## UTF-8 Console Support

On Windows, the console defaults to legacy code pages that corrupt Unicode characters. Call `EnableUTF8Console()` once at startup before printing to `stdout` to switch both input and output code pages to UTF-8 (on Linux and macOS it is a no-op that returns `true`):

```cpp
if (!vigil::EnableUTF8Console())
    std::fprintf(stderr, "Unicode output may not display correctly.\n");
```

## Version Information

`<vigil/version.h>` (included automatically by `<vigil/vigil.h>`) exposes Vigil's version both to the preprocessor and as `constexpr` variables under `vigil::version`:

```cpp
#if VIGIL_VERSION_AT_LEAST(0, 8, 0)
    // Use APIs introduced in 0.8.0 or newer
#endif

if constexpr (vigil::version::is_prerelease)
    vigil::Info("Running pre-release build {}", vigil::version::full_string);
```

- **Preprocessor macros:** `VIGIL_VERSION_MAJOR`, `VIGIL_VERSION_MINOR`, `VIGIL_VERSION_PATCH`, `VIGIL_VERSION` (packed integer, `major*10000 + minor*100 + patch`), `VIGIL_VERSION_STRING` (e.g., `"0.9.1"`), `VIGIL_VERSION_FULL` (includes the `-WIP` suffix on pre-releases), `VIGIL_VERSION_ENCODE(maj, min, pat)`, `VIGIL_VERSION_AT_LEAST(maj, min, pat)`, and `VIGIL_IS_PRERELEASE` (defined only on `-WIP` builds).
- **`constexpr` equivalents:** `vigil::version::major`, `minor`, `patch`, `value`, `string`, `full_string`, `is_prerelease`, and the functions `vigil::version::encode(maj, min, pat)` and `vigil::version::at_least(maj, min, pat)`.

## Smart Pointer Aliases

`vigil/core/smart_pointers.h` provides concise ownership aliases used throughout the library:

- `vigil::Scope<T>` (`std::unique_ptr<T>`), created with `vigil::CreateScope<T>(...)`.
- `vigil::Shared<T>` (`std::shared_ptr<T>`), created with `vigil::CreateShared<T>(...)`.

## Source Locations

`vigil::SourceLocation` captures a file path, line number, and function name (`file_name()`, `line()`, `column()`, `function_name()`). Use `VIGIL_CURRENT_LOC()` to record the current call site (backed by `std::source_location` in C++20 and compiler intrinsics in C++17, where `column()` always returns `0`):

```cpp
const vigil::SourceLocation loc = VIGIL_CURRENT_LOC();
vigil::Info("{}:{} in {}", loc.file_name(), loc.line(), loc.function_name());
```

---

Previous: [Crash Handling](crash-handling.md) | [Back to Guide](README.md)
