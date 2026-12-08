#include "QtRocket/gui/figure3d/GlTexture.h"

#include <expected>
#include <memory>
#include <utility>

#include <QByteArray>
#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/TextureImage.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// One integer of @p gl's state.
[[nodiscard]] GLint integerState(const GlFunctions& gl, GLenum name)
{
    GLint value = 0;
    gl->glGetIntegerv(name, &value);
    return value;
}

/// applyAnisotropicFilteringIfAvailable(): the largest anisotropy for the texture bound to the
/// active unit, where the context filters anisotropically and allows more than 1.
void applyAnisotropicFilteringIfAvailable(const GlFunctions& gl)
{
    if (!GlTexture::hasAnisotropicFiltering(gl))
    {
        return;
    }
    GLfloat maxAnisotropy = 0.0F;
    gl->glGetFloatv(GlTexture::kMaxTextureMaxAnisotropy, &maxAnisotropy);
    if (maxAnisotropy > 1.0F)
    {
        gl->glTexParameterf(GL_TEXTURE_2D, GlTexture::kTextureMaxAnisotropy, maxAnisotropy);
    }
}

/// glTexImage2D() of @p image as the level 0 of the texture bound to the active unit, in
/// GL_SRGB8_ALPHA8, tightly packed (uploadTightlyPackedByteTexture2D()).
void uploadTightlyPacked(const GlFunctions& gl, const TextureImage& image)
{
    const GLint previousUnpackAlignment = integerState(gl, GL_UNPACK_ALIGNMENT);
    if (previousUnpackAlignment != 1)
    {
        gl->glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    }
    // Use a sized format so every driver preserves the same eight-bit alpha precision.
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, image.width(), image.height(), 0, GL_RGBA,
                     GL_UNSIGNED_BYTE, image.texels().data());
    if (previousUnpackAlignment != 1)
    {
        gl->glPixelStorei(GL_UNPACK_ALIGNMENT, previousUnpackAlignment);
    }
}

}  // namespace

Result<std::unique_ptr<GlTexture>> GlTexture::create(const GlFunctions&   gl,
                                                     const TextureImage&  image,
                                                     TextureStateManager* textureStates)
{
    QTROCKET_ASSERT(gl.isCurrent());
    // The flags an earlier draw of the frame left are not the upload's (completeCreation() would
    // blame them on it): reported and cleared first, so that its check sees its own alone.
    static_cast<void>(GlErrors::reportPendingErrors(gl, "texture upload (memory)"));
    if (Result<void> valid = TextureImage::validateDimensions(
            image.width(), image.height(), integerState(gl, GL_MAX_TEXTURE_SIZE));
        !valid.has_value())
    {
        return std::unexpected(std::move(valid.error()));
    }

    const auto previousTexture = static_cast<GLuint>(integerState(gl, GL_TEXTURE_BINDING_2D));
    GLuint     texture         = 0;
    gl->glGenTextures(1, &texture);
    gl->glBindTexture(GL_TEXTURE_2D, texture);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    applyAnisotropicFilteringIfAvailable(gl);
    uploadTightlyPacked(gl, image);
    gl->glGenerateMipmap(GL_TEXTURE_2D);
    // completeCreation("memory")
    const Result<void> uploaded = GlErrors::check(gl, "texture upload (memory)");
    gl->glBindTexture(GL_TEXTURE_2D, previousTexture);
    if (!uploaded.has_value())
    {
        // abandonTexture()
        gl->glDeleteTextures(1, &texture);
        return std::unexpected(uploaded.error());
    }
    if (textureStates != nullptr)
    {
        // The parameters were set behind the manager, and the name may be a deleted texture's.
        textureStates->evictTexture(texture);
    }
    return std::make_unique<GlTexture>(Token{}, gl, texture, image.width(), image.height(),
                                       textureStates);
}

bool GlTexture::hasAnisotropicFiltering(const GlFunctions& gl)
{
    const QOpenGLContext* const context = gl.context();
    QTROCKET_ASSERT(context != nullptr);
    return context->hasExtension(QByteArrayLiteral("GL_EXT_texture_filter_anisotropic")) ||
           context->hasExtension(QByteArrayLiteral("GL_ARB_texture_filter_anisotropic"));
}

GlTexture::GlTexture(Token /*token*/, GlFunctions gl, GLuint texture, int width, int height,
                     TextureStateManager* textureStates)
  : m_gl(std::move(gl)),
    m_texture(texture),
    m_width(width),
    m_height(height),
    m_textureStates(textureStates)
{
}

GlTexture::~GlTexture()
{
    if (m_texture != 0 && m_gl.isCurrent())
    {
        deleteTexture();
    }
}

void GlTexture::release()
{
    if (m_texture == 0)
    {
        return;
    }
    QTROCKET_ASSERT(m_gl.isCurrent());
    deleteTexture();
}

void GlTexture::deleteTexture()
{
    if (m_textureStates != nullptr)
    {
        m_textureStates->evictTexture(m_texture);
    }
    m_gl->glDeleteTextures(1, &m_texture);
    m_texture = 0;
}

}  // namespace QtRocket::Gui
