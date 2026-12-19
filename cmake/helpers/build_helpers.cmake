# ==============================================================================
#  VIGIL - CMAKE BUILD HELPERS
# ==============================================================================
#  Description: CMake functions for version loading, configuration options,
#               compiler settings, warnings, and per-target optimizations.
#
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

include_guard()

# ------------------------------------------------------------------------------
# Internal: resolve the correct scope keyword for a given target.
# INTERFACE targets only accept INTERFACE; all others use PRIVATE.
# ------------------------------------------------------------------------------

function(_vigil_target_scope target out_scope)
  get_target_property(_type "${target}" TYPE)
  if(_type STREQUAL "INTERFACE_LIBRARY")
    set(${out_scope} INTERFACE PARENT_SCOPE)
  else()
    set(${out_scope} PRIVATE PARENT_SCOPE)
  endif()
endfunction()

# ------------------------------------------------------------------------------
# vigil_load_version(<out_version> <out_plain_version>)
#
# Reads VERSION from the current source directory. Returns the full X.Y.Z or
# X.Y.Z-WIP version and the suffix-free version for project(). Sets
# VIGIL_IS_PRERELEASE in the caller's scope when the version has a WIP suffix.
# ------------------------------------------------------------------------------

function(vigil_load_version version plain_version)
  set(_file "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")

  if(NOT EXISTS "${_file}")
    message(FATAL_ERROR "VERSION file not found: ${_file}")
  endif()

  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_file}")

  file(READ "${_file}" _raw)
  string(STRIP "${_raw}" _raw)

  # Validate the version format before stripping the prerelease suffix.
  if(NOT _raw MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)(-WIP)?$")
    message(FATAL_ERROR
      "[Vigil] Invalid version '${_raw}' in ${_file}. "
      "Expected format 'X.Y.Z' or 'X.Y.Z-WIP'."
    )
  endif()

  string(REGEX REPLACE "-WIP$" "" _plain "${_raw}")
  string(REGEX MATCH   "-WIP$" _suffix "${_raw}")

  set(${version}       "${_raw}"   PARENT_SCOPE)
  set(${plain_version} "${_plain}" PARENT_SCOPE)

  if(_suffix)
    set(VIGIL_IS_PRERELEASE TRUE PARENT_SCOPE)
  else()
    set(VIGIL_IS_PRERELEASE FALSE PARENT_SCOPE)
  endif()
endfunction()

# ------------------------------------------------------------------------------
# vigil_option_debug_default(<name> <docstring> <default> <debug_default>)
#
# Declares a feature switch whose cache value is AUTO (default), ON or OFF.
#   - ON / OFF: explicit user choice, applied to every configuration.
#   - AUTO:     resolved per configuration at generate time: <debug_default>
#               for Debug and RelWithDebInfo, <default> otherwise.
#
# Sets <name>_ENABLED in the caller's scope to a generator expression that
# evaluates to ON or OFF, so it works with multi-config generators. Use it as:
#   $<$<BOOL:${<name>_ENABLED}>:DEFINE>
# ------------------------------------------------------------------------------

function(vigil_option_debug_default name docstring default debug_default)
  if(NOT DEFINED CACHE{${name}})
    set(${name} AUTO CACHE STRING "${docstring} (AUTO: per configuration)")
  endif()
  set_property(CACHE ${name} PROPERTY STRINGS AUTO ON OFF)

  string(TOUPPER "${${name}}" _value)
  if(NOT _value MATCHES "^(AUTO|ON|OFF|TRUE|FALSE|YES|NO|Y|N|1|0)$")
    message(FATAL_ERROR "[Vigil] ${name}='${${name}}' is invalid. Use AUTO, ON or OFF.")
  endif()

  if(_value STREQUAL "AUTO")
    set(_match "$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>")
    set(_expr "$<IF:${_match},${debug_default},${default}>")
  elseif(${name})
    set(_expr ON)
  else()
    set(_expr OFF)
  endif()

  set(${name}_ENABLED "${_expr}" PARENT_SCOPE)
endfunction()

# ------------------------------------------------------------------------------
# vigil_configure_cmake()
#
# Applies the defaults build settings for a standalone build without altering
# the parent's configuration.
#
# Call after project() and before declaring options.
# ------------------------------------------------------------------------------

