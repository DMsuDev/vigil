# Lifecycle Hooks

Hooks let you observe logging events without altering how Vigil writes to its sinks. They are especially useful for mirroring logs into an in-app developer console, forwarding telemetry, or asserting log output in automated tests.

```cpp
#include <vigil/vigil.h>

#include <string>
#include <vector>

int main()
{
    vigil::LogSystemConfig config;
    config.Main.Name = "App";
    vigil::LogSystem::Init(config);

    std::vector<std::string> consoleHistory;

    vigil::LogHooks hooks;
    hooks.OnMessage = [&consoleHistory](const vigil::LogMessageEvent& e) {
        // Mirror every accepted message into an in-memory buffer
        consoleHistory.push_back(e.Message);
    };
    hooks.OnLevelChange = [](const vigil::LevelChangeEvent& e) {
        // React when a logger's severity threshold changes
        (void)e;
    };
    hooks.OnFlush = [](const vigil::FlushEvent& e) {
        // Triggered when a logger flushes its buffers
        (void)e;
    };
    hooks.OnShutdown = [] {
        // Runs right before LogSystem::Shutdown() tears down resources
    };
    vigil::LogSystem::SetHooks(hooks);

    vigil::Info("Observed message.");
    vigil::LogSystem::ClearHooks();
    vigil::LogSystem::Shutdown();
}
```

On C++20 the same aggregate can be written with designated initializers: `vigil::LogSystem::SetHooks({ .OnMessage = ..., .OnShutdown = ... })`.

## Available Events

| Hook            | When It Fires                                                | Event Fields                                                |
| :-------------- | :----------------------------------------------------------- | :---------------------------------------------------------- |
| `OnMessage`     | A message passes a logger's level filter.                    | `Level`, `Message` (raw text without pattern), `LoggerName` |
| `OnLevelChange` | A logger's level changes via `SetLevel` or `SetGlobalLevel`. | `LoggerName` (empty when global), `OldLevel`, `NewLevel`    |
| `OnFlush`       | `LogSystem::Flush(name)` or `FlushAll()` runs.               | `LoggerName`                                                |
| `OnShutdown`    | At the start of `LogSystem::Shutdown()`.                     | None                                                        |

You can register all callbacks at once using `LogSystem::SetHooks(LogHooks)` (fields left empty clear the matching hook), replace individual hooks via `SetOnMessage`, `SetOnLevelChange`, `SetOnFlush`, or `SetOnShutdown` (passing `nullptr` clears a single hook), or remove all hooks with `LogSystem::ClearHooks()`.

| Callback type         | Signature                       | Registered through |
| :-------------------- | :------------------------------ | :----------------- |
| `LogMessageCallback`  | `void(const LogMessageEvent&)`  | `SetOnMessage`     |
| `LevelChangeCallback` | `void(const LevelChangeEvent&)` | `SetOnLevelChange` |
| `FlushCallback`       | `void(const FlushEvent&)`       | `SetOnFlush`       |
| `LifecycleCallback`   | `void()`                        | `SetOnShutdown`    |

## Important Callback Rules

- **Keep `OnMessage` fast and non-blocking:** It runs on the logging thread while the sink lock is held. Calling `Logger::SetLevel()` from it is safe and applies silently without firing `OnLevelChange`. With synchronous loggers it may also log: the nested message goes to the console and file but does not reach `OnMessage` again. With asynchronous loggers it must not log, because every nested message would come back through `OnMessage` on the worker thread. Never replace the hooks (`SetOnMessage`, `SetHooks`, `ClearHooks`) from inside `OnMessage`.
- **String lifetimes:** `LogMessageEvent` owns its strings (`Message` and `LoggerName`), so you can store them safely. In contrast, `LevelChangeEvent::LoggerName` and `FlushEvent::LoggerName` are `std::string_view`s valid only during the callback; copy them if you need them later.
- **Reentrancy and exceptions:** `OnLevelChange`, `OnFlush`, and `OnShutdown` run outside the sink lock and may safely call back into `LogSystem`. Recursive invocations on the same thread are suppressed, and any exceptions thrown from these three hooks propagate to the caller (throwing from `OnShutdown` aborts shutdown before teardown begins).

---

Previous: [Sinks & Flushing](sinks.md) | [Back to Guide](README.md) | Next: [Assertions](assertions.md)
