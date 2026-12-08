#include "QtRocket/gui/figure3d/GeometryPass.h"

#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/FrameDrawPass.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/gui/figure3d/GlMeshCache.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/MaterialBinder.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/gui/figure3d/TransparencyOutputMode.h"
#include "QtRocket/gui/figure3d/WeightedBlendedTransparency.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

using PassKind = FramePlan::PassKind;

/// Whether @p objects are those @p plan was made from (as many, in its order; each draw checks
/// its object's id).
void checkObjects(const FramePlan& plan, std::span<const SceneObject> objects)
{
    QTROCKET_ASSERT(plan.objects().size() == objects.size());
}

}  // namespace

Result<std::unique_ptr<GeometryPass>> GeometryPass::create(const GlFunctions&    gl,
                                                           const Resources&      resources,
                                                           const FullscreenQuad& quad,
                                                           TextureStateManager&  textures)
{
    QTROCKET_ASSERT(gl.isCurrent());
    QTROCKET_ASSERT(resources.program != nullptr && resources.uniforms != nullptr &&
                    resources.binder != nullptr && resources.meshes != nullptr);
    Result<std::unique_ptr<WeightedBlendedTransparency>> transparency =
        WeightedBlendedTransparency::create(gl, quad, textures);
    if (!transparency.has_value())
    {
        return std::unexpected(std::move(transparency.error()));
    }
    return std::make_unique<GeometryPass>(Token{}, gl, resources, std::move(*transparency));
}

GeometryPass::GeometryPass(Token /*token*/, GlFunctions gl, const Resources& resources,
                           std::unique_ptr<WeightedBlendedTransparency> transparency)
  : m_gl(std::move(gl)), m_resources(resources), m_transparency(std::move(transparency))
{
}

GeometryPass::~GeometryPass() = default;

Result<void> GeometryPass::render(const FramePlan& plan, std::span<const SceneObject> objects)
{
    checkObjects(plan, objects);
    m_resources.program->use();
    setOutputMode(TransparencyOutputMode::SCENE_COLOR);
    m_gl->glDisable(GL_BLEND);
    m_gl->glEnable(GL_DEPTH_TEST);
    m_gl->glDepthMask(GL_TRUE);

    if (Result<void> opaque =
            drawPass(plan, objects, PassKind::OPAQUE, TransparencyOutputMode::SCENE_COLOR);
        !opaque.has_value())
    {
        return opaque;
    }
    // A translucent component can still hold texels whose opacity does not depend on the
    // component's: they are drawn with depth writes (and multisampling), so that the transparency
    // cannot average the geometry behind them through them.
    return drawPass(plan, objects, PassKind::OPAQUE_TEXELS, TransparencyOutputMode::SCENE_COLOR);
}

Result<void> GeometryPass::renderTransparent(const FramePlan&             plan,
                                             std::span<const SceneObject> objects,
                                             RenderTarget&                sceneTarget)
{
    checkObjects(plan, objects);
    if (plan.runs(PassKind::TRANSPARENCY))
    {
        const Result<void> blended = m_transparency->render(
            sceneTarget, [this, &plan, objects](TransparencyOutputMode mode) {
                return renderTransparentGeometry(plan, objects, mode);
            });
        if (!blended.has_value())
        {
            return blended;
        }
    }
    return renderOpaqueOnTop(plan, objects, sceneTarget);
}

void GeometryPass::resize(int /*width*/, int /*height*/)
{
    m_transparency->invalidateAttachments();
}

void GeometryPass::release()
{
    m_transparency->release();
}

TransparencyOutputMode GeometryPass::outputModeOf(FrameDrawPass          pass,
                                                  TransparencyOutputMode transparentMode) noexcept
{
    switch (pass)
    {
        case FrameDrawPass::OPAQUE:
            return TransparencyOutputMode::SCENE_COLOR;
        case FrameDrawPass::OPAQUE_TEXELS:
            return TransparencyOutputMode::OPAQUE_TEXTURE_FRAGMENTS;
        case FrameDrawPass::TRANSPARENT:
            return transparentMode;
    }
    return TransparencyOutputMode::SCENE_COLOR;
}

