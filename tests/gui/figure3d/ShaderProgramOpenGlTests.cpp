// The gl suite of ShaderProgram and MainShaderUniforms (gui.opengl): every program OpenRocket's
// design view makes compiles and links with this platform's driver and has the uniforms its pass
// requires (the smoke test of Milestone 6 run 1, and its experiment on macOS and Windows CI,
// U-M6-5: every failure names the pass, the program, the stage and the driver's log, so that the CI
// log alone says what Apple's or Mesa 11's compiler refused, G10); the attribute and output
// locations are bound before the link; a shader that does not compile or link is an error with the
// driver's log.

#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QByteArray>
#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using ShaderProgramOpenGl = OpenGlTest;

/// A program of the design view: the pass that makes it, its shaders and the uniforms the pass
/// requires (each pass' requireUniformLocation() calls).
struct DesignViewProgram
{
    std::string_view              pass;
    std::string_view              vertex;
    std::string_view              fragment;
    std::vector<std::string_view> uniforms;
};

/// Every program the design view makes, as OpenRocket's passes pair the shaders.
[[nodiscard]] std::vector<DesignViewProgram> designViewPrograms()
{
    return {
        {.pass     = "RealisticRenderer (the main program)",
         .vertex   = ShaderProgram::kMainVertexShader,
         .fragment = ShaderProgram::kMainFragmentShader,
         .uniforms = {}},
        {.pass     = "FullscreenQuad",
         .vertex   = ShaderProgram::kScreenQuadVertexShader,
         .fragment = ShaderProgram::kScreenQuadFragmentShader,
         .uniforms = {"screenTexture", "applyGammaCorrection"}},
        {.pass     = "WeightedBlendedTransparency",
         .vertex   = ShaderProgram::kScreenQuadVertexShader,
         .fragment = ShaderProgram::kTransparencyCompositeFragmentShader,
         .uniforms = {"accumulationTexture", "revealageTexture"}},
        {.pass     = "AmbientOcclusionPass",
         .vertex   = ShaderProgram::kScreenQuadVertexShader,
         .fragment = ShaderProgram::kAmbientOcclusionFragmentShader,
         .uniforms = {"projection", "inverseProjection", "screenSize", "radius", "strength", "bias",
                      "sampleCount", "screenTexture", "depthTexture"}},
        {.pass     = "FXAAPass",
         .vertex   = ShaderProgram::kFxaaVertexShader,
         .fragment = ShaderProgram::kFxaaFragmentShader,
         .uniforms = {"screenTexture", "rt_w", "rt_h"}},
        {.pass     = "CaretsPass and CameraPointOfInterestPass",
         .vertex   = ShaderProgram::kBillboardVertexShader,
         .fragment = ShaderProgram::kBillboardFragmentShader,
         .uniforms = {"projectionMatrix", "viewMatrix", "scaleWithView", "fixedScaleFactor",
                      "viewportHeight", "center", "color"}},
        {.pass     = "OutlinePass",
         .vertex   = ShaderProgram::kOutlineVertexShader,
         .fragment = ShaderProgram::kOutlineFragmentShader,
         .uniforms = {"selectionTexture", "outlineColor", "outlineWidth", "screenSize"}},
        {.pass     = "ShadowPass",
         .vertex   = ShaderProgram::kShadowVertexShader,
         .fragment = ShaderProgram::kShadowFragmentShader,
         .uniforms = {"lightSpaceMatrix", "model"}},
    };
}

/// The driver, for failure messages.
[[nodiscard]] std::string driverOf(const OpenGlContextInfo& info)
{
    return std::format("{} / {} / {} ({}.{}, profile mask {})", info.vendor, info.renderer,
                       info.version, info.majorVersion, info.minorVersion, info.profileMask);
}

