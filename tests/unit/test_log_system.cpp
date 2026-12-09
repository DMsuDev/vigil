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

#include "vigil/logging/log_system.h"

#include "test_helpers.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace vigil;
using vigil::test::InLogDir;
using vigil::test::MessageRecorder;
using vigil::test::NamedConfig;
using vigil::test::ReadFile;
using vigil::test::ScopedRegistry;
using vigil::test::TestConfig;

namespace fs = std::filesystem;

namespace {

constexpr LogLevel kAllLevels[] = {
    LogLevel::Trace, LogLevel::Debug, LogLevel::Info, LogLevel::Warn,
    LogLevel::Error, LogLevel::Critical, LogLevel::Off,
};

/// Sends one message per severity (6 in total).
void LogAllSeverities(Logger& logger)
{
    logger.Trace("trace");
    logger.Debug("debug");
    logger.Info("info");
    logger.Warn("warn");
    logger.Error("error");
    logger.Critical("critical");
}

} // namespace

// =============================================================================
// Initialization / Shutdown
// =============================================================================

TEST(LogSystemTest, LifecycleCyclesAndIdempotence)
{
    LogSystem::Shutdown();
    EXPECT_FALSE(LogSystem::IsInitialized());

    {   // First Init() establishes the active main logger; duplicate calls are ignored.
        ScopedRegistry registry("first");
        EXPECT_TRUE(LogSystem::IsInitialized());

        LogSystem::Init(TestConfig("ignored").Get());
        EXPECT_EQ(LogSystem::Main().GetName(), "first");

        LogSystem::Shutdown();
        EXPECT_FALSE(LogSystem::IsInitialized());
        EXPECT_NO_THROW(LogSystem::Shutdown()); // idempotent
    }
    EXPECT_FALSE(LogSystem::IsInitialized());

    {   // Re-initializing after Shutdown() applies the new configuration cleanly.
        ScopedRegistry registry("second");
        EXPECT_EQ(LogSystem::Main().GetName(), "second");
    }
}

TEST(LogSystemTest, PreInitBehavior)
{
    LogSystem::Shutdown();
    EXPECT_FALSE(LogSystem::IsInitialized());

    EXPECT_THROW((void)LogSystem::Main(),      std::logic_error);
    EXPECT_THROW((void)LogSystem::Create("x"), std::logic_error);
    EXPECT_THROW((void)LogSystem::Get("x"),    std::logic_error);

    // Everything else is documented to be a silent no-op.
    EXPECT_EQ(LogSystem::Find("x"), nullptr);
    EXPECT_NO_THROW({
        LogSystem::Remove("x");
        LogSystem::SetMain("x");
        LogSystem::SetLevel("x", LogLevel::Error);
        LogSystem::SetGlobalLevel(LogLevel::Error);
        LogSystem::SetGlobalFileLevel(LogLevel::Error);
        LogSystem::SetConsoleLevel(LogLevel::Error);
        LogSystem::Flush("x");
        LogSystem::FlushAll();
    });
}

#if !defined(VIGIL_ENABLE_ASSERTS)

// With assertions enabled the same calls abort (see AssertDeathTest).
TEST(LogSystemTest, LoggingBeforeInitIsDroppedWithoutThrowing)
{
    LogSystem::Shutdown();

    EXPECT_NO_THROW({
        Info("dropped");
        Info("dropped {}", 1);
        VIGIL_LOG_WARN("dropped");
        VIGIL_LOG_NAMED("net", LogLevel::Error, "dropped");
    });
    EXPECT_FALSE(LogSystem::IsInitialized());
}

#endif // !VIGIL_ENABLE_ASSERTS

// =============================================================================
// Main & named loggers
// =============================================================================

TEST(LogSystemTest, MainLoggerNameAndInitialLevel)
{
    {   // Default configuration uses "Main" at Trace level.
        ScopedRegistry registry;
        EXPECT_EQ(LogSystem::Main().GetName(), "Main");
        EXPECT_EQ(LogSystem::Main().GetLevel(), LogLevel::Trace);
    }
    {   // Custom main logger name and initial threshold.
        ScopedRegistry registry(TestConfig("app").Level(LogLevel::Error));
        EXPECT_EQ(LogSystem::Main().GetName(), "app");
        EXPECT_EQ(LogSystem::Main().GetLevel(), LogLevel::Error);
    }
}

