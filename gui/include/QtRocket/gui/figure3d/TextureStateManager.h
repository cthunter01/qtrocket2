#pragma once

#include <array>
#include <map>
#include <optional>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/TextureBinder.h"

namespace QtRocket::Gui
{

/// The texture units' bindings and the textures' parameters of one context, cached so that a
/// binding or a parameter that is already so is not set again (OpenRocket's TextureStateManager,
/// TextureStateManager.java). One per renderer (per context).
///
/// The units: a material's texture on unit 0 (kMaterialTextureUnit, fragment.glsl's
/// textureSampler), the shadow map always on unit 2 (kShadowMapUnit, shadowMap; SceneLighting's
/// SHADOW_TEXTURE_UNIT), also while shadows are off: the two samplers have different types
/// (sampler2D, sampler2DShadow), and two sampler types on one unit make every draw
/// GL_INVALID_OPERATION on a strict driver.
///
/// Deviation: OpenRocket evicts a deleted texture from every manager of the process (a static set
/// of them, TextureStateManager.evictDeletedTexture()); QtRocket keeps no process-wide state, and a
/// texture's name means something in its own context only: what deletes a texture tells its
/// context's manager (evictTexture(); RenderTarget and PostProcessTarget take it).
///
/// Its context must be current whenever it is used. For the GUI thread only.
class TextureStateManager final : public TextureBinder
{
public:
    /// The texture units it tracks, 0 to 31 (MAX_TEXTURE_UNITS): a unit outside is ignored.
    static constexpr int kMaxTextureUnits = 32;
    /// The unit of a material's texture (DefaultMaterialBinder's bindTexture(0, ...)).
    static constexpr int kMaterialTextureUnit = 0;
    /// The unit of the shadow map (SceneLighting.SHADOW_TEXTURE_UNIT), always.
    static constexpr int kShadowMapUnit = 2;

    /// A manager of @p gl's context that knows nothing of its state yet.
    explicit TextureStateManager(GlFunctions gl);

    /// Binds @p textureId to @p unit unless it is known to be bound there, and makes @p unit the
    /// active unit unless it is known to be (TextureStateManager.bindTexture()).
    void bindTexture(int unit, GLenum textureType, GLuint textureId) override;
    /// Sets each parameter that differs from what it knows of @p textureId
    /// (TextureStateManager.setTextureParams()); the texture must be bound to the active unit.
    void setTextureParams(GLenum textureType, GLuint textureId, GLint wrapS, GLint wrapT,
                          GLint minFilter, GLint magFilter) override;
    /// Forgets every binding and parameter and the active unit (after OpenGL state was changed
    /// around it: the renderer resets it at the start of each frame).
    void reset() override;
    /// Forgets what it knows of the texture @p textureId, which was deleted (its name may come
    /// back for another texture).
    void evictTexture(GLuint textureId);

private:
    /// A texture's parameters as last set (nullopt: not known).
    struct TextureParams
    {
        std::optional<GLint> wrapS;
        std::optional<GLint> wrapT;
        std::optional<GLint> minFilter;
        std::optional<GLint> magFilter;
    };
    /// The texture bound to each unit, per texture target (nullopt: not known).
    using UnitBindings = std::array<std::optional<GLuint>, kMaxTextureUnits>;

    GlFunctions                                        m_gl;
    std::map<GLenum, UnitBindings>                     m_boundTexturesByType;
    std::optional<int>                                 m_activeTextureUnit;
    std::map<std::pair<GLenum, GLuint>, TextureParams> m_textureParams;
};

}  // namespace QtRocket::Gui
