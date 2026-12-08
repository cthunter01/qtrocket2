#include "QtRocket/gui/figure3d/DecalTextureLookup.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/figure3d/BuiltinTextures.h"
#include "QtRocket/gui/figure3d/TextureImage.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "TestPaths.h"
#include "TestTempDir.h"
#include "TextureTestSupport.h"
#include "document/TestAttachments.h"
#include "file/DesignFileEnvironment.h"
#include "motor/TestMotorDatabase.h"

// The lookup half of the 3D view's decal texture cache: what it resolves a texture source to (a
// design's image, a built-in, a design image of a built-in's name), when it decodes again (a new
// image, a change event, a decal file that changed) and when not (every other check: it is asked
// per role at every build and appearance tick), and the texels it hands to the renderer's cache.

namespace QtRocket::Gui
{

namespace
{

using DecalTextureLookupTest = Test::GuiTest;

/// The name of the built-in balsa texture (512 x 512).
constexpr const char* kBalsa = "/datafiles/textures/balsa.jpg";

/// A source of a design's image named @p name.
[[nodiscard]] TextureSource designSource(const std::string& name)
{
    return TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE, .name = name};
}

/// A source of the built-in image named @p name.
[[nodiscard]] TextureSource builtInSource(const std::string& name)
{
    return TextureSource{.kind = TextureSource::Kind::BUILT_IN, .name = name};
}

/// A decoder that counts its decodes in @p decodes and decodes for real (TextureImage::decode()).
[[nodiscard]] DecalTextureLookup::Decoder countingDecoder(int& decodes)
{
    return [&decodes](std::span<const std::byte> encoded, int maxTextureSize) {
        ++decodes;
        return TextureImage::decode(encoded, maxTextureSize);
    };
}

/// The answer of @p lookup for @p source, which it must have.
[[nodiscard]] DecalTextureLookup::Answer answerOf(DecalTextureLookup&  lookup,
                                                  const TextureSource& source)
{
    const std::optional<DecalTextureLookup::Answer> answer = lookup.answerFor(source);
    if (!answer.has_value())
    {
        ADD_FAILURE() << "no answer for " << source.name;
        return {};
    }
    return *answer;
}

/// Makes a lookup for textures at most @p maxTextureSize texels wide and high, and lets it go.
void makeLookupOfSize(int maxTextureSize)
{
    const DecalTextureLookup lookup(maxTextureSize, {});
}

/// How many images of @p document are built-in images' names, each of which must win over the
/// built-in in @p lookup (O-M6-17); every image of @p document must load.
[[nodiscard]] int designImagesWinningOverBuiltIns(DecalTextureLookup&       lookup,
                                                  const OpenRocketDocument& document)
{
    int winning = 0;
    for (const std::shared_ptr<DecalImage>& image : document.getDecalList())
    {
        SCOPED_TRACE(image->getName());
        EXPECT_TRUE(lookup.loads(designSource(image->getName())));
        if (BuiltinTextures::isBuiltIn(image->getName()))
        {
            EXPECT_EQ(answerOf(lookup, builtInSource(image->getName())).key.designImage,
                      image.get());
            ++winning;
        }
    }
    return winning;
}

TEST_F(DecalTextureLookupTest, ABuiltInImageIsDecodedOnce)
{
    int                decodes = 0;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, {}, countingDecoder(decodes));
    EXPECT_TRUE(lookup.loads(builtInSource(kBalsa)));
    EXPECT_TRUE(lookup.loads(builtInSource(kBalsa)));
    EXPECT_EQ(decodes, 1);
    EXPECT_EQ(lookup.decodeCount(), 1U);
    const DecalTextureLookup::Answer answer = answerOf(lookup, builtInSource(kBalsa));
    EXPECT_EQ(answer.key,
              (DecalTextureLookup::ImageKey{.designImage = nullptr, .builtInName = kBalsa}));
    EXPECT_EQ(answer.generation, 1U);
    EXPECT_TRUE(answer.loads);
    // A name that is no built-in does not load, and is remembered as such.
    EXPECT_FALSE(lookup.loads(builtInSource("/datafiles/textures/cardboard.jpg")));
    EXPECT_FALSE(lookup.loads(builtInSource("/datafiles/textures/cardboard.jpg")));
    EXPECT_EQ(lookup.size(), 2U);
    EXPECT_EQ(decodes, 1);
}

