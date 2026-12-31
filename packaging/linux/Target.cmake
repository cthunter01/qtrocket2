# What the Linux packages need of the target ${packaged_program}: QtRocket (gui/CMakeLists.txt) or QtRocket_cli
# (src/cli/CMakeLists.txt). Included beside the target, before its install() rule.
if(packaged_program STREQUAL "QtRocket")
    # Qt's libraries lie in ../lib beside bin/, where the deploy step puts them (Package.cmake).
    set_target_properties(QtRocket PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
    if(NOT QTROCKET_DEPLOY_QT)   # an installed build of one's own finds the Qt it was linked with
        set_target_properties(QtRocket PROPERTIES INSTALL_RPATH_USE_LINK_PATH ON)
    endif()
    # What a desktop knows of the program, each file named after the identifier: the entry of its menu, the description for
    # software catalogues (AppStream), the types of the files it opens, and its icon in every size there is. An AppImage
    # names itself with the entry and the largest icon too (make-appimage.sh).
    string(REGEX REPLACE "[.][^.]+$" "" application_developer ${QTROCKET_APPLICATION_ID})
    set(desktop_files_dir ${CMAKE_CURRENT_BINARY_DIR}/desktop)
    configure_file(${QTROCKET_PACKAGING_DIR}/QtRocket.desktop.in
                   ${desktop_files_dir}/${QTROCKET_APPLICATION_ID}.desktop @ONLY)
    configure_file(${QTROCKET_PACKAGING_DIR}/QtRocket.metainfo.xml.in
                   ${desktop_files_dir}/${QTROCKET_APPLICATION_ID}.metainfo.xml @ONLY)
    configure_file(${QTROCKET_PACKAGING_DIR}/QtRocket.mime.xml.in
                   ${desktop_files_dir}/${QTROCKET_APPLICATION_ID}.xml @ONLY)
    install(FILES ${desktop_files_dir}/${QTROCKET_APPLICATION_ID}.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications COMPONENT gui)
    install(FILES ${desktop_files_dir}/${QTROCKET_APPLICATION_ID}.metainfo.xml
            DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo COMPONENT gui)
    install(FILES ${desktop_files_dir}/${QTROCKET_APPLICATION_ID}.xml
            DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages COMPONENT gui)
    foreach(icon IN ITEMS 016 048 064 128 256)
        string(REGEX REPLACE "^0" "" size ${icon})
        install(FILES ${PROJECT_SOURCE_DIR}/gui/resources/icons/app/icon-${icon}.png
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
                RENAME ${QTROCKET_APPLICATION_ID}.png COMPONENT gui)
    endforeach()
endif()
