// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#include "vigil/crash_guard.h"

#include "trace/stack_trace.h"
#include "logging/detail/async_drain.h"

#include "vigil/detail/compiler_attributes.h"
#include "vigil/detail/debugger.h"
#include "vigil/detail/platform_detection.h"
#include "vigil/logging/log_system.h"

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <exception>
#include <filesystem>
#include <fstream>
#include <new>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#if defined(VIGIL_PLATFORM_WINDOWS)
    #include <Windows.h>
    #include <crtdbg.h>
#elif !defined(VIGIL_PLATFORM_WEB)
    #include <execinfo.h>
    #include <fcntl.h>
    #include <semaphore.h>
    #include <signal.h>
    #include <sys/mman.h>
    #include <sys/stat.h>
    #include <sys/types.h>
    #include <unistd.h>
#endif

namespace vigil {

namespace {

namespace fs = std::filesystem;

// =============================================================================
// Constants
// =============================================================================

namespace Constants {
    constexpr unsigned MaxFrames       = 64;
    constexpr unsigned InternalFrames  = 2;   // CaptureFrames() + SignalCrash()
    constexpr std::size_t ReasonBuffer = 512;

#if !defined(VIGIL_PLATFORM_WEB)
    constexpr unsigned DeadlineSeconds = 3;
#endif

#if defined(VIGIL_PLATFORM_WINDOWS)
    constexpr DWORD ThreadNameException = 0x406D1388; // MSVC SetThreadName ('MCA' | 0x40000000)
    constexpr DWORD CxxExceptionCode    = 0xE06D7363; // MSVC C++ exception ('msc' | 0xE0000000)
    constexpr ULONG StackGuaranteeBytes = 64 * 1024;
#elif !defined(VIGIL_PLATFORM_WEB)
    constexpr std::size_t AltStackSize  = 64 * 1024;
#endif
}

// =============================================================================
// Global state
// =============================================================================

struct CrashState
{
    std::atomic<bool> installed{false};
    std::atomic<bool> claimed{false};   // Set by the first thread that reports a crash.

    CrashCallback         callback;
    std::vector<fs::path> reportDirs;

    // True if a debugger was attached at Install(). Checked once there because
    // IsDebuggerAttached() is not safe to call on the crash path.
    bool debuggerAtInstall{false};

    // Written by the crashing thread, read by the watchdog after it is woken.
    std::atomic<const char*> reason{"Unknown fatal error"};
    std::atomic<unsigned>    frameCount{0};

    // Address that caused the fault, when the signal reports one (POSIX only).
    std::atomic<bool>          hasFaultAddress{false};
    std::atomic<std::uintptr_t> faultAddress{0};
    void*                    frames[Constants::MaxFrames]{};

#if !defined(VIGIL_PLATFORM_WINDOWS) && !defined(VIGIL_PLATFORM_WEB)
    pid_t ownerPid{0};                  // Process that owns the watchdog thread.

    // Handlers that were active before Install(), indexed like FatalSignals.
    struct sigaction previousActions[5]{};
#endif

#if defined(VIGIL_PLATFORM_WINDOWS)
    HANDLE wake{nullptr};
#elif defined(VIGIL_PLATFORM_MACOS)
    sem_t* wake{nullptr};
#elif !defined(VIGIL_PLATFORM_WEB)
    sem_t  wake;
#endif
};

// Intentionally leaked: a crash during static destruction must still find it alive.
// Function-local initialization keeps allocation exceptions on an ordinary call stack.
CrashState& State()
{
    static CrashState* state = new CrashState;
    return *state;
}

#if !defined(VIGIL_PLATFORM_WINDOWS) && !defined(VIGIL_PLATFORM_WEB)
// Alternate signal stack of the calling thread, mapped by InstallThreadAltStack().
// A thread_local array would cost every thread of the process 64 KiB of static
// TLS, including threads that never ask for it.
struct AltStack
{
    void* base{nullptr};

    AltStack() = default;
    AltStack(const AltStack&) = delete;
    AltStack& operator=(const AltStack&) = delete;