TEST_F(DecalTextureLookupTest, ADesignImageTheDesignLacksIsNoImage)
{
    int                decodes = 0;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize,
                              Gui::Test::designWith(Gui::Test::designImage("decals/a.png", {})),
                              countingDecoder(decodes));
    EXPECT_FALSE(lookup.loads(designSource("decals/missing.png")));
    EXPECT_EQ(lookup.answerFor(designSource("decals/missing.png")), std::nullopt);
    // Without a design, no design image is found.
    DecalTextureLookup withoutDesign(Gui::Test::kTestMaxTextureSize, {}, countingDecoder(decodes));
    EXPECT_FALSE(withoutDesign.loads(designSource("decals/a.png")));
    EXPECT_EQ(decodes, 0);
    EXPECT_EQ(lookup.size(), 0U);
}

TEST_F(DecalTextureLookupTest, ADesignImageIsDecodedOncePerVersion)
{
    const auto attachment = std::make_shared<QtRocket::Test::MemoryAttachment>(
        "decals/a.png", Gui::Test::solidPng(3, 2));
    const auto         image   = std::make_shared<DecalImage>("decals/a.png", attachment);
    int                decodes = 0;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image),
                              countingDecoder(decodes));
    EXPECT_TRUE(lookup.loads(designSource("decals/a.png")));
    EXPECT_TRUE(lookup.loads(designSource("decals/a.png")));
    EXPECT_TRUE(lookup.loads(designSource("decals/a.png")));
    EXPECT_EQ(decodes, 1);
    EXPECT_EQ(attachment->reads(), 1);
    const DecalTextureLookup::Answer first = answerOf(lookup, designSource("decals/a.png"));
    EXPECT_EQ(first.key,
              (DecalTextureLookup::ImageKey{.designImage = image.get(), .builtInName = {}}));

    // A change event (an external editor saved the image): the next check decodes again, under a
    // new generation; the answer without a check stays until then.
    image->fireChangeEvent();
    EXPECT_EQ(answerOf(lookup, designSource("decals/a.png")), first);
    EXPECT_TRUE(lookup.loads(designSource("decals/a.png")));
    EXPECT_TRUE(lookup.loads(designSource("decals/a.png")));
    EXPECT_EQ(decodes, 2);
    EXPECT_GT(answerOf(lookup, designSource("decals/a.png")).generation, first.generation);
}

TEST_F(DecalTextureLookupTest, TheKnownAnswerIsTheLastChecksWithoutACheck)
{
    const auto         image   = Gui::Test::designImage("decals/a.png", Gui::Test::solidPng(3, 2));
    int                decodes = 0;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image),
                              countingDecoder(decodes));
    // Never checked: no answer, and nothing decoded or remembered.
    EXPECT_EQ(lookup.knownAnswer(designSource("decals/a.png")), std::nullopt);
    EXPECT_EQ(lookup.knownAnswer(builtInSource(kBalsa)), std::nullopt);
    EXPECT_EQ(lookup.knownAnswer(designSource("decals/missing.png")), std::nullopt);
    EXPECT_EQ(decodes, 0);
    EXPECT_EQ(lookup.size(), 0U);

    // Checked: answerFor()'s, also after a change the next check has not seen yet.
    EXPECT_TRUE(lookup.loads(designSource("decals/a.png")));
    const DecalTextureLookup::Answer checked = answerOf(lookup, designSource("decals/a.png"));
    EXPECT_EQ(lookup.knownAnswer(designSource("decals/a.png")), checked);
    image->fireChangeEvent();
    EXPECT_EQ(lookup.knownAnswer(designSource("decals/a.png")), checked);
    EXPECT_EQ(decodes, 1);

    // A built-in's name the design stores: the design's image, as answerFor() resolves it.
    EXPECT_EQ(lookup.knownAnswer(builtInSource("decals/a.png")), checked);
    lookup.clear();
    EXPECT_EQ(lookup.knownAnswer(designSource("decals/a.png")), std::nullopt);
}

