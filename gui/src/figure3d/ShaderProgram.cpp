#include "QtRocket/gui/figure3d/ShaderProgram.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The shader stages of OpenGL 4.0 and 4.3, which the headers of an older core profile (Apple's
/// OpenGL/gl3.h, 4.1) need not all define: GL_TESS_CONTROL_SHADER, GL_TESS_EVALUATION_SHADER and
/// GL_COMPUTE_SHADER.
constexpr GLenum kTessControlShader    = 0x8E88;
constexpr GLenum kTessEvaluationShader = 0x8E87;
constexpr GLenum kComputeShader        = 0x91B9;

/// The attribute names OpenRocket binds to each location, whether a program has them or not
/// (GLShader.bindShaderLocations(), GLShader.java:131-138).
constexpr std::array<std::string_view, 2> kLocation0Names{"aPos", "position"};
constexpr std::array<std::string_view, 4> kLocation1Names{"aNormal", "aTexCoord", "texCoords",
                                                          "aTrailCoord"};
constexpr std::array<std::string_view, 3> kLocation2Names{"aColor", "aColorAlpha", "color"};
constexpr std::array<std::string_view, 3> kLocation3Names{"aSurfaceID", "aAgeRatio", "aAlpha"};

/// Deletes its shader, if any, when it goes: the linked program keeps its own copy of the
/// compiled stages (GLShader's finally block).
class ShaderName
{
public:
    explicit ShaderName(const GlFunctions& gl) : m_gl(&gl) { }
    ~ShaderName()
    {
        if (m_shader != 0)
        {
            (*m_gl)->glDeleteShader(m_shader);
        }
    }
    ShaderName(const ShaderName&)            = delete;
    ShaderName& operator=(const ShaderName&) = delete;
    ShaderName(ShaderName&&)                 = delete;
    ShaderName& operator=(ShaderName&&)      = delete;

    void                 set(GLuint shader) noexcept { m_shader = shader; }
    [[nodiscard]] GLuint get() const noexcept { return m_shader; }

private:
    const GlFunctions* m_gl;
    GLuint             m_shader = 0;
};

/// The info log of the shader @p shader, whole.
[[nodiscard]] std::string shaderInfoLog(const GlFunctions& gl, GLuint shader)
{
    GLint length = 0;
    gl->glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
    if (length <= 0)
    {
        return {};
    }
    std::string log(static_cast<std::size_t>(length), '\0');
    GLsizei     written = 0;
    gl->glGetShaderInfoLog(shader, length, &written, log.data());
    log.resize(static_cast<std::size_t>(std::clamp(written, 0, length)));
    return log;
}

/// The info log of the program @p program, whole.
[[nodiscard]] std::string programInfoLog(const GlFunctions& gl, GLuint program)
{
    GLint length = 0;
    gl->glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
    if (length <= 0)
    {
        return {};
    }
    std::string log(static_cast<std::size_t>(length), '\0');
    GLsizei     written = 0;
    gl->glGetProgramInfoLog(program, length, &written, log.data());
    log.resize(static_cast<std::size_t>(std::clamp(written, 0, length)));
    return log;
}

/// Compiles @p source as a shader of the stage @p type of the program @p program
/// (GLShader.compileShader()): the shader, or an error naming the stage, the shader and the
/// program, with the driver's log.
[[nodiscard]] Result<GLuint> compileShader(const GlFunctions& gl, GLenum type,
                                           const ShaderProgram::Source& source,
                                           std::string_view             program)
{
    const std::string typeName = ShaderProgram::shaderTypeName(type);
    const GLuint      shader   = gl->glCreateShader(type);
    if (shader == 0)
    {
        return fail(ErrorCode::UNKNOWN,
                    std::format("Error creating {} shader for: {}", typeName, source.name));
    }
    const char* const text   = source.text.constData();
    const auto        length = static_cast<GLint>(source.text.size());
    gl->glShaderSource(shader, 1, &text, &length);
    gl->glCompileShader(shader);
    GLint compiled = 0;
    gl->glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled == 0)
    {
        const std::string log = shaderInfoLog(gl, shader);
        gl->glDeleteShader(shader);
        return fail(ErrorCode::UNKNOWN,
                    std::format("Error compiling {} shader '{}' of the shader program {}:\n{}",
                                typeName, source.name, program, log));
    }
    return shader;
}

