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
#include <iomanip>
#include <iostream>

// Asynchronous logging: what it costs the caller, how Shutdown() drains the
// queue, and how to mix synchronous and asynchronous loggers.

namespace {

constexpr const char* kLogDir   = "logs/async";
constexpr int         kMessages = 20000;

/// Runs @p work and returns how long it took, in milliseconds.
template <typename Fn>
double Measure(Fn&& work)
{
    const auto start = std::chrono::steady_clock::now();
    work();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

} // namespace

// ============================================================================
// Demo 1: Cost at the call site
// ============================================================================

static void RunBurst(bool async)
{
    vigil::LogSystemConfig config = example::LogSession::MakeConfig(
        async ? "AsyncBurst" : "SyncBurst", kLogDir);

    config.ConsoleLevel   = vigil::LogLevel::Off; // measure the file path, not the terminal
    config.Async          = async;
    config.AsyncQueueSize = 32768; // larger than the burst: a full queue overwrites the oldest messages

    example::LogSession session(config);

    const double callSite = Measure([] {
        for (int i = 0; i < kMessages; ++i)
            vigil::Info("message #{} with a payload of {}", i, i * 2);
    });

    // Shutdown() waits until every queued message has been written.
    const double drain = Measure([] { vigil::LogSystem::Shutdown(); });

    std::cout << (async ? "async: " : "sync:  ")
              << "logging calls took " << std::fixed << std::setprecision(1) << callSite
              << " ms, Shutdown() took " << drain << " ms\n";
}

static void Demo_CallSiteCost()
{
    example::Section("Demo 1: Cost at the call site");
    std::cout << "Logging " << kMessages << " messages to a file:\n";

    RunBurst(false);
    RunBurst(true);
}

// ============================================================================
// Demo 2: Mixing synchronous and asynchronous loggers
// ============================================================================

static void Demo_MixedLoggers()
{
    example::Section("Demo 2: Mixed sync and async loggers");

    {   // Synchronous system, one asynchronous logger for noisy telemetry.
        example::LogSession session("MixedSync", kLogDir);

        vigil::LoggerConfig telemetry;
        telemetry.Name  = "Telemetry";
        telemetry.Async = true;
        auto& logger = vigil::LogSystem::Create(telemetry);

        vigil::Info("Main logger is synchronous: written before this call returns.");
        logger.Info("Telemetry is asynchronous: written by the background thread.");
    }

    {   // Asynchronous system, one logger that opts out.
        vigil::LogSystemConfig config = example::LogSession::MakeConfig("MixedAsync", kLogDir);
        config.Async = true;
        example::LogSession session(config);

        vigil::LoggerConfig audit;
        audit.Name  = "Audit";
        audit.Async = false; // unset (the default) would inherit the global setting
        auto& logger = vigil::LogSystem::Create(audit);

        vigil::Info("Main logger is asynchronous.");
        logger.Info("Audit is synchronous: never delayed by the queue.");
    }

    // OnMessage hooks run on the background thread for asynchronous loggers.
}

// ============================================================================
// Entry point
// ============================================================================

int main()
{
    example::Banner("Vigil Async Logging Examples");
    example::EnableUnicode();

    Demo_CallSiteCost();
    Demo_MixedLoggers();

    return 0;
}