/// Expects @p program to build in @p gl's context with every uniform its pass requires.
void expectProgramBuilds(const GlFunctions& gl, const DesignViewProgram& program,
                         const std::string& driver)
{
    const Result<std::unique_ptr<ShaderProgram>> built =
        ShaderProgram::create(gl, program.vertex, program.fragment);
    if (!built.has_value())
    {
        ADD_FAILURE() << program.pass << "'s program does not build with " << driver << ":\n"
                      << built.error().message;
        return;
    }
    for (const std::string_view uniform : program.uniforms)
    {
        if (const Result<GLint> location = (*built)->requireUniformLocation(std::string(uniform));
            !location.has_value())
        {
            ADD_FAILURE() << program.pass << " with " << driver << ": " << location.error().message;
        }
    }
}

/// The program of @p vertex and @p fragment (a test failure and null when it does not build).
[[nodiscard]] std::unique_ptr<ShaderProgram> built(const GlFunctions& gl, std::string_view vertex,
                                                   std::string_view fragment)
{
    Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::create(gl, vertex, fragment);
    if (!program.has_value())
    {
        ADD_FAILURE() << program.error().message;
        return nullptr;
    }
    return std::move(*program);
}

/// The error of building the shaders @p vertex and @p fragment, given as text.
[[nodiscard]] std::string buildError(const GlFunctions& gl, const char* vertex,
                                     const char* fragment)
{
    const Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::createFromSources(
        gl, ShaderProgram::Source{.name = "test_vertex.glsl", .text = QByteArray(vertex)},
        ShaderProgram::Source{.name = "test_fragment.glsl", .text = QByteArray(fragment)});
    return program.has_value() ? std::string("built") : program.error().message;
}

/// The text after the first line of @p message: the driver's log.
[[nodiscard]] std::string_view logOf(std::string_view message, std::string_view separator)
{
    const std::size_t at = message.find(separator);
    return at == std::string_view::npos ? std::string_view()
                                        : message.substr(at + separator.size());
}

constexpr const char* kVertex =
    "#version 140\n"
    "in vec2 aPos;\n"
    "void main() { gl_Position = vec4(aPos, 0.0, 1.0); }\n";
constexpr const char* kFragment =
    "#version 140\n"
    "out vec4 FragColor;\n"
    "void main() { FragColor = vec4(1.0); }\n";

TEST_F(ShaderProgramOpenGl, EveryProgramOfTheDesignViewBuildsWithItsUniforms)
{
    const GlFunctions gl     = currentGlFunctions();
    const std::string driver = driverOf(contextInfo());
    for (const DesignViewProgram& program : designViewPrograms())
    {
        expectProgramBuilds(gl, program, driver);
    }
    expectNoError("after every program of the design view was built and deleted");
}

TEST_F(ShaderProgramOpenGl, TheMainProgramHasEveryUniformOfMainShaderUniforms)
{
    const std::unique_ptr<ShaderProgram> program = built(
        currentGlFunctions(), ShaderProgram::kMainVertexShader, ShaderProgram::kMainFragmentShader);
    ASSERT_NE(program, nullptr);
    const Result<MainShaderUniforms> uniforms = MainShaderUniforms::resolve(*program);
    ASSERT_TRUE(uniforms.has_value())
        << uniforms.error().message << " with " << driverOf(contextInfo());
    EXPECT_GE(uniforms->transparencyOutputMode, 0);
    EXPECT_GE(uniforms->lights[MainShaderUniforms::kLightCount - 1].color, 0);
    expectNoError("after the main program's uniforms were resolved");
}