function(vigil_configure_cmake)
  if(NOT PROJECT_IS_TOP_LEVEL)
    return()
  endif()

  if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build configuration." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "RelWithDebInfo" "MinSizeRel")
  endif()
endfunction()

# ------------------------------------------------------------------------------
# vigil_configure_rpath()
#
# Configures RPATH for shared builds so libraries can find their dependencies
# alongside themselves, without relying on external environment variables.
# Settings are scoped to Vigil and do not affect parent projects.
#
# Call after option() declarations and before defining any targets.
# ------------------------------------------------------------------------------

function(vigil_configure_rpath)
  if(NOT VIGIL_BUILD_SHARED)
    return()
  endif()

  if(APPLE)
    set(CMAKE_INSTALL_RPATH "@loader_path" PARENT_SCOPE)
    set(CMAKE_BUILD_RPATH   "@loader_path" PARENT_SCOPE)
  elseif(UNIX)
    set(CMAKE_INSTALL_RPATH "$ORIGIN" PARENT_SCOPE)
    set(CMAKE_BUILD_RPATH   "$ORIGIN" PARENT_SCOPE)
  endif()

  set(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON PARENT_SCOPE)
endfunction()

# ------------------------------------------------------------------------------
# vigil_configure_compiler(target)
#
# Applies compiler-specific flags needed for standards conformance and
# portability. Safe to call on both INTERFACE and non-INTERFACE targets.
# ------------------------------------------------------------------------------

function(vigil_configure_compiler target)
  if(NOT TARGET "${target}")
    message(FATAL_ERROR "vigil_configure_compiler: target '${target}' does not exist.")
  endif()

  _vigil_target_scope("${target}" _scope)

  set(_options)
  set(_definitions)

  if(MSVC)
    list(APPEND _options
      /utf-8              # Source and execution charset: UTF-8
      /permissive-        # Strict standards conformance
      /Zc:__cplusplus     # Report the actual C++ standard in __cplusplus
      /Zc:preprocessor    # Use the conformant preprocessor
      /MP                 # Multi-processor compilation
      /EHsc               # Standard C++ exception handling only
    )

    list(APPEND _definitions
      _CRT_SECURE_NO_WARNINGS  # Suppress MSVC's "use _s variants" noise
      NOMINMAX                 # Prevent <windows.h> from defining min/max macros
      WIN32_LEAN_AND_MEAN      # Exclude rarely-used Windows headers
      VC_EXTRALEAN             # Exclude even more rarely-used Windows headers
    )
  endif()

  target_compile_options("${target}" ${_scope} ${_options})
  target_compile_definitions("${target}" ${_scope} ${_definitions})
endfunction()

# ------------------------------------------------------------------------------
# vigil_configure_warnings(target)
#
# Applies the project warning suite to a target. Respects VIGIL_BUILD_WARNINGS
# and VIGIL_WARNINGS_AS_ERRORS. Safe to call on INTERFACE targets.
# ------------------------------------------------------------------------------

