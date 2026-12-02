# User Guide

This guide covers every public feature of Vigil. Each module is self-contained, so you can read them in order or jump straight to the topic you need.

## Contents

- [Quickstart](quickstart.md)
- [Log Levels](levels.md)
- [Sinks & Flushing](sinks.md)
- [Named Loggers](named-loggers.md)
- [Asynchronous Logging](async-logging.md)
- [Rate Limiting](rate-limiting.md)
- [Lifecycle Hooks](hooks.md)
- [Assertions](assertions.md)
- [Scoped Logging](scoped-logging.md)
- [Stack Traces](stack-traces.md)
- [Crash Handling](crash-handling.md)
- [Utilities](utilities.md)

## Global Conventions

- **Single header:** Include `<vigil/vigil.h>`. All public APIs live in the `vigil` namespace. _(Headers under `vigil/detail/` are internal and carry no stability guarantee)._
- **Formatting:** Vigil uses [`fmt`](https://fmt.dev) syntax (`"{}"`, `"{:08d}"`, `"{1} {0}"`). With C++20 `consteval`, format strings are validated at compile time; in C++17 they are checked at runtime.
- **Thread safety:** Logging calls are thread-safe. Registry and configuration operations (`Create`, `Remove`, `SetMain`, level changes, hooks) are serialized internally.
