# ==============================================================================
#  Vigil - Crash Integration Test Harness
#
#  Builds a standalone consumer project that vendors Vigil directly through
#  add_subdirectory() and exercises Vigil's crash handling through individual
#  triggers.
#
#  Each trigger is registered as a separate CTest test case.
#
#   _    __ __ _____ ___ __
#  | |  / /  _/ ____/  _/ /
#  | | / // // / __ / // /     Logging and Diagnostics for C++
#  | |/ // // /_/ // // /___   https://github.com/DMsuDev/vigil
#  |___/___/\____/___/_____/
#
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

include(CTest)

# ------------------------------------------------------------------------------
# Crash triggers
#
# These triggers are expected to terminate the consumer process through Vigil's
# crash handling infrastructure.
# ------------------------------------------------------------------------------
set(VIGIL_CRASH_TRIGGERS
  sigsegv
  sigabrt
  sigfpe
  sigill
  terminate
  pure_virtual
  bad_alloc
  bad_alloc_handler
)

if(WIN32)
  list(APPEND VIGIL_CRASH_TRIGGERS invalid_param)
else()
  # TODO: Fix stack overflow handling on Windows platforms.
  list(APPEND VIGIL_CRASH_TRIGGERS stack_overflow thread_stack_overflow)
endif()

# ------------------------------------------------------------------------------
# Consumer build directory
# ------------------------------------------------------------------------------

set(vigil_crash_binary_dir
  "${CMAKE_CURRENT_BINARY_DIR}/project"
)

# ------------------------------------------------------------------------------
# Configure and build standalone consumer
#
# The consumer vendors Vigil directly via add_subdirectory().
# ------------------------------------------------------------------------------

add_test(NAME vigil_crash_consumer
  COMMAND "${CMAKE_CTEST_COMMAND}"
    --build-and-test
      "${CMAKE_CURRENT_SOURCE_DIR}/project"
      "${vigil_crash_binary_dir}"
    --build-generator "${CMAKE_GENERATOR}"
    --build-config    "${CMAKE_BUILD_TYPE}"
    --build-options
      "-DVIGIL_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
      "-DVIGIL_ENABLE_COVERAGE=${VIGIL_ENABLE_COVERAGE}"
      "-DCMAKE_GENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
      "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
)

set_tests_properties(vigil_crash_consumer PROPERTIES
  FIXTURES_SETUP "vigil_crash_tests_fixture"
  LABELS "vigil;crash"
)

# ------------------------------------------------------------------------------
# Run crash tests
# ------------------------------------------------------------------------------

set(vigil_crash_expect_sigsegv        "Segmentation fault|Access violation")
set(vigil_crash_expect_sigabrt        "SIGABRT")
set(vigil_crash_expect_sigfpe         "Floating-point exception|divide by zero")
set(vigil_crash_expect_sigill         "Illegal instruction")
set(vigil_crash_expect_terminate      "std::terminate")
set(vigil_crash_expect_pure_virtual   "SIGABRT|std::terminate|Pure virtual")
set(vigil_crash_expect_bad_alloc      "bad_alloc|bad allocation")
set(vigil_crash_expect_bad_alloc_handler "operator new failure")
set(vigil_crash_expect_stack_overflow "Segmentation fault|Stack overflow")
set(vigil_crash_expect_thread_stack_overflow "Segmentation fault|Stack overflow")
if(APPLE)
  # macOS raises SIGBUS, not SIGSEGV, when a secondary thread hits its stack guard page.
  string(APPEND vigil_crash_expect_thread_stack_overflow "|Bus error")
endif()
set(vigil_crash_expect_invalid_param  "invalid parameter")