TEST(LogSystemTest, SetMainPromotesANamedLogger)
{
    ScopedRegistry registry("setmain_host");

    LogSystem::Create("promoted");
    LogSystem::SetMain("promoted");

    EXPECT_EQ(LogSystem::Main().GetName(), "promoted");
    EXPECT_EQ(LogSystem::Find("promoted"), nullptr); // removed from the named registry

    // Unknown names leave the current main logger unchanged.
    LogSystem::SetMain("never_existed");
    EXPECT_EQ(LogSystem::Main().GetName(), "promoted");
}

TEST(LogSystemTest, NamedLoggerLifecycleAndErrorHandling)
{
    ScopedRegistry registry;

    // Creation and lookup return the same underlying instance.
    auto& first = LogSystem::Create("worker");
    EXPECT_EQ(&LogSystem::Create("worker"), &first);
    EXPECT_EQ(&LogSystem::Get("worker"),    &first);
    EXPECT_EQ(LogSystem::Find("worker"),    &first);

    // An existing logger wins: subsequent configuration is ignored.
    EXPECT_EQ(&LogSystem::Create(NamedConfig("worker").Level(LogLevel::Warn)), &first);
    EXPECT_EQ(first.GetLevel(), LogLevel::Trace);

    // Removing frees the name so it can be re-created with new settings.
    LogSystem::Remove("worker");
    EXPECT_EQ(LogSystem::Find("worker"), nullptr);
    EXPECT_EQ(LogSystem::Create(NamedConfig("worker").Level(LogLevel::Warn)).GetLevel(),
              LogLevel::Warn);

    // Invalid names and missing lookups report errors predictably.
    EXPECT_THROW((void)LogSystem::Create(""),              std::invalid_argument);
    EXPECT_THROW((void)LogSystem::Create(NamedConfig("")), std::invalid_argument);
    EXPECT_THROW((void)LogSystem::Get("does_not_exist"),   std::runtime_error);

    EXPECT_EQ(LogSystem::Find("does_not_exist"), nullptr);
    EXPECT_NO_THROW(LogSystem::Remove("never_existed"));
    EXPECT_TRUE(LogSystem::IsInitialized());
}

// =============================================================================
// Log files & sink filtering
// =============================================================================

TEST(LogFileTest, NamedLoggerSharesOrOwnsItsFile)
{
    ScopedRegistry registry;

    auto& shared           = LogSystem::Create("shared");
    auto& configuredShared = LogSystem::Create(NamedConfig("configured_shared"));
    auto& own              = LogSystem::Create(NamedConfig("own").File("own.log"));

    LogSystem::Main().Info("main message");
    shared.Info("simple shared message");
    configuredShared.Info("configured shared message");
    own.Info("dedicated message");
    LogSystem::FlushAll();

    const std::string mainOutput = ReadFile(registry.LogPath());
    const std::string ownOutput  = ReadFile(InLogDir("own.log"));

    EXPECT_NE(mainOutput.find("main message"),              std::string::npos);
    EXPECT_NE(mainOutput.find("simple shared message"),     std::string::npos);
    EXPECT_NE(mainOutput.find("configured shared message"), std::string::npos);
    EXPECT_EQ(mainOutput.find("dedicated message"),         std::string::npos);

    EXPECT_NE(ownOutput.find("dedicated message"),         std::string::npos);
    EXPECT_EQ(ownOutput.find("main message"),              std::string::npos);
    EXPECT_EQ(ownOutput.find("simple shared message"),     std::string::npos);
    EXPECT_EQ(ownOutput.find("configured shared message"), std::string::npos);
}

TEST(LogFileTest, RelativePathsUseLogDirAndAbsolutePathsDoNot)
{
    const auto absolute = fs::absolute(InLogDir("absolute.log"));

    ScopedRegistry registry(TestConfig("paths").File(absolute));
    LogSystem::Main().Info("written to the absolute path");

    EXPECT_TRUE(fs::exists(absolute));
    EXPECT_EQ(registry.LogPath(), absolute);
}

TEST(LogFileTest, DefaultFileNamesAreDerivedFromLoggerNames)
{
    for (const char* loggerName : { "generated_name", "already.log" })
    {
        LogSystem::Shutdown();

        LogSystemConfig config;
        config.Main.Name    = loggerName;
        config.LogDir       = InLogDir("");
        config.ConsoleLevel = LogLevel::Off;

        const auto logPath      = InLogDir(loggerName);
        const auto expectedPath = logPath.extension().empty()
                                      ? fs::path{logPath.string() + ".log"}
                                      : logPath;
        std::error_code ec;
        fs::remove(expectedPath, ec);

        LogSystem::Init(config);
        LogSystem::Main().Info("uses the default filename");
        LogSystem::FlushAll();

        EXPECT_TRUE(fs::exists(expectedPath)) << expectedPath;
        LogSystem::Shutdown();
    }
}

