# Script mode (cmake -P), the test lint.layers (tests/lint/CMakeLists.txt): checks the layers of the code, which the
# compiler cannot (one static library can include any of its own headers).
#
#   cmake -DSOURCE_DIR=<the repository> -P CheckLayers.cmake
#
# 1. The core (include/QtRocket/<subsystem>/, src/<subsystem>/): a subsystem includes only itself and the subsystems
#    before it, in the order of CLAUDE.md (src/CMakeLists.txt adds them in that order): util, unit, logging,
#    preferences, material, motor, rocket, models, mass, aero, simulation, componentanalysis, document, optimization,
#    file, figure, figure3d, plot, print, with cli (the command-line tool's commands) on top. A subsystem the order
#    does not name is a violation too: a new one is added here and in CLAUDE.md. componentanalysis/, optimization/,
#    figure/, figure3d/, plot/ and print/ may be there or not.
# 2. The GUI (gui/include/QtRocket/gui/<area>/, gui/src/<area>/): an area includes only itself and the areas before
#    it, in the order of CLAUDE.md (plan sections 9.2, 10.2, 11.2 and 13.2): util, settings, binding, widgets, plot,
#    tree, figure3d, figure, print, configdialog, dialogs, flightconfig, simulation, main, app, with gui/main.cpp on top
#    (the area figure3d, the 3D view, comes before figure, whose RocketPanel hosts it; the area print, Milestone 8,
#    paints the core's print/ into a PDF with figure/'s painter of the rocket); any subsystem of the
#    core, but never QtRocket/cli (the GUI does not link the command-line tool's library). A subdirectory belongs to
#    its area (dialogs/simulation/ is dialogs, before the area simulation), and the core's QtRocket/simulation/ is not
#    the area QtRocket/gui/simulation/, nor its QtRocket/print/ the area QtRocket/gui/print/. rocketplot's headers
#    (<rocketplot/...>) are included only in plot/: the areas after it use rocketplot through plot/'s classes. Qt's
#    PDF writer (<QPdfWriter>, qpdfwriter.h) is included only in print/, whose PdfDocument writes every PDF.
# 3. The core is Qt-free: no Qt header and no header of rocketplot (a Qt library) in include/ or src/.
# 4. In gui/: no `new` outside gui/include/QtRocket/gui/util/MakeChild.h (makeChild() and makeQtOwned() hold the
#    GUI's only `new`), no Q_SLOTS (function-pointer connect() needs none), no <windows.h> (its macros ABSOLUTE,
#    RELATIVE and ERROR clash with enum constants of the core), no .ui file (layouts are built in code), no .qrc
#    file (resources go through qt_add_resources(): a .qrc in the static library loses its files at run time), and
#    binding/ is Qt-free: no Qt header and no header of another GUI area (they all use Qt).
# 5. Everywhere: an include names its header as "QtRocket/<subsystem>/..." (or a private header beside the file), never
#    by a path of its own ("../main/MainWindow.h"), which would get past the checks above. Objective-C++ files (.mm)
#    count as sources, and their #import as an include.
# 6. The OpenGL boundary (Milestone 6), in include/, src/, gui/ and tests/: QtRocket reaches OpenGL only through Qt's
#    QOpenGLFunctions_3_2_Core (QOpenGLVersionFunctionsFactory), whose function pointers Qt resolves for the context.
#    (a) No system OpenGL header (<GL/...>, <OpenGL/...>): Qt's headers bring what is needed, per platform.
#    (b) No free OpenGL call: an identifier gl<Upper>... followed by '(' that is not a member reached with '->' or '.'
#        (`functions->glClear(...)` is one, `glClear(...)` and `::glClear(...)` are not), also with the '(' on the
#        next code line, and no address of one (`&glGetError`, `&::glGetError`; a member pointer
#        `&QOpenGLFunctions_3_2_Core::glGetError` is none). A free call is deprecated on macOS (an error under
#        -Werror) and on Windows binds opengl32.dll's OpenGL 1.1, never Qt's software OpenGL. QtRocket's own names
#        that start so are no OpenGL call: gl_allowed_names below lists them (a declaration `glMatrix() const` looks
#        like a call), and a new one is added there with what it is.
#    (c) QOpenGLWidget, QOpenGLWindow, QOpenGLContext and QOffscreenSurface (the identifiers and their headers) only in
#        the GUI area figure3d (gui/include/QtRocket/gui/figure3d/, gui/src/figure3d/) and in the tests/gui/ files
#        whose name contains "OpenGl" (the gl suites, run by the ctest gui.opengl, and their support): on the
#        offscreen platform of the other GUI tests a QOpenGLWidget warns at construction, and on macOS and Windows a
#        context cannot be made there. QSurfaceFormat and the QOpenGLFunctions classes are allowed anywhere in gui/
#        and tests/gui/.
#    (d) In those tests/gui/ files every suite (TEST, TEST_F, TEST_P, TYPED_TEST, TYPED_TEST_P) is named with
#        "OpenGl": gui.opengl selects the gl suites by their names (--gtest_filter=*OpenGl*.*), so a suite of another
#        name in such a file would run with the other GUI tests, offscreen, without OpenGL.
#    A file in which none of the words (gl<Upper>, QOpenGL, QOffscreenSurface, qopengl, qoffscreensurface, GL/,
#    OpenGL/) occurs is skipped before its lines are read, but for the files of (d): the rule reads tests/ too, about
#    600,000 lines.
# Comments and string literals do not count for the `new`, Q_SLOTS and OpenGL identifier checks. Every violation is
# listed, then the script fails.

