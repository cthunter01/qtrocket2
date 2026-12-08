// The gl suite of MaterialBinder (gui.opengl): a binding's uniforms set as DefaultMaterialBinder
// .bind() sets them, and its texture bound on unit 0 through the decal texture cache with the wrap
// of each edge mode (OpenRocket bug 115: the core's TextureWrap) and the filters set at each bind;
// no texture for an image that does not load; a default's texture uploaded at its bind without
// disturbing the shadow map's unit. Uniforms, bindings and texture parameters are read back; never
// a pixel (U-M6-4).

#include <format>
#include <memory>
#include <string>
#include <vector>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/Matrix3f.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/TextureWrap.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/MaterialBinder.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureObject.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "TextureTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

using MaterialBinderOpenGl = OpenGlTest;

/// The design's image the textured bindings name.
constexpr const char* kDecalName = "decals/a.png";

/// A source of the design's image @p name.
[[nodiscard]] TextureSource designSource(const char* name)
{
    return TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE, .name = name};
}

/// The main program, the texture manager, a lookup of a design with the 4 x 4 image kDecalName,
/// the renderer's decal texture cache and the binder, made in the current context (the order of
/// the renderer's members: the manager outlives the cache's textures); the main program current.
class BinderScene
{
public:
    BinderScene(const GlFunctions& gl, int maxTextureSize)
      : m_main(makeMainProgram(gl)),
        m_textures(gl),
        m_lookup(maxTextureSize, designWith(designImage(kDecalName, solidPng(4, 4)))),
        m_decalTextures(m_lookup, DecalTextureCache::openGlTextures(gl, &m_textures))
    {
        if (m_main.program != nullptr)
        {
            m_binder = std::make_unique<MaterialBinder>(*m_main.program, m_main.uniforms,
                                                        m_textures, m_decalTextures);
            m_main.program->use();
        }
    }

    [[nodiscard]] bool                      isReady() const noexcept { return m_binder != nullptr; }
    [[nodiscard]] const ShaderProgram&      program() const noexcept { return *m_main.program; }
    [[nodiscard]] const MainShaderUniforms& uniforms() const noexcept { return m_main.uniforms; }
    [[nodiscard]] TextureStateManager&      textures() noexcept { return m_textures; }
    [[nodiscard]] DecalTextureCache&        decalTextures() noexcept { return m_decalTextures; }
    [[nodiscard]] MaterialBinder&           binder() noexcept { return *m_binder; }

private:
    MainProgram                     m_main;
    TextureStateManager             m_textures;
    DecalTextureLookup              m_lookup;
    DecalTextureCache               m_decalTextures;
    std::unique_ptr<MaterialBinder> m_binder;
};

/// A binding of a value of its own in every field, without a texture.
[[nodiscard]] MaterialBinding solidBinding()
{
    MaterialBinding binding;
    binding.unlit                      = true;
    binding.xrayMode                   = true;
    binding.objectColor                = Vector3f(0.1F, 0.2F, 0.3F);
    binding.materialSpecular           = Vector3f(0.4F, 0.5F, 0.6F);
    binding.renderStyle                = Material3D::RenderStyle::SOLID;
    binding.shine                      = 0.7F;
    binding.roughnessScale             = 8.0F;
    binding.roughnessStrength          = 0.9F;
    binding.textureOpacityAffectsAlpha = true;
    binding.hideInnerSurfaces          = true;
    binding.opacity                    = 0.25F;
    binding.textureTransform.translation(0.1F, 0.2F, 0.0F).scale(2.0F, 3.0F, 1.0F);
    return binding;
}

/// A TEXTURED binding of @p source with @p wrap.
[[nodiscard]] MaterialBinding texturedBinding(const TextureSource& source, TextureWrap wrap)
{
    MaterialBinding binding;
    binding.renderStyle = Material3D::RenderStyle::TEXTURED;
    binding.texture     = MaterialBinding::Texture{.source = source, .wrap = wrap};
    return binding;
}

/// A model matrix that is not orthonormal (its normal matrix is not its upper 3x3).
[[nodiscard]] Matrix4f modelMatrix()
{
    Matrix4f model;
    model.translate(1.0F, 2.0F, 3.0F).rotateY(0.5F).scale(1.0F, 2.0F, 0.5F);
    return model;
}

/// What a bind left of a texture: its binding on unit 0, its wrap in S and T, its filters, the
/// sampler and hasTexture.
struct BoundTexture
{
    GLuint unitZero;
    GLint  wrapS;
    GLint  wrapT;
    GLint  minFilter;
    GLint  magFilter;
    GLint  sampler;
    GLint  hasTexture;

    [[nodiscard]] friend bool operator==(const BoundTexture&, const BoundTexture&) = default;
};

