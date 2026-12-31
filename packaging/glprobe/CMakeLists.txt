# QtRocket_glprobe: does the Qt inside a package draw with OpenGL, as the 3D view needs? The proof of the packages
# (packaging/ProvePackage.cmake) puts the program beside QtRocket in the unpacked package and runs it there. No install()
# rule names it, so no package holds it.
#
# Not on Windows: the proof's machines there have no OpenGL 3.2 for it (nor has Qt's own software OpenGL).
if(WIN32)
    return()
endif()
add_executable(QtRocket_glprobe
    main.cpp
    # The very format the program asks OpenGL for.
    ${PROJECT_SOURCE_DIR}/gui/src/util/DefaultSurfaceFormat.cpp
)
target_include_directories(QtRocket_glprobe PRIVATE ${PROJECT_SOURCE_DIR}/gui/include)
target_link_libraries(QtRocket_glprobe PRIVATE Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets)
QtRocket_configure_qt_target(QtRocket_glprobe)

# It looks for Qt where a package has it, beside the program's directory, and not where it was built: a proof on the machine
# that built it would use the package's Qt, too.
set_target_properties(QtRocket_glprobe PROPERTIES BUILD_WITH_INSTALL_RPATH ON)
if(APPLE)
    set_target_properties(QtRocket_glprobe PROPERTIES INSTALL_RPATH "@executable_path/../Frameworks")
else()
    set_target_properties(QtRocket_glprobe PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
endif()
# A directory of its own, from which the build jobs hand it over.
set_target_properties(QtRocket_glprobe PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/glprobe)