    // Runs at thread exit: stop the kernel using the stack before unmapping it.
    ~AltStack()
    {
        if (!base)
            return;

        stack_t disable{};
        disable.ss_flags = SS_DISABLE;
        sigaltstack(&disable, nullptr);
        munmap(base, Constants::AltStackSize);
    }
};

thread_local AltStack t_AltStack;
#endif

// =============================================================================
// Platform primitives
// =============================================================================

[[noreturn]] void HardExit() noexcept
{
    // Flush code coverage data before aborting
    VIGIL_FLUSH_COVERAGE();

#if defined(VIGIL_PLATFORM_WINDOWS)
    TerminateProcess(GetCurrentProcess(), EXIT_FAILURE);
    std::abort();
#elif defined(VIGIL_PLATFORM_WEB)
    std::abort();
#else
    _exit(EXIT_FAILURE);
#endif
}

// Blocks the calling thread forever; the watchdog ends the process.
[[noreturn]] void Park() noexcept
{
#if defined(VIGIL_PLATFORM_WEB)
    HardExit();
#else
    for (;;)
    {
#if defined(VIGIL_PLATFORM_WINDOWS)
        Sleep(INFINITE);
#else
        pause();
#endif
    }
#endif
}

// Captures the raw stack into State().frames, dropping the innermost @p skip
// frames (this function included). Returns the number of frames kept.
VIGIL_NOINLINE unsigned CaptureFrames(unsigned skip) noexcept
{
#if defined(VIGIL_PLATFORM_WINDOWS)
    return CaptureStackBackTrace(skip, Constants::MaxFrames, State().frames, nullptr);
#elif defined(VIGIL_PLATFORM_WEB)
    (void)skip;
    return 0;
#else
    auto& state = State();
    const int captured = backtrace(state.frames, static_cast<int>(Constants::MaxFrames));
    if (captured <= 0)
        return 0;

    unsigned count = static_cast<unsigned>(captured);

    // If everything would be skipped, keep the full stack rather than nothing.
    if (skip >= count)
        return count;

    count -= skip;
    std::memmove(state.frames, state.frames + skip, count * sizeof(void*));
    return count;
#endif
}

unsigned long ProcessId() noexcept
{
#if defined(VIGIL_PLATFORM_WINDOWS)
    return GetCurrentProcessId();
#elif defined(VIGIL_PLATFORM_WEB)
    return 0;
#else
    return static_cast<unsigned long>(getpid());
#endif
}

#if !defined(VIGIL_PLATFORM_WEB)

void WakeWatchdog() noexcept
{
#if defined(VIGIL_PLATFORM_WINDOWS)
    if (!SetEvent(State().wake)) HardExit();
#else
    // Two waiters: the watchdog and the deadline thread.
    for (int waiter = 0; waiter < 2; ++waiter)
    {
    #if defined(VIGIL_PLATFORM_MACOS)
        if (sem_post(State().wake) != 0) HardExit();
    #else
        if (sem_post(&State().wake) != 0) HardExit();
    #endif
    }
#endif
}

void WaitForCrash() noexcept
{
#if defined(VIGIL_PLATFORM_WINDOWS)
    if (WaitForSingleObject(State().wake, INFINITE) != WAIT_OBJECT_0) HardExit();
#elif defined(VIGIL_PLATFORM_MACOS)
    int result;
    do { result = sem_wait(State().wake); }
    while (result == -1 && errno == EINTR);

    if (result == -1) HardExit();
#else
    int result;
    do { result = sem_wait(&State().wake); }
    while (result == -1 && errno == EINTR);

    if (result == -1) HardExit();
#endif
}

// Kills the process if the report pipeline hangs (corrupted heap, held locks, ...).
#if defined(VIGIL_PLATFORM_WINDOWS)

DWORD WINAPI DeadlineProc(LPVOID)
{
    Sleep(Constants::DeadlineSeconds * 1000);
    HardExit();
}

void ArmDeadline() noexcept
{
    HANDLE h = CreateThread(nullptr, 0, DeadlineProc, nullptr, 0, nullptr);
    if (!h) HardExit();

    SetThreadPriority(h, THREAD_PRIORITY_TIME_CRITICAL);
    CloseHandle(h);
}

#else

// Started by Install() and woken together with the watchdog. A thread rather than
// alarm(): an application that blocks or handles SIGALRM cannot disable it.
[[noreturn]] void DeadlineMain() noexcept
{
    WaitForCrash();

    // A developer with a debugger needs time to inspect.
    if (State().debuggerAtInstall)
        Park();

    timespec remaining{ static_cast<time_t>(Constants::DeadlineSeconds), 0 };
    while (nanosleep(&remaining, &remaining) == -1 && errno == EINTR) {}
    HardExit();
}

#endif

#endif // !defined(VIGIL_PLATFORM_WEB)

// =============================================================================
// Crash report  (watchdog thread on native; synchronous on Web)
// =============================================================================

// Logs and flushes; falls back to stderr when the logger is not available.
void Emit(const std::string& message)
{
    if (LogSystem::IsInitialized())
    {
        VIGIL_LOG_CRITICAL("{}", message);
        LogSystem::FlushAll();
    }
    else
    {
        std::fprintf(stderr, "%s\n", message.c_str());
    }
}

std::string CaptureTrace()
{
    // This acquire load pairs with the release store in SignalCrash(), so the
    // frames and the reason are fully visible after it.
    const unsigned count = State().frameCount.load(std::memory_order_acquire);
    if (count == 0)
        return {};

    try {
        return StackTrace::Format(StackTrace::CaptureFromAddresses(State().frames, count));
    } catch (...) {
        return "[vigil] Stack trace symbolication failed.";
    }
}

enum class UtcFormat
{
    FileName,
    Report
};

// Writes @p now as UTC into @p buffer. No allocation: it runs before the heap is trusted.
void FormatUtc(UtcFormat format, std::time_t now, char (&buffer)[32]) noexcept
{
    std::tm utc{};

#if defined(VIGIL_PLATFORM_WINDOWS)
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif

    const std::size_t written = (format == UtcFormat::FileName)
        ? std::strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", &utc)
        : std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &utc);
    if (written == 0)
        std::snprintf(buffer, sizeof(buffer), "unknown");
}

#if !defined(VIGIL_PLATFORM_WEB)

// Minimal file primitives for the raw report: no allocation, no C++ streams.
#if defined(VIGIL_PLATFORM_WINDOWS)

using RawFile = HANDLE;

RawFile OpenRawFile(const fs::path& dir, const char* name) noexcept
{
    wchar_t path[2048];
    const wchar_t*    dirText = dir.c_str();
    const std::size_t dirLen  = std::wcslen(dirText);
    const std::size_t nameLen = std::strlen(name);
    if (dirLen + 1 + nameLen + 1 > sizeof(path) / sizeof(path[0]))
        return INVALID_HANDLE_VALUE;

    std::wmemcpy(path, dirText, dirLen);
    path[dirLen] = L'\0';
    CreateDirectoryW(path, nullptr); // one level only; WriteReport() creates the rest

    std::size_t length = dirLen;
    path[length++] = L'\\';
    for (std::size_t i = 0; i < nameLen; ++i)
        path[length++] = static_cast<wchar_t>(name[i]); // the name is ASCII
    path[length] = L'\0';

    return CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, nullptr);
}

