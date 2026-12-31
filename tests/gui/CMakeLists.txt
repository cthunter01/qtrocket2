# QtRocket_gui_tests: every test of the GUI (gui/), one GoogleTest executable with its own main()
# (GuiTestMain.cpp: one QApplication, offscreen). QtTest is linked for its helpers only (QTest::mouseClick,
# QTest::keyClicks, QSignalSpy, QTest::qWaitFor, QAbstractItemModelTester in its Warning mode); its assertion macros
# pass silently outside QtTest's own runner, so lint.no-qttest-macros rejects them here. The test support of the
# core (QtRocket_test_support: the test rockets and documents, the golden data, ...) is linked too. The tests of an
# area are in <area>/, added by <area>/CMakeLists.txt, the exit suites of Milestone 2 (plan section 9.5) in exit/;
# the test support of the GUI tests is here.
add_executable(QtRocket_gui_tests
    CustomExpressionColumnChecks.cpp
    DesignTextChecks.cpp
    DesignTextChecksTests.cpp
    ExpectedQtMessage.cpp
    ExpectedQtMessageTests.cpp
    ForwardingUserPromptsTests.cpp
    FrameCoverage.cpp
    FrameCoverageTests.cpp
    gui_test_environment_tests.cpp
    GuiTestMain.cpp
    GuiTestSupport.cpp
    GuiTestSupportTests.cpp
    HeadlessView3DBackend.cpp
    HeadlessView3DBackendTests.cpp
    HeadlessView3DSurface.cpp
    HeadlessView3DSurfaceTests.cpp
    HookedUserPrompts.cpp
    HookedUserPromptsTests.cpp
    ImageReadback.cpp
    ImageReadbackTests.cpp
    ManualDecalFileWatcher.cpp
    ManualDecalFileWatcherTests.cpp
    ManualSimulationExecutor.cpp
    ManualSimulationExecutorTests.cpp
    NextModalDialog.cpp
    OpenGlTestSupport.cpp
    RecordingExternalLauncher.cpp
    RecordingExternalLauncherTests.cpp
    RecordingGuardHook.cpp
    RecordingPreferencesOpener.cpp
    RecordingPreferencesOpenerTests.cpp
    RecordingSimulationDialogs.cpp
    RecordingSimulationDialogsTests.cpp
    RecordingThemeController.cpp
    RecordingThemeControllerTests.cpp
    SavedPreviewChecks.cpp
    SavedPreviewChecksTests.cpp
    ScopedApplicationPalette.cpp
    ScriptedUserPrompts.cpp
    ScriptedUserPromptsTests.cpp
    SimulationRunTestSupport.cpp
    TestGuiServices.cpp
    TestGuiServicesTests.cpp
    UrlHandlerBackstop.cpp
    # A Q_OBJECT header (its handler is called by name): AUTOMOC reads the headers it is given.
    UrlHandlerBackstop.h
)
add_subdirectory(util)
add_subdirectory(settings)
add_subdirectory(binding)
add_subdirectory(widgets)
add_subdirectory(plot)
add_subdirectory(tree)
add_subdirectory(figure3d)
add_subdirectory(figure)
add_subdirectory(print)
add_subdirectory(configdialog)
add_subdirectory(dialogs)
add_subdirectory(flightconfig)
add_subdirectory(simulation)
add_subdirectory(main)
add_subdirectory(app)
add_subdirectory(exit)
target_include_directories(QtRocket_gui_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# GTest::gtest, not gtest_main: main() is GuiTestMain.cpp. GTest::gmock for GoogleMock's matchers.
target_link_libraries(QtRocket_gui_tests PRIVATE QtRocket::gui QtRocket_test_support Qt6::Test GTest::gtest
    GTest::gmock)
add_dependencies(QtRocket_gui_tests QtRocket_data)
QtRocket_configure_qt_target(QtRocket_gui_tests)
# The area lists above add the tests: AUTOMOC must notice when one of them changes.
QtRocket_automoc_follows_sources(QtRocket_gui_tests)

include(GoogleTest)
# As tests/core: listed when ctest runs (PRE_TEST), a generous listing timeout, and the label golden on the suites
# whose name contains "Golden" (the comparisons with OpenRocket's reference). Every test also gets the label gui and
# the offscreen platform (main() picks it as well when the variable is unset: the listing run gets no ENVIRONMENT).
# The label gui is this directory's (the LABELS directory property, which ctest gives every test of the directory,
# the discovered ones included): a list given to gtest_discover_tests' PROPERTIES loses its escaped ";" on the way
# into the generated test file, so that LABELS "gui;golden" became the label gui alone and a property named golden.
set_property(DIRECTORY PROPERTY LABELS gui)
# The suites that run simulations on threads of their own (the application's executor, the run dialog over it) carry
# a TIMEOUT, as the core's threaded suites do (tests/core/CMakeLists.txt): their waits have safety nets, and a defect
# that breaks them fails the test instead of hanging ctest.
string(CONCAT QTROCKET_GUI_THREADED_SUITES
    "BackgroundSimulationThreadsTest.*:PollingSimulationExecutorTest.*:SimulationRunDialogThreadsTest.*"
    ":SimulationWindowIntegrationThreadsTest.*"
    ":OpenDesignsFlightBlockThreadsTest.*"
    ":OptimizationWorkerThreadsTest.*"
    ":LandingDispersionDialogThreadsTest.*"
    ":MonteCarloReportRunDialogThreadsTest.*"
    ":OptimizerFlightGoalThreadsTest.*")
# The gl suites (Milestone 6, plan section 13.6, O-M6-14): the suites whose name contains OpenGl (<Class>OpenGl, an
# alias of the fixture OpenGlTest of OpenGlTestSupport.h, in a file whose name contains OpenGl; no other suite's name
# does), the only GUI tests that make an OpenGL context. The discovered tests leave them out: they run in the one test
# gui.opengl below, in one process (each context starts llvmpipe's threads, one per CPU, and xvfb-run takes seconds).
set(QTROCKET_GUI_OPENGL_SUITES "*OpenGl*.*")
gtest_discover_tests(QtRocket_gui_tests DISCOVERY_MODE PRE_TEST DISCOVERY_TIMEOUT 60
    TEST_FILTER "-*Golden*.*:WidgetFileDialogTest.*:${QTROCKET_GUI_THREADED_SUITES}:${QTROCKET_GUI_OPENGL_SUITES}"
    PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
gtest_discover_tests(QtRocket_gui_tests DISCOVERY_MODE PRE_TEST DISCOVERY_TIMEOUT 60
    TEST_FILTER "${QTROCKET_GUI_THREADED_SUITES}"
    PROPERTIES TIMEOUT 600 ENVIRONMENT QT_QPA_PLATFORM=offscreen)
# The exit suite SimulationPlotPresetsGolden (dialogs/plot/simulation_plot_presets_golden_tests.cpp: every stored
# flight of the examples with every preset plot, 486 tests) runs as one test of ctest, in one process: in a process of
# its own each of them would read the motor database, the plot goldens and its example again (some seconds under the
# sanitizers for a plot of a tenth of one), where one process loads each example once. It fails when its filter selects
# no test (the suite renamed, say): GoogleTest then prints "Running 0 tests" and exits 0, which FAIL_REGULAR_EXPRESSION
# turns into a failure (the exit code still counts). GoogleTest's --gtest_fail_if_no_test_selected is newer than the
# GoogleTest an installed package may hold (Dependencies.cmake's FIND_PACKAGE_ARGS), and an older GoogleTest takes an
# unknown --gtest_ flag for --help and passes without running a test.
set(QTROCKET_GUI_ONE_PROCESS_SUITE "StoredSimulations/SimulationPlotPresetsGolden")
gtest_discover_tests(QtRocket_gui_tests DISCOVERY_MODE PRE_TEST DISCOVERY_TIMEOUT 60
    TEST_FILTER "*Golden*.*-${QTROCKET_GUI_ONE_PROCESS_SUITE}.*:${QTROCKET_GUI_OPENGL_SUITES}"
    PROPERTIES LABELS golden ENVIRONMENT QT_QPA_PLATFORM=offscreen)
add_test(NAME ${QTROCKET_GUI_ONE_PROCESS_SUITE}
    COMMAND QtRocket_gui_tests "--gtest_filter=${QTROCKET_GUI_ONE_PROCESS_SUITE}.*")
set_tests_properties(${QTROCKET_GUI_ONE_PROCESS_SUITE} PROPERTIES LABELS "gui;golden" TIMEOUT 1500
    FAIL_REGULAR_EXPRESSION "Running 0 tests" ENVIRONMENT QT_QPA_PLATFORM=offscreen)
# The tests that show Qt's own file dialog run one at a time. QFileDialog keeps its history and last directory in the
# native settings (QSettings(UserScope, "QtProject")), which QSettings::setPath() redirects to main()'s temporary
# directory only where the native format is an INI file: on Windows (the registry) and macOS (CFPreferences) one test
# process's dialog watches the temporary directory of another, and Windows warns when that one removes it
# ("QFileSystemWatcher: FindNextChangeNotification failed ... Access is denied", CI 40317068427).
gtest_discover_tests(QtRocket_gui_tests DISCOVERY_MODE PRE_TEST DISCOVERY_TIMEOUT 60
    TEST_FILTER "WidgetFileDialogTest.*"
    PROPERTIES RESOURCE_LOCK qt_file_dialog_settings ENVIRONMENT QT_QPA_PLATFORM=offscreen)
# gui.opengl: every gl suite, in one process with QTROCKET_TEST_OPENGL set (GuiTestMain.cpp then keeps the display and
# unsets the desktop session's variables), when QTROCKET_OPENGL_TESTS is on (CMakeLists.txt). Per platform:
# - Linux: under xvfb-run (Xvfb's OpenGL is Mesa's llvmpipe), on the Qt platform QTROCKET_OPENGL_TEST_PLATFORM names:
#   offscreen by default (its GLX gives a compatibility profile whatever is asked for, and is clean under ASan and,
#   with llvmpipe on one thread, TSan), xcb in the presets ci-gcc and ci-clang (a real core profile, so that a mistake
#   of the core profile shows on Linux too; under ASan libxkbcommon-x11 trips strict_string_checks, under TSan Qt's own
#   threads race). Without xvfb-run the test is not added, unless QTROCKET_REQUIRE_OPENGL is set in the configure's
#   environment (Linux CI): then the configure fails, so that CI never passes without OpenGL. Under TSan
#   (QTROCKET_SANITIZERS thread) llvmpipe rasterises on the calling thread (LP_NUM_THREADS=0): its worker threads race
#   inside Mesa (26.2.4: the main thread destroys a fence's mutex that a worker has just unlocked, ordered by a futex
#   in the uninstrumented libgallium that TSan cannot see; the smoke suite's resolves and mipmaps meet it), and
#   QtRocket's OpenGL runs on the GUI thread alone, so that nothing of QtRocket's is left unchecked.
# - macOS: on cocoa, with Apple's software renderer (QTROCKET_TEST_SOFTWARE_OPENGL: Qt::AA_UseSoftwareOpenGL).
# - Windows: on the windows platform, with Qt's software OpenGL (QT_OPENGL=software: Mesa's opengl32sw.dll from Qt's
#   bin, Qt's archive opengl32sw), Mesa 11.2.2 in Qt 6.12.1 as in 6.8.3, which gives OpenGL 3.0 without the core
#   profile: the suites skip (seen with Qt 6.8.3), and CI's Windows job turns QTROCKET_OPENGL_TESTS off.
# Without a context of OpenGL 3.2 with the core profile the suites skip, and fail where QTROCKET_REQUIRE_OPENGL is set
# in the test's environment (OpenGlTest). The test fails too when its filter selects no test ("Running 0 tests", as
# the one-process suite above). Labels gui and gl: -L gl selects it, -LE gl leaves it out.
if(QTROCKET_OPENGL_TESTS)
    set(gui_opengl_runner "")
    set(gui_opengl_environment QTROCKET_TEST_OPENGL=1)
    set(gui_opengl_added ON)
    if(APPLE)
        list(APPEND gui_opengl_environment QT_QPA_PLATFORM=cocoa QTROCKET_TEST_SOFTWARE_OPENGL=1)
    elseif(WIN32)
        list(APPEND gui_opengl_environment QT_QPA_PLATFORM=windows QT_OPENGL=software)
    else()
        find_program(QTROCKET_XVFB_RUN xvfb-run)
        if(QTROCKET_XVFB_RUN)
            set(gui_opengl_runner ${QTROCKET_XVFB_RUN} -a -s "-screen 0 1280x1024x24")
            list(APPEND gui_opengl_environment QT_QPA_PLATFORM=${QTROCKET_OPENGL_TEST_PLATFORM})
            if("thread" IN_LIST QTROCKET_SANITIZERS)
                list(APPEND gui_opengl_environment LP_NUM_THREADS=0)
            endif()
        elseif(DEFINED ENV{QTROCKET_REQUIRE_OPENGL})
            message(FATAL_ERROR "QTROCKET_REQUIRE_OPENGL is set, but there is no xvfb-run to run gui.opengl under "
                "(the gl suites need an X server: Xvfb)")
        else()
            set(gui_opengl_added OFF)
            message(STATUS "No xvfb-run: no ctest gui.opengl (the gl suites need an X server: install Xvfb)")
        endif()
    endif()
    if(gui_opengl_added)
        add_test(NAME gui.opengl
            COMMAND ${gui_opengl_runner} $<TARGET_FILE:QtRocket_gui_tests>
                "--gtest_filter=${QTROCKET_GUI_OPENGL_SUITES}")
        set_tests_properties(gui.opengl PROPERTIES LABELS "gui;gl" TIMEOUT 1500
            FAIL_REGULAR_EXPRESSION "Running 0 tests" ENVIRONMENT "${gui_opengl_environment}")
    endif()
endif()

# The application run as a program (smoke tests, labels gui and lint), through the runner of the command-line tool's
# tests (tests/core/cli/RunCli.cmake). Nothing may reach the standard error: QT_FORCE_STDERR_LOGGING sends Qt's
# messages there on every platform (without it they go to the system's log where there is no terminal: journald on
# Linux, the debugger's output on Windows), so a Qt warning of the program fails these tests.
set(gui_program_environment QT_FORCE_STDERR_LOGGING=1)
# QtRocket --version prints its version and exits 0, before any platform is loaded: the platform named here does
# not exist, and loading it would end the program (so the options also work without a display).
string(REPLACE "." "\\." gui_version_pattern "${PROJECT_VERSION}")
add_test(NAME gui.version
    COMMAND ${CMAKE_COMMAND}
        "-DCLI=$<TARGET_FILE:QtRocket>"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/work/version"
        "-DEXPECT_EXIT=0"
        "-DARGS=--version"
        "-DEXPECT_STDOUT=^QtRocket ${gui_version_pattern}\\n$"
        "-DEXPECT_EMPTY_STDERR=ON"
        -P "${PROJECT_SOURCE_DIR}/tests/core/cli/RunCli.cmake")
set_tests_properties(gui.version PROPERTIES LABELS "gui;lint" TIMEOUT 300
    ENVIRONMENT "${gui_program_environment};QT_QPA_PLATFORM=no-such-platform")
# QtRocket --help names the options and the design files to open, before any platform is loaded too.
add_test(NAME gui.help
    COMMAND ${CMAKE_COMMAND}
        "-DCLI=$<TARGET_FILE:QtRocket>"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/work/help"
        "-DEXPECT_EXIT=0"
        "-DARGS=--help"
        "-DEXPECT_STDOUT=\\[file\\.\\.\\.\\]|--version|Design files to open\\."
        "-DEXPECT_EMPTY_STDERR=ON"
        -P "${PROJECT_SOURCE_DIR}/tests/core/cli/RunCli.cmake")
set_tests_properties(gui.help PROPERTIES LABELS "gui;lint" TIMEOUT 300
    ENVIRONMENT "${gui_program_environment};QT_QPA_PLATFORM=no-such-platform")
# The application started and quit, through three test hooks of the program (gui/main.cpp), offscreen: it makes
# its services, opens the window of a New design, quits as File > Quit does as soon as its event loop runs, and exits
# with 0 and nothing on the standard error (under the asan preset: no report of the sanitizers either). Its
# preferences go into the test's work directory, never into the user's, and hold what every start stores (the default
# component materials); so does the user's data directory, where the start makes the default directories of the
# user's thrust curves and component presets (user/ThrustCurves, user/Components). As GuiTestMain.cpp sets them up
# for the GUI's tests: Qt paints on the GUI thread only (QT_NO_GUI_THREADPOOL: ThreadSanitizer cannot see the locking
# of Qt's own painting threads in an uninstrumented Qt), and the offscreen platform's fonts: on Windows it reads them
# from QT_QPA_FONTDIR only (Qt's packages have no lib/fonts, of which it warns), and on macOS its font family "Sans
# Serif" does not exist, of which Qt's font database warns once (the category is off).
set(gui_start_directory ${CMAKE_CURRENT_BINARY_DIR}/work/start)
set(gui_start_environment ${gui_program_environment} QT_QPA_PLATFORM=offscreen QT_NO_GUI_THREADPOOL=1
    QTROCKET_TEST_QUIT_AFTER_START=1 QTROCKET_TEST_SETTINGS_DIRECTORY=${gui_start_directory}/settings
    QTROCKET_TEST_USER_DATA_DIRECTORY=${gui_start_directory}/user)
if(WIN32)
    set(gui_windows_directory "$ENV{WINDIR}")
    if(gui_windows_directory STREQUAL "")
        set(gui_windows_directory "C:/Windows")
    endif()
    file(TO_CMAKE_PATH "${gui_windows_directory}/Fonts" gui_font_directory)
    list(APPEND gui_start_environment "QT_QPA_FONTDIR=${gui_font_directory}")
elseif(APPLE)
    list(APPEND gui_start_environment "QT_LOGGING_RULES=qt.qpa.fonts.warning=false")
endif()
add_test(NAME gui.start
    COMMAND ${CMAKE_COMMAND}
        "-DCLI=$<TARGET_FILE:QtRocket>"
        "-DWORK_DIR=${gui_start_directory}"
        "-DEXPECT_EXIT=0"
        "-DEXPECT_EMPTY_STDERR=ON"
        "-DEXPECT_FILE=settings/QtRocket/QtRocket.ini"
        "-DEXPECT_FILE_CONTENT=\\[componentMaterials\\]|FinSet=BULK.Balsa|NoseCone=BULK.Polystyrene"
        "-DEXPECT_DIRECTORIES=user/ThrustCurves|user/Components"
        -P "${PROJECT_SOURCE_DIR}/tests/core/cli/RunCli.cmake")
set_tests_properties(gui.start PROPERTIES LABELS "gui;lint" TIMEOUT 300 ENVIRONMENT "${gui_start_environment}")
# The same start over a preferences file that holds the UI page's values (Milestone 5): the UI scale 1.5 over the
# environment's QT_SCALE_FACTOR of 2, the font size and the dark theme, which the offscreen platform shows as the
# fallback (Fusion with QtRocket's dark palette). The start reads and keeps them: nothing on the standard error, and
# the file keeps the values (RunGuiStart.cmake writes it first: RunCli.cmake empties the work directory). What the
# program makes of them shows only inside it, so the factor (3 here) and its restore after the QApplication are
# ScaleFactorEnvironmentTests', the theme and the font size ApplicationThemeTests'.
set(gui_scaled_directory ${CMAKE_CURRENT_BINARY_DIR}/work/start-scaled)
set(gui_scaled_settings_directory ${CMAKE_CURRENT_BINARY_DIR}/work/start-scaled-settings)
set(gui_scaled_environment ${gui_start_environment})
list(FILTER gui_scaled_environment EXCLUDE REGEX "^QTROCKET_TEST_(SETTINGS|USER_DATA)_DIRECTORY=")
list(APPEND gui_scaled_environment QT_SCALE_FACTOR=2 QTROCKET_TEST_SETTINGS_DIRECTORY=${gui_scaled_settings_directory}
    QTROCKET_TEST_USER_DATA_DIRECTORY=${gui_scaled_directory}/user)
add_test(NAME gui.start-scaled
    COMMAND ${CMAKE_COMMAND}
        "-DRUN_CLI=${PROJECT_SOURCE_DIR}/tests/core/cli/RunCli.cmake"
        "-DSETTINGS_DIR=${gui_scaled_settings_directory}"
        "-DSETTINGS_LINES=UIScaling=1.5|UIFontSize=14|UITheme=DARK"
        "-DEXPECT_SETTINGS=UIScaling=1.5|UIFontSize=14|UITheme=DARK|NoseCone=BULK.Polystyrene"
        "-DCLI=$<TARGET_FILE:QtRocket>"
        "-DWORK_DIR=${gui_scaled_directory}"
        "-DEXPECT_EXIT=0"
        "-DEXPECT_EMPTY_STDERR=ON"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/RunGuiStart.cmake")
set_tests_properties(gui.start-scaled PROPERTIES LABELS "gui;lint" TIMEOUT 300
    ENVIRONMENT "${gui_scaled_environment}")
# The same start without the hook of the user's data directory, which is then where the platform puts it: on Linux,
# under XDG_DATA_HOME (here in the test's work directory), QtRocket/ThrustCurves and QtRocket/Components (macOS and
# Windows have no variable that moves it).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(gui_data_home_directory ${CMAKE_CURRENT_BINARY_DIR}/work/start-data-home)
    set(gui_data_home_environment ${gui_program_environment} QT_QPA_PLATFORM=offscreen QT_NO_GUI_THREADPOOL=1
        QTROCKET_TEST_QUIT_AFTER_START=1 QTROCKET_TEST_SETTINGS_DIRECTORY=${gui_data_home_directory}/settings
        XDG_DATA_HOME=${gui_data_home_directory}/data)
    add_test(NAME gui.start-data-home
        COMMAND ${CMAKE_COMMAND}
            "-DCLI=$<TARGET_FILE:QtRocket>"
            "-DWORK_DIR=${gui_data_home_directory}"
            "-DEXPECT_EXIT=0"
            "-DEXPECT_EMPTY_STDERR=ON"
            "-DEXPECT_DIRECTORIES=data/QtRocket/ThrustCurves|data/QtRocket/Components"
            -P "${PROJECT_SOURCE_DIR}/tests/core/cli/RunCli.cmake")
    set_tests_properties(gui.start-data-home PROPERTIES LABELS "gui;lint" TIMEOUT 300
        ENVIRONMENT "${gui_data_home_environment}")
    # What Qt is told where the program's menu entry is installed, which no build machine has: the same test again
    # with an entry in the user's applications (the discovered one finds none, unless a package is installed).
    set(gui_menu_entry_directory ${CMAKE_CURRENT_BINARY_DIR}/work/menu-entry)
    file(WRITE "${gui_menu_entry_directory}/applications/${QTROCKET_APPLICATION_ID}.desktop" "[Desktop Entry]\n")
    add_test(NAME gui.menu-entry COMMAND QtRocket_gui_tests
        "--gtest_filter=ApplicationTest.NamesItsMenuEntryOnlyWhenOneIsInstalled")
    set_tests_properties(gui.menu-entry PROPERTIES LABELS gui TIMEOUT 300
        FAIL_REGULAR_EXPRESSION "Running 0 tests"
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XDG_DATA_HOME=${gui_menu_entry_directory}")
endif()
# The same start with the splash (app/StartupSplash), which the hook QTROCKET_TEST_SPLASH asks for: it takes the splash's
# three seconds at least. On Linux on an X server (xcb under Xvfb), where a system shows, paints and takes away the
# windows; offscreen where there is none, on macOS and Windows (no test shows a window on the desktop), and under the
# sanitizers (libxkbcommon-x11 trips ASan's strict_string_checks, Qt's own threads race under TSan, as gui.opengl's
# comment says).
# gui.start-splash-click and gui.start-splash-key: a click on the splash, or a key, opens the first window at once.
# The splash would stay for a minute there. They need xdotool.
set(gui_splash_platform offscreen)
set(gui_splash_runner "")
set(gui_splash_inputs "")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT QTROCKET_SANITIZERS)
    find_program(QTROCKET_XVFB Xvfb)
    find_program(QTROCKET_XDOTOOL xdotool)
    if(QTROCKET_XVFB)
        set(gui_splash_platform xcb)
        set(gui_splash_runner "${CMAKE_CURRENT_SOURCE_DIR}/run_on_xvfb.sh" "${QTROCKET_XVFB}")
        if(QTROCKET_XDOTOOL)
            set(gui_splash_inputs click key)
        else()
            message(STATUS "No xdotool: no ctests gui.start-splash-click and gui.start-splash-key")
        endif()
    else()
        message(STATUS "No Xvfb: the ctest gui.start-splash runs offscreen")
    endif()
endif()
# Adds the ctest <name>, a start that shows the splash for <splash> (QTROCKET_TEST_SPLASH); the other arguments go to
# RunSplashStart.cmake.
function(add_splash_start name splash)
    set(directory ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    set(environment ${gui_start_environment})
    list(FILTER environment EXCLUDE REGEX "^(QT_QPA_PLATFORM|QTROCKET_TEST_(SETTINGS|USER_DATA)_DIRECTORY)=")
    list(APPEND environment QT_QPA_PLATFORM=${gui_splash_platform} QTROCKET_TEST_SPLASH=${splash}
        QTROCKET_TEST_SETTINGS_DIRECTORY=${directory}/settings QTROCKET_TEST_USER_DATA_DIRECTORY=${directory}/user)
    add_test(NAME ${name}
        COMMAND ${gui_splash_runner} ${CMAKE_COMMAND}
            "-DRUN_CLI=${PROJECT_SOURCE_DIR}/tests/core/cli/RunCli.cmake"
            "-DWORK_DIR=${directory}"
            "-DEXPECT_EXIT=0"
            "-DEXPECT_STDOUT=^$"
            "-DEXPECT_EMPTY_STDERR=ON"
            "-DEXPECT_FILE=settings/QtRocket/QtRocket.ini"
            "-DEXPECT_FILE_CONTENT=\\[componentMaterials\\]"
            ${ARGN}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/RunSplashStart.cmake")
    # The desktop session of whoever runs the tests has no say: no desktop's theme (the variables by which Qt knows the
    # desktop, and those that name a theme or a style), no session manager, no portal. The session bus gets an address
    # that leads nowhere: without one, libdbus takes the bus in XDG_RUNTIME_DIR.
    set(modification DBUS_SESSION_BUS_ADDRESS=set:disabled:)
    foreach(variable IN ITEMS DESKTOP_SESSION GNOME_DESKTOP_SESSION_ID KDE_FULL_SESSION QT_QPA_PLATFORMTHEME
            QT_STYLE_OVERRIDE SESSION_MANAGER WAYLAND_DISPLAY XDG_CURRENT_DESKTOP)
        list(APPEND modification ${variable}=unset:)
    endforeach()
    set_tests_properties(${name} PROPERTIES LABELS "gui;lint" TIMEOUT 300 ENVIRONMENT "${environment}"
        ENVIRONMENT_MODIFICATION "${modification}")
endfunction()
add_splash_start(gui.start-splash yes "-DCLI=$<TARGET_FILE:QtRocket>" "-DLEAST_MILLISECONDS=3000")
foreach(input IN LISTS gui_splash_inputs)
    add_splash_start(gui.start-splash-${input} 60000 "-DCLI=${CMAKE_CURRENT_SOURCE_DIR}/end_splash.sh"
        "-DARGS=$<TARGET_FILE:QtRocket>|${QTROCKET_XDOTOOL}|${input}" "-DMOST_MILLISECONDS=50000")
endforeach()
# The test runs the program: building the test target builds it too (the coverage preset builds the test target
# alone).
add_dependencies(QtRocket_gui_tests QtRocket)
