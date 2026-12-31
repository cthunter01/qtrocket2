# The Windows package (included by cmake/Packaging.cmake): one .zip with both programs in bin/, Qt's DLLs beside them, its
# plugins in plugins/, the data and documents in share/, and at the top what to read before the first start.
set(QTROCKET_APP_COMPONENTS gui cli data docs rocketplot_licenses deploy)

if(QTROCKET_BUILD_GUI AND QTROCKET_DEPLOY_QT)
    get_target_property(qt_library_type Qt6::Core TYPE)
    if(NOT qt_library_type STREQUAL "STATIC_LIBRARY")   # else Qt is in QtRocket.exe already
        # Qt's files by name, without Qt's windeployqt: it tells a release build from a debug build by the DLLs of Microsoft's
        # C++ runtime, of which build-qt.ps1's Qt needs none, takes QtRocket.exe and Qt's own DLLs for debug builds and looks
        # for qwindowsd.dll (Qt 6.12.1, windeployqt/peheaderinfo.cpp: determineDebug()). A DLL missing here is found by the
        # proof of the package (check-imports.ps1), a plugin by its list (prove.cmake).
        foreach(library IN ITEMS Core Gui OpenGL OpenGLWidgets Svg Widgets)
            install(FILES $<TARGET_FILE:Qt6::${library}> DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT deploy)
        endforeach()
        # Windows itself, its look, the pictures of textures and decals, and qoffscreen for the proof of the package. Left out:
        # Direct2D's and the minimal platform, touch screens over the network (generic), Qt Network's plugins, and qsvg: an SVG
        # picture in a stranger's design would reach Qt's SVG reader.
        foreach(plugin IN ITEMS platforms/QWindowsIntegrationPlugin platforms/QOffscreenIntegrationPlugin
                styles/QModernWindowsStylePlugin imageformats/QGifPlugin imageformats/QICOPlugin imageformats/QJpegPlugin
                iconengines/QSvgIconPlugin)
            cmake_path(GET plugin PARENT_PATH folder)
            cmake_path(GET plugin FILENAME name)
            install(FILES $<TARGET_FILE:Qt6::${name}> DESTINATION plugins/${folder} COMPONENT deploy)
        endforeach()
        # Where Qt finds its plugins, from bin/.
        file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/qt.conf CONTENT "[Paths]\nPrefix = ..\nPlugins = plugins\n")
        install(FILES ${CMAKE_CURRENT_BINARY_DIR}/qt.conf DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT deploy)
    elseif(TARGET QtRocket_gui_tests)
        # As for QtRocket (Target.cmake): the tests run offscreen, and this program is made after Target.cmake.
        qt_import_plugins(QtRocket_gui_tests INCLUDE Qt6::QOffscreenIntegrationPlugin EXCLUDE Qt6::QSvgPlugin)
    endif()
    # The questions Windows asks about a program that is not signed. CRLF: its older editors show nothing else as a new line.
    configure_file("${QTROCKET_PACKAGING_DIR}/READ ME FIRST.txt.in" "${CMAKE_CURRENT_BINARY_DIR}/READ ME FIRST.txt"
                   @ONLY NEWLINE_STYLE CRLF)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/READ ME FIRST.txt" DESTINATION . COMPONENT deploy)
endif()

# Windows' "Extract All" makes a folder named after the .zip, so there is none inside it.
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
set(CPACK_GENERATOR ZIP)   # for a cpack without a preset
