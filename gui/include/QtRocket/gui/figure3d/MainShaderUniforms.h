#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// The locations of the main program's uniforms (OpenRocket's MainShaderUniforms,
/// MainShaderUniforms.java): the program of ShaderProgram::kMainVertexShader and
/// kMainFragmentShader, which draws every scene object. Every one is required: a program that
/// lacks one (a driver that dropped it) fails resolve() with the uniform's name, as OpenRocket's
/// constructor throws (GLShader.requireUniformLocation()).
///
/// A value of locations; the main program must outlive its use.
struct MainShaderUniforms
{
    /// The lights the shader takes (OpenRocket's RenderingConstants.MAX_LIGHTS, fragment.glsl's
    /// MAX_LIGHTS): the core's constant.
    static constexpr int kLightCount = RenderingConstants::kMaxLights;

    /// The names of the uniforms, in the order OpenRocket resolves them (MainShaderUniforms.java:
    /// 45-76), each of a member below of the same name.
    static constexpr std::array<std::string_view, 32> kUniformNames{
        "projection",
        "view",
        "model",
        "normalMatrix",
        "viewPos",
        "lightSpaceMatrix",
        "numLights",
        "fogEnabled",
        "fogColor",
        "fogDensity",
        "isUnlit",
        "ambientLightFactor",
        "objectColor",
        "materialSpecular",
        "renderStyle",
        "shine",
        "roughnessScale",
        "roughnessStrength",
        "opacity",
        "textureOpacityAffectsAlpha",
        "shadowMap",
        "shadowsEnabled",
        "shadowLightIndex",
        "shadowStrength",
        "textureTransformMatrix",
        "textureSampler",
        "hasTexture",
        "forceWhite",
        "enableRoughnessBump",
        "hideInnerSurfaces",
        "xrayMode",
        "transparencyOutputMode",
    };

    /// The members of a light of lights[] ("lights[<i>].<member>"), in OpenRocket's order.
    static constexpr std::array<std::string_view, 4> kLightMemberNames{"type", "position",
                                                                       "direction", "color"};

    /// The locations of one light's uniforms (MainShaderUniforms.LightUniforms).
    struct LightUniforms
    {
        GLint type      = -1;
        GLint position  = -1;
        GLint direction = -1;
        GLint color     = -1;
    };

    GLint                                  projection                 = -1;
    GLint                                  view                       = -1;
    GLint                                  model                      = -1;
    GLint                                  normalMatrix               = -1;
    GLint                                  viewPos                    = -1;
    GLint                                  lightSpaceMatrix           = -1;
    GLint                                  numLights                  = -1;
    GLint                                  fogColor                   = -1;
    GLint                                  fogEnabled                 = -1;
    GLint                                  fogDensity                 = -1;
    GLint                                  isUnlit                    = -1;
    GLint                                  ambientLightFactor         = -1;
    GLint                                  objectColor                = -1;
    GLint                                  materialSpecular           = -1;
    GLint                                  renderStyle                = -1;
    GLint                                  shine                      = -1;
    GLint                                  roughnessScale             = -1;
    GLint                                  roughnessStrength          = -1;
    GLint                                  opacity                    = -1;
    GLint                                  textureOpacityAffectsAlpha = -1;
    GLint                                  shadowMap                  = -1;
    GLint                                  shadowsEnabled             = -1;
    GLint                                  shadowLightIndex           = -1;
    GLint                                  shadowStrength             = -1;
    GLint                                  textureTransformMatrix     = -1;
    GLint                                  textureSampler             = -1;
    GLint                                  hasTexture                 = -1;
    GLint                                  forceWhite                 = -1;
    GLint                                  enableRoughnessBump        = -1;
    GLint                                  hideInnerSurfaces          = -1;
    GLint                                  xrayMode                   = -1;
    GLint                                  transparencyOutputMode     = -1;
    std::array<LightUniforms, kLightCount> lights{};

    /// The locations in @p program, the linked main program: an error naming the first uniform it
    /// lacks.
    [[nodiscard]] static Result<MainShaderUniforms> resolve(const ShaderProgram& program);
    /// The locations @p lookup gives, for the program @p programDescription (its name in the
    /// error): an error naming the first uniform it lacks, in OpenRocket's order (kUniformNames,
    /// then each light's kLightMemberNames).
    [[nodiscard]] static Result<MainShaderUniforms> resolve(
        const ShaderProgram::UniformLookup& lookup, std::string_view programDescription);
};

}  // namespace QtRocket::Gui
