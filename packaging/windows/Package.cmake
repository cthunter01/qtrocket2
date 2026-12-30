# The Windows package (included by cmake/Packaging.cmake): one .zip with both programs in bin/, Qt's DLLs beside them, its
# plugins in plugins/ and the data and documents in share/.
set(QTROCKET_APP_COMPONENTS gui cli data docs rocketplot_licenses deploy)

if(QTROCKET_BUILD_GUI AND QTROCKET_DEPLOY_QT)
    get_target_property(qt_library_type Qt6::Core TYPE)
    if(NOT qt_library_type STREQUAL "STATIC_LIBRARY")   # else Qt is in QtRocket.exe already
        # qoffscreen is for the proof of the package. Left out: Qt Network with its plugins, the software OpenGL (too old
        # for the 3D view), Direct3D's compilers, which QtRocket does not use, and qsvg: an SVG picture in a stranger's
        # design would reach Qt's SVG reader.
        qt_generate_deploy_app_script(TARGET QtRocket OUTPUT_SCRIPT deploy_script
            NO_TRANSLATIONS NO_COMPILER_RUNTIME
            INCLUDE_PLUGINS qoffscreen
            EXCLUDE_PLUGIN_TYPES generic networkinformation tls
            EXCLUDE_PLUGINS qsvg
            DEPLOY_TOOL_OPTIONS --no-opengl-sw --no-system-d3d-compiler --no-system-dxc-compiler)
        install(SCRIPT ${deploy_script} COMPONENT deploy)
    elseif(TARGET QtRocket_gui_tests)
        # As for QtRocket (Target.cmake): the tests run offscreen, and this program is made after Target.cmake.
        qt_import_plugins(QtRocket_gui_tests INCLUDE Qt6::QOffscreenIntegrationPlugin EXCLUDE Qt6::QSvgPlugin)
    endif()
endif()

# Windows' "Extract All" makes a folder named after the .zip, so there is none inside it.
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
set(CPACK_GENERATOR ZIP)   # for a cpack without a preset