bool IsOpen(RawFile file) noexcept { return file != INVALID_HANDLE_VALUE; }

void WriteRaw(RawFile file, const char* data, std::size_t size) noexcept
{
    DWORD written = 0;
    WriteFile(file, data, static_cast<DWORD>(size), &written, nullptr);
}

void CloseRawFile(RawFile file) noexcept { CloseHandle(file); }

#else

using RawFile = int;

RawFile OpenRawFile(const fs::path& dir, const char* name) noexcept
{
    char path[4096];
    const int length = std::snprintf(path, sizeof(path), "%s/%s", dir.c_str(), name);
    if (length < 0 || static_cast<std::size_t>(length) >= sizeof(path))
        return -1;

    mkdir(dir.c_str(), 0777); // one level only; WriteReport() creates the rest
    return open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
}

bool IsOpen(RawFile file) noexcept { return file >= 0; }

void WriteRaw(RawFile file, const char* data, std::size_t size) noexcept
{
    while (size > 0)
    {
        const ssize_t written = write(file, data, size);
        if (written < 0 && errno == EINTR)
            continue;
        if (written <= 0)
            return;
        data += written;
        size -= static_cast<std::size_t>(written);
    }
}

void CloseRawFile(RawFile file) noexcept { close(file); }

#endif

void WriteRawText(RawFile file, const char* text) noexcept
{
    WriteRaw(file, text, std::strlen(text));
}