/// Binds each of @p names to the attribute location @p location of @p program.
void bindAttributes(const GlFunctions& gl, GLuint program, GLuint location,
                    std::span<const std::string_view> names)
{
    for (const std::string_view name : names)
    {
        gl->glBindAttribLocation(program, location, std::string(name).c_str());
    }
}

/// GLShader.bindShaderLocations(): the attribute and output locations, before the link
/// (GLSL 1.40 has no layout locations).
void bindShaderLocations(const GlFunctions& gl, GLuint program, std::string_view vertexName)
{
    bindAttributes(gl, program, 0, kLocation0Names);
    bindAttributes(gl, program, 1, kLocation1Names);
    bindAttributes(gl, program, 2, kLocation2Names);
    bindAttributes(gl, program, 3, kLocation3Names);
    gl->glBindAttribLocation(program, vertexName == ShaderProgram::kMainVertexShader ? 2U : 1U,
                             "aTexCoords");
    gl->glBindFragDataLocation(program, 0, "FragColor");
}

/// Links @p vertexShader and @p fragmentShader (of the sources named @p vertexName and
/// @p fragmentName) into a program (GLShader.linkProgram()): the program, or an error naming it,
/// with the driver's log.
[[nodiscard]] Result<GLuint> linkProgram(const GlFunctions& gl, GLuint vertexShader,
                                         GLuint fragmentShader, std::string_view vertexName,
                                         std::string_view fragmentName, std::string_view program)
{
    const GLuint linked = gl->glCreateProgram();
    if (linked == 0)
    {
        return fail(ErrorCode::UNKNOWN, std::format("Failed to create shader program for: {}, {}",
                                                    vertexName, fragmentName));
    }
    gl->glAttachShader(linked, vertexShader);
    gl->glAttachShader(linked, fragmentShader);
    bindShaderLocations(gl, linked, vertexName);
    gl->glLinkProgram(linked);
    GLint status = 0;
    gl->glGetProgramiv(linked, GL_LINK_STATUS, &status);
    if (status == 0)
    {
        const std::string log = programInfoLog(gl, linked);
        gl->glDeleteProgram(linked);
        return fail(ErrorCode::UNKNOWN,
                    std::format("Error linking shader program {}: {}", program, log));
    }
    return linked;
}

}  // namespace

Result<std::unique_ptr<ShaderProgram>> ShaderProgram::create(const GlFunctions& gl,
                                                             std::string_view   vertexPath,
                                                             std::string_view   fragmentPath)
{
    Result<QByteArray> vertex = loadResource(vertexPath);
    if (!vertex.has_value())
    {
        return std::unexpected(std::move(vertex.error()));
    }
    Result<QByteArray> fragment = loadResource(fragmentPath);
    if (!fragment.has_value())
    {
        return std::unexpected(std::move(fragment.error()));
    }
    return createFromSources(
        gl, Source{.name = std::string(vertexPath), .text = std::move(*vertex)},
        Source{.name = std::string(fragmentPath), .text = std::move(*fragment)});
}

Result<std::unique_ptr<ShaderProgram>> ShaderProgram::createFromSources(const GlFunctions& gl,
                                                                        const Source&      vertex,
                                                                        const Source&      fragment)
{
    QTROCKET_ASSERT(gl.isCurrent());
    const std::string    program = std::format("({}, {})", vertex.name, fragment.name);
    ShaderName           vertexShader(gl);
    ShaderName           fragmentShader(gl);
    const Result<GLuint> compiledVertex = compileShader(gl, GL_VERTEX_SHADER, vertex, program);
    if (!compiledVertex.has_value())
    {
        return std::unexpected(compiledVertex.error());
    }
    vertexShader.set(*compiledVertex);
    const Result<GLuint> compiledFragment =
        compileShader(gl, GL_FRAGMENT_SHADER, fragment, program);
    if (!compiledFragment.has_value())
    {
        return std::unexpected(compiledFragment.error());
    }
    fragmentShader.set(*compiledFragment);
    const Result<GLuint> linked = linkProgram(gl, vertexShader.get(), fragmentShader.get(),
                                              vertex.name, fragment.name, program);
    if (!linked.has_value())
    {
        return std::unexpected(linked.error());
    }
    if (const Result<void> checked =
            GlErrors::check(gl, std::format("shader program creation {}", program));
        !checked.has_value())
    {
        gl->glDeleteProgram(*linked);
        return std::unexpected(checked.error());
    }
    return std::make_unique<ShaderProgram>(Token{}, gl, *linked, vertex.name, fragment.name);
}

