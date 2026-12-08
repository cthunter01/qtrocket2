#pragma once

#include <memory>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/TextureImage.h"
#include "QtRocket/gui/figure3d/TextureObject.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class TextureStateManager;

/// A decal's or a built-in image's texture on the GPU: the upload half of OpenRocket's
/// Texture(ByteBuffer) (Texture.java:587-631), from an image TextureImage decoded.
///
/// create() makes a GL_TEXTURE_2D of the internal format GL_SRGB8_ALPHA8 (a sized sRGB format,
/// so that every driver keeps the same 8-bit alpha: the shader samples linear colours), with the
/// image as its level 0 and the mipmaps glGenerateMipmap() makes, and the creation parameters of
/// Texture.java:590-595: the wrap GL_CLAMP_TO_EDGE in S and T, the minification
/// GL_LINEAR_MIPMAP_LINEAR, the magnification GL_LINEAR, and the largest anisotropy
/// (GL_MAX_TEXTURE_MAX_ANISOTROPY) where the driver has anisotropic filtering and allows more than
/// 1. One texture serves the materials of every edge mode (the decal texture cache keeps one per
/// image): the binder (DefaultMaterialBinder's port, Milestone 6 run 3) sets the wrap and the
/// filters of the draw at each bind through the TextureStateManager, as OpenGL 3.2 has no sampler
/// objects.
///
/// Deviations from OpenRocket:
/// - The image comes decoded (TextureImage::decode(), the lookup's: once per image version), and
///   create() checks its size again against this context's GL_MAX_TEXTURE_SIZE (Java checks it,
///   once, as it decodes).
/// - Anisotropic filtering is used where the context has GL_EXT_texture_filter_anisotropic, as in
///   Java, or GL_ARB_texture_filter_anisotropic (OpenGL 4.6's, of the same constants).
/// - The texture is uploaded tightly packed (GL_UNPACK_ALIGNMENT 1 for the upload, the alignment
///   before given back after it), as Texture.java's own uploadTightlyPackedByteTexture2D() does for
///   its cubemaps: Java's decal upload trusts the default alignment of 4.
/// - The texture binding of the active unit is given back after the upload (Java leaves the new
///   texture bound, and its binder saves and restores the binding around a texture made during a
///   draw, DefaultMaterialBinder.createDefaultAppearance()): a texture may be made in the middle of
///   a frame, and the TextureStateManager's knowledge of the bindings stays true.
/// - A failure is an error with the OpenGL errors ("texture upload (memory)", as Java's
///   GLErrors.check()), after which nothing is left in OpenGL: Java throws.
/// - The errors an earlier call left pending (an earlier draw of the frame: a texture is made at
///   its first bind) are cleared before the upload and logged as a warning
///   (GlErrors::reportPendingErrors()), not blamed on the upload: Java's completeCreation()
///   drains them into the upload's own error (it uploads behind the scene's resource boundary).
///
/// Made with its context current and released with it current (GlFunctions); a destructor deletes
/// the texture only while its context is current, else leaves it to the context. Neither copied
/// nor moved. For the GUI thread only.
class GlTexture final : public TextureObject
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// GL_TEXTURE_MAX_ANISOTROPY (OpenGL 4.6; GL_TEXTURE_MAX_ANISOTROPY_EXT of
    /// GL_EXT_texture_filter_anisotropic), not in every platform's OpenGL 3.2 headers.
    static constexpr GLenum kTextureMaxAnisotropy = 0x84FE;
    /// GL_MAX_TEXTURE_MAX_ANISOTROPY (GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT).
    static constexpr GLenum kMaxTextureMaxAnisotropy = 0x84FF;

    /// Uploads @p image into a new texture of @p gl's context, which is current (see the class
    /// comment): an error of ErrorCode::INVALID_ARGUMENT when the image is larger than this
    /// context's textures may be (TextureImage::validateDimensions()), with nothing made, or with
    /// the OpenGL errors the upload left. @p textureStates, when given, forgets what it knew of the
    /// new texture's name (its parameters are set behind it) and is told when the texture is
    /// released (TextureStateManager::evictTexture()); it must outlive the texture.
    [[nodiscard]] static Result<std::unique_ptr<GlTexture>> create(
        const GlFunctions& gl, const TextureImage& image,
        TextureStateManager* textureStates = nullptr);

    /// Whether @p gl's context, which is current, filters anisotropically
    /// (GL_EXT_texture_filter_anisotropic or GL_ARB_texture_filter_anisotropic).
    [[nodiscard]] static bool hasAnisotropicFiltering(const GlFunctions& gl);

    /// Only for create(): the uploaded texture.
    GlTexture(Token /*token*/, GlFunctions gl, GLuint texture, int width, int height,
              TextureStateManager* textureStates);
    ~GlTexture() override;

    GlTexture(const GlTexture&)            = delete;
    GlTexture& operator=(const GlTexture&) = delete;
    GlTexture(GlTexture&&)                 = delete;
    GlTexture& operator=(GlTexture&&)      = delete;

    [[nodiscard]] GLuint id() const noexcept override { return m_texture; }
    /// The texels in a row and the rows of its level 0 (Texture.getWidth(), getHeight()).
    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }

    /// Deletes the texture now and tells the TextureStateManager (Texture.cleanup()); its context
    /// must be current. Again does nothing.
    void release() override;

private:
    /// Deletes the texture (non-zero) and tells the TextureStateManager; the context is current.
    void deleteTexture();

    GlFunctions          m_gl;
    GLuint               m_texture;
    int                  m_width;
    int                  m_height;
    TextureStateManager* m_textureStates;
};

}  // namespace QtRocket::Gui
