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

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

using namespace vigil;
using vigil::test::InLogDir;
using vigil::test::NamedConfig;
using vigil::test::ReadFile;
using vigil::test::ScopedRegistry;

namespace {

/// One OnLevelChange event, with the name copied (the event only holds a view).
struct LevelRecord {
    std::string Name;
    LogLevel    Old;
    LogLevel    New;
};

/// Registers an OnLevelChange hook that appends every event to @p out.
void RecordLevelChanges(std::vector<LevelRecord>& out)
{
    LogSystem::SetOnLevelChange([&out](const LevelChangeEvent& e) {
        out.push_back({ std::string{e.LoggerName}, e.OldLevel, e.NewLevel });
    });
}

/// Registers an OnFlush hook that appends every flushed logger name to @p out.
void RecordFlushes(std::vector<std::string>& out)
{
    LogSystem::SetOnFlush([&out](const FlushEvent& e) {
        out.emplace_back(e.LoggerName);
    });
}

void ExpectChange(const LevelRecord& record, std::string_view name, LogLevel from, LogLevel to)
{
    EXPECT_EQ(record.Name, name);
    EXPECT_EQ(record.Old,  from);
    EXPECT_EQ(record.New,  to);
}

} // namespace

// =============================================================================
// OnMessage
// =============================================================================

TEST(HooksTest, OnMessageReceivesEveryEmittedMessage)
{
    ScopedRegistry registry("hooks_message");

    // Loggers created before and after the hook are both covered.
    auto& before = LogSystem::Create("before");

    std::vector<LogMessageEvent> received;
    LogSystem::SetOnMessage([&](const LogMessageEvent& e) { received.push_back(e); });

    auto& after = LogSystem::Create("after");

    LogSystem::Main().Info("main message {}", 1);
    before.Warn("from before");
    after.Error("from after");

    ASSERT_EQ(received.size(), 3u);

    EXPECT_EQ(received[0].Level,      LogLevel::Info);
    EXPECT_EQ(received[0].Message,    "main message 1"); // raw text, no log pattern
    EXPECT_EQ(received[0].LoggerName, "hooks_message");

    EXPECT_EQ(received[1].Level,      LogLevel::Warn);
    EXPECT_EQ(received[1].LoggerName, "before");

    EXPECT_EQ(received[2].Level,      LogLevel::Error);
    EXPECT_EQ(received[2].LoggerName, "after");
}

TEST(HooksTest, OnMessageIsSkippedForFilteredMessagesAndCanBeReplacedOrCleared)
{
    ScopedRegistry registry;

    std::size_t first = 0, second = 0;

    LogSystem::SetOnMessage([&](const LogMessageEvent&) { ++first; });
    LogSystem::Main().SetLevel(LogLevel::Error);
    LogSystem::Main().Info("below the level: no event");
    EXPECT_EQ(first, 0u);

    LogSystem::Main().SetLevel(LogLevel::Trace);
    LogSystem::Main().Info("first");

    LogSystem::SetOnMessage([&](const LogMessageEvent&) { ++second; });
    LogSystem::Main().Info("second");

    LogSystem::SetOnMessage(nullptr);
    LogSystem::Main().Info("no hook");

    EXPECT_EQ(first,  1u);
    EXPECT_EQ(second, 1u);
}

// =============================================================================
// OnLevelChange
// =============================================================================

TEST(HooksTest, OnLevelChangeReportsTheLoggerAndBothLevels)
{
    ScopedRegistry registry("app");

    std::vector<LevelRecord> changes;
    RecordLevelChanges(changes);

    auto& network = LogSystem::Create("Network");

    network.SetLevel(LogLevel::Warn);                  // through the logger
    LogSystem::SetLevel("Network", LogLevel::Error);   // through the system
    LogSystem::Main().SetLevel(LogLevel::Critical);    // main logger
    LogSystem::Main().SetLevel(LogLevel::Critical);    // same level: still fires

    ASSERT_EQ(changes.size(), 4u);
    ExpectChange(changes[0], "Network", LogLevel::Trace, LogLevel::Warn);
    ExpectChange(changes[1], "Network", LogLevel::Warn,  LogLevel::Error);
    ExpectChange(changes[2], "app",     LogLevel::Trace, LogLevel::Critical);
    ExpectChange(changes[3], "app",     LogLevel::Critical, LogLevel::Critical);
}

TEST(HooksTest, GlobalLevelChangeFiresOnceWithAnEmptyName)
{
    ScopedRegistry registry;

    std::vector<LevelRecord> changes;
    RecordLevelChanges(changes);

    LogSystem::Create("A");
    LogSystem::Create("B");

    LogSystem::SetGlobalLevel(LogLevel::Warn);
    LogSystem::SetGlobalLevel(LogLevel::Error);

    ASSERT_EQ(changes.size(), 2u); // one event per call, not per logger
    ExpectChange(changes[0], "", LogLevel::Trace, LogLevel::Warn);
    ExpectChange(changes[1], "", LogLevel::Warn,  LogLevel::Error);
}

