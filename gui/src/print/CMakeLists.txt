# GUI area print, after figure: what paints the core's print/ (lists of drawing items in PDF points) into a PDF, the
# fonts it embeds first. The only area that writes PDFs (QPdfWriter: cmake/CheckLayers.cmake, rule 2).
# Each source with its header (${gui_include_dir}/print/X.h): AUTOMOC reads only the headers listed here.
target_sources(QtRocket_gui PRIVATE
    DesignReportFigurePainter.cpp ${gui_include_dir}/print/DesignReportFigurePainter.h
    MonteCarloReportChartPainter.cpp ${gui_include_dir}/print/MonteCarloReportChartPainter.h
    NumberAxisTicks.cpp ${gui_include_dir}/print/NumberAxisTicks.h
    PdfDocument.cpp ${gui_include_dir}/print/PdfDocument.h
    PdfFonts.cpp ${gui_include_dir}/print/PdfFonts.h
    PdfText.cpp ${gui_include_dir}/print/PdfText.h
    PrintItemPainter.cpp ${gui_include_dir}/print/PrintItemPainter.h
    PrintPagePainter.cpp ${gui_include_dir}/print/PrintPagePainter.h
)
