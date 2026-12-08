// The gl suite of GlTexture (gui.opengl): a decoded image uploaded as Texture.java uploads a decal
// (GL_SRGB8_ALPHA8, mipmaps, the creation parameters, the anisotropy where the driver has it), the
// built-in textures uploaded, an image larger than the context allows refused, an error an earlier
// call left reported and not blamed on the upload, and the stored alpha of a semi-transparent texel
// kept (WeightedBlendedTransparencyGoldenTest). Parameters,
// formats and stored texture data are read back; never a drawn frame's colour (U-M6-4).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QImage>
#include <QOpenGLFunctions_3_2_Core>
#include <QString>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/BuiltinTextures.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlTexture.h"
#include "QtRocket/gui/figure3d/TextureImage.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/rocket/DefaultAppearance.h"
#include "QtRocket/util/Error.h"
#include "TextureTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

using GlTextureOpenGl = OpenGlTest;

/// A capability OpenGL does not know (glEnable() of it: GL_INVALID_ENUM).
constexpr GLenum kNoCapability = 0x7FFF;

/// A parameter of the texture bound to the active unit's GL_TEXTURE_2D.
[[nodiscard]] GLint textureParameter(const GlFunctions& gl, GLenum name)
{
    GLint value = 0;
    gl->glGetTexParameteriv(GL_TEXTURE_2D, name, &value);
    return value;
}

/// A parameter of the level @p level of the texture bound to the active unit's GL_TEXTURE_2D.
[[nodiscard]] GLint levelParameter(const GlFunctions& gl, GLint level, GLenum name)
{
    GLint value = 0;
    gl->glGetTexLevelParameteriv(GL_TEXTURE_2D, level, name, &value);
    return value;
}

/// @p encoded decoded for this context's largest texture size, which it must be.
[[nodiscard]] TextureImage decoded(std::span<const std::byte> encoded, GLint maxTextureSize)
{
    Result<TextureImage> image = TextureImage::decode(encoded, maxTextureSize);
    if (!image.has_value())
    {
        ADD_FAILURE() << image.error().message;
        return {1, 1, std::vector<std::uint8_t>(TextureImage::kBytesPerTexel, 0)};
    }
    return std::move(*image);
}

/// Checks the creation parameters of Texture.java:590-594 of the texture bound to the active unit.
void expectCreationParameters(const GlFunctions& gl)
{
    EXPECT_EQ(textureParameter(gl, GL_TEXTURE_WRAP_S), GL_CLAMP_TO_EDGE);
    EXPECT_EQ(textureParameter(gl, GL_TEXTURE_WRAP_T), GL_CLAMP_TO_EDGE);
    EXPECT_EQ(textureParameter(gl, GL_TEXTURE_MIN_FILTER), GL_LINEAR_MIPMAP_LINEAR);
    EXPECT_EQ(textureParameter(gl, GL_TEXTURE_MAG_FILTER), GL_LINEAR);
}

/// Checks the size and the mipmaps of the texture bound to the active unit, @p width x @p height
/// texels.
void expectSizeAndMipmaps(const GlFunctions& gl, int width, int height)
{
    EXPECT_EQ(levelParameter(gl, 0, GL_TEXTURE_WIDTH), width);
    EXPECT_EQ(levelParameter(gl, 0, GL_TEXTURE_HEIGHT), height);
    // glGenerateMipmap(): the level 1 is half as large (at least 1).
    EXPECT_EQ(levelParameter(gl, 1, GL_TEXTURE_WIDTH), std::max(1, width / 2));
    EXPECT_EQ(levelParameter(gl, 1, GL_TEXTURE_HEIGHT), std::max(1, height / 2));
}

TEST_F(GlTextureOpenGl, UploadsAnSrgbTextureWithMipmapsAndItsCreationParameters)
{
    const GlFunctions gl = currentGlFunctions();
    // The active unit's binding and the unpack alignment are given back.
    GLuint other = 0;
    gl->glGenTextures(1, &other);
    gl->glBindTexture(GL_TEXTURE_2D, other);
    gl->glPixelStorei(GL_UNPACK_ALIGNMENT, 8);

    const TextureImage image = decoded(solidPng(5, 3), integerState(GL_MAX_TEXTURE_SIZE));
    Result<std::unique_ptr<GlTexture>> texture = GlTexture::create(gl, image);
    ASSERT_TRUE(texture.has_value()) << texture.error().message;
    const GLuint id = (*texture)->id();
    EXPECT_NE(id, 0U);
    EXPECT_EQ((*texture)->width(), 5);
    EXPECT_EQ((*texture)->height(), 3);
    EXPECT_EQ(integerState(GL_TEXTURE_BINDING_2D), static_cast<GLint>(other));
    EXPECT_EQ(integerState(GL_UNPACK_ALIGNMENT), 8);
    gl->glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    EXPECT_EQ(textureInternalFormat(id), GL_SRGB8_ALPHA8);

    gl->glBindTexture(GL_TEXTURE_2D, id);
    expectCreationParameters(gl);
    expectSizeAndMipmaps(gl, 5, 3);
    gl->glBindTexture(GL_TEXTURE_2D, 0);
    expectNoError("after the upload");

    (*texture)->release();
    EXPECT_EQ((*texture)->id(), 0U);
    EXPECT_EQ(gl->glIsTexture(id), GL_FALSE);
    (*texture)->release();
    gl->glDeleteTextures(1, &other);
    expectNoError("after the release");
}

