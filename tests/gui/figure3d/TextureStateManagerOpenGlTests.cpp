// The gl suite of TextureStateManager (gui.opengl): an sRGB texture (GL_SRGB8_ALPHA8, mipmapped)
// takes the wrap modes the decals' edge modes need (GL_CLAMP_TO_BORDER, GL_MIRRORED_REPEAT,
// GL_REPEAT, GL_CLAMP_TO_EDGE: OpenRocket bug 115's fix in run 3 relies on them) and the filters
// OpenRocket sets; the shadow map's unit 2; what the cache skips and forgets. Parameters and
// bindings are read back; never a sampled colour (U-M6-4).

#include <array>
#include <cstddef>
#include <cstdint>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"

namespace QtRocket::Gui::Test
{

namespace
{

using TextureStateManagerOpenGl = OpenGlTest;

/// A 4 x 4 texture of GL_SRGB8_ALPHA8 with its mipmaps (bound to the active unit afterwards), as a
/// decal's texture is made (Texture.java: sRGB, mipmapped).
[[nodiscard]] GLuint srgbTexture(const GlFunctions& gl)
{
    // 4 x 4 texels of 4 bytes.
    std::array<std::uint8_t, std::size_t{64}> texels{};
    texels.fill(200);
    GLuint texture = 0;
    gl->glGenTextures(1, &texture);
    gl->glBindTexture(GL_TEXTURE_2D, texture);
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     texels.data());
    gl->glGenerateMipmap(GL_TEXTURE_2D);
    return texture;
}

/// A parameter of the texture bound to the active unit's GL_TEXTURE_2D.
[[nodiscard]] GLint textureParameter(const GlFunctions& gl, GLenum name)
{
    GLint value = 0;
    gl->glGetTexParameteriv(GL_TEXTURE_2D, name, &value);
    return value;
}

TEST_F(TextureStateManagerOpenGl, AnSrgbTextureTakesTheDecalsWrapModesAndFilters)
{
    const GlFunctions   gl = currentGlFunctions();
    TextureStateManager textures(gl);
    const GLuint        texture = srgbTexture(gl);
    EXPECT_EQ(textureInternalFormat(texture), GL_SRGB8_ALPHA8);
    textures.bindTexture(TextureStateManager::kMaterialTextureUnit, GL_TEXTURE_2D, texture);
    EXPECT_EQ(integerState(GL_ACTIVE_TEXTURE), GL_TEXTURE0);
    EXPECT_EQ(integerState(GL_TEXTURE_BINDING_2D), static_cast<GLint>(texture));

    // DefaultMaterialBinder: trilinear minification, nearest magnification.
    textures.setTextureParams(GL_TEXTURE_2D, texture, GL_CLAMP_TO_BORDER, GL_MIRRORED_REPEAT,
                              GL_LINEAR_MIPMAP_LINEAR, GL_NEAREST);
    constexpr std::array<float, 4> kTransparent{0.0F, 0.0F, 0.0F, 0.0F};
    gl->glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, kTransparent.data());
    EXPECT_EQ(textureParameter(gl, GL_TEXTURE_WRAP_S), GL_CLAMP_TO_BORDER);
    EXPECT_EQ(textureParameter(gl, GL_TEXTURE_WRAP_T), GL_MIRRORED_REPEAT);
    EXPECT_EQ(textureParameter(gl, GL_TEXTURE_MIN_FILTER), GL_LINEAR_MIPMAP_LINEAR);
    EXPECT_EQ(textureParameter(gl, GL_TEXTURE_MAG_FILTER), GL_NEAREST);
    textures.setTextureParams(GL_TEXTURE_2D, texture, GL_REPEAT, GL_CLAMP_TO_EDGE,
                              GL_LINEAR_MIPMAP_LINEAR, GL_NEAREST);
    EXPECT_EQ(textureParameter(gl, GL_TEXTURE_WRAP_S), GL_REPEAT);
    EXPECT_EQ(textureParameter(gl, GL_TEXTURE_WRAP_T), GL_CLAMP_TO_EDGE);
    expectNoError("after the texture's parameters were set");
    gl->glDeleteTextures(1, &texture);
}

TEST_F(TextureStateManagerOpenGl, TheShadowMapIsOnUnitTwo)
{
    const GlFunctions   gl = currentGlFunctions();
    TextureStateManager textures(gl);
    const GLuint        texture = srgbTexture(gl);
    textures.bindTexture(TextureStateManager::kShadowMapUnit, GL_TEXTURE_2D, texture);
    EXPECT_EQ(integerState(GL_ACTIVE_TEXTURE), GL_TEXTURE2);
    EXPECT_EQ(integerState(GL_TEXTURE_BINDING_2D), static_cast<GLint>(texture));
    // A unit outside the 32 it tracks is ignored.
    textures.bindTexture(TextureStateManager::kMaxTextureUnits, GL_TEXTURE_2D, 0);
    EXPECT_EQ(integerState(GL_ACTIVE_TEXTURE), GL_TEXTURE2);
    expectNoError("after the shadow map's unit was bound");
    gl->glDeleteTextures(1, &texture);
}

TEST_F(TextureStateManagerOpenGl, SkipsWhatItKnowsUntilItIsResetOrTheTextureEvicted)
{
    const GlFunctions   gl = currentGlFunctions();
    TextureStateManager textures(gl);
    const GLuint        first  = srgbTexture(gl);
    const GLuint        second = srgbTexture(gl);
    textures.bindTexture(0, GL_TEXTURE_2D, first);
    // A binding changed behind the manager: it still thinks the first is bound, and skips it.
    gl->glBindTexture(GL_TEXTURE_2D, second);
    textures.bindTexture(0, GL_TEXTURE_2D, first);
    EXPECT_EQ(integerState(GL_TEXTURE_BINDING_2D), static_cast<GLint>(second));
    // Reset (as the renderer does each frame), it binds again.
    textures.reset();
    textures.bindTexture(0, GL_TEXTURE_2D, first);
    EXPECT_EQ(integerState(GL_TEXTURE_BINDING_2D), static_cast<GLint>(first));
    // A texture evicted (deleted: its name may come back) is bound again too.
    gl->glBindTexture(GL_TEXTURE_2D, second);
    textures.evictTexture(first);
    textures.bindTexture(0, GL_TEXTURE_2D, first);
    EXPECT_EQ(integerState(GL_TEXTURE_BINDING_2D), static_cast<GLint>(first));
    expectNoError("after the bindings");
    gl->glDeleteTextures(1, &first);
    gl->glDeleteTextures(1, &second);
}

}  // namespace

}  // namespace QtRocket::Gui::Test
