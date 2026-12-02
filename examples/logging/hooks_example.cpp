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

#include <iostream>
#include <string>
#include <string_view>
#include <vector>

// Lifecycle hooks: observe messages, level changes, flushes and shutdown
// without changing the logging pipeline.

namespace {

constexpr const char* kLogDir = "logs/hooks";

/// Stands in for an in-app console (e.g. a game editor panel).
struct AppConsole
{
    struct Entry {
        vigil::LogLevel Level;
        std::string     Message;
        std::string     LoggerName;
    };

    std::vector<Entry> Entries;

    void Push(const vigil::LogMessageEvent& e)
    {
        Entries.push_back({ e.Level, e.Message, e.LoggerName });
        std::cout << "[AppConsole] [" << vigil::ToString(e.Level) << "] ["
                  << e.LoggerName << "] " << e.Message << '\n';
    }
};

/// Logger names in events are empty for global changes.
std::string Where(std::string_view name)
{
    return name.empty() ? std::string{"all loggers"} : "'" + std::string{name} + "'";
}

} // namespace

// ============================================================================
// Demo 1: SetHooks (all hooks at once)
// ============================================================================

static void Demo_SetHooks()
{
    example::Section("Demo 1: SetHooks");

    AppConsole console; // declared first: it must outlive the hooks
    example::LogSession session("HooksDemo", kLogDir);

    vigil::LogHooks hooks;
    hooks.OnMessage = [&console](const vigil::LogMessageEvent& e) { console.Push(e); };
    hooks.OnLevelChange = [](const vigil::LevelChangeEvent& e)
    {
        std::cout << "[Hook] Level of " << Where(e.LoggerName) << ": "
                  << vigil::ToString(e.OldLevel) << " -> " << vigil::ToString(e.NewLevel) << '\n';
    };
    hooks.OnFlush = [](const vigil::FlushEvent& e)
    {
        std::cout << "[Hook] Flushed " << Where(e.LoggerName) << '\n';
    };
    hooks.OnShutdown = [] { std::cout << "[Hook] Shutting down\n"; };

    vigil::LogSystem::SetHooks(hooks);

    // Loggers created before or after the hooks are both observed.
    VIGIL_LOG_INFO("Application started");
    auto& net = vigil::LogSystem::Create("Network");
    net.Warn("Packet loss detected: {}%", 12);

    vigil::LogSystem::SetGlobalLevel(vigil::LogLevel::Warn);
    VIGIL_LOG_INFO("Filtered out: no OnMessage event");
    VIGIL_LOG_ERROR("Failed to load asset: {}", "texture.png");

    vigil::LogSystem::FlushAll(); // one OnFlush event per logger

    std::cout << "AppConsole captured " << console.Entries.size() << " entries\n";
}

// ============================================================================
// Demo 2: Individual setters and ClearHooks
// ============================================================================

static void Demo_IndividualSetters()
{
    example::Section("Demo 2: Individual setters");
    example::LogSession session("SettersDemo", kLogDir);

    // Register only what you need.
    vigil::LogSystem::SetOnMessage([](const vigil::LogMessageEvent& e)
    {
        if (e.Level >= vigil::LogLevel::Error)
            std::cout << "[ALERT] " << e.LoggerName << ": " << e.Message << '\n';
    });

    VIGIL_LOG_WARN("Warning: no alert");
    VIGIL_LOG_ERROR("Error: alert");

    // Setting a hook again replaces it.
    vigil::LogSystem::SetOnMessage([](const vigil::LogMessageEvent& e)
    {
        std::cout << "[Replaced] " << vigil::ToString(e.Level) << ": " << e.Message << '\n';
    });
    VIGIL_LOG_INFO("Seen by the new callback");

    // nullptr clears one hook; ClearHooks() clears all of them.
    vigil::LogSystem::SetOnMessage(nullptr);
    VIGIL_LOG_INFO("No callback: only the sinks see this");

    vigil::LogSystem::SetOnMessage([](const vigil::LogMessageEvent&) { std::cout << "[Never] \n"; });
    vigil::LogSystem::ClearHooks();
    VIGIL_LOG_INFO("Hooks cleared: nothing observes this either");
}

// ============================================================================
// Demo 3: Level change events
// ============================================================================

static void Demo_LevelChanges()
{
    example::Section("Demo 3: Level change events");
    example::LogSession session("LevelDemo", kLogDir);

    vigil::LogSystem::SetOnLevelChange([](const vigil::LevelChangeEvent& e)
    {
        std::cout << "[Hook] Level of " << Where(e.LoggerName) << ": "
                  << vigil::ToString(e.OldLevel) << " -> " << vigil::ToString(e.NewLevel) << '\n';
    });

    auto& physics = vigil::LogSystem::Create("Physics");
    vigil::LogSystem::Create("Renderer");

    physics.SetLevel(vigil::LogLevel::Debug);                         // through the logger
    vigil::LogSystem::SetLevel("Renderer", vigil::LogLevel::Error);   // through the system
    vigil::LogSystem::SetGlobalLevel(vigil::LogLevel::Warn);          // one event, empty name
}

// ============================================================================
// Demo 4: Reacting to messages
// ============================================================================

static void Demo_ReactiveVerbosity()
{
    example::Section("Demo 4: Reacting to messages");
    example::LogSession session("ReactiveDemo", kLogDir);

    auto& logger = vigil::LogSystem::Main();
    logger.SetLevel(vigil::LogLevel::Warn);

    vigil::LogSystem::SetOnLevelChange([](const vigil::LevelChangeEvent&)
    {
        std::cout << "[Hook] OnLevelChange fired\n";
    });

    // OnMessage runs inside the sink lock: it must be fast and must not call LogSystem.
    // Logger::SetLevel() is the one allowed exception; it applies silently.
    vigil::LogSystem::SetOnMessage([&logger](const vigil::LogMessageEvent& e)
    {
        if (e.Level >= vigil::LogLevel::Error && logger.GetLevel() != vigil::LogLevel::Trace)
            logger.SetLevel(vigil::LogLevel::Trace);
    });

    VIGIL_LOG_DEBUG("Hidden: the logger is at Warn.");
    VIGIL_LOG_ERROR("Something broke: verbosity is raised from the hook.");
    VIGIL_LOG_DEBUG("Visible now. OnLevelChange did not fire for that change.");

    logger.SetLevel(vigil::LogLevel::Info); // outside OnMessage: reported as usual
}

// ============================================================================
// Entry point
// ============================================================================

int main()
{
    example::Banner("Vigil LogSystem Hooks Examples");
    example::EnableUnicode();

    Demo_SetHooks();
    Demo_IndividualSetters();
    Demo_LevelChanges();
    Demo_ReactiveVerbosity();

    return 0;
}
