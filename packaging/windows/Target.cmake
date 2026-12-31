# What the Windows package needs of the target ${packaged_program}: QtRocket (gui/CMakeLists.txt) or QtRocket_cli
# (src/cli/CMakeLists.txt). Included beside the target, before its install() rule.

# What Windows itself reads in the program: the icon and the version (a resource script) and the manifest. It shows the
# description as the program's name, in "Open with" for example. The proof of the package reads all of it back
# (check-resources.ps1).
if(packaged_program STREQUAL "QtRocket")
    set(program_description "${PROJECT_NAME}")
else()
    set(program_description "${PROJECT_NAME} command-line tool")
endif()
# The copyright line of the whole project.
file(STRINGS ${PROJECT_SOURCE_DIR}/NOTICE program_copyright
     REGEX "^Copyright [(]C[)] [0-9]" LIMIT_COUNT 1 ENCODING UTF-8)
if(NOT program_copyright)
    message(FATAL_ERROR "${PROJECT_SOURCE_DIR}/NOTICE has no line \"Copyright (C) <year> ...\" for the version resource")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/NOTICE)
foreach(kind rc manifest)
    configure_file(${QTROCKET_PACKAGING_DIR}/QtRocket.${kind}.in
                   ${CMAKE_CURRENT_BINARY_DIR}/${packaged_program}.${kind} @ONLY)
    target_sources(${packaged_program} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${packaged_program}.${kind})
endforeach()
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/${packaged_program}.rc PROPERTIES
    OBJECT_DEPENDS ${QTROCKET_PACKAGING_DIR}/icon-windows.ico)
# A program can hold one manifest, and this is to be it. Qt adds one of its own, with the identity "com.yourcompany", to a
# program without a .manifest among its sources (_qt_internal_finalize_windows_app(), at the end of the directory). CMake
# hands a .manifest to the linker, whose own is turned off by the options Qt sets with its manifest: /MANIFESTUAC:NO for
# the part that would repeat ours, and /MANIFEST:NO for the file beside the program, which Visual Studio's generator would
# take for "no manifest at all".
if(MSVC)
    target_link_options(${packaged_program} PRIVATE /MANIFESTUAC:NO)
    if(NOT CMAKE_GENERATOR MATCHES "^Visual Studio")
        target_link_options(${packaged_program} PRIVATE /MANIFEST:NO)
    endif()
endif()

if(packaged_program STREQUAL "QtRocket" AND QTROCKET_DEPLOY_QT AND MSVC)
    # The programs and Qt must take their memory from one C runtime, or what one allocates the other cannot free.
    # build-qt.ps1 makes a Qt for the static runtime of the preset dist-windows; Qt's ready-made DLLs use the shared one,
    # whose DLLs the package does not hold.
    get_target_property(qt_library_type Qt6::Core TYPE)
    if(NOT qt_library_type STREQUAL "STATIC_LIBRARY" AND NOT QT_FEATURE_static_compiler_runtime
       AND CMAKE_MSVC_RUNTIME_LIBRARY AND NOT CMAKE_MSVC_RUNTIME_LIBRARY MATCHES "DLL")
        message(FATAL_ERROR "CMAKE_MSVC_RUNTIME_LIBRARY is ${CMAKE_MSVC_RUNTIME_LIBRARY}, but the Qt in ${Qt6_DIR} uses "
                            "Microsoft's shared runtime. Build Qt with packaging/windows/build-qt.ps1")
    endif()
    # A Qt that is linked into the program (build-qt.ps1 -Mode static) brings its usual plugins with it; the platform
    # offscreen, which the proof of the package starts the program on, must be asked for. Not qsvg: Package.cmake.
    if(qt_library_type STREQUAL "STATIC_LIBRARY")
        qt_import_plugins(QtRocket INCLUDE Qt6::QOffscreenIntegrationPlugin EXCLUDE Qt6::QSvgPlugin)
    endif()
endif()