TEST(LogFileTest, FileIsCreatedLazilyOnlyByMessagesThatPassTheFileLevel)
{
    ScopedRegistry registry(TestConfig("lazy").File("lazy.log"));

    LogSystem::FlushAll();
    EXPECT_FALSE(fs::exists(registry.LogPath())) << "A flush alone must not create the file";

    LogSystem::SetGlobalFileLevel(LogLevel::Error);
    LogSystem::Main().Info("below the file level");
    EXPECT_FALSE(fs::exists(registry.LogPath()))
        << "File was created by a message below the file level";

    LogSystem::Main().Error("above the file level");
    EXPECT_TRUE(fs::exists(registry.LogPath()));
}

TEST(LogFileTest, SetGlobalFileLevelAppliesToDedicatedFiles)
{
    ScopedRegistry registry;
    auto& dedicated = LogSystem::Create(
        NamedConfig("Dedicated").File("dedicated_level.log"));

    LogSystem::SetGlobalFileLevel(LogLevel::Error);
    dedicated.Info("filtered from dedicated file");
    dedicated.Error("written to dedicated file");
    LogSystem::FlushAll();

    const std::string contents = ReadFile(InLogDir("dedicated_level.log"));
    EXPECT_EQ(contents.find("filtered from dedicated file"), std::string::npos);
    EXPECT_NE(contents.find("written to dedicated file"),    std::string::npos);
}

TEST(LogFileTest, ImmediateCreationAndFileModes)
{
    {   // Immediate mode creates the file on disk as soon as Init() completes.
        ScopedRegistry registry(
            TestConfig("immediate").File("immediate.log", FileCreationMode::Immediate));
        EXPECT_TRUE(fs::exists(registry.LogPath()));
    }

    ScopedRegistry registry;
    const auto path = InLogDir("modes.log");

    const auto createWithMode = [&](const char* name, FileOpenMode mode) {
        std::ofstream(path) << "previous content\n";
        LogSystem::Create(NamedConfig(name).File("modes.log", FileCreationMode::Immediate, mode));
        return fs::file_size(path);
    };

    EXPECT_GT(createWithMode("appending",  FileOpenMode::Append),   0u); // preserves old content
    EXPECT_EQ(createWithMode("truncating", FileOpenMode::Truncate), 0u); // clears old content
}

TEST(LogFileTest, InvalidFilePathIsContainedForImmediateAndLazyCreation)
{
    // Create a regular file to act as an invalid parent directory path across all OSes.
    const auto blockingFile = fs::absolute(InLogDir("not_a_directory.txt"));
    {
        std::ofstream file(blockingFile);
        ASSERT_TRUE(file.is_open());
        file << "block";
    }

    {   // Immediate mode: sink initialization fails gracefully and leaves console logging intact.
        ScopedRegistry registry(
            TestConfig("bad_immediate")
                .File(blockingFile / "child.log", FileCreationMode::Immediate));

        EXPECT_TRUE(LogSystem::IsInitialized());
        EXPECT_NO_THROW(LogSystem::Main().Info("console path remains usable"));
    }

    {   // Lazy mode: deferred sink creation fails on first log call without throwing or crashing.
        ScopedRegistry registry(
            TestConfig("bad_lazy")
                .File(blockingFile / "child.log", FileCreationMode::Lazy));

        EXPECT_NO_THROW(LogSystem::Main().Info("trigger deferred file creation"));
        EXPECT_NO_THROW(LogSystem::FlushAll());
    }
}

// =============================================================================
// Levels & formatting
// =============================================================================

TEST(LogLevelTest, ToStringCoversEveryLevelAndUnknownValues)
{
    EXPECT_EQ(ToString(LogLevel::Trace),    "Trace");
    EXPECT_EQ(ToString(LogLevel::Debug),    "Debug");
    EXPECT_EQ(ToString(LogLevel::Info),     "Info");
    EXPECT_EQ(ToString(LogLevel::Warn),     "Warn");
    EXPECT_EQ(ToString(LogLevel::Error),    "Error");
    EXPECT_EQ(ToString(LogLevel::Critical), "Critical");
    EXPECT_EQ(ToString(LogLevel::Off),      "Off");
    EXPECT_EQ(ToString(static_cast<LogLevel>(99)), "Unknown");
}

