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

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>

// CrashHandler: intercepts fatal signals and unhandled exceptions, writes a
// crash report and calls your callback before the process exits.
// Run without arguments to see the setup, or pick a failure to trigger.

namespace {

// ============================================================================
// Failures
// ============================================================================

[[noreturn]] void CrashSegfault()
{
    int* volatile nothing = nullptr;
    *nothing = 42; // NOLINT(clang-analyzer-core.NullDereference)
    std::abort(); // unreachable; keeps [[noreturn]] honest
}

[[noreturn]] void CrashAbort()
{
    std::abort();
}

[[noreturn]] void CrashException()
{
    throw std::runtime_error("unhandled exception from the example"); // ends in std::terminate()
}

[[noreturn]] void CrashOnWorkerThread()
{
    std::thread worker([] {
        // Every thread you create needs this to survive a stack overflow.
        vigil::CrashHandler::InstallThreadAltStack();
        vigil::Warn("Crashing on a worker thread...");
        CrashSegfault();
    });
    worker.join();
    std::abort();
}

struct Trigger
{
    const char* flag;
    void      (*run)();
    const char* help;
};

constexpr Trigger kTriggers[] = {
    { "--segfault",  CrashSegfault,       "null pointer write (SIGSEGV)" },
    { "--abort",     CrashAbort,          "std::abort() (SIGABRT)" },
    { "--exception", CrashException,      "uncaught exception (std::terminate)" },
    { "--worker",    CrashOnWorkerThread, "SIGSEGV on a secondary thread" },
};

const Trigger* Find(std::string_view flag)
{
    for (const Trigger& trigger : kTriggers)
        if (flag == trigger.flag) return &trigger;
    return nullptr;
}

void PrintUsage()
{
    std::cout << "Usage: crash_guard_example [trigger]\n\nTriggers:\n";
    for (const Trigger& trigger : kTriggers)
        std::cout << "  " << trigger.flag << "\t" << trigger.help << '\n';
}

} // namespace

int main(int argc, char* argv[])
{
    example::Banner("Vigil Crash Guard Example");
    example::EnableUnicode();

    const std::string_view requested = argc > 1 ? argv[1] : "";
    if (requested == "--help" || requested == "-h")
    {
        PrintUsage();
        return 0;
    }

    const Trigger* trigger = requested.empty() ? nullptr : Find(requested);
    if (!requested.empty() && !trigger)
    {
        std::cerr << "Unknown trigger: '" << requested << "'\n\n";
        PrintUsage();
        return 1;
    }

    // The handler works with or without LogSystem. The callback runs last, on a
    // watchdog thread, so keep it simple; exceptions thrown from it are ignored.
    vigil::CrashHandler::Install(
        [](const vigil::CrashInfo& info)
        {
            std::fprintf(stderr, "\n[Callback] %s\n", info.reason);
            std::fprintf(stderr, "[Callback] Report: %s\n",
                         info.reportPath ? info.reportPath : "(could not be written)");
        },
        "logs/crash_guard");

    // With LogSystem initialized, the crash is also logged at Critical level.
    example::LogSession session("CrashGuardExample", "logs/crash_guard");

    vigil::Info("CrashHandler installed: {}", vigil::CrashHandler::IsInstalled());

    // Installing again is ignored: the first installation wins.
    vigil::CrashHandler::Install();

    if (!trigger)
    {
        vigil::Info("Setup completed. Run with --help to trigger a crash.");
        return 0;
    }

    vigil::Warn("Triggering intentional crash: {}.", trigger->help);
    trigger->run();
    return 0; // never reached
}
