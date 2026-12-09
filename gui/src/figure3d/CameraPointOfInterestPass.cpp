#include "QtRocket/gui/figure3d/CameraPointOfInterestPass.h"

#include <algorithm>
#include <array>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraPointOfInterestGenerator.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/figure3d/CaretsPass.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The locations of the uniforms CameraPointOfInterestPass's constructor requires
/// (requireUniformLocation()), in Java's order: an error naming the first one @p program lacks.
[[nodiscard]] Result<CameraPointOfInterestPass::Uniforms> resolveUniforms(
    const ShaderProgram& program)
{
    CameraPointOfInterestPass::Uniforms                 uniforms;
    const std::array<std::pair<std::string, GLint*>, 7> locations{{
        {"projectionMatrix", &uniforms.projectionMatrix},
        {"viewMatrix", &uniforms.viewMatrix},
        {"center", &uniforms.center},
        {"color", &uniforms.color},
        {"scaleWithView", &uniforms.scaleWithView},
        {"fixedScaleFactor", &uniforms.fixedScaleFactor},
        {"viewportHeight", &uniforms.viewportHeight},
    }};
    for (const auto& [name, location] : locations)
    {
        const Result<GLint> found = program.requireUniformLocation(name);
        if (!found.has_value())
        {
            return std::unexpected(found.error());
        }
        *location = *found;
    }
    return uniforms;
}

}  // namespace

Result<std::unique_ptr<CameraPointOfInterestPass>> CameraPointOfInterestPass::create(
    const GlFunctions& gl, int width, int height)
{
    QTROCKET_ASSERT(gl.isCurrent());
    Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::create(
        gl, ShaderProgram::kBillboardVertexShader, ShaderProgram::kBillboardFragmentShader);
    if (!program.has_value())
    {
        return std::unexpected(std::move(program.error()));
    }
    const Result<Uniforms> uniforms = resolveUniforms(**program);
    if (!uniforms.has_value())
    {
        (*program)->release();
        return std::unexpected(uniforms.error());
    }
    // new GLRenderableMesh(CameraPointOfInterestGenerator.create()).
    Mesh                            marker = CameraPointOfInterestGenerator::create();
    Result<std::unique_ptr<GlMesh>> gpuMesh =
        GlMesh::create(gl, std::as_bytes(std::span(marker.vertices())), marker.indices());
    if (!gpuMesh.has_value())
    {
        (*program)->release();
        return std::unexpected(std::move(gpuMesh.error()));
    }
    auto pass = std::make_unique<CameraPointOfInterestPass>(
        Token{}, gl, std::move(*program), *uniforms, std::move(marker), std::move(*gpuMesh));
    pass->resize(width, height);
    return pass;
}

CameraPointOfInterestPass::CameraPointOfInterestPass(Token /*token*/, GlFunctions gl,
                                                     std::unique_ptr<ShaderProgram> program,
                                                     const Uniforms& uniforms, Mesh markerMesh,
                                                     std::unique_ptr<GlMesh> gpuMesh)
  : m_gl(std::move(gl)),
    m_program(std::move(program)),
    m_uniforms(uniforms),
    m_markerMesh(std::move(markerMesh)),
    m_gpuMesh(std::move(gpuMesh))
{
}

CameraPointOfInterestPass::~CameraPointOfInterestPass() = default;

Vector3f CameraPointOfInterestPass::markerPosition(const VisualEffectsSettings& effects,
                                                   const RocketRotation&        rotation,
                                                   const Camera&                camera) noexcept
{
    return SceneInput::markerPosition(rotation, camera, effects.isRotateRocketOnDrag());
}

void CameraPointOfInterestPass::render(const Vector3f& center, const Matrix4f& viewMatrix,
                                       const Matrix4f& projectionMatrix, const Vector3f& color)
{
    QTROCKET_ASSERT(m_program->programId() != 0);
    m_gl->glDisable(GL_DEPTH_TEST);
    m_program->use();
    m_program->setUniformMatrix4f(m_uniforms.projectionMatrix, projectionMatrix.data());
    m_program->setUniformMatrix4f(m_uniforms.viewMatrix, viewMatrix.data());
    m_program->setUniformVector3f(m_uniforms.center, center.x, center.y, center.z);
    m_program->setUniformVector3f(m_uniforms.color, color.x, color.y, color.z);
    // A fixed size, not scaled with the view nor by the display scale (Java's 0.0f and
    // FIXED_SCREEN_SCALE).
    m_program->setUniformFloat(m_uniforms.scaleWithView, 0.0F);
    m_program->setUniformFloat(m_uniforms.fixedScaleFactor, kFixedScreenScale);
    m_program->setUniformFloat(m_uniforms.viewportHeight, static_cast<float>(m_viewportHeight));
    m_gpuMesh->render();
    ++m_framesRendered;
    m_gl->glEnable(GL_DEPTH_TEST);
}

void CameraPointOfInterestPass::resize(int /*width*/, int height) noexcept
{
    m_viewportHeight = std::max(1, height);
}

Vector3f CameraPointOfInterestPass::themeColor()
{
    // updateColorFromTheme(): the colour / 255f, then ColorUtils.srgbToLinear(), as the carets'.
    return CaretsPass::linearColorOf(ThemeColors::color(ThemeColors::Key::INFO));
}

void CameraPointOfInterestPass::release()
{
    m_program->release();
    m_gpuMesh->release();
}

}  // namespace QtRocket::Gui
