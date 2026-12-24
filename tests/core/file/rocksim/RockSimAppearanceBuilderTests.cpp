#include "QtRocket/file/rocksim/RockSimAppearanceBuilder.h"

#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/FileSystemAttachmentFactory.h"
#include "QtRocket/file/ZipFileAttachmentFactory.h"
#include "QtRocket/file/openrocket/DesignFiles.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/RockSimAttachmentFactory.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "TestTempDir.h"
#include "file/RawZip.h"
#include "file/openrocket/HandlerTestSupport.h"

// RockSimAppearanceBuilder: the appearance of a RockSim part. The texts of the warnings are
// OpenRocket's, as its import of the scout's mutated files printed them
// (handoff/m8-scout/evidence/m8-scout-rocksim-import/edge-output-clean.txt: E19 and E20), and
// the JDK's messages a probe of JDK 17 printed.

namespace
{

using QtRocket::Color;
using QtRocket::Decal;
using QtRocket::DocumentConfig;
using QtRocket::DocumentLoadingContext;
using QtRocket::ErrorCode;
using QtRocket::FileSystemAttachmentFactory;
using QtRocket::LoaderWarnings;
using QtRocket::Result;
using QtRocket::RockSimAppearanceBuilder;
using QtRocket::RockSimAttachmentFactory;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::TempDir;
using QtRocket::Test::warningTexts;

using Texts = std::vector<std::string>;

/// The texture of the RockSim-written test files (96 of their 147 textures; the others add
/// "rotate=(0)" and write "flipr=(0)|flips=(0)").
constexpr std::string_view kFileTexture =
    "file=()|position=(0,0,0)|origin=(0.5,0.5,0.5)|scale=(1,1,1)|repeat=(1)|interpolate=(0)|"
    "flipr(0)|flips(0)|flipt=(0)|preventseam=(1)";

/// The texture of the scout's E20-texture-noparen.rkt: a first part without '('.
constexpr std::string_view kNoParenTexture =
    "garbage|file=()|position=(0,0,0)|origin=(0.5,0.5,0.5)|scale=(1,1,1)|repeat=(1)|"
    "interpolate=(0)|flipr(0)|flips(0)|flipt=(0)|preventseam=(1)";

/// OpenRocket's warning for the element @p element, whose text is @p content, that failed with
/// Java's exception message @p message: "Could not convert <element> value of <content>:
/// <message>".
[[nodiscard]] std::string conversionWarning(std::string_view element, std::string_view content,
                                            std::string_view message)
{
    return std::format("Could not convert {} value of {}: {}", element, content, message);
}

/// The message of the failure of @p result, or "" when there is none.
template <class T>
[[nodiscard]] std::string failureOf(const Result<T>& result)
{
    return result.has_value() ? std::string() : result.error().message;
}

/// The colour @p result holds, or an impossible one when it failed.
[[nodiscard]] Color colorOf(const Result<Color>& result)
{
    return result.value_or(Color{-1, -1, -1, -1});
}

// ------------------------------------------------------------------------------ parseColor

TEST(RockSimAppearanceBuilder, ParseColorKnowsFiveNames)
{
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("blue")), (Color{0, 0, 255}));
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("white")), (Color{255, 255, 255}));
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("red")), (Color{255, 0, 0}));
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("green")), (Color{0, 255, 0}));
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("black")), (Color{0, 0, 0}));
    // Compared exactly: "Blue" is no name, and no rgb() either.
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("Blue")),
              "For input string: \"Blue\"");
}

TEST(RockSimAppearanceBuilder, ParseColorReadsTheThreeNumbersOfRgb)
{
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("rgb(0,0,250)")), (Color{0, 0, 250}));
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("rgb(54,250,21)")),
              (Color{54, 250, 21}));
    // Every "rgb(" and every ')' is taken out; a fourth number is not read.
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("1,2,3)")), (Color{1, 2, 3}));
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("rgb(1,2,3,x)")), (Color{1, 2, 3}));
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("rgb(+1,2,3)")), (Color{1, 2, 3}));
    // The colour is opaque.
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("rgb(1,2,3)")).alpha(), 255);
}

