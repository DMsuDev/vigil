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

#include "vigil/logging/scoped_logger.h"

#include "test_helpers.h"

#include <gtest/gtest.h>

#include <chrono>
#include <thread>

using namespace vigil;

#ifdef VIGIL_ENABLE_SCOPED_LOG

// =============================================================================
// Basic behaviour
// =============================================================================

TEST(ScopedLoggerTest, EmitsEntryAndExitMessages)
{
    vigil::test::ScopedRegistry registry;
    vigil::test::MessageRecorder messages;

    { ScopedLogger scope("BasicScope"); }

    const auto events = messages.Messages();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_NE(events[0].Message.find(">>"),          std::string::npos);
    EXPECT_NE(events[0].Message.find("BasicScope"),  std::string::npos);
    EXPECT_NE(events[1].Message.find("<<"),          std::string::npos);
    EXPECT_NE(events[1].Message.find("BasicScope"),  std::string::npos);
}

TEST(ScopedLoggerTest, ExitMessageContainsElapsedTimeInMs)
{
    vigil::test::ScopedRegistry registry;
    vigil::test::MessageRecorder messages;

    {
        ScopedLogger scope("TimedScope");
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    const auto events = messages.Messages();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_NE(events[1].Message.find("ms"), std::string::npos);
}

// =============================================================================
// Level filtering
// =============================================================================

TEST(ScopedLoggerTest, ScopeBelowActiveLevelProducesNoMessages)
{
    vigil::test::ScopedRegistry registry;
    auto& logger = LogSystem::Main();
    vigil::test::MessageRecorder messages;

    logger.SetLevel(LogLevel::Warn);
    { ScopedLogger scope("FilteredScope", LogLevel::Trace); } // Trace < Warn

    EXPECT_EQ(messages.Count(), 0u);
}

TEST(ScopedLoggerTest, ScopeAtActiveLevelProducesBothMessages)
{
    vigil::test::ScopedRegistry registry;
    auto& logger = LogSystem::Main();
    vigil::test::MessageRecorder messages;

    logger.SetLevel(LogLevel::Warn);
    { ScopedLogger scope("VisibleScope", LogLevel::Warn); } // Warn >= Warn

    EXPECT_EQ(messages.Count(), 2u);
}

// =============================================================================
// Nesting
// =============================================================================

TEST(ScopedLoggerTest, NestedScopesProduceMessagesInCorrectOrder)
{
    vigil::test::ScopedRegistry registry;
    vigil::test::MessageRecorder messages;

    {
        ScopedLogger outer("OuterScope");
        { ScopedLogger inner("InnerScope"); }
    }

    // Expected order: outer>>, inner>>, inner<<, outer<<
    const auto events = messages.Messages();
    ASSERT_EQ(events.size(), 4u);
    EXPECT_NE(events[0].Message.find(">> OuterScope"), std::string::npos);
    EXPECT_NE(events[1].Message.find(">> InnerScope"), std::string::npos);
    EXPECT_NE(events[2].Message.find("<< InnerScope"), std::string::npos);
    EXPECT_NE(events[3].Message.find("<< OuterScope"), std::string::npos);
}

// =============================================================================
// Macros
// =============================================================================

TEST(ScopedLoggerTest, VIGIL_SCOPED_LOGEmitsEntryAndExit)
{
    vigil::test::ScopedRegistry registry;
    vigil::test::MessageRecorder messages;

    { VIGIL_SCOPED_LOG("MacroScope"); }

    const auto events = messages.Messages();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_NE(events[0].Message.find(">> MacroScope"), std::string::npos);
    EXPECT_NE(events[1].Message.find("<< MacroScope"), std::string::npos);
}

static void HelperForFunctionMacroTest()
{
    VIGIL_SCOPED_LOG_FUNCTION();
}

TEST(ScopedLoggerTest, VIGIL_SCOPED_LOG_FUNCTIONIncludesFunctionName)
{
    vigil::test::ScopedRegistry registry;
    vigil::test::MessageRecorder messages;

    HelperForFunctionMacroTest();

    const auto events = messages.Messages();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_NE(events[0].Message.find("HelperForFunctionMacroTest"), std::string::npos);
    EXPECT_NE(events[1].Message.find("HelperForFunctionMacroTest"), std::string::npos);
    EXPECT_NE(events[0].Message.find(">>"), std::string::npos);
    EXPECT_NE(events[1].Message.find("<<"), std::string::npos);
}

TEST(ScopedLoggerTest, VIGIL_SCOPED_LOG_LEVELUsesExplicitLevel)
{
    vigil::test::ScopedRegistry registry;
    auto& logger = LogSystem::Main();
    vigil::test::MessageRecorder messages;

    logger.SetLevel(LogLevel::Warn);

    { VIGIL_SCOPED_LOG_LEVEL("Filtered",  LogLevel::Debug); } // Debug < Warn — dropped
    { VIGIL_SCOPED_LOG_LEVEL("Visible",   LogLevel::Warn);  } // Warn >= Warn — kept

    const auto events = messages.Messages();
    ASSERT_EQ(events.size(), 2u); // only the second scope's two messages
    EXPECT_NE(events[0].Message.find("Visible"), std::string::npos);
    EXPECT_EQ(events[0].Level, LogLevel::Warn);
    EXPECT_EQ(events[1].Level, LogLevel::Warn);
}

TEST(ScopedLoggerTest, VIGIL_SCOPE_BEGIN_ENDPairBehavesLikeTheObjectForm)
{
    vigil::test::ScopedRegistry registry;
    vigil::test::MessageRecorder messages;

    {
        VIGIL_SCOPE_BEGIN_LEVEL("ManualScope", LogLevel::Info);
        VIGIL_SCOPE_END();
    }

    const auto events = messages.Messages();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_NE(events[0].Message.find(">> ManualScope"), std::string::npos);
    EXPECT_NE(events[1].Message.find("<< ManualScope"), std::string::npos);
}

// =============================================================================
// Owning string constructor
// =============================================================================

TEST(ScopedLoggerTest, OwningStringConstructorPreservesName)
{
    vigil::test::ScopedRegistry registry;
    vigil::test::MessageRecorder messages;

    {
        std::string name = "DynamicScope";
        ScopedLogger scope(std::move(name));
    }

    const auto events = messages.Messages();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_NE(events[0].Message.find(">> DynamicScope"), std::string::npos);
    EXPECT_NE(events[1].Message.find("<< DynamicScope"), std::string::npos);
}

#else // !VIGIL_ENABLE_SCOPED_LOG

TEST(ScopedLoggerTest, MacrosAreNoOpsWhenFeatureIsDisabled)
{
    VIGIL_SCOPED_LOG("noop");
    VIGIL_SCOPED_LOG_FUNCTION();
    SUCCEED() << "Macros compile to no-op when VIGIL_ENABLE_SCOPED_LOG is not defined.";
}

#endif // VIGIL_ENABLE_SCOPED_LOG