function(vigil_configure_warnings target)
  if(NOT TARGET "${target}")
    message(FATAL_ERROR "vigil_configure_warnings: target '${target}' does not exist.")
  endif()

  if(NOT VIGIL_BUILD_WARNINGS)
    return()
  endif()

  _vigil_target_scope("${target}" _scope)

  set(_warnings)

  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    list(APPEND _warnings
      -Wall
      -Wextra
      -Wpedantic
      -Wshadow              # Local variable shadows an outer one
      -Wnon-virtual-dtor    # Non-virtual destructor in a polymorphic class
      -Wold-style-cast      # C-style casts
      -Wcast-align          # Casts that increase alignment requirements
      -Woverloaded-virtual  # Derived class hides a base virtual method
      -Wconversion          # Implicit conversions that may lose data
      -Wsign-conversion     # Signed/unsigned implicit conversions
      -Wnull-dereference    # Potential null pointer dereferences
      -Wdouble-promotion    # float implicitly promoted to double
      -Wformat=2            # Extra format string checks
    )
  endif()

  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    list(APPEND _warnings
      -Wmisleading-indentation  # Indentation doesn't match control flow
      -Wduplicated-cond         # Duplicated conditions in if/else chains
      -Wduplicated-branches     # if/else branches with identical bodies
      -Wlogical-op              # Suspicious uses of logical operators
      -Wuseless-cast            # Casts to the same type
    )
  endif()

  if(MSVC)
    list(APPEND _warnings
      /W4
      /w14242  # Conversion: possible loss of data (int to char)
      /w14254  # Conversion: possible loss of data (larger to smaller bit field)
      /w14263  # Member function hides base class virtual function
      /w14265  # Class has virtual functions but destructor is not virtual
      /w14287  # Unsigned/negative constant mismatch
      /w14296  # Expression is always false
      /w14311  # Pointer truncation from larger to smaller type
      /w14546  # Function call before comma missing argument list
      /w14555  # Expression has no effect
      /w14826  # Conversion from one type to another is sign-extended
      /w14928  # Illegal copy-initialization
      # ---- Disable ----
      /wd4127  # Conditional expression is constant (noisy with if constexpr)
    )
  endif()

  target_compile_options("${target}" ${_scope} ${_warnings})

  set_target_properties("${target}" PROPERTIES COMPILE_WARNING_AS_ERROR ${VIGIL_WARNINGS_AS_ERRORS})
endfunction()

# ------------------------------------------------------------------------------
# vigil_disable_third_party_warnings(target)
#
# Silences diagnostics from a third-party target without overriding its own
# compiler flags. Marks its headers as SYSTEM and disables Vigil's
# warning-as-error and Clang-Tidy policies for it.
#
# Safe to call on INTERFACE and IMPORTED targets. Pass a real target name
# (e.g. "fmt"), not an alias such as "fmt::fmt".
# ------------------------------------------------------------------------------

function(vigil_disable_third_party_warnings target)
  if(NOT TARGET "${target}")
    message(FATAL_ERROR "vigil_disable_third_party_warnings: target '${target}' does not exist.")
  endif()

  get_target_property(_imported "${target}" IMPORTED)
  get_target_property(_type "${target}" TYPE)

  # Ensure third-party headers are treated as system headers so compiler
  # warnings and clang-tidy ignore diagnostics originating inside them.
  get_target_property(_inc_dirs "${target}" INTERFACE_INCLUDE_DIRECTORIES)
  if(_inc_dirs)
    set_target_properties("${target}" PROPERTIES
      INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${_inc_dirs}"
    )
  endif()

  # Imported and INTERFACE targets do not compile source files directly.
  if(_imported OR _type STREQUAL "INTERFACE_LIBRARY")
    return()
  endif()

  set_target_properties("${target}" PROPERTIES
    COMPILE_WARNING_AS_ERROR OFF
    CXX_CLANG_TIDY ""
  )
endfunction()

# ------------------------------------------------------------------------------
# vigil_strip_dead_code(target)
#
# Enables per-target dead-code stripping for the Release configuration.
# Each toolchain uses its own mechanism:
#
#   - GCC/Clang (Linux):  -ffunction-sections/-fdata-sections + --gc-sections
#   - AppleClang (macOS): -dead_strip
#   - MSVC (Windows):     /Gy + /OPT:REF
# ------------------------------------------------------------------------------

function(vigil_strip_dead_code target)
  if(NOT TARGET "${target}")
    message(FATAL_ERROR "vigil_strip_dead_code: target '${target}' does not exist.")
  endif()

  if(VIGIL_ENABLE_COVERAGE OR VIGIL_ENABLE_ASAN OR VIGIL_ENABLE_TSAN)
    return()
  endif()

  _vigil_target_scope("${target}" _scope)

  target_compile_options("${target}" ${_scope}
    $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:GNU,Clang,AppleClang>>:
      -ffunction-sections
      -fdata-sections
    >
    $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:MSVC>>:
      /Gy
    >
  )

  target_link_options("${target}" ${_scope}
    $<$<AND:$<CONFIG:Release>,$<PLATFORM_ID:Linux>,$<CXX_COMPILER_ID:GNU,Clang>>:
      LINKER:--gc-sections
    >
    $<$<AND:$<CONFIG:Release>,$<PLATFORM_ID:Darwin>,$<CXX_COMPILER_ID:Clang,AppleClang>>:
      LINKER:-dead_strip
    >
    $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:MSVC>>:
      /OPT:REF
    >
  )