cmake_minimum_required(VERSION 3.28)
if(NOT DEFINED SOURCE_DIR OR NOT IS_DIRECTORY "${SOURCE_DIR}")
    message(FATAL_ERROR "CheckLayers.cmake requires -DSOURCE_DIR=<the repository>")
endif()
include(${CMAKE_CURRENT_LIST_DIR}/LintSupport.cmake)

set(core_order util unit logging preferences material motor rocket models mass aero simulation componentanalysis
    document optimization file figure figure3d plot print cli)
set(gui_order util settings binding widgets plot tree figure3d figure print configdialog dialogs flightconfig simulation
    main app)
list(LENGTH gui_order gui_top)   # gui/main.cpp, above every area

set(violations "")
set(checked 0)

# Appends "<file>:<line>: <text>" to the violations of the caller.
function(add_violation file line text)
    file(RELATIVE_PATH relative "${SOURCE_DIR}" "${file}")
    set(violations "${violations}  ${relative}:${line}: ${text}\n" PARENT_SCOPE)
endfunction()

# Rule 6, the OpenGL boundary. gl_allowed_names: QtRocket's own identifiers that start like an OpenGL function and are
# none: Transformation::glMatrix() (util/Transformation.h, Java's Transformation.getGLMatrix(): the matrix in OpenGL's
# column-major order, plain data).
set(gl_allowed_names glMatrix)
string(REPLACE ";" "|" gl_allowed_pattern "${gl_allowed_names}")
# The words that make a file a candidate for the rule: gl<Upper> and these (the system headers' directories in any
# case, as the file systems of Windows and macOS find <gl/gl.h> too; "GL/" is also in "OpenGL/").
set(gl_candidate_words QOpenGL QOffscreenSurface qopengl qoffscreensurface GL/ gl/ Gl/ gL/)
set(gl_widget_pattern
    "(^|[^A-Za-z0-9_])(QOpenGLWidget|QOpenGLWindow|QOpenGLContext|QOffscreenSurface)([^A-Za-z0-9_]|$)")
set(gl_widget_header_pattern "(^|/)(qopenglwidget|qopenglwindow|qopenglcontext|qoffscreensurface)(\\.h)?$")
string(CONCAT gl_widget_text "only the GUI area figure3d and the gl suites (tests/gui/ files named *OpenGl*) make "
    "OpenGL widgets, windows, contexts and surfaces: an offscreen QOpenGLWidget warns, which fails a GUI test")
