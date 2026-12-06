#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include <QByteArray>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure3d/LightType.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TransparencyOutputMode.h"
#include "QtRocket/util/Error.h"

// The contract between the shipped shaders' text and the C++ that drives them: the constants
// fragment.glsl mirrors (ShaderContractTest), and the inputs, outputs and uniforms the GL
// foundation binds (GlMesh's attribute locations, FullscreenQuad's, MainShaderUniforms). A text
// check, without OpenGL; the drivers' own check is ShaderProgramOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using ShaderContract = Test::GuiTest;

/// The text of the shipped shader @p path (a test failure and empty when it cannot be read).
[[nodiscard]] std::string shaderText(std::string_view path)
{
    const Result<QByteArray> text = ShaderProgram::loadResource(path);
    if (!text.has_value())
    {
        ADD_FAILURE() << text.error().message;
        return {};
    }
    return text->toStdString();
}

/// ShaderContractTest.assertDefines(): @p shader defines @p name as @p value, by #define or as a
/// const int.
void expectDefines(const std::string& shader, std::string_view name, int value)
{
    const bool defined = shader.contains(std::format("#define {} {}", name, value)) ||
                         shader.contains(std::format("const int {} = {};", name, value));
    EXPECT_TRUE(defined) << name << " should map to " << value << " in fragment.glsl";
}

/// The line @p line without its // comment and the blanks around it.
[[nodiscard]] std::string_view codeOf(std::string_view line)
{
    if (const std::size_t comment = line.find("//"); comment != std::string_view::npos)
    {
        line = line.substr(0, comment);
    }
    const std::size_t first = line.find_first_not_of(" \t\r");
    const std::size_t last  = line.find_last_not_of(" \t\r");
    return first == std::string_view::npos ? std::string_view()
                                           : line.substr(first, last - first + 1);
}

/// Whether @p shader has a line of code that starts with @p start and ends with " <name>;".
[[nodiscard]] bool declares(std::string_view shader, std::string_view start, std::string_view name)
{
    const std::string end = std::format(" {};", name);
    while (!shader.empty())
    {
        const std::size_t      lineEnd = shader.find('\n');
        const std::string_view code    = codeOf(shader.substr(0, lineEnd));
        if (code.starts_with(start) && code.ends_with(end))
        {
            return true;
        }
        shader =
            lineEnd == std::string_view::npos ? std::string_view() : shader.substr(lineEnd + 1);
    }
    return false;
}

/// Expects @p shader (named @p path) to declare the input @p declaration ("vec3 aPos").
void expectInput(const std::string& shader, std::string_view path, std::string_view declaration)
{
    EXPECT_TRUE(shader.contains(std::format("\nin {};", declaration)))
        << path << " lacks the input " << declaration;
}

/// Expects one of the main program's shaders to declare every uniform of MainShaderUniforms.
void expectMainUniforms(const std::string& vertex, const std::string& fragment)
{
    for (const std::string_view name : MainShaderUniforms::kUniformNames)
    {
        EXPECT_TRUE(declares(vertex, "uniform ", name) || declares(fragment, "uniform ", name))
            << "no uniform " << name << " in vertex.glsl or fragment.glsl";
    }
}

/// Expects fragment.glsl's struct Light to have every member of kLightMemberNames, and an array
/// of MAX_LIGHTS of them.
void expectLights(const std::string& fragment)
{
    const std::size_t structStart = fragment.find("struct Light {");
    ASSERT_NE(structStart, std::string::npos);
    const std::string lightStruct =
        fragment.substr(structStart, fragment.find("};", structStart) - structStart);
    for (const std::string_view member : MainShaderUniforms::kLightMemberNames)
    {
        EXPECT_TRUE(lightStruct.contains(std::format(" {};", member)))
            << "struct Light lacks " << member;
    }
    EXPECT_TRUE(declares(fragment, "uniform Light", "lights[MAX_LIGHTS]"));
}

