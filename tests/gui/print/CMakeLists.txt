# The tests of the GUI area print (gui/src/print): XTests.cpp for the class X, lower_snake_case_tests.cpp for tests
# about no one class, in alphabetical order (ignoring case). A header here and one of tests/core/print never share a
# name: both are included as print/X.h.
target_sources(QtRocket_gui_tests PRIVATE
    PdfFontsTests.cpp
    report_model_checks_tests.cpp
)
