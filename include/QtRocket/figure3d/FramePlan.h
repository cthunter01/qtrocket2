#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "QtRocket/figure3d/FrameDrawPass.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class Preferences;
class RenderingConfiguration;
class SceneObject;
class SceneSelection;
class UnfinishedMaterialCache;

/// What one frame of the 3D view draws, as data (Milestone 6, plan 13.2 and 13.3 "Passes"): the
/// passes of OpenRocket's RealisticRenderer in their order, whether each runs, and for each scene
/// object its material binding, its transparency (TransparencyPolicy) and its draws, as
/// RealisticRenderer.render() (RealisticRenderer.java:187-243), renderSceneToTarget() (:245-271),
/// the post-processing chain (:296-333, 507-513) and GeometryPass (GeometryPass.java:66-240) decide
/// them, without a GL call: no GL, no Qt, built on the calling thread from the scene's objects,
/// their selection, the view's RenderingConfiguration and the frame's own state (Frame).
///
/// The passes (PassKind), in the order the renderer runs them:
/// - SHADOWS: the shadow map's pre-pass (ShadowPass), when shadows are on and the frame does not
///   reduce its effects (RealisticRenderer.java:205); its draws are the shadow casters: every
///   object that is not on top, not unlit and of a material opacity that is not 0 or below
///   (ShadowPass.shouldSkipObject(): the material's own opacity, not the effective one), each with
///   back faces culled (ShadowPass turns culling on for its pass). The renderer's ShadowPass still
///   draws nothing without a directional light or without a caster, and keeps the map of the frame
///   before while nothing it depends on changed (ShadowPassState::prepare()).
/// - CLEAR: the scene target cleared to clearColor() with its depth (always). The design view
///   draws its background (renderBackground: BackgroundPass's solid colour, (r, g, b, 1)); a frame
///   without it (an export with a transparent background) clears to the colour premultiplied by
///   its alpha (clearRenderTarget(), RealisticRenderer.java:273-289).
/// - OPAQUE: the opaque objects (GeometryPass.render(): not on top, not transparent), each with
///   the frame's culling and its binding's hideInnerSurfaces, depth tested and written.
/// - OPAQUE_TEXELS: the opaque texels of the objects not on top that may produce them
///   (TransparencyPolicy::mayProduceOpaqueTextureFragments()), depth tested and written, drawn as
///   GeometryPass.renderTransparentObject() draws (below).
/// - MSAA_RESOLVE: the multisampled scene target resolved (blitted), when sampleCount() is above 0.
/// - TRANSPARENCY: the weighted blended order-independent transparency
///   (WeightedBlendedTransparency.render()), when any object is transparent
///   (GeometryPass.hasTransparentObjects()): its TRANSPARENT draws run twice (accumulation, then
///   revealage; depth tested against the resolved depth, never written), the objects not on top
///   first, depth tested, then those on top, without the depth test; then the composite.
/// - ORIGIN_AXES: the origin axes on top, in a depth buffer of their own, when there are any
///   (GeometryPass.renderOriginAxes()): the opaque ones, depth tested.
/// - ON_TOP_OPAQUE_TEXELS and ON_TOP_OPAQUE: the other objects on top (the light visualizers),
///   without the depth test: their opaque texels, then the opaque ones (renderOpaqueOnTop()).
/// - CARETS: the CG and CP carets, when VisualEffectsSettings::areCaretsVisible()
///   (RealisticRenderer.java:266-268): what CaretsPassState draws.
/// - POINT_OF_INTEREST: the rotation pivot marker, when
///   VisualEffectsSettings::isCameraPointOfInterestVisible() (CameraPointOfInterestPass.java:57).
/// - AMBIENT_OCCLUSION: when it is on and the frame does not reduce its effects (:301).
/// - OUTLINE: the selection outline (OutlinePass, always in the chain, :509) unless the frame
///   reduces its effects (:320-322); its draws are the selected objects (SceneSelection::
///   isSelected(), in the scene's order) into its mask (forceWhite: no material, no inside
///   surface hidden), depth tested, with the frame's culling; with nothing selected it copies the
///   frame through.
/// - FXAA: when it is on (:510-512; it does not pause during an interaction).
/// - PRESENT: the result presented with the gamma (FullscreenQuad.present(), always).
///
/// A geometry draw (Draw) of an object: the object's index in the scene, its pass (FrameDrawPass:
/// the shader's output), whether back faces are culled, the final hideInnerSurfaces uniform and
/// whether the depth test is on. An ordinary draw (GeometryPass.renderObject()) culls as the frame
/// does (RealisticRenderer.prepareFrameGLState(): back faces when backface culling is on and the
/// mode is not "3D Figure", XRAY) and keeps the binding's hideInnerSurfaces (the negation of
/// DisplaySettings::isRenderInternalSurfaces()); a transparent body shell's texel or transparent
/// draw (GeometryPass.renderTransparentBodyObject(): TransparencyPolicy::
/// isTransparentBodyComponent(), a body tube, transition or nose cone, never a motor: OpenRocket
/// bug 116) culls nothing and hides the inside surfaces unless the object's role is SECONDARY (a
/// motor's or an object's of no role is not). This is what the gui-pins family figure3d-materials
/// pins per object and mode as "draws" (README.md "figure3d-materials", MaterialPinsProbe.draws()),
/// which Figure3DMaterialGolden compares with drawsOf().
///
/// An object's entry (Object): its MaterialBinding (MaterialBinding::compute() with the renderer's
/// UnfinishedMaterialCache: what DefaultMaterialBinder binds for it, the same for each of its
/// draws) and TransparencyPolicy's values, whether it is selected, whether it casts a shadow, and
/// the object's own id (SceneObject::getId()). The entries and the draws name the scene's objects
/// by their index in the span given to create(); the id says which object each entry is, so that a
/// plan kept apart from its objects can be paired with them again: a reader that holds a plan
/// (the GUI tests' headless backend keeps the last one) keeps the objects it was made from with
/// it, and checks the ids before it reads an entry or a draw by index (Figure3DMaterialSupport's
/// figure3DMaterialRecordOf() reports a plan of other objects). Two plans are equal only when they
/// are of the same objects (their ids too): a scene built again has new ids.
///
/// How Milestone 6 run 3's renderer executes a plan: it makes one per paint from the scene's
/// objects, the view's selection and configuration, the window's preferences and its own
/// UnfinishedMaterialCache, with the framebuffer's size, the view's 3D background colour in linear
/// light and its interaction state (RealisticRenderer.setInteractionMode()); it sets the frame's
/// GL state (the depth test, culling as cullsBackFaces()), binds the frame's lighting uniforms
/// (SceneLightingUniforms, with roughnessBumpEnabled()), then runs the passes that run() in
/// order: for each Draw it binds the object's binding (MaterialBinding's uniforms,
/// hideInnerSurfaces set to the draw's), sets the output mode of its pass (FrameDrawPass's mapping)
/// and its culling and depth test, and draws the object's mesh with its model matrix; it allocates
/// its scene target with sampleCount() samples capped by its GpuMemoryProfile and GL_MAX_SAMPLES.
/// The headless backend of the GUI's tests records the last plan, and the exit
/// OpenDesigns3DExitGolden (tests/gui/exit/open_designs_3d_exit_tests.cpp) compares it with the
/// pins as Figure3DMaterialGolden does (tests/core/figure3d/Figure3DMaterialSupport.h: the objects
/// grouped as the pins group them).
///
/// Not ported: the motion blur (MotionBlurPass), the particles, flames and smoke (the user's
/// decision U-M6-1, plan section 13 "Out (decided)": J/particles/, FlameRenderer,
/// VolumetricSmokeRenderer, MotionBlurPass), the non-solid backgrounds (the gradient, image, skybox
/// and HDRI backgrounds only Photo Studio makes, out by the same decision) and the checkerboard
/// BackgroundPass draws behind a background colour that is not opaque (QtRocket's 3D background
/// colours are opaque; renderBackground clears to the colour's red, green and blue with an alpha of
/// 1, as BackgroundPass does for an opaque colour).
class FramePlan
{
public:
    /// The passes of a frame, in the order they run.
    enum class PassKind : std::uint8_t
    {
        SHADOWS,
        CLEAR,
        OPAQUE,
        OPAQUE_TEXELS,
        MSAA_RESOLVE,
        TRANSPARENCY,
        ORIGIN_AXES,
        ON_TOP_OPAQUE_TEXELS,
        ON_TOP_OPAQUE,
        CARETS,
        POINT_OF_INTEREST,
        AMBIENT_OCCLUSION,
        OUTLINE,
        FXAA,
        PRESENT,
    };

