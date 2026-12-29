// The fonts of the printed pages (print/PdfFonts): the embedded files, the em fonts Qt makes of
// them, which must be the bundled files' whatever fonts the machine has, their widths beside the
// core's, and what registering them leaves alone. OpenRocket has no counterpart to test (its
// ITextHelper hands the font file to iText).

#include "QtRocket/gui/print/PdfFonts.h"

#include <array>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

#include <QApplication>
#include <QByteArray>
#include <QChar>
#include <QCoreApplication>
#include <QFile>
#include <QFont>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QIODevice>
#include <QList>
#include <QObject>
#include <QRawFont>
#include <QSignalSpy>
#include <QString>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "TestPaths.h"

namespace QtRocket::Gui
{

namespace
{

using PdfFontsTest = Gui::Test::GuiTest;
using Face         = PdfFonts::Face;

constexpr std::array kFaces{Face::SANS, Face::SERIF};

/// The name of @p face for a message.
[[nodiscard]] std::string_view nameOf(Face face)
{
    return face == Face::SANS ? "SANS" : "SERIF";
}

/// The bytes of the bundled file of @p face, or nothing after a failure.
[[nodiscard]] QByteArray bundledFile(Face face)
{
    const std::filesystem::path path  = QtRocket::Test::dataDir() / "fonts" / "dejavu" /
                                        (face == Face::SANS ? "DejaVuSans.ttf" : "DejaVuSerif.ttf");
    const Result<std::string>   bytes = readTextFile(path);
    if (!bytes.has_value())
    {
        ADD_FAILURE() << pathToUtf8(path) << ": " << bytes.error().message;
        return {};
    }
    return QByteArray::fromStdString(*bytes);
}

/// The bytes of the resource @p path, or nothing after a failure.
[[nodiscard]] QByteArray resourceBytes(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        ADD_FAILURE() << path.toStdString() << " does not open";
        return {};
    }
    return file.readAll();
}

/// The fonts, or null after a failure.
[[nodiscard]] const PdfFonts* pdfFonts()
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        ADD_FAILURE() << fonts.error().toString();
        return nullptr;
    }
    return &*fonts;
}

/// The application, for a QSignalSpy on its font database.
[[nodiscard]] const QGuiApplication* application()
{
    return qobject_cast<const QGuiApplication*>(QCoreApplication::instance());
}

/// The characters from @p first to @p last but the soft hyphen, which Qt shows in no text.
[[nodiscard]] QString charactersBetween(char16_t first, char16_t last)
{
    constexpr char16_t kSoftHyphen = 0x00AD;
    QString            text;
    for (char16_t character = first; character <= last; ++character)
    {
        if (character != kSoftHyphen)
        {
            text.append(QChar(character));
        }
    }
    return text;
}

/// Expects @p text in the em font of @p face to be as wide as the core measures it: the core cuts
/// each character's advance to whole thousandths of the size (iText's integer division), Qt keeps
/// the fraction.
void expectTheCoresWidth(const PdfFonts& fonts, Face face, const QString& text)
{
    const double advance = QFontMetricsF(fonts.font(face)).horizontalAdvance(text);
    const double units   = fonts.metrics(face).textWidthUnits(QtStrings::toUtf8(text));
    EXPECT_LE(units, advance) << nameOf(face) << " " << text.toStdString();
    EXPECT_LT(advance, units + static_cast<double>(text.size()) + 1.0)
        << nameOf(face) << " " << text.toStdString();
}

/// Expects @p font to have the em font's size and strategy.
void expectTheEmFontsSizeAndStrategy(const QFont& font)
{
    EXPECT_EQ(font.pixelSize(), PdfFonts::kEmPixels);
    EXPECT_EQ(font.hintingPreference(), QFont::PreferNoHinting);
    EXPECT_FALSE(font.kerning());
    // Outlines, no glyph of another font for a missing character, no ligature.
    constexpr int kStrategy = QFont::PreferOutline | QFont::NoFontMerging | QFont::PreferNoShaping;
    EXPECT_EQ(static_cast<int>(font.styleStrategy()), kStrategy);
}

