#include "MainProgramTestSupport.h"

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Matrix3f.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

MainProgram makeMainProgram(const GlFunctions& gl)
{
    Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::create(
        gl, ShaderProgram::kMainVertexShader, ShaderProgram::kMainFragmentShader);
    if (!program.has_value())
    {
        ADD_FAILURE() << program.error().message;
        return {};
    }
    const Result<MainShaderUniforms> uniforms = MainShaderUniforms::resolve(**program);
    if (!uniforms.has_value())
    {
        ADD_FAILURE() << uniforms.error().message;
        return {};
    }
    return MainProgram{.program = std::move(*program), .uniforms = *uniforms};
}

std::vector<float> uniformFloats(const GlFunctions& gl, const ShaderProgram& program,
                                 GLint location, std::size_t count)
{
    std::vector<float> values(count, 0.0F);
    gl->glGetUniformfv(program.programId(), location, values.data());
    return values;
}

GLint uniformInt(const GlFunctions& gl, const ShaderProgram& program, GLint location)
{
    GLint value = 0;
    gl->glGetUniformiv(program.programId(), location, &value);
    return value;
}

float uniformFloat(const GlFunctions& gl, const ShaderProgram& program, GLint location)
{
    GLfloat value = 0.0F;
    gl->glGetUniformfv(program.programId(), location, &value);
    return value;
}

std::vector<float> floatsOf(const Matrix4f& matrix)
{
    return {matrix.data().begin(), matrix.data().end()};
}

std::vector<float> floatsOf(const Matrix3f& matrix)
{
    return {matrix.data().begin(), matrix.data().end()};
}

std::vector<float> floatsOf(const Vector3f& vector)
{
    return {vector.x, vector.y, vector.z};
}

GLuint textureBoundToUnit(const GlFunctions& gl, int unit)
{
    GLint active = 0;
    gl->glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    gl->glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
    GLint bound = 0;
    gl->glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    gl->glActiveTexture(static_cast<GLenum>(active));
    return static_cast<GLuint>(bound);
}

GLint textureParameter(const GlFunctions& gl, GLuint texture, GLenum name)
{
    GLint bound = 0;
    gl->glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    gl->glBindTexture(GL_TEXTURE_2D, texture);
    GLint value = 0;
    gl->glGetTexParameteriv(GL_TEXTURE_2D, name, &value);
    gl->glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bound));
    return value;
}

std::vector<float> textureBorderColor(const GlFunctions& gl, GLuint texture)
{
    GLint bound = 0;
    gl->glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    gl->glBindTexture(GL_TEXTURE_2D, texture);
    std::vector<float> color(4, -1.0F);
    gl->glGetTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, color.data());
    gl->glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bound));
    return color;
}

}  // namespace QtRocket::Gui::Test
