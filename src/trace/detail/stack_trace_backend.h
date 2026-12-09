// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#pragma once

// The matching .cpp is selected at build time by CMake based on platform.

#include "trace/stack_trace.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace vigil::detail {

//==============================================================================
// Capture configuration
//==============================================================================

/// Hard upper bound on stack depth to prevent unbounded stack/heap usage.
inline constexpr unsigned kMaxCaptureDepth = 128u;

/// Extra frames captured above the caller boundary to absorb internal runtime,
/// wrapper, and sanitizer (ASan/TSan) frames before the boundary is located.
inline constexpr unsigned kInternalFrameMargin = 16u;

/// Adds a skip and overhead while clamping to the stack capture ceiling.
[[nodiscard]] inline unsigned CaptureOffset(
    unsigned framesToSkip,
    unsigned overhead) noexcept
{
    if (overhead >= kMaxCaptureDepth ||
        framesToSkip >= kMaxCaptureDepth - overhead)
    {
        return kMaxCaptureDepth;
    }

    return framesToSkip + overhead;
}

/// Computes a bounded stack capture budget without unsigned arithmetic overflow.
[[nodiscard]] inline unsigned CaptureBudget(
    unsigned framesToSkip,
    unsigned maxFrames,
    unsigned overhead) noexcept
{
    if (maxFrames == 0)
        return 0;

    const unsigned afterSkip = CaptureOffset(framesToSkip, overhead);
    if (maxFrames >= kMaxCaptureDepth - afterSkip)
        return kMaxCaptureDepth;

    return afterSkip + maxFrames;
}

//==============================================================================
// Boundary slicing helper (C++17 span-free view)
//==============================================================================

/// Lightweight non-owning view over a contiguous array of raw return addresses.
struct AddressSlice
{
    const void* const* data  = nullptr;
    std::size_t        count = 0;
};

/**
 * @brief Locates @p callerBoundary in @p rawFrames and returns the sub-range
 *        starting @p framesToSkip frames above it.
 *
 * Falls back to skipping @p fallbackSkip frames from the top if the boundary
 * address cannot be matched (e.g., due to aggressive linker optimizations).
 */
[[nodiscard]] inline AddressSlice SliceFromBoundary(
    const void* const* rawFrames,
    std::size_t        rawCount,
    const void*        callerBoundary,
    unsigned           framesToSkip,
    unsigned           maxFrames,
    unsigned           fallbackSkip) noexcept
{
    if (!rawFrames || rawCount == 0 || maxFrames == 0)
        return {};

    std::size_t start = fallbackSkip;

    if (callerBoundary != nullptr)
    {
        const auto* begin = rawFrames;
        const auto* end   = rawFrames + rawCount;
        const auto* it    = std::find(begin, end, callerBoundary);

        if (it != end)
        {
            const auto boundaryIndex = static_cast<std::size_t>(it - begin);
            if (framesToSkip >= rawCount - boundaryIndex)
                return {};

            start = boundaryIndex + static_cast<std::size_t>(framesToSkip);
        }
    }

    if (start >= rawCount)
        return {};

    const std::size_t count = std::min<std::size_t>(rawCount - start, maxFrames);
    return AddressSlice{rawFrames + start, count};
}

//==============================================================================
// Platform backend interface
//==============================================================================

/**
 * @brief Captures the current call stack using the platform-native backend.
 *
 * - Windows: CaptureStackBackTrace() + DbgHelp (PDB + inline frames)
 * - Linux:   backtrace() + libbacktrace (DWARF + inline frames)
 * - macOS:   backtrace() + libbacktrace (DWARF + inline frames)
 *
 * @param framesToSkip   Frames to omit above @p callerBoundary.
 * @param maxFrames      Maximum frames to capture, capped to @c kMaxCaptureDepth.
 * @param callerBoundary Return address of the public API caller, used to strip
 *                       internal library frames reliably across optimization levels.
 */
[[nodiscard]] std::vector<StackFrame> CaptureFrames(
    unsigned    framesToSkip,
    unsigned    maxFrames,
    const void* callerBoundary = nullptr);

/**
 * @brief Resolves an array of raw instruction pointers into StackFrames.
 *
 * Not async-signal-safe. Designed for the watchdog thread pattern where a
 * signal handler captures raw PCs and posts them for resolution here.
 *
 * Inlined frames are emitted before their physical parent frame.
 *
 * @param addresses Raw instruction pointers to resolve.
 * @param count     Number of entries in @p addresses.
 */
[[nodiscard]] std::vector<StackFrame> ResolveAddresses(
    const void* const* addresses,
    std::size_t        count);

} // namespace vigil::detail