/// Expects @p font to be the regular face of its family.
void expectTheRegularFace(const QFont& font)
{
    EXPECT_EQ(font.weight(), QFont::Normal);
    EXPECT_FALSE(font.bold());
    EXPECT_EQ(font.style(), QFont::StyleNormal);
    // The bundled face's among the family's, an installed version of it included.
    EXPECT_EQ(font.styleName(), QStringLiteral("Book"));
    EXPECT_EQ(font.stretch(), QFont::Unstretched);
}

/// Expects @p font to space, change and mark no character.
void expectPlainText(const QFont& font)
{
    EXPECT_EQ(font.letterSpacing(), 0.0);
    EXPECT_EQ(font.wordSpacing(), 0.0);
    EXPECT_EQ(font.capitalization(), QFont::MixedCase);
    EXPECT_FALSE(font.underline() || font.overline() || font.strikeOut());
}

/// Expects @p font to be the em font of its family in every property.
void expectTheEmFont(const QFont& font)
{
    expectTheEmFontsSizeAndStrategy(font);
    expectTheRegularFace(font);
    expectPlainText(font);
}

/// Expects a text's width in @p face to be the metrics' and the measurer's at the size.
void expectTheMeasurersWidth(const PdfFonts& fonts, Face face)
{
    const float width = fonts.textWidth(face, "Altitude", 9.0F);
    EXPECT_EQ(width, fonts.metrics(face).textWidth("Altitude", 9.0F)) << nameOf(face);
    EXPECT_EQ(width, fonts.measurer(face).textWidth("Altitude", ReportTextStyle::normalStyle()))
        << nameOf(face);
    EXPECT_EQ(fonts.textWidth(face, "", 9.0F), 0.0F);
    // A control character has no width (ReportTextMeasurer).
    EXPECT_EQ(fonts.textWidth(face, "\tAltitude", 9.0F), width) << nameOf(face);
}

/// Expects the character U+4E2D, which @p face lacks, to be drawn as glyph 0 and to be as wide as
/// the core measures it.
void expectTheBoxOfAMissingCharacter(const PdfFonts& fonts, Face face)
{
    const QString missing(QChar(0x4E2D));
    EXPECT_FALSE(fonts.metrics(face).hasGlyph(U'\u4E2D')) << nameOf(face);
    const QRawFont raw = QRawFont::fromFont(fonts.font(face));
    EXPECT_EQ(raw.glyphIndexesForString(missing), QList<quint32>{0}) << nameOf(face);
    const int width = fonts.metrics(face).missingGlyphWidth();
    EXPECT_GT(width, 0);
    EXPECT_EQ(fonts.textWidth(face, QtStrings::toUtf8(missing), 1000.0F),
              static_cast<float>(width) * 0.001F * 1000.0F)
        << nameOf(face);
    const double advance = QFontMetricsF(fonts.font(face)).horizontalAdvance(missing);
    EXPECT_LE(width, advance) << nameOf(face);
    EXPECT_LT(advance, width + 1.0) << nameOf(face);
}

/// Expects the ascent and the descent of @p face to be Qt's of the em font, as shares of its size.
void expectTheEmFontsAscentAndDescent(const PdfFonts& fonts, Face face)
{
    const QFontMetricsF metrics(fonts.font(face));
    EXPECT_DOUBLE_EQ(fonts.ascent(face), metrics.ascent() / 1000.0) << nameOf(face);
    EXPECT_DOUBLE_EQ(fonts.descent(face), metrics.descent() / 1000.0) << nameOf(face);
    // 0.928 and 0.236 for DejaVu Sans on Linux.
    EXPECT_GT(fonts.ascent(face), 0.7) << nameOf(face);
    EXPECT_LT(fonts.ascent(face), 1.2) << nameOf(face);
    EXPECT_GT(fonts.descent(face), 0.1) << nameOf(face);
    EXPECT_LT(fonts.descent(face), 0.5) << nameOf(face);
}

