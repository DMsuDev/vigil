# Crash Handling

When your program crashes, you usually want to know _why_. `CrashHandler` catches fatal signals and unhandled exceptions, grabs a symbolized stack trace, saves a crash report to disk, and only then lets the process die. It works together with `LogSystem` or completely on its own.

## Quick Start

Include `<vigil/vigil.h>` (or `<vigil/crash_guard.h>`) and call `Install()` once at the start of `main()`, before you create any threads:

```cpp
#include <vigil/vigil.h>
#include <cstdio>

int main()
{
    // Optional: if LogSystem is active, crashes are also logged at Critical level
    vigil::LogSystemConfig config;
    config.Main.Name = "App";
    config.LogDir    = "logs";
    vigil::LogSystem::Init(config);

    // Arm the crash handler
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

> [!TIP]
> Both arguments are optional. `vigil::CrashHandler::Install();` is valid and saves reports to the OS temporary directory.

## API Reference

`CrashHandler` is a static class: you never create an instance, you just call its functions.

| Function                             | What it does                                                                                                                                                          |
| :----------------------------------- | :-------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `Install(callback, reportDirectory)` | Arms all crash hooks and prepares the main thread. **Call it once, from the main thread, before creating worker threads.** Calling it again does nothing.             |
| `Install(config)`                    | Same, with a `CrashHandlerConfig` that can also turn on optional behaviors such as `HandleAllocationFailure`.                                                         |
| `InstallThreadAltStack()`            | Lets the **calling** thread report a stack overflow (64 KiB, freed when it exits). Call it first in every worker thread. No-op before `Install()` or on Emscripten.   |
| `IsInstalled()`                      | Returns `true` if `Install()` has already been called.                                                                                                                |

### `Install()` Parameters

```cpp
static void Install(CrashCallback callback = nullptr,
                    const std::filesystem::path& reportDirectory = {});
```

- **`callback`** (`std::function<void(const CrashInfo&)>`): your own code, run **once** after the report is written and logged, just before the process ends. Exceptions thrown inside it are ignored.
- **`reportDirectory`** (`std::filesystem::path`): where reports go. It is turned into an absolute path during `Install()` (so a later `chdir()` can't move it) and created when needed. If it is empty or not writable, Vigil uses the OS temp directory instead (`/tmp` on Emscripten).

### `CrashHandlerConfig`

The second overload takes the same two settings in a struct, plus switches for optional behaviors:

```cpp
vigil::CrashHandlerConfig config;
config.Callback                = [](const vigil::CrashInfo& info) { /* ... */ };
config.ReportDirectory         = "crash_reports";
config.HandleAllocationFailure = true;
vigil::CrashHandler::Install(config);
```

- **`HandleAllocationFailure`** (`bool`, default `false`): treat a failed `operator new` as a crash and report it on the spot, instead of throwing `std::bad_alloc`. Leave it off if your code catches `std::bad_alloc` to recover. With it off, a `std::bad_alloc` that nobody catches is still reported, through `std::terminate`.

`Install({})` does not compile, because `{}` fits both overloads. Write `Install()` instead.

> [!CAUTION]
> Keep your `callback` short and simple. It runs inside a process that is already corrupted, so don't assume the heap, mutexes, or allocators still work.

### `CrashInfo`

This is what your callback receives. **The strings are only valid while the callback runs**, so copy them if you need to keep them.

| Field        | Type          | Description                                                                                        |
| :----------- | :------------ | :------------------------------------------------------------------------------------------------- |
| `reason`     | `const char*` | Short description of what went wrong (never `nullptr`).                                            |
| `stackTrace` | `const char*` | Symbolized stack trace, or `nullptr` if there isn't one (stack overflow, Emscripten, or disabled). |
| `reportPath` | `const char*` | Path of the saved report, or `nullptr` if it couldn't be written.                                  |

## Threads and Stack Overflows

`Install()` already protects the main thread, but every thread owns its alternate stack. To catch a stack overflow on a worker thread, opt in as the very first thing it does:

```cpp
vigil::CrashHandler::Install(nullptr, "logs/crashes");

