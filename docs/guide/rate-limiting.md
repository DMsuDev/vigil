# Rate-Limited Logging

Prevent log spam inside tight loops or recurring events without maintaining manual state variables:

```cpp
for (int i = 0; i < 1000; ++i)
{
    // Logged once per process lifetime for this key
    vigil::LogOncePolicy::LogOnce(
        "startup-notice", vigil::LogLevel::Warn, "Running without a config file.");

    // Logged at most once every 0.5 seconds for this key
    vigil::LogTTLPolicy::LogTTL(
        "heartbeat", 0.5, vigil::LogLevel::Info, "Service heartbeat OK.");
}
```

| Policy          | Signature                                 | Behavior                                                                                 |
| :-------------- | :---------------------------------------- | :--------------------------------------------------------------------------------------- |
| `LogOncePolicy` | `LogOnce(key, level, message)`            | Emits the message the first time `key` is encountered, then suppresses all future calls. |
| `LogTTLPolicy`  | `LogTTL(key, ttlSeconds, level, message)` | Emits the message at most once per `ttlSeconds` window for `key`.                        |

If you only need the rate-limiting check without emitting a log entry, call `LogOncePolicy::ShouldLog(key)` or `LogTTLPolicy::ShouldLog(key, ttlSeconds)`.

## Notes

- Keys are process-wide, thread-safe, and cannot be reset. Use unique identifiers per call site (such as a function or subsystem name).
- Rate-limited calls always target the **main** logger and write the message verbatim without `fmt` parsing.

---

Previous: [Asynchronous Logging](async-logging.md) | [Back to Guide](README.md) | Next: [Lifecycle Hooks](hooks.md)
