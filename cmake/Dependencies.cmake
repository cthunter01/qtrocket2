include(FetchContent)

# FIND_PACKAGE_ARGS: an installed package (find_package) wins; otherwise the source is downloaded.
# SYSTEM: the dependency's headers are system headers, so our warnings and clang-tidy skip them.
# EXCLUDE_FROM_ALL: only the parts of the dependency we link against get built.

if(QTROCKET_BUILD_TESTS)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    # MSVC: link the same C runtime as our targets (CMAKE_MSVC_RUNTIME_LIBRARY: the DLL one unless a preset
    # says otherwise) instead of GoogleTest's static default.
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.18.0
        GIT_SHALLOW    TRUE
        SYSTEM
        EXCLUDE_FROM_ALL
        FIND_PACKAGE_ARGS NAMES GTest)
    FetchContent_MakeAvailable(googletest)
    # A GoogleTest built from source links into the test binary, which keeps one copy of each inline std::vector
    # member: some from our annotated code (ProjectOptions.cmake: _GLIBCXX_SANITIZE_VECTOR, and libc++ annotates
    # under ASan by default), some from GoogleTest's. A vector reserved by an annotated copy and filled by an
    # unannotated one is a false container-overflow, so GoogleTest gets the same instrumentation. An installed
    # GoogleTest is imported (a separate library with its own copies) and is left alone.
    if("address" IN_LIST QTROCKET_SANITIZERS)
        foreach(gtest_target IN ITEMS gtest gtest_main gmock gmock_main)
            if(TARGET ${gtest_target})
                get_target_property(gtest_imported ${gtest_target} IMPORTED)
                if(NOT gtest_imported)
                    target_compile_options(${gtest_target} PRIVATE -fsanitize=address)
                    target_compile_definitions(${gtest_target} PRIVATE _GLIBCXX_SANITIZE_VECTOR)
                endif()
            endif()
        endforeach()
    endif()
endif()

# ---- QtRocket_core dependencies (all Qt-free) ----

# XML: .ork documents, .rse motor files, later .orc presets and RockSim .rkt.
FetchContent_Declare(pugixml
    GIT_REPOSITORY https://github.com/zeux/pugixml.git
    GIT_TAG        v1.16
    GIT_SHALLOW    TRUE
    SYSTEM
    EXCLUDE_FROM_ALL
    FIND_PACKAGE_ARGS NAMES pugixml)
FetchContent_MakeAvailable(pugixml)

