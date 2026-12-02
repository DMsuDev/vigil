# Asynchronous Logging

By default, Vigil writes to the console and disk synchronously on the calling thread. For latency-sensitive paths (such as a game loop, simulation step, or audio thread), you can enable asynchronous mode so formatting and file I/O happen on a background worker thread:

```cpp
vigil::LogSystem::Init({
    .Main           = { .Name = "App" },
    .Async          = true,
    .AsyncQueueSize = 16384,
});
```

All asynchronous loggers share a single background thread pool created lazily on first use. You can also mix synchronous and asynchronous loggers in the same application by setting `LoggerConfig::Async` on individual named loggers (see [Named Loggers](named-loggers.md)).

## Queue Overflow and Shutdown

To avoid stalling your application during heavy logging bursts, Vigil uses a bounded ring buffer. `AsyncQueueSize` sets this capacity when the worker pool is first initialized (later values are ignored). If messages arrive faster than the background thread can drain them, **the oldest queued messages are overwritten**. Size the queue to handle your expected peak burst.

When the main logger runs asynchronously, Vigil flushes it automatically once per second. Calling `LogSystem::Shutdown()` drains the remaining queue completely before tearing down, ensuring no queued messages are lost on a clean exit.

> [!WARNING]
> Never call `LogSystem::Shutdown()` while background threads are still logging or while holding `Logger&` references. Stop all worker threads before shutting down. For asynchronous loggers, `OnMessage` hooks also execute on the background worker thread (see [Lifecycle Hooks](hooks.md)).

---

Previous: [Named Loggers](named-loggers.md) | [Back to Guide](README.md) | Next: [Rate Limiting](rate-limiting.md)