TEST(RockSimAppearanceBuilder, ParseColorFailsWithTheMessagesOfJavasExceptions)
{
    // ArrayIndexOutOfBoundsException (E19's "rgb(1)", OpenRocket bug 176's "rgb(1,2)").
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("rgb(1)")),
              "Index 1 out of bounds for length 1");
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("rgb(1,2)")),
              "Index 2 out of bounds for length 2");
    // String.split drops the trailing empty fields.
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("rgb(,)")),
              "Index 0 out of bounds for length 0");
    // NumberFormatException, in the order Java reads the numbers.
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("rgb()")), "For input string: \"\"");
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("rgb(x,1)")),
              "For input string: \"x\"");
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("rgb(1, 2,3)")),
              "For input string: \" 2\"");
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("rgb(1,2,3.0)")),
              "For input string: \"3.0\"");
    EXPECT_EQ(RockSimAppearanceBuilder::parseColor("rgb(1,2)").error().code,
              ErrorCode::INVALID_ARGUMENT);
}

// OpenRocket bug 176: Java's ORColor stores the channels as they are.
TEST(RockSimAppearanceBuilder, ParseColorRefusesAChannelOutsideItsRange)
{
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("rgb(300,0,0)")),
              "Color parameter outside of expected range: Red");
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("rgb(300,-1,256)")),
              "Color parameter outside of expected range: Red Green Blue");
    EXPECT_EQ(failureOf(RockSimAppearanceBuilder::parseColor("rgb(0,0,-1)")),
              "Color parameter outside of expected range: Blue");
    EXPECT_EQ(colorOf(RockSimAppearanceBuilder::parseColor("rgb(255,0,255)")),
              (Color{255, 0, 255}));
}

TEST(RockSimAppearanceBuilder, WeightTruncatesTheChannelsAndKeepsTheAlpha)
{
    EXPECT_EQ(RockSimAppearanceBuilder::weight(Color{100, 51, 255, 7}, 0.5),
              (Color{50, 25, 127, 7}));
    EXPECT_EQ(RockSimAppearanceBuilder::weight(Color{100, 51, 255, 7}, -0.5),
              (Color{-50, -25, -127, 7}));
}

// ------------------------------------------------------------------- the paint elements

TEST(RockSimAppearanceBuilder, DiffuseColorIsThePaint)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("DiffuseColor", "rgb(255,102,51)", warnings);
    EXPECT_EQ(builder.getPaint(), (Color{255, 102, 51}));
    builder.processElement("DiffuseColor", "blue", warnings);
    EXPECT_EQ(builder.getPaint(), (Color{0, 0, 255}));
    EXPECT_EQ(warnings.size(), 0U);
}

TEST(RockSimAppearanceBuilder, ADiffuseColorThatCannotBeReadGivesJavasWarning)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    // OpenRocket's warning for E19-diffusecolor-bad.rkt.
    builder.processElement("DiffuseColor", "rgb(1)", warnings);
    // OpenRocket bug 176.
    builder.processElement("DiffuseColor", "rgb(256,0,0)", warnings);
    // Not trimmed, unlike <Color>.
    builder.processElement("DiffuseColor", " blue", warnings);
    EXPECT_EQ(
        warningTexts(warnings),
        (Texts{conversionWarning("DiffuseColor", "rgb(1)", "Index 1 out of bounds for length 1"),
               conversionWarning("DiffuseColor", "rgb(256,0,0)",
                                 "Color parameter outside of expected range: Red"),
               conversionWarning("DiffuseColor", " blue", "For input string: \" blue\"")}));
    // The paint stays the default.
    EXPECT_EQ(builder.getPaint(), (Color{187, 187, 187}));
}