std::thread worker([]
{
    vigil::CrashHandler::InstallThreadAltStack(); // first line of the thread
    // ... thread work ...
});
```

Without it, a stack overflow on that thread can't run the handler, and the process dies without a report.

> [!NOTE]
> On **Windows**, stack overflows are reported but without a stack trace, because there is no stack left to walk.

## Platform Support

| Platform             | What gets caught                                                                                                                                                                                               | Good to know                                                                                                                                                                                                                                                                                                                                    |
| :------------------- | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **Linux & macOS**    | `SIGSEGV`, `SIGABRT`, `SIGFPE`, `SIGILL`, `SIGBUS`, and `std::terminate` (uncaught exceptions, `noexcept` violations, pure virtual calls, `std::bad_alloc`).                                                   | A crash in a `fork()`ed child that hasn't called `exec` gets no report (the child has no watchdog thread). The signal goes back to the handler that was active before `Install()`, which by default ends the child with that signal.                                                                                                            |
| **Windows**          | Unhandled SEH exceptions (access violation, divide by zero, stack/arithmetic overflow, illegal instruction), `std::terminate`, `abort()`, pure virtual calls, CRT invalid parameters.                          | Stack overflows have no stack trace.                                                                                                                                                                                                                                                                                                            |
| **Emscripten (Web)** | `std::terminate` only.                                                                                                                                                                                         | • No OS signals; WebAssembly traps are handled by the browser/Node, not by Vigil.<br>• `stackTrace` is always `nullptr` (`VIGIL_ENABLE_STACK_TRACE` is forced `OFF`).<br>• Reports are written to MEMFS (`/tmp` fallback) with PID `0` and are lost on page unload, so use the callback or logs to get them out.<br>• Ends with `std::abort()`. |

> [!NOTE]
> `Install()` replaces any fatal signal handler, SEH filter or `std::terminate` handler installed before it, so another crash reporter set up earlier stops receiving crashes in the main process.

## Crash Reports and How They Work

### Report Format

Reports are named `crash_<YYYYMMDD>_<HHMMSS>_<pid>.txt` (UTC):

```text
Vigil crash report
Time:    2026-11-13 10:15:30 UTC
Process: 12345

Reason:
Segmentation fault (SIGSEGV)
Fault address: 0x0000000000000000

Stack trace:
Stack trace (3 frames):
...
```

On Linux and macOS, a memory or instruction fault also records the address that caused it (`Fault address`). The line is added to the report and the log, not to `CrashInfo::reason`.

### What Happens During a Crash

1. **Hand-off:** The first crashing thread saves the bare minimum (the reason and raw stack addresses), wakes a separate **watchdog thread**, and parks. Crashes on other threads at the same time are parked too, so only the first one is reported. _Emscripten has no watchdog; everything runs on the crashing thread._
2. **Report:** The watchdog first writes the reason and the raw stack addresses to the report file without allocating memory, so a report survives even if symbolization hangs on a corrupted heap. It then symbolizes the [Stack Trace](stack-traces.md) and rewrites the file with it **before** logging (the crashing thread may have died holding a logging lock). After that it logs at `Critical` level and runs your `callback`. If any logger is asynchronous, the watchdog then waits until its queue is written, so the crash message and anything your callback logged are not lost.
3. **Exit:** A **3-second timeout** kills the process if the heap or a lock is so corrupted that reporting hangs. If a debugger is attached, the timeout is skipped and Vigil breaks into the debugger so you can look around. Otherwise the process exits with code `1` (no core dump).

---

See [`examples/diagnostics/crash_guard_example.cpp`](../../examples/diagnostics/crash_guard_example.cpp) for a runnable example, or [Architecture](../architecture.md#crash-pipeline) for the internals.

Previous: [Stack Traces](stack-traces.md) | [Back to Guide](README.md) | Next: [Utilities](utilities.md)