TEST_F(PdfFontsTest, TheProgramHoldsTheBundledFilesByteForByte)
{
    EXPECT_EQ(PdfFonts::resourcePath(Face::SANS), QStringLiteral(":/fonts/dejavu-sans.ttf"));
    EXPECT_EQ(PdfFonts::resourcePath(Face::SERIF), QStringLiteral(":/fonts/dejavu-serif.ttf"));
    const QByteArray sans = resourceBytes(PdfFonts::resourcePath(Face::SANS));
    EXPECT_TRUE(sans == bundledFile(Face::SANS));
    EXPECT_TRUE(resourceBytes(PdfFonts::resourcePath(Face::SERIF)) == bundledFile(Face::SERIF));
    // DejaVuSans.ttf of the official release dejavu-fonts-ttf-2.33 (the Serif, OpenRocket's file,
    // is pinned by the core's ReportFontMetricsTests).
    EXPECT_EQ(sans.size(), 720012);
    EXPECT_EQ(sha256Hex(std::as_bytes(std::span<const char>(sans))),
              "2e108a6d8a628e51da033273afdd043910ca5e6b8dc5618f94d08b35b1a888ee");
}

TEST_F(PdfFontsTest, EachTextOfThePagesHasItsFace)
{
    EXPECT_EQ(PdfFonts::faceOf(PrintItem::Font::SANS_SERIF), Face::SANS);
    EXPECT_EQ(PdfFonts::faceOf(PrintItem::Font::REPORT_SERIF), Face::SERIF);
}

TEST_F(PdfFontsTest, TheFontsAreTheEmFontsOfTheTwoFamilies)
{
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    EXPECT_EQ(PdfFonts::kEmPixels, 1000);
    EXPECT_EQ(fonts->font(Face::SANS).family(), QStringLiteral("DejaVu Sans"));
    EXPECT_EQ(fonts->font(Face::SERIF).family(), QStringLiteral("DejaVu Serif"));
    expectTheEmFont(fonts->font(Face::SANS));
    expectTheEmFont(fonts->font(Face::SERIF));
}

TEST_F(PdfFontsTest, AFontOfThePagesTakesNothingFromTheApplicationsFont)
{
    // QPainter::setFont() fills in what a font leaves open from the font of its device, the
    // application's: here one with every property set.
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    QFont other(QStringLiteral("Some Family"), 20, QFont::Black, true);
    other.setStyleName(QStringLiteral("Bold Condensed"));
    other.setStyleHint(QFont::Monospace, QFont::NoAntialias);
    other.setHintingPreference(QFont::PreferFullHinting);
    other.setKerning(true);
    other.setStretch(QFont::Condensed);
    other.setLetterSpacing(QFont::PercentageSpacing, 150.0);
    other.setWordSpacing(7.0);
    other.setCapitalization(QFont::AllUppercase);
    other.setUnderline(true);
    other.setOverline(true);
    other.setStrikeOut(true);
    for (const Face face : kFaces)
    {
        const QFont resolved = fonts->font(face).resolve(other);
        EXPECT_EQ(resolved, fonts->font(face)) << nameOf(face);
        expectTheEmFont(resolved);
    }
}

TEST_F(PdfFontsTest, QtDrawsWithTheBundledFilesWhateverIsInstalled)
{
    // A DejaVu of another version installed on the machine has other glyphs and widths: this test
    // fails where Qt draws with it.
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    EXPECT_TRUE(PdfFonts::isBundledFace(fonts->font(Face::SANS), Face::SANS));
    EXPECT_TRUE(PdfFonts::isBundledFace(fonts->font(Face::SERIF), Face::SERIF));
    EXPECT_FALSE(PdfFonts::isBundledFace(fonts->font(Face::SANS), Face::SERIF));
    EXPECT_FALSE(PdfFonts::isBundledFace(fonts->font(Face::SERIF), Face::SANS));
}

TEST_F(PdfFontsTest, TheFontsAreRegisteredOnce)
{
    const Result<PdfFonts>* const first = &PdfFonts::instance();
    EXPECT_TRUE(first->has_value());
    const QSignalSpy changes(application(), &QGuiApplication::fontDatabaseChanged);
    ASSERT_TRUE(changes.isValid());
    EXPECT_EQ(&PdfFonts::instance(), first);
    EXPECT_EQ(changes.count(), 0);
}