/// TransparencyOutputMode's constants and their names in fragment.glsl (OUTPUT_<name>).
constexpr std::array<std::pair<TransparencyOutputMode, std::string_view>, 4> kOutputModes{{
    {TransparencyOutputMode::SCENE_COLOR, "SCENE_COLOR"},
    {TransparencyOutputMode::ACCUMULATION, "ACCUMULATION"},
    {TransparencyOutputMode::REVEALAGE, "REVEALAGE"},
    {TransparencyOutputMode::OPAQUE_TEXTURE_FRAGMENTS, "OPAQUE_TEXTURE_FRAGMENTS"},
}};

/// Expects fragment.glsl's OUTPUT_<mode> constants to be TransparencyOutputMode's values.
void expectOutputModes(const std::string& fragment)
{
    for (const auto& [mode, name] : kOutputModes)
    {
        expectDefines(fragment, std::format("OUTPUT_{}", name),
                      transparencyOutputModeShaderValue(mode));
    }
}

// Port of ShaderContractTest.mainShaderConstantsMatchJavaContracts
TEST_F(ShaderContract, MainShaderConstantsMatchJavaContracts)
{
    const std::string shader = shaderText(ShaderProgram::kMainFragmentShader);

    expectDefines(shader, "MAX_LIGHTS", MainShaderUniforms::kLightCount);
    // Light.LightType.DIRECTIONAL.getShaderValue() and POINT's (Light.java:13-15), as the core's
    // light model gives them.
    expectDefines(shader, "LIGHT_DIRECTIONAL", lightTypeShaderValue(LightType::DIRECTIONAL));
    expectDefines(shader, "LIGHT_POINT", lightTypeShaderValue(LightType::POINT));
    expectOutputModes(shader);
}

TEST_F(ShaderContract, TheMainProgramDeclaresEveryUniformOfMainShaderUniforms)
{
    const std::string vertex   = shaderText(ShaderProgram::kMainVertexShader);
    const std::string fragment = shaderText(ShaderProgram::kMainFragmentShader);
    expectMainUniforms(vertex, fragment);
    expectLights(fragment);
}

TEST_F(ShaderContract, TheMainVertexShaderTakesGlMeshsAttributes)
{
    // GlMesh's attributes 0 to 3 (ShaderProgram binds these names there for the main vertex
    // shader), the surface id an int, and fragment.glsl's output, bound to 0.
    static_assert(GlMesh::kPositionLocation == 0 && GlMesh::kNormalLocation == 1 &&
                  GlMesh::kTexCoordLocation == 2 && GlMesh::kSurfaceIdLocation == 3);
    const std::string vertex = shaderText(ShaderProgram::kMainVertexShader);
    expectInput(vertex, "vertex.glsl", "vec3 aPos");
    expectInput(vertex, "vertex.glsl", "vec3 aNormal");
    expectInput(vertex, "vertex.glsl", "vec2 aTexCoords");
    expectInput(vertex, "vertex.glsl", "int aSurfaceID");
    EXPECT_TRUE(declares(shaderText(ShaderProgram::kMainFragmentShader), "out vec4", "FragColor"));
}

TEST_F(ShaderContract, TheFullScreenVertexShadersTakeThePositionAndTheTextureCoordinates)
{
    // FullscreenQuad's attributes: the position at 0 (aPos), the texture coordinates at 1
    // (aTexCoords, which ShaderProgram binds at 1 for every vertex shader but the main one).
    for (const std::string_view path :
         {ShaderProgram::kScreenQuadVertexShader, ShaderProgram::kOutlineVertexShader,
          ShaderProgram::kFxaaVertexShader})
    {
        const std::string vertex = shaderText(path);
        expectInput(vertex, path, "vec2 aPos");
        expectInput(vertex, path, "vec2 aTexCoords");
    }
}

}  // namespace

}  // namespace QtRocket::Gui
