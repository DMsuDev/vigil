# Crash Handling

`CrashHandler` intercepts fatal OS signals and unhandled exceptions, capturing a symbolized stack trace and saving a crash report to disk before the process exits. It works both alongside `LogSystem` and completely standalone.

```cpp
#include <vigil/vigil.h>
#include <cstdio>

int main()
{
    // Optional: crashes are also logged at Critical level when LogSystem is active
    vigil::LogSystemConfig config;
    config.Main.Name = "App";
    config.LogDir    = "logs";
    vigil::LogSystem::Init(config);

    vigil::CrashHandler::Install(
        [](const vigil::CrashInfo& info)
        {
            std::fprintf(stderr, "Crash: %s\n", info.reason);
            if (info.reportPath)
                std::fprintf(stderr, "Report saved to: %s\n", info.reportPath);
        },
        "logs/crashes");

    // ... run application ...
}
```

## Setup and Threading

Call `CrashHandler::Install(callback, reportDirectory)` once from the main thread before spawning worker threads (repeated calls are ignored; both arguments are optional).

- **Secondary threads:** Call `CrashHandler::InstallThreadAltStack()` at the entry point of every thread you create so it has an alternate stack available to survive and report a stack overflow.
- **Status check:** Use `CrashHandler::IsInstalled()` to verify whether crash handling is active.

The callback type is `vigil::CrashCallback` (`std::function<void(const CrashInfo&)>`). Inside it, `CrashInfo` exposes `reason`, `stackTrace`, and `reportPath` (the latter two may be `nullptr` if unavailable). All strings in `CrashInfo` are valid only for the duration of the callback.

## What Is Intercepted

- **Linux & macOS:** `SIGSEGV`, `SIGABRT`, `SIGFPE`, `SIGILL`, `SIGBUS`, and anything reaching `std::terminate` (uncaught exceptions, `noexcept` violations, pure virtual calls, `std::bad_alloc`).
- **Windows:** Unhandled structured exceptions (access violations, illegal instructions, divide by zero, arithmetic overflow, stack overflow), `std::terminate`, pure virtual calls, `operator new` failures, `abort()`, and CRT invalid-parameter errors.

> [!NOTE]
> On Windows, stack overflows are reported without a stack trace because there is no stack space left to walk.

## What Happens During a Crash

When a fatal fault occurs, the faulting thread records the minimum it needs (the reason and raw stack addresses when available), wakes an isolated watchdog thread, and parks. Symbol resolution and I/O happen on the watchdog, protected by a 3-second safety timeout that forces termination if the heap or a lock is corrupted. On POSIX, raw frame capture uses `backtrace()`, which is primed at install time but is not formally async-signal-safe.

The watchdog symbolizes the [Stack Trace](stack-traces.md), writes the report file, logs the crash at `Critical` level and flushes (or prints to `stderr`), invokes your callback, breaks into any attached debugger, and terminates the process with exit code `1` (no core dump is produced). The report file is written before logging because the faulting thread may have crashed while holding a logging lock. Only the **first** crashing thread is reported; concurrent faults on other threads are parked.

## Crash Report File

Reports are written to `reportDirectory` (resolved to an absolute path during `Install()`), falling back to the OS temporary directory if that path is not writable. Each file is named `crash_<YYYYMMDD>_<HHMMSS>_<pid>.txt` (UTC):

```text
Vigil crash report
Time:    2026-11-13 10:15:30 UTC
Process: 12345

Reason:
Segmentation fault (SIGSEGV)

Stack trace:
Stack trace (3 frames):
...
```

See [`examples/diagnostics/crash_guard_example.cpp`](../../examples/diagnostics/crash_guard_example.cpp) for a runnable example, or [Architecture](../architecture.md#crash-pipeline) for internal design details.

---

Previous: [Stack Traces](stack-traces.md) | [Back to Guide](README.md) | Next: [Utilities](utilities.md)
