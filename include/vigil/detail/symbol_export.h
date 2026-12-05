// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#pragma once

#include "vigil/detail/platform_detection.h"

/**
 * @file symbol_export.h
 * @brief Symbol visibility macro (`VIGIL_API`) for shared library builds.
 *
 * Driven by CMake via `VIGIL_SHARED_LIBRARY` and `VIGIL_EXPORT_SYMBOLS`.
 * Expands to empty when building or consuming Vigil as a static library.
 */

// ============================================================================
// Symbol Export
// ============================================================================

/// @def VIGIL_API
/// @brief Marks a public symbol for export/import in shared builds; no-op in static builds.
#if defined(VIGIL_SHARED_LIBRARY)

    // ---- Windows / Cygwin ------------------------------------------------
    #if defined(VIGIL_PLATFORM_WINDOWS)
        #if defined(VIGIL_EXPORT_SYMBOLS)
            // Export public symbols while building the DLL.
            #define VIGIL_API __declspec(dllexport)
        #else
            // Import public symbols when consuming the DLL.
            #define VIGIL_API __declspec(dllimport)
        #endif

    // ---- GCC/Clang visible platforms (Linux, macOS, Emscripten, etc.) ----
    #elif defined(VIGIL_COMPILER_GCC) || defined(VIGIL_COMPILER_CLANG)
        #define VIGIL_API __attribute__((visibility("default")))

    // ---- Unknown platform ------------------------------------------------
    #else
        #error "[Vigil] Unsupported platform for shared library symbol visibility."
    #endif
#else
    // No import/export attributes are required for static libraries.
    #define VIGIL_API
#endif
