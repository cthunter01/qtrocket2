# QtRocket_gui: the Qt 6 Widgets GUI (CLAUDE.md, section GUI), a static library linked by the QtRocket application
# (main.cpp) and by QtRocket_gui_tests (tests/gui). Headers are in include/QtRocket/gui/<area>/, sources in
# src/<area>/; each src/<area>/CMakeLists.txt adds its .cpp files and its headers with target_sources(). The areas
# are added in their include order: each includes only the areas before it (and any subsystem of the core), which
# the lint.layers test checks (cmake/CheckLayers.cmake).
add_library(QtRocket_gui STATIC)
add_library(QtRocket::gui ALIAS QtRocket_gui)
target_include_directories(QtRocket_gui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
# rocketplot (cmake/Dependencies.cmake): PUBLIC, as the headers of the area plot/ hold its widgets. Qt's OpenGL and
# OpenGLWidgets (the 3D view, Milestone 6): PUBLIC too, as the headers of the area figure3d/ hold a QOpenGLWidget and
# QOpenGLFunctions_3_2_Core.
target_link_libraries(QtRocket_gui PUBLIC QtRocket::core Qt6::Widgets Qt6::Svg Qt6::OpenGL Qt6::OpenGLWidgets
    rocketplot::rocketplot)
# Also every program that includes a GUI header must compile without Qt's keywords: the core's headers call
# Signal::emit(), which Qt's emit macro would break.
target_compile_definitions(QtRocket_gui PUBLIC QT_NO_KEYWORDS)
QtRocket_configure_qt_target(QtRocket_gui)

# The headers of the areas, which their CMakeLists.txt list beside the sources (AUTOMOC reads only listed headers).
set(gui_include_dir ${CMAKE_CURRENT_SOURCE_DIR}/include/QtRocket/gui)
add_subdirectory(src/util)
add_subdirectory(src/settings)
add_subdirectory(src/binding)
add_subdirectory(src/widgets)
add_subdirectory(src/plot)
add_subdirectory(src/tree)
add_subdirectory(src/figure3d)
add_subdirectory(src/figure)
add_subdirectory(src/print)
add_subdirectory(src/configdialog)
add_subdirectory(src/dialogs)
add_subdirectory(src/flightconfig)
add_subdirectory(src/simulation)
add_subdirectory(src/main)
add_subdirectory(src/app)
add_subdirectory(resources)
# The area lists above add the sources: AUTOMOC must notice when one of them changes.
QtRocket_automoc_follows_sources(QtRocket_gui)

# The application. WIN32_EXECUTABLE: no console window on Windows (Qt's entry point provides WinMain).
qt_add_executable(QtRocket WIN32 main.cpp)
target_link_libraries(QtRocket PRIVATE QtRocket::gui)
add_dependencies(QtRocket QtRocket_data)
QtRocket_configure_qt_target(QtRocket)

# What the system's package needs of the program (the bundle on macOS, ...): before install(), which looks at it.
include(GNUInstallDirs)
set(packaged_program QtRocket)
include(${QTROCKET_PACKAGING_DIR}/Target.cmake)
install(TARGETS QtRocket
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT gui
        BUNDLE DESTINATION . COMPONENT gui)
# Qt's licence and the notices of the parts in it, beside NOTICE, which names them. They belong to the program (the
# command-line tool has no Qt), so they are no part of the component docs. The macOS bundle has them inside (Target.cmake).
if(NOT APPLE)
    install(FILES ${PROJECT_SOURCE_DIR}/packaging/licenses/LGPL-3.0.txt
                  ${PROJECT_SOURCE_DIR}/packaging/licenses/QT-THIRD-PARTY-NOTICES.txt
            DESTINATION ${CMAKE_INSTALL_DOCDIR} COMPONENT gui)
endif()