TEST(RockSimAppearanceBuilder, OpacityIsThePaintsAlpha)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("Opacity", "0.5", warnings);
    EXPECT_EQ(builder.getPaint().alpha(), 127);
    builder.processElement("Opacity", "1.", warnings);
    EXPECT_EQ(builder.getPaint().alpha(), 255);
    // A paint after it is opaque again.
    builder.processElement("Opacity", "0", warnings);
    builder.processElement("DiffuseColor", "red", warnings);
    EXPECT_EQ(builder.getPaint().alpha(), 255);
    // Not a number of a simulation: a NaN is Java's (int) NaN, 0.
    builder.processElement("Opacity", "NaN", warnings);
    EXPECT_EQ(builder.getPaint().alpha(), 0);
    builder.processElement("Opacity", "", warnings);
    builder.processElement("Opacity", "x", warnings);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{conversionWarning("Opacity", "", "empty String"),
                     conversionWarning("Opacity", "x", "For input string: \"x\"")}));
}

TEST(RockSimAppearanceBuilder, IgnoresTheOtherElementsWithoutAWord)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    for (const std::string_view element :
         {"Ambient", "Diffuse", "Specular", "AbientColor", "SpecularColor", "UseSingleColor",
          "SimpleColorModel", "Color", "Name", "Unknown"})
    {
        builder.processElement(element, "rgb(x)", warnings);
    }
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(builder.getPaint(), (Color{187, 187, 187}));
}

// ---------------------------------------------------------------------------- the texture

TEST(RockSimAppearanceBuilder, ReadsTheTextureOfTheTestFiles)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("Texture", kFileTexture, warnings);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_TRUE(builder.isRepeat());
    EXPECT_TRUE(builder.isPreventSeam());
    // preventseam after repeat.
    EXPECT_EQ(builder.getEdgeMode(), Decal::EdgeMode::MIRROR);
    EXPECT_EQ(builder.getCenterU(), 0.5);
    EXPECT_EQ(builder.getCenterV(), 0.5);
    // Neither flips nor flipr: the scale and the offset flipped in V and in U.
    EXPECT_EQ(builder.getScaleU(), -1.0);
    EXPECT_EQ(builder.getScaleV(), -1.0);
    EXPECT_EQ(builder.getOffsetU(), -1.0);
    EXPECT_EQ(builder.getOffsetV(), -1.0);
    // No file: no image.
    EXPECT_EQ(builder.getImage(), std::nullopt);
}

TEST(RockSimAppearanceBuilder, FlipsAndFliprKeepTheirAxes)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("Texture", "position=(0.25,0.5)|scale=(2,3)|flips=(1)", warnings);
    EXPECT_EQ(builder.getScaleU(), -2.0);
    EXPECT_EQ(builder.getScaleV(), 3.0);
    EXPECT_EQ(builder.getOffsetU(), -1.25);
    EXPECT_EQ(builder.getOffsetV(), 0.5);
    // Neither flag is kept for the next texture, and repeat is not set: the edge mode stays.
    builder.processElement("Texture", "flipr(1)", warnings);
    EXPECT_EQ(builder.getScaleU(), -2.0);
    EXPECT_EQ(builder.getScaleV(), -3.0);
    EXPECT_EQ(builder.getOffsetU(), -1.25);
    EXPECT_EQ(builder.getOffsetV(), -1.5);
    EXPECT_EQ(builder.getEdgeMode(), Decal::EdgeMode::REPEAT);
    EXPECT_EQ(warnings.size(), 0U);
}

