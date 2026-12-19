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

#include "vigil/core/console.h"
#include "vigil/crash_guard.h"
#include "vigil/detail/debugger.h"
#include "vigil/detail/symbol_utils.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <stdexcept>
#include <string_view>
#include <type_traits>

using namespace vigil::detail;

// =============================================================================
// Path & symbol utilities
// =============================================================================

TEST(SymbolUtilsInternalTest, NormalizePathSeparatorsConvertsBackslashes)
{
    EXPECT_EQ(NormalizePathSeparators("C:\\Users\\Dev\\vigil\\src\\main.cpp"),
              "C:/Users/Dev/vigil/src/main.cpp");
    EXPECT_EQ(NormalizePathSeparators("/usr/local/include/vigil.h"),
              "/usr/local/include/vigil.h");
    EXPECT_EQ(NormalizePathSeparators(""), "");
}

TEST(SymbolUtilsInternalTest, FormatFilePathExtractsTrailingComponents)
{
    constexpr std::string_view kPath = "C:/projects/vigil/src/logging/logger.cpp";

    EXPECT_EQ(FormatFilePath(kPath, 0), kPath);
    EXPECT_EQ(FormatFilePath(kPath, 1), "logger.cpp");
    EXPECT_EQ(FormatFilePath(kPath, 2), "logging/logger.cpp");
    EXPECT_EQ(FormatFilePath(kPath, 4), "vigil/src/logging/logger.cpp");

    // Requesting more components than exist returns the full path.
    EXPECT_EQ(FormatFilePath(kPath, 99), kPath);
    EXPECT_EQ(FormatFilePath("", 2), "");
}

TEST(SymbolUtilsInternalTest, CleanFunctionSignatureRemovesCompilerNoise)
{
    EXPECT_EQ(CleanFunctionSignature("void __cdecl vigil::LogSystem::Init(void)"),
              "void vigil::LogSystem::Init()");

    EXPECT_EQ(CleanFunctionSignature("int __stdcall Foo::Bar(int __fastcall baz)"),
              "int Foo::Bar(int baz)");

    EXPECT_EQ(CleanFunctionSignature("auto __vectorcall Calc(void) -> void"),
              "auto Calc() -> void");
}

// =============================================================================
// Platform & internal component guards
// =============================================================================

TEST(PlatformUtilsTest, ConsoleAndDebuggerQueriesDoNotCrash)
{
    EXPECT_NO_THROW((void)vigil::EnableUTF8Console());
    EXPECT_NO_THROW((void)IsDebuggerAttached());
}

// A second Install overload would make Install({}) ambiguous; decltype rejects an overload set.
static_assert(std::is_same_v<decltype(&vigil::CrashHandler::Install),
                             void (*)(vigil::CrashCallback, const std::filesystem::path&)>);

TEST(CrashHandlerTest, PreInstallQueriesAreSafeNoOps)
{
    EXPECT_FALSE(vigil::CrashHandler::IsInstalled());
    EXPECT_NO_THROW(vigil::CrashHandler::InstallThreadAltStack());
}
