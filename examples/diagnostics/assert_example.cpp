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

#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

// Assertion macros: VIGIL_ASSERT, VIGIL_ASSERT_MSG, VIGIL_VERIFY,
// VIGIL_ASSERT_NOT_NULL, VIGIL_ASSERT_IN_RANGE and VIGIL_UNREACHABLE_ASSERT.
//
// Safe demos run by default. Failure cases abort the process by design, so
// request them one at a time. Requires -DVIGIL_ENABLE_ASSERTS=ON.

namespace {

// ============================================================================
// Safe demos
// ============================================================================

double Average(const std::vector<int>& values)
{
    VIGIL_ASSERT_MSG(!values.empty(), "Average() needs at least one value");

    double sum = 0;
    for (int v : values) sum += v;
    return sum / static_cast<double>(values.size());
}

void Demo_Basic()
{
    example::Section("Basic assertions");

    int x = 42;
    VIGIL_ASSERT(x > 0);
    VIGIL_ASSERT_MSG(x == 42, "Expected 42, got {}", x);

    vigil::Info("Average = {}", Average({ 1, 2, 3, 4 }));
}

void Demo_Verify()
{
    example::Section("VIGIL_VERIFY");

    // VIGIL_ASSERT removes its expression when assertions are off. VIGIL_VERIFY always runs it.
    int counter = 0;
    auto increment = [&counter] { ++counter; return true; };

    VIGIL_VERIFY_MSG(increment(), "The side effect must run");
    VIGIL_ASSERT_MSG(counter == 1, "counter should be 1, got {}", counter);

    vigil::Info("Side effect executed: counter = {}.", counter);
}

void Demo_NullCheck()
{
    example::Section("VIGIL_ASSERT_NOT_NULL");

    int  value = 100;
    int* ptr   = &value;
    VIGIL_ASSERT_NOT_NULL(ptr);

    vigil::Info("Pointer is valid (value = {}).", *ptr);
}

void Demo_RangeCheck()
{
    example::Section("VIGIL_ASSERT_IN_RANGE");

    int    age   = 25;
    double temp  = 22.5;
    VIGIL_ASSERT_IN_RANGE(age,   0,     120);   // bounds are inclusive
    VIGIL_ASSERT_IN_RANGE(temp, -50.0,  50.0);

    vigil::Info("age = {}, temp = {:.1f}: both in range.", age, temp);
}

enum class State { Starting, Running, Stopped };

const char* Describe(State state)
{
    switch (state)
    {
        case State::Starting: return "starting";
        case State::Running:  return "running";
        case State::Stopped:  return "stopped";
    }
    // A new State without a case ends up here instead of falling off the function.
    VIGIL_UNREACHABLE_ASSERT();
}

void Demo_Unreachable()
{
    example::Section("VIGIL_UNREACHABLE_ASSERT");
    vigil::Info("State: {}.", Describe(State::Running));
}

// ============================================================================
// Failure cases (abort the process)
// ============================================================================

void Fail_Basic()
{
    int x = 42;
    VIGIL_ASSERT_MSG(x == 0, "Expected 0, but x = {}", x);
}

void Fail_Verify()
{
    VIGIL_VERIFY_MSG(false, "A verified condition did not hold");
}

void Fail_Null()
{
    int* ptr = nullptr;
    VIGIL_ASSERT_NOT_NULL(ptr);
}

void Fail_Range()
{
    int value = 150;
    VIGIL_ASSERT_IN_RANGE(value, 0, 100);
}

void Fail_Unreachable()
{
    VIGIL_UNREACHABLE_ASSERT();
}

// ============================================================================
// Command line
// ============================================================================

struct Entry
{
    const char* flag;
    void      (*run)();
    bool        aborts;
    const char* help;
};

constexpr Entry kEntries[] = {
    { "--basic",            Demo_Basic,        false, "VIGIL_ASSERT and VIGIL_ASSERT_MSG" },
    { "--verify",           Demo_Verify,       false, "VIGIL_VERIFY always evaluates its expression" },
    { "--null",             Demo_NullCheck,    false, "VIGIL_ASSERT_NOT_NULL" },
    { "--range",            Demo_RangeCheck,   false, "VIGIL_ASSERT_IN_RANGE" },
    { "--unreachable",      Demo_Unreachable,  false, "VIGIL_UNREACHABLE_ASSERT (safe path)" },
    { "--fail-basic",       Fail_Basic,        true,  "failing VIGIL_ASSERT_MSG" },
    { "--fail-verify",      Fail_Verify,       true,  "failing VIGIL_VERIFY_MSG" },
    { "--fail-null",        Fail_Null,         true,  "failing VIGIL_ASSERT_NOT_NULL" },
    { "--fail-range",       Fail_Range,        true,  "failing VIGIL_ASSERT_IN_RANGE" },
    { "--fail-unreachable", Fail_Unreachable,  true,  "VIGIL_UNREACHABLE_ASSERT reached" },
};

const Entry* Find(std::string_view flag)
{
    for (const Entry& entry : kEntries)
        if (flag == entry.flag) return &entry;
    return nullptr;
}

void PrintUsage(const std::string& program)
{
    std::cout << "Usage: " << program << " [--all | option...]\n";

    for (const bool aborts : { false, true })
    {
        std::cout << (aborts ? "\nFailure cases (abort the process; run one at a time):\n"
                             : "\nSafe cases (combinable, run by default):\n");
        for (const Entry& entry : kEntries)
            if (entry.aborts == aborts)
                std::cout << "  " << entry.flag << std::string(20 - std::string_view{entry.flag}.size(), ' ')
                          << entry.help << '\n';
    }
}

} // namespace

int main(int argc, char* argv[])
{
    example::Banner("Vigil Assertion Examples");
    example::EnableUnicode();

    const std::string program = std::filesystem::path(argv[0]).filename().string();
    const std::vector<std::string_view> args(argv + 1, argv + argc);

    for (const std::string_view arg : args)
    {
        if (arg == "--help" || arg == "-h")
        {
            PrintUsage(program);
            return 0;
        }
        if (arg != "--all" && !Find(arg))
        {
            std::cerr << "Unknown option: '" << arg << "'\n\n";
            PrintUsage(program);
            return 1;
        }
    }

    example::LogSession session("AssertExample", "logs/asserts");
    vigil::Info("Vigil Assertion Example v{}", VIGIL_VERSION_FULL);

#if defined(VIGIL_ENABLE_ASSERTS)
    vigil::Info("Assertions: ENABLED (failure cases will abort the process).");
#else
    vigil::Warn("Assertions: DISABLED in this build: failure cases will not abort.");
    vigil::Warn("Rebuild with -DVIGIL_ENABLE_ASSERTS=ON to enable them.");
#endif

    if (args.empty() || (args.size() == 1 && args[0] == "--all"))
    {
        for (const Entry& entry : kEntries)
            if (!entry.aborts) entry.run();
        return 0;
    }

    for (const std::string_view arg : args)
    {
        const Entry* entry = Find(arg);
        if (entry->aborts && args.size() > 1)
            vigil::Warn("'{}' aborts the process: later options will not run.", arg);

        if (entry->aborts)
            vigil::Warn("Triggering intentional failure: {}.", entry->help);
        entry->run();
    }

    return 0;
}