TEST(RockSimAppearanceBuilder, RepeatAndPreventSeamStaySetForALaterTexture)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("Texture", "preventseam=(1)|flips(1)|flipr(1)", warnings);
    builder.setEdgeMode(Decal::EdgeMode::CLAMP);
    builder.processElement("Texture", "flips(1)|flipr(1)", warnings);
    EXPECT_TRUE(builder.isPreventSeam());
    EXPECT_EQ(builder.getEdgeMode(), Decal::EdgeMode::MIRROR);
    builder.setPreventSeam(false);
    builder.setRepeat(true);
    builder.processElement("Texture", "flips(1)|flipr(1)", warnings);
    EXPECT_EQ(builder.getEdgeMode(), Decal::EdgeMode::REPEAT);
    // "1" only: "true" is not.
    builder.setRepeat(false);
    builder.processElement("Texture", "repeat=(true)|flips(1)|flipr(1)", warnings);
    EXPECT_FALSE(builder.isRepeat());
}

TEST(RockSimAppearanceBuilder, ABlankTextureIsNothing)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("Texture", " \n ", warnings);
    EXPECT_EQ(warnings.size(), 0U);
    // Not flipped: nothing was read.
    EXPECT_EQ(builder.getScaleU(), 1.0);
    EXPECT_EQ(builder.getOffsetV(), 0.0);
}

// OpenRocket's warning for E20-texture-noparen.rkt, and what is set before a failure stays.
TEST(RockSimAppearanceBuilder, ATextureThatCannotBeReadGivesJavasWarning)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("Texture", kNoParenTexture, warnings);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{conversionWarning("Texture", kNoParenTexture, "begin 0, end -1, length 7")}));
    EXPECT_EQ(builder.getScaleU(), 1.0);
    EXPECT_FALSE(builder.isRepeat());

    WarningSet partial;
    builder.processElement("Texture", "position=(1,2)|scale=(3)|repeat=(1)", partial);
    EXPECT_EQ(warningTexts(partial),
              (Texts{conversionWarning("Texture", "position=(1,2)|scale=(3)|repeat=(1)",
                                       "Index 1 out of bounds for length 1")}));
    // The position is set, nothing after the failure, and nothing is flipped.
    EXPECT_EQ(builder.getOffsetU(), 1.0);
    EXPECT_EQ(builder.getOffsetV(), 2.0);
    EXPECT_FALSE(builder.isRepeat());
}

TEST(RockSimAppearanceBuilder, TheTexturesFailuresHaveTheJdksMessages)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    // A part that ends with its '(': the value would end before it begins.
    builder.processElement("Texture", "x(", warnings);
    // An empty part between two others (String.split keeps it).
    builder.processElement("Texture", "repeat=(1)||flips(1)", warnings);
    builder.processElement("Texture", "position=(a,0)", warnings);
    builder.processElement("Texture", "origin=()", warnings);
    builder.processElement("Texture", "scale=(,)", warnings);
    // The indices count UTF-16 code units: "h\u00e9(" is three of them (JDK 17's message).
    builder.processElement("Texture", "h\xC3\xA9(", warnings);
    // A character beyond U+FFFF is two.
    builder.processElement("Texture", "\xF0\x9F\x98\x80x", warnings);
    EXPECT_EQ(
        warningTexts(warnings),
        (Texts{conversionWarning("Texture", "x(", "begin 2, end 1, length 2"),
               conversionWarning("Texture", "repeat=(1)||flips(1)", "begin 0, end -1, length 0"),
               conversionWarning("Texture", "position=(a,0)", "For input string: \"a\""),
               conversionWarning("Texture", "origin=()", "empty String"),
               conversionWarning("Texture", "scale=(,)", "Index 0 out of bounds for length 0"),
               conversionWarning("Texture", "h\xC3\xA9(", "begin 3, end 2, length 3"),
               conversionWarning("Texture", "\xF0\x9F\x98\x80x", "begin 0, end -1, length 3")}));
}

TEST(RockSimAppearanceBuilder, APartsNameLosesItsEqualsSignsAndItsValueItsLastCharacter)
{
    HandlerFixture           fixture;
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    // "re=peat" is "repeat"; a value that does not end in ')' loses its last character all
    // the same: "(1x" is "1".
    builder.processElement("Texture", "re=peat=(1x|flips(1)|flipr(1)", warnings);
    EXPECT_TRUE(builder.isRepeat());
    // Unknown parts are passed over.
    builder.processElement("Texture", "rotate=(0)|interpolate=(1)|flipt=(1)|flips(1)|flipr(1)",
                           warnings);
    EXPECT_EQ(warnings.size(), 0U);
}

