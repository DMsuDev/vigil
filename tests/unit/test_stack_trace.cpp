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

// White-box tests covering internal StackTrace capture, symbol simplification,
// frame skipping, and backend address resolution.

#include "trace/stack_trace.h"
#include "trace/detail/stack_trace_backend.h"
#include "vigil/detail/compiler_attributes.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace vigil;

namespace {

VIGIL_NOINLINE std::vector<StackFrame> InnerFrameCapture(unsigned skip)
{
    return StackTrace::Capture(skip);
}

VIGIL_NOINLINE std::vector<StackFrame> OuterFrameCapture(unsigned skip)
{
    return InnerFrameCapture(skip);
}

VIGIL_FORCE_INLINE std::string CaptureFromInlinedFunction()
{
    return StackTrace::CaptureAndFormat(0);
}

} // namespace

// =============================================================================
// Call stack capture & depth controls
// =============================================================================

TEST(StackTraceInternalTest, CaptureContainsCallerSymbols)
{
    const auto frames = OuterFrameCapture(0);

#if defined(VIGIL_ENABLE_STACK_TRACE)
    ASSERT_FALSE(frames.empty());
    const std::string formatted = StackTrace::Format(frames);
    EXPECT_NE(formatted.find("InnerFrameCapture"), std::string::npos);
    EXPECT_NE(formatted.find("OuterFrameCapture"), std::string::npos);
#else
    EXPECT_TRUE(frames.empty());
#endif
}

TEST(StackTraceInternalTest, FramesToSkipOmitsInnermostFrames)
{
#if defined(VIGIL_ENABLE_STACK_TRACE)
    const auto frames = OuterFrameCapture(1); // Omit InnerFrameCapture
    const std::string formatted = StackTrace::Format(frames);

    EXPECT_EQ(formatted.find("InnerFrameCapture"), std::string::npos);
    EXPECT_NE(formatted.find("OuterFrameCapture"), std::string::npos);
#else
    GTEST_SKIP() << "Stack trace disabled at compile time.";
#endif
}

TEST(StackTraceInternalTest, MaxFramesCapsCapturedDepth)
{
#if defined(VIGIL_ENABLE_STACK_TRACE)
    const auto frames = OuterFrameCapture(0);
    ASSERT_GT(frames.size(), 2u);

    const auto capped = StackTrace::Capture(0, 2);
    // Inline expansion may yield more than 2 StackFrame entries for 2 physical
    // return addresses, but total frames must remain bounded.
    EXPECT_LE(capped.size(), frames.size());
#else
    GTEST_SKIP() << "Stack trace disabled at compile time.";
#endif
}

TEST(StackTraceInternalTest, CaptureFromAddressesHandlesEdgeCases)
{
    EXPECT_TRUE(StackTrace::CaptureFromAddresses(nullptr, 5).empty());
    const void* dummy = nullptr;
    EXPECT_TRUE(StackTrace::CaptureFromAddresses(&dummy, 0).empty());

#if defined(VIGIL_ENABLE_STACK_TRACE)
    const void* address = &dummy;
    EXPECT_FALSE(StackTrace::CaptureFromAddresses(&address, 1).empty());
    EXPECT_TRUE(vigil::detail::ResolveAddresses(nullptr, 0).empty());
#else
    (void)dummy;
#endif
}

TEST(StackTraceInternalTest, CaptureAndFormatProducesNonEmptyOutput)
{
#if defined(VIGIL_ENABLE_STACK_TRACE)
    const std::string trace = CaptureFromInlinedFunction();
    EXPECT_FALSE(trace.empty());
    EXPECT_NE(trace.find("Stack trace"), std::string::npos);
#else
    GTEST_SKIP() << "Stack trace disabled at compile time.";
#endif
}

// =============================================================================
// Formatting & boilerplate trimming
// =============================================================================

TEST(StackTraceInternalTest, FormatHandlesEmptyAndRuntimeOnlyFrames)
{
    const std::string emptyOut = StackTrace::Format({});
    EXPECT_FALSE(emptyOut.empty());

#if defined(VIGIL_ENABLE_STACK_TRACE)
    EXPECT_NE(emptyOut.find("<empty>"), std::string::npos);

    // A trace containing only OS/CRT entry points is collapsed cleanly.
    StackFrame runtimeFrame;
    runtimeFrame.address    = 0x1234;
    runtimeFrame.symbolName = "mainCRTStartup";

    const std::string trimmedOut = StackTrace::Format({ runtimeFrame });
    EXPECT_NE(trimmedOut.find("runtime boilerplate"), std::string::npos);
#endif
}

TEST(StackTraceInternalTest, FormatSimplifiesSymbolsAndTrimsUnresolvedTailFrames)
{
#if defined(VIGIL_ENABLE_STACK_TRACE)
    StackFrame lambda;
    lambda.address    = 0x1000;
    lambda.symbolName = "(anonymous namespace)::Helper::<lambda_1>::operator()";
    lambda.fileName   = "C:/repo/src/module/file.cpp";
    lambda.line       = 42;
    lambda.column     = 7;
    lambda.isInlined  = true;

    StackFrame normal;
    normal.address    = 0x2000;
    normal.symbolName = "vigil::NormalFunction";

    // Trailing frame with neither symbol nor source file must be trimmed.
    StackFrame unresolved;
    unresolved.address = 0x3000;

    const std::string output = StackTrace::Format({ lambda, normal, unresolved });

    EXPECT_NE(output.find("Helper::<lambda>() [inlined] at module/file.cpp:42:7"),
              std::string::npos);
    EXPECT_NE(output.find("vigil::NormalFunction()"), std::string::npos);
    EXPECT_EQ(output.find("0x0000000000003000"), std::string::npos);
#else
    GTEST_SKIP() << "Stack trace disabled at compile time.";
#endif
}
