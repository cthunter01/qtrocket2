#pragma once

#include <QOpenGLFunctions_3_2_Core>

namespace QtRocket::Gui
{

/// Binds textures to units and sets their parameters (OpenRocket's TextureBinder,
/// TextureBinder.java): the renderer's TextureStateManager, which skips what is already so. The
/// passes and FullscreenQuad::drawTexture() take this interface.
class TextureBinder
{
public:
    TextureBinder()                                = default;
    virtual ~TextureBinder()                       = default;
    TextureBinder(const TextureBinder&)            = delete;
    TextureBinder& operator=(const TextureBinder&) = delete;
    TextureBinder(TextureBinder&&)                 = delete;
    TextureBinder& operator=(TextureBinder&&)      = delete;

    /// Binds the texture @p textureId (0: none) of the target @p textureType (GL_TEXTURE_2D) to the
    /// texture unit @p unit, which becomes the active one.
    virtual void bindTexture(int unit, GLenum textureType, GLuint textureId) = 0;
    /// Sets the wrap modes and filters of the texture @p textureId of @p textureType, which must
    /// be bound to the active unit.
    virtual void setTextureParams(GLenum textureType, GLuint textureId, GLint wrapS, GLint wrapT,
                                  GLint minFilter, GLint magFilter) = 0;
    /// Forgets what it knows of OpenGL's state, after a change made around it.
    virtual void reset() = 0;
};

}  // namespace QtRocket::Gui
