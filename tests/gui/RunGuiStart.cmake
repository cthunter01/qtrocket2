# Script mode (cmake -P): a start of the program over a preferences file written for it (the ctest gui.start-scaled,
# tests/gui/CMakeLists.txt), through the runner of the command-line tool's tests:
#
#   cmake -DRUN_CLI=<RunCli.cmake> -DSETTINGS_DIR=<directory> -DSETTINGS_LINES=<a|b|c> [-DEXPECT_SETTINGS=<patterns>]
#         <RunCli.cmake's variables> -P RunGuiStart.cmake
#
# SETTINGS_DIR     the directory the program's preferences go into (its QTROCKET_TEST_SETTINGS_DIRECTORY): emptied,
#                  then SETTINGS_LINES, separated by '|', become the [General] section of its QtRocket/QtRocket.ini,
#                  the keys at the store's root. It lies outside WORK_DIR, which RunCli.cmake empties before the run.
# EXPECT_SETTINGS  regular expressions (CMake's syntax) separated by '|', each of which must match somewhere in that
#                  file after the run.
# RunCli.cmake then runs the program (CLI) and checks its exit code and output as it does for every test.

foreach(var RUN_CLI SETTINGS_DIR SETTINGS_LINES)
    if(NOT DEFINED ${var} OR "${${var}}" STREQUAL "")
        message(FATAL_ERROR "RunGuiStart.cmake requires -D${var}=...")
    endif()
endforeach()

set(settings_file "${SETTINGS_DIR}/QtRocket/QtRocket.ini")
file(REMOVE_RECURSE "${SETTINGS_DIR}")
string(REPLACE "|" "\n" settings_lines "${SETTINGS_LINES}")
file(WRITE "${settings_file}" "[General]\n${settings_lines}\n")

include("${RUN_CLI}")

if(NOT "${EXPECT_SETTINGS}" STREQUAL "")
    file(READ "${settings_file}" settings)
    string(REPLACE "|" ";" patterns "${EXPECT_SETTINGS}")
    foreach(pattern IN LISTS patterns)
        if(NOT settings MATCHES "${pattern}")
            message(FATAL_ERROR "${settings_file} does not match '${pattern}' after the run:\n${settings}")
        endif()
    endforeach()
endif()
