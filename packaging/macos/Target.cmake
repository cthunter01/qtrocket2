# What the macOS packages need of the target ${packaged_program}: QtRocket (gui/CMakeLists.txt) or QtRocket_cli
# (src/cli/CMakeLists.txt). Included beside the target, before its install() rule.
if(packaged_program STREQUAL "QtRocket")
    # The bundle QtRocket.app, in the build tree too: nothing of it is made only for a package.
    #
    # Info.plist.in is Qt's own Info.plist.app.in with these additions: the high resolution, and the type of the .ork
    # files. The type is OpenRocket's (its Mac program declares info.openrocket.ork as its own), so QtRocket imports it,
    # as Apple asks for a type of somebody else's, and ranks itself Alternate: the Finder is to offer QtRocket under
    # "Open With" and to leave the double click to OpenRocket. gui/app/Application opens the files the Finder hands
    # over.
    #
    # The copyright line is NOTICE's.
    set(notice ${PROJECT_SOURCE_DIR}/NOTICE)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${notice})
    file(STRINGS ${notice} bundle_copyright REGEX "^Copyright [(]C[)] " LIMIT_COUNT 1)
    if(bundle_copyright STREQUAL "")
        message(FATAL_ERROR "${notice} has no line that begins with 'Copyright (C) '")
    endif()
    # Qt 6.12's own limit where the build names none. Info.plist.in reads it.
    set(bundle_oldest_macos "${CMAKE_OSX_DEPLOYMENT_TARGET}")
    if(bundle_oldest_macos STREQUAL "")
        set(bundle_oldest_macos 14.4)
    endif()
    set_target_properties(QtRocket PROPERTIES
        MACOSX_BUNDLE ON
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_LIST_DIR}/Info.plist.in
        MACOSX_BUNDLE_BUNDLE_NAME QtRocket
        MACOSX_BUNDLE_GUI_IDENTIFIER ${QTROCKET_APPLICATION_ID}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_COPYRIGHT "${bundle_copyright}"
        MACOSX_BUNDLE_ICON_FILE QtRocket.icns)
    if(NOT QTROCKET_DEPLOY_QT)
        # An installed build of one's own finds the Qt it was linked with. Qt itself gives a bundle only the search path
        # of its own Contents/Frameworks, which holds nothing without the deploy step (Package.cmake).
        set_target_properties(QtRocket PROPERTIES INSTALL_RPATH_USE_LINK_PATH ON)
    endif()

    # bundle_file(<file> <directory>): the file goes into the directory of the bundle's Contents.
    function(bundle_file file directory)
        set_source_files_properties(${file} PROPERTIES MACOSX_PACKAGE_LOCATION ${directory})
        target_sources(QtRocket PRIVATE ${file})
    endfunction()
    # The icon is OpenRocket's (swing/src/main/resources/pix/icon/macos-squircle.icns), byte for byte.
    bundle_file(${CMAKE_CURRENT_LIST_DIR}/QtRocket.icns Resources)
    # Both programs of the bundle are in Contents/MacOS and find their data here (util/ShippedDataDirectory).
    foreach(data_file IN LISTS qtrocket_data_files)
        cmake_path(GET data_file PARENT_PATH subdirectory)
        bundle_file(${PROJECT_SOURCE_DIR}/data/${data_file} Resources/QtRocket/${subdirectory})
    endforeach()
    # The licences and notices, each a file of the repository, together as NOTICE says. The last two are Qt's.
    set(bundled_documents LICENSE NOTICE README.md packaging/licenses/LGPL-3.0.txt
                          packaging/licenses/QT-THIRD-PARTY-NOTICES.txt)
    foreach(document IN LISTS bundled_documents)
        bundle_file(${PROJECT_SOURCE_DIR}/${document} Resources/licenses)
    endforeach()
elseif(packaged_program STREQUAL "QtRocket_cli")
    # The tool lies in the bundle too, beside the program. Its own archive has it in bin/.
    if(QTROCKET_BUILD_GUI)
        install(TARGETS QtRocket_cli RUNTIME DESTINATION QtRocket.app/Contents/MacOS COMPONENT gui)
    endif()
endif()
