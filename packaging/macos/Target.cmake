# What the macOS packages need of the target ${packaged_program}: QtRocket (gui/CMakeLists.txt) or QtRocket_cli
# (src/cli/CMakeLists.txt). Included beside the target, before its install() rule.
if(packaged_program STREQUAL "QtRocket")
    # The bundle QtRocket.app, in the build tree too: nothing of it is made only for a package.
    set_target_properties(QtRocket PROPERTIES
        MACOSX_BUNDLE ON
        MACOSX_BUNDLE_BUNDLE_NAME QtRocket
        MACOSX_BUNDLE_GUI_IDENTIFIER ${QTROCKET_APPLICATION_ID}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION})
    if(NOT QTROCKET_DEPLOY_QT)
        # An installed build of one's own finds the Qt it was linked with. Qt itself gives a bundle only the search path
        # of its own Contents/Frameworks, which holds nothing without the deploy step (Package.cmake).
        set_target_properties(QtRocket PROPERTIES INSTALL_RPATH_USE_LINK_PATH ON)
    endif()

    # Both programs of the bundle are in Contents/MacOS and read their data from ../share/QtRocket, as everywhere else
    # (gui/src/app/DataPaths.cpp, src/cli/DataDirectory.cpp).
    set(bundled_data_directory share/QtRocket)
    foreach(data_file IN LISTS qtrocket_data_files)
        cmake_path(GET data_file PARENT_PATH subdirectory)
        set_source_files_properties(${PROJECT_SOURCE_DIR}/data/${data_file} PROPERTIES
            MACOSX_PACKAGE_LOCATION ${bundled_data_directory}/${subdirectory})
        target_sources(QtRocket PRIVATE ${PROJECT_SOURCE_DIR}/data/${data_file})
    endforeach()
    foreach(document LICENSE NOTICE README.md)
        set_source_files_properties(${PROJECT_SOURCE_DIR}/${document} PROPERTIES
            MACOSX_PACKAGE_LOCATION Resources/licenses)
        target_sources(QtRocket PRIVATE ${PROJECT_SOURCE_DIR}/${document})
    endforeach()
elseif(packaged_program STREQUAL "QtRocket_cli")
    # The tool lies in the bundle too, beside the program. Its own archive has it in bin/.
    if(QTROCKET_BUILD_GUI)
        install(TARGETS QtRocket_cli RUNTIME DESTINATION QtRocket.app/Contents/MacOS COMPONENT gui)
    endif()
endif()
