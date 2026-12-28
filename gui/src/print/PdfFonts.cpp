#include "QtRocket/gui/print/PdfFonts.h"

#include <array>
#include <expected>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <QByteArray>
#include <QCoreApplication>
#include <QDataStream>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QIODevice>
#include <QObject>
#include <QRawFont>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QtContainerFwd>
#include <QtTypes>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportFontMetrics.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

using Face = PdfFonts::Face;

/// The font of @p face with its file @p path, for a message.
[[nodiscard]] std::string fontName(Face face, const QString& path)
{
    return std::format("{} ({})", face == Face::SANS ? "DejaVu Sans" : "DejaVu Serif",
                       QtStrings::toUtf8(path));
}

/// The bytes of the file @p path; nothing when it cannot be read.
[[nodiscard]] QByteArray fileBytes(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        return {};
    }
    return file.readAll();
}

/// A font file read, and its metrics.
struct FontFile
{
    std::string       name;
    QByteArray        bytes;
    ReportFontMetrics metrics;
};

[[nodiscard]] Result<FontFile> readFontFile(Face face, const QString& path)
{
    std::string name  = fontName(face, path);
    QByteArray  bytes = fileBytes(path);
    if (bytes.isEmpty())
    {
        return fail(ErrorCode::NOT_FOUND,
                    std::format("The font {} is missing from the program", name));
    }
    Result<ReportFontMetrics> metrics =
        ReportFontMetrics::fromBytes(std::as_bytes(std::span<const char>(bytes)));
    if (!metrics.has_value())
    {
        return fail(metrics.error().code,
                    std::format("The font {} cannot be read: {}", name, metrics.error().message));
    }
    return FontFile{
        .name = std::move(name), .bytes = std::move(bytes), .metrics = std::move(*metrics)};
}

/// Registers @p file with Qt: the family it is known by from now on.
[[nodiscard]] Result<QString> registerFont(const FontFile& file)
{
    // Qt lists the machine's fonts at the first question. They come first here, always: of two
    // faces of one family, style and style name, the one registered last is drawn with.
    static_cast<void>(QFontDatabase::families());
    const int         id = QFontDatabase::addApplicationFontFromData(file.bytes);
    const QStringList families =
        id == -1 ? QStringList() : QFontDatabase::applicationFontFamilies(id);
    if (families.isEmpty())
    {
        return fail(ErrorCode::UNSUPPORTED_FORMAT,
                    std::format("The font {} cannot be registered", file.name));
    }
    return families.front();
}

/// The table head of the TrueType font @p font (big-endian, as QDataStream reads); nothing for
/// bytes without one.
[[nodiscard]] QByteArray headTableOf(const QByteArray& font)
{
    constexpr quint32 kHeadTag = 0x68656164U;  // "head"
    // The directory: the version, the number of tables, three numbers for a binary search, then
    // each table's tag, checksum, offset and length.
    constexpr qint64 kSearchNumbersSize = 6;
    QDataStream      directory(font);
    quint32          version    = 0;
    quint16          tableCount = 0;
    directory >> version >> tableCount;
    directory.skipRawData(kSearchNumbersSize);
    for (quint16 table = 0; table < tableCount && directory.status() == QDataStream::Ok; ++table)
    {
        quint32 tag      = 0;
        quint32 checksum = 0;
        quint32 offset   = 0;
        quint32 length   = 0;
        directory >> tag >> checksum >> offset >> length;
        if (tag == kHeadTag)
        {
            return font.mid(qsizetype{offset}, qsizetype{length});
        }
    }
    return {};
}

/// The table head of @p face's embedded file, read once.
[[nodiscard]] const QByteArray& embeddedHeadTable(Face face)
{
    static const std::array kHeadTables{
        headTableOf(fileBytes(PdfFonts::resourcePath(Face::SANS))),
        headTableOf(fileBytes(PdfFonts::resourcePath(Face::SERIF))),
    };
    return face == Face::SANS ? kHeadTables.front() : kHeadTables.back();
}

}  // namespace

PdfFonts::PdfFonts(FaceFont sans, FaceFont serif) noexcept
  : m_sans(std::move(sans)), m_serif(std::move(serif))
{
}

PdfFonts::Face PdfFonts::faceOf(PrintItem::Font font)
{
    switch (font)
    {
        case PrintItem::Font::SANS_SERIF:
            return Face::SANS;
        case PrintItem::Font::REPORT_SERIF:
            return Face::SERIF;
    }
    QTROCKET_UNREACHABLE();
}

