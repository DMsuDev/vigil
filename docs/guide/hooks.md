# Lifecycle Hooks

Hooks let you observe logging events without altering how Vigil writes to its sinks. They are especially useful for mirroring logs into an in-app developer console, forwarding telemetry, or asserting log output in automated tests.

```cpp
vigil::LogSystem::Init({ .Main = { .Name = "App" } });

std::vector<std::string> consoleHistory;

vigil::LogSystem::SetHooks({
    .OnMessage = [&consoleHistory](const vigil::LogMessageEvent& e) {
        // Mirror every accepted message into an in-memory buffer
        consoleHistory.push_back(e.Message);
    },
    .OnLevelChange = [](const vigil::LevelChangeEvent& e) {
        // React when a logger's severity threshold changes
    },
    .OnFlush = [](const vigil::FlushEvent& e) {
        // Triggered when a logger flushes its buffers
    },
    .OnShutdown = [] {
        // Runs right before LogSystem::Shutdown() tears down resources
    },
});

vigil::Info("Observed message.");
vigil::LogSystem::ClearHooks();
```

## Available Events

| Hook            | When It Fires                                                | Event Fields                                                |
| :-------------- | :----------------------------------------------------------- | :---------------------------------------------------------- |
| `OnMessage`     | A message passes a logger's level filter.                    | `Level`, `Message` (raw text without pattern), `LoggerName` |
| `OnLevelChange` | A logger's level changes via `SetLevel` or `SetGlobalLevel`. | `LoggerName` (empty when global), `OldLevel`, `NewLevel`    |
| `OnFlush`       | `LogSystem::Flush(name)` or `FlushAll()` runs.               | `LoggerName`                                                |
| `OnShutdown`    | At the start of `LogSystem::Shutdown()`.                     | None                                                        |

You can register all callbacks at once using `LogSystem::SetHooks(LogHooks)`, replace individual hooks via `SetOnMessage`, `SetOnLevelChange`, `SetOnFlush`, or `SetOnShutdown` (passing `nullptr` clears a single hook), or remove all hooks with `LogSystem::ClearHooks()`.

## Important Callback Rules

- **Keep `OnMessage` fast and non-blocking:** It runs on the logging thread while the sink lock is held. Do not call `LogSystem` functions from inside `OnMessage` (calling `Logger::SetLevel()` is safe and applies silently without firing `OnLevelChange`).
- **String lifetimes:** `LogMessageEvent` owns its strings (`Message` and `LoggerName`), so you can store them safely. In contrast, `LevelChangeEvent::LoggerName` and `FlushEvent::LoggerName` are `std::string_view`s valid only during the callback; copy them if you need them later.
- **Reentrancy and exceptions:** `OnLevelChange`, `OnFlush`, and `OnShutdown` run outside the sink lock and may safely call back into `LogSystem`. Recursive invocations on the same thread are suppressed, and any exceptions thrown from these three hooks propagate to the caller (throwing from `OnShutdown` aborts shutdown before teardown begins).

---

Previous: [Rate Limiting](rate-limiting.md) | [Back to Guide](README.md) | Next: [Assertions](assertions.md)
