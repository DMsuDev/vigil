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

// Stress tests for paths where several threads share loggers and sinks.
// They are meant to run under ThreadSanitizer, which reports races that a
// plain run may never show.

#include "vigil/logging/log_system.h"
#include "vigil/logging/scoped_logger.h"

#include "test_helpers.h"

#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace vigil;
using vigil::test::ReadFile;
using vigil::test::ScopedRegistry;
using vigil::test::TestConfig;

namespace {

constexpr int kThreads = 4;

// Starts kThreads threads that wait for `start`, then run body(threadIndex).
template <typename Body>
std::vector<std::thread> StartWorkers(std::atomic<bool>& start, Body body)
{
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t)
    {
        threads.emplace_back([&start, body, t] {
            while (!start.load()) std::this_thread::yield();
            body(t);
        });
    }
    return threads;
}

void JoinAll(std::vector<std::thread>& threads)
{
    for (auto& thread : threads)
        thread.join();
}

// Workers log through Main and a named logger while this thread keeps
// registering and clearing the OnMessage hook.
void ToggleOnMessageWhileLogging(std::atomic<int>& delivered)
{
    constexpr int kMessages = 2000;
    constexpr int kToggles  = 200;

    auto& worker = LogSystem::Create("Worker");
    const auto count = [&delivered](const LogMessageEvent&) { ++delivered; };

    std::atomic<bool> start{false};
    auto threads = StartWorkers(start, [&worker](int) {
        for (int i = 0; i < kMessages; ++i)
        {
            if (i % 2 == 0) vigil::Info("main {}", i);
            else            worker.Info("worker {}", i);
        }
    });

    start.store(true);
    for (int i = 0; i < kToggles; ++i)
    {
        LogSystem::SetOnMessage(count);
        LogSystem::SetOnMessage(nullptr);
    }
    LogSystem::SetOnMessage(count);

    JoinAll(threads);
    vigil::Info("final");
}

} // namespace

TEST(ConcurrencyTest, TogglingOnMessageWhileLoggingIsRaceFree)
{
    std::atomic<int> delivered{0}; // outlives the registry: Shutdown() may still deliver
    {
        ScopedRegistry registry;
        ToggleOnMessageWhileLogging(delivered);
    }
    EXPECT_GT(delivered.load(), 0);
}

TEST(ConcurrencyTest, TogglingOnMessageWithAsyncLoggersIsRaceFree)
{
    std::atomic<int> delivered{0};
    {
        ScopedRegistry registry(TestConfig().Async());
        ToggleOnMessageWhileLogging(delivered);
    }
    EXPECT_GT(delivered.load(), 0);
}

// SetMain() destroys the previous main logger, as Shutdown() does, but without
// leaving LogSystem uninitialized (which asserts in builds with VIGIL_ENABLE_ASSERTS).
TEST(ConcurrencyTest, ReplacingTheMainLoggerWhileLoggingIsSafe)
{
    constexpr int kReplacements = 200;

    ScopedRegistry registry;

    std::atomic<bool> start{false};
    std::atomic<bool> stop{false};
    auto threads = StartWorkers(start, [&stop](int t) {
        while (!stop.load())
            vigil::Info("worker {}", t);
    });

    start.store(true);
    for (int i = 0; i < kReplacements; ++i)
    {
        const std::string name = "Main" + std::to_string(i);
        LogSystem::Create(name);
        LogSystem::SetMain(name);
    }

    stop.store(true);
    JoinAll(threads);
    EXPECT_EQ(LogSystem::Main().GetName(), "Main" + std::to_string(kReplacements - 1));
}

TEST(ConcurrencyTest, ScopedLoggersSurviveReplacingTheMainLogger)
{
    constexpr int kReplacements = 200;

    ScopedRegistry registry;

    std::atomic<bool> start{false};
    std::atomic<bool> stop{false};
    auto threads = StartWorkers(start, [&stop](int) {
        while (!stop.load())
            vigil::ScopedLogger scope("worker scope", LogLevel::Info);
    });

    start.store(true);
    for (int i = 0; i < kReplacements; ++i)
    {
        const std::string name = "Scoped" + std::to_string(i);
        LogSystem::Create(name);
        LogSystem::SetMain(name);
    }

    stop.store(true);
    JoinAll(threads);
    EXPECT_EQ(LogSystem::Main().GetName(), "Scoped" + std::to_string(kReplacements - 1));
}

TEST(ConcurrencyTest, ImmediateSharedFileSinkIsRaceFree)
{
    constexpr int kLines = 1000;

    ScopedRegistry registry(TestConfig("Imm").File("conc_immediate.log", FileCreationMode::Immediate));

    // Neither named logger has its own file, so all three share the main file sink.
    Logger* loggers[] = { &LogSystem::Main(), &LogSystem::Create("A"), &LogSystem::Create("B") };

    std::atomic<bool> start{false};
    auto threads = StartWorkers(start, [&loggers](int t) {
        Logger& logger = *loggers[t % 3];
        for (int i = 0; i < kLines; ++i)
            logger.Info("conc-marker {} {}", t, i);
    });

    start.store(true);
    JoinAll(threads);
    LogSystem::Shutdown();

    std::istringstream content(ReadFile(registry.LogPath()));
    std::size_t marked = 0;
    for (std::string line; std::getline(content, line);)
        if (line.find("conc-marker") != std::string::npos)
            ++marked;

    EXPECT_EQ(marked, static_cast<std::size_t>(kThreads * kLines));
}