TEST_F(PdfFontsTest, TheApplicationsFontStaysAsItIs)
{
    // Its family and size alone: where the application's font is an installed DejaVu, Qt draws it
    // with the bundled version from the registration on (the class comment).
    const QFont     font = QApplication::font();
    const QFontInfo before(font);
    const QString   family = before.family();
    const double    size   = before.pointSizeF();
    ASSERT_NE(pdfFonts(), nullptr);
    EXPECT_EQ(QApplication::font(), font);
    const QFontInfo after(QApplication::font());
    EXPECT_EQ(after.family(), family);
    EXPECT_EQ(after.pointSizeF(), size);
}

TEST_F(PdfFontsTest, ATextIsAsWideAsTheCoreMeasuresIt)
{
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    for (const Face face : kFaces)
    {
        expectTheCoresWidth(*fonts, face, QStringLiteral("Altitude"));
        // Pairs that kerning and ligatures would draw closer.
        expectTheCoresWidth(*fonts, face, QStringLiteral("office fluffy AVAVA Tomato"));
        expectTheCoresWidth(*fonts, face, charactersBetween(0x0020, 0x007E));
        expectTheCoresWidth(*fonts, face, charactersBetween(0x00A0, 0x00FF));
    }
    // The widths iText gives the reports' font (the probe report-layout), and another font's.
    EXPECT_EQ(fonts->metrics(Face::SERIF).textWidthUnits("Altitude"), 4037);
    EXPECT_NE(fonts->metrics(Face::SANS).textWidthUnits("Altitude"), 4037);
}

TEST_F(PdfFontsTest, TextWidthIsTheMeasurersAtTheSize)
{
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    expectTheMeasurersWidth(*fonts, Face::SANS);
    expectTheMeasurersWidth(*fonts, Face::SERIF);
}

TEST_F(PdfFontsTest, AMissingCharacterIsTheBoxOfItsFont)
{
    // OpenRocket bug 239: a character the font lacks is its glyph 0, as the core measures it, and
    // no other font's glyph.
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    expectTheBoxOfAMissingCharacter(*fonts, Face::SANS);
    expectTheBoxOfAMissingCharacter(*fonts, Face::SERIF);
}

TEST_F(PdfFontsTest, TheAscentAndTheDescentAreSharesOfTheSize)
{
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    expectTheEmFontsAscentAndDescent(*fonts, Face::SANS);
    expectTheEmFontsAscentAndDescent(*fonts, Face::SERIF);
}

TEST_F(PdfFontsTest, AFontThatCannotBeUsedIsAnErrorThatNamesIt)
{
    const QSignalSpy changes(application(), &QGuiApplication::fontDatabaseChanged);
    const QString    sans    = PdfFonts::resourcePath(Face::SANS);
    const QString    serif   = PdfFonts::resourcePath(Face::SERIF);
    const QString    missing = QStringLiteral(":/fonts/no-such-font.ttf");
    const QString    noFont  = QStringLiteral(":/licenses/dejavu-fonts-license.txt");

    const Result<PdfFonts> withoutSans = PdfFonts::create(missing, serif);
    ASSERT_FALSE(withoutSans.has_value());
    EXPECT_EQ(withoutSans.error().code, ErrorCode::NOT_FOUND);
    EXPECT_EQ(withoutSans.error().message,
              "The font DejaVu Sans (:/fonts/no-such-font.ttf) is missing from the program");

    const Result<PdfFonts> withoutSerif = PdfFonts::create(sans, missing);
    ASSERT_FALSE(withoutSerif.has_value());
    EXPECT_EQ(withoutSerif.error().message,
              "The font DejaVu Serif (:/fonts/no-such-font.ttf) is missing from the program");

    const Result<PdfFonts> withAText = PdfFonts::create(sans, noFont);
    ASSERT_FALSE(withAText.has_value());
    EXPECT_EQ(withAText.error().code, ErrorCode::UNSUPPORTED_FORMAT);
    EXPECT_TRUE(withAText.error().message.starts_with(
        "The font DejaVu Serif (:/licenses/dejavu-fonts-license.txt) cannot be read: "))
        << withAText.error().message;

    // An error registers nothing, not even the font that is whole.
    EXPECT_EQ(changes.count(), 0);
}

}  // namespace

}  // namespace QtRocket::Gui