Result<void> GeometryPass::drawPass(const FramePlan& plan, std::span<const SceneObject> objects,
                                    PassKind kind, TransparencyOutputMode transparentMode)
{
    const FramePlan::Pass& pass = plan.pass(kind);
    if (!pass.runs)
    {
        return {};
    }
    Result<void>                          drawn;
    std::optional<TransparencyOutputMode> outputMode;
    for (const FramePlan::Draw& draw : pass.draws)
    {
        const TransparencyOutputMode drawMode = outputModeOf(draw.pass, transparentMode);
        if (outputMode != drawMode)
        {
            setOutputMode(drawMode);
            outputMode = drawMode;
        }
        drawn = drawObject(plan, objects, draw);
        if (!drawn.has_value())
        {
            break;
        }
    }
    // Java's finally blocks: the scene colour, the frame's culling and the depth test on.
    setOutputMode(TransparencyOutputMode::SCENE_COLOR);
    restoreFrameState(plan);
    return drawn;
}

Result<void> GeometryPass::drawObject(const FramePlan& plan, std::span<const SceneObject> objects,
                                      const FramePlan::Draw& draw)
{
    QTROCKET_ASSERT(draw.object < objects.size());
    const SceneObject&       object = objects[draw.object];
    const FramePlan::Object& entry  = plan.object(draw.object);
    QTROCKET_ASSERT(entry.sceneObjectId == object.getId());

    // The mesh first: its upload, like a texture's, happens before anything is bound for the draw.
    const Result<const GlMesh*> mesh = m_resources.meshes->meshFor(object);
    if (!mesh.has_value())
    {
        return std::unexpected(mesh.error());
    }
    m_resources.binder->bind(entry.binding, object.getModelMatrix());
    m_resources.program->setUniformInt(m_resources.uniforms->hideInnerSurfaces,
                                       draw.hideInnerSurfaces ? 1 : 0);
    setEnabled(GL_CULL_FACE, draw.cull);
    setEnabled(GL_DEPTH_TEST, draw.depthTest);
    (*mesh)->render();
    return {};
}

Result<void> GeometryPass::renderTransparentGeometry(const FramePlan&             plan,
                                                     std::span<const SceneObject> objects,
                                                     TransparencyOutputMode       mode)
{
    m_resources.program->use();
    setOutputMode(mode);
    m_gl->glDepthMask(GL_FALSE);
    m_gl->glEnable(GL_DEPTH_TEST);
    // The draws not on top are depth tested against the opaque scene, those on top (none of the
    // design view's objects yet) are not: each draw says.
    return drawPass(plan, objects, PassKind::TRANSPARENCY, mode);
}

Result<void> GeometryPass::renderOpaqueOnTop(const FramePlan&             plan,
                                             std::span<const SceneObject> objects,
                                             RenderTarget&                sceneTarget)
{
    m_resources.program->use();
    m_gl->glDisable(GL_BLEND);
    m_gl->glDepthMask(GL_TRUE);

    // renderOriginAxes(): depth tested among themselves, over the scene.
    if (plan.runs(PassKind::ORIGIN_AXES))
    {
        Result<void>       axes;
        const Result<void> isolated = sceneTarget.withIsolatedDepthBuffer([&] {
            m_gl->glEnable(GL_DEPTH_TEST);
            axes =
                drawPass(plan, objects, PassKind::ORIGIN_AXES, TransparencyOutputMode::SCENE_COLOR);
        });
        if (!isolated.has_value())
        {
            return isolated;
        }
        if (!axes.has_value())
        {
            return axes;
        }
    }

    // The other objects on top, without the depth test: their opaque texels (excluded from the
    // transparency), then the opaque ones.
    m_gl->glDisable(GL_DEPTH_TEST);
    Result<void> drawn = drawPass(plan, objects, PassKind::ON_TOP_OPAQUE_TEXELS,
                                  TransparencyOutputMode::SCENE_COLOR);
    if (drawn.has_value())
    {
        drawn =
            drawPass(plan, objects, PassKind::ON_TOP_OPAQUE, TransparencyOutputMode::SCENE_COLOR);
    }
    setOutputMode(TransparencyOutputMode::SCENE_COLOR);
    m_gl->glEnable(GL_DEPTH_TEST);
    return drawn;
}

void GeometryPass::setOutputMode(TransparencyOutputMode mode) const
{
    m_resources.program->setUniformInt(m_resources.uniforms->transparencyOutputMode,
                                       transparencyOutputModeShaderValue(mode));
}

void GeometryPass::restoreFrameState(const FramePlan& plan) const
{
    setEnabled(GL_CULL_FACE, plan.cullsBackFaces());
    m_gl->glEnable(GL_DEPTH_TEST);
}

void GeometryPass::setEnabled(GLenum capability, bool enabled) const
{
    if (enabled)
    {
        m_gl->glEnable(capability);
    }
    else
    {
        m_gl->glDisable(capability);
    }
}

}  // namespace QtRocket::Gui
