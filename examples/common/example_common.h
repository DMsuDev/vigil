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

#pragma once

// Small helpers shared by the examples.

#include "vigil/vigil.h"

#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

namespace example {

/// @brief Prints the title box shown at the top of every example.
inline void Banner(std::string_view title)
{
    std::cout << "==========================================\n"
              << "  " << title << '\n'
              << "==========================================\n";
}

/// @brief Prints a section header.
inline void Section(std::string_view title)
{
    std::cout << "\n--- " << title << " ---\n";
}

/// @brief Switches the Windows console to UTF-8 (does nothing elsewhere).
inline void EnableUnicode()
{
    if (!vigil::EnableUTF8Console())
        std::fputs("[example] Could not enable UTF-8 console; Unicode output may be garbled.\n", stderr);
}

/// @brief Initializes LogSystem on construction and shuts it down on destruction.
class LogSession {
public:
    /// @brief Console at Trace level, log files under @p logDir.
    LogSession(std::string name, std::filesystem::path logDir)
        : LogSession(MakeConfig(std::move(name), std::move(logDir)))
    {}

    /// @brief Starts a session from a custom configuration.
    explicit LogSession(const vigil::LogSystemConfig& config)
    {
        vigil::LogSystem::Init(config);
    }

    ~LogSession() { vigil::LogSystem::Shutdown(); }

    LogSession(const LogSession&)            = delete;
    LogSession& operator=(const LogSession&) = delete;

    /// @brief The configuration used by the two-argument constructor; a base to tweak.
    static vigil::LogSystemConfig MakeConfig(std::string name, std::filesystem::path logDir)
    {
        vigil::LogSystemConfig config;
        config.Main.Name    = std::move(name);
        config.LogDir       = std::move(logDir);
        config.ConsoleLevel = vigil::LogLevel::Trace;
        return config;
    }
};

} // namespace example
