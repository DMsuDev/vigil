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

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

using namespace vigil;
using vigil::test::AttachTestSink;
using vigil::test::InLogDir;
using vigil::test::NamedConfig;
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

/// Checks the level of the last message that reached @p sink (spdlog names: err, not error).
#define EXPECT_LAST_LEVEL(sink, lvl) EXPECT_EQ((sink)->last_level(), spdlog::level::lvl)

// =============================================================================
// Initialization / Shutdown
// =============================================================================

TEST(LogSystemTest, LifecycleCyclesAndIdempotence)
{
    LogSystem::Shutdown();
    EXPECT_FALSE(LogSystem::IsInitialized());

    {
        ScopedRegistry registry("first");
        EXPECT_TRUE(LogSystem::IsInitialized());

        // The first Init() wins; later calls are no-ops.
        LogSystem::Init(TestConfig("ignored").Get());
        EXPECT_EQ(LogSystem::Main().GetName(), "first");

        LogSystem::Shutdown();
        EXPECT_FALSE(LogSystem::IsInitialized());
        EXPECT_NO_THROW(LogSystem::Shutdown()); // idempotent
    }
    EXPECT_FALSE(LogSystem::IsInitialized());

    {   // Init() works again after a Shutdown(), with the new configuration.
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
// Main logger
// =============================================================================

TEST(LogSystemTest, MainLoggerNameAndInitialLevel)
{
    {
        ScopedRegistry registry;
        EXPECT_EQ(LogSystem::Main().GetName(), "Main"); // default name
        EXPECT_EQ(LogSystem::Main().GetLevel(), LogLevel::Trace);
    }
    {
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
    EXPECT_EQ(LogSystem::Find("promoted"), nullptr); // no longer a named logger

    // Unknown names leave the current main logger unchanged.
    LogSystem::SetMain("never_existed");
    EXPECT_EQ(LogSystem::Main().GetName(), "promoted");
}

// =============================================================================
// Named loggers
// =============================================================================

TEST(LogSystemTest, NamedLoggerLifecycle)
{
    ScopedRegistry registry;

    auto& first = LogSystem::Create("worker");
    EXPECT_EQ(&LogSystem::Create("worker"), &first);
    EXPECT_EQ(&LogSystem::Get("worker"),    &first);
    EXPECT_EQ(LogSystem::Find("worker"),    &first);

    // An existing logger wins: the new configuration is ignored.
    EXPECT_EQ(&LogSystem::Create(NamedConfig("worker").Level(LogLevel::Warn)), &first);
    EXPECT_EQ(first.GetLevel(), LogLevel::Trace);

    LogSystem::Remove("worker");
    EXPECT_EQ(LogSystem::Find("worker"), nullptr);

    // A removed name can be created again.
    EXPECT_EQ(LogSystem::Create(NamedConfig("worker").Level(LogLevel::Warn)).GetLevel(),
              LogLevel::Warn);
}

TEST(LogSystemTest, NamedLoggerErrorHandling)
{
    ScopedRegistry registry;

    EXPECT_THROW((void)LogSystem::Create(""),                    std::invalid_argument);
    EXPECT_THROW((void)LogSystem::Create(NamedConfig("")),       std::invalid_argument);
    EXPECT_THROW((void)LogSystem::Get("does_not_exist"),         std::runtime_error);

    EXPECT_EQ(LogSystem::Find("does_not_exist"), nullptr);
    EXPECT_NO_THROW(LogSystem::Remove("never_existed"));
    EXPECT_TRUE(LogSystem::IsInitialized());
}

// =============================================================================
// File sinks
// =============================================================================

TEST(LogFileTest, NamedLoggerSharesOrOwnsItsFile)
{
    ScopedRegistry registry;

    auto& shared = LogSystem::Create("shared");
    EXPECT_EQ(shared.Impl().FileSink(), LogSystem::Main().Impl().FileSink());

    auto& own = LogSystem::Create(NamedConfig("own").File("own.log"));
    EXPECT_NE(own.Impl().FileSink(), LogSystem::Main().Impl().FileSink());

    own.Info("creates the dedicated file");
    EXPECT_TRUE(fs::exists(InLogDir("own.log")));
}

TEST(LogFileTest, RelativePathsUseLogDirAndAbsolutePathsDoNot)
{
    const auto absolute = fs::absolute(InLogDir("absolute.log"));

    ScopedRegistry registry(TestConfig("paths").File(absolute));
    LogSystem::Main().Info("written to the absolute path");

    EXPECT_TRUE(fs::exists(absolute));
    EXPECT_EQ(registry.LogPath(), absolute);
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

TEST(LogFileTest, ImmediateCreationAndFileModes)
{
    {   // Immediate: the file exists right after Init().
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

    EXPECT_GT(createWithMode("appending",   FileOpenMode::Append),   0u); // keeps old content
    EXPECT_EQ(createWithMode("truncating",  FileOpenMode::Truncate), 0u); // clears it
}

// =============================================================================
// Levels
// =============================================================================

TEST(LoggerTest, SeverityThresholdFiltersLowerLevels)
{
    ScopedRegistry registry;
    auto& logger = LogSystem::Main();
    auto  sink   = AttachTestSink(logger);

    std::size_t delivered = 0;
    for (std::size_t i = 0; i < std::size(kAllLevels); ++i)
    {
        logger.SetLevel(kAllLevels[i]);
        EXPECT_EQ(logger.GetLevel(), kAllLevels[i]);

        LogAllSeverities(logger);
        delivered += 6 - i; // Trace keeps 6, Critical keeps 1, Off keeps 0

        EXPECT_EQ(sink->msg_counter(), delivered) << "threshold " << ToString(kAllLevels[i]);
    }
}

TEST(LoggerTest, LevelChangesApplyOnlyToLaterMessages)
{
    ScopedRegistry registry;
    auto& logger = LogSystem::Main();
    auto  sink   = AttachTestSink(logger);

    logger.Info("before the change");
    logger.SetLevel(LogLevel::Error);
    logger.Info("after the change");

    EXPECT_EQ(sink->msg_counter(), 1u);
}

TEST(LogSystemTest, GlobalAndPerLoggerLevels)
{
    ScopedRegistry registry;

    auto& a = LogSystem::Create("a");
    auto& b = LogSystem::Create("b");

    LogSystem::SetLevel("a", LogLevel::Critical);
    EXPECT_EQ(a.GetLevel(), LogLevel::Critical);
    EXPECT_EQ(b.GetLevel(), LogLevel::Trace);
    EXPECT_EQ(LogSystem::Main().GetLevel(), LogLevel::Trace);

    LogSystem::SetGlobalLevel(LogLevel::Error);
    EXPECT_EQ(a.GetLevel(), LogLevel::Error);
    EXPECT_EQ(b.GetLevel(), LogLevel::Error);
    EXPECT_EQ(LogSystem::Main().GetLevel(), LogLevel::Error);

    EXPECT_NO_THROW(LogSystem::SetLevel("missing", LogLevel::Off));
}

// =============================================================================
// Formatting and flushing
// =============================================================================

TEST(LoggerTest, MessagesAreFormattedOnlyWhenArgumentsAreGiven)
{
    ScopedRegistry registry;
    auto sink = AttachTestSink(LogSystem::Main());

    LogSystem::Main().Info("value is {}", 42);
    LogSystem::Main().Warn("name={} id={}", "Alice", 7);
    LogSystem::Main().Info("literal {}"); // no arguments: logged verbatim

    const auto lines = sink->lines();
    ASSERT_EQ(lines.size(), 3u);
    // Only the message is checked; timestamp, level and name are spdlog's job.
    EXPECT_NE(lines[0].find("value is 42"),     std::string::npos);
    EXPECT_NE(lines[1].find("name=Alice id=7"), std::string::npos);
    EXPECT_NE(lines[2].find("literal {}"),      std::string::npos);
}

TEST(LoggerTest, FlushBehavior)
{
    ScopedRegistry registry;
    auto& logger = LogSystem::Main();
    auto  sinkA  = AttachTestSink(logger);
    auto  sinkB  = AttachTestSink(logger);

    // Flush() reaches every attached sink.
    logger.Flush();
    logger.Flush();
    EXPECT_EQ(sinkA->flush_counter(), 2u);
    EXPECT_EQ(sinkB->flush_counter(), 2u);

    // Warn and above flush automatically; lower levels do not.
    logger.Info("no automatic flush");
    EXPECT_EQ(sinkA->flush_counter(), 2u);
    logger.Warn("automatic flush");
    EXPECT_EQ(sinkA->flush_counter(), 3u);
}

TEST(LogSystemTest, SystemFlushTargetsTheRightLoggers)
{
    ScopedRegistry registry;

    auto& named    = LogSystem::Create("named");
    auto  mainSink  = AttachTestSink(LogSystem::Main());
    auto  namedSink = AttachTestSink(named);

    LogSystem::Flush("named");
    EXPECT_EQ(namedSink->flush_counter(), 1u);
    EXPECT_EQ(mainSink->flush_counter(),  0u);

    EXPECT_NO_THROW(LogSystem::Flush("never_existed"));
    EXPECT_EQ(mainSink->flush_counter(), 0u);

    LogSystem::FlushAll();
    EXPECT_EQ(mainSink->flush_counter(),  1u);
    EXPECT_EQ(namedSink->flush_counter(), 2u);
}

// =============================================================================
// Free functions and macros
// =============================================================================

TEST(LoggingMacroTest, MainMacrosForwardTheCorrectLevel)
{
    ScopedRegistry registry;
    auto sink = AttachTestSink(LogSystem::Main());

    VIGIL_LOG_TRACE("t");    EXPECT_LAST_LEVEL(sink, trace);
    VIGIL_LOG_DEBUG("d");    EXPECT_LAST_LEVEL(sink, debug);
    VIGIL_LOG_INFO("i");     EXPECT_LAST_LEVEL(sink, info);
    VIGIL_LOG_WARN("w");     EXPECT_LAST_LEVEL(sink, warn);
    VIGIL_LOG_ERROR("e");    EXPECT_LAST_LEVEL(sink, err);
    VIGIL_LOG_CRITICAL("c"); EXPECT_LAST_LEVEL(sink, critical);

    EXPECT_EQ(sink->msg_counter(), 6u);
}

TEST(LoggingMacroTest, FreeFunctionsLogThroughTheMainLogger)
{
    ScopedRegistry registry;
    auto sink = AttachTestSink(LogSystem::Main());

    vigil::Trace("t");    EXPECT_LAST_LEVEL(sink, trace);
    vigil::Debug("d");    EXPECT_LAST_LEVEL(sink, debug);
    vigil::Info("i");     EXPECT_LAST_LEVEL(sink, info);
    vigil::Warn("w");     EXPECT_LAST_LEVEL(sink, warn);
    vigil::Error("e");    EXPECT_LAST_LEVEL(sink, err);
    vigil::Critical("c"); EXPECT_LAST_LEVEL(sink, critical);

    vigil::Log(LogLevel::Warn, "runtime level");
    EXPECT_LAST_LEVEL(sink, warn);
    vigil::Info("x={} y={} z={}", 1, 2.5f, "hello");

    const auto lines = sink->lines();
    ASSERT_EQ(lines.size(), 8u);
    EXPECT_NE(lines.back().find("x=1 y=2.5 z=hello"), std::string::npos);
}

TEST(LoggingMacroTest, MacrosRespectTheRuntimeLevel)
{
    ScopedRegistry registry;
    auto sink = AttachTestSink(LogSystem::Main());

    LogSystem::Main().SetLevel(LogLevel::Error);

    VIGIL_LOG_TRACE("dropped");
    VIGIL_LOG_DEBUG("dropped");
    VIGIL_LOG_INFO("dropped");
    VIGIL_LOG_WARN("dropped");
    VIGIL_LOG_ERROR("kept");
    VIGIL_LOG_CRITICAL("kept");

    EXPECT_EQ(sink->msg_counter(), 2u);
}

TEST(LoggingMacroTest, NamedMacroRoutesToTheNamedLogger)
{
    ScopedRegistry registry;

    auto& named     = LogSystem::Create("MacroNetwork");
    auto  mainSink  = AttachTestSink(LogSystem::Main());
    auto  namedSink = AttachTestSink(named);

    VIGIL_LOG_NAMED("MacroNetwork", LogLevel::Error, "connection failed: {}", 7);

    EXPECT_EQ(namedSink->msg_counter(), 1u);
    EXPECT_EQ(mainSink->msg_counter(),  0u);
    EXPECT_NE(namedSink->lines()[0].find("connection failed: 7"), std::string::npos);

    // The named logger's own level applies.
    named.SetLevel(LogLevel::Critical);
    VIGIL_LOG_NAMED("MacroNetwork", LogLevel::Error, "dropped");
    EXPECT_EQ(namedSink->msg_counter(), 1u);

    // Unknown names are created on demand.
    ASSERT_EQ(LogSystem::Find("OnDemand"), nullptr);
    VIGIL_LOG_NAMED("OnDemand", LogLevel::Info, "creates the logger");
    EXPECT_NE(LogSystem::Find("OnDemand"), nullptr);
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
