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

#include "vigil/vigil.h"

#include "triggers/trigger_sigsegv.h"
#include "triggers/trigger_sigabrt.h"
#include "triggers/trigger_sigfpe.h"
#include "triggers/trigger_sigill.h"
#include "triggers/trigger_stack_overflow.h"
#include "triggers/trigger_terminate.h"
#include "triggers/trigger_pure_virtual.h"
#include "triggers/trigger_bad_alloc.h"
#include "triggers/trigger_invalid_param.h"

#include <chrono>
#include <cstring>
#include <cstdio>
#include <thread>

#if !defined(VIGIL_PLATFORM_WINDOWS)
    #include <signal.h>
    #include <sys/wait.h>
    #include <unistd.h>
#endif

// ============================================================================
// Helpers
// ============================================================================

static void PrintUsage()
{
    std::fprintf(stderr,
        "Usage: vigil_crash_test <trigger>\n\n"
        "Triggers:\n"
        "  sigsegv        Null pointer dereference  (SIGSEGV)\n"
        "  sigabrt        Explicit abort()          (SIGABRT)\n"
        "  sigfpe         Integer divide by zero    (SIGFPE)\n"
        "  sigill         Illegal instruction       (SIGILL)\n"
        "  stack_overflow Unbounded recursion\n"
        "  thread_stack_overflow  Unbounded recursion on a worker thread\n"
        "  terminate      noexcept violation        (std::terminate)\n"
        "  pure_virtual   Pure virtual call\n"
        "  bad_alloc      Exhaustive allocation     (std::bad_alloc)\n"
        "  async_log      SIGSEGV with a backed-up async logger\n"
        "  bad_alloc_recover  Catches a failed operator new and exits normally\n"
        "  bad_alloc_handler  Failed operator new with HandleAllocationFailure\n"
        "  deadline_sigalrm_blocked  SIGSEGV with SIGALRM blocked and a hung callback\n"
        "  fork_child_sigsegv  SIGSEGV in a forked child (POSIX only)\n"
#if defined(VIGIL_PLATFORM_WINDOWS)
        "  invalid_param  CRT invalid parameter     (Windows only)\n"
#endif
        "\n");
}

// ============================================================================
// Entry point
// ============================================================================

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        PrintUsage();
        return 1;
    }

    // async_log: the crash callback queues messages on an async logger right before
    // the process ends, so the final marker shows up only if the queue is drained.
    const bool asyncLog = std::strcmp(argv[1], "async_log") == 0;
    if (asyncLog)
    {
        vigil::LogSystemConfig config;
        config.Async        = true;
        config.ConsoleLevel = vigil::LogLevel::Info;
        config.Main.File.emplace();
        config.Main.File->Level = vigil::LogLevel::Off; // console only, no file on disk
        vigil::LogSystem::Init(config);
    }

    // deadline_sigalrm_blocked: the application blocks SIGALRM (inherited by Vigil's
    // threads) and the callback never returns; only the report deadline ends the process.
    const bool hangCallback = std::strcmp(argv[1], "deadline_sigalrm_blocked") == 0;
#if !defined(VIGIL_PLATFORM_WINDOWS)
    if (hangCallback)
    {
        sigset_t blocked;
        sigemptyset(&blocked);
        sigaddset(&blocked, SIGALRM);
        pthread_sigmask(SIG_BLOCK, &blocked, nullptr);
    }
#endif

    // Install the crash handler before triggering any fault.
    // The CTest harness matches this line (PASS_REGULAR_EXPRESSION) to verify that
    // the handler ran, the report file was written, and the reason is the expected one.
    vigil::CrashHandlerConfig crashConfig;
    crashConfig.Callback = [asyncLog, hangCallback](const vigil::CrashInfo& info) {
        std::fprintf(stderr, "[CrashConsumer] report=%s reason=%s\n",
                     info.reportPath ? info.reportPath : "(none)", info.reason);

        if (asyncLog)
        {
            for (int i = 0; i < 2000; ++i)
                VIGIL_LOG_INFO("filler message {}", i);
            VIGIL_LOG_CRITICAL("async-drain-marker");
        }

        while (hangCallback)
            std::this_thread::sleep_for(std::chrono::seconds(1));
    };
    crashConfig.HandleAllocationFailure = std::strcmp(argv[1], "bad_alloc_handler") == 0;
    vigil::CrashHandler::InstallWith(crashConfig);

    const char* trigger = argv[1];

#if !defined(VIGIL_PLATFORM_WINDOWS)
    // fork_child_sigsegv: a forked child has no watchdog, so its crash must reach the
    // handler that was active before Install() (here the default: death by SIGSEGV).
    if (std::strcmp(trigger, "fork_child_sigsegv") == 0)
    {
        const pid_t child = fork();
        if (child == 0)
            vigil::crash_triggers::TriggerSigSegV();

        int status = 0;
        waitpid(child, &status, 0);
        if (WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV)
            std::printf("child killed by SIGSEGV\n");
        else
            std::printf("child ended with wait status 0x%x\n", static_cast<unsigned>(status));
        return 0;
    }
#endif

    if      (std::strcmp(trigger, "sigsegv")        == 0 || asyncLog || hangCallback) vigil::crash_triggers::TriggerSigSegV();
    else if (std::strcmp(trigger, "sigabrt")        == 0) vigil::crash_triggers::TriggerSigAbrt();
    else if (std::strcmp(trigger, "sigfpe")         == 0) vigil::crash_triggers::TriggerSigFpe();
    else if (std::strcmp(trigger, "sigill")         == 0) vigil::crash_triggers::TriggerSigIll();
    else if (std::strcmp(trigger, "stack_overflow") == 0) vigil::crash_triggers::TriggerStackOverflow();
    else if (std::strcmp(trigger, "thread_stack_overflow") == 0) vigil::crash_triggers::TriggerThreadStackOverflow();
    else if (std::strcmp(trigger, "terminate")      == 0) vigil::crash_triggers::TriggerTerminate();
    else if (std::strcmp(trigger, "pure_virtual")   == 0) vigil::crash_triggers::TriggerPureVirtual();
    else if (std::strcmp(trigger, "bad_alloc")      == 0) vigil::crash_triggers::TriggerBadAlloc();
    else if (std::strcmp(trigger, "bad_alloc_handler") == 0) vigil::crash_triggers::TriggerOperatorNewFailure();
    else if (std::strcmp(trigger, "bad_alloc_recover") == 0)
    {
        vigil::crash_triggers::RecoverFromBadAlloc();
        return 0;
    }
#if defined(VIGIL_PLATFORM_WINDOWS)
    else if (std::strcmp(trigger, "invalid_param")  == 0) vigil::crash_triggers::TriggerInvalidParam();
#endif
    else
    {
        std::fprintf(stderr, "Unknown trigger: '%s'\n\n", trigger);
        PrintUsage();
        return 1;
    }

    // Unreachable: every crashing trigger path terminates the process.
    return 0;
}
