#pragma once

#include <memory>
#include <optional>
#include <span>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/CaretsPassState.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/figure3d/AmbientOcclusionPass.h"
#include "QtRocket/gui/figure3d/BackgroundPass.h"
#include "QtRocket/gui/figure3d/CameraPointOfInterestPass.h"
#include "QtRocket/gui/figure3d/CaretsPass.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/FxaaPass.h"
#include "QtRocket/gui/figure3d/GeometryPass.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMeshCache.h"
#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/MaterialBinder.h"
#include "QtRocket/gui/figure3d/OutlinePass.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/SceneLighting.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/ShadowPass.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class Camera;
class LightModel;
class Preferences;
class RenderingConfiguration;
class RocketRotation;
class SceneSelection;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The 3D view's renderer of one OpenGL context (OpenRocket's RealisticRenderer,
/// rendering/RealisticRenderer.java, one class for the three modes "3D Figure", "3D Unfinished" and
/// "3D Finished"): it owns the main program, the scene target, the full-screen quad, the passes and
/// their GPU resources (the decal textures, the meshes, the "3D Unfinished" class defaults, the
/// carets' state), and draws one frame of a scene given by core values alone (FrameInput) through
/// the core's FramePlan of that frame, then presents it with the gamma into a framebuffer it is
/// given (the 3D view's widget's: GlFunctions::defaultFramebuffer()). It needs no widget: the 3D
/// view's widget (GlSceneWidget, Milestone 6 run 3, R4) and the gl suites' renders drive it alike.
///
/// A frame (render(), RealisticRenderer.render(), RealisticRenderer.java:187-225 and 245-329):
/// - its plan: FramePlan::create() of the input's objects, selection, configuration, frame and
///   preferences with the renderer's UnfinishedMaterialCache, kept as lastPlan();
/// - the frame's resource boundary (GlErrors::beginResourceCreation() "3D view frame": Java's
///   at every rebuild of the scene, RocketMeshBuilder.prepareSnapshot(), as QtRocket uploads the
///   meshes and textures at their first draw): the OpenGL errors left before the frame are
///   cleared, a lone GL_INVALID_FRAMEBUFFER_OPERATION let through and any other the frame's error
///   ("before 3D view frame"), so that no upload or target of the frame is blamed for them;
/// - its size and samples: the targets made again at the frame's framebuffer size when it changed
///   (resize()), the scene target's samples those the plan asks for (FramePlan::sampleCount())
///   capped by the GPU's memory profile (GpuMemoryProfile::sceneSampleCount(): 2 on a constrained
///   GPU, else 4) and by GL_MAX_SAMPLES (RenderTarget), made again when they changed, and the
///   shadow map's quality the configuration's (ShadowPass::setQuality(): the map made again when
///   its size changed) (Java's configuration listener, onScenePropertiesChanged());
/// - the carets' state given the display scale and the design's positions (FrameInput::carets:
///   CaretsPassState::setPositionsOfDesign() at every frame, so that a renderer made anew has them
///   before its first frame, as M2's rule for the carets' host asks);
/// - the frame's start: the texture manager reset, the stale decal textures and the meshes no
///   object draws any more released (DecalTextureCache, GlMeshCache);
/// - prepareFrameGLState(): the depth test on, back faces culled (glCullFace(GL_BACK)) when the
///   plan culls them (FramePlan::cullsBackFaces()), else culling off;
/// - SHADOWS (RealisticRenderer.java:203-206): the shadow pass on while the plan runs it (the
///   quality's shadows, not during an interaction that reduces the effects: "Rebuilding a complex
///   shadow map for every mouse event can keep weaker Windows drivers continuously saturated. The
///   first idle frame recreates it."), off otherwise (ShadowPass::setEnabled()), then
///   ShadowPass::render(): the casters' depth drawn into the shadow map when it must be drawn
///   again (ShadowPassState::prepare(): a map kept while nothing it depends on changed);
/// - the viewport, then SceneLighting::bindFrameUniforms(): the camera's view, projection and eye,
///   SceneLightingUniforms::compute() of the input's lights and configuration with the plan's
///   reducesInteractionEffects() and the shadow pass's map when it made one
///   (ShadowPassState::shadowMap()), and its depth texture on unit 2 with its light-space matrix
///   in every frame (ShadowPass::mapTexture(): the map exists with shadows off too, as Java's);
/// - the scene target bound, the viewport, CLEAR (BackgroundPass), OPAQUE and OPAQUE_TEXELS
///   (GeometryPass::render()), MSAA_RESOLVE (RenderTarget::unbind()), the resolved framebuffer
///   bound, TRANSPARENCY, ORIGIN_AXES, ON_TOP_OPAQUE_TEXELS and ON_TOP_OPAQUE
///   (GeometryPass::renderTransparent()), CARETS when the plan runs it (CaretsPass, in the theme's
///   colours of the moment), POINT_OF_INTEREST when the plan runs it (CameraPointOfInterestPass:
///   the rotation pivot marker at CameraPointOfInterestPass::markerPosition() of the
///   configuration, the rotation and the camera, in the theme's "info" colour of the moment), the
///   default framebuffer bound;
/// - the texture manager reset again;
/// - the post-processing chain over the scene target's colour texture: AMBIENT_OCCLUSION when the
///   plan runs it (AmbientOcclusionPass, over the scene target's resolved depth texture with the
///   camera's projection and the configuration's quality), OUTLINE when the plan runs it
///   (OutlinePass, in selectionColor()), FXAA when it runs it (FxaaPass), each taking the previous
///   one's output (the textures recorded: lastPostProcessingChain());
/// - resolveFinalTexture(): the chain's last output copied back into the scene target
///   (FullscreenQuad::copyTextureTo(), through its multisampling when it has some), whose colour
///   texture is then the frame (resolvedTexture(), resolvedFramebuffer()): unless the chain drew
///   nothing (the frame reduces its effects and FXAA is off), where it already is;
/// - PRESENT: present() into the framebuffer given (FullscreenQuad::present(): the sRGB transfer in
///   the shader, GL_FRAMEBUFFER_SRGB off for that draw only).
/// An upload in the middle of the frame (a decal texture at its first bind, a mesh at its first
/// draw) clears and reports the errors the frame's earlier draws left as a warning instead of
/// blaming them on the upload (GlErrors::reportPendingErrors()).
/// ORIGIN_AXES and the ON_TOP_* passes are GeometryPass's and draw what the plan holds (the origin
/// axes RocketMeshBuilder::createOriginAxes() makes, the lights' visualizers LightVisualizer
/// makes).
///
/// What the caller does: GlSceneState::configure() once when the context is set up (before
/// create()); the camera's update() before each frame (Scene3DOrchestrator::update(): Java's
/// render() calls camera.update() itself, which only computes the same matrices again; the frame
/// takes the camera as it is); release() with the context current before the context goes
/// (QOpenGLContext::aboutToBeDestroyed). The texture lookup is the caller's (the surface's, which
/// made it with the design's images, DecalTextureLookup::imagesOf(), before any context: R1's
/// rule), shared by the renderers of the surface's contexts, and outlives the renderer.
///
/// The colours: the outline's is Java's fixed srgbToLinear(1, 0.2, 0.1, 1) (selectionColor()), 5
/// framebuffer pixels wide whatever the display scale; the carets' are ThemeColors' CG and CP,
/// read at each frame (CaretsPass::themeColors()), 21 logical pixels times the display scale; the
/// rotation pivot marker's ThemeColors' INFO, read at each frame
/// (CameraPointOfInterestPass::themeColor()), of a size fixed in framebuffer pixels whatever the
/// zoom, the window and the display scale (about 31 pixels across in the design view's field of
/// view: CameraPointOfInterestPass; as Java's).
///
/// Deviations from OpenRocket: the frame's input replaces the scene graph Java reads (SceneView,
/// its camera, light controller and selection), so the renderer neither listens to the
/// configuration (its changes are read at every frame, the samples and the shadow map's quality
/// among them) nor to the theme;
/// the frame's size is the input's (a frame of another size resizes the targets first); a size
/// below 1 pixel counts as 1; the plan decides every pass (FramePlan); a failure of a pass (a mesh
/// upload, a target that cannot be made) or an error left before the frame is the Result of
/// render(), after which the default framebuffer is bound (Java's GLException ends the frame; a
/// decal texture that fails to upload is drawn as its paint, DecalTextureCache); the resource
/// boundary is at every frame (Java's at every rebuild of the scene); the GPU's memory profile can
/// be given to create() (O-M6-19, the tests' injected profile); the resources of a context are its
/// renderer's (the decal textures, the meshes: Java's objects own their renderables and
/// AppearanceFactory keeps a decal cache per canvas). Not ported (U-M6-1, O-M6-18): the particle,
/// smoke and flame renderers, the motion blur pass and the blur direction, the background types
/// other than the solid colour, the system property openrocket.figure3d.msaaSamples, the
/// GpuResourceTracker and GLErrors.debugCheck() (GLDebug).
///
/// Made with its context current, used and released with it current (GlFunctions); after
/// release() it renders no more. Neither copied nor moved. For the GUI thread only.
class RealisticRenderer
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// The design's CG and CP, which the carets show (the design view's DesignPhysics: what
    /// RocketPanel.updateExtras() gives RocketFigure3d.setCaretPositions(), and the 2D figure and
    /// the overlay show), with the design's length: CaretsPassState::setPositionsOfDesign()'s
    /// arguments. The default (a length of 0) shows no caret.
    struct DesignCarets
    {
        /// The centre of gravity, its weight the mass.
        Coordinate cg;
        /// The centre of pressure, its weight CNa.
        Coordinate cp;
        /// The design's length (0, or NaN: no carets).
        double length{0.0};
    };

    /// What one frame draws: core values only (the 3D host's: Scene3DOrchestrator's objects,
    /// camera, rotation, lights and configuration, the view's selection, the window's preferences,
    /// the design view's carets). Every pointer is set (a BugError otherwise); what it points to
    /// outlives the render() call.
    struct FrameInput
    {
        /// The scene's objects, in order (Scene3DOrchestrator::getObjects()).
        std::span<const SceneObject> objects;
        /// The view's selection (the outline's objects).
        const SceneSelection* selection{nullptr};
        /// The view's settings (Scene3DOrchestrator::getRenderingConfiguration()).
        const RenderingConfiguration* configuration{nullptr};
        /// The frame's own state: its framebuffer size, its background colour in linear light,
        /// whether it draws its background and whether the user is interacting
        /// (FramePlan::Frame).
        FramePlan::Frame frame{};
        /// The application's preferences ("3D Figure"'s class default colours).
        const Preferences* preferences{nullptr};
        /// The camera, updated for this frame (its view and projection matrices and its eye).
        const Camera* camera{nullptr};
        /// The rocket's drag rotation (the carets' centres follow it).
        const RocketRotation* rotation{nullptr};
        /// The lights (Scene3DOrchestrator::getLightModel()).
        const LightModel* lights{nullptr};
        /// The design's CG and CP.
        DesignCarets carets{};
        /// Framebuffer pixels per logical pixel (Scene3DOrchestrator::getDisplayScale()).
        float displayScale{1.0F};
    };

    /// The textures the last frame's post-processing chain went through (runPostProcessingChain(),
    /// RealisticRenderer.java:298-327: Java's currentTexture): the texture each pass took as its
    /// input, 0 for a pass the plan did not run, and the chain's output, which
    /// resolveFinalTexture() got. The chain starts from the scene target's colour texture
    /// (sceneColor) and each pass that runs takes the previous one's output: with the ambient
    /// occlusion running, the outline (or FXAA, or the output, when they do not run) takes
    /// AmbientOcclusionPass::outputTexture(). All 0 before the first frame and after a frame that
    /// failed before its chain.
    struct PostProcessingChain
    {
        /// The scene target's colour texture: the chain's first input.
        GLuint sceneColor{0};
        /// AMBIENT_OCCLUSION's input.
        GLuint ambientOcclusionInput{0};
        /// OUTLINE's input.
        GLuint outlineInput{0};
        /// FXAA's input.
        GLuint fxaaInput{0};
        /// The last pass's output (sceneColor when none ran).
        GLuint output{0};
    };

    /// The renderer of @p gl's context, which is current and was set up by
    /// GlSceneState::configure(), with @p textureLookup's images (the surface's lookup, which
    /// outlives it), for frames of @p framebufferWidth x @p framebufferHeight pixels (at least 1
    /// each) as @p configuration (the view's) sets them: its quality makes the carets' meshes
    /// (kept for the renderer's life, as Java's CaretsPass keeps them) and its samples the scene
    /// target's first ones; @p memoryProfile is the GPU's (nullopt: GpuMemoryProfile::detect() of
    /// the context). The errors of the programs, their required uniforms, the targets and the
    /// meshes' uploads, and OpenGL's errors left after it all ("renderer initialization"); nothing
    /// it made is left in OpenGL then.
    [[nodiscard]] static Result<std::unique_ptr<RealisticRenderer>> create(
        const GlFunctions& gl, DecalTextureLookup& textureLookup,
        const RenderingConfiguration& configuration, int framebufferWidth, int framebufferHeight,
        std::optional<GpuMemoryProfile> memoryProfile = std::nullopt);

    /// Only for create(): the renderer's parts without an OpenGL object.
    RealisticRenderer(Token /*token*/, GlFunctions gl, DecalTextureLookup& textureLookup,
                      GpuMemoryProfile memoryProfile, RenderQuality caretQuality, int width,
                      int height);
    ~RealisticRenderer();

    RealisticRenderer(const RealisticRenderer&)            = delete;
    RealisticRenderer& operator=(const RealisticRenderer&) = delete;
    RealisticRenderer(RealisticRenderer&&)                 = delete;
    RealisticRenderer& operator=(RealisticRenderer&&)      = delete;

    /// One frame of @p input (the class comment), presented into @p targetFramebuffer (0: a
    /// window's, else a framebuffer object's colour attachment 0; FullscreenQuad::present()): the
    /// error of an OpenGL error left before the frame ("before 3D view frame"), of a target's
    /// making, a mesh's upload or the transparency's attachments, after which the default
    /// framebuffer is bound and nothing is presented. Its context must be current.
    /// @throws BugError when a pointer of @p input is null, or after release().
    [[nodiscard]] Result<void> render(const FrameInput& input, GLuint targetFramebuffer);

    /// render() presented into the context's default framebuffer (GlFunctions::
    /// defaultFramebuffer(): a QOpenGLWidget's own while it paints).
    [[nodiscard]] Result<void> render(const FrameInput& input);

    /// presentResolvedToCurrentFramebuffer(): resolvedTexture() presented (again) into
    /// @p framebuffer, as render() presents a frame: nothing when it is 0 (a frame that failed);
    /// before the first frame and after a resize, the scene target's new colour texture, which
    /// holds nothing yet (as in Java). Its context must be current.
    void present(GLuint framebuffer) const;

    /// resize(): the targets made again at @p width x @p height pixels (at least 1 each) unless
    /// that is their size: the scene target (resolvedTexture() is its new, empty colour texture),
    /// the shadow map when its size changes (ShadowPass::resize()), the transparency's attachments
    /// (at the next frame), the ambient occlusion's, the outline's and FXAA's targets, the
    /// carets' and the rotation pivot marker's viewport height; the errors of their making, after
    /// which width() and height() are 0, so that the next frame (or resize()) makes every target
    /// again. Its context must be current.
    [[nodiscard]] Result<void> resize(int width, int height);

    /// resetTextureState(): the texture manager forgets what it knows (after OpenGL's texture
    /// state was changed around the renderer between frames; each frame resets it anyway).
    void resetTextureState();

    /// cleanup(): deletes every OpenGL object now (the passes, the meshes, the decal textures, the
    /// programs, the quad and the targets), forgets the "3D Unfinished" defaults and resets the
    /// texture manager; the context must be current when there is something to delete. Once
    /// released, it renders no more (isReleased()).
    void release();

    /// Whether release() was called.
    [[nodiscard]] bool isReleased() const noexcept { return m_released; }

    /// The textures the last frame's post-processing chain went through (PostProcessingChain).
    [[nodiscard]] const PostProcessingChain& lastPostProcessingChain() const noexcept
    {
        return m_lastChain;
    }

    /// The last frame's plan (nullopt before the first frame), with its objects' ids: the objects
    /// the last render() was given (FramePlan's rule for a plan kept apart from its objects).
    [[nodiscard]] const std::optional<FramePlan>& lastPlan() const noexcept { return m_lastPlan; }

    /// getResolvedTextureId(): the last frame's colour texture (the scene target's, 0 when the
    /// frame failed), and getResolvedFramebufferId() (the scene target's resolve framebuffer).
    [[nodiscard]] GLuint resolvedTexture() const noexcept { return m_resolvedTexture; }
    [[nodiscard]] GLuint resolvedFramebuffer() const noexcept;
    /// getRenderWidth(), getRenderHeight(): the frames' size in pixels.
    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }
    /// getSceneSampleCount(): the scene target's samples (0 without multisampling).
    [[nodiscard]] int sceneSampleCount() const noexcept;
    /// getGpuMemoryProfile().
    [[nodiscard]] const GpuMemoryProfile& gpuMemoryProfile() const noexcept { return m_profile; }

    /// The parts, for the tests and the surface (R4).
    [[nodiscard]] const RenderTarget&         sceneTarget() const noexcept { return *m_target; }
    [[nodiscard]] const OutlinePass&          outlinePass() const noexcept { return *m_outline; }
    [[nodiscard]] const FxaaPass&             fxaaPass() const noexcept { return *m_fxaa; }
    [[nodiscard]] const ShadowPass&           shadowPass() const noexcept { return *m_shadows; }
    [[nodiscard]] const AmbientOcclusionPass& ambientOcclusionPass() const noexcept
    {
        return *m_ambientOcclusion;
    }
    [[nodiscard]] const CaretsPass&                caretsPass() const noexcept { return *m_carets; }
    [[nodiscard]] const CameraPointOfInterestPass& pointOfInterestPass() const noexcept
    {
        return *m_pointOfInterest;
    }
    [[nodiscard]] const CaretsPassState&   caretsState() const noexcept { return m_caretsState; }
    [[nodiscard]] const GeometryPass&      geometryPass() const noexcept { return *m_geometry; }
    [[nodiscard]] const GlMeshCache&       meshes() const noexcept { return m_meshes; }
    [[nodiscard]] const DecalTextureCache& decalTextures() const noexcept
    {
        return m_decalTextures;
    }
    [[nodiscard]] const UnfinishedMaterialCache& unfinishedMaterials() const noexcept
    {
        return m_unfinishedMaterials;
    }
    [[nodiscard]] const ShaderProgram&      mainProgram() const noexcept { return *m_mainProgram; }
    [[nodiscard]] const MainShaderUniforms& mainUniforms() const noexcept { return m_mainUniforms; }

    /// The outline's colour (RealisticRenderer.selectionColor): ColorUtils.srgbToLinear() of
    /// (1, 0.2, 0.1, 1), the alpha kept.
    [[nodiscard]] static Vector4f selectionColor();

