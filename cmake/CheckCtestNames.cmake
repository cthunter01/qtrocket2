# Script mode (cmake -P), the tests lint.ctest-names and lint.ctest-names-gui (tests/lint/CMakeLists.txt): the ctest
# names of a GoogleTest program's value-parameterised tests are stable and unique.
#
# ctest names a value-parameterised test by the text GoogleTest prints for its parameter: CMake's GoogleTest module,
# without NO_PRETTY_VALUES, makes "<suite>.<test>/<the text>" of the test "<suite>.<test>/<generated name>" (the text
# of the line "<test>  # GetParam() = <the text>" of --gtest_list_tests, or the "value_param" of its JSON), DISABLED_
# dropped from the suite's and the test's names. So the lint refuses, of each such test:
# - a text that holds the parameter's bytes, "<N>-byte object <1C-00 ...>" (what GoogleTest prints for a value it has
#   no printer for), or an address, "0x55d4c8a0b2c0" (a pointer's): both change from one build to the next, and the
#   test's name with them, which then no filter, log or CI job can name (Milestone 7, O-M7-12);
# - a text that another test of the same suite and test prints: two ctest tests of one name (GoogleTest checks that
#   the generated names are unique, not the printed texts). A text longer than 250 characters is compared as the
#   listing cuts it;
# - a ';', '#' or backslash, which break ctest's lists and filters. Quotes and brackets break them too, but they are
#   left to the PrintTo()s' rule: a std::string parameter prints in quotes, and some texts list components in
#   brackets, names that ctest takes and that stay as they are;
# and a listing without any value-parameterised test (so that a change of the listing's format cannot pass every
# program unseen).
# The cure is a PrintTo() beside the parameter's type that prints a short, unique, stable text (ConditionsTestSupport.h
# and ShapePins.h in tests/core have some; for an enum of the core, a type of the tests' own holds it, as
# StepperMethodCase.h does, since a PrintTo() of the core's enum that only some tests see would print it in two ways).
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
        # The path last: CMake wraps an error's text at spaces, and a path holds none where the lint's own test looks.
        message(FATAL_ERROR "lint.ctest-names: no test program at ${PROGRAM}")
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

# An address: "0x" and at least nine hex digits (a 64-bit address has more than eight; a 32-bit constant, a colour,
# has no more).
string(REPEAT "[0-9a-fA-F]" 9 nine_hex_digits)
set(address "(^|[^0-9A-Za-z_])0x${nine_hex_digits}")
# The characters refused, as qtrocket_lint_text_lines() gives them.
set(refused "[#${qtrocket_lint_semicolon}${qtrocket_lint_backslash}]")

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
        # The ctest name, as the GoogleTest module makes it.
        string(REGEX REPLACE "^DISABLED_" "" pretty_suite "${suite}")
        string(REGEX REPLACE "^DISABLED_" "" pretty_test "${test}")
        string(REGEX REPLACE "^(.+)/.+$" "\\1" pretty_test "${pretty_test}")
        set(ctest_name "${pretty_suite}.${pretty_test}/${value}")
        string(MD5 hash "${ctest_name}")
        set(problem "")
        if(value MATCHES "[0-9]+-byte object <")
            set(problem "its bytes, which change from one build to the next")
        elseif(value MATCHES "${address}")
            set(problem "an address, which changes from one build to the next")
        elseif(value MATCHES "${refused}")
            set(problem "a ';', '#' or backslash")
        elseif(DEFINED ctest_name_${hash} AND "${ctest_name_${hash}}" STREQUAL "${ctest_name}")
            set(problem "the ctest name of ${test_of_${hash}} too")
        endif()
        if(NOT DEFINED ctest_name_${hash})
            set(ctest_name_${hash} "${ctest_name}")
            set(test_of_${hash} "${suite}.${test}")
        endif()
        if(NOT problem STREQUAL "")
            qtrocket_lint_unescape(text "${value}")
            string(LENGTH "${text}" length)
            if(length GREATER 60)
                string(SUBSTRING "${text}" 0 60 text)
                string(APPEND text "...")
            endif()
            string(APPEND violations "  ${suite}.${test}: GetParam() = ${text} (${problem})\n")
        endif()
    elseif(line MATCHES "^([^ ]+)\\.(  # TypeParam = .*)?$")
        set(suite "${CMAKE_MATCH_1}")
    endif()
endforeach()

if(NOT violations STREQUAL "")
    message("${violations}")
    message(FATAL_ERROR "lint.ctest-names: tests of ${source} named by what changes, repeats or breaks a list (the "
                        "list above): give each parameter's type a PrintTo() that prints a short, unique, stable text")
endif()
if(checked EQUAL 0)
    message(FATAL_ERROR "lint.ctest-names: no parameterised test listed by ${source} (no line with \"# GetParam() = \"): "
                        "has the format of --gtest_list_tests changed?")
endif()
message(STATUS "lint.ctest-names: ${checked} parameterised tests of ${source} checked, each named by a stable text of "
               "its own")