TEST_F(DecalTextureLookupTest, TheDecalFileIsPartOfTheVersion)
{
    const QtRocket::Test::TempDir directory;
    const auto                    file = directory.resolve("decal.png");
    ASSERT_TRUE(writeFile(file, Gui::Test::solidPng(2, 2)).has_value());
    const auto image = Gui::Test::designImage("decals/decal.png", Gui::Test::solidPng(1, 1));
    image->setDecalFile(file);
    int                decodes = 0;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image),
                              countingDecoder(decodes));
    EXPECT_TRUE(lookup.loads(designSource("decals/decal.png")));
    EXPECT_TRUE(lookup.loads(designSource("decals/decal.png")));
    EXPECT_EQ(decodes, 1);
    // The bytes come from the decal file (2 x 2).
    const std::shared_ptr<const TextureImage> texels =
        lookup.takeImage(answerOf(lookup, designSource("decals/decal.png")));
    ASSERT_NE(texels, nullptr);
    EXPECT_EQ(texels->width(), 2);

    // The file rewritten with another size (an editor's save, which fires no event here): a new
    // version, decoded again.
    ASSERT_TRUE(writeFile(file, Gui::Test::solidPng(4, 3)).has_value());
    EXPECT_TRUE(lookup.loads(designSource("decals/decal.png")));
    EXPECT_EQ(decodes, 2);
    // The file gone: a new version too, which does not load.
    ASSERT_TRUE(std::filesystem::remove(file));
    EXPECT_FALSE(lookup.loads(designSource("decals/decal.png")));
    EXPECT_FALSE(lookup.loads(designSource("decals/decal.png")));
}

TEST_F(DecalTextureLookupTest, AnImageThatCannotBeReadOrDecodedIsRememberedAsSuch)
{
    const auto attachment =
        std::make_shared<QtRocket::Test::MemoryAttachment>("decals/garbage.png", "no image at all");
    const auto         image   = std::make_shared<DecalImage>("decals/garbage.png", attachment);
    int                decodes = 0;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image),
                              countingDecoder(decodes));
    EXPECT_FALSE(lookup.loads(designSource("decals/garbage.png")));
    EXPECT_FALSE(lookup.loads(designSource("decals/garbage.png")));
    EXPECT_EQ(attachment->reads(), 1);
    EXPECT_EQ(decodes, 1);
    EXPECT_FALSE(answerOf(lookup, designSource("decals/garbage.png")).loads);

    // Bytes that cannot be read are not decoded.
    const auto unreadable = std::make_shared<DecalImage>(
        "decals/gone.png", std::make_shared<QtRocket::Test::FailingAttachment>("decals/gone.png"));
    DecalTextureLookup unreadableLookup(Gui::Test::kTestMaxTextureSize,
                                        Gui::Test::designWith(unreadable),
                                        countingDecoder(decodes));
    EXPECT_FALSE(unreadableLookup.loads(designSource("decals/gone.png")));
    EXPECT_EQ(decodes, 1);
    EXPECT_EQ(unreadableLookup.decodeCount(), 0U);
}

TEST_F(DecalTextureLookupTest, AnImageLargerThanTheGpuAllowsDoesNotLoad)
{
    const auto         image = Gui::Test::designImage("decals/wide.png", Gui::Test::solidPng(5, 1));
    DecalTextureLookup small(4, Gui::Test::designWith(image));
    EXPECT_FALSE(small.loads(designSource("decals/wide.png")));
    DecalTextureLookup large(5, Gui::Test::designWith(image));
    EXPECT_TRUE(large.loads(designSource("decals/wide.png")));
    EXPECT_EQ(large.maxTextureSize(), 5);
    EXPECT_THROW(makeLookupOfSize(0), BugError);
}

TEST_F(DecalTextureLookupTest, ADesignImageOfABuiltInsNameWins)
{
    // 'Parallel booster staging' stores six built-in images under their names (O-M6-17): a class
    // default's built-in image is then the design's.
    const auto         image = Gui::Test::designImage(kBalsa, Gui::Test::solidPng(2, 2));
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image));
    const DecalTextureLookup::Answer answer = answerOf(lookup, builtInSource(kBalsa));
    EXPECT_EQ(answer.key,
              (DecalTextureLookup::ImageKey{.designImage = image.get(), .builtInName = {}}));
    // A component's own decal of that name is the same image.
    EXPECT_EQ(answerOf(lookup, designSource(kBalsa)), answer);
    const std::shared_ptr<const TextureImage> texels = lookup.takeImage(answer);
    ASSERT_NE(texels, nullptr);
    EXPECT_EQ(texels->width(), 2);

    // Without the design's image, the built-in's (512 x 512).
    DecalTextureLookup                        builtIn(Gui::Test::kTestMaxTextureSize, {});
    const std::shared_ptr<const TextureImage> balsa =
        builtIn.takeImage(answerOf(builtIn, builtInSource(kBalsa)));
    ASSERT_NE(balsa, nullptr);
    EXPECT_EQ(balsa->width(), 512);
}