// Writes the reason and the unsymbolized frames before anything allocates, so the
// report exists even if symbolization hangs or crashes on a corrupted heap.
// Returns the index of the directory written to, or -1.
int WriteRawReport(const char* reason, const char* details, void* const* frames, unsigned count,
                   const char* name, const char* time) noexcept
{
    const auto& dirs = State().reportDirs;
    for (std::size_t i = 0; i < dirs.size(); ++i)
    {
        const RawFile file = OpenRawFile(dirs[i], name);
        if (!IsOpen(file))
            continue;

        char line[128];
        std::snprintf(line, sizeof(line), "Vigil crash report\nTime:    %s UTC\nProcess: %lu\n\n",
                      time, ProcessId());
        WriteRawText(file, line);
        WriteRawText(file, "Reason:\n");
        WriteRawText(file, reason);
        WriteRawText(file, details);
        WriteRawText(file, "\n\nStack trace (unsymbolized):\n");

        if (count == 0)
            WriteRawText(file, "Not available.\n");
        for (unsigned frame = 0; frame < count; ++frame)
        {
            std::snprintf(line, sizeof(line), "  #%-2u %p\n", frame, frames[frame]);
            WriteRawText(file, line);
        }

        CloseRawFile(file);
        return static_cast<int>(i);
    }
    return -1;
}

#else

// Web reports synchronously, with no watchdog deadline to outlive.
int WriteRawReport(const char*, const char*, void* const*, unsigned, const char*, const char*) noexcept
{
    return -1;
}

#endif // !defined(VIGIL_PLATFORM_WEB)

// Writes the symbolized report over the raw one, or to the first candidate directory
// that accepts it if no raw report was written. Returns the file path, or an empty
// string if every candidate failed.
std::string WriteReport(const char* reason, const char* details, const std::string& trace,
                        const char* name, const char* time, int rawDir)
{
    try
    {
        const auto& dirs = State().reportDirs;
        for (std::size_t i = 0; i < dirs.size(); ++i)
        {
            if (rawDir >= 0 && i != static_cast<std::size_t>(rawDir))
                continue;

            std::error_code ec;
            fs::create_directories(dirs[i], ec);

            const fs::path path = dirs[i] / name;
            std::ofstream  file(path, std::ios::trunc);
            if (!file)
                continue;

            file << "Vigil crash report\n"
                 << "Time:    " << time << " UTC\n"
                 << "Process: " << ProcessId() << "\n\n"
                 << "Reason:\n" << reason << details << "\n\n"
                 << "Stack trace:\n" << (trace.empty() ? "Not available." : trace) << '\n';
            file.close();

            if (!file.fail())
                return path.string();
        }

        // The rewrite failed, but the raw report is still on disk.
        if (rawDir >= 0)
            return (dirs[static_cast<std::size_t>(rawDir)] / name).string();
    }
    catch (...) {}

    return {};
}

