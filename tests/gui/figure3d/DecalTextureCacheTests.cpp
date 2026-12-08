#include "QtRocket/gui/figure3d/DecalTextureCache.h"

#include <array>
#include <optional>
#include <span>
#include <string>

#include <QOpenGLFunctions_3_2_Core>
#include <QString>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "GuiTestSupport.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/TextureObject.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "TextureTestSupport.h"

// The texture half of the 3D view's decal texture cache, without OpenGL: OpenRocket's cache tests
// (AppearanceFactoryTest), with a decoder and textures of the tests' own where Java fakes the
// TextureLoader and mocks Texture. A material holds its image's source; the renderer asks the
// cache for the texture at each bind (textureFor()), where Java's appearance holds the texture.
// The same with real textures: DecalTextureCacheOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using DecalTextureCacheTest = Test::GuiTest;

/// The name of the image of the ports (TestDecalImage("decal.png")).
constexpr const char* kDecal = "decal.png";

/// The image source of @p material, which is textured (Java: the appearance's texture).
[[nodiscard]] TextureSource textureSourceOf(const Material3D& material)
{
    EXPECT_EQ(material.getStyle(), Material3D::RenderStyle::TEXTURED);
    const std::optional<TextureSource>& source = material.getTextureSource();
    if (!source.has_value())
    {
        ADD_FAILURE() << "no texture source";
        return {};
    }
    return *source;
}

/// Makes a cache of no textures and lets it go: a BugError for an empty factory.
void makeCacheWithoutFactory(DecalTextureLookup& lookup)
{
    const DecalTextureCache cache(lookup, {});
}

// Port of AppearanceFactoryTest.reusesCachedDecalTextureAcrossAppearances.
TEST_F(DecalTextureCacheTest, ReusesCachedDecalTextureAcrossAppearances)
{
    Gui::Test::CountingFakeDecoder decoder;
    Gui::Test::FakeTextures        textures;
    DecalTextureLookup             lookup(Gui::Test::kTestMaxTextureSize,
                                          Gui::Test::designWith(Gui::Test::designImage(kDecal, {})),
                                          decoder.decoder());
    DecalTextureCache              cache(lookup, textures.factory());

    const TextureObject* texture = nullptr;
    {
        const Material3D first =
            Material3DFactory::createFrom(Gui::Test::snapshotWithDecal(kDecal), lookup.loadCheck());
        const Material3D second =
            Material3DFactory::createFrom(Gui::Test::snapshotWithDecal(kDecal), lookup.loadCheck());

        texture = cache.textureFor(textureSourceOf(first));
        ASSERT_NE(texture, nullptr);
        EXPECT_EQ(cache.textureFor(textureSourceOf(second)), texture);
        EXPECT_EQ(decoder.decodes(), 1);
        EXPECT_EQ(textures.made(), 1);
    }
    // The appearances are gone (Java: cleaned up): the cached texture stays.
    EXPECT_EQ(textures.releasesOf(texture->id()), 0);

    cache.release();
    EXPECT_EQ(textures.releasesOf(1), 1);
    EXPECT_EQ(cache.size(), 0U);
}

// Port of AppearanceFactoryTest.reloadsCachedTextureWhenDecalImageVersionChanges.
TEST_F(DecalTextureCacheTest, ReloadsCachedTextureWhenDecalImageVersionChanges)
{
    const auto                     image = Gui::Test::designImage(kDecal, {});
    Gui::Test::CountingFakeDecoder decoder;
    Gui::Test::FakeTextures        textures;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image),
                              decoder.decoder());
    DecalTextureCache  cache(lookup, textures.factory());

    Material3D appearance =
        Material3DFactory::createFrom(Gui::Test::snapshotWithDecal(kDecal), lookup.loadCheck());
    const TextureObject* firstTexture = cache.textureFor(textureSourceOf(appearance));
    ASSERT_NE(firstTexture, nullptr);
    EXPECT_EQ(firstTexture->id(), 1U);

    image->fireChangeEvent();
    Material3DFactory::updateFrom(appearance, Gui::Test::snapshotWithDecal(kDecal),
                                  lookup.loadCheck());

    const TextureObject* secondTexture = cache.textureFor(textureSourceOf(appearance));
    ASSERT_NE(secondTexture, nullptr);
    EXPECT_EQ(secondTexture->id(), 2U);
    EXPECT_EQ(decoder.decodes(), 2);
    EXPECT_EQ(textures.made(), 2);
    EXPECT_EQ(textures.releasesOf(1), 0);
    EXPECT_EQ(cache.staleCount(), 1U);

    cache.release();
    EXPECT_EQ(textures.releasesOf(1), 1);
    EXPECT_EQ(textures.releasesOf(2), 1);
}

// Port of AppearanceFactoryTest.reclaimsSupersededTextureAfterSceneStopsReferencingIt.
TEST_F(DecalTextureCacheTest, ReclaimsSupersededTextureAfterSceneStopsReferencingIt)
{
    const auto                     image = Gui::Test::designImage(kDecal, {});
    Gui::Test::CountingFakeDecoder decoder;
    Gui::Test::FakeTextures        textures;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image),
                              decoder.decoder());
    DecalTextureCache  cache(lookup, textures.factory());

    Material3D appearance =
        Material3DFactory::createFrom(Gui::Test::snapshotWithDecal(kDecal), lookup.loadCheck());
    const TextureObject* firstTexture = cache.textureFor(textureSourceOf(appearance));
    image->fireChangeEvent();
    Material3DFactory::updateFrom(appearance, Gui::Test::snapshotWithDecal(kDecal),
                                  lookup.loadCheck());
    const TextureObject* secondTexture = cache.textureFor(textureSourceOf(appearance));
    ASSERT_NE(firstTexture, nullptr);
    ASSERT_NE(secondTexture, nullptr);

    const std::array<const TextureObject*, 1> stillLive{firstTexture};
    cache.reclaimStaleTextures(stillLive);
    EXPECT_EQ(textures.releasesOf(1), 0);

    cache.reclaimStaleTextures({});
    EXPECT_EQ(textures.releasesOf(1), 1);
    EXPECT_EQ(textures.releasesOf(2), 0);
    EXPECT_EQ(cache.staleCount(), 0U);

    cache.release();
    EXPECT_EQ(textures.releasesOf(2), 1);
    EXPECT_EQ(textures.releasesOf(1), 1);
}