TEST(HooksTest, LevelChangesInsideOnMessageAreAppliedSilently)
{
    ScopedRegistry registry;
    auto& logger = LogSystem::Main();

    std::vector<LevelRecord> changes;
    RecordLevelChanges(changes);
    LogSystem::SetOnMessage([&](const LogMessageEvent&) { logger.SetLevel(LogLevel::Error); });

    logger.Info("trigger");

    EXPECT_EQ(logger.GetLevel(), LogLevel::Error); // applied...
    EXPECT_TRUE(changes.empty());                  // ...but not reported

    logger.SetLevel(LogLevel::Warn);               // outside the hook: reported again
    ASSERT_EQ(changes.size(), 1u);
    EXPECT_EQ(changes[0].Old, LogLevel::Error);
}

TEST(HooksTest, LoggingFromOnMessageDoesNotDeadlock)
{
    ScopedRegistry registry;

    int calls = 0;
    LogSystem::SetOnMessage([&calls](const LogMessageEvent&) {
        ++calls;
        vigil::Info("inner"); // written to the other sinks, not dispatched again
    });

    vigil::Info("outer");

    EXPECT_EQ(calls, 1);
}

// Replacing a hook destroys the old callback while the registry lock is held. A
// captured object may call LogSystem from its destructor, so the lock must be
// recursive.
TEST(HooksTest, ACallbackDestructorMayCallLogSystem)
{
    ScopedRegistry registry;

    struct CallsLogSystemOnDestruction
    {
        bool* Called;
        ~CallsLogSystemOnDestruction()
        {
            if (Called) *Called = LogSystem::Find("missing") == nullptr;
        }
    };

    bool called = false;
    {
        auto guard = std::make_shared<CallsLogSystemOnDestruction>(CallsLogSystemOnDestruction{ &called });
        LogSystem::SetOnMessage([guard](const LogMessageEvent&) {});
    }

    LogSystem::SetOnMessage(nullptr); // destroys the lambda and the guard under the lock

    EXPECT_TRUE(called);
}

TEST(HooksTest, EventsStartWithTraceLevels)
{
    const LevelChangeEvent event;

    EXPECT_EQ(event.OldLevel, LogLevel::Trace);
    EXPECT_EQ(event.NewLevel, LogLevel::Trace);
}

// =============================================================================
// OnFlush
// =============================================================================

TEST(HooksTest, OnFlushReportsEveryFlushedLogger)
{
    ScopedRegistry registry("app");

    std::vector<std::string> flushed;
    RecordFlushes(flushed);

    LogSystem::Create("A");
    LogSystem::Create("B");

    LogSystem::Flush("A");
    ASSERT_EQ(flushed.size(), 1u);
    EXPECT_EQ(flushed[0], "A");

    LogSystem::Flush("never_existed"); // unknown logger: no event
    EXPECT_EQ(flushed.size(), 1u);

    flushed.clear();
    LogSystem::FlushAll();             // one event per logger, main included

    std::sort(flushed.begin(), flushed.end());
    EXPECT_EQ(flushed, (std::vector<std::string>{ "A", "B", "app" }));
}

// =============================================================================
// OnShutdown, SetHooks and ClearHooks
// =============================================================================

TEST(HooksTest, OnShutdownRunsOnceBeforeTeardown)
{
    ScopedRegistry registry;

    std::size_t count         = 0;
    bool        wasInitialized = false;

    LogSystem::SetOnShutdown([&] {
        ++count;
        wasInitialized = LogSystem::IsInitialized();
    });

    LogSystem::Shutdown();
    LogSystem::Shutdown(); // second call is a no-op for the hook

    EXPECT_EQ(count, 1u);
    EXPECT_TRUE(wasInitialized);
    EXPECT_FALSE(LogSystem::IsInitialized());
}

