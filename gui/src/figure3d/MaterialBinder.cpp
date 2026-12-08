#include "QtRocket/gui/figure3d/MaterialBinder.h"

#include <array>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/Matrix3f.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/TextureWrap.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureBinder.h"
#include "QtRocket/gui/figure3d/TextureObject.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"

namespace QtRocket::Gui
{

namespace
{

// A "Sticker"'s border is OpenGL's default GL_TEXTURE_BORDER_COLOR, which nothing changes (the
// class comment): the binder sets no border colour.
static_assert(kStickerBorderColor == std::array<float, 4>{0.0F, 0.0F, 0.0F, 0.0F});

/// GL_LINEAR_MIPMAP_LINEAR and GL_NEAREST (DefaultMaterialBinder.java:120-121).
constexpr GLint kMinifyingFilter  = GL_LINEAR_MIPMAP_LINEAR;
constexpr GLint kMagnifyingFilter = GL_NEAREST;

/// A bool as GLSL's bool uniform takes it (glUniform1i).
[[nodiscard]] int flag(bool value) noexcept
{
    return value ? 1 : 0;
}

/// Appearance3D.RenderStyle.getShaderValue().
[[nodiscard]] int renderStyleShaderValue(Material3D::RenderStyle style) noexcept
{
    return style == Material3D::RenderStyle::TEXTURED ? 1 : 0;
}

}  // namespace

MaterialBinder::MaterialBinder(const ShaderProgram& program, const MainShaderUniforms& uniforms,
                               TextureBinder& textures, DecalTextureCache& decalTextures) noexcept
  : m_program(&program),
    m_uniforms(&uniforms),
    m_textures(&textures),
    m_decalTextures(&decalTextures)
{
}

const TextureObject* MaterialBinder::bind(const MaterialBinding& binding,
                                          const Matrix4f&        modelMatrix)
{
    // The normal matrix is derived here rather than in the shaders: it is constant for the draw.
    Matrix3f normalMatrix;
    modelMatrix.normal(normalMatrix);
    m_program->setUniformMatrix4f(m_uniforms->model, modelMatrix.data());
    m_program->setUniformMatrix3f(m_uniforms->normalMatrix, normalMatrix.data());
    m_program->setUniformInt(m_uniforms->isUnlit, flag(binding.unlit));
    m_program->setUniformInt(m_uniforms->xrayMode, flag(binding.xrayMode));

    m_program->setUniformVector3f(m_uniforms->objectColor, binding.objectColor.x,
                                  binding.objectColor.y, binding.objectColor.z);
    m_program->setUniformVector3f(m_uniforms->materialSpecular, binding.materialSpecular.x,
                                  binding.materialSpecular.y, binding.materialSpecular.z);
    m_program->setUniformInt(m_uniforms->renderStyle, renderStyleShaderValue(binding.renderStyle));
    m_program->setUniformFloat(m_uniforms->shine, binding.shine);
    m_program->setUniformFloat(m_uniforms->roughnessScale, binding.roughnessScale);
    m_program->setUniformFloat(m_uniforms->roughnessStrength, binding.roughnessStrength);
    m_program->setUniformInt(m_uniforms->textureOpacityAffectsAlpha,
                             flag(binding.textureOpacityAffectsAlpha));
    m_program->setUniformInt(m_uniforms->hideInnerSurfaces, flag(binding.hideInnerSurfaces));
    m_program->setUniformFloat(m_uniforms->opacity, binding.opacity);
    m_program->setUniformMatrix4f(m_uniforms->textureTransformMatrix,
                                  binding.textureTransform.data());

    return bindTexture(binding);
}

const TextureObject* MaterialBinder::bindTexture(const MaterialBinding& binding)
{
    if (!binding.texture.has_value())
    {
        m_program->setUniformInt(m_uniforms->hasTexture, 0);
        return nullptr;
    }
    // Before any bind: the cache may upload the texture now (it gives the active unit's binding
    // back), so that what the binder knows stays true.
    const TextureObject* texture = m_decalTextures->textureFor(binding.texture->source);
    if (texture == nullptr || texture->id() == 0)
    {
        m_program->setUniformInt(m_uniforms->hasTexture, 0);
        return nullptr;
    }
    const GLuint id = texture->id();
    m_textures->bindTexture(TextureStateManager::kMaterialTextureUnit, GL_TEXTURE_2D, id);
    const GLint wrap = textureWrapMode(binding.texture->wrap);
    m_textures->setTextureParams(GL_TEXTURE_2D, id, wrap, wrap, kMinifyingFilter,
                                 kMagnifyingFilter);
    m_program->setUniformInt(m_uniforms->textureSampler, TextureStateManager::kMaterialTextureUnit);
    m_program->setUniformInt(m_uniforms->hasTexture, 1);
    return texture;
}

GLint MaterialBinder::textureWrapMode(TextureWrap wrap) noexcept
{
    switch (wrap)
    {
        case TextureWrap::REPEAT:
            return GL_REPEAT;
        case TextureWrap::MIRRORED_REPEAT:
            return GL_MIRRORED_REPEAT;
        case TextureWrap::CLAMP_TO_EDGE:
            return GL_CLAMP_TO_EDGE;
        case TextureWrap::CLAMP_TO_BORDER:
            return GL_CLAMP_TO_BORDER;
    }
    return GL_CLAMP_TO_EDGE;
}

}  // namespace QtRocket::Gui
