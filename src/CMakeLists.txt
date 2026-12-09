# ==============================================================================
#  VIGIL - COMPONENT TARGET FILE (src)
# ==============================================================================
#  Description: Declares the core 'vigil' library target, populates source maps,
#               defines target properties, hooks up internal dependencies,
#               and establishes installation exports.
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
#  Source File Definitions & Path Mapping
# ------------------------------------------------------------------------------
set(VIGIL_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/include")
set(VIGIL_GENERATED_INCLUDE_DIR "${PROJECT_BINARY_DIR}/include")

set(VIGIL_SOURCES
  core/console.cpp

  logging/detail/logger_impl.cpp
  logging/logger.cpp
  logging/log_system.cpp
  logging/log_limiter.cpp

  detail/symbol_utils.cpp
  detail/debugger.cpp

  trace/stack_trace.cpp

  assert.cpp

  crash_guard.cpp
)

set(VIGIL_HEADERS
  "${VIGIL_INCLUDE_DIR}/vigil/vigil.h"

  "${VIGIL_INCLUDE_DIR}/vigil/core/smart_pointers.h"
  "${VIGIL_INCLUDE_DIR}/vigil/core/source_location.h"

  "${VIGIL_INCLUDE_DIR}/vigil/core/console.h"

  "${VIGIL_INCLUDE_DIR}/vigil/logging/logger.h"
  "${VIGIL_INCLUDE_DIR}/vigil/logging/log_system.h"
  "${VIGIL_INCLUDE_DIR}/vigil/logging/log_limiter.h"
  "${VIGIL_INCLUDE_DIR}/vigil/logging/scoped_logger.h"
  "${VIGIL_INCLUDE_DIR}/vigil/logging/log_level.h"
  "${VIGIL_INCLUDE_DIR}/vigil/logging/lifecycle_hooks.h"

  "${VIGIL_INCLUDE_DIR}/vigil/assert.h"

  "${VIGIL_INCLUDE_DIR}/vigil/crash_guard.h"
)

set(VIGIL_INTERNAL_HEADERS
  "${VIGIL_INCLUDE_DIR}/vigil/detail/compiler_attributes.h"
  "${VIGIL_INCLUDE_DIR}/vigil/detail/compiler_features.h"
  "${VIGIL_INCLUDE_DIR}/vigil/detail/debugger.h"
  "${VIGIL_INCLUDE_DIR}/vigil/detail/platform_detection.h"
  "${VIGIL_INCLUDE_DIR}/vigil/detail/preprocessor_utils.h"
  "${VIGIL_INCLUDE_DIR}/vigil/detail/symbol_export.h"
  "${VIGIL_INCLUDE_DIR}/vigil/detail/symbol_utils.h"
)

set(VIGIL_PRIVATE_HEADERS
  "${CMAKE_CURRENT_SOURCE_DIR}/trace/stack_trace.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/trace/detail/stack_trace_backend.h"
)

set(VIGIL_GENERATED_HEADERS
  "${VIGIL_GENERATED_INCLUDE_DIR}/vigil/version.h"
)

# ------------------------------------------------------------------------------
# IDE Support
# ------------------------------------------------------------------------------
source_group(
  TREE "${VIGIL_INCLUDE_DIR}"
  PREFIX "Header Files"
  FILES ${VIGIL_HEADERS}
)

source_group(
  TREE "${VIGIL_INCLUDE_DIR}"
  PREFIX "Header Files/detail"
  FILES ${VIGIL_INTERNAL_HEADERS}
)


source_group(
  TREE "${CMAKE_CURRENT_SOURCE_DIR}"
  PREFIX "Header Files/private"
  FILES ${VIGIL_PRIVATE_HEADERS}
)

source_group(
  TREE "${VIGIL_GENERATED_INCLUDE_DIR}"
  PREFIX "Header Files/generated"
  FILES ${VIGIL_GENERATED_HEADERS}
)

# ------------------------------------------------------------------------------
#  Target Initialization & Source Assignments
# ------------------------------------------------------------------------------
if(VIGIL_BUILD_SHARED)
  add_library(vigil SHARED)
else()
  add_library(vigil STATIC)
endif()

# This automates header installation and removes manual file copying commands.
target_sources(vigil
  PRIVATE
    ${VIGIL_SOURCES}

  PUBLIC
    FILE_SET HEADERS
    BASE_DIRS
      "${VIGIL_INCLUDE_DIR}"
      "${VIGIL_GENERATED_INCLUDE_DIR}"
    FILES
      ${VIGIL_HEADERS}
      ${VIGIL_GENERATED_HEADERS}

  PRIVATE
    FILE_SET internal_headers
    TYPE HEADERS
    BASE_DIRS
      "${VIGIL_INCLUDE_DIR}"
      "${CMAKE_CURRENT_SOURCE_DIR}"
    FILES
      ${VIGIL_INTERNAL_HEADERS}
      ${VIGIL_PRIVATE_HEADERS}
)

add_library(vigil::vigil ALIAS vigil)

# ------------------------------------------------------------------------------
#  Header Include Directories Resolution
# ------------------------------------------------------------------------------
target_include_directories(vigil
  PUBLIC
    $<BUILD_INTERFACE:${VIGIL_INCLUDE_DIR}>
    $<BUILD_INTERFACE:${VIGIL_GENERATED_INCLUDE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

# ------------------------------------------------------------------------------
#  Target Language Capabilities & Properties
# ------------------------------------------------------------------------------
target_compile_features(vigil PUBLIC cxx_std_17)

set_target_properties(vigil PROPERTIES
  FOLDER                    "Vigil"
  CXX_EXTENSIONS            OFF

  # Output binary naming
  OUTPUT_NAME               "vigil"
  DEBUG_POSTFIX             "d"
)

# Visibility settings (GCC/Clang only)
if(NOT MSVC)
  set_target_properties(vigil PROPERTIES
    CXX_VISIBILITY_PRESET     hidden
    VISIBILITY_INLINES_HIDDEN ON
    )
endif()

# ------------------------------------------------------------------------------
#  Preprocessor Compile Definitions
# ------------------------------------------------------------------------------
target_compile_definitions(vigil
  PRIVATE
    # Windows-specific export symbol toggle when generating a shared .dll
    $<$<BOOL:${VIGIL_BUILD_SHARED}>:VIGIL_EXPORT_SYMBOLS>

    $<$<CONFIG:Debug>:VIGIL_BUILD_DEBUG=1>
    $<$<NOT:$<CONFIG:Debug>>:VIGIL_BUILD_RELEASE=1>

  PUBLIC
    # Tells consumers whether they are building against or consuming shared binary code
    $<$<BOOL:${VIGIL_BUILD_SHARED}>:VIGIL_SHARED_LIBRARY>
)

# ------------------------------------------------------------------------------
#  Enable Optional Features
# ------------------------------------------------------------------------------
if(VIGIL_ENABLE_STACK_TRACE)
  target_compile_definitions(vigil PUBLIC VIGIL_ENABLE_STACK_TRACE)

  if(WIN32)
    target_sources(vigil PRIVATE trace/detail/stack_trace_win32.cpp)
    target_link_libraries(vigil PRIVATE dbghelp)
  else()
    include(libbacktrace)

    target_sources(vigil PRIVATE trace/detail/stack_trace_posix.cpp)
    target_link_libraries(vigil PRIVATE vigil::libbacktrace)
  endif()
endif()

target_compile_definitions(vigil
  PUBLIC
    $<$<BOOL:${VIGIL_ENABLE_SCOPED_LOG_ENABLED}>:VIGIL_ENABLE_SCOPED_LOG>
    $<$<BOOL:${VIGIL_ENABLE_ASSERTS_ENABLED}>:VIGIL_ENABLE_ASSERTS>
)

# ------------------------------------------------------------------------------
#  Emscripten / WebAssembly Requirements
# ------------------------------------------------------------------------------
if(EMSCRIPTEN)
  # Vigil throws/catches exceptions and its async logging uses std::thread, but
  # Emscripten disables both by default. PUBLIC so consumers inherit the flags.
  target_compile_options(vigil PUBLIC -pthread -fexceptions)
  target_link_options(vigil PUBLIC -pthread -fexceptions)
endif()

# ------------------------------------------------------------------------------
#  Dependency Linking Setup
# ------------------------------------------------------------------------------
find_package(Threads REQUIRED)

target_link_libraries(vigil
  PUBLIC
    fmt::fmt
  PRIVATE
    spdlog::spdlog
    Threads::Threads
)

# ------------------------------------------------------------------------------
#  Compiler Flags, Diagnostics, and Warnings
# ------------------------------------------------------------------------------
vigil_configure_compiler(vigil)
vigil_configure_warnings(vigil)
vigil_enable_clang_tidy(vigil)
vigil_enable_coverage(vigil)
vigil_strip_dead_code(vigil)

# Consumers on MSVC must use the conformant preprocessor to expand
# Vigil's variadic macros correctly (__VA_OPT__ support).
target_compile_options(vigil INTERFACE
  $<$<CXX_COMPILER_ID:MSVC>:/Zc:preprocessor>
)

# ------------------------------------------------------------------------------
#  Package System Installation Architecture
# ------------------------------------------------------------------------------
if(VIGIL_INSTALL)
  message(STATUS "Configuring installation for Vigil.")

  # ----------------------------------------------------------------------------
  # Installation Paths & Variables
  # ----------------------------------------------------------------------------

  # Include standard helpers for package configuration file generation
  include(CMakePackageConfigHelpers)

  set(export_dest_dir       "${CMAKE_INSTALL_LIBDIR}/cmake/Vigil")
  set(project_config_in     "${PROJECT_SOURCE_DIR}/cmake/templates/VigilConfig.cmake.in")
  set(project_config_out    "${PROJECT_BINARY_DIR}/VigilConfig.cmake")
  set(version_config_file   "${PROJECT_BINARY_DIR}/VigilConfigVersion.cmake")
  set(export_name           "vigil-targets")
  set(pkgconfig_install_dir "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
  set(pkg_config_file       "${PROJECT_BINARY_DIR}/${PROJECT_NAME}.pc")

  # Always TRUE/FALSE so the @VIGIL_BUILT_FOR_EMSCRIPTEN@ substitution in
  # VigilConfig.cmake.in is never empty (EMSCRIPTEN is undefined on native builds).
  if(EMSCRIPTEN)
    set(VIGIL_BUILT_FOR_EMSCRIPTEN TRUE)
  else()
    set(VIGIL_BUILT_FOR_EMSCRIPTEN FALSE)
  endif()

  # ----------------------------------------------------------------------------
  # Target & Header Installation:
  # Register targets and associated file sets for system installation
  # ----------------------------------------------------------------------------
  install(TARGETS vigil
    EXPORT ${export_name}
    FILE_SET HEADERS DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    ARCHIVE          DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    LIBRARY          DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME          DESTINATION "${CMAKE_INSTALL_BINDIR}"
  )

  if(TARGET spdlog)
    install(TARGETS spdlog
      EXPORT ${export_name}
      ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
      LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
      RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
  endif()

  if(VIGIL_ENABLE_STACK_TRACE AND NOT WIN32)
    install(
      FILES "${LIBBACKTRACE_LIBRARY}"
      DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    )
  endif()

  # Install detail headers for transitive includes without exposing them
  # as part of the target's public CMake file set.
  install(FILES
    ${VIGIL_INTERNAL_HEADERS}
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/vigil/detail"
  )

  # ----------------------------------------------------------------------------
  # Documentation & License Installation
  # ----------------------------------------------------------------------------
  install(FILES
    "${PROJECT_SOURCE_DIR}/README.md"
    "${PROJECT_SOURCE_DIR}/LICENSE"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/doc/${PROJECT_NAME}"
  )
  install(DIRECTORY "${PROJECT_SOURCE_DIR}/docs"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/doc/${PROJECT_NAME}"
    PATTERN "vigil-icon.*" EXCLUDE
    PATTERN "vigil-social-banner.*" EXCLUDE
  )

  # ----------------------------------------------------------------------------
  # Pkg-Config File Generation & Installation
  # ----------------------------------------------------------------------------
  if(IS_ABSOLUTE "${CMAKE_INSTALL_INCLUDEDIR}")
    set(pkgconfig_includedir  "${CMAKE_INSTALL_INCLUDEDIR}")
  else()
    set(pkgconfig_includedir  "\${prefix}/${CMAKE_INSTALL_INCLUDEDIR}")
  endif()

  if(IS_ABSOLUTE "${CMAKE_INSTALL_LIBDIR}")
    set(pkgconfig_libdir "${CMAKE_INSTALL_LIBDIR}")
  else()
    set(pkgconfig_libdir "\${exec_prefix}/${CMAKE_INSTALL_LIBDIR}")
  endif()

  # Configure and install the pkg-config file.
  configure_file(
    "${PROJECT_SOURCE_DIR}/cmake/templates/${PROJECT_NAME}.pc.in"
    "${pkg_config_file}"
    @ONLY
  )
  install(FILES "${pkg_config_file}" DESTINATION "${pkgconfig_install_dir}")

  # ----------------------------------------------------------------------------
  # CMake Package Configuration Generation
  # ----------------------------------------------------------------------------
  write_basic_package_version_file(
    "${version_config_file}"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
  )

  configure_package_config_file(
    "${project_config_in}"
    "${project_config_out}"
    INSTALL_DESTINATION "${export_dest_dir}"
  )

  # ----------------------------------------------------------------------------
  # Export Targets & Configuration Files Installation
  # ----------------------------------------------------------------------------
  install(
    EXPORT      ${export_name}
    FILE        ${export_name}.cmake
    NAMESPACE   vigil::
    DESTINATION "${export_dest_dir}"
  )

  install(FILES
    "${project_config_out}"
    "${version_config_file}"
    DESTINATION "${export_dest_dir}"
  )
endif()
