#include "QtRocket/gui/util/FileNames.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string_view>
#include <system_error>

#include <QByteArray>
#include <QChar>
#include <QImageReader>
#include <QList>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>
#include <QtTypes>

#include "QtRocket/gui/util/QtStrings.h"

namespace QtRocket::Gui
{

namespace
{

/// The suffixes of OpenRocket's image filter, JDK 17's ImageIO.getReaderFileSuffixes() in lower
/// case and sorted (FileHelper.getImageFileFilter(); a probe of Temurin 17.0.20 printed
/// "bmp gif jpeg jpg png tif tiff wbmp").
constexpr std::array<std::string_view, 8> kOpenRocketImageSuffixes{"bmp", "gif", "jpeg", "jpg",
                                                                   "png", "tif", "tiff", "wbmp"};

/// "Image files (<patterns>)" (FileHelper.IMAGES), the patterns separated by spaces.
[[nodiscard]] QString imageFilterOf(const QStringList& patterns)
{
    //: FileHelper.IMAGES
    return FileNames::tr("Image files") + QStringLiteral(" (") + patterns.join(QChar(u' ')) +
           QChar(u')');
}

}  // namespace

std::filesystem::path FileNames::absoluteFile(const std::filesystem::path& file)
{
    std::filesystem::path absolute = file;
    if (!file.is_absolute())
    {
        std::error_code             error;
        const std::filesystem::path current = std::filesystem::current_path(error);
        if (!error)
        {
            absolute = current / file;
        }
    }
    return absolute.make_preferred();
}

bool FileNames::canOpenForReading(const std::filesystem::path& file)
{
    std::error_code error;
    if (std::filesystem::is_directory(file, error))
    {
        return false;
    }
    const std::ifstream stream(file, std::ios::binary);
    return stream.is_open();
}

std::filesystem::path FileNames::forceExtension(const std::filesystem::path& file,
                                                const QString&               extension)
{
    // FileHelper.forceExtension(): the extension of the name is what follows its last dot,
    // unless that dot is its first character.
    const QString   name  = QtStrings::fromPath(file.filename());
    const qsizetype index = name.lastIndexOf(QChar(u'.'));
    const QString   given = index > 0 ? name.mid(index + 1) : QString();
    if (given.toLower() == extension.toLower())
    {
        return file;
    }
    QString absolute = QtStrings::fromPath(absoluteFile(file));
    if (!extension.startsWith(QChar(u'.')))
    {
        absolute += QChar(u'.');
    }
    return QtStrings::toPath(absolute + extension);
}

QString FileNames::csvFilter()
{
    //: FileHelper.CSV_FILTER
    return tr("Comma Separated Files (*.csv)");
}

QString FileNames::allDesignsFilter()
{
    // FileHelper.ALL_DESIGNS_FILTER (".ork", ".ork.gz", ".rkt", ".rkt.gz" and RASAero's ".CDX1" and
    // ".CDX1.gz", which QtRocket does not read), its patterns spelled out.
    //: FileHelper.ALL_DESIGNS_FILTER
    return tr("All rocket designs") + QStringLiteral(" (*.ork *.ork.gz *.rkt *.rkt.gz)");
}

QString FileNames::rockSimDesignFilter()
{
    // FileHelper.ROCKSIM_DESIGN_FILTER (".rkt", ".rkt.gz"), its patterns spelled out.
    //: FileHelper.ROCKSIM_DESIGN_FILTER
    return tr("RockSim designs") + QStringLiteral(" (*.rkt *.rkt.gz)");
}

QString FileNames::svgFilter()
{
    //: FileHelper.SVG_FILTER
    return tr("SVG files (*.svg)");
}

QString FileNames::pdfFilter()
{
    //: FileHelper.PDF_FILTER
    return tr("PDF files (*.pdf)");
}

QString FileNames::imageFilter()
{
    QStringList patterns;
    for (const QByteArray& format : QImageReader::supportedImageFormats())
    {
        patterns.append(QStringLiteral("*.") + QString::fromLatin1(format).toLower());
    }
    patterns.sort();
    patterns.removeDuplicates();
    return imageFilterOf(patterns);
}

QString FileNames::decalImageFilter()
{
    QList<QByteArray> readable;
    for (const QByteArray& format : QImageReader::supportedImageFormats())
    {
        readable.append(format.toLower());
    }
    QStringList patterns;
    for (const std::string_view suffix : kOpenRocketImageSuffixes)
    {
        const QByteArray format(suffix.data(), static_cast<qsizetype>(suffix.size()));
        if (readable.contains(format))
        {
            patterns.append(QStringLiteral("*.") + QString::fromLatin1(format));
        }
    }
    return imageFilterOf(patterns);
}

QString FileNames::pngFilter()
{
    //: FileHelper.PNG_FILTER
    return tr("PNG image (*.png)");
}

QString FileNames::allFilesFilter()
{
    // Swing's FileChooser.acceptAllFileFilterText, with Qt's pattern.
    return tr("All Files") + QStringLiteral(" (*)");
}

}  // namespace QtRocket::Gui
