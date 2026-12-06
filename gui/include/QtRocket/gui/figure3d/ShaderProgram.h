#pragma once

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include <QByteArray>
#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// A linked OpenGL shader program of a vertex and a fragment shader (OpenRocket's GLShader,
/// GLShader.java). Its shaders are OpenRocket's GLSL, shipped verbatim (`#version 140`, with one
/// attribution comment before it) as Qt resources at ":/shaders/<OpenRocket's path below
/// shaders/>" (gui/resources/shaders/README.md); create() reads them and hands each to OpenGL
/// whole, as OpenRocket's glShaderSource() does (never through QOpenGLShaderProgram, which adds
/// lines of its own).
///
/// GLSL 1.40 has no layout locations, so the attributes and the fragment output are bound before
/// the link (GLShader.bindShaderLocations(), GLShader.java:126-138): every name OpenRocket binds,
/// to its location, whether the program has it or not (binding an absent name does nothing):
/// 0 aPos, position; 1 aNormal, aTexCoord, texCoords, aTrailCoord; 2 aColor, aColorAlpha, color;
/// 3 aSurfaceID, aAgeRatio, aAlpha; aTexCoords at 2 for the main vertex shader
/// (kMainVertexShader, whose mesh vertex has a normal at 1: GlMesh) and at 1 for every other (the
/// full-screen quad's); FragColor at output 0. The programs OpenRocket's design view makes are the
/// pairs of the constants below (each pass's Java: RealisticRenderer, FullscreenQuad,
/// AmbientOcclusionPass, FXAAPass, WeightedBlendedTransparency, CaretsPass and
/// CameraPointOfInterestPass, OutlinePass, ShadowPass).
///
/// Made with its context current and released with it current (GlFunctions): the destructor
/// deletes the program when its context is current, and leaves it to the context otherwise.
/// Neither copied nor moved. For the GUI thread only.
class ShaderProgram
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// The shaders of the design view's programs, as Qt resource paths (OpenRocket's class-path
    /// resource "/shaders/vertex.glsl" is ":/shaders/vertex.glsl").
    static constexpr std::string_view kMainVertexShader      = ":/shaders/vertex.glsl";
    static constexpr std::string_view kMainFragmentShader    = ":/shaders/fragment.glsl";
    static constexpr std::string_view kBillboardVertexShader = ":/shaders/billboard_vertex.glsl";
    static constexpr std::string_view kBillboardFragmentShader =
        ":/shaders/billboard_fragment.glsl";
    static constexpr std::string_view kShadowVertexShader   = ":/shaders/shadow_vertex.glsl";
    static constexpr std::string_view kShadowFragmentShader = ":/shaders/shadow_fragment.glsl";
    static constexpr std::string_view kScreenQuadVertexShader =
        ":/shaders/post/screen_quad_vertex.glsl";
    static constexpr std::string_view kScreenQuadFragmentShader =
        ":/shaders/post/screen_quad_fragment.glsl";
    static constexpr std::string_view kOutlineVertexShader = ":/shaders/post/outline_vertex.glsl";
    static constexpr std::string_view kOutlineFragmentShader =
        ":/shaders/post/outline_fragment.glsl";
    static constexpr std::string_view kTransparencyCompositeFragmentShader =
        ":/shaders/post/transparency_composite_fragment.glsl";
    static constexpr std::string_view kFxaaVertexShader   = ":/shaders/post/fxaa_vertex.glsl";
    static constexpr std::string_view kFxaaFragmentShader = ":/shaders/post/fxaa_fragment.glsl";
    static constexpr std::string_view kAmbientOcclusionFragmentShader =
        ":/shaders/post/ambient_occlusion_fragment.glsl";

    /// A shader's text and the name it is reported by (its resource path for create()).
    struct Source
    {
        std::string name;
        QByteArray  text;
    };

    /// Where a program has a uniform: its location, or -1 when the linked program has none
    /// (glGetUniformLocation()). uniformLookup() is the program's; requireUniform() and
    /// MainShaderUniforms take any, so that their rules are tested without OpenGL (GLShaderTest
    /// mocks the program for the same reason).
    using UniformLookup = std::function<GLint(const std::string& name)>;

    /// Compiles the shaders of the resources @p vertexPath and @p fragmentPath and links them
    /// (GLShader's constructor): an error that names the resource that does not exist, or the
    /// stage, the shader and the program that do not compile or link, with the driver's log, or the
    /// OpenGL errors left. Nothing is left in OpenGL when it fails. @p gl's context is current.
    [[nodiscard]] static Result<std::unique_ptr<ShaderProgram>> create(
        const GlFunctions& gl, std::string_view vertexPath, std::string_view fragmentPath);
    /// As create(), with the shaders' text given: @p vertex and @p fragment.
    [[nodiscard]] static Result<std::unique_ptr<ShaderProgram>> createFromSources(
        const GlFunctions& gl, const Source& vertex, const Source& fragment);

    /// The text of the Qt resource @p path ("Shader resource not found: <path>" when there is
    /// none; GLShader.loadResource(), whose message names its class: "GLShader resource not found:
    /// <path>").
    [[nodiscard]] static Result<QByteArray> loadResource(std::string_view path);

    /// The location @p lookup gives the uniform @p name, which the program @p programDescription
    /// ("(<vertex>, <fragment>)", description()) must have: an error naming the uniform and the
    /// program when it has none (GLShader.requireUniformLocation()).
    [[nodiscard]] static Result<GLint> requireUniform(const UniformLookup& lookup,
                                                      const std::string&   name,
                                                      std::string_view     programDescription);

    /// The name of the shader stage @p type in messages ("vertex", "fragment", ...;
    /// GLShader.shaderTypeName()).
    [[nodiscard]] static std::string shaderTypeName(GLenum type);

    /// Only for create(): the linked program @p program of the shaders @p vertexName and
    /// @p fragmentName in @p gl's context.
    ShaderProgram(Token /*token*/, GlFunctions gl, GLuint program, std::string vertexName,
                  std::string fragmentName);
    ~ShaderProgram();

    ShaderProgram(const ShaderProgram&)            = delete;
    ShaderProgram& operator=(const ShaderProgram&) = delete;
    ShaderProgram(ShaderProgram&&)                 = delete;
    ShaderProgram& operator=(ShaderProgram&&)      = delete;

    /// Makes the program the current one (glUseProgram()).
    void use() const;
    /// Makes no program current (glUseProgram(0)).
    void unbind() const;

    /// The OpenGL name of the program, 0 once released.
    [[nodiscard]] GLuint programId() const noexcept { return m_program; }
    /// The shaders' names (their resource paths).
    [[nodiscard]] const std::string& vertexName() const noexcept { return m_vertexName; }
    [[nodiscard]] const std::string& fragmentName() const noexcept { return m_fragmentName; }
    /// "(<vertex>, <fragment>)", as OpenRocket's messages name a program.
    [[nodiscard]] std::string description() const;

    /// The location of the uniform @p name, or -1 when the linked program has none
    /// (GLShader.getUniformLocation()).
    [[nodiscard]] GLint uniformLocation(const std::string& name) const;
    /// The location of the uniform @p name, which the program must have
    /// (GLShader.requireUniformLocation(); requireUniform()).
    [[nodiscard]] Result<GLint> requireUniformLocation(const std::string& name) const;
    /// uniformLocation() as a lookup, for requireUniform() and MainShaderUniforms (the program
    /// must outlive it).
    [[nodiscard]] UniformLookup uniformLookup() const;

    /// Sets the uniform at @p location of the current program, unless the location is -1 (a
    /// uniform the program does not have; GLShader's setters). A matrix is given column by column
    /// (JOML's Matrix4f.get(float[]), QMatrix4x4::constData()). A sampler or a bool is an int:
    /// setUniformInt() (glUniform1f on one is a silent GL_INVALID_OPERATION).
    void setUniformMatrix4f(GLint location, std::span<const float, 16> columnMajor) const;
    void setUniformMatrix3f(GLint location, std::span<const float, 9> columnMajor) const;
    void setUniformVector4f(GLint location, float x, float y, float z, float w) const;
    void setUniformVector3f(GLint location, float x, float y, float z) const;
    void setUniformFloat(GLint location, float value) const;
    void setUniformInt(GLint location, int value) const;

    /// Deletes the program now (GLShader.cleanup()); its context must be current. Once only:
    /// programId() is 0 afterwards.
    void release();

private:
    GlFunctions m_gl;
    GLuint      m_program;
    std::string m_vertexName;
    std::string m_fragmentName;
};

}  // namespace QtRocket::Gui