    /// The number of passes (PassKind's values).
    static constexpr std::size_t kPassCount = 15;

    /// Every pass, in order.
    static constexpr std::array<PassKind, kPassCount> kAllPasses{
        PassKind::SHADOWS,
        PassKind::CLEAR,
        PassKind::OPAQUE,
        PassKind::OPAQUE_TEXELS,
        PassKind::MSAA_RESOLVE,
        PassKind::TRANSPARENCY,
        PassKind::ORIGIN_AXES,
        PassKind::ON_TOP_OPAQUE_TEXELS,
        PassKind::ON_TOP_OPAQUE,
        PassKind::CARETS,
        PassKind::POINT_OF_INTEREST,
        PassKind::AMBIENT_OCCLUSION,
        PassKind::OUTLINE,
        PassKind::FXAA,
        PassKind::PRESENT,
    };

    /// The frame's own state, besides the scene and the settings.
    struct Frame
    {
        /// The framebuffer's size in pixels (glViewport; ViewportDimensions' framebuffer size).
        int framebufferWidth{0};
        int framebufferHeight{0};
        /// The background colour in linear light, with its alpha (Scene's SolidColorBackground:
        /// the design view's 3D background colour, ColorUtils.srgbToLinear() of its channels /
        /// 255f). The default is Scene.java:64's (0.1, 0.1, 0.12, 1).
        Vector4f background{0.1F, 0.1F, 0.12F, 1.0F};
        /// Whether the background is drawn (RealisticRenderer.render(scene, renderBackground): the
        /// view's frames; false for an export with a transparent background).
        bool renderBackground{true};
        /// Whether the user is dragging or turning the wheel (RealisticRenderer
        /// .setInteractionMode()).
        bool interactionMode{false};

