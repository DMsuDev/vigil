// -----------------------------------------------------------------------------
//   _    __ __ _____ ___ __
//  | |  / /  _/ ____/  _/ /
//  | | / // // / __ / // /     Logging and Diagnostics for C++
//  | |/ // // /_/ // // /___   https://github.com/DMsuDev/vigil
//  |___/___/\____/___/_____/
//
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#include "common/example_common.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <thread>

// Logging API tour: the three ways to log, formatting, named loggers, file
// sinks, rate limiting, levels, flushing and logger lifecycle.
// Hooks and async logging have their own examples.

namespace fs = std::filesystem;

namespace {

constexpr const char* kLogDir = "logs/logger";

void ReportFile(const char* label, const fs::path& path)
{
    std::cout << "[File] " << label << ": "
              << (fs::exists(path) ? "exists" : "does not exist") << '\n';
}

} // namespace

// ============================================================================
// Demo 1: Three ways to log
// ============================================================================

static void Demo_BasicLogging()
{
    example::Section("Demo 1: Basic Logging");
    example::LogSession session("Example", kLogDir);

    // Free functions: shortest form.
    vigil::Info("Thanks for trying Vigil version {}!", VIGIL_VERSION_FULL);
    vigil::Warn("Config file not found, using defaults.");

    // Macros: same behavior, but can be removed at compile time (VIGIL_ACTIVE_LOG_LEVEL).
    VIGIL_LOG_INFO("Listening on port {}", 8080);

    // The Logger object itself.
    vigil::LogSystem::Main().Error("Failed to open {}", "settings.toml");

    // Severity chosen at runtime.
    vigil::Log(vigil::LogLevel::Warn, "Severity decided at runtime");
}

// ============================================================================
// Demo 2: Formatting
// ============================================================================

static void Demo_Formatting()
{
    example::Section("Demo 2: Formatting (fmt syntax)");
    example::LogSession session("Example", kLogDir);

    vigil::Info("Padding: {:08d}, floats: {:.2f}", 42, 1.23456);
    vigil::Info("int: {0:d}, hex: {0:x}, oct: {0:o}, bin: {0:b}", 42);
    vigil::Info("Positional: {1} {0}", "world", "hello");
    vigil::Info("[{:>8}] [{:<8}] [{:^8}]", "right", "left", "mid");
    VIGIL_LOG_INFO("Pi ≈ {:.3f}", 3.1415926535);

    // A message without arguments is logged verbatim: braces are not interpreted.
    vigil::Info("Literal braces stay as they are: {}");
}

// ============================================================================
// Demo 3: Named loggers
// ============================================================================

static void Demo_NamedLoggers()
{
    example::Section("Demo 3: Named Loggers");
    example::LogSession session("Example", kLogDir);

    // Shares the console and the main log file.
    auto& net = vigil::LogSystem::Create("Network");
    net.Info("Connected to server.");
    VIGIL_LOG_NAMED("Network", vigil::LogLevel::Warn, "Connection retry attempt #{}", 1);

    // Own level and own file. Without `File`, a logger shares the main file.
    vigil::FileSinkConfig file;
    file.Path  = "physics.log";                 // relative to LogDir
    file.Mode  = vigil::FileOpenMode::Truncate; // start empty on every run
    file.Level = vigil::LogLevel::Debug;        // minimum severity written to this file

    vigil::LoggerConfig physics;
    physics.Name  = "Physics";
    physics.Level = vigil::LogLevel::Debug;
    physics.File  = file;

    vigil::LogSystem::Create(physics).Debug("Simulation step complete.");
    vigil::LogSystem::Get("Physics").Info("Same logger, fetched by name.");

    // Find() returns nullptr instead of throwing.
    if (auto* audio = vigil::LogSystem::Find("Audio"))
        audio->Info("Audio ready.");
    else
        vigil::Warn("No 'Audio' logger registered yet.");
}

// ============================================================================
// Demo 4: File sinks
// ============================================================================

static void Demo_FileSinks()
{
    example::Section("Demo 4: File Sinks");
    example::LogSession session("Example", kLogDir);

    const fs::path lazyPath  = fs::path(kLogDir) / "lazy.log";
    const fs::path eagerPath = fs::path(kLogDir) / "eager.log";
    std::error_code ec;
    fs::remove(lazyPath, ec);
    fs::remove(eagerPath, ec);

    // Lazy (default): the file appears with the first message that reaches it.
    vigil::FileSinkConfig lazy;
    lazy.Path = "lazy.log";

    vigil::LoggerConfig lazyConfig;
    lazyConfig.Name = "Lazy";
    lazyConfig.File = lazy;
    auto& lazyLogger = vigil::LogSystem::Create(lazyConfig);

    ReportFile("lazy.log before logging", lazyPath);
    lazyLogger.Info("First message creates the file.");
    ReportFile("lazy.log after logging ", lazyPath);

    // Immediate: the file exists as soon as the logger does.
    vigil::FileSinkConfig eager;
    eager.Path     = "eager.log";
    eager.Creation = vigil::FileCreationMode::Immediate;

    vigil::LoggerConfig eagerConfig;
    eagerConfig.Name = "Eager";
    eagerConfig.File = eager;
    vigil::LogSystem::Create(eagerConfig);

    ReportFile("eager.log right after creation", eagerPath);

    // Console and files filter independently.
    vigil::LogSystem::SetConsoleLevel(vigil::LogLevel::Info);
    vigil::LogSystem::SetGlobalFileLevel(vigil::LogLevel::Warn);

    VIGIL_LOG_TRACE("Dropped by the console and by the files.");
    VIGIL_LOG_INFO("Shown on the console only.");
    VIGIL_LOG_WARN("Shown on the console and written to the files.");
}