endfunction()

# ------------------------------------------------------------------------------
# vigil_configure_clang_tidy()
#
# Locates and validates the clang-tidy executable when VIGIL_ENABLE_CLANG_TIDY
# is active. Stores the configured invocation in VIGIL_CLANG_TIDY_COMMAND
# without touching CMAKE_CXX_CLANG_TIDY so third-party targets remain unaffected.
#
# Call in the root CMakeLists.txt before adding subdirectories.
# ------------------------------------------------------------------------------

function(vigil_configure_clang_tidy)
  if(NOT VIGIL_ENABLE_CLANG_TIDY)
    unset(VIGIL_CLANG_TIDY_COMMAND CACHE)
    return()
  endif()

  if(NOT PROJECT_IS_TOP_LEVEL)
    message(WARNING
      "[Vigil] VIGIL_ENABLE_CLANG_TIDY is ignored when Vigil is built as a subproject.")
    return()
  endif()

  if(NOT CMAKE_GENERATOR MATCHES "Ninja|Makefiles")
    message(FATAL_ERROR
      "[Vigil] VIGIL_ENABLE_CLANG_TIDY requires a Ninja or Makefile generator "
      "(got '${CMAKE_GENERATOR}').")
  endif()

  find_program(VIGIL_CLANG_TIDY_EXECUTABLE
    NAMES clang-tidy
    DOC   "Path to clang-tidy executable"
  )

  if(NOT VIGIL_CLANG_TIDY_EXECUTABLE)
    message(FATAL_ERROR
      "[Vigil] VIGIL_ENABLE_CLANG_TIDY=ON, but 'clang-tidy' was not found in PATH.")
  endif()

  # Verify that the .clang-tidy configuration file is valid before building.
  if(EXISTS "${VIGIL_BASE_FOLDER}/.clang-tidy")
    execute_process(
      COMMAND "${VIGIL_CLANG_TIDY_EXECUTABLE}" --verify-config
      WORKING_DIRECTORY "${VIGIL_BASE_FOLDER}"
      RESULT_VARIABLE _verify_res
      OUTPUT_QUIET
      ERROR_VARIABLE _verify_err
    )
    if(NOT _verify_res EQUAL 0)
      message(FATAL_ERROR
        "[Vigil] Invalid .clang-tidy configuration:\n${_verify_err}")
    endif()
  endif()

  set(_cmd
    "${VIGIL_CLANG_TIDY_EXECUTABLE}"
    "--config-file=${VIGIL_BASE_FOLDER}/.clang-tidy"
  )

  if(MSVC)
    # clang-tidy does not reliably infer MSVC's exception mode from /EHsc.
    list(APPEND _cmd "--extra-arg=/EHsc")
  endif()

  set(VIGIL_CLANG_TIDY_COMMAND "${_cmd}" CACHE INTERNAL
    "Configured clang-tidy command line for Vigil targets.")

  message(STATUS "Vigil: clang-tidy enabled: ${VIGIL_CLANG_TIDY_EXECUTABLE}")
endfunction()

# ------------------------------------------------------------------------------
# vigil_enable_clang_tidy(target)
#
# Safe to call on INTERFACE targets (no-op) and third-party targets (ignored
# unless explicitly invoked).
# ------------------------------------------------------------------------------

function(vigil_enable_clang_tidy target)
  if(NOT TARGET "${target}")
    message(FATAL_ERROR "vigil_enable_clang_tidy: target '${target}' does not exist.")
  endif()

  if(NOT VIGIL_ENABLE_CLANG_TIDY OR NOT DEFINED VIGIL_CLANG_TIDY_COMMAND)
    return()
  endif()

  # INTERFACE targets have no translation units to analyze.
  get_target_property(_type "${target}" TYPE)
  if(_type STREQUAL "INTERFACE_LIBRARY")
    return()
  endif()

  set_target_properties("${target}" PROPERTIES
    CXX_CLANG_TIDY "${VIGIL_CLANG_TIDY_COMMAND}"
  )
endfunction()