set(gl_header_text "a system OpenGL header: QtRocket reaches OpenGL only through Qt's QOpenGLFunctions_3_2_Core")
string(CONCAT gl_suite_text "a suite in a gl suites' file (tests/gui/, named *OpenGl*) needs OpenGl in its name: "
    "the ctest gui.opengl runs only the suites so named, and any other runs offscreen without OpenGL")
set(gl_suite_pattern
    "(^|[^A-Za-z0-9_])(TEST|TEST_F|TEST_P|TYPED_TEST|TYPED_TEST_P)[ \t]*\\([ \t]*([A-Za-z_][A-Za-z0-9_]*)")

# gl_free_call_text(<out_var> <name>): the violation of a free call of the OpenGL function <name>.
function(gl_free_call_text out_var name)
    string(CONCAT text "${name}(): a free OpenGL call: QtRocket calls OpenGL only through "
        "QOpenGLFunctions_3_2_Core (functions->${name}(...)); a name of its own that starts so goes into "
        "gl_allowed_names (cmake/CheckLayers.cmake)")
    set(${out_var} "${text}" PARENT_SCOPE)
endfunction()

# is_gl_candidate(<out_var> <text>): TRUE when the text holds a word of rule 6. Literal searches and one regular
# expression that starts with a literal, which CMake's regular expressions find fast: the lint reads every file.
function(is_gl_candidate out_var text)
    foreach(word IN LISTS gl_candidate_words)
        string(FIND "${text}" "${word}" position)
        if(NOT position EQUAL -1)
            set(${out_var} TRUE PARENT_SCOPE)
            return()
        endif()
    endforeach()
    if(text MATCHES "gl[A-Z]")
        set(${out_var} TRUE PARENT_SCOPE)
    else()
        set(${out_var} FALSE PARENT_SCOPE)
    endif()
endfunction()

# is_gl_suite_file(<out_var> <file>): TRUE for a file of the gl suites (rule 6 (c) and (d)): tests/gui/, named *OpenGl*.
function(is_gl_suite_file out_var file)
    file(RELATIVE_PATH relative "${SOURCE_DIR}" "${file}")
    get_filename_component(name "${file}" NAME)
    if(relative MATCHES "^tests/gui/" AND name MATCHES "OpenGl")
        set(${out_var} TRUE PARENT_SCOPE)
    else()
        set(${out_var} FALSE PARENT_SCOPE)
    endif()
endfunction()

