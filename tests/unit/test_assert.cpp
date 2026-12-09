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

#include "vigil/assert.h"
#include "vigil/logging/log_system.h"

#include "test_helpers.h"

#include <gtest/gtest.h>

#include <string_view>

namespace {

/// Counts how many times it was evaluated, then returns @p result.
bool Counted(int& counter, bool result)
{
    ++counter;
    return result;
}

} // namespace

// =============================================================================
// Evaluation rules & source location (all builds)
// =============================================================================

TEST(AssertTest, VerifyAlwaysEvaluatesItsExpression)
{
    int counter = 0;

    VIGIL_VERIFY(Counted(counter, true));
    VIGIL_VERIFY_MSG(Counted(counter, true), "context {}", 1);

    EXPECT_EQ(counter, 2);
}

TEST(AssertTest, AssertEvaluatesItsExpressionOnlyWhenEnabled)
{
    int counter = 0;

    VIGIL_ASSERT(Counted(counter, true));
    VIGIL_ASSERT_MSG(Counted(counter, true), "context {}", 1);

#if defined(VIGIL_ENABLE_ASSERTS)
    EXPECT_EQ(counter, 2);
#else
    EXPECT_EQ(counter, 0) << "Disabled assertions must not evaluate their condition";
#endif
}

TEST(AssertTest, PassingAssertionsDoNothing)
{
    [[maybe_unused]] int    value = 42;
    [[maybe_unused]] int*   ptr   = &value;
    [[maybe_unused]] double ratio = 0.5;

    VIGIL_ASSERT(value == 42);
    VIGIL_ASSERT_MSG(value > 0, "value was {}", value);
    VIGIL_ASSERT_NOT_NULL(ptr);

    VIGIL_ASSERT_IN_RANGE(value, 0, 100);   // inside
    VIGIL_ASSERT_IN_RANGE(0,     0, 100);   // lower bound is inclusive
    VIGIL_ASSERT_IN_RANGE(100,   0, 100);   // upper bound is inclusive
    VIGIL_ASSERT_IN_RANGE(ratio, 0.0, 1.0); // floating point
    VIGIL_ASSERT_IN_RANGE(-5,   -10, -1);   // negative ranges

    SUCCEED();
}

TEST(SourceLocationTest, AccessorsExposeTheCapturedLocation)
{
    const vigil::SourceLocation location = VIGIL_CURRENT_LOC();

    const std::string_view fileName{location.file_name()};
    EXPECT_EQ(fileName.substr(fileName.find_last_of("/\\") + 1), "test_assert.cpp");
    EXPECT_GT(location.line(), 0u);
    EXPECT_NE(std::string_view{location.function_name()}.find("AccessorsExpose"),
              std::string_view::npos);

    constexpr vigil::SourceLocation empty{};
    EXPECT_EQ(std::string_view{empty.file_name()}, "");
    EXPECT_EQ(empty.line(), 0u);
    EXPECT_EQ(empty.column(), 0u);
    EXPECT_EQ(std::string_view{empty.function_name()}, "");
}

// =============================================================================
// Disabled assertions
// =============================================================================

#if !defined(VIGIL_ENABLE_ASSERTS)

TEST(AssertTest, DisabledAssertionsAreNoOpsAndVerifyDoesNotTerminate)
{
    int counter = 0;
    [[maybe_unused]] int* null = nullptr;

    // None of these may terminate, even though every condition is false.
    VIGIL_ASSERT(false);
    VIGIL_ASSERT_MSG(false, "ignored {}", 1);
    VIGIL_ASSERT_NOT_NULL(null);
    VIGIL_ASSERT_IN_RANGE(150, 0, 100);

    // VERIFY still evaluates, and ignores the result.
    VIGIL_VERIFY(Counted(counter, false));
    VIGIL_VERIFY_MSG(Counted(counter, false), "ignored");

    EXPECT_EQ(counter, 2);
}

#endif // !VIGIL_ENABLE_ASSERTS

// =============================================================================
// Failures (death tests, only meaningful with assertions enabled on native OS)
// =============================================================================

#if defined(VIGIL_ENABLE_ASSERTS) && !defined(VIGIL_PLATFORM_WEB)