/// @p texture's values as BoundTexture names them.
[[nodiscard]] std::string describe(const BoundTexture& texture)
{
    return std::format(
        "unit 0 {}, wrap 0x{:04X}/0x{:04X}, filters 0x{:04X}/0x{:04X}, sampler {}, "
        "hasTexture {}",
        texture.unitZero, texture.wrapS, texture.wrapT, texture.minFilter, texture.magFilter,
        texture.sampler, texture.hasTexture);
}

/// Binds the kDecalName texture with @p wrap and checks what DefaultMaterialBinder.java:113-123
/// leaves: the texture on unit 0, the wrap @p expectedWrap in S and T, the minifying filter
/// GL_LINEAR_MIPMAP_LINEAR and the magnifying filter GL_NEAREST, the sampler on unit 0 and
/// hasTexture 1; a "Sticker"'s border transparent (OpenGL's default, which nothing changes).
[[nodiscard]] ::testing::AssertionResult boundWithWrap(BinderScene& scene, const GlFunctions& gl,
                                                       TextureWrap wrap, GLint expectedWrap)
{
    const TextureObject* texture =
        scene.binder().bind(texturedBinding(designSource(kDecalName), wrap), Matrix4f{});
    if (texture == nullptr)
    {
        return ::testing::AssertionFailure() << textureWrapName(wrap) << ": no texture bound";
    }
    const GLuint       id = texture->id();
    const BoundTexture actual{
        .unitZero   = textureBoundToUnit(gl, TextureStateManager::kMaterialTextureUnit),
        .wrapS      = textureParameter(gl, id, GL_TEXTURE_WRAP_S),
        .wrapT      = textureParameter(gl, id, GL_TEXTURE_WRAP_T),
        .minFilter  = textureParameter(gl, id, GL_TEXTURE_MIN_FILTER),
        .magFilter  = textureParameter(gl, id, GL_TEXTURE_MAG_FILTER),
        .sampler    = uniformInt(gl, scene.program(), scene.uniforms().textureSampler),
        .hasTexture = uniformInt(gl, scene.program(), scene.uniforms().hasTexture)};
    const BoundTexture expected{.unitZero   = id,
                                .wrapS      = expectedWrap,
                                .wrapT      = expectedWrap,
                                .minFilter  = GL_LINEAR_MIPMAP_LINEAR,
                                .magFilter  = GL_NEAREST,
                                .sampler    = 0,
                                .hasTexture = 1};
    if (actual != expected)
    {
        return ::testing::AssertionFailure() << textureWrapName(wrap) << ": " << describe(actual)
                                             << ", expected " << describe(expected);
    }
    if (wrap == TextureWrap::CLAMP_TO_BORDER &&
        textureBorderColor(gl, id) != std::vector<float>{0.0F, 0.0F, 0.0F, 0.0F})
    {
        return ::testing::AssertionFailure() << "the sticker's border is not transparent";
    }
    return ::testing::AssertionSuccess();
}

TEST_F(MaterialBinderOpenGl, SetsEveryUniformOfABindingWithoutATexture)
{
    const GlFunctions gl = currentGlFunctions();
    BinderScene       scene(gl, integerState(GL_MAX_TEXTURE_SIZE));
    ASSERT_TRUE(scene.isReady());
    const MaterialBinding binding = solidBinding();
    const Matrix4f        model   = modelMatrix();

    EXPECT_EQ(scene.binder().bind(binding, model), nullptr);
    expectNoError("after the binding was set");

    const ShaderProgram&      program  = scene.program();
    const MainShaderUniforms& uniforms = scene.uniforms();
    Matrix3f                  normal;
    model.normal(normal);
    EXPECT_EQ(uniformFloats(gl, program, uniforms.model, 16), floatsOf(model));
    EXPECT_EQ(uniformFloats(gl, program, uniforms.normalMatrix, 9), floatsOf(normal));
    EXPECT_EQ(uniformInt(gl, program, uniforms.isUnlit), 1);
    EXPECT_EQ(uniformInt(gl, program, uniforms.xrayMode), 1);
    EXPECT_EQ(uniformFloats(gl, program, uniforms.objectColor, 3), floatsOf(binding.objectColor));
    EXPECT_EQ(uniformFloats(gl, program, uniforms.materialSpecular, 3),
              floatsOf(binding.materialSpecular));
    EXPECT_EQ(uniformInt(gl, program, uniforms.renderStyle), 0);
    EXPECT_EQ(uniformFloat(gl, program, uniforms.shine), 0.7F);
    EXPECT_EQ(uniformFloat(gl, program, uniforms.roughnessScale), 8.0F);
    EXPECT_EQ(uniformFloat(gl, program, uniforms.roughnessStrength), 0.9F);
    EXPECT_EQ(uniformInt(gl, program, uniforms.textureOpacityAffectsAlpha), 1);
    EXPECT_EQ(uniformInt(gl, program, uniforms.hideInnerSurfaces), 1);
    EXPECT_EQ(uniformFloat(gl, program, uniforms.opacity), 0.25F);
    EXPECT_EQ(uniformFloats(gl, program, uniforms.textureTransformMatrix, 16),
              floatsOf(binding.textureTransform));
    EXPECT_EQ(uniformInt(gl, program, uniforms.hasTexture), 0);
    expectNoError("after the uniforms were read");
}