// Builds and delivers the crash report.
[[noreturn]] VIGIL_NOINLINE void Report()
{
    auto& state = State();

    // This acquire load pairs with the release store in SignalCrash(), so the
    // frames and the reason are fully visible after it.
    const unsigned    count  = state.frameCount.load(std::memory_order_acquire);
    const char*       reason = state.reason.load(std::memory_order_relaxed);

    // Extra lines under the reason in the report and the log; CrashInfo::reason stays short.
    char details[64] = "";
    if (state.hasFaultAddress.load(std::memory_order_relaxed))
    {
        std::snprintf(details, sizeof(details), "\nFault address: 0x%016llx",
                      static_cast<unsigned long long>(state.faultAddress.load(std::memory_order_relaxed)));
    }
    const std::time_t now    = std::time(nullptr);

    char time[32];
    char stamp[32];
    char name[96];
    FormatUtc(UtcFormat::Report, now, time);
    FormatUtc(UtcFormat::FileName, now, stamp);
    std::snprintf(name, sizeof(name), "crash_%s_%lu.txt", stamp, ProcessId());

    // 1. Raw report: reason and addresses, written before the first allocation.
    const int rawDir = WriteRawReport(reason, details, state.frames, count, name, time);

    const std::string trace = CaptureTrace();

    // 2. Symbolized report: independent of Vigil's logging locks, so it persists the crash
    //    even when the faulting thread died holding LogSystem or sink locks.
    const std::string path = WriteReport(reason, details, trace, name, time, rawDir);

    // 3. Log: takes the registry and sink locks, which the faulting thread may still hold.
    std::string message = std::string("Fatal error:\n") + reason + details;
    if (!trace.empty())
        message += "\n\n" + trace + '\n';
    Emit(message);

    Emit(path.empty() ? std::string("Crash report could not be written.")
                      : "Crash report written to " + path);

    // 4. User callback: arbitrary code that may block, allocate, or crash. It runs last so
    //    it can never prevent the steps above.
    if (State().callback)
    {
        const CrashInfo info{
            reason,
            trace.empty() ? nullptr : trace.c_str(),
            path.empty()  ? nullptr : path.c_str()
        };

        try { State().callback(info); } catch (...) {}
    }

    // Break first: if the async worker is the thread that crashed, the drain below
    // waits for it until the deadline, which is not armed when a debugger is attached.
    VIGIL_DEBUGBREAK_IF_ATTACHED();

    // Async loggers only queue a flush; write what is queued before the process ends.
    detail::DrainAsyncLogging();

    std::fflush(nullptr);

    HardExit();
}

// =============================================================================
// Crash signaling and watchdog thread
// =============================================================================

// Entry point for every fatal path. Async-signal-safe: no allocation, no locks.
// Hands the crash to the watchdog thread on native platforms, or reports directly on Web.
//
// @param reason         Must stay valid until the process ends (the caller parks here).
// @param handlerFrames  Frames added by the caller's own handler(s) that should be
//                       hidden from the trace (the handler itself, signal trampoline...).
// @param captureFrames  False on stack overflow, where there is no room to walk the stack.
[[noreturn]] VIGIL_NOINLINE void SignalCrash(
    const char* reason,
    unsigned    handlerFrames = 0,
    bool        captureFrames = true,
    const void* faultAddress  = nullptr,
    bool        hasFault      = false) noexcept
{
    // Only the first crash is reported; the deadline timer covers a crash
    // inside the watchdog itself.
    if (State().claimed.exchange(true, std::memory_order_acq_rel))
        Park();

#if !defined(VIGIL_PLATFORM_WINDOWS) && !defined(VIGIL_PLATFORM_WEB)
    // fork() does not copy threads: a child that crashes has no watchdog and
    // would park forever, so end it right away.
    if (getpid() != State().ownerPid)
        HardExit();
#endif

    State().reason.store(reason, std::memory_order_relaxed);
    State().faultAddress.store(reinterpret_cast<std::uintptr_t>(faultAddress), std::memory_order_relaxed);
    State().hasFaultAddress.store(hasFault, std::memory_order_relaxed);

    const unsigned count = captureFrames
        ? CaptureFrames(Constants::InternalFrames + handlerFrames)
        : 0;
    State().frameCount.store(count, std::memory_order_release);

#if defined(VIGIL_PLATFORM_WEB)
    Report();
#else
    WakeWatchdog();
    Park();
#endif
}

#if !defined(VIGIL_PLATFORM_WEB)

[[noreturn]] void WatchdogMain() noexcept
{
    WaitForCrash();

#if defined(VIGIL_PLATFORM_WINDOWS)
    // The deadline guards against hangs; a developer with a debugger needs time to inspect.
    if (!State().debuggerAtInstall)
        ArmDeadline();
#endif

    Report();
}