# check_gl_boundary(<file> <lines>): rule 6 on the lines of one file (as qtrocket_lint_read_lines() gives them), its
# violations added to the caller's.
function(check_gl_boundary file lines)
    is_gl_suite_file(gl_suite_file "${file}")
    if(NOT gl_suite_file)
        is_gl_candidate(candidate "${lines}")
        if(NOT candidate)
            return()
        endif()
    endif()
    file(RELATIVE_PATH relative "${SOURCE_DIR}" "${file}")
    set(widgets_allowed ${gl_suite_file})
    if(relative MATCHES "^gui/(include/QtRocket/gui|src)/figure3d/")
        set(widgets_allowed TRUE)
    endif()
    set(number 0)
    set(in_comment FALSE)
    set(member_pending FALSE)   # the code of the line before ends with '->' or '.'
    set(split_name "")          # the code of the line before ends with the name of an OpenGL function
    foreach(line IN LISTS lines)
        math(EXPR number "${number} + 1")
        qtrocket_lint_include(path "${line}")
        qtrocket_lint_strip_line(line in_comment)
        if(NOT path STREQUAL "")
            string(REPLACE "${qtrocket_lint_backslash}" "/" lower_path "${path}")
            string(TOLOWER "${lower_path}" lower_path)
            qtrocket_lint_unescape(shown "${path}")
            if(lower_path MATCHES "^(gl|opengl)/")
                add_violation("${file}" ${number} "<${shown}>: ${gl_header_text}")
            elseif(NOT widgets_allowed AND lower_path MATCHES "${gl_widget_header_pattern}")
                add_violation("${file}" ${number} "<${shown}>: ${gl_widget_text}")
            endif()
            set(member_pending FALSE)
            set(split_name "")
            continue()
        endif()
        if(NOT widgets_allowed AND line MATCHES "${gl_widget_pattern}")
            add_violation("${file}" ${number} "${CMAKE_MATCH_2}: ${gl_widget_text}")
        endif()
        if(gl_suite_file)
            # Nested: a second MATCHES in the same if() would clear the suite's CMAKE_MATCH_3.
            if(line MATCHES "${gl_suite_pattern}")
                set(suite "${CMAKE_MATCH_3}")
                if(NOT suite MATCHES "OpenGl")
                    add_violation("${file}" ${number} "${suite}: ${gl_suite_text}")
                endif()
            endif()
        endif()
        # The '(' of a call whose name ended the code line before (empty lines between).
        if(NOT split_name STREQUAL "")
            if(line MATCHES "^[ \t]*\\(")
                gl_free_call_text(text "${split_name}")
                add_violation("${file}" ${split_number} "${text}")
                set(split_name "")
            elseif(NOT line MATCHES "^[ \t]*$")
                set(split_name "")
            endif()
        endif()
        if(line MATCHES "gl[A-Z]")
            # A member reached with '->' or '.' (also at the end of the line before) and QtRocket's own names are no
            # free calls: they are renamed before the search.
            if(member_pending)
                string(REGEX REPLACE "^([ \t]*)gl([A-Z])" "\\1member_\\2" line "${line}")
            endif()
            string(REGEX REPLACE "(->|\\.)([ \t]*)gl([A-Z])" "\\1\\2member_\\3" line "${line}")
            string(REGEX REPLACE "(^|[^A-Za-z0-9_])(${gl_allowed_pattern})([^A-Za-z0-9_]|$)" "\\1allowed_\\2\\3"
                   line "${line}")
            if(line MATCHES "(^|[^A-Za-z0-9_])(gl[A-Z][A-Za-z0-9_]*)[ \t]*\\(")
                gl_free_call_text(text "${CMAKE_MATCH_2}")
                add_violation("${file}" ${number} "${text}")
            elseif(line MATCHES "(^|[^&])&(::[ \t]*)?(gl[A-Z][A-Za-z0-9_]*)")
                string(CONCAT text "&${CMAKE_MATCH_3}: the address of a free OpenGL function: QtRocket calls OpenGL "
                    "only through QOpenGLFunctions_3_2_Core (its members)")
                add_violation("${file}" ${number} "${text}")
            endif()
            if(line MATCHES "(^|[^A-Za-z0-9_])(gl[A-Z][A-Za-z0-9_]*)[ \t]*$")
                set(split_name "${CMAKE_MATCH_2}")
                set(split_number ${number})
            endif()
        endif()
        set(member_pending FALSE)
        if(line MATCHES "(->|\\.)[ \t]*$")
            set(member_pending TRUE)
        endif()
    endforeach()
    set(violations "${violations}" PARENT_SCOPE)
endfunction()

