// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#if !defined(_WIN32)

#include "stack_trace_backend.h"

#include "vigil/detail/compiler_features.h"

#include <backtrace.h> // libbacktrace

#if VIGIL_HAS_INCLUDE(<cxxabi.h>)
    #include <cxxabi.h> // abi::__cxa_demangle
    #define VIGIL_HAS_CXXABI 1
#endif

#if VIGIL_HAS_INCLUDE(<execinfo.h>)
    #include <execinfo.h> // backtrace()
    #define VIGIL_HAS_EXECINFO 1
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>

namespace vigil::detail {

//==============================================================================
// libbacktrace state
//==============================================================================

namespace {

// backtrace_create_state() must be called once per process. The resulting
// state is not thread-safe for concurrent backtrace_pcinfo() calls with
// threaded=0; all resolution is serialized via BacktraceState::mutex.
//
// Errors are swallowed intentionally: if libbacktrace cannot locate the binary
// or its DWARF data, symbols remain empty rather than aborting.

void OnBacktraceError(void* /*data*/, const char* /*msg*/, int /*errnum*/) {}

struct BacktraceState
{
    backtrace_state* state = nullptr;
    std::mutex       mutex;

    BacktraceState()
    {
        // nullptr -> libbacktrace locates the binary automatically:
        //   Linux: /proc/self/exe
        //   macOS: _NSGetExecutablePath()
        // threaded=0: we serialize access ourselves via mutex above.
        state = backtrace_create_state(
            nullptr, /*threaded=*/0, OnBacktraceError, /*data=*/nullptr);
    }

