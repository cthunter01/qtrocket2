#pragma once

#include <memory>
#include <span>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/FrameDrawPass.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMeshCache.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/MaterialBinder.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TransparencyOutputMode.h"
#include "QtRocket/gui/figure3d/WeightedBlendedTransparency.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class RenderTarget;
class TextureStateManager;

/// The scene's geometry drawn by the main program as a frame's plan says (OpenRocket's
/// GeometryPass, rendering/passes/GeometryPass.java:66-240): the opaque objects, the opaque texels
/// of the translucent ones, the translucent objects through the weighted blended transparency
/// (WeightedBlendedTransparency, which the pass owns, as Java's does) and the objects drawn on top.
///
/// Which object is drawn in which pass, with which culling, hideInnerSurfaces and depth test, is
/// the core's FramePlan (FramePlan::create(): GeometryPass's classification by TransparencyPolicy,
/// the render-on-top and origin-axis flags, renderTransparentBodyObject()'s shells): the pass
/// executes the plan's draws in its order and never decides a rule of its own. Each draw (Java's
/// renderObject()): the object's mesh on the GPU (GlMeshCache: uploaded at its first draw), its
/// binding set by the MaterialBinder (the plan's entry, FramePlan::Object::binding, with the
/// object's model matrix), the hideInnerSurfaces uniform set to the draw's (the binding's, or
/// forced on for a transparent body shell unless its role is SECONDARY: GeometryPass.java:214-236),
/// back-face culling and the depth test switched as the draw says, then the mesh drawn. The main
/// program's transparencyOutputMode follows the draw's pass (FrameDrawPass: OPAQUE the scene's
/// colour, OPAQUE_TEXELS the opaque texture fragments, TRANSPARENT the accumulation and then the
/// revealage), and is the scene's colour again after every pass, as Java's finally blocks leave it.
///
/// - render() (GeometryPass.render()): into the bound scene target, blending off, the depth test on
///   and depth writes on, the plan's OPAQUE draws, then its OPAQUE_TEXELS draws.
/// - renderTransparent() (GeometryPass.renderTransparent()), after the scene target's
///   multisampling is resolved and its resolved framebuffer bound: when the plan's TRANSPARENCY
///   pass runs, its draws in the transparency's two passes (the main program current, depth writes
///   off, the output mode of each pass; the draws not on top depth tested, those on top not), then
///   renderOpaqueOnTop(): blending off and depth writes on, the ORIGIN_AXES draws in the scene
///   target's isolated depth buffer (RenderTarget::withIsolatedDepthBuffer(), depth tested, when
///   that pass runs), then the depth test off for the ON_TOP_OPAQUE_TEXELS draws (the opaque
///   texture fragments) and the ON_TOP_OPAQUE draws. The objects drawn on top are the origin axes
///   (ORIGIN_AXES, while "Show origin axes" is on) and the light visualizers (ON_TOP_*, while "Show
///   light visualizers" is on: View settings' Advanced tab); without them those passes have no
///   draw.
/// After each, the back faces are culled as the frame does (FramePlan::cullsBackFaces()) and the
/// depth test is on.
///
/// What the caller does around it (RealisticRenderer, Milestone 6 run 3, R3): one plan per frame
/// from the same objects it gives the pass, the frame's state (the depth test, culling with
/// glCullFace(GL_BACK)), the lighting's uniforms (SceneLighting), the scene target bound and
/// cleared before render(), resolved and its resolved framebuffer bound before
/// renderTransparent(), the texture manager reset and the stale textures and unused meshes
/// reclaimed before the frame, resize() when the scene target's size changes.
///
/// Deviations from OpenRocket: an upload that fails (a mesh's buffers, a texture is the decal
/// cache's affair) is an error of the pass, which stops it (Java's GLException ends the frame);
/// the material binder, the meshes and the decal textures are the renderer's (Java's pass owns its
/// DefaultMaterialBinder with its caches, and its objects their renderables), so that the outline
/// and shadow passes draw the same meshes; the plan's objects are checked against the objects
/// given (the same count and, per draw, the same id: a BugError otherwise).
///
/// Made with its context current and released with it current (GlFunctions); the main program,
/// its uniforms, the binder and the mesh cache must outlive it, and the full-screen quad and the
/// texture manager its transparency's. Neither copied nor moved. For the GUI thread only.
class GeometryPass
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// What the pass draws with: the renderer's main program and its uniforms, its material binder
    /// and its meshes on the GPU.
    struct Resources
    {
        const ShaderProgram*      program{nullptr};
        const MainShaderUniforms* uniforms{nullptr};
        MaterialBinder*           binder{nullptr};
        GlMeshCache*              meshes{nullptr};
    };

    /// The pass in @p gl's context, which is current, drawing with @p resources (none null), its
    /// transparency compositing over @p quad and binding through @p textures (the renderer's
    /// TextureStateManager): the errors of WeightedBlendedTransparency::create().
    [[nodiscard]] static Result<std::unique_ptr<GeometryPass>> create(
        const GlFunctions& gl, const Resources& resources, const FullscreenQuad& quad,
        TextureStateManager& textures);

    /// Only for create().
    GeometryPass(Token /*token*/, GlFunctions gl, const Resources& resources,
                 std::unique_ptr<WeightedBlendedTransparency> transparency);
    ~GeometryPass();

    GeometryPass(const GeometryPass&)            = delete;
    GeometryPass& operator=(const GeometryPass&) = delete;
    GeometryPass(GeometryPass&&)                 = delete;
    GeometryPass& operator=(GeometryPass&&)      = delete;

    /// GeometryPass.render(): the plan's OPAQUE and OPAQUE_TEXELS draws of @p objects (the objects
    /// @p plan was made from, in its order) into the bound framebuffer (the class comment): the
    /// error of a mesh's upload, which stops the pass.
    /// @throws BugError when @p objects are not @p plan's.
    [[nodiscard]] Result<void> render(const FramePlan& plan, std::span<const SceneObject> objects);

    /// GeometryPass.renderTransparent(): the plan's TRANSPARENCY draws through the weighted blended
    /// transparency into @p sceneTarget (resolved, its resolved framebuffer bound), then its
    /// ORIGIN_AXES, ON_TOP_OPAQUE_TEXELS and ON_TOP_OPAQUE draws (the class comment): the error of
    /// the transparency's attachments, of a mesh's upload or of the isolated depth buffer, which
    /// stops the pass. The resolved framebuffer is bound when it returns.
    /// @throws BugError when @p objects are not @p plan's.
    [[nodiscard]] Result<void> renderTransparent(const FramePlan&             plan,
                                                 std::span<const SceneObject> objects,
                                                 RenderTarget&                sceneTarget);

    /// GeometryPass.resize(): the transparency's attachments go, to be made again at the next
    /// frame's size (WeightedBlendedTransparency::invalidateAttachments()). The context must be
    /// current.
    void resize(int width, int height);

    /// GeometryPass.cleanup(): releases the transparency's objects now; the context must be
    /// current. The binder's caches and the meshes are the renderer's to release.
    void release();

    /// The weighted blended transparency it owns.
    [[nodiscard]] WeightedBlendedTransparency& transparency() noexcept { return *m_transparency; }
    [[nodiscard]] const WeightedBlendedTransparency& transparency() const noexcept
    {
        return *m_transparency;
    }

    /// The main program's output mode of a draw of @p pass: SCENE_COLOR for OPAQUE,
    /// OPAQUE_TEXTURE_FRAGMENTS for OPAQUE_TEXELS and @p transparentMode (ACCUMULATION or
    /// REVEALAGE) for TRANSPARENT.
    [[nodiscard]] static TransparencyOutputMode outputModeOf(
        FrameDrawPass pass, TransparencyOutputMode transparentMode) noexcept;

