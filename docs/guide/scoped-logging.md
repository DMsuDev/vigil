# Scoped Logging

Scoped logging automatically records entry and exit messages with elapsed execution time for functions and code blocks. Enable it with `-DVIGIL_ENABLE_SCOPED_LOG=ON` (enabled by default in Debug builds; compiles to nothing when disabled).

```cpp
static void LoadAssets()
{
    VIGIL_SCOPED_LOG_FUNCTION();

    {
        VIGIL_SCOPED_LOG("Parsing manifest");
        // ...
    }

    {
        VIGIL_SCOPED_LOG("Uploading textures");
        // ...
    }
}
```

Example output (at `Trace` level):

```text
[trace] >> void LoadAssets()
[trace] >> Parsing manifest
[trace] << Parsing manifest (15.12 ms)
[trace] >> Uploading textures
[trace] << Uploading textures (20.31 ms)
[trace] << void LoadAssets() (37.48 ms)
```

Durations under one millisecond are formatted in microseconds (e.g., `640 µs`).

## Macro Reference

| Macro                                    | Description                                                       |
| :--------------------------------------- | :---------------------------------------------------------------- |
| `VIGIL_SCOPED_LOG(name)`                 | RAII scope logged at `Trace` level.                               |
| `VIGIL_SCOPED_LOG_LEVEL(name, level)`    | RAII scope logged at an explicit level.                           |
| `VIGIL_SCOPED_LOG_FUNCTION()`            | RAII scope named after the current function at `Trace` level.     |
| `VIGIL_SCOPED_LOG_FUNCTION_LEVEL(level)` | RAII scope named after the current function at an explicit level. |
| `VIGIL_SCOPE_BEGIN(name)`                | Opens a manual block scope at `Trace` level.                      |
| `VIGIL_SCOPE_BEGIN_LEVEL(name, level)`   | Opens a manual block scope at an explicit level.                  |
| `VIGIL_SCOPE_END()`                      | Closes a manual block scope.                                      |

Manual scopes open and close a C++ block (`{` / `}`), so they must be paired within the same block and can be nested:

```cpp
VIGIL_SCOPE_BEGIN("Pipeline");
    VIGIL_SCOPE_BEGIN("Stage 1");
        // ...
    VIGIL_SCOPE_END();
VIGIL_SCOPE_END();
```

## Notes

- **Initialization requirement:** Scopes emit through the main logger, so `LogSystem` must be initialized upon entry (constructing a scope beforehand throws `std::logic_error`).
- **Shutdown safety:** If `LogSystem` is shut down before a scope exits, the exit timing falls back to `stderr` so measurements are never lost.
- **Direct usage:** You can instantiate `vigil::ScopedLogger` directly using string literals, `std::string_view`, or `std::string`.

---

Previous: [Assertions](assertions.md) | [Back to Guide](README.md) | Next: [Stack Traces](stack-traces.md)
