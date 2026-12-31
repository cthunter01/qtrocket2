# The packages: Qt's deploy step and CPack. Included last by the top-level CMakeLists.txt, as the deploy step works on what
# the other install() rules have installed.
#
# packaging/<system>/Package.cmake (QTROCKET_PACKAGING_DIR) gives what differs from system to system: the deploy step, an
# install(SCRIPT ... COMPONENT deploy), and the CPACK_* variables of its kind of package. What goes into which package is
# in PackageContents.cmake.in, which cpack reads. Building the packages: the workflow presets dist-<system> (with the
# tests) and package-<system> (without); proving that they start: packaging/ProvePackage.cmake, with the program of
# packaging/glprobe, which is built here and goes into no package.

if(QTROCKET_BUILD_GUI AND QTROCKET_DEPLOY_QT)
    # The packages hold one tested version of Qt (QT_RELEASE_VERSION in .github/workflows/package.yml). A machine can have
    # another one that CMake finds first.
    if(DEFINED ENV{QT_RELEASE_VERSION} AND NOT "$ENV{QT_RELEASE_VERSION}" STREQUAL "${Qt6_VERSION}")
        message(FATAL_ERROR "The packages are to be made with Qt $ENV{QT_RELEASE_VERSION} (the environment variable "
                            "QT_RELEASE_VERSION), but CMake found Qt ${Qt6_VERSION} in ${Qt6_DIR}")
    endif()
    message(STATUS "Package of the GUI: ${QTROCKET_PACKAGED_AS}, with Qt ${Qt6_VERSION} of ${Qt6_DIR}")
    add_subdirectory(${PROJECT_SOURCE_DIR}/packaging/glprobe)
endif()

include(${QTROCKET_PACKAGING_DIR}/Package.cmake)

# Read by cpack at the start of each package.
configure_file(${PROJECT_SOURCE_DIR}/cmake/PackageContents.cmake.in ${PROJECT_BINARY_DIR}/PackageContents.cmake @ONLY)
set(CPACK_PROJECT_CONFIG_FILE ${PROJECT_BINARY_DIR}/PackageContents.cmake)
# One file per package. Without this CPack would make one archive or disk image of each component.
set(CPACK_MONOLITHIC_INSTALL ON)
set(CPACK_VERBATIM_VARIABLES ON)
include(CPack)
