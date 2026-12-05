# Assertions

Assertion macros validate invariants at runtime and terminate the process on failure. They are active when `VIGIL_ENABLE_ASSERTS` is defined (see [Configuration Details](../getting-started.md#configuration-details) for its default).

```cpp
int  value = 42;
int* ptr   = &value;

VIGIL_ASSERT(value > 0);
VIGIL_ASSERT_MSG(value == 42, "Expected 42, got {}", value);
VIGIL_ASSERT_NOT_NULL(ptr);
VIGIL_ASSERT_IN_RANGE(value, 0, 100);
```

A failing assertion produces a detailed report:

```text
[App] Assertion failed
  Expression : value == 0
  Location   : src/main.cpp:12
  Function   : main()
  Message    : Expected 0, got 42.

Stack trace (3 frames):

#0 0x00005807BEF5FF26 in main() at src/main.cpp:12
#1 0x000076962942A601 in __libc_start_call_main() at libc_start_call_main.h:58
#2 0x000076962942A718 in __libc_start_main_impl() at libc-start.c:347
```

## Macro Reference

| Macro                                  | Custom Message | When Disabled                     | Purpose                              |
| :------------------------------------- | :------------: | :-------------------------------- | :----------------------------------- |
| `VIGIL_ASSERT(check)`                  |       No       | Stripped (`check` not evaluated)  | Preconditions without side effects   |
| `VIGIL_ASSERT_MSG(check, fmt, ...)`    |      Yes       | Stripped (`check` not evaluated)  | Preconditions with formatted context |
| `VIGIL_ASSERT_NOT_NULL(ptr)`           |       No       | Stripped                          | Null pointer guards                  |
| `VIGIL_ASSERT_IN_RANGE(val, min, max)` |       No       | Stripped                          | Inclusive bounds validation          |
| `VIGIL_VERIFY(check)`                  |       No       | `check` evaluated, result ignored | Expressions with side effects        |
| `VIGIL_VERIFY_MSG(check, fmt, ...)`    |      Yes       | `check` evaluated, result ignored | Side effects with failure context    |
| `VIGIL_UNREACHABLE_ASSERT()`           |       No       | Optimizer hint (UB if reached)    | Unreachable `switch` branches        |

## Behavior & Caveats

- **Side effects:** Always use `VIGIL_VERIFY*` when the expression must still execute in builds where assertions are disabled:

    ```cpp
    VIGIL_VERIFY(file.close());   // Closes the file in all builds
    VIGIL_ASSERT(file.close());   // Wrong: skipped when assertions are disabled
    ```

- **Multiple evaluation:** `VIGIL_ASSERT_IN_RANGE` evaluates its arguments more than once. Pass plain variables or constants.
- **Failure pipeline:** Vigil logs the failure at `Critical` level through the main logger and flushes (falling back to `stderr` if uninitialized), breaks into an attached debugger, and calls `std::abort()`. If [Crash Handling](crash-handling.md) is installed, the resulting `SIGABRT` also generates a crash report.

---

Previous: [Lifecycle Hooks](hooks.md) | [Back to Guide](README.md) | Next: [Scoped Logging](scoped-logging.md)
