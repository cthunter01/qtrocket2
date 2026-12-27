#pragma once

#include <filesystem>

#include <QCoreApplication>
#include <QString>

namespace QtRocket::Gui
{

/// The file names of OpenRocket's file questions (its gui/util/FileHelper.java): the extension a
/// saved file is given, the absolute path Java's File makes, and the name filters the file
/// questions offer (CSV, images, PNG, all files). One copy for every caller: the design files
/// (main/DocumentFileOperations), the fin points' CSV export and their import from an image
/// (configdialog/FreeformFinSetConfig), from Milestone 4 the simulation data's and the simulation
/// table's CSV exports, the wind levels' and the aerodynamic lookup's CSV files and the plots'
/// images (plot/PlotExport, dialogs/plot/PlotDialog), from Milestone 5 the decals'
/// (decalImageFilter()) and the design view's images, and from Milestone 7 the custom
/// expressions' Import, and from Milestone 8 the design files' filters of File > Open and Import
/// (allDesignsFilter(), rockSimDesignFilter()), the SVG export's (svgFilter()) and the PDF's of
/// Print design info (pdfFilter()); and whether a chosen file can be opened for reading
/// (canOpenForReading()).
class FileNames final
{
    Q_DECLARE_TR_FUNCTIONS(FileNames)

public:
    FileNames() = delete;

    /// @p file made absolute as Java's File.getAbsolutePath() makes it: resolved against the
    /// current directory as text, nothing of its name changed (std::filesystem::absolute() on
    /// Windows drops the dots and spaces that end a name), with the platform's separators (Java's
    /// File turns '/' into '\\' on Windows: a file chosen in a file dialog, which Qt names with
    /// '/', and the same file from the command line are one recent file); @p file with the
    /// platform's separators when the current directory is unknown.
    [[nodiscard]] static std::filesystem::path absoluteFile(const std::filesystem::path& file);

    /// Whether @p file can be opened for reading: it exists, is no directory and opens (Java's
    /// FileInputStream, whose FileNotFoundException BasicFrame.open() reports as "File not
    /// found"). The one rule of File > Open's "File not found" (main/DocumentFileOperations) and
    /// of the custom expressions' Import (dialogs/customexpression/CustomExpressionPanel), which
    /// shows a design it cannot load as File > Open shows it (OpenRocket bug 154, its GUI part).
    [[nodiscard]] static bool canOpenForReading(const std::filesystem::path& file);

    /// FileHelper.forceExtension(@p file, @p extension): @p file as it is when the text after the
    /// last dot of its name (a dot that is not its first character) is @p extension, ignoring
    /// case (Java's toLowerCase(Locale.ENGLISH): QString::toLower(), so that the Kelvin sign is a
    /// 'k'); otherwise absoluteFile(@p file) with "." and @p extension added ("x.ork.gz" ->
    /// "x.ork.gz.ork", "a.txt" -> "a.txt.csv", ".ork" -> ".ork.ork", "x." -> "x..ork"). An
    /// @p extension that starts with a dot is added as it is (and then never matches: Java
    /// compares it with the text after the dot).
    [[nodiscard]] static std::filesystem::path forceExtension(const std::filesystem::path& file,
                                                              const QString& extension);

    /// FileHelper.CSV_FILTER as a Qt name filter: "Comma Separated Files (*.csv)".
    [[nodiscard]] static QString csvFilter();

    /// FileHelper.ALL_DESIGNS_FILTER as a Qt name filter: "All rocket designs (*.ork *.ork.gz *.rkt
    /// *.rkt.gz)". Deviations: the patterns are spelled out (decision O10; Java's text is "All
    /// rocket designs (*.ork; *.rkt, *.CDX1)", and its filter takes ".ork", ".ork.gz", ".rkt",
    /// ".rkt.gz", ".CDX1" and ".CDX1.gz", FileHelper.java:36-38); RASAero's *.CDX1, which QtRocket
    /// does not read, is left out.
    [[nodiscard]] static QString allDesignsFilter();

    /// FileHelper.ROCKSIM_DESIGN_FILTER as a Qt name filter: "RockSim designs (*.rkt *.rkt.gz)"
    /// (Java's text: "RockSim designs (*.rkt)", which takes ".rkt.gz" too, FileHelper.java:44-46;
    /// the patterns spelled out, decision O10).
    [[nodiscard]] static QString rockSimDesignFilter();

    /// FileHelper.SVG_FILTER as a Qt name filter: "SVG files (*.svg)".
    [[nodiscard]] static QString svgFilter();

    /// FileHelper.PDF_FILTER as a Qt name filter: "PDF files (*.pdf)".
    [[nodiscard]] static QString pdfFilter();

    /// FileHelper.getImageFileFilter() as a Qt name filter: "Image files" (FileHelper.IMAGES) and
    /// the suffixes of the formats QImageReader reads, "*.<format>" in lower case, sorted, without
    /// duplicates, separated by spaces as Qt's name filters are (Java lists the suffixes of
    /// ImageIO's readers, separated by "; "): "Image files (*.bmp *.gif *.jpeg *.jpg ...)".
    [[nodiscard]] static QString imageFilter();

    /// The filter of a decal's image file (DecalModel.java:115, its "Select file": also
    /// FileHelper.getImageFileFilter()) as a Qt name filter: "Image files" (FileHelper.IMAGES) and
    /// the suffixes OpenRocket's filter lists, those of JDK 17's ImageIO readers (bmp, gif, jpeg,
    /// jpg, png, tif, tiff, wbmp: ImageIO.getReaderFileSuffixes(), probed), each one whose format
    /// QImageReader reads too, in that order: "Image files (*.bmp *.gif *.jpeg *.jpg *.png ...)"
    /// (without *.tif and *.tiff where Qt has no TIFF plugin, as CI's has not).
    ///
    /// Deviation from imageFilter(), which lists every format Qt reads (the fin import, whose image
    /// only QtRocket reads): a decal's bytes go into the design file, where OpenRocket reads them
    /// through ImageIO, so the formats only Qt's plugins read (svg, webp, ico, tga, ...) are left
    /// out, as they would make a design whose decal OpenRocket cannot show. "All Files" (with
    /// allFilesFilter()) still offers every file, as Java's file chooser does.
    [[nodiscard]] static QString decalImageFilter();

    /// FileHelper.PNG_FILTER as a Qt name filter: "PNG image (*.png)".
    [[nodiscard]] static QString pngFilter();

    /// The file chooser's accept-all filter (Swing's FileChooser.acceptAllFileFilterText) as a Qt
    /// name filter: "All Files (*)".
    [[nodiscard]] static QString allFilesFilter();
};

}  // namespace QtRocket::Gui