private:
    /// The draws of the plan's pass @p kind, each in its output mode (TRANSPARENT draws in
    /// @p transparentMode), when the pass runs; the output mode is the scene colour's afterwards,
    /// and the culling and depth test the frame's.
    [[nodiscard]] Result<void> drawPass(const FramePlan& plan, std::span<const SceneObject> objects,
                                        FramePlan::PassKind    kind,
                                        TransparencyOutputMode transparentMode);
    /// renderObject(): one draw.
    [[nodiscard]] Result<void> drawObject(const FramePlan&             plan,
                                          std::span<const SceneObject> objects,
                                          const FramePlan::Draw&       draw);
    /// renderTransparentGeometry(): the TRANSPARENCY draws in @p mode, depth writes off.
    [[nodiscard]] Result<void> renderTransparentGeometry(const FramePlan&             plan,
                                                         std::span<const SceneObject> objects,
                                                         TransparencyOutputMode       mode);
    /// renderOpaqueOnTop(): the origin axes, then the other objects on top.
    [[nodiscard]] Result<void> renderOpaqueOnTop(const FramePlan&             plan,
                                                 std::span<const SceneObject> objects,
                                                 RenderTarget&                sceneTarget);
    /// Sets the main program's transparencyOutputMode.
    void setOutputMode(TransparencyOutputMode mode) const;
    /// The frame's culling and the depth test on (after a pass).
    void restoreFrameState(const FramePlan& plan) const;
    /// Switches the capability @p capability on or off.
    void setEnabled(GLenum capability, bool enabled) const;

    GlFunctions                                  m_gl;
    Resources                                    m_resources;
    std::unique_ptr<WeightedBlendedTransparency> m_transparency;
};

}  // namespace QtRocket::Gui
