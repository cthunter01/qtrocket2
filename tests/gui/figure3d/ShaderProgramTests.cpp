#include "QtRocket/gui/figure3d/ShaderProgram.h"

#include <array>
#include <string>
#include <string_view>

#include <QByteArray>
#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/util/Error.h"

// What a shader program does without OpenGL: its required uniforms over an injected lookup
// (GLShaderTest mocks the program's getUniformLocation() for the same), the shaders' resources and
// the stages' names. Compiling and linking every shipped program: ShaderProgramOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using ShaderProgramTest = Test::GuiTest;

/// A program's uniform lookup that knows one uniform, "projection", at @p location.
struct ProjectionAt
{
    GLint location;

    [[nodiscard]] GLint operator()(const std::string& name) const
    {
        return name == "projection" ? location : -1;
    }
};

/// Every shader file the design view's programs read.
constexpr std::array<std::string_view, 14> kShippedShaders{
    ShaderProgram::kMainVertexShader,
    ShaderProgram::kMainFragmentShader,
    ShaderProgram::kBillboardVertexShader,
    ShaderProgram::kBillboardFragmentShader,
    ShaderProgram::kShadowVertexShader,
    ShaderProgram::kShadowFragmentShader,
    ShaderProgram::kScreenQuadVertexShader,
    ShaderProgram::kScreenQuadFragmentShader,
    ShaderProgram::kOutlineVertexShader,
    ShaderProgram::kOutlineFragmentShader,
    ShaderProgram::kTransparencyCompositeFragmentShader,
    ShaderProgram::kFxaaVertexShader,
    ShaderProgram::kFxaaFragmentShader,
    ShaderProgram::kAmbientOcclusionFragmentShader,
};

/// Expects the resource @p path to load, starting with the attribution comment and #version 140.
void expectShaderResource(std::string_view path)
{
    const Result<QByteArray> text = ShaderProgram::loadResource(path);
    ASSERT_TRUE(text.has_value()) << text.error().message;
    EXPECT_TRUE(text->startsWith("// From OpenRocket")) << path;
    EXPECT_TRUE(text->contains("\n#version 140\n")) << path;
}

// Port of GLShaderTest.returnsRequiredUniformLocation
TEST_F(ShaderProgramTest, ReturnsRequiredUniformLocation)
{
    const Result<GLint> location =
        ShaderProgram::requireUniform(ProjectionAt{.location = 7}, "projection",
                                      "(:/shaders/vertex.glsl, :/shaders/fragment.glsl)");

    ASSERT_TRUE(location.has_value()) << location.error().message;
    EXPECT_EQ(*location, 7);
}

// Port of GLShaderTest.rejectsMissingRequiredUniform
TEST_F(ShaderProgramTest, RejectsMissingRequiredUniform)
{
    const Result<GLint> location =
        ShaderProgram::requireUniform(ProjectionAt{.location = -1}, "projection",
                                      "(:/shaders/vertex.glsl, :/shaders/fragment.glsl)");

    ASSERT_FALSE(location.has_value());
    EXPECT_TRUE(location.error().message.contains("projection"));
    // GLShader's message, which names the program too.
    EXPECT_EQ(location.error().message,
              "Required uniform 'projection' not found in shader program (:/shaders/vertex.glsl, "
              ":/shaders/fragment.glsl)");
}

TEST_F(ShaderProgramTest, LoadsEveryShippedShader)
{
    for (const std::string_view path : kShippedShaders)
    {
        expectShaderResource(path);
    }
}

TEST_F(ShaderProgramTest, AMissingShaderIsAnErrorNamingIt)
{
    const Result<QByteArray> text = ShaderProgram::loadResource(":/shaders/missing.glsl");
    ASSERT_FALSE(text.has_value());
    EXPECT_EQ(text.error().code, ErrorCode::NOT_FOUND);
    EXPECT_EQ(text.error().message, "Shader resource not found: :/shaders/missing.glsl");
}

TEST_F(ShaderProgramTest, NamesTheShaderStages)
{
    EXPECT_EQ(ShaderProgram::shaderTypeName(GL_VERTEX_SHADER), "vertex");
    EXPECT_EQ(ShaderProgram::shaderTypeName(GL_FRAGMENT_SHADER), "fragment");
    EXPECT_EQ(ShaderProgram::shaderTypeName(GL_GEOMETRY_SHADER), "geometry");
    EXPECT_EQ(ShaderProgram::shaderTypeName(0x8E88), "tessellation control");
    EXPECT_EQ(ShaderProgram::shaderTypeName(0x8E87), "tessellation evaluation");
    EXPECT_EQ(ShaderProgram::shaderTypeName(0x91B9), "compute");
    EXPECT_EQ(ShaderProgram::shaderTypeName(0x1234), "unknown(0x1234)");
}

}  // namespace

}  // namespace QtRocket::Gui
