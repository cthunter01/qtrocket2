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

TEST_F(MainShaderUniformsTest, ResolvesEveryUniformOfTheMainProgram)
{
    const std::map<std::string, GLint> locations = everyUniformBut("");
    const Result<MainShaderUniforms>   uniforms =
        MainShaderUniforms::resolve(MapLookup{.locations = &locations}, "(v, f)");
    ASSERT_TRUE(uniforms.has_value()) << uniforms.error().message;
    EXPECT_EQ(uniforms->projection, 0);
    EXPECT_EQ(uniforms->fogEnabled, 7);
    EXPECT_EQ(uniforms->fogColor, 8);
    EXPECT_EQ(uniforms->shadowMap, 20);
    EXPECT_EQ(uniforms->textureSampler, 25);
    EXPECT_EQ(uniforms->transparencyOutputMode, 31);
    EXPECT_EQ(uniforms->lights[0].type, 32);
    EXPECT_EQ(uniforms->lights[0].color, 35);
    EXPECT_EQ(uniforms->lights[9].direction, 32 + (9 * 4) + 2);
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
