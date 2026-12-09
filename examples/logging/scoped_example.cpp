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
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

#if defined(VIGIL_ENABLE_SCOPED_LOG)

// Scoped logging: automatic entry/exit messages with elapsed time.
// Requires VIGIL_ENABLE_SCOPED_LOG.

namespace {

constexpr const char* kLogDir = "logs/scoped";

void Work(int milliseconds)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

} // namespace

// ============================================================================
// Demo 1: Function and nested scopes
// ============================================================================

static void Demo_FunctionAndNestedScopes()
{
    example::Section("Demo 1: Function and nested scopes");
    example::LogSession session("ScopedExample", kLogDir);

    VIGIL_SCOPED_LOG_FUNCTION(); // named after the current function

    {
        VIGIL_SCOPED_LOG("Loading assets");
        Work(40);

        {
            VIGIL_SCOPED_LOG("Parsing manifest");
            Work(15);
        }
        {
            VIGIL_SCOPED_LOG("Uploading textures");
            Work(20);
        }
    }

    VIGIL_SCOPED_LOG("Initializing subsystems");
    Work(30);
}

// ============================================================================
// Demo 2: Explicit level
// ============================================================================

static void Demo_ExplicitLevel()
{
    example::Section("Demo 2: Explicit level");
    example::LogSession session("ScopedExample", kLogDir);

    // Scopes are Trace by default. A higher level keeps them visible when Trace is filtered out.
    vigil::LogSystem::SetConsoleLevel(vigil::LogLevel::Warn);

    VIGIL_SCOPED_LOG_FUNCTION_LEVEL(vigil::LogLevel::Warn);
    {
        VIGIL_SCOPED_LOG_LEVEL("Hidden scope", vigil::LogLevel::Debug);
        Work(10);
    }
    {
        VIGIL_SCOPED_LOG_LEVEL("Critical path", vigil::LogLevel::Error);
        Work(10);
    }
}

// ============================================================================
// Demo 3: Early return
// ============================================================================

static void ProcessItem(int id)
{
    VIGIL_SCOPED_LOG_FUNCTION();

    if (id % 2 == 0)
    {
        vigil::Warn("Item {} skipped.", id);
        return; // the exit message is still logged
    }

    vigil::Info("Item {} processed.", id);
    Work(10);
}

static void Demo_EarlyReturn()
{
    example::Section("Demo 3: Early return");
    example::LogSession session("ScopedExample", kLogDir);

    for (int id = 1; id <= 3; ++id)
        ProcessItem(id);
}

// ============================================================================
// Demo 4: ScopedLogger as an object
// ============================================================================

static void Demo_ObjectForm()
{
    example::Section("Demo 4: ScopedLogger as an object");
    example::LogSession session("ScopedExample", kLogDir);

    vigil::ScopedLogger batch("Batch", vigil::LogLevel::Info);

    for (int i = 1; i <= 3; ++i)
    {
        // Runtime-built names: the logger takes ownership of the string.
        vigil::ScopedLogger item("Item " + std::to_string(i), vigil::LogLevel::Info);
        Work(10 * i);
    }
}

// ============================================================================
// Demo 5: Manual scope
// ============================================================================

static void Demo_ManualScope()
{
    example::Section("Demo 5: Manual scope");
    example::LogSession session("ScopedExample", kLogDir);

    // BEGIN opens a real C++ block and END closes it, so they must pair in the same block.
    VIGIL_SCOPE_BEGIN("Pipeline");

        VIGIL_SCOPE_BEGIN("Stage 1: Validation");
            Work(15);
        VIGIL_SCOPE_END();

        VIGIL_SCOPE_BEGIN_LEVEL("Stage 2: Processing", vigil::LogLevel::Warn);
            Work(25);
        VIGIL_SCOPE_END();

    VIGIL_SCOPE_END();
}

// ============================================================================
// Demo 6: Shutdown while a scope is open
// ============================================================================

static void Demo_ShutdownFallback()
{
    example::Section("Demo 6: Shutdown while a scope is open");
    example::LogSession session("ScopedExample", kLogDir);

    {
        VIGIL_SCOPED_LOG("Scope outliving the logger");
        vigil::LogSystem::Shutdown();
        // The exit message below goes to stderr, so the timing is never lost.
    }
}

#endif // defined(VIGIL_ENABLE_SCOPED_LOG)

// ============================================================================
// Entry point
// ============================================================================

int main()
{
    example::Banner("Vigil Scoped Logger Examples");
    example::EnableUnicode();

#if defined(VIGIL_ENABLE_SCOPED_LOG)
    Demo_FunctionAndNestedScopes();
    Demo_ExplicitLevel();
    Demo_EarlyReturn();
    Demo_ObjectForm();
    Demo_ManualScope();
    Demo_ShutdownFallback();
    return EXIT_SUCCESS;
#else
    std::fputs("This example needs VIGIL_ENABLE_SCOPED_LOG. Rebuild with -DVIGIL_ENABLE_SCOPED_LOG=ON.\n",
               stderr);
    return EXIT_FAILURE;
#endif
}
