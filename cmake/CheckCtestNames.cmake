# Script mode (cmake -P), the tests lint.ctest-names and lint.ctest-names-gui (tests/lint/CMakeLists.txt): no test of
# a GoogleTest program is named by the bytes of its parameter.
#
# ctest names a value-parameterised test by the text GoogleTest prints for its parameter (CMake's GoogleTest module,
# without NO_PRETTY_VALUES, makes "<suite>.<test>/<the text>" of the line "<test>  # GetParam() = <the text>" of
# --gtest_list_tests), and GoogleTest prints a value it has no printer for as its bytes, "<N>-byte object <1C-00
# ...>". Those bytes hold addresses, which change from one build to the next, and the test's name with them: it can
# be named in no filter, log or CI job (Milestone 7, O-M7-12). The cure is a PrintTo() beside the parameter's type that
# prints a short, unique, stable text (ConditionsTestSupport.h and ShapePins.h in tests/core have some; for an enum of
# the core, a type of the tests' own holds it, as StepperMethodCase.h does, since a PrintTo() of the core's enum that
# only some tests see would print it in two ways).
#
#   cmake -DPROGRAM=<a GoogleTest program> -P CheckCtestNames.cmake
#   cmake -DLISTING=<a file that holds what a program's --gtest_list_tests printed> -P CheckCtestNames.cmake
#
# The program runs with --gtest_list_tests, as the tests' discovery runs it (no test runs); a program that does not
# exist or fails fails the lint. A listing in a file is the planted case of the lint's own tests.

cmake_minimum_required(VERSION 3.28)
include(${CMAKE_CURRENT_LIST_DIR}/LintSupport.cmake)

if(DEFINED PROGRAM)
    if(NOT EXISTS "${PROGRAM}")
        message(FATAL_ERROR "lint.ctest-names: the test program ${PROGRAM} does not exist")
    endif()
    execute_process(COMMAND "${PROGRAM}" --gtest_list_tests
        OUTPUT_VARIABLE listing ERROR_VARIABLE errors RESULT_VARIABLE result TIMEOUT 240)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "lint.ctest-names: ${PROGRAM} --gtest_list_tests failed (${result}):\n${errors}")
    endif()
    get_filename_component(source "${PROGRAM}" NAME)
elseif(DEFINED LISTING)
    file(READ "${LISTING}" listing)
    get_filename_component(source "${LISTING}" NAME)
else()
    message(FATAL_ERROR "CheckCtestNames.cmake requires -DPROGRAM=<a GoogleTest program> or -DLISTING=<a file>")
endif()

# A suite's line is its name and a '.' (and, for a typed suite, "  # TypeParam = <type>"); a test's line is indented
# by two spaces, and a parameterised test's line holds "  # GetParam() = <the text>". Any other line (the "Running
# main() from ..." of gtest_main) is neither.
qtrocket_lint_text_lines(lines "${listing}")
set(suite "")
set(checked 0)
set(violations "")
foreach(line IN LISTS lines)
    if(line MATCHES "^  ([^ ]+)  # GetParam\\(\\) = (.*)$")
        set(test "${CMAKE_MATCH_1}")
        set(value "${CMAKE_MATCH_2}")
        math(EXPR checked "${checked} + 1")
        if(value MATCHES "[0-9]+-byte object <")
            qtrocket_lint_unescape(text "${value}")
            string(LENGTH "${text}" length)
            if(length GREATER 60)
                string(SUBSTRING "${text}" 0 60 text)
                string(APPEND text "...")
            endif()
            string(APPEND violations "  ${suite}.${test}: GetParam() = ${text}\n")
        endif()
    elseif(line MATCHES "^([^ ]+)\\.(  # TypeParam = .*)?$")
        set(suite "${CMAKE_MATCH_1}")
    endif()
endforeach()

if(NOT violations STREQUAL "")
    message("${violations}")
    message(FATAL_ERROR "lint.ctest-names: tests of ${source} named by the bytes of their parameters (the list above): "
                        "give each parameter's type a PrintTo() that prints a short, unique, stable text")
endif()
message(STATUS "lint.ctest-names: ${checked} parameterised tests of ${source} checked, none named by the bytes of its "
               "parameter")
