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

#pragma once

#include "vigil/detail/compiler_attributes.h"

#include <cstddef>
#include <cstdio>
#include <limits>
#include <new>

namespace vigil::crash_triggers {

// An uncaught std::bad_alloc, reported through std::terminate.
[[noreturn]] inline void TriggerBadAlloc()
{
    throw std::bad_alloc{};
}

// A failed operator new that nothing catches. Requires HandleAllocationFailure.
[[noreturn]] inline void TriggerOperatorNewFailure()
{
    volatile std::size_t size = std::numeric_limits<std::size_t>::max();
    void* allocation = ::operator new(size);
    (void)allocation;
    VIGIL_UNREACHABLE();
}

// A failed operator new, caught: without HandleAllocationFailure it must stay recoverable.
inline void RecoverFromBadAlloc()
{
    try
    {
        volatile std::size_t size = std::numeric_limits<std::size_t>::max();
        void* allocation = ::operator new(size);
        ::operator delete(allocation);
    }
    catch (const std::bad_alloc&)
    {
        std::fputs("bad_alloc-recovered\n", stderr);
    }
}

} // namespace vigil::crash_triggers
