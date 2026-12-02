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

// LogSystem is a single global, so each test goes through ScopedRegistry
// to start from a clean state.
//
// This file is the ONLY place tests build configs. If the logging config API
// changes, fix it here and the tests keep compiling.

#include "vigil/logging/log_system.h"
#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace vigil::test {

inline const std::filesystem::path kLogDir = "test_logs";

class LogDirEnvironment : public ::testing::Environment {
public:
    void SetUp() override
    {
        std::error_code ec;
        std::filesystem::remove_all(kLogDir, ec);
        std::filesystem::create_directories(kLogDir, ec);
    }
};

// Registered at static-init time; `kLogDir` being inline keeps this a single
// definition across every test translation unit.
inline ::testing::Environment* const g_LogDirEnvironment =
    ::testing::AddGlobalTestEnvironment(new LogDirEnvironment);

/// @brief Log file name unique to the running test (e.g. "LogSystemTest_Foo.log").
inline std::filesystem::path UniqueLogPath()
{
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const std::string name = info ? std::string{info->test_suite_name()} + "_" + info->name()
                                  : "unknown_test";
    return std::filesystem::path{name + ".log"};
}

/// @brief Relative paths live under kLogDir; absolute paths are kept as they are.
inline std::filesystem::path InLogDir(const std::filesystem::path& path)
{
    return path.is_absolute() ? path : kLogDir / path;
}

/// @brief Whole content of @p path, or an empty string if it cannot be opened.
[[nodiscard]] inline std::string ReadFile(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (!file.is_open())
        return {};

    std::ostringstream contents;
    contents << file.rdbuf();
    return contents.str();
}

// =============================================================================
// Builders
// =============================================================================

/// @brief Describes the whole LogSystem for a test. Set only what the test cares about.
///
///   TestConfig("my_logger")
///   TestConfig("x").File("x.log").Level(LogLevel::Warn)
///   TestConfig().Async()
class TestConfig {
public:
    TestConfig() = default;
    TestConfig(const char* name) { m_Config.Main.Name = name; }
    TestConfig(std::string name) { m_Config.Main.Name = std::move(name); }

    TestConfig& Level(LogLevel level)      { m_Config.Main.Level = level;   return *this; }
    TestConfig& Console(LogLevel level)    { m_Config.ConsoleLevel = level; return *this; }
    TestConfig& Async(bool on = true)      { m_Config.Async = on;           return *this; }
    TestConfig& QueueSize(std::uint32_t n) { m_Config.AsyncQueueSize = n;   return *this; }

    /// @brief Main log file. Defaults to lazy creation, append mode.
    TestConfig& File(std::filesystem::path path,
                     FileCreationMode      creation = FileCreationMode::Lazy,
                     FileOpenMode          mode     = FileOpenMode::Append)
    {
        FileSinkConfig file;
        file.Path     = std::move(path);
        file.Creation = creation;
        file.Mode     = mode;
        m_Config.Main.File = std::move(file);
        return *this;
    }

    [[nodiscard]] const LogSystemConfig& Get() const { return m_Config; }

private:
    LogSystemConfig m_Config;
};

/// @brief Describes a named logger. Converts to LoggerConfig, so it can be
/// passed straight to LogSystem::Create().
///
///   LogSystem::Create(NamedConfig("worker").Level(LogLevel::Warn));
class NamedConfig {
public:
    explicit NamedConfig(std::string name) { m_Config.Name = std::move(name); }

    NamedConfig& Level(LogLevel level)     { m_Config.Level = level; return *this; }
    NamedConfig& Async(bool on = true)     { m_Config.Async = on;    return *this; }

    /// @brief Dedicated log file. Defaults to lazy creation, append mode.
    NamedConfig& File(std::filesystem::path path,
                      FileCreationMode      creation = FileCreationMode::Lazy,
                      FileOpenMode          mode     = FileOpenMode::Append)
    {
        FileSinkConfig file;
        file.Path     = std::move(path);
        file.Creation = creation;
        file.Mode     = mode;
        m_Config.File = std::move(file);
        return *this;
    }

    operator const LoggerConfig&() const { return m_Config; }

private:
    LoggerConfig m_Config;
};

// =============================================================================
// ScopedRegistry
// =============================================================================

/// @brief RAII guard giving each test an isolated LogSystem.
///
/// Defaults (applied only if the test did not set them): console off, logs
/// under kLogDir, and a main log file unique to the test. The main log file
/// is deleted before Init(), so tests never have to clean it up.
class ScopedRegistry {
public:
    explicit ScopedRegistry(const TestConfig& options = {})
    {
        LogSystemConfig config = options.Get();

        if (!config.ConsoleLevel)
            config.ConsoleLevel = LogLevel::Off;

        if (config.LogDir.empty())
            config.LogDir = kLogDir;

        if (!config.Main.File)
            config.Main.File.emplace();

        if (config.Main.File->Path.empty())
            config.Main.File->Path = UniqueLogPath();

        // Same resolution rule the library uses: relative to LogDir, unless absolute.
        m_LogPath = config.Main.File->Path.is_absolute()
                        ? config.Main.File->Path
                        : config.LogDir / config.Main.File->Path;

        std::error_code ec;
        std::filesystem::remove(m_LogPath, ec);

        LogSystem::Shutdown();
        LogSystem::Init(config);
    }

    ~ScopedRegistry() { LogSystem::Shutdown(); }

    ScopedRegistry(const ScopedRegistry&)            = delete;
    ScopedRegistry& operator=(const ScopedRegistry&) = delete;
    ScopedRegistry(ScopedRegistry&&)                 = delete;
    ScopedRegistry& operator=(ScopedRegistry&&)      = delete;

    /// @brief Where the main logger writes its file.
    [[nodiscard]] const std::filesystem::path& LogPath() const { return m_LogPath; }

private:
    std::filesystem::path m_LogPath;
};

/// @brief Records every message emitted by the LogSystem through the public
/// `OnMessage` hook, so tests can assert on what was logged.
///
/// Create it after the ScopedRegistry. Shutdown() clears the hooks, but the
/// recorded messages stay readable, including those drained during shutdown.
class MessageRecorder {
public:
    MessageRecorder() : m_State(std::make_shared<State>())
    {
        LogSystem::SetOnMessage([state = m_State](const LogMessageEvent& event) {
            std::scoped_lock lock(state->Mutex);
            state->Messages.push_back(event);
        });
    }

    MessageRecorder(const MessageRecorder&)            = delete;
    MessageRecorder& operator=(const MessageRecorder&) = delete;

    [[nodiscard]] std::vector<LogMessageEvent> Messages() const
    {
        std::scoped_lock lock(m_State->Mutex);
        return m_State->Messages;
    }

    [[nodiscard]] std::size_t Count() const
    {
        std::scoped_lock lock(m_State->Mutex);
        return m_State->Messages.size();
    }

private:
    struct State {
        std::mutex Mutex;
        std::vector<LogMessageEvent> Messages;
    };

    std::shared_ptr<State> m_State;
};

} // namespace vigil::test
