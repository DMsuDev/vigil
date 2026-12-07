# ==============================================================================
#  VIGIL - ROOT CMAKE CONFIGURATION
# ==============================================================================
#  Description: Main project orchestrator. Manages configuration options,
#               global build settings, internal dependencies, and subdirectories.
#   _    __ __ _____ ___ __
#  | |  / /  _/ ____/  _/ /
#  | | / // // / __ / // /     Logging and Diagnostics for C++
#  | |/ // // /_/ // // /___   https://github.com/DMsuDev/vigil
#  |___/___/\____/___/_____/
#
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

cmake_minimum_required(VERSION 3.28)

# ------------------------------------------------------------------------------
#  Modules & Helpers
# ------------------------------------------------------------------------------
set(VIGIL_BASE_FOLDER "${CMAKE_CURRENT_SOURCE_DIR}")
list(APPEND CMAKE_MODULE_PATH
  "${VIGIL_BASE_FOLDER}/cmake"
  "${VIGIL_BASE_FOLDER}/cmake/vendor"
)

include("${VIGIL_BASE_FOLDER}/cmake/helpers/build_helpers.cmake")

# ------------------------------------------------------------------------------
#  Version
# ------------------------------------------------------------------------------
vigil_load_version(VIGIL_VERSION VIGIL_PLAIN_VERSION)

# ------------------------------------------------------------------------------
#  Project Configuration
# ------------------------------------------------------------------------------
project(Vigil
  LANGUAGES   C CXX
  VERSION     ${VIGIL_PLAIN_VERSION}
  DESCRIPTION "Cross-platform diagnostics library for C++."
)
message(STATUS "${PROJECT_NAME} version: ${VIGIL_VERSION}")

# Standard install directory names (bin/, lib/, include/, ...).
include(GNUInstallDirs)

# Enable compile commands for clangd / clang-tidy.
if(PROJECT_IS_TOP_LEVEL AND NOT DEFINED CMAKE_EXPORT_COMPILE_COMMANDS)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
endif()

vigil_configure_cmake()

# ------------------------------------------------------------------------------
#  Options
# ------------------------------------------------------------------------------
include(CMakeDependentOption)

# --- Build & Packaging ---
option(VIGIL_BUILD_SHARED          "Build Vigil as a shared library."                                  ${BUILD_SHARED_LIBS})
option(VIGIL_INSTALL               "Generate the install target."                                      OFF)
option(VIGIL_USE_SYSTEM_FMT        "Use system-installed fmt library."                                 ${VIGIL_INSTALL})

# --- Features & Diagnostics ---
cmake_dependent_option(VIGIL_ENABLE_STACK_TRACE "Enable cross-platform call stack capture and symbolication." ON "NOT EMSCRIPTEN" OFF)
vigil_option_debug_default(VIGIL_ENABLE_ASSERTS    "Enable runtime assertions."                        OFF ON)
vigil_option_debug_default(VIGIL_ENABLE_SCOPED_LOG "Instrument scopes with entry/exit trace logging."  OFF ON)

# --- Tests & Examples ---
option(VIGIL_BUILD_TESTS           "Build Vigil's unit-test suite."                                    ${PROJECT_IS_TOP_LEVEL})
option(VIGIL_BUILD_EXAMPLES        "Build Vigil's example programs."                                   ${PROJECT_IS_TOP_LEVEL})
option(VIGIL_CRASH_TESTS           "Enable Vigil crash integration tests."                             OFF)
option(VIGIL_CONSUMER_TESTS        "Enable CMake consumer integration tests."                          OFF)
option(VIGIL_INSTALL_TESTS_CLEANUP "Delete generated consumer project dirs after install tests run."   ${PROJECT_IS_TOP_LEVEL})

# --- Tooling & Quality ---
option(VIGIL_BUILD_WARNINGS        "Enable strict compiler warning suites."                            ${PROJECT_IS_TOP_LEVEL})
option(VIGIL_WARNINGS_AS_ERRORS    "Treat compiler warnings as hard errors."                           OFF)
option(VIGIL_ENABLE_COVERAGE       "Enable code coverage instrumentation."                             OFF)
option(VIGIL_ENABLE_CLANG_TIDY     "Run clang-tidy during C++ compilation."                            OFF)
option(VIGIL_ENABLE_ASAN           "Enable AddressSanitizer and UndefinedBehaviorSanitizer."           OFF)
option(VIGIL_ENABLE_TSAN           "Enable ThreadSanitizer."                                           OFF)

# ------------------------------------------------------------------------------
#  Option Validation & Derived Settings
# ------------------------------------------------------------------------------

message(STATUS "Vigil: Using system-installed fmt library: ${VIGIL_USE_SYSTEM_FMT}")

if (DEFINED CMAKE_TOOLCHAIN_FILE)
  message(STATUS "Using toolchain file: \"${CMAKE_TOOLCHAIN_FILE}\"")
endif()