TEST_F(GlTextureOpenGl, AnErrorLeftBeforeTheUploadIsReportedAndNotBlamedOnIt)
{
    const GlFunctions  gl    = currentGlFunctions();
    const TextureImage image = decoded(solidPng(4, 4), integerState(GL_MAX_TEXTURE_SIZE));

    // An earlier draw's error (a capability OpenGL does not know enabled): logged, cleared, and
    // the upload made (Java's completeCreation() would abandon the texture for it).
    Result<std::unique_ptr<GlTexture>> texture;
    {
        const ExpectedQtMessage pending(QStringLiteral(
            "^OpenGL errors pending before texture upload \\(memory\\), not its own: "
            "GL_INVALID_ENUM$"));
        gl->glEnable(kNoCapability);
        texture = GlTexture::create(gl, image);
        EXPECT_EQ(pending.count(), 1);
    }
    ASSERT_TRUE(texture.has_value()) << texture.error().message;
    EXPECT_NE((*texture)->id(), 0U);
    EXPECT_EQ(textureInternalFormat((*texture)->id()), GL_SRGB8_ALPHA8);
    expectNoError("after an upload with an error left before it");
    (*texture)->release();
    expectNoError("after the release");
}

TEST_F(GlTextureOpenGl, TakesTheLargestAnisotropyWhereTheDriverHasIt)
{
    const GlFunctions gl = currentGlFunctions();
    if (!GlTexture::hasAnisotropicFiltering(gl))
    {
        GTEST_SKIP() << "no anisotropic filtering: " << contextInfo().renderer;
    }
    GLfloat maxAnisotropy = 0.0F;
    gl->glGetFloatv(GlTexture::kMaxTextureMaxAnisotropy, &maxAnisotropy);
    const TextureImage image = decoded(solidPng(4, 4), integerState(GL_MAX_TEXTURE_SIZE));
    Result<std::unique_ptr<GlTexture>> texture = GlTexture::create(gl, image);
    ASSERT_TRUE(texture.has_value()) << texture.error().message;
    gl->glBindTexture(GL_TEXTURE_2D, (*texture)->id());
    GLfloat anisotropy = 0.0F;
    gl->glGetTexParameterfv(GL_TEXTURE_2D, GlTexture::kTextureMaxAnisotropy, &anisotropy);
    gl->glBindTexture(GL_TEXTURE_2D, 0);
    // Texture.applyAnisotropicFilteringIfAvailable(): the largest, when more than 1.
    EXPECT_EQ(anisotropy, maxAnisotropy > 1.0F ? maxAnisotropy : 1.0F);
    (*texture)->release();
    expectNoError("after the anisotropy");
}

TEST_F(GlTextureOpenGl, RefusesAnImageLargerThanTheContextAllows)
{
    const GlFunctions gl          = currentGlFunctions();
    const GLint       maxSize     = integerState(GL_MAX_TEXTURE_SIZE);
    const GLint       boundBefore = integerState(GL_TEXTURE_BINDING_2D);
    // One row one texel wider than the context allows (Texture's validation, again at the
    // upload: the lookup decoded for the probe's size).
    const TextureImage wide(
        maxSize + 1, 1,
        std::vector<std::uint8_t>(
            static_cast<std::size_t>(maxSize + 1) * TextureImage::kBytesPerTexel, 255));
    const Result<std::unique_ptr<GlTexture>> texture = GlTexture::create(gl, wide);
    ASSERT_FALSE(texture.has_value());
    EXPECT_EQ(texture.error().code, ErrorCode::INVALID_ARGUMENT);
    EXPECT_EQ(integerState(GL_TEXTURE_BINDING_2D), boundBefore);
    expectNoError("after the refusal");
}