TEST_F(ShaderProgramOpenGl, BindsTheAttributesAndTheOutputBeforeTheLink)
{
    const GlFunctions                    gl = currentGlFunctions();
    const std::unique_ptr<ShaderProgram> main =
        built(gl, ShaderProgram::kMainVertexShader, ShaderProgram::kMainFragmentShader);
    const std::unique_ptr<ShaderProgram> quad =
        built(gl, ShaderProgram::kScreenQuadVertexShader, ShaderProgram::kScreenQuadFragmentShader);
    ASSERT_NE(main, nullptr);
    ASSERT_NE(quad, nullptr);
    // GlMesh's attributes for the main vertex shader, FullscreenQuad's for every other.
    EXPECT_EQ(gl->glGetAttribLocation(main->programId(), "aPos"), 0);
    EXPECT_EQ(gl->glGetAttribLocation(main->programId(), "aNormal"), 1);
    EXPECT_EQ(gl->glGetAttribLocation(main->programId(), "aTexCoords"), 2);
    EXPECT_EQ(gl->glGetAttribLocation(main->programId(), "aSurfaceID"), 3);
    EXPECT_EQ(gl->glGetFragDataLocation(main->programId(), "FragColor"), 0);
    EXPECT_EQ(gl->glGetAttribLocation(quad->programId(), "aPos"), 0);
    EXPECT_EQ(gl->glGetAttribLocation(quad->programId(), "aTexCoords"), 1);
    EXPECT_EQ(gl->glGetFragDataLocation(quad->programId(), "FragColor"), 0);
    expectNoError("after the locations were read");
}

/// A main vertex shader that declares its attributes in the reverse of GlMesh's order, each used,
/// so that a linker left to itself would place them otherwise (Mesa gives aSurfaceID 0, aTexCoords
/// 1, aNormal 2, aPos 3).
constexpr const char* kReversedMainVertex =
    "#version 140\n"
    "in int aSurfaceID;\n"
    "in vec2 aTexCoords;\n"
    "in vec3 aNormal;\n"
    "in vec3 aPos;\n"
    "void main() { gl_Position = vec4(aPos + aNormal, 1.0) + vec4(aTexCoords, float(aSurfaceID), "
    "0.0); }\n";
/// A vertex shader of the full-screen quad's two attributes, declared in the reverse order (Mesa
/// gives aTexCoords 0, aPos 1).
constexpr const char* kReversedQuadVertex =
    "#version 140\n"
    "in vec2 aTexCoords;\n"
    "in vec2 aPos;\n"
    "void main() { gl_Position = vec4(aPos + aTexCoords, 0.0, 1.0); }\n";
/// A fragment shader whose first output is not FragColor (Mesa gives FragColor 1).
constexpr const char* kTwoOutputsFragment =
    "#version 140\n"
    "out vec4 Other;\n"
    "out vec4 FragColor;\n"
    "void main() { Other = vec4(0.5); FragColor = vec4(1.0); }\n";

/// The program of @p vertex, named @p vertexName, and kTwoOutputsFragment (a test failure and null
/// when it does not build).
[[nodiscard]] std::unique_ptr<ShaderProgram> builtFromText(const GlFunctions& gl,
                                                           std::string_view   vertexName,
                                                           const char*        vertex)
{
    Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::createFromSources(
        gl, ShaderProgram::Source{.name = std::string(vertexName), .text = QByteArray(vertex)},
        ShaderProgram::Source{.name = "two_outputs_fragment.glsl",
                              .text = QByteArray(kTwoOutputsFragment)});
    if (!program.has_value())
    {
        ADD_FAILURE() << program.error().message;
        return nullptr;
    }
    return std::move(*program);
}

TEST_F(ShaderProgramOpenGl, TheBoundLocationsDoNotDependOnTheOrderOfTheDeclarations)
{
    // GLShader.bindShaderLocations() (GLShader.java:131-138): the shipped shaders declare their
    // attributes in the locations' order and have one output, where a linker gives the same
    // locations unbound; these do not, so only the binding before the link places them so.
    const GlFunctions                    gl = currentGlFunctions();
    const std::unique_ptr<ShaderProgram> main =
        builtFromText(gl, ShaderProgram::kMainVertexShader, kReversedMainVertex);
    const std::unique_ptr<ShaderProgram> quad =
        builtFromText(gl, "reversed_quad_vertex.glsl", kReversedQuadVertex);
    ASSERT_NE(main, nullptr);
    ASSERT_NE(quad, nullptr);
    // The main vertex shader's name: aTexCoords at 2, after the normal.
    EXPECT_EQ(gl->glGetAttribLocation(main->programId(), "aPos"), 0);
    EXPECT_EQ(gl->glGetAttribLocation(main->programId(), "aNormal"), 1);
    EXPECT_EQ(gl->glGetAttribLocation(main->programId(), "aTexCoords"), 2);
    EXPECT_EQ(gl->glGetAttribLocation(main->programId(), "aSurfaceID"), 3);
    EXPECT_EQ(gl->glGetFragDataLocation(main->programId(), "FragColor"), 0);
    // Any other name: aTexCoords at 1.
    EXPECT_EQ(gl->glGetAttribLocation(quad->programId(), "aPos"), 0);
    EXPECT_EQ(gl->glGetAttribLocation(quad->programId(), "aTexCoords"), 1);
    EXPECT_EQ(gl->glGetFragDataLocation(quad->programId(), "FragColor"), 0);
    expectNoError("after the locations of the reversed declarations were read");
}