TEST(LoggerTest, SeverityThresholdFiltersLowerLevels)
{
    ScopedRegistry registry;
    auto& logger = LogSystem::Main();
    MessageRecorder messages;

    std::size_t delivered = 0;
    for (std::size_t i = 0; i < std::size(kAllLevels); ++i)
    {
        logger.SetLevel(kAllLevels[i]);
        EXPECT_EQ(logger.GetLevel(), kAllLevels[i]);

        LogAllSeverities(logger);
        delivered += 6 - i; // Trace keeps 6, Critical keeps 1, Off keeps 0

        EXPECT_EQ(messages.Count(), delivered) << "threshold " << ToString(kAllLevels[i]);
    }
}

TEST(LoggerTest, LevelChangesApplyOnlyToLaterMessages)
{
    ScopedRegistry registry;
    auto& logger = LogSystem::Main();
    MessageRecorder messages;

    logger.Info("before the change");
    logger.SetLevel(LogLevel::Error);
    logger.Info("after the change");

    const auto received = messages.Messages();
    ASSERT_EQ(received.size(), 1u);
    EXPECT_EQ(received[0].Message, "before the change");
}

TEST(LogSystemTest, GlobalConsoleAndPerLoggerLevels)
{
    ScopedRegistry registry;

    auto& a = LogSystem::Create("a");
    auto& b = LogSystem::Create("b");

    LogSystem::SetLevel("a", LogLevel::Critical);
    EXPECT_EQ(a.GetLevel(), LogLevel::Critical);
    EXPECT_EQ(b.GetLevel(), LogLevel::Trace);
    EXPECT_EQ(LogSystem::Main().GetLevel(), LogLevel::Trace);

    std::vector<LevelChangeEvent> changes;
    LogSystem::SetOnLevelChange([&](const LevelChangeEvent& event) {
        changes.push_back(event);
    });

    LogSystem::SetConsoleLevel(LogLevel::Error);
    LogSystem::SetGlobalLevel(LogLevel::Error);

    EXPECT_EQ(a.GetLevel(), LogLevel::Error);
    EXPECT_EQ(b.GetLevel(), LogLevel::Error);
    EXPECT_EQ(LogSystem::Main().GetLevel(), LogLevel::Error);
    ASSERT_EQ(changes.size(), 1u);
    EXPECT_EQ(changes[0].NewLevel, LogLevel::Error);

    EXPECT_NO_THROW(LogSystem::SetLevel("missing", LogLevel::Off));
}

TEST(LoggerTest, MessagesAreFormattedOnlyWhenArgumentsAreGiven)
{
    ScopedRegistry registry;
    MessageRecorder messages;

    LogSystem::Main().Info("value is {}", 42);
    LogSystem::Main().Warn("name={} id={}", "Alice", 7);
    LogSystem::Main().Info("literal {}"); // no arguments: logged verbatim

    const auto received = messages.Messages();
    ASSERT_EQ(received.size(), 3u);
    EXPECT_EQ(received[0].Message, "value is 42");
    EXPECT_EQ(received[1].Message, "name=Alice id=7");
    EXPECT_EQ(received[2].Message, "literal {}");
}

TEST(LoggerTest, FlushBehaviorAndSystemTargeting)
{
    ScopedRegistry registry;
    auto& logger = LogSystem::Main();

    logger.Info("explicit flush");
    logger.Flush();
    EXPECT_NE(ReadFile(registry.LogPath()).find("explicit flush"), std::string::npos);

    logger.Warn("automatic flush"); // Warn and above flush automatically
    EXPECT_NE(ReadFile(registry.LogPath()).find("automatic flush"), std::string::npos);

    LogSystem::Create("named");
    std::vector<std::string> flushed;
    LogSystem::SetOnFlush([&](const FlushEvent& event) {
        flushed.emplace_back(event.LoggerName);
    });

    LogSystem::Flush("named");
    ASSERT_EQ(flushed.size(), 1u);
    EXPECT_EQ(flushed[0], "named");

    EXPECT_NO_THROW(LogSystem::Flush("never_existed"));
    EXPECT_EQ(flushed.size(), 1u);

    LogSystem::FlushAll();
    EXPECT_EQ(std::count(flushed.begin(), flushed.end(), "Main"),  1);
    EXPECT_EQ(std::count(flushed.begin(), flushed.end(), "named"), 2);
}

// =============================================================================
// Free functions and macros
// =============================================================================

