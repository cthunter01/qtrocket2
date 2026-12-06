# The tests of the GUI area figure3d (gui/src/figure3d): XTests.cpp for the class X, lower_snake_case_tests.cpp
# for tests about no one class, in alphabetical order (ignoring case). A test that makes an OpenGL context belongs to
# a gl suite, named <Class>OpenGl in a file whose name contains OpenGl (CLAUDE.md, lint.layers; the fixture's own:
# OpenGlEnvironmentTest); no other does. The ctest gui.opengl runs them (tests/gui/CMakeLists.txt).
target_sources(QtRocket_gui_tests PRIVATE
    figure3d_resources_tests.cpp
    OpenGlEnvironmentTests.cpp
)