foreach(trigger IN LISTS VIGIL_CRASH_TRIGGERS)
  add_test(NAME "vigil_crash::${trigger}"
    COMMAND "${vigil_crash_binary_dir}/bin/vigil_crash_test" "${trigger}")

  set_tests_properties("vigil_crash::${trigger}" PROPERTIES
    FIXTURES_REQUIRED "vigil_crash_tests_fixture"
    PASS_REGULAR_EXPRESSION
      "report=.*crash_[0-9_]+\\.txt reason=.*(${vigil_crash_expect_${trigger}})"
    TIMEOUT 10
    LABELS "vigil;crash")
endforeach()

# The crash callback queues messages on an async logger just before the process
# ends; the marker reaches the console only if the queue is drained before exit.
add_test(NAME "vigil_crash::async_log"
  COMMAND "${vigil_crash_binary_dir}/bin/vigil_crash_test" async_log)

set_tests_properties("vigil_crash::async_log" PROPERTIES
  FIXTURES_REQUIRED "vigil_crash_tests_fixture"
  PASS_REGULAR_EXPRESSION "async-drain-marker"
  TIMEOUT 10
  LABELS "vigil;crash")

if(NOT WIN32)
  # The callback hangs and the application blocks SIGALRM: only a deadline that
  # does not rely on SIGALRM ends the process before the CTest timeout.
  add_test(NAME "vigil_crash::deadline_sigalrm_blocked"
    COMMAND "${vigil_crash_binary_dir}/bin/vigil_crash_test" deadline_sigalrm_blocked)

  set_tests_properties("vigil_crash::deadline_sigalrm_blocked" PROPERTIES
    FIXTURES_REQUIRED "vigil_crash_tests_fixture"
    PASS_REGULAR_EXPRESSION "report=.*crash_[0-9_]+\\.txt"
    TIMEOUT 10
    LABELS "vigil;crash")

  # SA_SIGINFO gives the faulting address; the sigsegv trigger dereferences null.
  add_test(NAME "vigil_crash::sigsegv_fault_address"
    COMMAND "${vigil_crash_binary_dir}/bin/vigil_crash_test" sigsegv)

  set_tests_properties("vigil_crash::sigsegv_fault_address" PROPERTIES
    FIXTURES_REQUIRED "vigil_crash_tests_fixture"
    PASS_REGULAR_EXPRESSION "Fault address: 0x0000000000000000"
    TIMEOUT 10
    LABELS "vigil;crash")

  # A forked child has no watchdog: its crash goes to the handler that was active
  # before Install(), here the default action, so it dies from the signal.
  add_test(NAME "vigil_crash::fork_child_sigsegv"
    COMMAND "${vigil_crash_binary_dir}/bin/vigil_crash_test" fork_child_sigsegv)

  set_tests_properties("vigil_crash::fork_child_sigsegv" PROPERTIES
    FIXTURES_REQUIRED "vigil_crash_tests_fixture"
    PASS_REGULAR_EXPRESSION "child killed by SIGSEGV"
    TIMEOUT 10
    LABELS "vigil;crash")
endif()

# Without HandleAllocationFailure, Install() must leave std::bad_alloc catchable.
add_test(NAME "vigil_crash::bad_alloc_recover"
  COMMAND "${vigil_crash_binary_dir}/bin/vigil_crash_test" bad_alloc_recover)

set_tests_properties("vigil_crash::bad_alloc_recover" PROPERTIES
  FIXTURES_REQUIRED "vigil_crash_tests_fixture"
  PASS_REGULAR_EXPRESSION "bad_alloc-recovered"
  TIMEOUT 10
  LABELS "vigil;crash")

# ------------------------------------------------------------------------------
# Optional cleanup
# ------------------------------------------------------------------------------

if(VIGIL_INSTALL_TESTS_CLEANUP)
  add_test(NAME vigil_crash_consumer_cleanup
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${vigil_crash_binary_dir}")

  set_tests_properties(vigil_crash_consumer_cleanup PROPERTIES
    FIXTURES_CLEANUP "vigil_crash_tests_fixture"
    LABELS "vigil;crash"
  )
endif()