TEST(LoggingMacroTest, MainMacrosForwardTheCorrectLevel)
{
    ScopedRegistry registry;
    MessageRecorder messages;

    VIGIL_LOG_TRACE("t");
    VIGIL_LOG_DEBUG("d");
    VIGIL_LOG_INFO("i");
    VIGIL_LOG_WARN("w");
    VIGIL_LOG_ERROR("e");
    VIGIL_LOG_CRITICAL("c");

    const auto received = messages.Messages();
    ASSERT_EQ(received.size(), 6u);
    for (std::size_t i = 0; i < received.size(); ++i)
        EXPECT_EQ(received[i].Level, kAllLevels[i]);
}

TEST(LoggingMacroTest, FreeFunctionsLogThroughTheMainLogger)
{
    ScopedRegistry registry;
    MessageRecorder messages;

    vigil::Trace("t");
    vigil::Debug("d");
    vigil::Info("i");
    vigil::Warn("w");
    vigil::Error("e");
    vigil::Critical("c");

    vigil::Log(LogLevel::Warn, "runtime level");
    vigil::Log(LogLevel::Warn, "formatted {}", 7);
    vigil::Info("x={} y={} z={}", 1, 2.5f, "hello");

    const auto received = messages.Messages();
    ASSERT_EQ(received.size(), 9u);
    for (std::size_t i = 0; i < 6; ++i)
        EXPECT_EQ(received[i].Level, kAllLevels[i]);
    EXPECT_EQ(received[6].Level, LogLevel::Warn);
    EXPECT_EQ(received[7].Message, "formatted 7");
    EXPECT_EQ(received[8].Message, "x=1 y=2.5 z=hello");
}

TEST(LoggingMacroTest, MacrosRespectTheRuntimeLevel)
{
    ScopedRegistry registry;
    MessageRecorder messages;

    LogSystem::Main().SetLevel(LogLevel::Error);

    VIGIL_LOG_TRACE("dropped");
    VIGIL_LOG_DEBUG("dropped");
    VIGIL_LOG_INFO("dropped");
    VIGIL_LOG_WARN("dropped");
    VIGIL_LOG_ERROR("kept");
    VIGIL_LOG_CRITICAL("kept");

    const auto received = messages.Messages();
    ASSERT_EQ(received.size(), 2u);
    EXPECT_EQ(received[0].Level, LogLevel::Error);
    EXPECT_EQ(received[1].Level, LogLevel::Critical);
}

TEST(LoggingMacroTest, NamedMacroRoutesToTheNamedLogger)
{
    ScopedRegistry registry;

    auto& named = LogSystem::Create("MacroNetwork");
    MessageRecorder messages;

    VIGIL_LOG_NAMED("MacroNetwork", LogLevel::Error, "connection failed: {}", 7);

    auto received = messages.Messages();
    ASSERT_EQ(received.size(), 1u);
    EXPECT_EQ(received[0].LoggerName, "MacroNetwork");
    EXPECT_EQ(received[0].Message, "connection failed: 7");

    // The named logger's own level applies.
    named.SetLevel(LogLevel::Critical);
    VIGIL_LOG_NAMED("MacroNetwork", LogLevel::Error, "dropped");
    EXPECT_EQ(messages.Count(), 1u);

    // Unknown names are created on demand.
    ASSERT_EQ(LogSystem::Find("OnDemand"), nullptr);
    VIGIL_LOG_NAMED("OnDemand", LogLevel::Info, "creates the logger");
    EXPECT_NE(LogSystem::Find("OnDemand"), nullptr);
    received = messages.Messages();
    ASSERT_EQ(received.size(), 2u);
    EXPECT_EQ(received[1].LoggerName, "OnDemand");
}

TEST(LoggingMacroTest, IsLevelActiveMatchesCompileTimeSeverityOrdering)
{
    static_assert(IsLevelActive(LogLevel::Trace) ==
                  (VIGIL_LEVEL_TRACE >= VIGIL_ACTIVE_LOG_LEVEL));
    static_assert(IsLevelActive(LogLevel::Info) ==
                  (VIGIL_LEVEL_INFO >= VIGIL_ACTIVE_LOG_LEVEL));
    static_assert(IsLevelActive(LogLevel::Critical) ==
                  (VIGIL_LEVEL_CRITICAL >= VIGIL_ACTIVE_LOG_LEVEL));

    // Error is active in any sane build.
    EXPECT_TRUE(IsLevelActive(LogLevel::Error));
}