void StartWatchdog()
{
#if defined(VIGIL_PLATFORM_WINDOWS)
    State().wake = CreateEventA(nullptr, /*bManualReset=*/TRUE, /*bInitialState=*/FALSE, nullptr);
    if (!State().wake) HardExit();
#elif defined(VIGIL_PLATFORM_MACOS)
    const std::string name = "/vigil_crash_" + std::to_string(ProcessId());

    // macOS does not implement sem_init(). Unlink the name immediately after
    // opening; the semaphore remains valid through its open descriptor.
    if (sem_unlink(name.c_str()) != 0 && errno != ENOENT)
        HardExit();

    State().wake = sem_open(name.c_str(), O_CREAT | O_EXCL, 0600, 0);
    if (State().wake == SEM_FAILED) HardExit();

    if (sem_unlink(name.c_str()) != 0)
        HardExit();
#else
    if (sem_init(&State().wake, /*pshared=*/0, /*value=*/0) != 0) HardExit();
#endif

    std::thread(WatchdogMain).detach();
#if !defined(VIGIL_PLATFORM_WINDOWS)
    std::thread(DeadlineMain).detach();
#endif
}

#endif // !defined(VIGIL_PLATFORM_WEB)

// =============================================================================
// std::terminate handler  (all platforms)
// =============================================================================

// Appends @p text to the NUL-terminated buffer without allocating.
void AppendReason(char* buffer, std::size_t capacity, const char* text) noexcept
{
    const std::size_t used = std::strlen(buffer);
    if (used + 1 >= capacity)
        return;

    std::snprintf(buffer + used, capacity - used, "%s", text);
}

// Installed only with CrashHandlerConfig::HandleAllocationFailure.
[[noreturn]] void OnNewFailure()
{
    SignalCrash("std::bad_alloc / operator new failure", 1);
}

[[noreturn]] void OnTerminate()
{
    // No heap here: std::terminate may be running because memory is exhausted.
    // The buffer is thread-local and this thread parks forever, so the pointer
    // handed to the watchdog stays valid.
    thread_local char reason[Constants::ReasonBuffer];
    std::snprintf(reason, sizeof(reason), "std::terminate() called");

    if (const std::exception_ptr ep = std::current_exception())
    {
        try { std::rethrow_exception(ep); }
        catch (const std::exception& e) {
            AppendReason(reason, sizeof(reason), "\nUnhandled exception: ");
            AppendReason(reason, sizeof(reason), e.what());
        }
        catch (...) {
            AppendReason(reason, sizeof(reason), "\nUnhandled non-standard exception.");
        }
    }
    else
    {
        AppendReason(reason, sizeof(reason),
                     " (no active exception - possible noexcept violation, "
                     "pure virtual call, or explicit std::terminate()).");
    }

    SignalCrash(reason, /*handlerFrames=*/1);
}

// =============================================================================
// Platform handlers
// =============================================================================

#if defined(VIGIL_PLATFORM_WINDOWS)

[[noreturn]] void OnPureCall()
{
    SignalCrash("Pure virtual function call", 1);
}

[[noreturn]] void OnAbort(int)
{
    SignalCrash("SIGABRT (abort)", 1);
}

[[noreturn]] void OnInvalidParameter(
    const wchar_t* expression,
    const wchar_t* function,
    const wchar_t* file,
    unsigned int   line,
    uintptr_t      /*reserved*/)
{
    auto narrow = [](const wchar_t* w) -> std::string {
        if (!w) return {};
        int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
        if (n <= 1) return {};
        std::string s(static_cast<std::size_t>(n), '\0');
        WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
        s.resize(static_cast<std::size_t>(n - 1));
        return s;
    };

    // Thread-local: this thread parks forever, so the pointer outlives the call.
    thread_local std::string reason;
    reason = "CRT invalid parameter";
    if (function)   { reason += "\nFunction: ";   reason += narrow(function);   }
    if (expression) { reason += "\nExpression: "; reason += narrow(expression); }
    if (file)       { reason += "\nFile: ";       reason += narrow(file) + ':' + std::to_string(line); }

    SignalCrash(reason.c_str(), 1);
}