TEST_F(DecalTextureLookupTest, TheTexelsAreHandedOverOnceThenDecodedAgain)
{
    const auto         image   = Gui::Test::designImage("decals/a.png", Gui::Test::solidPng(3, 2));
    int                decodes = 0;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image),
                              countingDecoder(decodes));
    const DecalTextureLookup::Answer answer = answerOf(lookup, designSource("decals/a.png"));
    EXPECT_EQ(decodes, 1);
    const std::shared_ptr<const TextureImage> first = lookup.takeImage(answer);
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(decodes, 1);
    // Another context's upload: decoded again, the same texels.
    const std::shared_ptr<const TextureImage> second = lookup.takeImage(answer);
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(decodes, 2);
    EXPECT_EQ(*first, *second);
    // An answer of an older version gives nothing.
    image->fireChangeEvent();
    EXPECT_TRUE(lookup.loads(designSource("decals/a.png")));
    EXPECT_EQ(lookup.takeImage(answer), nullptr);
}

TEST_F(DecalTextureLookupTest, ClearingForgetsTheImagesAndTheirChanges)
{
    const auto         image   = Gui::Test::designImage("decals/a.png", Gui::Test::solidPng(1, 1));
    int                decodes = 0;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image),
                              countingDecoder(decodes));
    const DecalTextureLookup::Answer before = answerOf(lookup, designSource("decals/a.png"));
    lookup.clear();
    EXPECT_EQ(lookup.size(), 0U);
    image->fireChangeEvent();
    const DecalTextureLookup::Answer after = answerOf(lookup, designSource("decals/a.png"));
    EXPECT_EQ(decodes, 2);
    EXPECT_GT(after.generation, before.generation);

    // A lookup that is gone no longer hears the image.
    {
        DecalTextureLookup gone(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image));
        EXPECT_TRUE(gone.loads(designSource("decals/a.png")));
    }
    image->fireChangeEvent();
}

TEST_F(DecalTextureLookupTest, ItsCheckDecidesWhetherAMaterialIsTextured)
{
    const auto         image   = Gui::Test::designImage("decals/a.png", Gui::Test::solidPng(2, 2));
    int                decodes = 0;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image),
                              countingDecoder(decodes));
    const Material3D   textured = Material3DFactory::createFrom(
        Gui::Test::snapshotWithDecal("decals/a.png"), lookup.loadCheck());
    EXPECT_EQ(textured.getStyle(), Material3D::RenderStyle::TEXTURED);
    const Material3D solid = Material3DFactory::createFrom(
        Gui::Test::snapshotWithDecal("decals/missing.png"), lookup.loadCheck());
    EXPECT_EQ(solid.getStyle(), Material3D::RenderStyle::SOLID);

    // The renderer's class defaults ask it once per class (a built-in image each).
    UnfinishedMaterialCache defaults(lookup.loadCheck());
    EXPECT_EQ(defaults.materialFor(ComponentKind::BODY_TUBE).getStyle(),
              Material3D::RenderStyle::TEXTURED);
    EXPECT_EQ(defaults.materialFor(ComponentKind::BODY_TUBE).getStyle(),
              Material3D::RenderStyle::TEXTURED);
    EXPECT_EQ(decodes, 2);
}

TEST_F(DecalTextureLookupTest, FindsTheImagesOfADocument)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const std::shared_ptr<DecalImage> image =
        document->getDecalImage(std::make_shared<QtRocket::Test::MemoryAttachment>(
            "decals/logo.png", Gui::Test::solidPng(2, 2)));
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize,
                              DecalTextureLookup::imagesOf(*document));
    EXPECT_TRUE(lookup.loads(designSource(image->getName())));
    EXPECT_EQ(answerOf(lookup, designSource(image->getName())).key.designImage, image.get());
    EXPECT_FALSE(lookup.loads(designSource("decals/other.png")));
}

TEST_F(DecalTextureLookupTest, TheBuiltInImagesParallelBoosterStagingStoresAreItsOwn)
{
    // The example stores six of OpenRocket's built-in images under their names, byte for byte: a
    // class default of its components draws the design's (O-M6-17). Motors are not needed here.
    const ThrustCurveMotorSetDatabase           motors = QtRocket::Test::estesA8Database();
    const QtRocket::Test::DesignFileEnvironment environment(
        QtRocket::Test::DesignFileEnvironment::Presets::NONE, motors);
    const Result<LoadedDocument> loaded =
        GeneralRocketLoader(environment.context())
            .load(QtRocket::Test::dataDir() / "examples" / "Parallel booster staging.ork");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize,
                              DecalTextureLookup::imagesOf(*loaded->document));
    EXPECT_EQ(designImagesWinningOverBuiltIns(lookup, *loaded->document), 6);
}

}  // namespace

}  // namespace QtRocket::Gui