        [[nodiscard]] friend bool operator==(const Frame& a, const Frame& b) = default;
    };

    /// One geometry draw of an object (the class comment).
    struct Draw
    {
        /// The object's index in the scene's objects.
        std::size_t   object{0};
        FrameDrawPass pass{FrameDrawPass::OPAQUE};
        /// Whether back faces are culled.
        bool cull{false};
        /// The final hideInnerSurfaces uniform.
        bool hideInnerSurfaces{false};
        /// Whether the depth test is on.
        bool depthTest{true};

        [[nodiscard]] friend bool operator==(const Draw& a, const Draw& b) = default;
    };

    /// A pass: whether it runs and, for a geometry pass, its draws in order (none when it does not
    /// run).
    struct Pass
    {
        PassKind          kind{PassKind::CLEAR};
        bool              runs{false};
        std::vector<Draw> draws;

        [[nodiscard]] friend bool operator==(const Pass& a, const Pass& b) = default;
    };

    /// An object of the scene in this frame.
    struct Object
    {
        /// What the binder binds for it (MaterialBinding::compute()).
        MaterialBinding binding;
        /// TransparencyPolicy::getEffectiveOpacity() (the binding's opacity).
        float effectiveOpacity{1.0F};
        /// TransparencyPolicy::isTransparent().
        bool transparent{false};
        /// TransparencyPolicy::mayProduceOpaqueTextureFragments().
        bool opaqueTextureFragments{false};
        /// TransparencyPolicy::isTransparentBodyComponent(): a body shell.
        bool transparentBody{false};
        /// TransparencyPolicy::isFigureTransparentComponent().
        bool figureTransparent{false};
        /// SceneSelection::isSelected(): the outline draws it.
        bool selected{false};
        /// Whether the shadow pass draws it (SHADOWS' rule, whether or not the pass runs).
        bool shadowCaster{false};
        /// The object's own id (SceneObject::getId()): which object of the scene the entry is.
        Uuid sceneObjectId;

        [[nodiscard]] friend bool operator==(const Object& a, const Object& b) = default;
    };