const char* DescribeException(DWORD code) noexcept
{
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION:      return "Access violation";
        case EXCEPTION_ILLEGAL_INSTRUCTION:   return "Illegal instruction";
        case EXCEPTION_INT_DIVIDE_BY_ZERO:    return "Integer divide by zero";
        case EXCEPTION_INT_OVERFLOW:          return "Integer overflow";
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:    return "Float divide by zero";
        case EXCEPTION_FLT_OVERFLOW:          return "Float overflow";
        case EXCEPTION_FLT_UNDERFLOW:         return "Float underflow";
        case EXCEPTION_STACK_OVERFLOW:        return "Stack overflow";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "Array bounds exceeded";
        case EXCEPTION_DATATYPE_MISALIGNMENT: return "Datatype misalignment";
        case EXCEPTION_BREAKPOINT:            return "Breakpoint";
        case Constants::CxxExceptionCode:     return "Unhandled C++ exception (std::terminate)";
        default:                              return "Unknown structured exception (SEH)";
    }
}

// The filter that was active before Install(), normally the CRT's.
LPTOP_LEVEL_EXCEPTION_FILTER g_PreviousFilter = nullptr;

LONG WINAPI OnUnhandledException(EXCEPTION_POINTERS* info)
{
    if (!info || !info->ExceptionRecord)
        return EXCEPTION_CONTINUE_SEARCH;

    const DWORD code = info->ExceptionRecord->ExceptionCode;

    if (code == Constants::ThreadNameException)
        return EXCEPTION_CONTINUE_SEARCH;

    // The CRT's filter makes the exception current and calls std::terminate(), so
    // OnTerminate() can report its what(). Without it the message is lost.
    if (code == Constants::CxxExceptionCode && g_PreviousFilter)
        g_PreviousFilter(info);

    // Returning EXCEPTION_EXECUTE_HANDLER here would let the OS kill the process
    // before the watchdog finishes, so every path parks the thread instead.
    if (code == EXCEPTION_STACK_OVERFLOW)
        SignalCrash("Stack overflow (EXCEPTION_STACK_OVERFLOW)", 1, /*captureFrames=*/false);

    SignalCrash(DescribeException(code), 1);
}

void InstallPlatformHandlers()
{
    // Keep the flags the application already set.
    SetErrorMode(GetErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);

    // Debug CRT: print asserts and errors to stderr instead of opening a dialog.
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR,  _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR,  _CRTDBG_FILE_STDERR);

    g_PreviousFilter = SetUnhandledExceptionFilter(OnUnhandledException);
    _set_purecall_handler(&OnPureCall);
    _set_invalid_parameter_handler(&OnInvalidParameter);

    // SEH already covers access violations, FPU faults and illegal instructions.
    signal(SIGABRT, &OnAbort);
}

#elif defined(VIGIL_PLATFORM_WEB)

void InstallPlatformHandlers()
{
    // Browser runtimes handle traps via WebAssembly exceptions/traps;
    // std::terminate() is already hooked in CrashHandler::Install().
}

#else

const char* DescribeSignal(int signum) noexcept
{
    switch (signum) {
        case SIGSEGV: return "Segmentation fault (SIGSEGV)";
        case SIGABRT: return "Abort signal (SIGABRT)";
        case SIGFPE:  return "Floating-point exception (SIGFPE)";
        case SIGILL:  return "Illegal instruction (SIGILL)";
        case SIGBUS:  return "Bus error (SIGBUS)";
        default:      return "Unknown fatal signal";
    }
}

constexpr int FatalSignals[] = { SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGBUS };
static_assert(sizeof(FatalSignals) / sizeof(FatalSignals[0])
              == sizeof(CrashState::previousActions) / sizeof(CrashState::previousActions[0]),
              "one saved action per fatal signal");

// Warning: Only async-signal-safe calls permitted here.
// Hidden from the trace: OnFatalSignal itself and the kernel's signal trampoline.
void OnFatalSignal(int signum, siginfo_t* info, void* /*context*/)
{
    // fork() does not copy threads, so a child has no watchdog. Hand the signal back
    // to the handler that was active before Install(): the re-raised signal is
    // delivered under it when this handler returns.
    if (getpid() != State().ownerPid)
    {
        for (std::size_t i = 0; i < sizeof(FatalSignals) / sizeof(FatalSignals[0]); ++i)
        {
            if (FatalSignals[i] == signum)
                sigaction(signum, &State().previousActions[i], nullptr);
        }
        raise(signum);
        return;
    }

    // si_addr is meaningful only for faults the kernel raised (si_code > 0), not
    // for abort() or kill().
    const bool hasFault = info && info->si_code > 0 && signum != SIGABRT;
    SignalCrash(DescribeSignal(signum), /*handlerFrames=*/2, /*captureFrames=*/true,
                hasFault ? info->si_addr : nullptr, hasFault);
}

