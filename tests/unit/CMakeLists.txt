# ==============================================================================
#  UNIT TEST SUITE
# ==============================================================================
#  Description: Builds Vigil's fast GoogleTest-based unit tests. Always
#               available whenever VIGIL_BUILD_TESTS is enabled.
#   _    __ __ _____ ___ __
#  | |  / /  _/ ____/  _/ /
#  | | / // // / __ / // /     Logging and Diagnostics for C++
#  | |/ // // /_/ // // /___   https://github.com/DMsuDev/vigil
#  |___/___/\____/___/_____/
#
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

# ------------------------------------------------------------------------------
#  Emscripten Test Runtime Flags
# ------------------------------------------------------------------------------
if(EMSCRIPTEN)
  add_compile_options(-pthread -fexceptions)
  add_link_options(-pthread -fexceptions)
endif()

# ------------------------------------------------------------------------------
#  Dependency: GoogleTest
# ------------------------------------------------------------------------------
if(NOT TARGET GTest::gtest)
  include(FetchContent)

  # Match MSVC runtime settings to avoid mismatches on Windows
  set(gtest_force_shared_crt ON  CACHE BOOL "Use shared CRT for gtest" FORCE)

  # Disable building the gmock framework to reduce build footprint.
  set(BUILD_GMOCK OFF CACHE BOOL "Disable gmock framework" FORCE)

  # Disable installation rules for GoogleTest to avoid polluting system paths.
  set(INSTALL_GTEST OFF CACHE BOOL "Disable gtest installation rules" FORCE)

  FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.17.0
    GIT_SHALLOW    TRUE
    SYSTEM
  )
  FetchContent_MakeAvailable(googletest)
endif()

# Load the native GoogleTest discovery modules
include(GoogleTest)

# ------------------------------------------------------------------------------
#  Source File Maps
# ------------------------------------------------------------------------------
file(GLOB_RECURSE VIGIL_GTEST_SOURCES
  CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)

if(NOT VIGIL_GTEST_SOURCES)
  message(WARNING "[Vigil] No Vigil unit test sources were found.")
  return()
endif()

# ------------------------------------------------------------------------------
#  Test Binary Target Initialization
# ------------------------------------------------------------------------------
add_executable(vigil_tests ${VIGIL_GTEST_SOURCES})

target_link_libraries(vigil_tests
  PRIVATE
    vigil::vigil
    GTest::gtest
    GTest::gtest_main
)

target_include_directories(vigil_tests
  PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

# ------------------------------------------------------------------------------
#  Target Policies & System Adjustments
# ------------------------------------------------------------------------------
vigil_configure_compiler(vigil_tests)
vigil_configure_warnings(vigil_tests)
vigil_enable_coverage(vigil_tests)
vigil_strip_dead_code(vigil_tests)

if(EMSCRIPTEN)
  target_link_options(vigil_tests PRIVATE
    "-sPTHREAD_POOL_SIZE=4"
    "-sEXIT_RUNTIME=1"
  )
endif()

# Ensures that if Vigil or its vendor components are shared DLL assets on Windows,
# they are copied next to the test binary to allow running via CTest seamlessly.
vigil_copy_runtime_dependencies(vigil_tests)

set_target_properties(vigil_tests PROPERTIES
  FOLDER "Vigil/Tests"
)

# ------------------------------------------------------------------------------
#  Automated Test Discovery Registry
# ------------------------------------------------------------------------------
gtest_discover_tests(vigil_tests
  PROPERTIES
    LABELS "vigil;unit"
  DISCOVERY_TIMEOUT 30
  DISCOVERY_MODE PRE_TEST
)