    // The libbacktrace allocation is intentionally process-lifetime and is not
    // released by this wrapper.
};

BacktraceState& GetState()
{
    static BacktraceState s;
    return s;
}

} // namespace

//==============================================================================
// Itanium ABI demangling
//==============================================================================

namespace {

[[nodiscard]] std::string Demangle(const char* mangled)
{
    if (!mangled || mangled[0] == '\0')
        return {};

#if defined(VIGIL_HAS_CXXABI)
    int status = 0;
    std::unique_ptr<char, decltype(&free)> demangled(
        abi::__cxa_demangle(mangled, nullptr, nullptr, &status), &free);

    return (status == 0 && demangled)
        ? std::string(demangled.get())
        : std::string(mangled);
#else
    return std::string(mangled);
#endif
}

} // namespace

//==============================================================================
// libbacktrace callbacks
//==============================================================================

namespace {

struct ResolutionContext
{
    std::vector<StackFrame>* output;
    std::uintptr_t           address;
};

int FullCallback(
    void*       data,
    uintptr_t   /*pc*/,
    const char* filename,
    int         lineno,
    const char* function)
{
    auto* ctx = static_cast<ResolutionContext*>(data);

    StackFrame frame;
    frame.address    = ctx->address;
    frame.symbolName = Demangle(function);
    frame.fileName   = filename ? filename : "";
    frame.line       = lineno > 0 ? static_cast<std::uint32_t>(lineno) : 0u;
    frame.column     = 0u;
    frame.isInlined  = false; // Provisional — corrected in ResolveOne(): the last frame
                              // for this PC is the physical one, the rest are inlined.

    ctx->output->push_back(std::move(frame));
    return 0;
}

void ErrorCallback(void* data, const char* /*msg*/, int /*errnum*/)
{
    auto* ctx = static_cast<ResolutionContext*>(data);

    StackFrame frame;
    frame.address   = ctx->address;
    frame.isInlined = false;
    ctx->output->push_back(std::move(frame));
}

} // namespace

//==============================================================================
// Internal resolution helpers
//==============================================================================

namespace {

// Resolves a single PC into one or more StackFrames via libbacktrace.
// Must be called with BacktraceState::mutex held.
void ResolveOne(
    backtrace_state*         state,
    uintptr_t                pc,
    std::vector<StackFrame>& output)
{
    const std::size_t before = output.size();

    // Return addresses point past the call; step back one byte so the lookup lands
    // on the call site, not on the next line or function (e.g. after a noreturn call).
    const uintptr_t lookupPc = pc > 0 ? pc - 1 : pc;

    ResolutionContext ctx{&output, static_cast<std::uintptr_t>(pc)};
    backtrace_pcinfo(state, lookupPc, FullCallback, ErrorCallback, &ctx);

    // libbacktrace reports inlined call sites first and the physical
    // (outermost) frame last for a given PC. Mark every frame inlined
    // except the final one.
    for (std::size_t i = before; i + 1 < output.size(); ++i)
        output[i].isInlined = true;
}

// Fallback when libbacktrace failed to initialize. Uses backtrace_symbols()
// for best-effort symbol names; falls back to raw addresses if that fails too.
[[nodiscard]] std::vector<StackFrame> FallbackResolve(
    const void* const* addresses,
    std::size_t        count)
{
    std::vector<StackFrame> frames;
    frames.reserve(count);

#if defined(VIGIL_HAS_EXECINFO)
    char** syms = ::backtrace_symbols(
        const_cast<void* const*>(addresses),
        static_cast<int>(count));

    for (std::size_t i = 0; i < count; ++i)
    {
        StackFrame f;
        f.address    = reinterpret_cast<std::uintptr_t>(addresses[i]);
        // syms[i]: "module(mangled+offset) [address]" — demangle if present.
        f.symbolName = syms ? Demangle(syms[i]) : "";
        frames.push_back(std::move(f));
    }

    if (syms)
        free(syms);
#else
    for (std::size_t i = 0; i < count; ++i)
    {
        StackFrame f;
        f.address = reinterpret_cast<std::uintptr_t>(addresses[i]);
        frames.push_back(std::move(f));
    }
#endif

    return frames;
}

} // namespace

//==============================================================================
// Public POSIX API
//==============================================================================

std::vector<StackFrame> CaptureFrames(
    unsigned    framesToSkip,
    unsigned    maxFrames,
    const void* callerBoundary)
{
#if defined(VIGIL_HAS_EXECINFO)
    if (maxFrames == 0)
        return {};

    // Fallback skip if callerBoundary is null or not found: CaptureFrames + public wrapper.
    constexpr unsigned kFallbackSkip = 2u;

    const unsigned overhead = callerBoundary ? kInternalFrameMargin : kFallbackSkip;
    const unsigned desired  = CaptureBudget(framesToSkip, maxFrames, overhead);

    // Stack-allocated buffer bounded by kMaxCaptureDepth — avoids an extra heap allocation.
    std::array<void*, kMaxCaptureDepth> raw{};
    const int captured = ::backtrace(raw.data(), static_cast<int>(desired));

    if (captured <= 0)
        return {};

    const AddressSlice visible = SliceFromBoundary(
        raw.data(),
        static_cast<std::size_t>(captured),
        callerBoundary,
        framesToSkip,
        maxFrames,
        CaptureOffset(framesToSkip, kFallbackSkip));

    return ResolveAddresses(visible.data, visible.count);
#else
    (void)framesToSkip;
    (void)maxFrames;
    (void)callerBoundary;
    return {};
#endif
}

std::vector<StackFrame> ResolveAddresses(
    const void* const* addresses,
    std::size_t        count)
{
    if (!addresses || count == 0)
        return {};

    BacktraceState& bs = GetState();

    if (!bs.state)
        return FallbackResolve(addresses, count);

    std::vector<StackFrame> frames;
    frames.reserve(count); // may grow as inlined frames are expanded

    // Serialize: backtrace_pcinfo() is not reentrant with threaded=0.
    std::lock_guard<std::mutex> lock(bs.mutex);

    for (std::size_t i = 0; i < count; ++i)
    {
        const auto pc = reinterpret_cast<uintptr_t>(addresses[i]);
        ResolveOne(bs.state, pc, frames);
    }

    return frames;
}

} // namespace vigil::detail

#endif // !defined(_WIN32)
