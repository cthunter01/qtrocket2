#include "QtRocket/gui/figure3d/ShadowPass.h"

#include <algorithm>
#include <array>
#include <expected>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/ShadowPassState.h"
#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/gui/figure3d/GlMeshCache.h"
#include "QtRocket/gui/figure3d/SceneLighting.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The border of the map: outside it, nothing is in shadow (the reference compares below 1).
constexpr std::array<GLfloat, 4> kBorderColor{1.0F, 1.0F, 1.0F, 1.0F};

/// The locations of the uniforms ShadowPass's constructor requires (requireUniformLocation()), in
/// Java's order: an error naming the first one @p program lacks.
[[nodiscard]] Result<ShadowPass::Uniforms> resolveUniforms(const ShaderProgram& program)
{
    ShadowPass::Uniforms                                uniforms;
    const std::array<std::pair<std::string, GLint*>, 2> locations{{
        {"lightSpaceMatrix", &uniforms.lightSpaceMatrix},
        {"model", &uniforms.model},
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

/// The largest map of @p gl's context: @p maxShadowMapSize, at most its GL_MAX_TEXTURE_SIZE when
/// it gives one.
[[nodiscard]] int largestMap(const GlFunctions& gl, int maxShadowMapSize)
{
    GLint maxTextureSize = 0;
    gl->glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
    return maxTextureSize > 0 ? std::min(maxShadowMapSize, maxTextureSize) : maxShadowMapSize;
}

}  // namespace

Result<std::unique_ptr<ShadowPass>> ShadowPass::create(const GlFunctions&   gl,
                                                       TextureStateManager& textures, int width,
                                                       int height, int maxShadowMapSize)
{
    QTROCKET_ASSERT(gl.isCurrent());
    Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::create(
        gl, ShaderProgram::kShadowVertexShader, ShaderProgram::kShadowFragmentShader);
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
    auto pass = std::make_unique<ShadowPass>(
        Token{}, gl, textures, std::move(*program), *uniforms,
        ShadowPassState(width, height, largestMap(gl, maxShadowMapSize)));
    if (Result<void> map = pass->initializeFramebuffer(); !map.has_value())
    {
        pass->release();
        return std::unexpected(std::move(map.error()));
    }
    return pass;
}

ShadowPass::ShadowPass(Token /*token*/, GlFunctions gl, TextureStateManager& textures,
                       std::unique_ptr<ShaderProgram> program, const Uniforms& uniforms,
                       ShadowPassState state)
  : m_gl(std::move(gl)),
    m_textures(&textures),
    m_program(std::move(program)),
    m_uniforms(uniforms),
    m_state(state)
{
}

ShadowPass::~ShadowPass()
{
    if (m_gl.isCurrent())
    {
        deleteMap();
    }
}

Result<void> ShadowPass::setQuality(RenderQuality quality)
{
    const bool newSize = m_state.setQuality(quality);
    if (m_released || (!newSize && m_framebuffer != 0))
    {
        return {};
    }
    // A new size, or a map that could not be made before.
    return initializeFramebuffer();
}

void ShadowPass::setEnabled(bool enabled) noexcept
{
    m_state.setEnabled(enabled);
}

Result<void> ShadowPass::resize(int width, int height)
{
    const bool newSize = m_state.resize(width, height);
    if (m_released || (!newSize && m_framebuffer != 0))
    {
        return {};
    }
    // A new size, or a map that could not be made before.
    return initializeFramebuffer();
}

Result<void> ShadowPass::render(const FramePlan& plan, std::span<const SceneObject> objects,
                                std::span<const Light> lights, GlMeshCache& meshes)
{
    QTROCKET_ASSERT(!m_released);
    QTROCKET_ASSERT(m_gl.isCurrent());
    if (m_framebuffer == 0)
    {
        // A map that could not be made before (resize(), setQuality()) is made again first.
        if (Result<void> made = initializeFramebuffer(); !made.has_value())
        {
            return made;
        }
    }
    if (m_state.prepare(plan, objects, lights) != ShadowPassState::Step::DRAW)
    {
        return {};
    }

    const bool cullWasEnabled       = m_gl->glIsEnabled(GL_CULL_FACE) == GL_TRUE;
    GLint      previousCullFaceMode = GL_BACK;
    m_gl->glGetIntegerv(GL_CULL_FACE_MODE, &previousCullFaceMode);
    std::array<GLint, 4> previousViewport{};
    m_gl->glGetIntegerv(GL_VIEWPORT, previousViewport.data());

    const int size = m_state.shadowMapSize();
    m_gl->glViewport(0, 0, size, size);
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
    m_gl->glClear(GL_DEPTH_BUFFER_BIT);
    if (!cullWasEnabled)
    {
        m_gl->glEnable(GL_CULL_FACE);
    }
    m_gl->glEnable(GL_POLYGON_OFFSET_FILL);
    m_gl->glPolygonOffset(ShadowPassState::kPolygonOffsetFactor,
                          ShadowPassState::kPolygonOffsetUnits);
    m_gl->glCullFace(GL_BACK);

    m_program->use();
    m_program->setUniformMatrix4f(m_uniforms.lightSpaceMatrix, m_state.lightSpaceMatrix().data());
    const Result<void> drawn = drawCasters(plan, objects, meshes);

    m_gl->glDisable(GL_POLYGON_OFFSET_FILL);
    if (!cullWasEnabled)
    {
        m_gl->glDisable(GL_CULL_FACE);
    }
    else if (previousCullFaceMode != GL_BACK)
    {
        m_gl->glCullFace(static_cast<GLenum>(previousCullFaceMode));
    }
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_gl.defaultFramebuffer());
    m_gl->glViewport(previousViewport[0], previousViewport[1], previousViewport[2],
                     previousViewport[3]);
    if (!drawn.has_value())
    {
        return drawn;
    }
    m_state.markDrawn();
    ++m_mapsDrawn;
    return {};
}

Result<void> ShadowPass::drawCasters(const FramePlan& plan, std::span<const SceneObject> objects,
                                     GlMeshCache& meshes) const
{
    for (const FramePlan::Draw& draw : plan.pass(FramePlan::PassKind::SHADOWS).draws)
    {
        const SceneObject& object = objects[draw.object];
        QTROCKET_ASSERT(plan.object(draw.object).sceneObjectId == object.getId());
        const Result<const GlMesh*> mesh = meshes.meshFor(object);
        if (!mesh.has_value())
        {
            return std::unexpected(mesh.error());
        }
        m_program->setUniformMatrix4f(m_uniforms.model, object.getModelMatrix().data());
        (*mesh)->render();
    }
    return {};
}

SceneLighting::ShadowMapTexture ShadowPass::mapTexture() const noexcept
{
    return SceneLighting::ShadowMapTexture{.depthTexture     = m_depthTexture,
                                           .lightSpaceMatrix = m_state.lightSpaceMatrix()};
}

void ShadowPass::release()
{
    if (m_released)
    {
        return;
    }
    m_released = true;
    if (m_program->programId() == 0 && m_framebuffer == 0 && m_depthTexture == 0)
    {
        return;
    }
    QTROCKET_ASSERT(m_gl.isCurrent());
    m_program->release();
    deleteMap();
}

Result<void> ShadowPass::initializeFramebuffer()
{
    QTROCKET_ASSERT(!m_released);
    QTROCKET_ASSERT(m_gl.isCurrent());
    deleteMap();
    const int size = m_state.shadowMapSize();

    m_gl->glGenFramebuffers(1, &m_framebuffer);
    // Made on unit 0, so that unit 2 is not rebound behind the manager, which is reset. Deleting
    // the previous map (deleteMap()) unbound it from unit 2, which holds 0 until SceneLighting
    // binds the new map at the next frame.
    m_gl->glActiveTexture(GL_TEXTURE0);
    m_gl->glGenTextures(1, &m_depthTexture);
    m_gl->glBindTexture(GL_TEXTURE_2D, m_depthTexture);
    m_gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size, size, 0, GL_DEPTH_COMPONENT,
                       GL_FLOAT, nullptr);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    m_gl->glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, kBorderColor.data());
    // The texture was bound behind the manager's back: it forgets what it knew.
    m_textures->reset();

    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
    m_gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_depthTexture,
                                 0);
    m_gl->glDrawBuffer(GL_NONE);
    m_gl->glReadBuffer(GL_NONE);

    const GLenum status = m_gl->glCheckFramebufferStatus(GL_FRAMEBUFFER);
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_gl.defaultFramebuffer());
    Result<void> made;
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        made =
            fail(ErrorCode::UNKNOWN,
                 std::format("Failed to create shadow map framebuffer (status 0x{:04X})", status));
    }
    else
    {
        made = GlErrors::check(m_gl, "shadow map creation");
    }
    if (!made.has_value())
    {
        deleteMap();
    }
    else
    {
        ++m_mapsMade;
    }
    m_state.markShadowMapDirty();
    return made;
}

void ShadowPass::deleteMap()
{
    if (m_framebuffer != 0)
    {
        m_gl->glDeleteFramebuffers(1, &m_framebuffer);
        m_framebuffer = 0;
    }
    if (m_depthTexture != 0)
    {
        m_textures->evictTexture(m_depthTexture);
        m_gl->glDeleteTextures(1, &m_depthTexture);
        m_depthTexture = 0;
    }
}

}  // namespace QtRocket::Gui