TEST_F(DecalTextureCacheTest, AFailedUploadIsRememberedAndLoggedUntilTheImagesNextVersion)
{
    const auto                     image = Gui::Test::designImage(kDecal, {});
    Gui::Test::CountingFakeDecoder decoder;
    Gui::Test::FakeTextures        textures;
    DecalTextureLookup lookup(Gui::Test::kTestMaxTextureSize, Gui::Test::designWith(image),
                              decoder.decoder());
    DecalTextureCache  cache(lookup, textures.factory());
    Material3D         appearance =
        Material3DFactory::createFrom(Gui::Test::snapshotWithDecal(kDecal), lookup.loadCheck());
    const TextureSource source = textureSourceOf(appearance);
    // Checked, not uploaded yet.
    EXPECT_EQ(cache.cachedTextureFor(source), nullptr);

    // A driver that refuses the upload: no texture (the binder draws the paint), the failure
    // counted, kept and logged.
    textures.failNextUploads(1);
    {
        const Gui::Test::ExpectedQtMessage logged(
            QStringLiteral("^3D view: the texture of decal\\.png was not uploaded: injected: the "
                           "driver refuses the texture$"));
        EXPECT_EQ(cache.textureFor(source), nullptr);
        EXPECT_EQ(logged.count(), 1);
    }
    EXPECT_EQ(cache.failedUploads(), 1U);
    const std::optional<Error>& lastError = cache.lastUploadError();
    EXPECT_EQ(lastError.has_value() ? lastError->message : std::string(),
              std::string(Gui::Test::FakeTextures::uploadFailure()));
    EXPECT_EQ(cache.size(), 1U);
    EXPECT_EQ(cache.cachedTextureFor(source), nullptr);

    // Not tried again for the same answer: no second upload, no second decode, nothing stale.
    EXPECT_EQ(cache.textureFor(source), nullptr);
    EXPECT_EQ(textures.uploads(), 1);
    EXPECT_EQ(decoder.decodes(), 1);
    EXPECT_EQ(cache.staleCount(), 0U);

    // The image's next version: decoded and uploaded again; the failure was no texture to reclaim.
    image->fireChangeEvent();
    Material3DFactory::updateFrom(appearance, Gui::Test::snapshotWithDecal(kDecal),
                                  lookup.loadCheck());
    const TextureObject* texture = cache.textureFor(source);
    ASSERT_NE(texture, nullptr);
    const GLuint id = texture->id();
    EXPECT_EQ(cache.cachedTextureFor(source), texture);
    EXPECT_EQ(textures.uploads(), 2);
    EXPECT_EQ(decoder.decodes(), 2);
    EXPECT_EQ(cache.staleCount(), 0U);
    EXPECT_EQ(cache.failedUploads(), 1U);

    cache.release();
    EXPECT_EQ(textures.releasesOf(id), 1);
    EXPECT_EQ(cache.failedUploads(), 0U);
    EXPECT_FALSE(cache.lastUploadError().has_value());
}

TEST_F(DecalTextureCacheTest, AnImageThatDoesNotLoadHasNoTexture)
{
    Gui::Test::FakeTextures textures;
    DecalTextureLookup      lookup(Gui::Test::kTestMaxTextureSize,
                                   Gui::Test::designWith(Gui::Test::designImage(kDecal, {})));
    DecalTextureCache       cache(lookup, textures.factory());
    // Empty bytes do not decode; an image the design lacks is none.
    EXPECT_EQ(cache.textureFor(
                  TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE, .name = kDecal}),
              nullptr);
    EXPECT_EQ(cache.textureFor(TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE,
                                             .name = "decals/missing.png"}),
              nullptr);
    EXPECT_EQ(textures.made(), 0);
    EXPECT_EQ(cache.size(), 0U);
    EXPECT_THROW(makeCacheWithoutFactory(lookup), BugError);
}

TEST_F(DecalTextureCacheTest, ABuiltInImageAndADesignImageOfItsNameShareATexture)
{
    // 'Parallel booster staging': a component's own decal names a built-in image the design
    // stores, and a default names the built-in (O-M6-17): one image, one texture.
    constexpr const char*          kBalsa = "/datafiles/textures/balsa.jpg";
    Gui::Test::CountingFakeDecoder decoder;
    Gui::Test::FakeTextures        textures;
    DecalTextureLookup             lookup(Gui::Test::kTestMaxTextureSize,
                                          Gui::Test::designWith(Gui::Test::designImage(kBalsa, {})),
                                          decoder.decoder());
    DecalTextureCache              cache(lookup, textures.factory());
    const TextureObject*           own = cache.textureFor(
        TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE, .name = kBalsa});
    ASSERT_NE(own, nullptr);
    EXPECT_EQ(
        cache.textureFor(TextureSource{.kind = TextureSource::Kind::BUILT_IN, .name = kBalsa}),
        own);
    EXPECT_EQ(textures.made(), 1);
    EXPECT_EQ(decoder.decodes(), 1);
    cache.release();
}

}  // namespace

}  // namespace QtRocket::Gui