private:
    /// The constructor's OpenGL half, in Java's order: the errors of create().
    [[nodiscard]] Result<void> initialize(const RenderingConfiguration& configuration);
    /// The frame after its plan, size and samples are set: the error of a pass.
    [[nodiscard]] Result<void> drawFrame(const FramePlan& plan, const FrameInput& input);
    /// prepareFrameGLState().
    void prepareFrameGLState(const FramePlan& plan) const;
    /// renderSceneToTarget(): the geometry passes and the carets into the scene target.
    [[nodiscard]] Result<void> renderSceneToTarget(const FramePlan& plan, const FrameInput& input);
    /// runPostProcessingChain(): the texture holding the processed frame, or the error of a pass.
    [[nodiscard]] Result<GLuint> runPostProcessingChain(const FramePlan&  plan,
                                                        const FrameInput& input);
    /// resolveFinalTexture().
    void resolveFinalTexture(GLuint currentTexture);
    /// getRequestedSceneSampleCount(): @p requested (the quality's) capped by the memory profile.
    [[nodiscard]] int requestedSceneSamples(int requested) const noexcept;

    GlFunctions      m_gl;
    GpuMemoryProfile m_profile;
    /// First: the decal textures, the targets and the passes evict the names they delete from it.
    TextureStateManager                        m_textures;
    DecalTextureCache                          m_decalTextures;
    UnfinishedMaterialCache                    m_unfinishedMaterials;
    std::unique_ptr<ShaderProgram>             m_mainProgram;
    MainShaderUniforms                         m_mainUniforms;
    GlMeshCache                                m_meshes;
    std::unique_ptr<FullscreenQuad>            m_quad;
    std::unique_ptr<RenderTarget>              m_target;
    std::unique_ptr<ShadowPass>                m_shadows;
    std::unique_ptr<SceneLighting>             m_lighting;
    BackgroundPass                             m_background;
    std::unique_ptr<MaterialBinder>            m_binder;
    std::unique_ptr<GeometryPass>              m_geometry;
    CaretsPassState                            m_caretsState;
    std::unique_ptr<CaretsPass>                m_carets;
    std::unique_ptr<CameraPointOfInterestPass> m_pointOfInterest;
    std::unique_ptr<AmbientOcclusionPass>      m_ambientOcclusion;
    std::unique_ptr<OutlinePass>               m_outline;
    std::unique_ptr<FxaaPass>                  m_fxaa;
    std::optional<FramePlan>                   m_lastPlan;
    PostProcessingChain                        m_lastChain;
    GLuint                                     m_resolvedTexture = 0;
    int                                        m_width;
    int                                        m_height;
    bool                                       m_released = false;
};

}  // namespace QtRocket::Gui
