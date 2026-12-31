# Script mode (cmake -P): a start of the program with its splash (the ctests gui.start-splash and
# gui.start-splash-<input>, tests/gui/CMakeLists.txt), through the runner of the command-line tool's tests:
#
#   cmake -DRUN_CLI=<RunCli.cmake> [-DLEAST_MILLISECONDS=<time>] [-DMOST_MILLISECONDS=<time>] <RunCli.cmake's variables>
#         -P RunSplashStart.cmake
#
# LEAST_MILLISECONDS, MOST_MILLISECONDS  the bounds of how long the whole run takes. run_on_xvfb.sh runs this script, not
#                  the program alone: the start of the X server is no part of the time.
# RunCli.cmake runs the program (CLI) and checks its exit code and output as it does for every test.

if("${RUN_CLI}" STREQUAL "")
    message(FATAL_ERROR "RunSplashStart.cmake requires -DRUN_CLI=...")
endif()

string(TIMESTAMP splash_start_began "%s%f" UTC)
include("${RUN_CLI}")
string(TIMESTAMP splash_start_ended "%s%f" UTC)

math(EXPR splash_start_time "(${splash_start_ended} - ${splash_start_began}) / 1000")
message(STATUS "The start took ${splash_start_time} ms")
if(DEFINED LEAST_MILLISECONDS AND splash_start_time LESS LEAST_MILLISECONDS)
    message(FATAL_ERROR "The start took ${splash_start_time} ms, less than ${LEAST_MILLISECONDS} ms")
endif()
if(DEFINED MOST_MILLISECONDS AND splash_start_time GREATER MOST_MILLISECONDS)
    message(FATAL_ERROR "The start took ${splash_start_time} ms, more than ${MOST_MILLISECONDS} ms")
endif()
