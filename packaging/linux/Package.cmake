# The Linux packages (included by cmake/Packaging.cmake): the program as an AppImage, which cpack makes with its generator
# External and make-appimage.sh, and the command-line tool as a .tar.gz.
#
# The AppImage does not hold the command-line tool, which has its own archive.
set(QTROCKET_APP_COMPONENTS gui data docs rocketplot_licenses deploy)

if(QTROCKET_BUILD_GUI AND QTROCKET_DEPLOY_QT)
    # Qt's deploy step copies nothing from a Qt that belongs to the system.
    if(QT6_INSTALL_PREFIX MATCHES "^/usr/?$")
        message(FATAL_ERROR "QTROCKET_DEPLOY_QT needs a Qt of its own (from aqt or Qt's installer), not the system's in "
                            "/usr: set CMAKE_PREFIX_PATH")
    endif()
    # Every plugin that a desktop needs and no other: X11 (qxcb with its OpenGL integrations), Wayland, and offscreen,
    # which the proof of the package uses. No plugin of another desktop's libraries (qgtk3) or for machines without a
    # desktop (qeglfs, qlinuxfb, ...), and not qsvg: an SVG picture in a stranger's design would reach Qt's SVG reader.
    qt_generate_deploy_app_script(TARGET QtRocket OUTPUT_SCRIPT deploy_script
        NO_TRANSLATIONS NO_COMPILER_RUNTIME
        INCLUDE_PLUGINS qwayland qoffscreen
        EXCLUDE_PLUGIN_TYPES egldeviceintegrations generic networkinformation printsupport sqldrivers tls
        EXCLUDE_PLUGINS qsvg qgtk3 qeglfs qlinuxfb qminimal qminimalegl qvkkhrdisplay qvnc)
    install(SCRIPT ${deploy_script} COMPONENT deploy)
    # The licences of what the AppImage brings along besides Qt: ICU, bundled-libraries.txt and its start program.
    install(DIRECTORY ${PROJECT_SOURCE_DIR}/packaging/licenses/appimage DESTINATION ${CMAKE_INSTALL_DOCDIR} COMPONENT deploy)
endif()

# appimagetool and the AppImage's start program, both of a fixed version (setup.sh downloads them).
set(QTROCKET_APPIMAGE_TOOLS "/opt/appimage-tools" CACHE PATH "Where packaging/linux/setup.sh put the AppImage's tools")
set(CPACK_QTROCKET_APPIMAGE_TOOLS ${QTROCKET_APPIMAGE_TOOLS})
set(CPACK_QTROCKET_APPLICATION_ID ${QTROCKET_APPLICATION_ID})
set(CPACK_EXTERNAL_PACKAGE_SCRIPT ${CMAKE_CURRENT_LIST_DIR}/PackAppImage.cmake)
set(CPACK_EXTERNAL_ENABLE_STAGING ON)
set(CPACK_GENERATOR TGZ)   # for a cpack without a preset, which makes a plain archive
