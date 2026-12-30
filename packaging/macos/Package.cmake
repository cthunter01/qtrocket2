# The macOS packages (included by cmake/Packaging.cmake): the program as a disk image, and the command-line tool as a
# .tar.gz.
#
# The bundle holds the data, the documents and the command-line tool itself (Target.cmake), so the disk image has no
# component of theirs. rocketplot's licence goes into the bundle with an install rule of its own.
set(QTROCKET_APP_COMPONENTS gui deploy)

if(QTROCKET_BUILD_GUI AND rocketplot_SOURCE_DIR)   # else an installed rocketplot: no build for a package
    install(FILES ${rocketplot_SOURCE_DIR}/LICENSE
            DESTINATION QtRocket.app/Contents/Resources/licenses RENAME rocketplot-LICENSE COMPONENT gui)
endif()

if(QTROCKET_BUILD_GUI AND QTROCKET_DEPLOY_QT)
    # Runs macdeployqt, which copies Qt's frameworks and plugins into the bundle and then signs everything in it, ad hoc
    # (Qt 6.11 and newer do so unasked). It reports success even when the signing failed, so prove.cmake looks at the
    # signature. Which plugins it copies cannot be chosen on macOS. No strip here or by cpack (CPACK_STRIP_FILES): it
    # would break the signature the linker made, before macdeployqt makes its own.
    qt_generate_deploy_app_script(TARGET QtRocket OUTPUT_SCRIPT deploy_script NO_TRANSLATIONS)
    install(SCRIPT ${deploy_script} COMPONENT deploy)
endif()

set(CPACK_DMG_VOLUME_NAME "QtRocket ${PROJECT_VERSION}")
set(CPACK_GENERATOR TGZ)   # for a cpack without a preset