# ------------------------------------------------------------------------------
# vigil_enable_coverage(target)
#
# Enables code coverage instrumentation for a target when
# VIGIL_ENABLE_COVERAGE is enabled.
#
# Supported compilers:
#   - GCC
#   - Clang
#   - AppleClang
# ------------------------------------------------------------------------------

function(vigil_enable_coverage target)
  if(NOT VIGIL_ENABLE_COVERAGE)
    return()
  endif()

  if(EMSCRIPTEN)
    message(WARNING "vigil_enable_coverage: code coverage is not supported on Emscripten.")
    return()
  endif()

  if(NOT TARGET "${target}")
    message(FATAL_ERROR "vigil_enable_coverage: target '${target}' does not exist.")
  endif()

  _vigil_target_scope("${target}" _scope)
  get_target_property(_type "${target}" TYPE)

  # Static libraries leave coverage runtime linkage to their consumers.
  if(_type STREQUAL "STATIC_LIBRARY")
    set(_link_scope PUBLIC)
  else()
    set(_link_scope "${_scope}")
  endif()

  target_compile_definitions("${target}" ${_scope} VIGIL_ENABLE_COVERAGE)

  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options("${target}" ${_scope}
      --coverage
      -fprofile-update=atomic
      -O0
    )
    target_link_options("${target}" ${_link_scope} --coverage)

  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|AppleClang")
    target_compile_options("${target}" ${_scope}
      -fprofile-instr-generate
      -fcoverage-mapping
      -O0
    )
    target_link_options("${target}" ${_link_scope} -fprofile-instr-generate)

  else()
    message(FATAL_ERROR
      "vigil_enable_coverage: compiler '${CMAKE_CXX_COMPILER_ID}' "
      "does not support code coverage instrumentation."
    )
  endif()

  if(NOT _VIGIL_COVERAGE_LOGGED)
    set(_VIGIL_COVERAGE_LOGGED TRUE CACHE INTERNAL "")
    message(STATUS "Vigil: Code coverage instrumentation enabled (${CMAKE_CXX_COMPILER_ID})")
  endif()
endfunction()

# ------------------------------------------------------------------------------
# vigil_configure_coverage_target()
#
# Registers a custom 'coverage' target using the active toolchain's native
# coverage tools:
#   - Clang / AppleClang: llvm-profdata + llvm-cov
#   - GCC:                lcov + genhtml
#
# Call in the root CMakeLists.txt after all test targets are registered.
# ------------------------------------------------------------------------------