TEST_F(ShaderProgramOpenGl, AShaderThatDoesNotCompileNamesItsStageAndTheProgramWithTheLog)
{
    const GlFunctions gl = currentGlFunctions();
    const std::string vertexError =
        buildError(gl, "#version 140\nvoid main() { gl_Position = undeclared; }\n", kFragment);
    EXPECT_TRUE(vertexError.starts_with(
        "Error compiling vertex shader 'test_vertex.glsl' of the shader program "
        "(test_vertex.glsl, test_fragment.glsl):\n"))
        << vertexError;
    EXPECT_FALSE(logOf(vertexError, ":\n").empty()) << vertexError;
    const std::string fragmentError = buildError(
        gl, kVertex, "#version 140\nout vec4 FragColor;\nvoid main() { FragColor = ; }\n");
    EXPECT_TRUE(fragmentError.starts_with("Error compiling fragment shader 'test_fragment.glsl'"))
        << fragmentError;
    EXPECT_FALSE(logOf(fragmentError, ":\n").empty()) << fragmentError;
    expectNoError("after the shaders failed to compile");
}

TEST_F(ShaderProgramOpenGl, AProgramThatDoesNotLinkNamesItWithTheLog)
{
    // The fragment shader has no main(): it compiles (main() may be in another shader object), and
    // the link fails. (A fragment input no vertex output writes is no link error for Mesa.)
    const std::string error =
        buildError(currentGlFunctions(), kVertex,
                   "#version 140\nout vec4 FragColor;\nvec4 colour() { return vec4(1.0); }\n");
    EXPECT_TRUE(
        error.starts_with("Error linking shader program (test_vertex.glsl, test_fragment.glsl): "))
        << error;
    expectNoError("after the program failed to link");
}

TEST_F(ShaderProgramOpenGl, SetsUniformsAndReleasesTheProgram)
{
    const GlFunctions                    gl = currentGlFunctions();
    const std::unique_ptr<ShaderProgram> program =
        built(gl, ShaderProgram::kMainVertexShader, ShaderProgram::kMainFragmentShader);
    ASSERT_NE(program, nullptr);
    program->use();
    constexpr std::array<float, 16> kIdentity4{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    constexpr std::array<float, 9>  kIdentity3{1, 0, 0, 0, 1, 0, 0, 0, 1};
    program->setUniformMatrix4f(program->uniformLocation("model"), kIdentity4);
    program->setUniformMatrix3f(program->uniformLocation("normalMatrix"), kIdentity3);
    program->setUniformVector3f(program->uniformLocation("objectColor"), 1.0F, 0.5F, 0.25F);
    program->setUniformFloat(program->uniformLocation("opacity"), 1.0F);
    program->setUniformInt(program->uniformLocation("hasTexture"), 0);
    // A uniform the program does not have is skipped (location -1).
    EXPECT_EQ(program->uniformLocation("noSuchUniform"), -1);
    program->setUniformVector4f(program->uniformLocation("noSuchUniform"), 0, 0, 0, 0);
    program->unbind();
    expectNoError("after the uniforms were set");

    const GLuint name = program->programId();
    program->release();
    EXPECT_EQ(program->programId(), 0U);
    EXPECT_EQ(gl->glIsProgram(name), GL_FALSE);
    expectNoError("after the program was released");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
