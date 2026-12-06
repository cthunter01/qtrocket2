#include "QtRocket/gui/figure3d/MainShaderUniforms.h"

#include <array>
#include <cstddef>
#include <expected>
#include <format>
#include <string>
#include <string_view>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The uniforms' members.
using UniformMembers =
    std::array<GLint MainShaderUniforms::*, MainShaderUniforms::kUniformNames.size()>;
/// A light's members.
using LightMembers = std::array<GLint MainShaderUniforms::LightUniforms::*,
                                MainShaderUniforms::kLightMemberNames.size()>;

/// The member of each name of MainShaderUniforms::kUniformNames, in the same order.
constexpr UniformMembers kUniformMembers{
    &MainShaderUniforms::projection,
    &MainShaderUniforms::view,
    &MainShaderUniforms::model,
    &MainShaderUniforms::normalMatrix,
    &MainShaderUniforms::viewPos,
    &MainShaderUniforms::lightSpaceMatrix,
    &MainShaderUniforms::numLights,
    &MainShaderUniforms::fogEnabled,
    &MainShaderUniforms::fogColor,
    &MainShaderUniforms::fogDensity,
    &MainShaderUniforms::isUnlit,
    &MainShaderUniforms::ambientLightFactor,
    &MainShaderUniforms::objectColor,
    &MainShaderUniforms::materialSpecular,
    &MainShaderUniforms::renderStyle,
    &MainShaderUniforms::shine,
    &MainShaderUniforms::roughnessScale,
    &MainShaderUniforms::roughnessStrength,
    &MainShaderUniforms::opacity,
    &MainShaderUniforms::textureOpacityAffectsAlpha,
    &MainShaderUniforms::shadowMap,
    &MainShaderUniforms::shadowsEnabled,
    &MainShaderUniforms::shadowLightIndex,
    &MainShaderUniforms::shadowStrength,
    &MainShaderUniforms::textureTransformMatrix,
    &MainShaderUniforms::textureSampler,
    &MainShaderUniforms::hasTexture,
    &MainShaderUniforms::forceWhite,
    &MainShaderUniforms::enableRoughnessBump,
    &MainShaderUniforms::hideInnerSurfaces,
    &MainShaderUniforms::xrayMode,
    &MainShaderUniforms::transparencyOutputMode,
};

/// The member of each name of MainShaderUniforms::kLightMemberNames, in the same order.
constexpr LightMembers kLightMembers{
    &MainShaderUniforms::LightUniforms::type,
    &MainShaderUniforms::LightUniforms::position,
    &MainShaderUniforms::LightUniforms::direction,
    &MainShaderUniforms::LightUniforms::color,
};

}  // namespace

Result<MainShaderUniforms> MainShaderUniforms::resolve(const ShaderProgram& program)
{
    return resolve(program.uniformLookup(), program.description());
}

Result<MainShaderUniforms> MainShaderUniforms::resolve(const ShaderProgram::UniformLookup& lookup,
                                                       std::string_view programDescription)
{
    MainShaderUniforms uniforms;
    for (std::size_t index = 0; index < kUniformNames.size(); ++index)
    {
        const Result<GLint> location = ShaderProgram::requireUniform(
            lookup, std::string(kUniformNames.at(index)), programDescription);
        if (!location.has_value())
        {
            return std::unexpected(location.error());
        }
        uniforms.*kUniformMembers.at(index) = *location;
    }
    for (std::size_t light = 0; light < uniforms.lights.size(); ++light)
    {
        for (std::size_t member = 0; member < kLightMemberNames.size(); ++member)
        {
            const Result<GLint> location = ShaderProgram::requireUniform(
                lookup, std::format("lights[{}].{}", light, kLightMemberNames.at(member)),
                programDescription);
            if (!location.has_value())
            {
                return std::unexpected(location.error());
            }
            uniforms.lights.at(light).*kLightMembers.at(member) = *location;
        }
    }
    return uniforms;
}

}  // namespace QtRocket::Gui