function(vigil_configure_coverage_target)
  if(NOT VIGIL_ENABLE_COVERAGE OR NOT PROJECT_IS_TOP_LEVEL)
    return()
  endif()

  if(EMSCRIPTEN)
    return()
  endif()

  file(TO_CMAKE_PATH "${PROJECT_BINARY_DIR}" _bin_dir)
  set(_report_dir "${_bin_dir}/coverage-report")

  # ----------------------------------------------------------------------------
  # Backend 1: Clang / AppleClang (llvm-profdata + llvm-cov)
  # ----------------------------------------------------------------------------
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|AppleClang")
    find_program(VIGIL_LLVM_PROFDATA_EXECUTABLE
      NAMES llvm-profdata
      DOC   "Path to llvm-profdata executable"
    )

    find_program(VIGIL_LLVM_COV_EXECUTABLE
      NAMES llvm-cov
      DOC   "Path to llvm-cov executable"
    )

    if(NOT VIGIL_LLVM_PROFDATA_EXECUTABLE OR NOT VIGIL_LLVM_COV_EXECUTABLE)
      message(WARNING
        "[Vigil] VIGIL_ENABLE_COVERAGE=ON, but 'llvm-profdata' or 'llvm-cov' was not found in PATH. "
        "The 'coverage' target will not be generated.")
      return()
    endif()

    if(NOT TARGET vigil_tests)
      return()
    endif()

    file(TO_CMAKE_PATH "${PROJECT_SOURCE_DIR}/src"     _src_dir)
    file(TO_CMAKE_PATH "${PROJECT_SOURCE_DIR}/include" _inc_dir)

    set(_prof_dir      "${_bin_dir}/profiles")
    set(_profdata      "${_bin_dir}/default.profdata")
    set(_run_cov_cmake "${_bin_dir}/CMakeFiles/vigil_run_llvm_cov.cmake")

    # Write a helper script in the build tree to merge raw profiles, collect any
    # crash-test executables built by CTest, and invoke llvm-cov report/show.
    file(WRITE "${_run_cov_cmake}"
      "file(GLOB _profiles \"\${PROF_DIR}/*.profraw\")\n"
      "if(NOT _profiles)\n"
      "  message(FATAL_ERROR \"[Vigil] No .profraw files found in '\${PROF_DIR}'.\")\n"
      "endif()\n"
      "execute_process(\n"
      "  COMMAND \"\${LLVM_PROFDATA}\" merge -sparse \${_profiles} -o \"\${PROFDATA}\"\n"
      "  RESULT_VARIABLE _merge_res\n"
      ")\n"
      "if(NOT _merge_res EQUAL 0)\n"
      "  message(FATAL_ERROR \"[Vigil] llvm-profdata merge failed (exit code \${_merge_res}).\")\n"
      "endif()\n"
      "set(_objects \"\${TEST_BIN}\")\n"
      "if(SHARED_LIB AND EXISTS \"\${SHARED_LIB}\")\n"
      "  list(APPEND _objects -object \"\${SHARED_LIB}\")\n"
      "endif()\n"
      "file(GLOB_RECURSE _crash_bins \"\${BIN_DIR}/tests/crash/*/vigil_crash_test*\")\n"
      "foreach(_bin IN LISTS _crash_bins)\n"
      "  if(NOT _bin MATCHES \"\\\\.(pdb|ilk|exp|lib|o|obj|dSYM)$\")\n"
      "    list(APPEND _objects -object \"\${_bin}\")\n"
      "  endif()\n"
      "endforeach()\n"
      "execute_process(\n"
      "  COMMAND \"\${LLVM_COV}\" report \${_objects}\n"
      "          \"-instr-profile=\${PROFDATA}\"\n"
      "          \"${_src_dir}\"\n"
      "          \"${_inc_dir}\"\n"
      "  RESULT_VARIABLE _report_res\n"
      ")\n"
      "if(NOT _report_res EQUAL 0)\n"
      "  message(FATAL_ERROR \"[Vigil] llvm-cov report failed (exit code \${_report_res}).\")\n"
      "endif()\n"
      "execute_process(\n"
      "  COMMAND \"\${LLVM_COV}\" show \${_objects}\n"
      "          \"-instr-profile=\${PROFDATA}\"\n"
      "          \"-show-line-counts-or-regions\"\n"
      "          \"-format=html\"\n"
      "          \"-output-dir=\${REPORT_DIR}\"\n"
      "          \"${_src_dir}\"\n"
      "          \"${_inc_dir}\"\n"
      "  RESULT_VARIABLE _show_res\n"
      ")\n"
      "if(NOT _show_res EQUAL 0)\n"
      "  message(FATAL_ERROR \"[Vigil] llvm-cov show failed (exit code \${_show_res}).\")\n"
      "endif()\n"
      "execute_process(\n"
      "  COMMAND \"\${LLVM_COV}\" export \${_objects}\n"
      "          \"-instr-profile=\${PROFDATA}\"\n"
      "          \"-format=lcov\"\n"
      "          \"${_src_dir}\"\n"
      "          \"${_inc_dir}\"\n"
      "  OUTPUT_FILE \"\${LCOV_INFO}\"\n"
      "  RESULT_VARIABLE _export_res\n"
      ")\n"
      "if(NOT _export_res EQUAL 0)\n"
      "  message(FATAL_ERROR \"[Vigil] llvm-cov export failed (exit code \${_export_res}).\")\n"
      "endif()\n"
    )

    add_custom_target(coverage
      COMMAND "${CMAKE_COMMAND}" -E rm -rf "${_prof_dir}" "${_report_dir}" "${_profdata}"
              "${_bin_dir}/coverage.info"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${_prof_dir}"

      COMMAND "${CMAKE_COMMAND}" -E env "LLVM_PROFILE_FILE=${_prof_dir}/default-%p.profraw"
              "${CMAKE_CTEST_COMMAND}"
              --test-dir "${_bin_dir}"
              -C "$<CONFIG>"
              --output-on-failure

      COMMAND "${CMAKE_COMMAND}"
              "-DBIN_DIR=${_bin_dir}"
              "-DPROF_DIR=${_prof_dir}"
              "-DPROFDATA=${_profdata}"
              "-DREPORT_DIR=${_report_dir}"
              "-DLCOV_INFO=${_bin_dir}/coverage.info"
              "-DLLVM_PROFDATA=${VIGIL_LLVM_PROFDATA_EXECUTABLE}"
              "-DLLVM_COV=${VIGIL_LLVM_COV_EXECUTABLE}"
              "-DTEST_BIN=$<TARGET_FILE:vigil_tests>"
              "-DSHARED_LIB=$<TARGET_FILE:vigil>"
              -P "${_run_cov_cmake}"

      WORKING_DIRECTORY "${_bin_dir}"
      COMMENT "Running test suite and generating LLVM coverage report at ${_report_dir}/index.html"
      VERBATIM
    )

  # ----------------------------------------------------------------------------
  # Backend 2: GCC (lcov + genhtml)
  # ----------------------------------------------------------------------------
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    find_program(VIGIL_LCOV_EXECUTABLE
      NAMES lcov
      DOC   "Path to lcov executable"
    )

    find_program(VIGIL_GENHTML_EXECUTABLE
      NAMES genhtml
      DOC   "Path to genhtml executable"
    )

    if(NOT VIGIL_LCOV_EXECUTABLE OR NOT VIGIL_GENHTML_EXECUTABLE)
      message(WARNING
        "[Vigil] VIGIL_ENABLE_COVERAGE=ON, but 'lcov' or 'genhtml' was not found in PATH. "
        "The 'coverage' target will not be generated.")
      return()
    endif()

    # Normalize paths to forward slashes and use '**' so lcov 2.x matches
    # nested subdirectories such as src/**/detail/* and include/vigil/detail/*.
    file(TO_CMAKE_PATH "${PROJECT_SOURCE_DIR}/src/**"     _src_pattern)
    file(TO_CMAKE_PATH "${PROJECT_SOURCE_DIR}/include/**" _inc_pattern)

    set(_raw_info      "${_bin_dir}/coverage_raw.info")
    set(_filtered_info "${_bin_dir}/coverage.info")

    add_custom_target(coverage
      COMMAND "${CMAKE_COMMAND}" -E rm -f "${_raw_info}" "${_filtered_info}"
      COMMAND "${VIGIL_LCOV_EXECUTABLE}"
              --zerocounters
              --directory "${_bin_dir}"

      COMMAND "${CMAKE_CTEST_COMMAND}"
              --test-dir "${_bin_dir}"
              -C "$<CONFIG>"
              --output-on-failure

      COMMAND "${VIGIL_LCOV_EXECUTABLE}"
              --capture
              --directory "${_bin_dir}"
              --output-file "${_raw_info}"
              --ignore-errors mismatch,inconsistent,source,gcov

      COMMAND "${VIGIL_LCOV_EXECUTABLE}"
              --extract "${_raw_info}"
              "${_src_pattern}"
              "${_inc_pattern}"
              --output-file "${_filtered_info}"
              --ignore-errors unused,empty,inconsistent

      COMMAND "${VIGIL_GENHTML_EXECUTABLE}"
              "${_filtered_info}"
              --output-directory "${_report_dir}"
              --title "Vigil Coverage (${VIGIL_VERSION})"
              --legend
              --ignore-errors source

      WORKING_DIRECTORY "${_bin_dir}"
      COMMENT "Running test suite and generating lcov coverage report at ${_report_dir}/index.html"
      VERBATIM
    )
  endif()

  if(TARGET coverage)
    if(TARGET vigil_tests)
      add_dependencies(coverage vigil_tests)
    endif()

    set_target_properties(coverage PROPERTIES
      FOLDER "Vigil/Tooling"
    )

    message(STATUS "Vigil: Coverage report target enabled (${CMAKE_CXX_COMPILER_ID})")
  endif()