# The core: its include order and no Qt.
qtrocket_lint_sources(core_files "${SOURCE_DIR}/include" "${SOURCE_DIR}/src")
foreach(file IN LISTS core_files)
    file(RELATIVE_PATH relative "${SOURCE_DIR}" "${file}")
    # Two tests, not one with OR: CMake evaluates both sides, and the second MATCHES clears CMAKE_MATCH_1.
    if(relative MATCHES "^include/QtRocket/([^/]+)/")
        set(layer "${CMAKE_MATCH_1}")
    elseif(relative MATCHES "^src/([^/]+)/")
        set(layer "${CMAKE_MATCH_1}")
    else()
        add_violation("${file}" 1 "a source outside the subsystems of the core")
        continue()
    endif()
    list(FIND core_order "${layer}" layer_index)
    if(layer_index EQUAL -1)
        add_violation("${file}" 1 "'${layer}' is not a subsystem of the core's layer order (cmake/CheckLayers.cmake, CLAUDE.md)")
        continue()
    endif()
    math(EXPR checked "${checked} + 1")
    qtrocket_lint_read_lines(lines "${file}")
    check_gl_boundary("${file}" "${lines}")
    set(number 0)
    foreach(line IN LISTS lines)
        math(EXPR number "${number} + 1")
        qtrocket_lint_include(path "${line}" quoted)
        if(path STREQUAL "")
            continue()
        endif()
        qtrocket_lint_include_path_problem(problem "${file}" "${path}" ${quoted})
        qtrocket_lint_is_qt_include(qt "${path}")
        qtrocket_lint_is_rocketplot_include(rocketplot "${path}")
        if(NOT problem STREQUAL "")
            qtrocket_lint_unescape(shown "${path}")
            add_violation("${file}" ${number} "\"${shown}\": ${problem}")
        elseif(qt)
            add_violation("${file}" ${number} "the core includes the Qt header <${path}>: the core is Qt-free")
        elseif(rocketplot)
            add_violation("${file}" ${number} "the core includes rocketplot's header <${path}>: the core is Qt-free")
        elseif(path MATCHES "^QtRocket/gui/")
            add_violation("${file}" ${number} "the core includes the GUI header \"${path}\"")
        elseif(path MATCHES "^QtRocket/([^/]+)/")
            set(included "${CMAKE_MATCH_1}")
            list(FIND core_order "${included}" included_index)
            if(included_index EQUAL -1)
                add_violation("${file}" ${number} "\"${path}\": '${included}' is not a subsystem of the core's layer order")
            elseif(included_index GREATER layer_index)
                add_violation("${file}" ${number}
                    "${layer} includes ${included} (\"${path}\"), which comes after it in the core's layer order")
            endif()
        endif()
    endforeach()
endforeach()

# The GUI: its area order, binding/ Qt-free, and the rules of gui/.
set(gui_dir "${SOURCE_DIR}/gui")
qtrocket_lint_sources(gui_files "${gui_dir}")
foreach(file IN LISTS gui_files)
    file(RELATIVE_PATH relative "${gui_dir}" "${file}")
    set(area "")
    if(relative MATCHES "^include/QtRocket/gui/([^/]+)/")
        set(area "${CMAKE_MATCH_1}")
    elseif(relative MATCHES "^src/([^/]+)/")
        set(area "${CMAKE_MATCH_1}")
    endif()
    if(NOT area STREQUAL "")
        list(FIND gui_order "${area}" area_index)
        if(area_index EQUAL -1)
            add_violation("${file}" 1 "'${area}' is not an area of the GUI's layer order (cmake/CheckLayers.cmake, CLAUDE.md)")
            continue()
        endif()
    elseif(relative MATCHES "^[^/]+$")
        set(area "the application")
        set(area_index ${gui_top})
    else()
        add_violation("${file}" 1 "a GUI source outside the areas (gui/include/QtRocket/gui/<area>/, gui/src/<area>/)")
        continue()
    endif()
    math(EXPR checked "${checked} + 1")
    set(make_child FALSE)
    if(relative STREQUAL "include/QtRocket/gui/util/MakeChild.h")
        set(make_child TRUE)
    endif()
    qtrocket_lint_read_lines(lines "${file}")
    check_gl_boundary("${file}" "${lines}")
    set(number 0)
    set(in_comment FALSE)
    foreach(line IN LISTS lines)
        math(EXPR number "${number} + 1")
        qtrocket_lint_include(path "${line}" quoted)
        if(NOT path STREQUAL "")
            qtrocket_lint_include_path_problem(problem "${file}" "${path}" ${quoted})
            qtrocket_lint_is_qt_include(qt "${path}")
            qtrocket_lint_is_rocketplot_include(rocketplot "${path}")
            string(TOLOWER "${path}" lower_path)
            if(NOT problem STREQUAL "")
                qtrocket_lint_unescape(shown "${path}")
                add_violation("${file}" ${number} "\"${shown}\": ${problem}")
            elseif(lower_path STREQUAL "windows.h" OR lower_path STREQUAL "qt_windows.h")
                add_violation("${file}" ${number}
                    "<${path}>: its macros (ABSOLUTE, RELATIVE, ERROR, ...) clash with enum constants of the core")
            elseif(rocketplot AND NOT area STREQUAL "plot")
                add_violation("${file}" ${number}
                    "<${path}>: rocketplot's headers are included only in plot/ (the other areas use its classes)")
            elseif(lower_path MATCHES "(^|/)qpdfwriter(\\.h)?$" AND NOT area STREQUAL "print")
                add_violation("${file}" ${number}
                    "<${path}>: a PDF is written only by the area print (print/PdfDocument)")
            elseif(qt AND area STREQUAL "binding")
                add_violation("${file}" ${number} "binding/ includes the Qt header <${path}>: binding/ is Qt-free")
            elseif(path MATCHES "^QtRocket/cli/")
                add_violation("${file}" ${number}
                    "the GUI includes \"${path}\": it does not use the command-line tool's library")
            elseif(path MATCHES "^QtRocket/gui/([^/]+)/")
                set(included "${CMAKE_MATCH_1}")
                list(FIND gui_order "${included}" included_index)
                if(included_index EQUAL -1)
                    add_violation("${file}" ${number} "\"${path}\": '${included}' is not an area of the GUI's layer order")
                elseif(area STREQUAL "binding" AND NOT included STREQUAL "binding")
                    add_violation("${file}" ${number}
                        "binding/ includes \"${path}\": binding/ is Qt-free and includes no other GUI area")
                elseif(included_index GREATER area_index)
                    add_violation("${file}" ${number}
                        "${area} includes ${included} (\"${path}\"), which comes after it in the GUI's layer order")
                endif()
            elseif(path MATCHES "^QtRocket/([^/]+)/")
                list(FIND core_order "${CMAKE_MATCH_1}" included_index)
                if(included_index EQUAL -1)
                    add_violation("${file}" ${number} "\"${path}\": '${CMAKE_MATCH_1}' is not a subsystem of the core")
                endif()
            endif()
        endif()
        qtrocket_lint_strip_line(line in_comment)
        if(NOT make_child AND line MATCHES "(^|[^A-Za-z0-9_])new([^A-Za-z0-9_]|$)")
            add_violation("${file}" ${number} "`new`: a parented QObject is made with makeChild() (util/MakeChild.h)")
        endif()
        if(line MATCHES "(^|[^A-Za-z0-9_])Q_SLOTS([^A-Za-z0-9_]|$)")
            add_violation("${file}" ${number} "Q_SLOTS: connect() takes member function pointers and lambdas")
        endif()
    endforeach()