    /// The plan of the frame that draws @p objects (the scene's, in its order) with @p selection
    /// selected, as @p config sets the view (its mode, quality, effects and switches) and @p frame
    /// says; @p preferences gives "3D Figure"'s class default colours (read at every plan:
    /// OpenRocket bug 117) and @p unfinishedMaterials "3D Unfinished"'s class default materials
    /// (the renderer's cache, MaterialBinding::compute()).
    [[nodiscard]] static FramePlan create(std::span<const SceneObject>  objects,
                                          const SceneSelection&         selection,
                                          const RenderingConfiguration& config, const Frame& frame,
                                          const Preferences&       preferences,
                                          UnfinishedMaterialCache& unfinishedMaterials);

    /// The name of @p kind ("SHADOWS", "CLEAR", ...).
    [[nodiscard]] static std::string_view passName(PassKind kind) noexcept;

    /// The frame's state the plan was made for.
    [[nodiscard]] const Frame& frame() const noexcept { return m_frame; }
    /// The configuration's display mode and quality.
    [[nodiscard]] RenderMode    mode() const noexcept { return m_mode; }
    [[nodiscard]] RenderQuality quality() const noexcept { return m_quality; }
    /// Whether the frame pauses the costly effects (RealisticRenderer
    /// .shouldReduceInteractionEffects(): an interaction while "Disable shadows and post-processing
    /// during 3D interaction" is on): shadows, ambient occlusion, the outline and the roughness
    /// bump.
    [[nodiscard]] bool reducesInteractionEffects() const noexcept { return m_reduceEffects; }
    /// Whether the frame culls back faces (RealisticRenderer.prepareFrameGLState(): backface
    /// culling on and the mode not XRAY); a transparent body shell's draws do not.
    [[nodiscard]] bool cullsBackFaces() const noexcept { return m_cullBackFaces; }
    /// The frame's enableRoughnessBump (MaterialBinding::roughnessBumpEnabled()).
    [[nodiscard]] bool roughnessBumpEnabled() const noexcept { return m_roughnessBump; }
    /// The colour the scene target is cleared to (CLEAR).
    [[nodiscard]] const Vector4f& clearColor() const noexcept { return m_clearColor; }
    /// The multisample count the configuration asks for (GraphicsQualitySettings::
    /// getSceneSampleCount(): 0 without MSAA, else LOW 0, MEDIUM 2, HIGH 4; RealisticRenderer's
    /// DEFAULT_SCENE_MSAA_SAMPLES 4 caps nothing more). The renderer caps it further by its
    /// GpuMemoryProfile (2 on a constrained GPU) and GL_MAX_SAMPLES.
    [[nodiscard]] int sampleCount() const noexcept { return m_sampleCount; }

    /// Every pass, in the order they run (kAllPasses').
    [[nodiscard]] std::span<const Pass> passes() const noexcept { return m_passes; }
    /// The pass @p kind.
    [[nodiscard]] const Pass& pass(PassKind kind) const noexcept;
    /// Whether the pass @p kind runs.
    [[nodiscard]] bool runs(PassKind kind) const noexcept { return pass(kind).runs; }

    /// The entries of the scene's objects, in the scene's order.
    [[nodiscard]] std::span<const Object> objects() const noexcept { return m_objects; }
    /// The entry of the object @p index.
    /// @throws BugError when @p index is no index of the scene's objects.
    [[nodiscard]] const Object& object(std::size_t index) const;

    /// The geometry draws of the object @p index in the frame's order, as the figure3d-materials
    /// pins list them: its draws of OPAQUE, OPAQUE_TEXELS, TRANSPARENCY, ORIGIN_AXES,
    /// ON_TOP_OPAQUE_TEXELS and ON_TOP_OPAQUE (not the shadow map's or the outline's mask).
    /// @throws BugError when @p index is no index of the scene's objects.
    [[nodiscard]] std::vector<Draw> drawsOf(std::size_t index) const;

    [[nodiscard]] friend bool operator==(const FramePlan& a, const FramePlan& b) = default;

private:
    FramePlan() = default;

    Frame               m_frame;
    RenderMode          m_mode{RenderMode::FINISHED};
    RenderQuality       m_quality{RenderQuality::HIGH};
    bool                m_reduceEffects{false};
    bool                m_cullBackFaces{false};
    bool                m_roughnessBump{false};
    Vector4f            m_clearColor;
    int                 m_sampleCount{0};
    std::vector<Pass>   m_passes;
    std::vector<Object> m_objects;
};

}  // namespace QtRocket