# Decimal parsing (Strings::parseDouble): std::from_chars for floating point is missing from Apple's libc++
# (availability-gated), so every platform parses with fast_float, the header-only library that libstdc++'s own
# from_chars wraps, and gets the same correctly rounded result.
set(FASTFLOAT_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(fast_float
    GIT_REPOSITORY https://github.com/fastfloat/fast_float.git
    GIT_TAG        v8.3.0
    GIT_SHALLOW    TRUE
    SYSTEM
    EXCLUDE_FROM_ALL
    FIND_PACKAGE_ARGS NAMES FastFloat)
FetchContent_MakeAvailable(fast_float)

# Zip and gzip: an .ork file is a zip (rocket.ork, preview.png, decals, thrustcurves/*.rse) or a gzip stream.
# minizip-ng brings zlib itself: the installed one when found, otherwise (and always in the dist presets, which
# never take libraries from the build machine) zlib-ng in zlib-compatible mode, built from source.
set(MZ_COMPAT           OFF CACHE BOOL "" FORCE)
# Plain zlib, not zlib-ng: distributions ship zlib-ng without the static target minizip-ng asks for.
set(MZ_ZLIB_FLAVOR      "zlib" CACHE STRING "" FORCE)
set(MZ_ZLIB             ON  CACHE BOOL "" FORCE)
set(MZ_BZIP2            OFF CACHE BOOL "" FORCE)
set(MZ_LZMA             OFF CACHE BOOL "" FORCE)
set(MZ_PPMD             OFF CACHE BOOL "" FORCE)
set(MZ_ZSTD             OFF CACHE BOOL "" FORCE)
set(MZ_LIBCOMP          OFF CACHE BOOL "" FORCE)
set(MZ_PKCRYPT          OFF CACHE BOOL "" FORCE)
set(MZ_WZAES            OFF CACHE BOOL "" FORCE)
set(MZ_OPENSSL          OFF CACHE BOOL "" FORCE)
set(MZ_LIBBSD           OFF CACHE BOOL "" FORCE)
set(MZ_ICONV            OFF CACHE BOOL "" FORCE)
set(MZ_BUILD_TESTS      OFF CACHE BOOL "" FORCE)
set(MZ_BUILD_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(MZ_FETCH_LIBS       ON  CACHE BOOL "" FORCE)
if(FETCHCONTENT_TRY_FIND_PACKAGE_MODE STREQUAL "NEVER")
    set(MZ_FORCE_FETCH_LIBS ON CACHE BOOL "" FORCE)
endif()
# The zlib-ng that minizip-ng fetches, at a fixed release: its clone_repo() takes ZLIB_REPOSITORY and ZLIB_TAG when
# they are set, and the moving branch 'stable' otherwise.
set(ZLIB_REPOSITORY     https://github.com/zlib-ng/zlib-ng.git CACHE STRING "" FORCE)
set(ZLIB_TAG            2.3.3 CACHE STRING "" FORCE)
FetchContent_Declare(minizip-ng
    GIT_REPOSITORY https://github.com/zlib-ng/minizip-ng.git
    GIT_TAG        4.2.2
    GIT_SHALLOW    TRUE
    SYSTEM
    EXCLUDE_FROM_ALL
    FIND_PACKAGE_ARGS NAMES minizip-ng)
FetchContent_MakeAvailable(minizip-ng)

# The bundled thrust-curve motor database (data/motors/initial_motors.db).
include(${PROJECT_SOURCE_DIR}/cmake/sqlite3.cmake)

# ---- test-only dependencies ----
if(QTROCKET_BUILD_TESTS)
    # Golden reference data (tests/data/goldens) is JSON. Never linked into the core.
    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG        v3.12.0
        GIT_SHALLOW    TRUE
        SYSTEM
        EXCLUDE_FROM_ALL
        FIND_PACKAGE_ARGS NAMES nlohmann_json)
    FetchContent_MakeAvailable(nlohmann_json)
endif()

# ---- GUI dependencies (QTROCKET_BUILD_GUI): Qt and rocketplot ----
# Nothing of this section is found, fetched or installed without the GUI (-DQTROCKET_BUILD_GUI=OFF, the dist-*
# presets until Milestone 9).
if(QTROCKET_BUILD_GUI)
    # Qt is required when the GUI is on, never just used when found, so that a build without Qt cannot silently lose
    # the GUI. The oldest Qt supported is 6.12.1, on every platform (the user's decision for Milestone 9): CI builds
    # against it on macOS and Windows, and against Arch Linux's newest on Linux. OpenGL and OpenGLWidgets (both in
    # qtbase) are the 3D view's (Milestone 6): QOpenGLWidget, QOpenGLContext and the versioned
    # QOpenGLFunctions_3_2_Core, the only way QtRocket reaches OpenGL (CLAUDE.md, lint.layers).
    set(qtrocket_qt_minimum 6.12.1)
    set(qtrocket_qt_components Core Gui Widgets Svg OpenGL OpenGLWidgets)
    if(QTROCKET_BUILD_TESTS)
        list(APPEND qtrocket_qt_components Test)
    endif()
    # Many distributions have an older Qt, so a first, quiet search asks for the version alone and says what to do
    # about a Qt that is missing or too old. The search after it reports everything else, such as a missing module.
    find_package(Qt6 ${qtrocket_qt_minimum} QUIET COMPONENTS Core)
    if(NOT Qt6_FOUND)
        set(qtrocket_qt_too_old "")
        set(qtrocket_qt_new_enough OFF)
        foreach(qt_config qt_version IN ZIP_LISTS Qt6_CONSIDERED_CONFIGS Qt6_CONSIDERED_VERSIONS)
            if(qt_version VERSION_LESS qtrocket_qt_minimum)
                file(REAL_PATH "${qt_config}" qt_config)   # /lib64 is often a link to /usr/lib64: one Qt, named once
                list(APPEND qtrocket_qt_too_old "  Qt ${qt_version}: ${qt_config}\n")
            else()
                set(qtrocket_qt_new_enough ON)
            endif()
        endforeach()
        if(NOT qtrocket_qt_new_enough)
            list(REMOVE_DUPLICATES qtrocket_qt_too_old)
            if(qtrocket_qt_too_old STREQUAL "")
                set(qtrocket_qt_problem "CMake found no Qt 6.\n")
            else()
                list(JOIN qtrocket_qt_too_old "" qtrocket_qt_problem)
                string(PREPEND qtrocket_qt_problem "CMake found only an older one:\n")
            endif()
            message(FATAL_ERROR
                "QtRocket's GUI needs Qt ${qtrocket_qt_minimum} or newer. ${qtrocket_qt_problem}"
                "Many Linux distributions have an older Qt. Install Qt ${qtrocket_qt_minimum} with Qt's online "
                "installer (https://www.qt.io/download-qt-installer-oss) or with aqtinstall. Then name its directory, "
                "the one that holds lib/cmake/Qt6, in the environment variable CMAKE_PREFIX_PATH and configure again:\n"
                "  cmake --fresh --preset <preset>\n"
                "README.md, section Installing Qt, has the steps for each system. The core and the command-line tool "
                "alone need no Qt: configure with -DQTROCKET_BUILD_GUI=OFF.")
        endif()
    endif()
    find_package(Qt6 ${qtrocket_qt_minimum} REQUIRED COMPONENTS ${qtrocket_qt_components})
    message(STATUS "QtRocket GUI: Qt ${Qt6_VERSION}")

    # Plots (from Milestone 3): rocketplot 0.8.0 (https://github.com/cthunter01/rocketplot, MIT; the tag is commit
    # 61b9318), a Qt 6 Widgets library, linked by QtRocket_gui (gui/CMakeLists.txt) and used only in gui/'s area
    # plot/ (CLAUDE.md, lint.layers). It runs its own find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Svg) after ours,
    # which has settled the Qt by then: rocketplot takes older ones, too old for QtRocket. As a subproject it builds
    # only its library: no tests, demo, Designer plugin, docs or install rules of the library, but the install rule of
    # its licence (share/doc/rocketplot/LICENSE, component rocketplot_licenses).
    # - ROCKETPLOT_SANITIZERS = ours: libstdc++ annotates std::vector for AddressSanitizer only where
    #   _GLIBCXX_SANITIZE_VECTOR is defined, and a program keeps one copy of each inline vector member, so rocketplot's
    #   code is instrumented as ours is (an unsanitized one makes our asan build report a false container-overflow,
    #   which can appear late and far from rocketplot). For the same reason a sanitized build never takes an installed
    #   rocketplot (no FIND_PACKAGE_ARGS then; the asan, tsan and coverage presets also set
    #   FETCHCONTENT_TRY_FIND_PACKAGE_MODE=NEVER).
    # - FIND_PACKAGE_ARGS 0.8: an installed rocketplot is taken only in the version QtRocket is written for (its
    #   package accepts the same minor version only, as a 0.x minor version may change the API); otherwise the tag is
    #   fetched.
    # - ROCKETPLOT_BUNDLE_MATH_FONT=OFF: no Latin Modern Math (700 KB, GUST Font License): QtRocket's plots set no math
    #   (every text goes through rocketplot::literalText()). ROCKETPLOT_BUILD_SHARED=OFF: a static library, as ours.
    # - SYSTEM: its headers are system headers, outside our warnings and clang-tidy; its own targets get none of our
    #   options (QtRocket_configure_target() is never called for them), so neither our warnings, -Werror, clang-tidy
    #   nor coverage reach its sources. No EXCLUDE_FROM_ALL: it drops every install rule of the subproject, its
    #   licence's among them.
    set(ROCKETPLOT_SANITIZERS "${QTROCKET_SANITIZERS}" CACHE STRING "" FORCE)
    set(ROCKETPLOT_BUNDLE_MATH_FONT OFF CACHE BOOL "" FORCE)
    set(ROCKETPLOT_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(rocketplot_find_package_args FIND_PACKAGE_ARGS 0.8 NAMES rocketplot)
    if(QTROCKET_SANITIZERS)
        set(rocketplot_find_package_args "")
    endif()
    FetchContent_Declare(rocketplot
        GIT_REPOSITORY https://github.com/cthunter01/rocketplot.git
        GIT_TAG        v0.8.0
        GIT_SHALLOW    TRUE
        SYSTEM
        ${rocketplot_find_package_args})
    FetchContent_MakeAvailable(rocketplot)
endif()
