# ==============================================================================
#  VIGIL - DEPENDENCIES CONFIGURATION
# ==============================================================================
#  Description: Resolves and configures third-party dependencies used by Vigil.
#
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

# ------------------------------------------------------------------------------
#  Path Definitions for Dependencies
# ------------------------------------------------------------------------------
set(FMT_DIR    "${CMAKE_CURRENT_SOURCE_DIR}/fmt")
set(SPDLOG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/spdlog")

# ------------------------------------------------------------------------------
#  Dependency Resolution
# ------------------------------------------------------------------------------

# Directory-scoped settings: they apply to the dependencies added below and
# disappear when this directory ends, so they never reach the parent project
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)       # option() honors normal variables
set(BUILD_SHARED_LIBS OFF)                  # Dependencies are always static, even if the parent sets BUILD_SHARED_LIBS=ON
set(CMAKE_POSITION_INDEPENDENT_CODE ON)     # Static dependencies must be PIC to link into a shared Vigil

set(PKG_CONFIG_REQUIRES "")

# fmt --------------------------------------------------------------------------
if(VIGIL_USE_SYSTEM_FMT)
  if(NOT TARGET fmt::fmt)
    find_package(fmt CONFIG REQUIRED GLOBAL)
  endif()
  list(APPEND PKG_CONFIG_REQUIRES fmt)
elseif(NOT TARGET fmt::fmt)
  add_subdirectory("${FMT_DIR}" SYSTEM EXCLUDE_FROM_ALL)
  vigil_disable_third_party_warnings(fmt)
endif()

# spdlog -----------------------------------------------------------------------
if(NOT TARGET spdlog::spdlog)
  # Use the project's fmt library instead of spdlog's bundled copy.
  set(SPDLOG_FMT_EXTERNAL ON)

  # Always build spdlog as a static library to keep it an internal dependency.
  set(SPDLOG_BUILD_SHARED OFF)

  set(SPDLOG_BUILD_PIC ON)

  add_subdirectory("${SPDLOG_DIR}" SYSTEM EXCLUDE_FROM_ALL)
  vigil_disable_third_party_warnings(spdlog)
endif()

# Join the list of dependencies into a single string for pkg-config generation.
# PARENT_SCOPE: the .pc file is generated outside this directory.
list(JOIN PKG_CONFIG_REQUIRES " " PKG_CONFIG_REQUIRES)
set(PKG_CONFIG_REQUIRES "${PKG_CONFIG_REQUIRES}" PARENT_SCOPE)
