# Log Levels

Vigil defines seven severity levels ordered from most to least verbose: `Trace`, `Debug`, `Info`, `Warn`, `Error`, `Critical`, and `Off`. Use `vigil::ToString(level)` to retrieve the display name.

## Two-Stage Filtering

Messages pass through two independent filters before reaching an output:

1. **Compile-time filter (`VIGIL_ACTIVE_LOG_LEVEL`):** Strips `VIGIL_LOG_*` macros below the configured threshold so their arguments are never evaluated. Set it via your build system (e.g., `-DVIGIL_ACTIVE_LOG_LEVEL=2` keeps `Info` and above, from `0` Trace to `6` Off). Free functions and `Logger` methods are unaffected by this macro.
2. **Runtime filter:** Every logger starts at `Trace` and checks incoming messages against its own level first, followed by the minimum level of each target sink (see [Sinks](sinks.md)).

To avoid building expensive arguments manually when a level is stripped at compile time, check `IsLevelActive`:

```cpp
if (vigil::IsLevelActive(vigil::LogLevel::Debug))
    vigil::Debug("State dump: {}", ExpensiveDump());
```

## Controlling Levels at Runtime

```cpp
auto& logger = vigil::LogSystem::Main();
logger.SetLevel(vigil::LogLevel::Warn);
VIGIL_LOG_INFO("Dropped by logger level");
logger.SetLevel(vigil::LogLevel::Trace);

// Apply different thresholds per sink
vigil::LogSystem::SetConsoleLevel(vigil::LogLevel::Info);
vigil::LogSystem::SetGlobalFileLevel(vigil::LogLevel::Warn);
```

| Function                               | Effect                                                             |
| :------------------------------------- | :----------------------------------------------------------------- |
| `logger.SetLevel(level)`               | Updates one logger's level and triggers `OnLevelChange`.           |
| `LogSystem::SetLevel(name, level)`     | Updates a named logger's level and triggers `OnLevelChange`.       |
| `LogSystem::SetGlobalLevel(level)`     | Updates every registered logger and triggers `OnLevelChange` once. |
| `LogSystem::SetConsoleLevel(level)`    | Updates the shared console sink level.                             |
| `LogSystem::SetGlobalFileLevel(level)` | Updates the shared file sink and all dedicated file sinks.         |

> [!NOTE]
> `OnLevelChange` fires on every call (even if the value is unchanged) unless invoked from inside an `OnMessage` or `OnLevelChange` hook. See [Lifecycle Hooks](hooks.md).

---

Previous: [Quickstart](quickstart.md) | [Back to Guide](README.md) | Next: [Sinks & Flushing](sinks.md)
