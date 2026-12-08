#pragma once

#include <QOpenGLFunctions_3_2_Core>

namespace QtRocket::Gui
{

/// A texture the 3D view's decal texture cache holds (DecalTextureCache): its OpenGL name and its
/// release, OpenRocket's Texture as the cache and its tests see it (getId(), cleanup();
/// AppearanceFactory's tests mock it). GlTexture in the renderer; a test's double without OpenGL.
class TextureObject
{
public:
    TextureObject()                                = default;
    virtual ~TextureObject()                       = default;
    TextureObject(const TextureObject&)            = delete;
    TextureObject& operator=(const TextureObject&) = delete;
    TextureObject(TextureObject&&)                 = delete;
    TextureObject& operator=(TextureObject&&)      = delete;

    /// The OpenGL name of the texture (a GL_TEXTURE_2D), 0 once released (Texture.getId()).
    [[nodiscard]] virtual GLuint id() const noexcept = 0;
    /// Deletes the texture now (Texture.cleanup()); its context must be current. Again does
    /// nothing.
    virtual void release() = 0;
};

}  // namespace QtRocket::Gui
