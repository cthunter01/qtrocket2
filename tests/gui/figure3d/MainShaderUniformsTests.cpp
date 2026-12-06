#include "QtRocket/gui/figure3d/MainShaderUniforms.h"

#include <cstddef>
#include <format>
#include <map>
#include <string>
#include <string_view>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/util/Error.h"

// The main program's uniforms over an injected lookup (as GLShaderTest mocks the program): every
// one required, in OpenRocket's order. The real program's: ShaderProgramOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using MainShaderUniformsTest = Test::GuiTest;

/// Every uniform of the main program, each at a location of its own: the names of
/// MainShaderUniforms::kUniformNames at 0, 1, ..., then lights[i].member, but @p missing.
[[nodiscard]] std::map<std::string, GLint> everyUniformBut(std::string_view missing)
{
    std::map<std::string, GLint> locations;
    GLint                        next = 0;
    for (const std::string_view name : MainShaderUniforms::kUniformNames)
    {
        locations.emplace(name, next++);
    }
    for (int light = 0; light < MainShaderUniforms::kLightCount; ++light)
    {
        for (const std::string_view member : MainShaderUniforms::kLightMemberNames)
        {
            locations.emplace(std::format("lights[{}].{}", light, member), next++);
        }
    }
    locations.erase(std::string(missing));
    return locations;
}

/// A uniform lookup over @p locations: -1 for a name it lacks.
struct MapLookup
{
    const std::map<std::string, GLint>* locations;

    [[nodiscard]] GLint operator()(const std::string& name) const
    {
        const auto found = locations->find(name);
        return found != locations->end() ? found->second : -1;
    }
};

/// The error of resolving every uniform but @p missing.
[[nodiscard]] std::string errorWithout(std::string_view missing)
{
    const std::map<std::string, GLint> locations = everyUniformBut(missing);
    const Result<MainShaderUniforms>   uniforms =
        MainShaderUniforms::resolve(MapLookup{.locations = &locations}, "(v, f)");
    return uniforms.has_value() ? std::string("resolved") : uniforms.error().message;
}

/// Expects each light's members of @p uniforms at the locations everyUniformBut() gives them:
/// lights[i].type, position, direction and color after the 32 uniforms, four to a light.
void expectLightLocations(const MainShaderUniforms& uniforms)
{
    constexpr GLint kFirst = 32;
    for (int light = 0; light < MainShaderUniforms::kLightCount; ++light)
    {
        const MainShaderUniforms::LightUniforms& found =
            uniforms.lights.at(static_cast<std::size_t>(light));
        const GLint first = kFirst + (light * 4);
        EXPECT_EQ(found.type, first) << "lights[" << light << "].type";
        EXPECT_EQ(found.position, first + 1) << "lights[" << light << "].position";
        EXPECT_EQ(found.direction, first + 2) << "lights[" << light << "].direction";
        EXPECT_EQ(found.color, first + 3) << "lights[" << light << "].color";
    }
}

TEST_F(MainShaderUniformsTest, ResolvesEveryUniformOfTheMainProgram)
{
    // Each name at its index of kUniformNames (MainShaderUniforms.java:45-76): every member is
    // checked, so that no two names and members are paired wrongly.
    const std::map<std::string, GLint> locations = everyUniformBut("");
    const Result<MainShaderUniforms>   uniforms =
        MainShaderUniforms::resolve(MapLookup{.locations = &locations}, "(v, f)");
    ASSERT_TRUE(uniforms.has_value()) << uniforms.error().message;
    EXPECT_EQ(uniforms->projection, 0);
    EXPECT_EQ(uniforms->view, 1);
    EXPECT_EQ(uniforms->model, 2);
    EXPECT_EQ(uniforms->normalMatrix, 3);
    EXPECT_EQ(uniforms->viewPos, 4);
    EXPECT_EQ(uniforms->lightSpaceMatrix, 5);
    EXPECT_EQ(uniforms->numLights, 6);
    EXPECT_EQ(uniforms->fogEnabled, 7);
    EXPECT_EQ(uniforms->fogColor, 8);
    EXPECT_EQ(uniforms->fogDensity, 9);
    EXPECT_EQ(uniforms->isUnlit, 10);
    EXPECT_EQ(uniforms->ambientLightFactor, 11);
    EXPECT_EQ(uniforms->objectColor, 12);
    EXPECT_EQ(uniforms->materialSpecular, 13);
    EXPECT_EQ(uniforms->renderStyle, 14);
    EXPECT_EQ(uniforms->shine, 15);
    EXPECT_EQ(uniforms->roughnessScale, 16);
    EXPECT_EQ(uniforms->roughnessStrength, 17);
    EXPECT_EQ(uniforms->opacity, 18);
    EXPECT_EQ(uniforms->textureOpacityAffectsAlpha, 19);
    EXPECT_EQ(uniforms->shadowMap, 20);
    EXPECT_EQ(uniforms->shadowsEnabled, 21);
    EXPECT_EQ(uniforms->shadowLightIndex, 22);
    EXPECT_EQ(uniforms->shadowStrength, 23);
    EXPECT_EQ(uniforms->textureTransformMatrix, 24);
    EXPECT_EQ(uniforms->textureSampler, 25);
    EXPECT_EQ(uniforms->hasTexture, 26);
    EXPECT_EQ(uniforms->forceWhite, 27);
    EXPECT_EQ(uniforms->enableRoughnessBump, 28);
    EXPECT_EQ(uniforms->hideInnerSurfaces, 29);
    EXPECT_EQ(uniforms->xrayMode, 30);
    EXPECT_EQ(uniforms->transparencyOutputMode, 31);
    expectLightLocations(*uniforms);
}

TEST_F(MainShaderUniformsTest, AMissingUniformIsAnErrorNamingIt)
{
    EXPECT_EQ(errorWithout("hideInnerSurfaces"),
              "Required uniform 'hideInnerSurfaces' not found in shader program (v, f)");
    EXPECT_EQ(errorWithout("lights[9].color"),
              "Required uniform 'lights[9].color' not found in shader program (v, f)");
}

TEST_F(MainShaderUniformsTest, HasOpenRocketsThirtyTwoUniformsAndTenLights)
{
    // MainShaderUniforms.java: 32 uniforms and lights[RenderingConstants.MAX_LIGHTS].
    EXPECT_EQ(MainShaderUniforms::kUniformNames.size(), std::size_t{32});
    EXPECT_EQ(MainShaderUniforms::kLightCount, 10);
    EXPECT_EQ(MainShaderUniforms{}.lights.size(), std::size_t{10});
    EXPECT_EQ(MainShaderUniforms{}.model, -1);
}

}  // namespace

}  // namespace QtRocket::Gui