TEST(HooksTest, SetHooksRegistersEverythingAndClearHooksRemovesEverything)
{
    ScopedRegistry registry;

    std::size_t messages = 0, levels = 0, flushes = 0, shutdowns = 0;

    const auto exercise = [] {
        LogSystem::Main().Info("message");
        LogSystem::Main().SetLevel(LogLevel::Trace);
        LogSystem::Main().Flush();   // not observed: only the system-level flush is
        LogSystem::FlushAll();
    };

    LogHooks hooks;
    hooks.OnMessage     = [&](const LogMessageEvent&)     { ++messages; };
    hooks.OnLevelChange = [&](const LevelChangeEvent&)    { ++levels; };
    hooks.OnFlush       = [&](const FlushEvent&)          { ++flushes; };
    hooks.OnShutdown    = [&]                             { ++shutdowns; };
    LogSystem::SetHooks(std::move(hooks));

    exercise();
    EXPECT_EQ(messages, 1u);
    EXPECT_EQ(levels,   1u);
    EXPECT_EQ(flushes,  1u);

    LogSystem::ClearHooks();
    exercise();
    EXPECT_EQ(messages, 1u);
    EXPECT_EQ(levels,   1u);
    EXPECT_EQ(flushes,  1u);

    LogSystem::Shutdown();
    EXPECT_EQ(shutdowns, 0u); // cleared before it could fire
}

// =============================================================================
// Pre-init & empty hook edge cases
// =============================================================================

TEST(HooksTest, HookRegistrationBeforeInitAndEmptyUpdatesAreNoOps)
{
    LogSystem::Shutdown();
    ASSERT_FALSE(LogSystem::IsInitialized());

    // All hook setters must silently ignore calls before Init().
    EXPECT_NO_THROW({
        LogSystem::SetHooks(LogHooks{});
        LogSystem::SetOnMessage([](const LogMessageEvent&) {});
        LogSystem::SetOnLevelChange([](const LevelChangeEvent&) {});
        LogSystem::SetOnFlush([](const FlushEvent&) {});
        LogSystem::SetOnShutdown([] {});
        LogSystem::ClearHooks();
    });

    // Clearing or setting empty hooks when no OnMessage hook is set is also a no-op.
    ScopedRegistry registry;
    EXPECT_NO_THROW({
        LogSystem::ClearHooks();
        LogSystem::SetHooks(LogHooks{});
    });
}

// =============================================================================
// Reentrancy: a hook calling back into LogSystem
// =============================================================================

TEST(HooksTest, ALevelChangeInsideOnLevelChangeDoesNotRecurse)
{
    ScopedRegistry registry;
    auto& network = LogSystem::Create("Network");

    std::size_t count = 0;
    LogSystem::SetOnLevelChange([&](const LevelChangeEvent&) {
        if (++count == 1)
        {
            network.SetLevel(LogLevel::Error);
            LogSystem::SetLevel("Network", LogLevel::Critical);
            LogSystem::SetGlobalLevel(LogLevel::Warn);
        }
    });

    network.SetLevel(LogLevel::Info);

    EXPECT_EQ(count, 1u);                                   // nested changes: not reported
    EXPECT_EQ(network.GetLevel(), LogLevel::Warn);          // ...but all applied, in order
    EXPECT_EQ(LogSystem::Main().GetLevel(), LogLevel::Warn);

    LogSystem::SetLevel("Network", LogLevel::Error);        // guard released afterwards
    EXPECT_EQ(count, 2u);
}

TEST(HooksTest, AFlushInsideOnFlushStillFlushesButDoesNotRecurse)
{
    ScopedRegistry registry;

    auto& named = LogSystem::Create(NamedConfig("Network").File("nested_flush.log"));

    std::size_t count = 0;
    bool firstFlushed = false;
    bool secondFlushed = false;
    const auto contains = [](const char* text) {
        return ReadFile(InLogDir("nested_flush.log")).find(text) != std::string::npos;
    };
    LogSystem::SetOnFlush([&](const FlushEvent&) {
        ++count;
        named.Info("first nested flush");
        LogSystem::Flush("Network");
        firstFlushed = contains("first nested flush");
        named.Info("second nested flush");
        LogSystem::FlushAll();
        secondFlushed = contains("second nested flush");
    });

    LogSystem::Flush("Network");

    EXPECT_EQ(count, 1u);
    EXPECT_TRUE(firstFlushed);
    EXPECT_TRUE(secondFlushed);
}

TEST(HooksTest, AShutdownInsideOnShutdownIsIgnored)
{
    ScopedRegistry registry;

    std::size_t count = 0;
    LogSystem::SetOnShutdown([&] {
        ++count;
        LogSystem::Shutdown();                   // nested: returns immediately
        EXPECT_TRUE(LogSystem::IsInitialized()); // teardown has not happened yet
    });

    LogSystem::Shutdown();

    EXPECT_EQ(count, 1u);
    EXPECT_FALSE(LogSystem::IsInitialized());
}