/// Uploads the built-in image @p name and checks its texture.
void expectBuiltInUploads(const GlFunctions& gl, std::string_view name, GLint maxTextureSize)
{
    SCOPED_TRACE(std::string(name));
    const Result<std::vector<std::byte>> bytes = BuiltinTextures::bytes(name);
    ASSERT_TRUE(bytes.has_value()) << bytes.error().message;
    const TextureImage                 image   = decoded(*bytes, maxTextureSize);
    Result<std::unique_ptr<GlTexture>> texture = GlTexture::create(gl, image);
    ASSERT_TRUE(texture.has_value()) << texture.error().message;
    gl->glBindTexture(GL_TEXTURE_2D, (*texture)->id());
    EXPECT_EQ(levelParameter(gl, 0, GL_TEXTURE_INTERNAL_FORMAT), GL_SRGB8_ALPHA8);
    EXPECT_EQ(levelParameter(gl, 0, GL_TEXTURE_WIDTH), image.width());
    EXPECT_EQ(levelParameter(gl, 0, GL_TEXTURE_HEIGHT), image.height());
    gl->glBindTexture(GL_TEXTURE_2D, 0);
    (*texture)->release();
}

TEST_F(GlTextureOpenGl, UploadsEveryBuiltInTexture)
{
    const GlFunctions gl      = currentGlFunctions();
    const GLint       maxSize = integerState(GL_MAX_TEXTURE_SIZE);
    for (const std::string_view name : DefaultAppearance::builtInTextureNames())
    {
        expectBuiltInUploads(gl, name, maxSize);
    }
    expectNoError("after the built-in textures");
}

TEST_F(GlTextureOpenGl, ItsDestructorDeletesTheTextureWhileItsContextIsCurrent)
{
    const GlFunctions   gl = currentGlFunctions();
    TextureStateManager textures(gl);
    const TextureImage  image = decoded(solidPng(2, 2), integerState(GL_MAX_TEXTURE_SIZE));
    GLuint              id    = 0;
    {
        Result<std::unique_ptr<GlTexture>> texture = GlTexture::create(gl, image, &textures);
        ASSERT_TRUE(texture.has_value()) << texture.error().message;
        id = (*texture)->id();
        textures.bindTexture(TextureStateManager::kMaterialTextureUnit, GL_TEXTURE_2D, id);
        EXPECT_EQ(integerState(GL_TEXTURE_BINDING_2D), static_cast<GLint>(id));
    }
    // Deleted (and evicted from the manager, whose knowledge of the name is gone with it).
    EXPECT_EQ(gl->glIsTexture(id), GL_FALSE);
    EXPECT_EQ(integerState(GL_TEXTURE_BINDING_2D), 0);
    expectNoError("after the destructor");
}

// Port of WeightedBlendedTransparencyGoldenTest.decalTexturePreservesSemiTransparentAlphaPrecision
// (the texture's format and stored alpha; the frame goldens of that class are not ported).
TEST_F(GlTextureOpenGl, DecalTexturePreservesSemiTransparentAlphaPrecision)
{
    const GlFunctions gl = currentGlFunctions();
    // createSemiTransparentPng(): 2 x 2 texels of ARGB (128, 192, 96, 48).
    QImage source(2, 2, QImage::Format_ARGB32);
    source.fill(QColor(192, 96, 48, 128));
    const TextureImage image =
        decoded(encodedImage(source, "png"), integerState(GL_MAX_TEXTURE_SIZE));
    Result<std::unique_ptr<GlTexture>> texture = GlTexture::create(gl, image);
    ASSERT_TRUE(texture.has_value()) << texture.error().message;

    gl->glBindTexture(GL_TEXTURE_2D, (*texture)->id());
    const GLint internalFormat = levelParameter(gl, 0, GL_TEXTURE_INTERNAL_FORMAT);
    const GLint alphaBits      = levelParameter(gl, 0, GL_TEXTURE_ALPHA_SIZE);
    // 2 x 2 texels of 4 bytes.
    std::array<std::uint8_t, 16> readback{};
    gl->glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, readback.data());
    gl->glBindTexture(GL_TEXTURE_2D, 0);
    (*texture)->release();

    EXPECT_EQ(internalFormat, GL_SRGB8_ALPHA8)
        << "Decals should use a deterministic sized sRGB format";
    EXPECT_GE(alphaBits, 8) << "Decal alpha storage has only " << alphaBits << " bits";
    EXPECT_EQ(readback[3], 128)
        << "A semi-transparent texel should survive GPU upload without quantization";
    expectNoError("after the readback");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
