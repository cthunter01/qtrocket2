# The macOS packages (included by cmake/Packaging.cmake): the program as a disk image, and the command-line tool as a
# .tar.gz.
#
# The disk image holds QtRocket.app, CPack's link to /Applications to drag it to, and "Read me first.txt", which says
# what macOS asks before the first start. It has no background picture: one with instructions is what known malware
# shows. The bundle holds the data, the documents and the command-line tool itself (Target.cmake), so the disk image has
# no component of theirs. rocketplot's licence goes into the bundle with an install rule of its own.
set(QTROCKET_APP_COMPONENTS gui deploy)

if(QTROCKET_BUILD_GUI AND rocketplot_SOURCE_DIR)   # else an installed rocketplot: no build for a package
    install(FILES ${rocketplot_SOURCE_DIR}/LICENSE
            DESTINATION QtRocket.app/Contents/Resources/licenses RENAME rocketplot-LICENSE COMPONENT gui)
endif()

if(QTROCKET_BUILD_GUI AND QTROCKET_DEPLOY_QT)
    block()
        set(VERSION ${PROJECT_VERSION})   # the text's only placeholder
        set(read_me "${PROJECT_BINARY_DIR}/packaging/Read me first.txt")
        configure_file("${CMAKE_CURRENT_LIST_DIR}/Read me first.txt.in" "${read_me}" @ONLY NEWLINE_STYLE LF)
        install(FILES "${read_me}" DESTINATION . COMPONENT gui)
    endblock()

    # Runs macdeployqt, which copies Qt's frameworks and plugins into the bundle and then signs everything in it, ad hoc
    # (Qt 6.11 and newer do so unasked). Without that seal macOS calls the program damaged and offers no way to open it.
    # Nothing may touch the bundle afterwards, so deploy is the last component of the disk image. macdeployqt reports
    # success even when the signing failed, so prove.cmake looks at the signature. Never ask it for the hardened
    # runtime: that loads only libraries of Apple's or of the same team, and an ad-hoc signature names no team. Which
    # plugins it copies cannot be chosen on macOS. No strip here or by cpack (CPACK_STRIP_FILES): it would break the
    # signature the linker made, before macdeployqt makes its own.
    qt_generate_deploy_app_script(TARGET QtRocket OUTPUT_SCRIPT deploy_script NO_TRANSLATIONS)
    install(SCRIPT ${deploy_script} COMPONENT deploy)
endif()

# The tool of the archive of its own. The linker signs the half for Apple silicon alone and leaves Intel's unsigned, so both
# are signed here, ad hoc, as macdeployqt signs the tool in the bundle. After the tool's install rule (src/cli), which has
# put it there: this file is included last.
install(CODE "
    set(tool \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/QtRocket_cli\")
    execute_process(COMMAND /usr/bin/codesign --force --sign - \"\${tool}\" RESULT_VARIABLE result)
    if(NOT result STREQUAL \"0\")
        message(FATAL_ERROR \"codesign cannot sign \${tool}: \${result}\")
    endif()"
    COMPONENT cli)

set(CPACK_DMG_VOLUME_NAME "QtRocket ${PROJECT_VERSION}")
set(CPACK_GENERATOR TGZ)   # for a cpack without a preset