const Result<PdfFonts>& PdfFonts::instance()
{
    static const Result<PdfFonts> kInstance =
        create(resourcePath(Face::SANS), resourcePath(Face::SERIF));
    return kInstance;
}

Result<PdfFonts> PdfFonts::create(const QString& sansFile, const QString& serifFile)
{
    // Qt's font database is the QGuiApplication's; the fonts are used on its thread.
    const auto* const application =
        qobject_cast<const QGuiApplication*>(QCoreApplication::instance());
    QTROCKET_ASSERT(application != nullptr);
    QTROCKET_ASSERT(application->thread() == QThread::currentThread());

    // Both files are read before one is registered: an error registers nothing.
    Result<FontFile> sans = readFontFile(Face::SANS, sansFile);
    if (!sans.has_value())
    {
        return std::unexpected(sans.error());
    }
    Result<FontFile> serif = readFontFile(Face::SERIF, serifFile);
    if (!serif.has_value())
    {
        return std::unexpected(serif.error());
    }
    const Result<QString> sansFamily = registerFont(*sans);
    if (!sansFamily.has_value())
    {
        return std::unexpected(sansFamily.error());
    }
    const Result<QString> serifFamily = registerFont(*serif);
    if (!serifFamily.has_value())
    {
        return std::unexpected(serifFamily.error());
    }
    return PdfFonts(makeFaceFont(*sansFamily, std::move(sans->metrics)),
                    makeFaceFont(*serifFamily, std::move(serif->metrics)));
}

PdfFonts::FaceFont PdfFonts::makeFaceFont(const QString& family, ReportFontMetrics metrics)
{
    const QFontMetricsF                 em(emFont(family));
    std::unique_ptr<ReportTextMeasurer> measurer = ReportTextMeasurer::forFont(metrics);
    return {.family   = family,
            .metrics  = std::move(metrics),
            .measurer = std::move(measurer),
            .ascent   = em.ascent() / kEmPixels,
            .descent  = em.descent() / kEmPixels};
}

QFont PdfFonts::emFont(const QString& family)
{
    QFont font(family);
    font.setPixelSize(kEmPixels);
    // Outlines only, no other font's glyph for a missing character, no ligature.
    font.setStyleHint(QFont::AnyStyle, static_cast<QFont::StyleStrategy>(QFont::PreferOutline |
                                                                         QFont::NoFontMerging |
                                                                         QFont::PreferNoShaping));
    font.setHintingPreference(QFont::PreferNoHinting);
    font.setKerning(false);
    // The name of the bundled face among the family's. An installed version of it may have another
    // (Fedora's fontconfig says "Regular"), and is then a face of its own in Qt, the first of the
    // two when only the weight, the style and the stretch are asked for.
    font.setStyleName(QStringLiteral("Book"));
    // The defaults, set so that nothing of the application's font takes their place.
    font.setWeight(QFont::Normal);
    font.setStyle(QFont::StyleNormal);
    font.setStretch(QFont::Unstretched);
    font.setLetterSpacing(QFont::AbsoluteSpacing, 0.0);
    font.setWordSpacing(0.0);
    font.setCapitalization(QFont::MixedCase);
    font.setUnderline(false);
    font.setOverline(false);
    font.setStrikeOut(false);
    return font;
}

QFont PdfFonts::font(Face face) const
{
    return emFont(faceFont(face).family);
}

const ReportFontMetrics& PdfFonts::metrics(Face face) const noexcept
{
    return faceFont(face).metrics;
}

const ReportTextMeasurer& PdfFonts::measurer(Face face) const noexcept
{
    return *faceFont(face).measurer;
}

float PdfFonts::textWidth(Face face, std::string_view text, float size) const
{
    return measurer(face).textWidth(
        text, ReportTextStyle{.size = size, .bold = false, .color = Color::black()});
}

double PdfFonts::ascent(Face face) const noexcept
{
    return faceFont(face).ascent;
}

double PdfFonts::descent(Face face) const noexcept
{
    return faceFont(face).descent;
}

QString PdfFonts::resourcePath(Face face)
{
    switch (face)
    {
        case Face::SANS:
            return QStringLiteral(":/fonts/dejavu-sans.ttf");
        case Face::SERIF:
            return QStringLiteral(":/fonts/dejavu-serif.ttf");
    }
    QTROCKET_UNREACHABLE();
}

bool PdfFonts::isBundledFace(const QFont& font, Face face)
{
    const QByteArray& embedded = embeddedHeadTable(face);
    return !embedded.isEmpty() && QRawFont::fromFont(font).fontTable("head") == embedded;
}

}  // namespace QtRocket::Gui