// The child process runs with LogSystem down, so the report goes to stderr
// and no background logging thread survives the fork.
#define EXPECT_ASSERT_DEATH(regex, ...) \
    EXPECT_DEATH({ ::vigil::LogSystem::Shutdown(); __VA_ARGS__; }, regex)

TEST(AssertDeathTest, EveryFailingAssertionTerminates)
{
    EXPECT_ASSERT_DEATH("Assertion failed", VIGIL_ASSERT(false));
    EXPECT_ASSERT_DEATH("Assertion failed", VIGIL_ASSERT_MSG(false, "context {}", 1));
    EXPECT_ASSERT_DEATH("Assertion failed", VIGIL_VERIFY(false));
    EXPECT_ASSERT_DEATH("Assertion failed", VIGIL_VERIFY_MSG(false, "context {}", 1));
    EXPECT_ASSERT_DEATH("Assertion failed", VIGIL_UNREACHABLE_ASSERT());

    EXPECT_ASSERT_DEATH("Assertion failed", int* p = nullptr; VIGIL_ASSERT_NOT_NULL(p));
    EXPECT_ASSERT_DEATH("Assertion failed", VIGIL_ASSERT_IN_RANGE(150, 0, 100));
    EXPECT_ASSERT_DEATH("Assertion failed", VIGIL_ASSERT_IN_RANGE(-1, 0, 100));
    EXPECT_ASSERT_DEATH("Assertion failed", VIGIL_ASSERT_IN_RANGE(1.5, 0.0, 1.0));
}

TEST(AssertDeathTest, FailureReportDescribesTheProblem)
{
    // The asserted expression and the formatted user message.
    EXPECT_ASSERT_DEATH("x == 0",             int x = 42; VIGIL_ASSERT(x == 0));
    EXPECT_ASSERT_DEATH("Expected 0, got 42", int x = 42; VIGIL_ASSERT_MSG(x == 0, "Expected 0, got {}", x));

    // Where it happened.
    EXPECT_ASSERT_DEATH("test_assert.cpp", VIGIL_ASSERT(false));

    // The messages generated by the specialised helpers.
    EXPECT_ASSERT_DEATH("must not be null", int* ptr = nullptr; VIGIL_ASSERT_NOT_NULL(ptr));
    EXPECT_ASSERT_DEATH("out of range",     VIGIL_ASSERT_IN_RANGE(150, 0, 100));
    EXPECT_ASSERT_DEATH("150",              VIGIL_ASSERT_IN_RANGE(150, 0, 100));
    EXPECT_ASSERT_DEATH("Unreachable",      VIGIL_UNREACHABLE_ASSERT());
}

TEST(AssertDeathTest, FailureReportsUseAnInitializedLogger)
{
    const auto logPath = vigil::test::InLogDir("assert_initialized_logger.log");

    // 1. Assertion without a custom message writes to the active file sink.
    EXPECT_ASSERT_DEATH(
        ".*",
        vigil::test::ScopedRegistry registry(
            vigil::test::TestConfig("assert_logger").File("assert_initialized_logger.log"));
        VIGIL_ASSERT(false));
    EXPECT_NE(vigil::test::ReadFile(logPath).find("Assertion failed"), std::string::npos);

    // 2. Assertion with a formatted message includes the custom text in the log file.
    EXPECT_ASSERT_DEATH(
        ".*",
        vigil::test::ScopedRegistry registry(
            vigil::test::TestConfig("assert_logger_msg").File("assert_initialized_logger.log"));
        VIGIL_ASSERT_MSG(false, "initialized logger message"));
    EXPECT_NE(vigil::test::ReadFile(logPath).find("initialized logger message"),
              std::string::npos);
}

TEST(AssertDeathTest, UsingTheLoggerBeforeInitIsReportedAsMisuse)
{
    EXPECT_ASSERT_DEATH("called before Init", ::vigil::Info("dropped"));
    EXPECT_ASSERT_DEATH("called before Init", ::vigil::Info("dropped {}", 1));
    EXPECT_ASSERT_DEATH("called before Init", VIGIL_LOG_INFO("dropped"));
    EXPECT_ASSERT_DEATH("called before Init",
                        VIGIL_LOG_NAMED("net", ::vigil::LogLevel::Error, "dropped"));
}

#endif // VIGIL_ENABLE_ASSERTS && !VIGIL_PLATFORM_WEB