if(EMSCRIPTEN AND VIGIL_BUILD_SHARED)
  message(FATAL_ERROR
    "[Vigil] Emscripten builds use static libraries. "
    "Set VIGIL_BUILD_SHARED=OFF; native platforms remain unchanged.")
endif()

if(EMSCRIPTEN AND VIGIL_CRASH_TESTS)
  message(WARNING "[Vigil] VIGIL_CRASH_TESTS requires native OS signals/processes and is skipped on Emscripten.")
  set(VIGIL_CRASH_TESTS OFF)
endif()

if(VIGIL_INSTALL AND NOT VIGIL_USE_SYSTEM_FMT)
  message(FATAL_ERROR
    "[Vigil] VIGIL_INSTALL=ON requires VIGIL_USE_SYSTEM_FMT=ON because "
    "fmt appears in Vigil's public headers.\n"
    "Set -DVIGIL_USE_SYSTEM_FMT=ON or disable installation with "
    "-DVIGIL_INSTALL=OFF.")
endif()

if(VIGIL_WARNINGS_AS_ERRORS AND NOT VIGIL_BUILD_WARNINGS)
  message(WARNING
    "[Vigil] VIGIL_WARNINGS_AS_ERRORS=ON has no effect while "
    "VIGIL_BUILD_WARNINGS=OFF. Set both to ON or disable WARNINGS_AS_ERRORS.")
endif()

if(VIGIL_INSTALL_TESTS_CLEANUP AND NOT VIGIL_BUILD_TESTS)
  message(WARNING "[Vigil] VIGIL_INSTALL_TESTS_CLEANUP=ON requires VIGIL_BUILD_TESTS=ON.")
endif()

if(VIGIL_ENABLE_COVERAGE AND NOT VIGIL_BUILD_TESTS)
  message(FATAL_ERROR "[Vigil] VIGIL_ENABLE_COVERAGE requires VIGIL_BUILD_TESTS=ON.")
endif()

# ------------------------------------------------------------------------------
#  Global Settings
# ------------------------------------------------------------------------------
if(PROJECT_IS_TOP_LEVEL)
  set_property(GLOBAL PROPERTY USE_FOLDERS ON)
endif()

vigil_configure_rpath()

# ------------------------------------------------------------------------------
#  Output Layout  (top-level only)
# ------------------------------------------------------------------------------
if(PROJECT_IS_TOP_LEVEL)
  # Isolate artifact generation inside the local binary footprint
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}")
  set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}")
  set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}")
endif()

# ------------------------------------------------------------------------------
#  Generated Configuration / Versioning Headers
# ------------------------------------------------------------------------------
configure_file(
  "${VIGIL_BASE_FOLDER}/include/vigil/version.h.in"
  "${PROJECT_BINARY_DIR}/include/vigil/version.h"
  @ONLY
)

# ------------------------------------------------------------------------------
#  Emscripten Runtime Flags
# ------------------------------------------------------------------------------
if(EMSCRIPTEN)
  # Every object linked into the final binary (Vigil, fmt, spdlog, tests) must
  # be built with the same -pthread/-fexceptions settings.
  add_compile_options(-pthread -fexceptions)
  add_link_options(-pthread -fexceptions)
endif()

# ------------------------------------------------------------------------------
#  Third-Party / Vendor Dependencies
# ------------------------------------------------------------------------------
add_subdirectory(vendor)

# ------------------------------------------------------------------------------
#  Static Analysis
# ------------------------------------------------------------------------------
if(VIGIL_ENABLE_CLANG_TIDY)
  if(NOT CMAKE_GENERATOR MATCHES "Ninja|Makefiles")
    message(FATAL_ERROR
      "[Vigil] VIGIL_ENABLE_CLANG_TIDY requires a Ninja or Makefile generator.")
  endif()

  find_program(VIGIL_CLANG_TIDY_EXECUTABLE NAMES clang-tidy REQUIRED)
  set(CMAKE_CXX_CLANG_TIDY "${VIGIL_CLANG_TIDY_EXECUTABLE}")
  if(MSVC)
    # clang-tidy does not reliably infer MSVC's exception mode from /EHsc.
    list(APPEND CMAKE_CXX_CLANG_TIDY "--extra-arg=/EHsc")
  endif()
  message(STATUS "Vigil: clang-tidy enabled: ${VIGIL_CLANG_TIDY_EXECUTABLE}")
endif()

# ------------------------------------------------------------------------------
#  Library Sources Processing
# ------------------------------------------------------------------------------
add_subdirectory(src)

if(VIGIL_BUILD_EXAMPLES)
  message(STATUS "Vigil: Example targets are enabled.")
  add_subdirectory(examples)
endif()

if(VIGIL_BUILD_TESTS OR VIGIL_CONSUMER_TESTS OR VIGIL_CRASH_TESTS)
  message(STATUS "Vigil: Test suite execution is enabled.")
  enable_testing()
  add_subdirectory(tests)
endif()
