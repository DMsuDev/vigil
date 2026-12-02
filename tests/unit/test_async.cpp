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

#include "test_helpers.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <string>

using namespace vigil;
using vigil::test::AttachTestSink;
using vigil::test::NamedConfig;
using vigil::test::ScopedRegistry;
using vigil::test::TestConfig;
using vigil::test::TestSinkMt;

// Drain guarantee: every burst is logged *inside* a ScopedRegistry scope.
// Leaving the scope calls Shutdown(), which tears down spdlog's thread pool and
// blocks until everything queued has been processed. So after the scope closes,
// every message has reached its sink.

namespace {

constexpr std::size_t kMessages = 100;
static_assert(kMessages <= TestSinkMt::kMaxLines, "the sink must keep every line");

using SinkPtr = std::shared_ptr<TestSinkMt>;

void LogBurst(Logger& logger)
{
    for (std::size_t i = 0; i < kMessages; ++i)
        logger.Info("message #{}", i);
}

/// Every message arrived, complete and in the order it was sent.
void ExpectDeliveredInOrder(const SinkPtr& sink)
{
    EXPECT_EQ(sink->msg_counter(), kMessages);

    const auto lines = sink->lines();
    ASSERT_EQ(lines.size(), kMessages);

    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const auto pos = lines[i].find("message #");
        ASSERT_NE(pos, std::string::npos) << "line " << i;
        EXPECT_EQ(lines[i].substr(pos), "message #" + std::to_string(i));
    }
}

} // namespace

TEST(AsyncTest, EveryMessageIsDeliveredInOrderAfterShutdown)
{
    SinkPtr sink;

    {   // Async main logger.
        ScopedRegistry registry(TestConfig("async_main").Async());
        sink = AttachTestSink(LogSystem::Main());
        LogBurst(LogSystem::Main());
    }
    ExpectDeliveredInOrder(sink);

    {   // Named loggers inherit the async setting of the system.
        ScopedRegistry registry(TestConfig("async_inherit").Async());
        auto& named = LogSystem::Create("inheriting");
        sink = AttachTestSink(named);
        LogBurst(named);
    }
    ExpectDeliveredInOrder(sink);

    {   // Async named logger on top of a synchronous main logger.
        ScopedRegistry registry(TestConfig("async_override"));
        auto& named = LogSystem::Create(NamedConfig("worker").Async());
        sink = AttachTestSink(named);
        LogBurst(named);
    }
    ExpectDeliveredInOrder(sink);
}

TEST(AsyncTest, SynchronousLoggerInsideAnAsyncSystemDeliversImmediately)
{
    ScopedRegistry registry(TestConfig("async_optout").Async());

    auto& named = LogSystem::Create(NamedConfig("sync_worker").Async(false));
    auto  sink  = AttachTestSink(named);

    LogBurst(named);

    // No Shutdown() needed: a synchronous logger has no queue.
    EXPECT_EQ(sink->msg_counter(), kMessages);
}

TEST(AsyncTest, SinksAreIsolatedBetweenLoggers)
{
    SinkPtr observerSink;

    {
        ScopedRegistry registry(TestConfig("async_isolation").Async());

        auto& observer = LogSystem::Create(NamedConfig("observer").Async(false));
        observerSink   = AttachTestSink(observer);

        LogBurst(LogSystem::Main());
    }

    EXPECT_EQ(observerSink->msg_counter(), 0u)
        << "Messages from the main logger leaked into an unrelated logger's sink";
}
