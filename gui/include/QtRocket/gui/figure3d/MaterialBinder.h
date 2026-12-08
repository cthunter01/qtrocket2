#pragma once

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/TextureWrap.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureBinder.h"

namespace QtRocket::Gui
{

class TextureObject;

/// Sets one scene object's material and matrices as the main program's uniforms and binds its
/// texture: the OpenGL half of OpenRocket's DefaultMaterialBinder (rendering/
/// DefaultMaterialBinder.java:47-130, bind()). The values are the core's: MaterialBinding (what
/// DefaultMaterialBinder computes for the object in the view's mode, FramePlan::Object::binding:
/// "3D Figure"'s colours, "3D Unfinished"'s class defaults and QtRocket's fixes of OpenRocket bugs
/// 115 to 117), so that the binder only sets them; it never decides a rule of its own.
///
/// bind() sets, in Java's order: model and normalMatrix (the transposed inverse of the model
/// matrix's upper 3x3, Matrix4f::normal(), derived on the CPU once per draw), isUnlit, xrayMode,
/// objectColor (linear), materialSpecular, renderStyle (Material3D::RenderStyle's value: 0 SOLID,
/// 1 TEXTURED), shine, roughnessScale, roughnessStrength, textureOpacityAffectsAlpha,
/// hideInnerSurfaces (the binding's; the geometry pass then sets the draw's,
/// FramePlan::Draw::hideInnerSurfaces), opacity and textureTransformMatrix (set whether or not a
/// texture is bound, as Java). Then the texture (DefaultMaterialBinder.java:112-129): when the
/// binding has one (MaterialBinding::texture: outside "3D Figure", a TEXTURED material with an
/// image), the renderer's DecalTextureCache gives the image's texture (textureFor(): it may upload
/// it now, which the cache does without changing the active unit or what the binder knows of it);
/// a texture with a name is bound to unit 0 (TextureStateManager::kMaterialTextureUnit) through
/// the TextureBinder, its parameters set at each bind (setTextureParams(): the wrap of the
/// binding's TextureWrap in S and T, textureWrapMode(), the minifying filter
/// GL_LINEAR_MIPMAP_LINEAR and the magnifying filter GL_NEAREST, "for sharper close-up texture
/// inspection while keeping trilinear mipmapping at distance"), textureSampler set to unit 0 and
/// hasTexture to 1; otherwise (no texture in the binding, an image that does not load, an upload
/// that failed) hasTexture 0 and textureSampler as it was.
///
/// The wrap (OpenRocket bug 115, fixed in the core's TextureWrap): REPEAT GL_REPEAT, "Repeat &
/// Mirror" GL_MIRRORED_REPEAT, "Clamp Edge Pixels" GL_CLAMP_TO_EDGE and "Sticker"
/// GL_CLAMP_TO_BORDER with the transparent border kStickerBorderColor (0, 0, 0, 0), which is
/// OpenGL's default GL_TEXTURE_BORDER_COLOR: nothing sets a texture's border colour (GlTexture
/// keeps the default, and one texture serves every material of its image), so the binder does not
/// set it; Java maps anything but REPEAT to GL_CLAMP_TO_EDGE.
///
/// Not ported (the core's, or not needed): the per-class caches of DefaultMaterialBinder (the
/// figure colours' static cache, OpenRocket bug 117; the unfinished appearances, the renderer's
/// UnfinishedMaterialCache), createDefaultAppearance()'s saving and restoring of the active unit's
/// binding around a lazy upload (GlTexture::create() gives the binding back itself) and
/// cleanup() (the caches it would release are the renderer's: DecalTextureCache::release(),
/// UnfinishedMaterialCache::clear()).
///
/// It refers to the renderer's main program, its uniforms, its texture binder and its decal
/// texture cache, which must outlive it. Their context must be current whenever it is used. For
/// the GUI thread only.
class MaterialBinder
{
public:
    /// A binder of the material uniforms of @p program, the main program, whose uniforms are
    /// @p uniforms, binding textures through @p textures (the renderer's TextureStateManager) from
    /// @p decalTextures (the renderer's cache, one per context).
    MaterialBinder(const ShaderProgram& program, const MainShaderUniforms& uniforms,
                   TextureBinder& textures, DecalTextureCache& decalTextures) noexcept;

    /// DefaultMaterialBinder.bind(): sets @p binding and the object's @p modelMatrix (its model
    /// and normal matrices) as the main program's uniforms and binds its texture (the class
    /// comment). The main program must be the current one. Returns the texture it bound, or null
    /// when it bound none (hasTexture 0).
    const TextureObject* bind(const MaterialBinding& binding, const Matrix4f& modelMatrix);

    /// The OpenGL wrap mode of @p wrap (GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE or
    /// GL_CLAMP_TO_BORDER).
    [[nodiscard]] static GLint textureWrapMode(TextureWrap wrap) noexcept;

private:
    /// DefaultMaterialBinder.java:112-129: the texture, or hasTexture 0.
    const TextureObject* bindTexture(const MaterialBinding& binding);

    const ShaderProgram*      m_program;
    const MainShaderUniforms* m_uniforms;
    TextureBinder*            m_textures;
    DecalTextureCache*        m_decalTextures;
};

}  // namespace QtRocket::Gui
