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
#include "logging/detail/async_drain.h"

#include "test_helpers.h"

#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <memory>
#include <string>

using namespace vigil;
using vigil::test::InLogDir;
using vigil::test::MessageRecorder;
using vigil::test::NamedConfig;
using vigil::test::ReadFile;
using vigil::test::ScopedRegistry;
using vigil::test::TestConfig;

// Drain guarantee: every burst is logged *inside* a ScopedRegistry scope.
// Leaving the scope calls Shutdown() and waits for queued messages to be processed.

namespace {

constexpr std::size_t kMessages = 100;

void LogBurst(Logger& logger)
{
    for (std::size_t i = 0; i < kMessages; ++i)
        logger.Info("message #{}", i);
}

/// Every message arrived, complete and in the order it was sent.
void ExpectDeliveredInOrder(const MessageRecorder& messages, const std::string& loggerName)
{
    const auto events = messages.Messages();
    ASSERT_EQ(events.size(), kMessages);

    for (std::size_t i = 0; i < events.size(); ++i)
    {
        EXPECT_EQ(events[i].LoggerName, loggerName);
        EXPECT_EQ(events[i].Message, "message #" + std::to_string(i));
    }
}

} // namespace

TEST(AsyncTest, EveryMessageIsDeliveredInOrderAfterShutdown)
{
    std::unique_ptr<MessageRecorder> messages;

    {   // Async main logger.
        ScopedRegistry registry(TestConfig("async_main").Async());
        messages = std::make_unique<MessageRecorder>();
        LogBurst(LogSystem::Main());
    }
    ExpectDeliveredInOrder(*messages, "async_main");

    {   // Named loggers inherit the async setting of the system.
        ScopedRegistry registry(TestConfig("async_inherit").Async());
        auto& named = LogSystem::Create("inheriting");
        messages = std::make_unique<MessageRecorder>();
        LogBurst(named);
    }
    ExpectDeliveredInOrder(*messages, "inheriting");

    {   // Async named logger on top of a synchronous main logger.
        ScopedRegistry registry(TestConfig("async_override"));
        auto& named = LogSystem::Create(NamedConfig("worker").Async());
        messages = std::make_unique<MessageRecorder>();
        LogBurst(named);
    }
    ExpectDeliveredInOrder(*messages, "worker");
}

TEST(AsyncTest, SynchronousLoggerInsideAnAsyncSystemDeliversImmediately)
{
    ScopedRegistry registry(TestConfig("async_optout").Async());

    auto& named = LogSystem::Create(NamedConfig("sync_worker").Async(false));
    MessageRecorder messages;

    LogBurst(named);

    // No Shutdown() needed: a synchronous logger has no queue.
    ExpectDeliveredInOrder(messages, "sync_worker");
}

TEST(AsyncTest, DedicatedFilesAreIsolatedBetweenLoggers)
{
    {
        ScopedRegistry registry(TestConfig("async_isolation").Async());

        auto& observer = LogSystem::Create(
            NamedConfig("observer").Async(false).File("async_observer.log"));
        observer.Info("observer message");
        LogBurst(LogSystem::Main());
    }

    const std::string contents = ReadFile(InLogDir("async_observer.log"));
    EXPECT_NE(contents.find("observer message"), std::string::npos);
    EXPECT_EQ(contents.find("message #"), std::string::npos);
}

// A crash or failed assertion can happen on the async worker itself, for example
// inside OnMessage. Draining from there must not try to join the worker.
TEST(AsyncTest, DrainingFromTheAsyncWorkerReturnsWithoutJoiningItself)
{
    std::atomic<bool> drained{false}; // outlives the registry: Shutdown() may still deliver
    {
        ScopedRegistry registry(TestConfig().Async());

        LogSystem::SetOnMessage([&drained](const LogMessageEvent&) {
            if (!drained.exchange(true))
                vigil::detail::DrainAsyncLogging();
        });

        vigil::Info("trigger");
    }
    EXPECT_TRUE(drained.load());
}