TEST(HooksTest, DifferentHooksCanNestButCyclesTerminate)
{
    {   // A flush hook may trigger a level change, and that hook still fires.
        ScopedRegistry registry;

        std::size_t levelChanges = 0;
        LogSystem::SetOnLevelChange([&](const LevelChangeEvent&) { ++levelChanges; });
        LogSystem::SetOnFlush([&](const FlushEvent&) { LogSystem::SetGlobalLevel(LogLevel::Warn); });

        LogSystem::FlushAll();

        EXPECT_EQ(levelChanges, 1u);
    }
    {   // LevelChange -> Flush -> LevelChange: the second one is suppressed.
        ScopedRegistry registry;

        std::size_t levelChanges = 0, flushes = 0;
        LogSystem::SetGlobalLevel(LogLevel::Error);

        LogSystem::SetOnLevelChange([&](const LevelChangeEvent&) {
            ++levelChanges;
            LogSystem::FlushAll();
        });
        LogSystem::SetOnFlush([&](const FlushEvent&) {
            ++flushes;
            LogSystem::SetGlobalLevel(LogLevel::Warn);
        });

        LogSystem::SetGlobalLevel(LogLevel::Info);

        EXPECT_EQ(levelChanges, 1u);
        EXPECT_EQ(flushes, 1u);
        EXPECT_EQ(LogSystem::Main().GetLevel(), LogLevel::Warn); // the nested change was applied
    }
}

TEST(HooksTest, TheReentrancyGuardIsPerThread)
{
    ScopedRegistry registry;

    std::size_t count = 0;
    LogSystem::SetOnFlush([&](const FlushEvent&) {
        if (++count == 1)
        {
            // Another thread is not "inside" the hook, so its flush fires it.
            std::thread other([] { LogSystem::FlushAll(); });
            other.join();
        }
    });

    LogSystem::FlushAll();

    EXPECT_EQ(count, 2u);
}

// =============================================================================
// Exceptions thrown by hooks
// =============================================================================

TEST(HooksTest, ExceptionsPropagateAndReleaseTheReentrancyGuard)
{
    {   // OnLevelChange: the new level is already applied when the hook throws.
        ScopedRegistry registry;

        std::size_t count = 0;
        LogSystem::SetOnLevelChange([&](const LevelChangeEvent&) {
            if (++count == 1) throw std::runtime_error("callback failure");
        });

        EXPECT_THROW(LogSystem::Main().SetLevel(LogLevel::Warn), std::runtime_error);
        EXPECT_EQ(LogSystem::Main().GetLevel(), LogLevel::Warn);

        LogSystem::Main().SetLevel(LogLevel::Error); // guard released: fires again
        EXPECT_EQ(count, 2u);
    }
    {   // OnFlush
        ScopedRegistry registry;

        std::size_t count = 0;
        LogSystem::SetOnFlush([&](const FlushEvent&) {
            if (++count == 1) throw std::runtime_error("callback failure");
        });

        EXPECT_THROW(LogSystem::FlushAll(), std::runtime_error);
        LogSystem::FlushAll();
        EXPECT_EQ(count, 2u);
    }
    {   // OnShutdown: a throwing hook aborts the teardown.
        ScopedRegistry registry;

        std::size_t count = 0;
        LogSystem::SetOnShutdown([&] {
            if (++count == 1) throw std::runtime_error("callback failure");
        });

        EXPECT_THROW(LogSystem::Shutdown(), std::runtime_error);
        EXPECT_TRUE(LogSystem::IsInitialized());

        LogSystem::Shutdown(); // guard released: the hook runs again and teardown completes
        EXPECT_EQ(count, 2u);
        EXPECT_FALSE(LogSystem::IsInitialized());
    }
}

// =============================================================================
// Concurrency
// =============================================================================

TEST(HooksTest, SilentAndNotifiedLevelChangesCanRunConcurrently)
{
    ScopedRegistry registry;
    auto& trigger = LogSystem::Main();
    auto& target  = LogSystem::Create("Network");

    constexpr int kIterations = 500;

    std::atomic<bool> start{false};
    std::atomic<int>  messageCount{0};
    std::atomic<int>  changeCount{0};

    // A level change made from inside OnMessage is applied silently.
    LogSystem::SetOnMessage([&](const LogMessageEvent&) {
        target.SetLevel(LogLevel::Error);
        ++messageCount;
    });
    LogSystem::SetOnLevelChange([&](const LevelChangeEvent&) { ++changeCount; });

    const auto run = [&](auto&& body) {
        return std::thread([&, body] {
            while (!start.load()) std::this_thread::yield();
            for (int i = 0; i < kIterations; ++i) body();
        });
    };

    std::thread messages = run([&] { trigger.Info("trigger"); });
    std::thread changes  = run([&] { target.SetLevel(LogLevel::Warn); });

    start.store(true);
    messages.join();
    changes.join();

    EXPECT_EQ(messageCount.load(), kIterations);
    EXPECT_EQ(changeCount.load(),  kIterations); // only the non-silent changes are reported
}