void InstallPlatformHandlers()
{
    // The first backtrace() call may allocate (it loads libgcc); prime it here
    // so it never happens inside a signal handler.
    void* probe = nullptr;
    backtrace(&probe, 1);

    struct sigaction action{};
    action.sa_sigaction = OnFatalSignal;
    action.sa_flags     = SA_SIGINFO | SA_ONSTACK | SA_RESTART;
    sigemptyset(&action.sa_mask);

    for (std::size_t i = 0; i < sizeof(FatalSignals) / sizeof(FatalSignals[0]); ++i)
    {
        if (sigaction(FatalSignals[i], &action, &State().previousActions[i]) != 0)
            HardExit();
    }
}

#endif

std::vector<fs::path> ResolveReportDirs(const fs::path& preferred)
{
    std::vector<fs::path> dirs;
    std::error_code       ec;

    // Resolved now, not at crash time, so a later chdir() cannot move the reports.
    if (!preferred.empty())
    {
        fs::path absolute = fs::absolute(preferred, ec);
        if (!absolute.empty()) dirs.push_back(std::move(absolute));
    }

#if defined(VIGIL_PLATFORM_WEB)
    const fs::path temp{ "/tmp" };
    fs::create_directories(temp, ec);
    if (!ec) dirs.push_back(temp);
#else
    fs::path temp = fs::temp_directory_path(ec);
    if (!temp.empty()) dirs.push_back(std::move(temp));
#endif

    return dirs;
}

} // namespace

// =============================================================================
// CrashHandler public API
// =============================================================================

void CrashHandler::Install(CrashCallback callback, const fs::path& reportDirectory)
{
    CrashHandlerConfig config;
    config.Callback        = std::move(callback);
    config.ReportDirectory = reportDirectory;
    InstallWith(config);
}

void CrashHandler::InstallWith(const CrashHandlerConfig& config)
{
    auto& state = State();
    if (state.installed.exchange(true, std::memory_order_acq_rel))
        return;

    state.callback          = config.Callback;
    state.reportDirs        = ResolveReportDirs(config.ReportDirectory);
    state.debuggerAtInstall = detail::IsDebuggerAttached();

#if !defined(VIGIL_PLATFORM_WINDOWS) && !defined(VIGIL_PLATFORM_WEB)
    state.ownerPid = getpid();
#endif

#if !defined(VIGIL_PLATFORM_WEB)
    // The watchdog and the alt stack must exist before any handler is armed.
    StartWatchdog();
    InstallThreadAltStack();
#endif

    std::set_terminate(&OnTerminate);
    InstallPlatformHandlers();

    if (config.HandleAllocationFailure)
        std::set_new_handler(&OnNewFailure);
}

void CrashHandler::InstallThreadAltStack() noexcept
{
    if (!State().installed.load(std::memory_order_acquire))
        return;

#if defined(VIGIL_PLATFORM_WINDOWS)
    ULONG bytes = Constants::StackGuaranteeBytes;
    SetThreadStackGuarantee(&bytes);
#elif !defined(VIGIL_PLATFORM_WEB)
    AltStack& alt = t_AltStack;
    if (!alt.base)
    {
        void* memory = mmap(nullptr, Constants::AltStackSize, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (memory == MAP_FAILED)
            HardExit();
        alt.base = memory;
    }

    stack_t stack{};
    stack.ss_sp   = alt.base;
    stack.ss_size = Constants::AltStackSize;

    if (sigaltstack(&stack, nullptr) != 0)
        HardExit();
#endif
}

bool CrashHandler::IsInstalled() noexcept
{
    return State().installed.load(std::memory_order_acquire);
}

} // namespace vigil
