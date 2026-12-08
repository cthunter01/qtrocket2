#include "QtRocket/gui/figure3d/CaretsPass.h"

#include <array>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include <QColor>
#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/CaretsPassState.h"
#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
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

/// The locations of the uniforms CaretsPass's constructor requires (requireUniformLocation()), in
/// Java's order: an error naming the first one @p program lacks.
[[nodiscard]] Result<CaretsPass::Uniforms> resolveUniforms(const ShaderProgram& program)
{
    CaretsPass::Uniforms                                uniforms;
    const std::array<std::pair<std::string, GLint*>, 7> locations{{
        {"projectionMatrix", &uniforms.projectionMatrix},
        {"viewMatrix", &uniforms.viewMatrix},
        {"scaleWithView", &uniforms.scaleWithView},
        {"fixedScaleFactor", &uniforms.fixedScaleFactor},
        {"viewportHeight", &uniforms.viewportHeight},
        {"center", &uniforms.center},
        {"color", &uniforms.color},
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

/// @p mesh on the GPU (GLRenderableMesh's constructor).
[[nodiscard]] Result<std::unique_ptr<GlMesh>> upload(const GlFunctions& gl, const Mesh& mesh)
{
    return GlMesh::create(gl, std::as_bytes(std::span(mesh.vertices())), mesh.indices());
}

/// One 8-bit sRGB channel as Java's `channel / 255.0f`.
[[nodiscard]] float channelOf(int channel) noexcept
{
    return static_cast<float>(channel) / 255.0F;
}

}  // namespace

Result<std::unique_ptr<CaretsPass>> CaretsPass::create(const GlFunctions&     gl,
                                                       const CaretsPassState& state)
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
    Result<std::unique_ptr<GlMesh>> cgMesh = upload(gl, state.cgMesh());
    Result<std::unique_ptr<GlMesh>> cpMesh = upload(gl, state.cpMesh());
    if (!cgMesh.has_value() || !cpMesh.has_value())
    {
        Error error = !cgMesh.has_value() ? std::move(cgMesh.error()) : std::move(cpMesh.error());
        if (cgMesh.has_value())
        {
            (*cgMesh)->release();
        }
        if (cpMesh.has_value())
        {
            (*cpMesh)->release();
        }
        (*program)->release();
        return std::unexpected(std::move(error));
    }
    return std::make_unique<CaretsPass>(Token{}, gl, std::move(*program), *uniforms,
                                        std::move(*cgMesh), std::move(*cpMesh));
}

CaretsPass::CaretsPass(Token /*token*/, GlFunctions gl, std::unique_ptr<ShaderProgram> program,
                       const Uniforms& uniforms, std::unique_ptr<GlMesh> cgMesh,
                       std::unique_ptr<GlMesh> cpMesh)
  : m_gl(std::move(gl)),
    m_program(std::move(program)),
    m_uniforms(uniforms),
    m_cgMesh(std::move(cgMesh)),
    m_cpMesh(std::move(cpMesh))
{
}

CaretsPass::~CaretsPass() = default;

void CaretsPass::render(const CaretsPassState& state, const VisualEffectsSettings& effects,
                        const RocketRotation& rotation, const Matrix4f& viewMatrix,
                        const Matrix4f& projectionMatrix, const Colors& colors)
{
    QTROCKET_ASSERT(m_program->programId() != 0);
    m_gl->glDisable(GL_DEPTH_TEST);
    m_program->use();
    m_program->setUniformMatrix4f(m_uniforms.projectionMatrix, projectionMatrix.data());
    m_program->setUniformMatrix4f(m_uniforms.viewMatrix, viewMatrix.data());
    const CaretsPassState::FrameUniforms frame = state.frameUniforms(effects);
    m_program->setUniformFloat(m_uniforms.scaleWithView, frame.scaleWithView);
    m_program->setUniformFloat(m_uniforms.fixedScaleFactor, frame.fixedScaleFactor);
    m_program->setUniformFloat(m_uniforms.viewportHeight, frame.viewportHeight);

    m_lastDrawCount = 0;
    for (const CaretsPassState::Draw& draw : state.draws())
    {
        Vector3f center;
        rotation.transformRocketPoint(draw.center, center);
        const bool      isCg  = draw.caret == CaretsPassState::Caret::CG;
        const Vector3f& color = isCg ? colors.cg : colors.cp;
        m_program->setUniformVector3f(m_uniforms.center, center.x, center.y, center.z);
        m_program->setUniformVector3f(m_uniforms.color, color.x, color.y, color.z);
        (isCg ? m_cgMesh : m_cpMesh)->render();
        ++m_lastDrawCount;
    }

    m_gl->glEnable(GL_DEPTH_TEST);
}

Vector3f CaretsPass::linearColorOf(const QColor& color)
{
    return ColorSpace::srgbToLinear(
        Vector3f(channelOf(color.red()), channelOf(color.green()), channelOf(color.blue())));
}

CaretsPass::Colors CaretsPass::themeColors()
{
    return Colors{.cg = linearColorOf(ThemeColors::color(ThemeColors::Key::CG)),
                  .cp = linearColorOf(ThemeColors::color(ThemeColors::Key::CP))};
}

void CaretsPass::release()
{
    m_program->release();
    m_cgMesh->release();
    m_cpMesh->release();
}

}  // namespace QtRocket::Gui