// ------------------------------------------------- the image of a texture: OpenRocket bug 178

/// A design's directory, with the image decals/a.png, and the context of a plain design there:
/// its attachments the files of the directory, as GeneralRocketLoader sets them.
class TextureFiles
{
public:
    TextureFiles() : m_attachments(m_directory.resolve("design"))
    {
        EXPECT_TRUE(std::filesystem::exists(m_directory.write("design/decals/a.png", "png")));
        EXPECT_TRUE(std::filesystem::exists(m_directory.write("outside.png", "png")));
        m_fixture.context().setAttachmentFactory(&m_attachments);
        m_fixture.context().setDesignDirectory(m_directory.resolve("design"));
    }

    [[nodiscard]] const DocumentLoadingContext& context() { return m_fixture.context(); }
    [[nodiscard]] DocumentLoadingContext&       mutableContext() { return m_fixture.context(); }
    [[nodiscard]] QtRocket::OpenRocketDocument& document() { return m_fixture.document(); }
    [[nodiscard]] std::filesystem::path         resolve(std::string_view name) const
    {
        return m_directory.resolve(QtRocket::pathFromUtf8(name));
    }

private:
    TempDir                     m_directory;
    FileSystemAttachmentFactory m_attachments;
    HandlerFixture              m_fixture;
};

/// The name of the image of the decal of @p appearance, or "" when it has none.
[[nodiscard]] std::string decalImageOf(const QtRocket::Appearance& appearance)
{
    const std::optional<Decal>& decal = appearance.getTexture();
    return decal.has_value() ? decal->getImageName() : std::string();
}

/// Registers @p count images of the archive of @p fixture with its document: "image0.png" and
/// so on.
void registerImages(HandlerFixture& fixture, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        static_cast<void>(fixture.document().getDecalImage(
            fixture.attachments().getAttachment(std::format("image{}.png", i))));
    }
}

/// An image file of a RockSim design as RockSim names one: an absolute path of Windows.
constexpr std::string_view kRockSimPath = R"(C:\RockSim\decals\logo.bmp)";

/// "file=(<file>)" with the rest of the test files' texture.
[[nodiscard]] std::string textureOf(std::string_view file)
{
    return std::format(
        "file=({})|position=(0,0,0)|origin=(0.5,0.5,0.5)|scale=(1,1,1)|repeat=(1)|"
        "interpolate=(0)|flipr(0)|flips(0)|flipt=(0)|preventseam=(1)",
        file);
}

// Java attaches the image under the name "file": its decal is "decals/file", an image that is
// not there (OpenRocket's import of E07-texture-file.rkt).
TEST(RockSimAppearanceBuilder, TheImageOfATextureIsTheFileItNames)
{
    TextureFiles             files;
    RockSimAppearanceBuilder builder(files.context());
    WarningSet               warnings;
    builder.processElement("Texture", textureOf("decals/a.png"), warnings);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(builder.getImage(), std::optional<std::string>("decals/a.png"));
    ASSERT_EQ(files.document().getDecalImageCount(), 1U);
    EXPECT_NE(files.document().findDecalImage("decals/a.png"), nullptr);
    EXPECT_EQ(files.document().findDecalImage("decals/file"), nullptr);
    // The appearance has the decal.
    EXPECT_EQ(decalImageOf(builder.getAppearance()), "decals/a.png");
}

