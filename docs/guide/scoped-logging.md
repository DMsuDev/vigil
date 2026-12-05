# Scoped Logging

Scoped logging automatically records entry and exit messages with elapsed execution time for functions and code blocks. Enable it with `-DVIGIL_ENABLE_SCOPED_LOG=ON` (see [Configuration Details](../getting-started.md#configuration-details) for its default; compiles to nothing when disabled).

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

Example output (at `Trace` level, main logger named `App`, console sink):

```text
[14:03:22] [App] >> void LoadAssets()
[14:03:22] [App] >> Parsing manifest
[14:03:22] [App] << Parsing manifest (15.12 ms)
[14:03:22] [App] >> Uploading textures
[14:03:22] [App] << Uploading textures (20.31 ms)
[14:03:22] [App] << void LoadAssets() (37.48 ms)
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

- **Initialization requirement:** Scopes emit through the main logger, so `LogSystem` must be initialized upon entry (constructing a scope beforehand throws `std::logic_error`). The macros are only active when `VIGIL_ENABLE_SCOPED_LOG` is defined; otherwise they expand to no-ops (the `VIGIL_SCOPE_BEGIN*`/`VIGIL_SCOPE_END` pair still opens and closes a plain `{ }` block). `vigil::ScopedLogger` itself is always available.
- **Level filtering:** Scope messages go through the normal runtime filters, so the main logger and the console/file sinks must allow the scope's level (default `Trace`). In Release builds the console defaults to `Info`.
- **Shutdown safety:** If `LogSystem` is shut down before a scope exits, the exit timing falls back to `stderr` so measurements are never lost.
- **Direct usage:** You can instantiate `vigil::ScopedLogger` directly using string literals, `std::string_view`, or `std::string`.

---

Previous: [Assertions](assertions.md) | [Back to Guide](README.md) | Next: [Stack Traces](stack-traces.md)
