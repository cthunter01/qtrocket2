# What the Windows package needs of the target ${packaged_program}: QtRocket (gui/CMakeLists.txt) or QtRocket_cli
# (src/cli/CMakeLists.txt). Included beside the target, before its install() rule.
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