endfunction()

# ------------------------------------------------------------------------------
# vigil_configure_sanitizers()
#
# Enables runtime sanitizer instrumentation (ASan+UBSan or TSan) globally across
# the build tree (including vendored dependencies and tests) when
# VIGIL_ENABLE_ASAN or VIGIL_ENABLE_TSAN is enabled.
#
# Must be called in the root CMakeLists.txt before adding subdirectories so
# static dependencies (fmt, spdlog, gtest) share the same ABI annotations.
#
# Supported compilers:
#   - GCC / Clang / AppleClang (ASan + UBSan, TSan)
#   - MSVC (ASan only)
# ------------------------------------------------------------------------------

function(vigil_configure_sanitizers)
  if(NOT VIGIL_ENABLE_ASAN AND NOT VIGIL_ENABLE_TSAN)
    return()
  endif()

  if(NOT PROJECT_IS_TOP_LEVEL)
    message(WARNING
      "vigil_configure_sanitizers: sanitizers are only supported when Vigil is built as the top-level project.")
    return()
  endif()

  if(EMSCRIPTEN)
    message(WARNING "vigil_configure_sanitizers: sanitizers are not supported on Emscripten.")
    return()
  endif()

  if(VIGIL_ENABLE_COVERAGE)
    message(FATAL_ERROR "vigil_configure_sanitizers: sanitizers cannot be combined with VIGIL_ENABLE_COVERAGE.")
  endif()

  if(VIGIL_ENABLE_ASAN AND VIGIL_ENABLE_TSAN)
    message(FATAL_ERROR "vigil_configure_sanitizers: VIGIL_ENABLE_ASAN and VIGIL_ENABLE_TSAN cannot be enabled simultaneously.")
  endif()

  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    set(_compile_flags -fno-omit-frame-pointer -g)
    set(_link_flags)

    if(VIGIL_ENABLE_ASAN)
      list(APPEND _compile_flags -fsanitize=address,undefined -fno-sanitize-recover=all)
      list(APPEND _link_flags    -fsanitize=address,undefined)
      set(_sanitizer_label "ASan + UBSan")
    elseif(VIGIL_ENABLE_TSAN)
      list(APPEND _compile_flags -fsanitize=thread)
      list(APPEND _link_flags    -fsanitize=thread)
      set(_sanitizer_label "TSan")
    endif()

    add_compile_options(${_compile_flags})
    add_link_options(${_link_flags})

  elseif(MSVC)
    if(VIGIL_ENABLE_TSAN)
      message(FATAL_ERROR "vigil_configure_sanitizers: ThreadSanitizer is not supported on MSVC.")
    endif()

    if(VIGIL_ENABLE_ASAN)
      add_compile_options(/fsanitize=address /Zi)
      add_link_options(/INCREMENTAL:NO)
      set(_sanitizer_label "ASan")
    endif()

  else()
    message(FATAL_ERROR
      "vigil_configure_sanitizers: compiler '${CMAKE_CXX_COMPILER_ID}' "
      "does not support sanitizer instrumentation."
    )
  endif()

  message(STATUS "Vigil: Sanitizers enabled: ${_sanitizer_label}")
endfunction()

# ------------------------------------------------------------------------------
#  vigil_copy_runtime_dependencies(<target>)
#
#  Copies all dynamic libraries (DLLs) required by <target> into its output
#  directory. On Linux and macOS, RPATH handles shared library resolution
#  automatically so this function is a no-op on those platforms.
# ------------------------------------------------------------------------------

function(vigil_copy_runtime_dependencies target)
  # Get the type of the target to ensure it is suitable for copying runtime dependencies.
  get_target_property(_type ${target} TYPE)
  if(NOT _type MATCHES "^(EXECUTABLE|SHARED_LIBRARY|MODULE_LIBRARY)$")
    message(FATAL_ERROR
      "vigil_copy_runtime_dependencies: '${target}' must be an executable "
      "or shared/module library (got ${_type}).")
  endif()

  # Skip copying runtime dependencies if not on Windows or if building a static library.
  if(NOT WIN32 OR NOT VIGIL_BUILD_SHARED)
    return()
  endif()

  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:${target}>
            $<TARGET_FILE_DIR:${target}>
    COMMAND_EXPAND_LISTS
    VERBATIM
    COMMENT "Copying runtime DLL dependencies for ${target}"
  )
endfunction()
