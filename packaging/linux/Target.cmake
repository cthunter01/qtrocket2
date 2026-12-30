# What the Linux packages need of the target ${packaged_program}: QtRocket (gui/CMakeLists.txt) or QtRocket_cli
# (src/cli/CMakeLists.txt). Included beside the target, before its install() rule.
if(packaged_program STREQUAL "QtRocket")
    # Qt's libraries lie in ../lib beside bin/, where the deploy step puts them (Package.cmake).
    set_target_properties(QtRocket PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
    if(NOT QTROCKET_DEPLOY_QT)   # an installed build of one's own finds the Qt it was linked with
        set_target_properties(QtRocket PROPERTIES INSTALL_RPATH_USE_LINK_PATH ON)
    endif()
    # The entry of the desktop's menu and its icon. An AppImage names itself with them too (make-appimage.sh).
    configure_file(${QTROCKET_PACKAGING_DIR}/QtRocket.desktop.in
                   ${CMAKE_CURRENT_BINARY_DIR}/${QTROCKET_APPLICATION_ID}.desktop @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${QTROCKET_APPLICATION_ID}.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications COMPONENT gui)
    install(FILES ${PROJECT_SOURCE_DIR}/gui/resources/icons/app/icon-256.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
            RENAME ${QTROCKET_APPLICATION_ID}.png COMPONENT gui)
endif()
