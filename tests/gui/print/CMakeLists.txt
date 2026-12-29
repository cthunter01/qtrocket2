# The tests of the GUI area print (gui/src/print): XTests.cpp for the class X, lower_snake_case_tests.cpp for tests
# about no one class, in alphabetical order (ignoring case). A header here and one of tests/core/print never share a
# name: both are included as print/X.h.
target_sources(QtRocket_gui_tests PRIVATE
    ChartPaintChecks.cpp
    ChartPaintChecksTests.cpp
    DesignReportFigurePainterTests.cpp
    HandMadePdf.cpp
    monte_carlo_report_pages_golden_tests.cpp
    MonteCarloReportChartPainterTests.cpp
    MonteCarloReportPagesTests.cpp
    NumberAxisTicksTests.cpp
    PaintedItems.cpp
    PaintedItemsTests.cpp
    PdfDocumentTests.cpp
    PdfFontsTests.cpp
    PdfReadback.cpp
    PdfReadbackTests.cpp
    PdfTextTests.cpp
    print_item_paint_golden_tests.cpp
    print_report_pages_golden_tests.cpp
    print_templates_pages_golden_tests.cpp
    PrintItemPainterTests.cpp
    PrintPageChecks.cpp
    PrintPagePainterTests.cpp
    report_model_checks_tests.cpp
)
