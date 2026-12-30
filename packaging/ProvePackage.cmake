# Script mode (cmake -P): proves that the finished packages of this system hold what they need and start. Meant for a machine
# that never had Qt or a compiler (the jobs "prove" of .github/workflows/package.yml): where the packages were built, a part
# that is missing in them would be found in the Qt beside them.
#
#   cmake -DPACKAGE_DIR=<directory> -DWORK_DIR=<directory> -P packaging/ProvePackage.cmake
#
# PACKAGE_DIR  holds exactly one package of each kind this system has.
# WORK_DIR     emptied; the packages are unpacked and the programs started in it.
#
# The packages must come from this source tree: their data is compared with data/ file by file, as a program without its
# examples, component presets or fonts starts all the same and says nothing. So does one without Qt's plugins for OpenGL,
# pictures or the look of the system: each system's list names those the package must hold. No check opens the 3D view yet.
# packaging/<system>/prove.cmake unpacks the packages and calls the functions below; every failed check is reported, not
# only the first one.
cmake_minimum_required(VERSION 3.22)   # Ubuntu 22.04's, one of the systems the AppImage is proved on

foreach(var PACKAGE_DIR WORK_DIR)
    if("${${var}}" STREQUAL "")
        message(FATAL_ERROR "ProvePackage.cmake requires -D${var}=...")
    endif()
    get_filename_component(${var} "${${var}}" ABSOLUTE)