TEST_F(MaterialBinderOpenGl, BindsTheTextureWithEachWrapModeAndItsFiltersAtEachBind)
{
    const GlFunctions gl = currentGlFunctions();
    BinderScene       scene(gl, integerState(GL_MAX_TEXTURE_SIZE));
    ASSERT_TRUE(scene.isReady());
    // One texture serves every edge mode of its image: each bind sets its own wrap.
    EXPECT_TRUE(boundWithWrap(scene, gl, TextureWrap::CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE));
    EXPECT_TRUE(boundWithWrap(scene, gl, TextureWrap::REPEAT, GL_REPEAT));
    EXPECT_TRUE(boundWithWrap(scene, gl, TextureWrap::MIRRORED_REPEAT, GL_MIRRORED_REPEAT));
    EXPECT_TRUE(boundWithWrap(scene, gl, TextureWrap::CLAMP_TO_BORDER, GL_CLAMP_TO_BORDER));
    EXPECT_TRUE(boundWithWrap(scene, gl, TextureWrap::REPEAT, GL_REPEAT));
    EXPECT_EQ(scene.decalTextures().size(), 1U);
    expectNoError("after the binds");
    scene.decalTextures().release();
}

TEST_F(MaterialBinderOpenGl, BindsNoTextureForAnImageThatDoesNotLoad)
{
    const GlFunctions gl = currentGlFunctions();
    BinderScene       scene(gl, integerState(GL_MAX_TEXTURE_SIZE));
    ASSERT_TRUE(scene.isReady());
    // The design lacks the image: the paint is drawn (hasTexture 0).
    EXPECT_EQ(
        scene.binder().bind(
            texturedBinding(designSource("decals/missing.png"), TextureWrap::REPEAT), Matrix4f{}),
        nullptr);
    EXPECT_EQ(uniformInt(gl, scene.program(), scene.uniforms().hasTexture), 0);
    // A binding with a texture, then one without: hasTexture follows.
    ASSERT_NE(scene.binder().bind(texturedBinding(designSource(kDecalName), TextureWrap::REPEAT),
                                  Matrix4f{}),
              nullptr);
    EXPECT_EQ(scene.binder().bind(solidBinding(), Matrix4f{}), nullptr);
    EXPECT_EQ(uniformInt(gl, scene.program(), scene.uniforms().hasTexture), 0);
    expectNoError("after the binds");
    scene.decalTextures().release();
}

TEST_F(MaterialBinderOpenGl, ADefaultsTextureUploadedAtItsBindLeavesTheShadowMapsUnitAlone)
{
    const GlFunctions gl = currentGlFunctions();
    BinderScene       scene(gl, integerState(GL_MAX_TEXTURE_SIZE));
    ASSERT_TRUE(scene.isReady());
    // The frame's lighting bound the shadow map on unit 2 (the active unit now).
    GLuint shadowMap = 0;
    gl->glGenTextures(1, &shadowMap);
    gl->glBindTexture(GL_TEXTURE_2D, shadowMap);
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 4, 4, 0, GL_DEPTH_COMPONENT, GL_FLOAT,
                     nullptr);
    gl->glBindTexture(GL_TEXTURE_2D, 0);
    scene.textures().bindTexture(TextureStateManager::kShadowMapUnit, GL_TEXTURE_2D, shadowMap);

    // "3D Unfinished"'s fin default: balsa, uploaded at its first bind (Java's lazy default).
    const TextureObject* balsa =
        scene.binder().bind(texturedBinding(TextureSource{.kind = TextureSource::Kind::BUILT_IN,
                                                          .name = "/datafiles/textures/balsa.jpg"},
                                            TextureWrap::REPEAT),
                            Matrix4f{});
    ASSERT_NE(balsa, nullptr);
    EXPECT_EQ(textureBoundToUnit(gl, TextureStateManager::kShadowMapUnit), shadowMap);
    EXPECT_EQ(textureBoundToUnit(gl, TextureStateManager::kMaterialTextureUnit), balsa->id());
    EXPECT_EQ(integerState(GL_ACTIVE_TEXTURE), GL_TEXTURE0);
    EXPECT_EQ(textureParameter(gl, balsa->id(), GL_TEXTURE_WRAP_S), GL_REPEAT);
    expectNoError("after the default's texture was uploaded and bound");

    scene.decalTextures().release();
    scene.textures().evictTexture(shadowMap);
    gl->glDeleteTextures(1, &shadowMap);
}

}  // namespace

}  // namespace QtRocket::Gui::Test