TEST(RockSimAppearanceBuilder, AFileThatIsNotThereIsPassedOverWithoutAWord)
{
    TextureFiles             files;
    RockSimAppearanceBuilder builder(files.context());
    WarningSet               warnings;
    builder.processElement("Texture", textureOf("decals/missing.png"), warnings);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(builder.getImage(), std::nullopt);
    EXPECT_EQ(files.document().getDecalImageCount(), 0U);
    // The rest of the texture is read.
    EXPECT_EQ(builder.getEdgeMode(), Decal::EdgeMode::MIRROR);
}

// RockSim writes absolute paths: decision D8 refuses them, with a warning where OpenRocket gives
// none (its import of E07-texture-file.rkt, whose path names an existing image of the current
// directory, warns of nothing either way).
TEST(RockSimAppearanceBuilder, AFileOutsideTheDesignsDirectoryIsRefusedWithAWarning)
{
    TextureFiles             files;
    RockSimAppearanceBuilder builder(files.context());
    WarningSet               warnings;
    const std::string        absolute = QtRocket::pathToUtf8(files.resolve("design/decals/a.png"));
    builder.processElement("Texture", textureOf(absolute), warnings);
    builder.processElement("Texture", textureOf("../outside.png"), warnings);
    builder.processElement("Texture", textureOf(kRockSimPath), warnings);
    Texts expected{LoaderWarnings::decalFileOutsideDesign(absolute),
                   LoaderWarnings::decalFileOutsideDesign("../outside.png")};
    // A path of Windows, as RockSim writes them, is refused on Windows; elsewhere it is the name
    // of a file of the design's directory, which is not there.
    if (!QtRocket::DesignFiles::isRelativeName(QtRocket::pathFromUtf8(kRockSimPath)))
    {
        expected.push_back(LoaderWarnings::decalFileOutsideDesign(kRockSimPath));
    }
    EXPECT_EQ(warningTexts(warnings), expected);
    EXPECT_EQ(builder.getImage(), std::nullopt);
    EXPECT_EQ(files.document().getDecalImageCount(), 0U);
}

TEST(RockSimAppearanceBuilder, ADesignWithoutADirectoryReadsNoImage)
{
    TextureFiles files;
    files.mutableContext().setDesignDirectory(std::nullopt);
    RockSimAppearanceBuilder builder(files.context());
    WarningSet               warnings;
    builder.processElement("Texture", textureOf("decals/a.png"), warnings);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{LoaderWarnings::decalFileOutsideDesign("decals/a.png")}));
    EXPECT_EQ(builder.getImage(), std::nullopt);
}

// A file the rule takes that is no regular file, a directory of the design's directory or the
// directory itself, is passed over as a file that is not there: it is no image a save could write
// (Java's File.exists() takes a directory, and bug 178 then names the image "file").
TEST(RockSimAppearanceBuilder, AFileThatIsNoRegularFileIsPassedOverWithoutAWord)
{
    TextureFiles             files;
    RockSimAppearanceBuilder builder(files.context());
    WarningSet               warnings;
    builder.processElement("Texture", textureOf("decals"), warnings);
    builder.processElement("Texture", textureOf("."), warnings);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(builder.getImage(), std::nullopt);
    EXPECT_EQ(files.document().getDecalImageCount(), 0U);
}

// An archive's images are its entries, whatever their names, as the .ork loader takes them,
// when the archive gives them (the attachments of a context RockSimLoader did not make are read).
TEST(RockSimAppearanceBuilder, TheImageOfADesignInAnArchiveIsItsEntry)
{
    HandlerFixture fixture;
    fixture.attachments().put("C:\\decals\\logo.png", "png");
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("Texture", textureOf("C:\\decals\\logo.png"), warnings);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(builder.getImage(), std::optional<std::string>("C:\\decals\\logo.png"));
    EXPECT_EQ(fixture.attachments().asked(), (Texts{"C:\\decals\\logo.png"}));
    EXPECT_EQ(fixture.document().getDecalImageCount(), 1U);
}

