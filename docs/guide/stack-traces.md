# Stack Traces

Vigil captures symbolized call stacks automatically during [Assertion](assertions.md) failures and [Crash Reports](crash-handling.md).

```text
Stack trace (3 frames):

#0 0x00005807BEF5FF26 in main() at src/main.cpp:12
#1 0x000076962942A601 in __libc_start_call_main() at libc_start_call_main.h:58
#2 0x000076962942A718 in __libc_start_main_impl() at libc-start.c:347
```

Each frame follows the format `#index address in symbol() at file:line`. Paths are shortened to their last two components, inlined calls are marked `[inlined]`, and runtime startup frames (`_start`, `__libc_start_main`, `mainCRTStartup`) are trimmed automatically.

## Platform Requirements

| Platform     | Backend                             | Build Requirement                                                                        |
| :----------- | :---------------------------------- | :--------------------------------------------------------------------------------------- |
| Windows      | `CaptureStackBackTrace` and DbgHelp | A `.pdb` symbol file placed alongside the executable (inline frames require Windows 8+). |
| Linux, macOS | `backtrace()` and libbacktrace      | Debug symbols (`-g`) compiled into the binary for source file and line resolution.       |

## Configuration

- **Disabling:** Build with `-DVIGIL_ENABLE_STACK_TRACE=OFF` to strip stack trace backends. Assertions and crash reports continue working and display `Stack trace: <disabled by compile options>`.
- **Frame limit:** Captures up to 64 stack frames by default.

---

Previous: [Scoped Logging](scoped-logging.md) | [Back to Guide](README.md) | Next: [Crash Handling](crash-handling.md)
