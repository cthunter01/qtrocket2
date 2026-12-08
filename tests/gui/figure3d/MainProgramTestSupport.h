#pragma once

// What the gl suites of the 3D view's renderer parts share (SceneLighting, MaterialBinder,
// GeometryPass, WeightedBlendedTransparency): the main program with its uniforms, and reading back
// the uniforms, texture bindings and texture parameters it set (structural checks: never a pixel).

#include <cstddef>
#include <memory>
#include <vector>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/Matrix3f.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"

namespace QtRocket::Gui::Test
{

/// The main program (ShaderProgram::kMainVertexShader, kMainFragmentShader) and its uniforms.
struct MainProgram
{
    std::unique_ptr<ShaderProgram> program;
    MainShaderUniforms             uniforms;
};

/// The main program made in @p gl's context, which is current, or one without a program (null)
/// after a test failure that names why.
[[nodiscard]] MainProgram makeMainProgram(const GlFunctions& gl);

/// The @p count floats of the uniform at @p location of @p program (glGetUniformfv: a vec3 3, a
/// mat3 9, a mat4 16 in column-major order).
[[nodiscard]] std::vector<float> uniformFloats(const GlFunctions& gl, const ShaderProgram& program,
                                               GLint location, std::size_t count);

/// The int (a bool or a sampler too) of the uniform at @p location of @p program (glGetUniformiv).
[[nodiscard]] GLint uniformInt(const GlFunctions& gl, const ShaderProgram& program, GLint location);

/// The float of the uniform at @p location of @p program.
[[nodiscard]] float uniformFloat(const GlFunctions& gl, const ShaderProgram& program,
                                 GLint location);

/// The values of @p matrix, @p vector, as uniformFloats() reads them.
[[nodiscard]] std::vector<float> floatsOf(const Matrix4f& matrix);
[[nodiscard]] std::vector<float> floatsOf(const Matrix3f& matrix);
[[nodiscard]] std::vector<float> floatsOf(const Vector3f& vector);

/// The 2D texture bound to the texture unit @p unit (GL_TEXTURE_BINDING_2D there); the active
/// unit is restored.
[[nodiscard]] GLuint textureBoundToUnit(const GlFunctions& gl, int unit);

/// The integer parameter @p name (GL_TEXTURE_WRAP_S, ...) of the 2D texture @p texture; the active
/// unit's binding is restored.
[[nodiscard]] GLint textureParameter(const GlFunctions& gl, GLuint texture, GLenum name);

/// The border colour (GL_TEXTURE_BORDER_COLOR) of the 2D texture @p texture; the active unit's
/// binding is restored.
[[nodiscard]] std::vector<float> textureBorderColor(const GlFunctions& gl, GLuint texture);

}  // namespace QtRocket::Gui::Test