// An image the archive does not have, or cannot give, is passed over without a word, as a file
// that is not there: the design gets no image that its save would ask for. (Java on Linux and
// macOS attaches nothing here either: new File(value).exists() is false.)
TEST(RockSimAppearanceBuilder, AnImageTheArchiveDoesNotGiveIsPassedOverWithoutAWord)
{
    HandlerFixture fixture;
    fixture.attachments().putFailure("broken.png", ErrorCode::IO, "too long");
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("Texture", textureOf(kRockSimPath), warnings);
    builder.processElement("Texture", textureOf("broken.png"), warnings);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(builder.getImage(), std::nullopt);
    EXPECT_EQ(fixture.document().getDecalImageCount(), 0U);
    EXPECT_EQ(fixture.attachments().asked(), (Texts{std::string(kRockSimPath), "broken.png"}));
}

// In a load of RockSimLoader from an archive the context's attachments are a
// RockSimAttachmentFactory, which tells the images the archive gives.
TEST(RockSimAppearanceBuilder, TheImagesOfAnArchiveAreAskedOfTheRockSimAttachments)
{
    HandlerFixture                           fixture;
    const QtRocket::ZipFileAttachmentFactory archive(
        QtRocket::Test::archive({QtRocket::Test::stored("design.rkt", "<RockSimDocument/>"),
                                 QtRocket::Test::stored("logo.png", "png")}));
    const RockSimAttachmentFactory attachments(archive);
    fixture.context().setAttachmentFactory(&attachments);
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("Texture", textureOf("logo.png"), warnings);
    builder.processElement("Texture", textureOf(kRockSimPath), warnings);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(builder.getImage(), std::optional<std::string>("logo.png"));
    EXPECT_EQ(fixture.document().getDecalImageCount(), 1U);
}

TEST(RockSimAppearanceBuilder, TheImagesOfADocumentAreBoundedAsTheOrkLoadersAre)
{
    HandlerFixture fixture;
    registerImages(fixture, DocumentConfig::kMaxDecalImages);
    RockSimAppearanceBuilder builder(fixture.context());
    WarningSet               warnings;
    builder.processElement("Texture", textureOf("image7.png"), warnings);
    EXPECT_EQ(builder.getImage(), std::optional<std::string>("image7.png"));
    // An image that is not there is passed over first, without a word.
    builder.processElement("Texture", textureOf("missing.png"), warnings);
    EXPECT_EQ(warnings.size(), 0U);
    fixture.attachments().put("new.png", "png");
    builder.processElement("Texture", textureOf("new.png"), warnings);
    EXPECT_EQ(warningTexts(warnings), (Texts{LoaderWarnings::tooManyDecalImages()}));
    EXPECT_EQ(builder.getImage(), std::optional<std::string>("image7.png"));
    EXPECT_EQ(fixture.document().getDecalImageCount(), DocumentConfig::kMaxDecalImages);
}

TEST(RockSimAppearanceBuilder, AnImageWithoutADocumentIsAProgrammingError)
{
    const QtRocket::Test::MapAttachmentFactory attachments;
    DocumentLoadingContext                     context;
    context.setAttachmentFactory(&attachments);
    RockSimAppearanceBuilder builder(context);
    WarningSet               warnings;
    // Nothing but an image needs the document.
    builder.processElement("Texture", kFileTexture, warnings);
    builder.processElement("DiffuseColor", "red", warnings);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_THROW(builder.processElement("Texture", textureOf("x.png"), warnings),
                 QtRocket::BugError);
    EXPECT_EQ(attachments.asked(), Texts{});

    // A context without attachments (the factory without a base directory) and without a
    // design directory, whose rule would refuse the name with a warning: the missing document is
    // found first.
    const DocumentLoadingContext bare;
    RockSimAppearanceBuilder     bareBuilder(bare);
    WarningSet                   bareWarnings;
    EXPECT_THROW(bareBuilder.processElement("Texture", textureOf("x.png"), bareWarnings),
                 QtRocket::BugError);
    EXPECT_EQ(bareWarnings.size(), 0U);
}

}  // namespace
