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

#include "vigil/detail/platform_detection.h"

#include <cstddef>
#include <limits>
#include <new>

namespace vigil::crash_triggers {

[[noreturn]] inline void TriggerBadAlloc()
{
#if defined(VIGIL_PLATFORM_WINDOWS)
    volatile std::size_t size = std::numeric_limits<std::size_t>::max();
    void* allocation = ::operator new(size);
    (void)allocation;
    VIGIL_UNREACHABLE();
#else
    throw std::bad_alloc{};
#endif
}

} // namespace vigil::crash_triggers
