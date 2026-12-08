// The gl suite of DecalTextureCache (gui.opengl): the cache's reuse, reload and reclaim with real
// textures (GlTexture through openGlTextures()), a built-in image's texture, and an image that does
// not decode. Names, formats and sizes are read back; never a texel of a frame (U-M6-4). The same
// rules without OpenGL: DecalTextureCacheTests.cpp.

#include <array>
#include <memory>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/TextureObject.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "TextureTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

using DecalTextureCacheOpenGl = OpenGlTest;

/// The source of the design's image named "decals/a.png".
[[nodiscard]] TextureSource decalSource()
{
    return TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE, .name = "decals/a.png"};
}

/// The width of the level 0 of the texture @p id (the active unit's binding is restored).
[[nodiscard]] GLint textureWidth(const GlFunctions& gl, GLuint id)
{
    GLint bound = 0;
    gl->glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    gl->glBindTexture(GL_TEXTURE_2D, id);
    GLint width = 0;
    gl->glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    gl->glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bound));
    return width;
}

TEST_F(DecalTextureCacheOpenGl, ReusesReloadsAndReclaimsRealTextures)
{
    const GlFunctions   gl = currentGlFunctions();
    TextureStateManager states(gl);
    const auto          image = designImage("decals/a.png", solidPng(3, 2));
    DecalTextureLookup  lookup(integerState(GL_MAX_TEXTURE_SIZE), designWith(image));
    DecalTextureCache   cache(lookup, DecalTextureCache::openGlTextures(gl, &states));

    ASSERT_TRUE(lookup.loads(decalSource()));
    const TextureObject* first = cache.textureFor(decalSource());
    ASSERT_NE(first, nullptr);
    const GLuint firstId = first->id();
    EXPECT_EQ(cache.textureFor(decalSource()), first);
    EXPECT_EQ(textureInternalFormat(firstId), GL_SRGB8_ALPHA8);
    EXPECT_EQ(textureWidth(gl, firstId), 3);

    // A new version of the image (an editor saved it): a new texture, the first one stale.
    image->fireChangeEvent();
    ASSERT_TRUE(lookup.loads(decalSource()));
    const TextureObject* second = cache.textureFor(decalSource());
    ASSERT_NE(second, nullptr);
    EXPECT_NE(second, first);
    const GLuint secondId = second->id();
    EXPECT_EQ(cache.staleCount(), 1U);

    const std::array<const TextureObject*, 1> stillLive{first};
    cache.reclaimStaleTextures(stillLive);
    EXPECT_EQ(gl->glIsTexture(firstId), GL_TRUE);
    cache.reclaimStaleTextures({});
    EXPECT_EQ(gl->glIsTexture(firstId), GL_FALSE);
    EXPECT_EQ(gl->glIsTexture(secondId), GL_TRUE);

    cache.release();
    EXPECT_EQ(gl->glIsTexture(secondId), GL_FALSE);
    expectNoError("after the cache's release");
}

TEST_F(DecalTextureCacheOpenGl, UploadsABuiltInImageAndNothingForAnImageThatDoesNotDecode)
{
    const GlFunctions   gl = currentGlFunctions();
    TextureStateManager states(gl);
    const auto          garbage = designImage("decals/a.png", {});
    DecalTextureLookup  lookup(integerState(GL_MAX_TEXTURE_SIZE), designWith(garbage));
    DecalTextureCache   cache(lookup, DecalTextureCache::openGlTextures(gl, &states));

    const TextureObject* balsa = cache.textureFor(TextureSource{
        .kind = TextureSource::Kind::BUILT_IN, .name = "/datafiles/textures/balsa.jpg"});
    ASSERT_NE(balsa, nullptr);
    EXPECT_EQ(textureWidth(gl, balsa->id()), 512);
    EXPECT_EQ(cache.textureFor(decalSource()), nullptr);
    EXPECT_EQ(cache.size(), 1U);
    cache.release();
    expectNoError("after the built-in texture");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