endforeach()
get_filename_component(source_dir "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

# Seconds for one start. Qt shows a message box and waits for ever when it finds no platform plugin.
set(PROVE_TIMEOUT 120)

set_property(GLOBAL PROPERTY proof_failures 0)
function(proof_failed message)
    get_property(failures GLOBAL PROPERTY proof_failures)
    math(EXPR failures "${failures} + 1")
    set_property(GLOBAL PROPERTY proof_failures ${failures})
    message(NOTICE "FAILED  ${message}")
endfunction()
function(proof_passed message)
    message(NOTICE "ok      ${message}")
endfunction()

# find_package_file(<variable> <pattern>)
# The one file of PACKAGE_DIR that matches the pattern; none or several stop the proof.
function(find_package_file variable pattern)
    file(GLOB files "${PACKAGE_DIR}/${pattern}")
    list(LENGTH files count)
    if(NOT count EQUAL 1)
        message(FATAL_ERROR "${PACKAGE_DIR} holds ${count} files ${pattern} instead of one: ${files}")
    endif()
    message(NOTICE "        ${files}")
    set(${variable} "${files}" PARENT_SCOPE)
endfunction()

# prove_data(<what> <directory>)
# The directory holds the files of data/ with their very bytes, all of them and no other.
function(prove_data what directory)
    file(GLOB_RECURSE expected LIST_DIRECTORIES false RELATIVE "${source_dir}/data" "${source_dir}/data/*")
    file(GLOB_RECURSE packed LIST_DIRECTORIES false RELATIVE "${directory}" "${directory}/*")
    set(missing ${expected})
    list(REMOVE_ITEM missing ${packed})
    set(unexpected ${packed})
    list(REMOVE_ITEM unexpected ${expected})
    set(different "")
    foreach(file IN LISTS expected)
        if(EXISTS "${directory}/${file}")
            file(SHA256 "${source_dir}/data/${file}" expected_hash)
            file(SHA256 "${directory}/${file}" packed_hash)
            if(NOT expected_hash STREQUAL packed_hash)
                list(APPEND different "${file}")
            endif()
        endif()
    endforeach()
    list(LENGTH expected count)
    if(count EQUAL 0)
        proof_failed("${what}: the source tree has no data/ to compare with")
    elseif(missing STREQUAL "" AND unexpected STREQUAL "" AND different STREQUAL "")
        proof_passed("${what}: the ${count} files of data/")
    else()
        proof_failed("${what}: ${directory} is not data/")
        foreach(kind missing unexpected different)
            foreach(file IN LISTS ${kind})
                message(NOTICE "          ${kind}: ${file}")
            endforeach()
        endforeach()
    endif()
endfunction()

# prove_files(<what> <directory> <file>...)
# The directory holds each of the files, none of them empty.
function(prove_files what directory)
    set(missing "")
    foreach(file IN LISTS ARGN)
        if(EXISTS "${directory}/${file}")
            file(SIZE "${directory}/${file}" size)
        else()
            set(size 0)
        endif()
        if(size EQUAL 0)
            list(APPEND missing "${file}")
        endif()
    endforeach()
    list(JOIN ARGN ", " files)
    if(missing STREQUAL "")
        proof_passed("${what}: ${files}")
    else()
        list(JOIN missing ", " missing)
        proof_failed("${what}: ${directory} lacks ${missing}")
    endif()
endfunction()

# prove_absent(<what> <directory> <pattern>...)
# No file below the directory has a name that matches one of the patterns.
function(prove_absent what directory)
    set(found "")
    foreach(pattern IN LISTS ARGN)
        file(GLOB_RECURSE files LIST_DIRECTORIES false RELATIVE "${directory}" "${directory}/${pattern}")
        list(APPEND found ${files})
    endforeach()
    list(JOIN ARGN ", " patterns)
    if(found STREQUAL "")
        proof_passed("${what}: no ${patterns}")
    else()
        list(JOIN found ", " found)
        proof_failed("${what}: ${directory} holds ${found}, which is not to ship")
    endif()
endfunction()

# prove_command(<what> <command> [<argument>...])
# The command ends with exit code 0 within the time limit; its output is shown when it does not.
function(prove_command what)
    execute_process(COMMAND ${ARGN} TIMEOUT ${PROVE_TIMEOUT}
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
    if(result STREQUAL "0")
        proof_passed("${what}")
    else()
        proof_failed("${what}: ${result}\n${output}")
    endif()
endfunction()

# prove_run(<what> PROGRAM <program> [ARGS <argument>...] [STDOUT <pattern>...] [FILE <file> CONTENT <pattern>...]
#           [DIRECTORIES <directory>...] [ENVIRONMENT <name=value>...])
# Runs the program through tests/core/cli/RunCli.cmake, whose patterns, files and directories these are: exit code 0,
# nothing on the standard error (where Qt writes its warnings) and what is expected. The time limit ends the program
# with the script that runs it. The program's working directory is WORK_DIR/run, emptied before each run.
function(prove_run what)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "PROGRAM;FILE" "ARGS;STDOUT;CONTENT;DIRECTORIES;ENVIRONMENT")
    # RunCli.cmake takes its lists with '|' between the items.
    foreach(list ARGS STDOUT CONTENT DIRECTORIES)
        list(JOIN arg_${list} "|" arg_${list})
    endforeach()
    set(saved "")
    foreach(setting IN LISTS arg_ENVIRONMENT)
        string(REGEX MATCH "^([^=]+)=(.*)$" unused "${setting}")
        list(APPEND saved "${CMAKE_MATCH_1}")
        set(ENV{${CMAKE_MATCH_1}} "${CMAKE_MATCH_2}")
    endforeach()
    execute_process(
        COMMAND "${CMAKE_COMMAND}" "-DCLI=${arg_PROGRAM}" "-DWORK_DIR=${WORK_DIR}/run" -DEXPECT_EXIT=0
                "-DARGS=${arg_ARGS}" "-DEXPECT_STDOUT=${arg_STDOUT}" -DEXPECT_EMPTY_STDERR=ON
                "-DEXPECT_FILE=${arg_FILE}" "-DEXPECT_FILE_CONTENT=${arg_CONTENT}"
                "-DEXPECT_DIRECTORIES=${arg_DIRECTORIES}" -P "${source_dir}/tests/core/cli/RunCli.cmake"
        TIMEOUT ${PROVE_TIMEOUT} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
    foreach(name IN LISTS saved)   # none of them was set before: see below
        unset(ENV{${name}})
    endforeach()
    if(result STREQUAL "0")
        proof_passed("${what}")
        return()
    endif()
    if(result MATCHES "timeout")   # RunCli.cmake had no time to show what the program wrote
        foreach(stream stdout stderr)
            if(EXISTS "${WORK_DIR}/run/${stream}.txt")
                file(READ "${WORK_DIR}/run/${stream}.txt" text)
                string(APPEND output "${stream}: ${text}\n")
            endif()
        endforeach()
    endif()
    proof_failed("${what}: ${result}\n${output}")
endfunction()

# prove_tool(<what> <program> <data directory>)
# The command-line tool starts, and it finds the motor database and an example.
function(prove_tool what program data_directory)
    prove_run("${what}: --version" PROGRAM "${program}" ARGS --version STDOUT "QtRocket [0-9]+[.][0-9]+[.][0-9]+")
    prove_run("${what}: the motors" PROGRAM "${program}" ARGS motors --search Estes STDOUT "Estes")
    prove_run("${what}: an example" PROGRAM "${program}"
        ARGS info "${data_directory}/examples/A simple model rocket.ork" STDOUT "A simple model rocket")
endfunction()

# prove_gui_version(<what> <program>)
# --version, which needs no platform plugin: the libraries are there.
function(prove_gui_version what program)
    prove_run("${what}: --version" PROGRAM "${program}" ARGS --version STDOUT "QtRocket [0-9]+[.][0-9]+[.][0-9]+"
        ENVIRONMENT QT_FORCE_STDERR_LOGGING=1)
endfunction()

# prove_gui_start(<what> <program> [<name=value>...])
# The whole start with its window, and the end: gui/main.cpp's test hooks keep the settings and the user's data in the
# directory of the run and quit after the start. Without QT_FORCE_STDERR_LOGGING Qt's warnings go to the debugger on
# Windows. The settings then hold the default materials, which come from the bundled component presets.
function(prove_gui_start what program)
    prove_run("${what}" PROGRAM "${program}"
        FILE settings/QtRocket/QtRocket.ini CONTENT "\\[componentMaterials\\]" "FinSet=BULK.Balsa" "NoseCone=BULK.Polystyrene"
        DIRECTORIES user/ThrustCurves user/Components
        ENVIRONMENT QT_FORCE_STDERR_LOGGING=1 QTROCKET_TEST_QUIT_AFTER_START=1
                    QTROCKET_TEST_SETTINGS_DIRECTORY=${WORK_DIR}/run/settings
                    QTROCKET_TEST_USER_DATA_DIRECTORY=${WORK_DIR}/run/user ${ARGN})
endfunction()

# A setting of the machine's own must not help or hurt.
foreach(variable QT_PLUGIN_PATH QT_QPA_PLATFORM QT_QPA_PLATFORM_PLUGIN_PATH QT_QPA_PLATFORMTHEME QT_QPA_FONTDIR
                 QT_STYLE_OVERRIDE QT_FORCE_STDERR_LOGGING LD_LIBRARY_PATH DYLD_LIBRARY_PATH)
    unset(ENV{${variable}})
endforeach()
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")

if(CMAKE_HOST_WIN32)
    set(system windows)
elseif(CMAKE_HOST_APPLE)
    set(system macos)
else()
    set(system linux)
endif()
message(NOTICE "The packages of ${system} in ${PACKAGE_DIR}")
include("${CMAKE_CURRENT_LIST_DIR}/${system}/prove.cmake")

get_property(failures GLOBAL PROPERTY proof_failures)
if(NOT failures EQUAL 0)
    message(FATAL_ERROR "${failures} checks failed: the packages are not to be published")
endif()
message(NOTICE "The packages hold what they need and start on this machine. Not tried: the 3D view")