endforeach()

# In any case: file systems that ignore it (Windows, macOS) would take Preferences.UI for a .ui file.
file(GLOB_RECURSE gui_tree_files LIST_DIRECTORIES false "${gui_dir}/*")
list(SORT gui_tree_files)
foreach(file IN LISTS gui_tree_files)
    string(TOLOWER "${file}" lower_file)
    if(lower_file MATCHES "\\.ui$")
        add_violation("${file}" 1 "a .ui file: layouts are built in code")
    elseif(lower_file MATCHES "\\.qrc$")
        add_violation("${file}" 1 "a .qrc file: resources go through qt_add_resources() (gui/resources/CMakeLists.txt)")
    endif()
endforeach()

# Rule 6 in tests/ too (the other rules are the code's). A file without a word of the rule is read once, whole, and
# skipped (but a gl suites' file, for (d)); only the others are read line by line.
qtrocket_lint_sources(test_files "${SOURCE_DIR}/tests")
list(LENGTH test_files tests_checked)
foreach(file IN LISTS test_files)
    is_gl_suite_file(candidate "${file}")
    if(NOT candidate)
        file(READ "${file}" text)
        is_gl_candidate(candidate "${text}")
    endif()
    if(candidate)
        qtrocket_lint_read_lines(lines "${file}")
        check_gl_boundary("${file}" "${lines}")
    endif()
endforeach()

if(NOT violations STREQUAL "")
    message("${violations}")
    message(FATAL_ERROR "lint.layers: the layers are broken (the list above, cmake/CheckLayers.cmake says the rules)")
endif()
message(STATUS "lint.layers: ${checked} files checked, the layers hold; with ${tests_checked} files of tests/, so "
               "does the OpenGL boundary")
