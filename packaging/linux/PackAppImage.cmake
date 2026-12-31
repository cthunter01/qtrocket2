# Run by cpack (generator External, CPACK_EXTERNAL_PACKAGE_SCRIPT) when the components are installed below
# CPACK_TEMPORARY_DIRECTORY/usr (the prefix of PackageContents.cmake.in): makes the AppImage of them. cpack puts
# a .json beside the AppImage, which this generator writes for scripts like this one. It is no part of the package.
set(appimage ${CPACK_TOPLEVEL_DIRECTORY}/${CPACK_PACKAGE_FILE_NAME}.AppImage)
execute_process(
    COMMAND bash ${CMAKE_CURRENT_LIST_DIR}/make-appimage.sh
            ${CPACK_TEMPORARY_DIRECTORY} ${appimage} ${CPACK_QTROCKET_APPLICATION_ID} ${CPACK_QTROCKET_APPIMAGE_TOOLS}
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "make-appimage.sh failed (${result})")
endif()
set(CPACK_EXTERNAL_BUILT_PACKAGES ${appimage})