// ============================================================================
// Demo 5: Rate limiting
// ============================================================================

static void Demo_RateLimiting()
{
    example::Section("Demo 5: Rate Limiting");
    example::LogSession session("Example", kLogDir);

    for (int i = 0; i < 5; ++i)
    {
        // Logged the first time only, for the whole process.
        vigil::LogOncePolicy::LogOnce("startup-warning", vigil::LogLevel::Warn,
            "Appears once, however many times it is called.");

        // Logged again only after the 0.2 s window has elapsed.
        vigil::LogTTLPolicy::LogTTL("poll-tick", 0.2, vigil::LogLevel::Info,
            "Polling subsystem status...");

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // The decision alone, without logging.
    if (vigil::LogOncePolicy::ShouldLog("expensive-diagnostic"))
        vigil::Info("First time: safe to build an expensive message.");
}

// ============================================================================
// Demo 6: Levels
// ============================================================================

static void Demo_Levels()
{
    example::Section("Demo 6: Levels");
    example::LogSession session("Example", kLogDir);

    // A logger can start at any level.
    vigil::LoggerConfig quiet;
    quiet.Name  = "Quiet";
    quiet.Level = vigil::LogLevel::Warn;
    auto& quietLogger = vigil::LogSystem::Create(quiet);

    quietLogger.Info("Dropped: below the logger's level.");
    quietLogger.Warn("Kept.");

    // Per logger, then for every logger at once.
    auto& main = vigil::LogSystem::Main();
    vigil::Info("Main logger level: {}", vigil::ToString(main.GetLevel()));

    main.SetLevel(vigil::LogLevel::Info);
    VIGIL_LOG_DEBUG("Dropped.");
    main.SetLevel(vigil::LogLevel::Trace);
    VIGIL_LOG_DEBUG("Shown.");

    vigil::LogSystem::SetLevel("Quiet", vigil::LogLevel::Trace);
    vigil::LogSystem::SetGlobalLevel(vigil::LogLevel::Error);
    VIGIL_LOG_WARN("Dropped: SetGlobalLevel() changed every logger.");

    // Skip expensive work when a severity is compiled out.
    if (vigil::IsLevelActive(vigil::LogLevel::Debug))
        vigil::Debug("Built only when Debug survives compile-time filtering.");
}

// ============================================================================
// Demo 7: Flushing
// ============================================================================

static void Demo_Flushing()
{
    example::Section("Demo 7: Flushing");
    example::LogSession session("Example", kLogDir);

    auto& net = vigil::LogSystem::Create("Network");
    net.Info("Network logger ready.");

    // Messages at Warn or above flush automatically; anything else is flushed on request.
    vigil::LogSystem::Flush("Network");          // one named logger
    vigil::LogSystem::Main().Flush();            // the main logger
    vigil::LogSystem::FlushAll();                // main + every named logger
}

// ============================================================================
// Demo 8: Logger lifecycle
// ============================================================================

static void Demo_LoggerLifecycle()
{
    example::Section("Demo 8: Logger Lifecycle");
    example::LogSession session("Example", kLogDir);

    vigil::LogSystem::Create("Temporary").Info("Created a temporary logger.");

    // Promote a named logger to main: it leaves the named registry.
    vigil::LogSystem::SetMain("Temporary");
    VIGIL_LOG_INFO("Now logged through the promoted logger.");
    std::cout << "[OK] 'Temporary' is still findable as a named logger: "
              << std::boolalpha << (vigil::LogSystem::Find("Temporary") != nullptr) << '\n';

    // Removing frees the name for reuse. Unknown names are ignored.
    vigil::LogSystem::Create("Scratch");
    vigil::LogSystem::Remove("Scratch");
    vigil::LogSystem::Remove("never-created");
    std::cout << "[OK] 'Scratch' removed: "
              << (vigil::LogSystem::Find("Scratch") == nullptr) << '\n';

    // Create() needs a name and an initialized system.
    try
    {
        vigil::LogSystem::Create("");
    }
    catch (const std::invalid_argument& ex)
    {
        std::cout << "[OK] Empty names are rejected: " << ex.what() << '\n';
    }
}

// ============================================================================
// Entry point
// ============================================================================

int main()
{
    example::Banner("Vigil Logging API Examples");
    example::EnableUnicode();

    Demo_BasicLogging();
    Demo_Formatting();
    Demo_NamedLoggers();
    Demo_FileSinks();
    Demo_RateLimiting();
    Demo_Levels();
    Demo_Flushing();
    Demo_LoggerLifecycle();

    return 0;
}