Result<QByteArray> ShaderProgram::loadResource(std::string_view path)
{
    QFile file(QtStrings::fromUtf8(path));
    if (!file.open(QIODevice::ReadOnly))
    {
        // OpenRocket's message names its class ("GLShader resource not found: "), QtRocket's
        // none (a deviation of the message only).
        return fail(ErrorCode::NOT_FOUND, std::format("Shader resource not found: {}", path));
    }
    return file.readAll();
}

Result<GLint> ShaderProgram::requireUniform(const UniformLookup& lookup, const std::string& name,
                                            std::string_view programDescription)
{
    const GLint location = lookup(name);
    if (location < 0)
    {
        return fail(ErrorCode::NOT_FOUND,
                    std::format("Required uniform '{}' not found in shader program {}", name,
                                programDescription));
    }
    return location;
}

std::string ShaderProgram::shaderTypeName(GLenum type)
{
    switch (type)
    {
        case GL_VERTEX_SHADER:
            return "vertex";
        case GL_FRAGMENT_SHADER:
            return "fragment";
        case GL_GEOMETRY_SHADER:
            return "geometry";
        case kTessControlShader:
            return "tessellation control";
        case kTessEvaluationShader:
            return "tessellation evaluation";
        case kComputeShader:
            return "compute";
        default:
            return std::format("unknown(0x{:04X})", type);
    }
}

ShaderProgram::ShaderProgram(Token /*token*/, GlFunctions gl, GLuint program,
                             std::string vertexName, std::string fragmentName)
  : m_gl(std::move(gl)),
    m_program(program),
    m_vertexName(std::move(vertexName)),
    m_fragmentName(std::move(fragmentName))
{
}

ShaderProgram::~ShaderProgram()
{
    if (m_program != 0 && m_gl.isCurrent())
    {
        m_gl->glDeleteProgram(m_program);
    }
}

void ShaderProgram::use() const
{
    m_gl->glUseProgram(m_program);
}

void ShaderProgram::unbind() const
{
    m_gl->glUseProgram(0);
}

std::string ShaderProgram::description() const
{
    return std::format("({}, {})", m_vertexName, m_fragmentName);
}

GLint ShaderProgram::uniformLocation(const std::string& name) const
{
    return m_gl->glGetUniformLocation(m_program, name.c_str());
}

Result<GLint> ShaderProgram::requireUniformLocation(const std::string& name) const
{
    return requireUniform(uniformLookup(), name, description());
}

ShaderProgram::UniformLookup ShaderProgram::uniformLookup() const
{
    return [this](const std::string& name) { return uniformLocation(name); };
}

void ShaderProgram::setUniformMatrix4f(GLint location, std::span<const float, 16> columnMajor) const
{
    if (location >= 0)
    {
        m_gl->glUniformMatrix4fv(location, 1, GL_FALSE, columnMajor.data());
    }
}

void ShaderProgram::setUniformMatrix3f(GLint location, std::span<const float, 9> columnMajor) const
{
    if (location >= 0)
    {
        m_gl->glUniformMatrix3fv(location, 1, GL_FALSE, columnMajor.data());
    }
}

void ShaderProgram::setUniformVector4f(GLint location, float x, float y, float z, float w) const
{
    if (location >= 0)
    {
        m_gl->glUniform4f(location, x, y, z, w);
    }
}

void ShaderProgram::setUniformVector3f(GLint location, float x, float y, float z) const
{
    if (location >= 0)
    {
        m_gl->glUniform3f(location, x, y, z);
    }
}

void ShaderProgram::setUniformFloat(GLint location, float value) const
{
    if (location >= 0)
    {
        m_gl->glUniform1f(location, value);
    }
}

void ShaderProgram::setUniformInt(GLint location, int value) const
{
    if (location >= 0)
    {
        m_gl->glUniform1i(location, value);
    }
}

void ShaderProgram::release()
{
    if (m_program == 0)
    {
        return;
    }
    QTROCKET_ASSERT(m_gl.isCurrent());
    m_gl->glDeleteProgram(m_program);
    m_program = 0;
}

}  // namespace QtRocket::Gui
