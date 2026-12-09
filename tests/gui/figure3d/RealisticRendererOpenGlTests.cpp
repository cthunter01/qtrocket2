// The gl suite of RealisticRenderer (gui.opengl): whole frames of a small rocket's scene (the blunt
// Estes Alpha III of RendererTestSupport.h, built by the core and fitted by Scene3DOrchestrator as
// the 3D host holds it) drawn at LOW quality into a small frame and presented into a framebuffer of
// the test's: in "3D Figure", "3D Unfinished" and "3D Finished"; with a selection (the outline,
// skipped while an interaction reduces the effects); with the design's carets and without; with
// multisampling (MEDIUM, and HIGH on a constrained GPU) and without; at a new size; with shadows
// and ambient occlusion (the shadow map on unit 2 and the main program's shadow uniforms, the map
// kept while nothing it depends on changes, both paused while an interaction reduces the effects,
// the map at most 2048 on a constrained GPU); released, and a second renderer of the same context.
// An OpenGL error left before a frame fails it, but the transient one a native window leaves.
// Structural checks (no OpenGL error, the plan's passes, FXAA run when the plan runs it, the
// textures of the textured objects drawn uploaded, the targets' sizes and samples), and of each
// frame only what U-M6-4 allows (FrameCoverage): it is or is not uniformly the background (opaque
// black, exact in every encoding), and its drawn bounding box lies within +-2 pixels of the CPU's
// projection of what it draws (the pixel centres the objects' triangles cover; the carets'
// billboards as their program places them; the outline 5 pixels around the selected objects).

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions_3_2_Core>
#include <QPointF>
#include <QRect>
#include <QRgb>
#include <QSize>
#include <QString>

#include <gtest/gtest.h>

#include "FrameCoverage.h"
#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/LightVisualizer.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/SceneLightingUniforms.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/ShadowPassState.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/figure3d/CameraPointOfInterestPass.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/RealisticRenderer.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/ShadowPass.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "RendererTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

using PassKind = FramePlan::PassKind;

/// The frame: small (llvmpipe), not square.
constexpr QSize kFrameSize(160, 120);
/// The background, linear and opaque black: exact in every encoding (FrameCoverage).
constexpr QRgb kBackground = qRgba(0, 0, 0, 255);
/// The tolerance of a drawn box (FrameCoverage: the rasteriser, multisampling and FXAA, which can
/// spread an edge by one pixel).
constexpr int kTolerance = 2;
/// The outline's width (OutlinePass::kSelectionOutlineWidth).
constexpr int kOutlineWidth = 5;
/// A capability OpenGL does not know (glEnable() of it: GL_INVALID_ENUM).
constexpr GLenum kNoCapability = 0x7FFF;

/// A GPU's memory profile, injected (O-M6-19): llvmpipe's own is constrained or not by chance.
[[nodiscard]] GpuMemoryProfile gpuProfile(bool constrained)
{
    return {constrained, QStringLiteral("test"), QStringLiteral("test"), QStringLiteral("test"),
            QStringLiteral("test")};
}

/// The name of @p mode in a failure.
[[nodiscard]] std::string_view modeName(RenderMode mode) noexcept
{
    switch (mode)
    {
        case RenderMode::FINISHED:
            return "FINISHED";
        case RenderMode::UNFINISHED:
            return "UNFINISHED";
        case RenderMode::XRAY:
            return "XRAY";
    }
    return "?";
}

/// The plan of @p renderer's last frame, or null after a test failure (before the first frame).
[[nodiscard]] const FramePlan* lastPlanOf(const RealisticRenderer& renderer)
{
    const std::optional<FramePlan>& plan = renderer.lastPlan();
    if (!plan.has_value())
    {
        ADD_FAILURE() << "no frame was planned";
        return nullptr;
    }
    return &*plan;
}

/// Whether @p plan is of @p objects: as many entries, each with its object's id.
[[nodiscard]] ::testing::AssertionResult planNamesItsObjects(const FramePlan&             plan,
                                                             std::span<const SceneObject> objects)
{
    if (plan.objects().size() != objects.size())
    {
        return ::testing::AssertionFailure() << "the plan has " << plan.objects().size()
                                             << " objects, the scene " << objects.size();
    }
    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        if (plan.objects()[index].sceneObjectId != objects[index].getId())
        {
            return ::testing::AssertionFailure()
                   << "the plan's object " << index << " is not the scene's";
        }
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p renderer's last frame was a scene frame in @p mode without a selection or carets:
/// its plan in that mode with the outline (no draw) and FXAA, the carets' pass run without a
/// caret, the frame in the scene target's colour texture.
[[nodiscard]] ::testing::AssertionResult drewASceneFrame(const RealisticRenderer& renderer,
                                                         RenderMode               mode)
{
    const std::optional<FramePlan>& plan = renderer.lastPlan();
    if (!plan.has_value() || plan->mode() != mode)
    {
        return ::testing::AssertionFailure() << "no plan in the mode";
    }
    if (!plan->runs(PassKind::OUTLINE) || !plan->pass(PassKind::OUTLINE).draws.empty() ||
        renderer.outlinePass().hasSelection())
    {
        return ::testing::AssertionFailure() << "an outline of a selection";
    }
    if (!plan->runs(PassKind::FXAA) || !plan->runs(PassKind::CARETS) ||
        renderer.caretsPass().lastDrawCount() != 0)
    {
        return ::testing::AssertionFailure() << "not FXAA and the carets' pass without a caret";
    }
    if (renderer.resolvedTexture() != renderer.sceneTarget().colorTexture())
    {
        return ::testing::AssertionFailure() << "the frame is not the scene target's";
    }
    return ::testing::AssertionSuccess();
}

/// Whether every target of @p renderer is @p size large (the carets' viewport height too).
[[nodiscard]] ::testing::AssertionResult targetsOfSize(const RealisticRenderer& renderer,
                                                       QSize                    size)
{
    const std::array<std::pair<std::string_view, QSize>, 7> sizes{{
        {"the renderer", QSize(renderer.width(), renderer.height())},
        {"the scene target",
         QSize(renderer.sceneTarget().width(), renderer.sceneTarget().height())},
        {"the outline",
         QSize(renderer.outlinePass().width(), renderer.outlinePass().output().height())},
        {"FXAA",
         QSize(renderer.fxaaPass().output().width(), renderer.fxaaPass().output().height())},
        {"the ambient occlusion", QSize(renderer.ambientOcclusionPass().output().width(),
                                        renderer.ambientOcclusionPass().output().height())},
        {"the carets' viewport", QSize(size.width(), renderer.caretsState().viewportHeight())},
        {"the pivot marker's viewport",
         QSize(size.width(), renderer.pointOfInterestPass().viewportHeight())},
    }};
    for (const auto& [name, actual] : sizes)
    {
        if (actual != size)
        {
            return ::testing::AssertionFailure()
                   << name << " is " << actual.width() << " x " << actual.height();
        }
    }
    return ::testing::AssertionSuccess();
}

/// The scene the 3D host holds of the blunt Alpha III: the orchestrator (the camera fitted, the
/// lights, the configuration at LOW quality) with the objects of the rocket's snapshot, the view's
/// selection, the window's preferences, the design's carets and the frame's state.
class RendererScene
{
public:
    explicit RendererScene(const Material3DFactory::TextureLoadCheck& loads)
      : m_orchestrator(*m_rocket.alpha.rocket, m_preferences, kFrameSize.width(),
                       kFrameSize.height(), kFrameSize.width(), kFrameSize.height())
    {
        config().getQuality().setQuality(RenderQuality::LOW);
        m_orchestrator.replaceRocketObjects(RocketMeshBuilder::prepareSnapshotObjects(
            RocketMeshBuilder::buildSnapshot(*m_rocket.alpha.rocket, RenderQuality::LOW), loads));
        m_orchestrator.focusOnRocket();
        m_orchestrator.update();
    }

    [[nodiscard]] RenderingConfiguration& config() noexcept
    {
        return m_orchestrator.getRenderingConfiguration();
    }
    [[nodiscard]] const Scene3DOrchestrator& orchestrator() const noexcept
    {
        return m_orchestrator;
    }
    [[nodiscard]] QSize size() const noexcept { return m_size; }

    /// The frame's size, the host's resize() (the window and the framebuffer alike).
    void resize(QSize size)
    {
        m_size = size;
        m_orchestrator.resize(size.width(), size.height(), size.width(), size.height());
        m_orchestrator.update();
    }

    /// Selects the body tube's objects (the tree's selection shown in the view).
    void selectBodyTube()
    {
        const Uuid body = m_rocket.alpha.body->getId();
        m_selection.setComponents(m_orchestrator.getObjects(), std::span<const Uuid>(&body, 1));
    }

    /// The scene without the rocket's objects (only the carets can draw).
    void removeRocketObjects() { m_orchestrator.replaceRocketObjects({}); }

    /// View settings' "Show origin axes" set to @p shown: the scene's axes made again
    /// (RocketMeshBuilder::rebuildOriginAxes(), as the view's configuration listener does).
    void showOriginAxes(bool shown)
    {
        config().getVisualEffects().setOriginAxesVisible(shown);
        RocketMeshBuilder::rebuildOriginAxes(m_orchestrator, config(), true, true);
    }

    /// "Show light visualizers" set to @p shown: the light's visualizer's parts made or removed.
    void showLightVisualizers(bool shown)
    {
        config().getVisualEffects().setLightVisualizersVisible(shown);
        m_orchestrator.getLightModel().setVisualizersVisible(shown);
    }

    /// The right button's drag by (@p dx, @p dy) window pixels: the main light turned, its
    /// visualizer's parts moved (SceneInput, LightModel::rotateMainLight()).
    void dragTheLight(float dx, float dy)
    {
        m_orchestrator.getInput().drag(
            dx, dy, SceneInput::dragModeOf(SceneInput::Button::RIGHT, false, false, false), true);
    }

    /// The pixels the CPU projects the rotation pivot marker onto, while "Show rotation pivot" is
    /// on (null otherwise).
    [[nodiscard]] QRect projectedMarkerPixels() const
    {
        if (!m_orchestrator.getRenderingConfiguration()
                 .getVisualEffects()
                 .isCameraPointOfInterestVisible())
        {
            return {};
        }
        return projectedPointOfInterestPixels(
            CameraPointOfInterestPass::markerPosition(
                m_orchestrator.getRenderingConfiguration().getVisualEffects(),
                m_orchestrator.getRocketRotation(), m_orchestrator.getCamera()),
            m_orchestrator.getCamera(), m_size);
    }

    /// The design view's carets: the CG at 40 % of the body tube, the CP at 60 %, on the axis.
    void showDesignCarets()
    {
        const double length = m_rocket.alpha.body->getLength();
        m_carets = RealisticRenderer::DesignCarets{.cg = Coordinate(0.4 * length, 0.0, 0.0, 0.05),
                                                   .cp = Coordinate(0.6 * length, 0.0, 0.0, 2.0),
                                                   .length = length};
    }

    void setInteraction(bool interaction) noexcept { m_interaction = interaction; }
    void setDisplayScale(float displayScale) noexcept { m_displayScale = displayScale; }

    /// The frame's input, as the 3D host gives it.
    [[nodiscard]] RealisticRenderer::FrameInput input() const
    {
        return RealisticRenderer::FrameInput{
            .objects       = m_orchestrator.getObjects(),
            .selection     = &m_selection,
            .configuration = &m_orchestrator.getRenderingConfiguration(),
            .frame         = FramePlan::Frame{.framebufferWidth  = m_size.width(),
                                              .framebufferHeight = m_size.height(),
                                              .background        = Vector4f(0.0F, 0.0F, 0.0F, 1.0F),
                                              .renderBackground  = true,
                                              .interactionMode   = m_interaction},
            .preferences   = &m_preferences,
            .camera        = &m_orchestrator.getCamera(),
            .rotation      = &m_orchestrator.getRocketRotation(),
            .lights        = &m_orchestrator.getLightModel(),
            .carets        = m_carets,
            .displayScale  = m_displayScale};
    }

    /// The pixels whose @p samples the CPU projects the scene's objects' triangles over.
    [[nodiscard]] QRect projectedPixels(std::span<const QPointF> samples = kPixelCentre) const
    {
        return projectedCoveredPixels(m_orchestrator.getObjects(), m_orchestrator.getCamera(),
                                      m_size, samples);
    }

    /// The pixel centres the CPU projects the selected objects' triangles over.
    [[nodiscard]] QRect projectedSelectionPixels() const
    {
        std::vector<SceneObject> selected;
        for (const SceneObject& object : m_orchestrator.getObjects())
        {
            if (m_selection.isSelected(object))
            {
                selected.push_back(object);
            }
        }
        return projectedCoveredPixels(selected, m_orchestrator.getCamera(), m_size);
    }

    /// The number of selected objects.
    [[nodiscard]] std::size_t selectedObjects() const
    {
        const std::span<const SceneObject> objects = m_orchestrator.getObjects();
        return static_cast<std::size_t>(std::ranges::count_if(
            objects, [this](const SceneObject& object) { return m_selection.isSelected(object); }));
    }

private:
    BluntAlphaIII                   m_rocket;
    InMemoryPreferences             m_preferences;
    Scene3DOrchestrator             m_orchestrator;
    SceneSelection                  m_selection;
    QSize                           m_size{kFrameSize};
    RealisticRenderer::DesignCarets m_carets;
    bool                            m_interaction  = false;
    float                           m_displayScale = 1.0F;
};

/// The fixture: the gl suites' own, with a frame drawn and its checks.
class RealisticRendererOpenGl : public OpenGlTest
{
protected:
    /// The texture lookup of a design without images (the built-in textures alone), as the 3D
    /// view's surface owns it.
    [[nodiscard]] std::unique_ptr<DecalTextureLookup> makeLookup() const
    {
        GlSceneState::configure(currentGlFunctions());
        return std::make_unique<DecalTextureLookup>(integerState(GL_MAX_TEXTURE_SIZE),
                                                    DecalTextureLookup::ImageFinder{});
    }

    /// The renderer of @p scene's configuration and size on a GPU of the @p constrained profile, or
    /// null after a test failure.
    [[nodiscard]] std::unique_ptr<RealisticRenderer> makeRenderer(DecalTextureLookup& lookup,
                                                                  RendererScene&      scene,
                                                                  bool constrained = false) const
    {
        Result<std::unique_ptr<RealisticRenderer>> renderer = Gui::RealisticRenderer::create(
            currentGlFunctions(), lookup, scene.config(), scene.size().width(),
            scene.size().height(), gpuProfile(constrained));
        if (!renderer.has_value())
        {
            ADD_FAILURE() << renderer.error().message;
            return nullptr;
        }
        return std::move(*renderer);
    }

    /// One frame of @p scene drawn by @p renderer and presented into a framebuffer of the test's:
    /// what FrameCoverage says of it (not valid after a failure, which names @p when).
    [[nodiscard]] FrameCoverage renderFrame(RealisticRenderer& renderer, const RendererScene& scene,
                                            const std::string& when) const
    {
        const QOpenGLFramebufferObject presented(scene.size());
        const std::size_t              fxaaBefore = renderer.fxaaPass().framesRendered();
        const Result<void>             drawn = renderer.render(scene.input(), presented.handle());
        if (!drawn.has_value())
        {
            ADD_FAILURE() << when << ": " << drawn.error().message;
            return {};
        }
        expectNoError(when);
        EXPECT_TRUE(ranItsPostProcessingAndTextures(
            renderer, renderer.fxaaPass().framesRendered() - fxaaBefore))
            << when;
        return frameCoverage(readFramebuffer(presented.handle(), scene.size()), kBackground);
    }

    /// Whether @p renderer's last frame ran FXAA as its plan says (@p fxaaFrames frames of FxaaPass
    /// for it), chained its post-processing as the plan says (chainedItsPostProcessing()) and has
    /// the texture of every textured object it drew (texturesUploaded()).
    [[nodiscard]] static ::testing::AssertionResult ranItsPostProcessingAndTextures(
        const RealisticRenderer& renderer, std::size_t fxaaFrames)
    {
        const std::optional<FramePlan>& plan = renderer.lastPlan();
        if (!plan.has_value())
        {
            return ::testing::AssertionFailure() << "no plan";
        }
        const std::size_t expected = plan->runs(PassKind::FXAA) ? 1U : 0U;
        if (fxaaFrames != expected)
        {
            return ::testing::AssertionFailure()
                   << "FXAA ran " << fxaaFrames << " times, the plan " << expected;
        }
        if (const ::testing::AssertionResult chained = chainedItsPostProcessing(renderer); !chained)
        {
            return chained;
        }
        return texturesUploaded(*plan, renderer.decalTextures());
    }

    /// A frame that draws something, within kTolerance of @p expected.
    static void expectDrawnWithin(const FrameCoverage& coverage, const QRect& expected,
                                  const std::string& when)
    {
        EXPECT_TRUE(coverage.valid) << when;
        EXPECT_FALSE(coverage.uniform) << when;
        EXPECT_TRUE(boundsWithin(coverage.drawnBounds, expected, kTolerance)) << when;
    }

    /// The last plan, for the objects of @p scene: its passes as the frame's state asks.
    static void expectPlanOf(const RealisticRenderer& renderer, const RendererScene& scene,
                             const std::string& when)
    {
        const FramePlan* plan = lastPlanOf(renderer);
        ASSERT_NE(plan, nullptr) << when;
        EXPECT_TRUE(planNamesItsObjects(*plan, scene.orchestrator().getObjects())) << when;
        EXPECT_TRUE(plan->runs(PassKind::CLEAR)) << when;
        EXPECT_TRUE(plan->runs(PassKind::PRESENT)) << when;
    }

    /// A frame of @p scene with its body tube selected, in @p mode: the plan's outline draws the
    /// selected objects, and the outline shows through what is in front of the selection,
    /// kOutlineWidth framebuffer pixels around its silhouette.
    void expectOutlinedFrame(RealisticRenderer& renderer, RendererScene& scene,
                             RenderMode mode) const
    {
        scene.config().getDisplay().setMode(mode);
        const std::string   name(modeName(mode));
        const FrameCoverage coverage = renderFrame(renderer, scene, name);
        const FramePlan*    plan     = lastPlanOf(renderer);
        ASSERT_NE(plan, nullptr) << name;
        EXPECT_EQ(plan->pass(PassKind::OUTLINE).draws.size(), scene.selectedObjects()) << name;
        EXPECT_TRUE(renderer.outlinePass().hasSelection()) << name;
        expectDrawnWithin(coverage,
                          scene.projectedPixels().united(
                              grownBy(scene.projectedSelectionPixels(), kOutlineWidth)),
                          name);
    }

    /// A frame of @p scene in @p mode: no error, the plan of the scene's objects with the outline
    /// (no selection) and FXAA, no caret (no position), drawn where the CPU projects the scene.
    void expectSceneFrame(RealisticRenderer& renderer, RendererScene& scene, RenderMode mode) const
    {
        const std::string name(modeName(mode));
        scene.config().getDisplay().setMode(mode);
        const FrameCoverage coverage = renderFrame(renderer, scene, name);
        expectPlanOf(renderer, scene, name);
        EXPECT_TRUE(drewASceneFrame(renderer, mode)) << name;
        // Where the scene target's samples lie in a pixel (its centre without multisampling).
        const std::vector<QPointF> samples =
            sampleOffsetsOf(currentGlFunctions(), renderer.sceneTarget().multisampleFramebuffer(),
                            renderer.sceneSampleCount());
        // The rotation pivot marker, when it shows, is no object of the scene.
        expectDrawnWithin(
            coverage, scene.projectedPixels(samples).united(scene.projectedMarkerPixels()), name);
    }

    /// A frame of @p scene in @p mode (expectSceneFrame()) whose plan draws the three origin axes.
    void expectAxesFrame(RealisticRenderer& renderer, RendererScene& scene, RenderMode mode) const
    {
        expectSceneFrame(renderer, scene, mode);
        const FramePlan* plan = lastPlanOf(renderer);
        ASSERT_NE(plan, nullptr);
        EXPECT_TRUE(plan->runs(PassKind::ORIGIN_AXES));
        EXPECT_EQ(plan->pass(PassKind::ORIGIN_AXES).draws.size(), 3U);
    }

    /// The samples a target asking for @p requested has in this context (RenderTarget's clamp).
    [[nodiscard]] int clampedSamples(int requested) const
    {
        const int maxSamples = integerState(GL_MAX_SAMPLES);
        return maxSamples > 1 ? std::min(requested, maxSamples) : 0;
    }

    /// Whether @p renderer's last frame bound its shadow map on unit 2 and set the main program's
    /// shadow uniforms as its shadow pass's state says: the casting light and the strength with a
    /// shadow (@p shadowed), none without one, the light-space matrix either way.
    [[nodiscard]] ::testing::AssertionResult boundTheShadowMap(const RealisticRenderer& renderer,
                                                               bool shadowed) const
    {
        const GlFunctions         gl       = currentGlFunctions();
        const ShaderProgram&      program  = renderer.mainProgram();
        const MainShaderUniforms& uniforms = renderer.mainUniforms();
        const ShadowPass&         shadows  = renderer.shadowPass();
        if (shadows.depthTexture() == 0 ||
            textureBoundToUnit(gl, TextureStateManager::kShadowMapUnit) != shadows.depthTexture() ||
            uniformInt(gl, program, uniforms.shadowMap) != TextureStateManager::kShadowMapUnit)
        {
            return ::testing::AssertionFailure() << "the shadow map is not on unit 2";
        }
        if (shadows.state().hasShadowMap() != shadowed ||
            (uniformInt(gl, program, uniforms.shadowsEnabled) != 0) != shadowed)
        {
            return ::testing::AssertionFailure() << "shadows are not " << (shadowed ? "on" : "off");
        }
        const int   lightIndex = shadowed ? 0 : SceneLightingUniforms::kNoShadowLight;
        const float strength   = shadowed ? ShadowPassState::kShadowStrength : 0.0F;
        if (uniformInt(gl, program, uniforms.shadowLightIndex) != lightIndex ||
            uniformFloat(gl, program, uniforms.shadowStrength) != strength)
        {
            return ::testing::AssertionFailure() << "not the shadow's light and strength";
        }
        if (uniformFloats(gl, program, uniforms.lightSpaceMatrix, 16) !=
            floatsOf(shadows.state().lightSpaceMatrix()))
        {
            return ::testing::AssertionFailure() << "not the shadow's light-space matrix";
        }
        return ::testing::AssertionSuccess();
    }

    /// Whether @p renderer's last frame ran the ambient occlusion over the scene target's colour
    /// texture and gave its output to the outline (RealisticRenderer.java:301-306: currentTexture
    /// the occlusion's output).
    [[nodiscard]] static ::testing::AssertionResult fedTheOutlineWithTheOcclusion(
        const RealisticRenderer& renderer)
    {
        const RealisticRenderer::PostProcessingChain& chain = renderer.lastPostProcessingChain();
        const GLuint occlusion = renderer.ambientOcclusionPass().outputTexture();
        if (chain.ambientOcclusionInput == 0 ||
            chain.ambientOcclusionInput != renderer.sceneTarget().colorTexture())
        {
            return ::testing::AssertionFailure()
                   << "the occlusion took texture " << chain.ambientOcclusionInput;
        }
        if (occlusion == 0 || chain.outlineInput != occlusion)
        {
            return ::testing::AssertionFailure()
                   << "the outline took texture " << chain.outlineInput << ", not " << occlusion;
        }
        return ::testing::AssertionSuccess();
    }

    /// Makes OpenGL report GL_INVALID_ENUM (a capability it does not know enabled).
    void raiseInvalidEnum() const { functions().glEnable(kNoCapability); }

    /// Makes OpenGL report GL_INVALID_FRAMEBUFFER_OPERATION (a clear of a framebuffer without an
    /// attachment, as a native window's default framebuffer that is not set up yet gives), the
    /// framebuffer binding given back.
    void raiseInvalidFramebufferOperation() const
    {
        const GLint previous    = integerState(GL_FRAMEBUFFER_BINDING);
        GLuint      framebuffer = 0;
        functions().glGenFramebuffers(1, &framebuffer);
        functions().glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        functions().glClear(GL_COLOR_BUFFER_BIT);
        functions().glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previous));
        functions().glDeleteFramebuffers(1, &framebuffer);
    }

    /// Leaves the error @p error pending, as @p raise makes OpenGL report it (checked once first).
    template <class Raise>
    void leavePending(GLenum error, Raise raise) const
    {
        raise();
        ASSERT_EQ(takeErrors(), std::vector<GLenum>{error});
        raise();
    }

    /// The renderer's targets of @p size.
    static void expectSize(const RealisticRenderer& renderer, QSize size, const std::string& when)
    {
        EXPECT_TRUE(targetsOfSize(renderer, size)) << when;
    }
};

TEST_F(RealisticRendererOpenGl, DrawsEachModeWhereTheCpuProjectsTheScene)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    const std::unique_ptr<RealisticRenderer>  renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    EXPECT_EQ(renderer->sceneSampleCount(), 0);
    expectSceneFrame(*renderer, scene, RenderMode::XRAY);
    expectSceneFrame(*renderer, scene, RenderMode::UNFINISHED);
    // The class defaults' built-in textures, uploaded at their first bind.
    EXPECT_GT(renderer->decalTextures().size(), 0U);
    EXPECT_GT(renderer->unfinishedMaterials().size(), 0U);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    EXPECT_EQ(renderer->meshes().size(), renderer->meshes().uploadCount());
    renderer->release();
    expectNoError("after the renderer was released");
}

TEST_F(RealisticRendererOpenGl, OutlinesTheSelectionFivePixelsAroundIt)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    const std::unique_ptr<RealisticRenderer>  renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    scene.selectBodyTube();
    ASSERT_GT(scene.selectedObjects(), 0U);
    expectOutlinedFrame(*renderer, scene, RenderMode::FINISHED);
    expectOutlinedFrame(*renderer, scene, RenderMode::XRAY);
    renderer->release();
}

TEST_F(RealisticRendererOpenGl, SkipsTheOutlineWhileAnInteractionReducesTheEffects)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    const std::unique_ptr<RealisticRenderer>  renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    scene.selectBodyTube();
    scene.config().getQuality().setReduceEffectsDuringInteraction(true);
    scene.setInteraction(true);
    const FrameCoverage coverage = renderFrame(*renderer, scene, "interacting");
    const FramePlan*    plan     = lastPlanOf(*renderer);
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(plan->reducesInteractionEffects());
    EXPECT_FALSE(plan->runs(PassKind::OUTLINE));
    // FXAA does not pause.
    EXPECT_TRUE(plan->runs(PassKind::FXAA));
    expectDrawnWithin(coverage, scene.projectedPixels(), "interacting");

    // Without FXAA either, the scene's own colour texture is the frame.
    scene.config().getQuality().setFxaaEnabled(false);
    expectDrawnWithin(renderFrame(*renderer, scene, "interacting, no FXAA"),
                      scene.projectedPixels(), "interacting, no FXAA");
    const FramePlan* withoutFxaa = lastPlanOf(*renderer);
    ASSERT_NE(withoutFxaa, nullptr);
    EXPECT_FALSE(withoutFxaa->runs(PassKind::FXAA));
    EXPECT_EQ(renderer->resolvedTexture(), renderer->sceneTarget().colorTexture());
    renderer->release();
}

TEST_F(RealisticRendererOpenGl, DrawsTheDesignsCaretsWhereTheBillboardsGo)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    const std::unique_ptr<RealisticRenderer>  renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    // The carets alone: the camera stays fitted to the rocket.
    scene.removeRocketObjects();

    // No positions from the design view: nothing to draw.
    const FrameCoverage none = renderFrame(*renderer, scene, "no positions");
    EXPECT_TRUE(none.uniform);
    EXPECT_EQ(renderer->caretsPass().lastDrawCount(), 0U);

    // The design's CG and CP, on a display that scales by 1.5.
    scene.showDesignCarets();
    scene.setDisplayScale(1.5F);
    const FrameCoverage carets = renderFrame(*renderer, scene, "carets");
    EXPECT_EQ(renderer->caretsPass().lastDrawCount(), 2U);
    EXPECT_EQ(renderer->caretsState().fixedScaleFactor(), 31.5F);
    expectDrawnWithin(
        carets,
        projectedCaretPixels(renderer->caretsState(), scene.config().getVisualEffects(),
                             scene.orchestrator().getRocketRotation(),
                             scene.orchestrator().getCamera(), scene.size()),
        "carets");

    // "Scale carets with view" (View settings' Advanced tab): the carets' size follows the zoom
    // (billboard_vertex.glsl's scaleWithView), which the CPU's projection follows too.
    scene.config().getVisualEffects().setCaretScaleWithView(true);
    const FrameCoverage scaled = renderFrame(*renderer, scene, "scaled with the view");
    EXPECT_EQ(renderer->caretsPass().lastDrawCount(), 2U);
    const QRect scaledCarets = projectedCaretPixels(
        renderer->caretsState(), scene.config().getVisualEffects(),
        scene.orchestrator().getRocketRotation(), scene.orchestrator().getCamera(), scene.size());
    EXPECT_NE(scaledCarets, projectedCaretPixels(renderer->caretsState(), VisualEffectsSettings{},
                                                 scene.orchestrator().getRocketRotation(),
                                                 scene.orchestrator().getCamera(), scene.size()));
    expectDrawnWithin(scaled, scaledCarets, "scaled with the view");
    scene.config().getVisualEffects().setCaretScaleWithView(false);

    // "Show CG/CP" off.
    scene.config().getVisualEffects().setCaretsVisible(false);
    const FrameCoverage hidden = renderFrame(*renderer, scene, "hidden");
    const FramePlan*    plan   = lastPlanOf(*renderer);
    ASSERT_NE(plan, nullptr);
    EXPECT_FALSE(plan->runs(PassKind::CARETS));
    EXPECT_TRUE(hidden.uniform);
    renderer->release();
}

TEST_F(RealisticRendererOpenGl, TheOriginAxesComeAndGoWithTheirSetting)
{
    // The GL half of RocketMeshBuilderTest.rebuildingOriginAxesRemovesOnlyTaggedAxesAndCleansTheir
    // Resources: the axes' one arrow mesh uploaded at their first frame and released at the first
    // frame after rebuildOriginAxes() took them away (Java's cleanup() of each axis), the rocket's
    // meshes kept.
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    const std::unique_ptr<RealisticRenderer>  renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    const std::size_t rocketMeshes = renderer->meshes().size();
    const std::size_t uploads      = renderer->meshes().uploadCount();

    scene.showOriginAxes(true);
    // Drawn on top of the rocket in their own depth buffer (in "3D Figure" yellow, as every object
    // of no component), where the CPU projects them with the rocket.
    expectAxesFrame(*renderer, scene, RenderMode::FINISHED);
    expectAxesFrame(*renderer, scene, RenderMode::XRAY);
    EXPECT_EQ(renderer->meshes().size(), rocketMeshes + 1);
    EXPECT_EQ(renderer->meshes().uploadCount(), uploads + 1);

    scene.showOriginAxes(false);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    const FramePlan* plan = lastPlanOf(*renderer);
    ASSERT_NE(plan, nullptr);
    EXPECT_FALSE(plan->runs(PassKind::ORIGIN_AXES));
    EXPECT_EQ(renderer->meshes().size(), rocketMeshes);
    EXPECT_EQ(renderer->meshes().uploadCount(), uploads + 1);
    renderer->release();
    expectNoError("after the renderer was released");
}

TEST_F(RealisticRendererOpenGl, DrawsTheLightsVisualizerOnTopAndTheRotationPivotMarker)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    const std::unique_ptr<RealisticRenderer>  renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);

    // The sun, its ray and glyph without the depth test, over the rocket; their meshes uploaded.
    scene.showLightVisualizers(true);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    const FramePlan* plan = lastPlanOf(*renderer);
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(plan->pass(PassKind::ON_TOP_OPAQUE).draws.size(), LightVisualizer::kDirectionalParts);
    EXPECT_FALSE(plan->runs(PassKind::POINT_OF_INTEREST));
    EXPECT_EQ(renderer->pointOfInterestPass().framesRendered(), 0U);

    // The pivot marker, at the rocket's pivot, then at the camera's look-at point; the light's
    // drag moves the visualizer's parts.
    scene.config().getVisualEffects().setCameraPointOfInterestVisible(true);
    expectSceneFrame(*renderer, scene, RenderMode::UNFINISHED);
    EXPECT_EQ(renderer->pointOfInterestPass().framesRendered(), 1U);
    scene.config().getVisualEffects().setRotateRocketOnDrag(false);
    scene.dragTheLight(60.0F, -30.0F);
    expectSceneFrame(*renderer, scene, RenderMode::XRAY);
    EXPECT_EQ(renderer->pointOfInterestPass().framesRendered(), 2U);

    // Hidden: the parts' meshes released at the next frame.
    scene.showLightVisualizers(false);
    scene.config().getVisualEffects().setCameraPointOfInterestVisible(false);
    const std::size_t meshes = renderer->meshes().size();
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    EXPECT_LT(renderer->meshes().size(), meshes);
    EXPECT_EQ(renderer->pointOfInterestPass().framesRendered(), 2U);
    renderer->release();
    expectNoError("after the renderer was released");
}

TEST_F(RealisticRendererOpenGl, ResolvesItsMultisampledSceneAsTheQualityAndTheGpuAllow)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    // MEDIUM: 2 samples (LOW has none).
    scene.config().getQuality().setQuality(RenderQuality::MEDIUM);
    std::unique_ptr<RealisticRenderer> renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    EXPECT_EQ(renderer->sceneSampleCount(), clampedSamples(2));
    RecordProperty("gl_scene_samples", renderer->sceneSampleCount());
    expectSceneFrame(*renderer, scene, RenderMode::XRAY);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);

    // The Graphics page's MSAA box off: the target made again without samples.
    scene.config().getQuality().setMsaaEnabled(false);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    EXPECT_EQ(renderer->sceneSampleCount(), 0);
    renderer->release();

    // HIGH asks for 4, of which a constrained GPU gets 2.
    scene.config().getQuality().setMsaaEnabled(true);
    scene.config().getQuality().setQuality(RenderQuality::HIGH);
    renderer = makeRenderer(*lookup, scene, true);
    ASSERT_NE(renderer, nullptr);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    EXPECT_EQ(renderer->sceneSampleCount(), clampedSamples(2));
    renderer->release();
}

TEST_F(RealisticRendererOpenGl, FollowsTheFramesSize)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    const std::unique_ptr<RealisticRenderer>  renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    expectSize(*renderer, kFrameSize, "made");

    // A frame of another size: every target made again first.
    scene.resize(QSize(200, 100));
    expectSceneFrame(*renderer, scene, RenderMode::UNFINISHED);
    expectSize(*renderer, QSize(200, 100), "a frame of 200 x 100");

    // The host's resize, and back to the frame's size at the next frame.
    ASSERT_TRUE(renderer->resize(120, 90).has_value());
    expectSize(*renderer, QSize(120, 90), "resized to 120 x 90");
    expectSceneFrame(*renderer, scene, RenderMode::XRAY);
    expectSize(*renderer, QSize(200, 100), "the next frame");
    renderer->release();
}

TEST_F(RealisticRendererOpenGl, DrawsShadowsAndAmbientOcclusionWhenTheQualityHasThem)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    const std::unique_ptr<RealisticRenderer>  renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    // Off by default: the map is made all the same, bound on unit 2 without a shadow.
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    EXPECT_EQ(renderer->shadowPass().mapsDrawn(), 0U);
    EXPECT_EQ(renderer->ambientOcclusionPass().framesRendered(), 0U);
    EXPECT_TRUE(boundTheShadowMap(*renderer, false));

    // Shadows, ambient occlusion and the rotation pivot marker.
    scene.config().getQuality().setShadowsEnabled(true);
    scene.config().getQuality().setAmbientOcclusionEnabled(true);
    scene.config().getVisualEffects().setCameraPointOfInterestVisible(true);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    const FramePlan* plan = lastPlanOf(*renderer);
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(plan->runs(PassKind::SHADOWS));
    EXPECT_FALSE(plan->pass(PassKind::SHADOWS).draws.empty());
    EXPECT_TRUE(plan->runs(PassKind::AMBIENT_OCCLUSION));
    EXPECT_TRUE(plan->runs(PassKind::POINT_OF_INTEREST));
    EXPECT_EQ(renderer->pointOfInterestPass().framesRendered(), 1U);
    EXPECT_EQ(renderer->shadowPass().mapsDrawn(), 1U);
    EXPECT_EQ(renderer->shadowPass().state().quality(), RenderQuality::LOW);
    EXPECT_EQ(renderer->ambientOcclusionPass().framesRendered(), 1U);
    EXPECT_TRUE(boundTheShadowMap(*renderer, true));
    // In the chain (RealisticRenderer.java:301-306): over the scene's colour, its output the
    // outline's input.
    EXPECT_TRUE(plan->runs(PassKind::OUTLINE));
    EXPECT_TRUE(fedTheOutlineWithTheOcclusion(*renderer));

    // Nothing the map depends on changed: kept; the occlusion is drawn at every frame.
    expectSceneFrame(*renderer, scene, RenderMode::XRAY);
    expectSceneFrame(*renderer, scene, RenderMode::UNFINISHED);
    EXPECT_EQ(renderer->shadowPass().mapsDrawn(), 1U);
    EXPECT_EQ(renderer->ambientOcclusionPass().framesRendered(), 3U);
    EXPECT_TRUE(boundTheShadowMap(*renderer, true));

    // A new quality: the map drawn again (the same size, 1024, at MEDIUM).
    scene.config().getQuality().setQuality(RenderQuality::MEDIUM);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    EXPECT_EQ(renderer->shadowPass().mapsDrawn(), 2U);
    EXPECT_EQ(renderer->shadowPass().state().shadowMapSize(), ShadowPassState::kMinShadowMapSize);
    renderer->release();
    expectNoError("after the renderer was released");
}

TEST_F(RealisticRendererOpenGl, ShadowsAndAmbientOcclusionPauseWhileAnInteractionReducesTheEffects)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    scene.config().getQuality().setShadowsEnabled(true);
    scene.config().getQuality().setAmbientOcclusionEnabled(true);
    scene.config().getQuality().setReduceEffectsDuringInteraction(true);
    const std::unique_ptr<RealisticRenderer> renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    EXPECT_EQ(renderer->shadowPass().mapsDrawn(), 1U);
    EXPECT_EQ(renderer->ambientOcclusionPass().framesRendered(), 1U);

    // Dragging: neither runs, the map stays on unit 2 without a shadow.
    scene.setInteraction(true);
    const FrameCoverage coverage = renderFrame(*renderer, scene, "interacting");
    const FramePlan*    plan     = lastPlanOf(*renderer);
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(plan->reducesInteractionEffects());
    EXPECT_FALSE(plan->runs(PassKind::SHADOWS));
    EXPECT_FALSE(plan->runs(PassKind::AMBIENT_OCCLUSION));
    EXPECT_EQ(renderer->shadowPass().mapsDrawn(), 1U);
    EXPECT_EQ(renderer->ambientOcclusionPass().framesRendered(), 1U);
    EXPECT_TRUE(boundTheShadowMap(*renderer, false));
    // Out of the chain: FXAA (which does not pause) takes the scene's colour.
    const RealisticRenderer::PostProcessingChain& paused = renderer->lastPostProcessingChain();
    EXPECT_EQ(paused.ambientOcclusionInput, 0U);
    EXPECT_TRUE(plan->runs(PassKind::FXAA));
    EXPECT_EQ(paused.fxaaInput, renderer->sceneTarget().colorTexture());
    expectDrawnWithin(coverage, scene.projectedPixels(), "interacting");

    // The first idle frame makes the map again.
    scene.setInteraction(false);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    EXPECT_EQ(renderer->shadowPass().mapsDrawn(), 2U);
    EXPECT_EQ(renderer->ambientOcclusionPass().framesRendered(), 2U);
    EXPECT_TRUE(boundTheShadowMap(*renderer, true));
    EXPECT_TRUE(fedTheOutlineWithTheOcclusion(*renderer));

    // Without the preference, an interaction pauses nothing.
    scene.config().getQuality().setReduceEffectsDuringInteraction(false);
    scene.setInteraction(true);
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    EXPECT_EQ(renderer->ambientOcclusionPass().framesRendered(), 3U);
    EXPECT_TRUE(boundTheShadowMap(*renderer, true));
    renderer->release();
}

TEST_F(RealisticRendererOpenGl, ASecondRendererKeepsItsShadowMapWhenTheFirstIsReleased)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    scene.config().getQuality().setShadowsEnabled(true);
    scene.config().getQuality().setAmbientOcclusionEnabled(true);
    const std::unique_ptr<RealisticRenderer> first = makeRenderer(*lookup, scene);
    ASSERT_NE(first, nullptr);
    expectSceneFrame(*first, scene, RenderMode::FINISHED);
    const std::unique_ptr<RealisticRenderer> second = makeRenderer(*lookup, scene);
    ASSERT_NE(second, nullptr);
    expectSceneFrame(*second, scene, RenderMode::FINISHED);
    EXPECT_NE(second->shadowPass().depthTexture(), first->shadowPass().depthTexture());

    first->release();
    EXPECT_EQ(first->shadowPass().framebuffer(), 0U);
    EXPECT_EQ(first->shadowPass().depthTexture(), 0U);
    EXPECT_EQ(first->ambientOcclusionPass().outputTexture(), 0U);
    expectNoError("after the first renderer was released");

    // The second's map is its own: kept, still on unit 2 with the shadow.
    expectSceneFrame(*second, scene, RenderMode::UNFINISHED);
    EXPECT_EQ(second->shadowPass().mapsDrawn(), 1U);
    EXPECT_EQ(second->ambientOcclusionPass().framesRendered(), 2U);
    EXPECT_TRUE(boundTheShadowMap(*second, true));
    second->release();
    expectNoError("after the second renderer was released");
}

TEST_F(RealisticRendererOpenGl, TheShadowMapIsAtMost2048OnAConstrainedGpu)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    scene.config().getQuality().setQuality(RenderQuality::HIGH);
    // A frame 1500 pixels wide at HIGH: a map of 2100 pixels, 2048 on a constrained GPU (O-M6-19);
    // the renderer is only made (no frame of that size is drawn).
    scene.resize(QSize(1500, 8));
    std::unique_ptr<RealisticRenderer> renderer = makeRenderer(*lookup, scene, true);
    ASSERT_NE(renderer, nullptr);
    EXPECT_EQ(renderer->shadowPass().state().shadowMapSize(),
              GpuMemoryProfile::kConstrainedMaxShadowMapSize);
    const GLint format = textureInternalFormat(renderer->shadowPass().depthTexture());
    EXPECT_TRUE(format == GL_DEPTH_COMPONENT24 || format == GL_DEPTH_COMPONENT32) << format;
    renderer->release();
    renderer = makeRenderer(*lookup, scene, false);
    ASSERT_NE(renderer, nullptr);
    EXPECT_EQ(renderer->shadowPass().state().shadowMapSize(), 2100);
    renderer->release();
    expectNoError("after the renderers were released");
}

TEST_F(RealisticRendererOpenGl, AnErrorLeftBeforeAFrameFailsItButTheTransientOneGoes)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    const std::unique_ptr<RealisticRenderer>  renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    scene.config().getDisplay().setMode(RenderMode::UNFINISHED);
    expectSceneFrame(*renderer, scene, RenderMode::UNFINISHED);

    // An error something left before the frame: not blamed on the frame's uploads or targets, the
    // frame's own error (GLErrors.beginResourceCreation()), named "before" it.
    leavePending(GL_INVALID_ENUM, [this] { raiseInvalidEnum(); });
    const QOpenGLFramebufferObject presented(scene.size());
    const Result<void>             failed = renderer->render(scene.input(), presented.handle());
    ASSERT_FALSE(failed.has_value());
    EXPECT_NE(failed.error().message.find("before 3D view frame"), std::string::npos)
        << failed.error().message;
    EXPECT_NE(failed.error().message.find("GL_INVALID_ENUM"), std::string::npos)
        << failed.error().message;
    EXPECT_EQ(renderer->resolvedTexture(), 0U);
    expectNoError("after the failed frame");

    // The flags were cleared: the next frame draws.
    expectSceneFrame(*renderer, scene, RenderMode::UNFINISHED);

    // A native window's transient GL_INVALID_FRAMEBUFFER_OPERATION alone goes.
    leavePending(GL_INVALID_FRAMEBUFFER_OPERATION, [this] { raiseInvalidFramebufferOperation(); });
    expectSceneFrame(*renderer, scene, RenderMode::FINISHED);
    renderer->release();
}

TEST_F(RealisticRendererOpenGl, ReleasesEverythingAndAnotherRendererOfTheContextDraws)
{
    const std::unique_ptr<DecalTextureLookup> lookup = makeLookup();
    RendererScene                             scene(lookup->loadCheck());
    const std::unique_ptr<RealisticRenderer>  first = makeRenderer(*lookup, scene);
    ASSERT_NE(first, nullptr);
    expectSceneFrame(*first, scene, RenderMode::UNFINISHED);

    // A second renderer of the same context and lookup (another view's), alive with the first.
    const std::unique_ptr<RealisticRenderer> second = makeRenderer(*lookup, scene);
    ASSERT_NE(second, nullptr);
    expectSceneFrame(*second, scene, RenderMode::UNFINISHED);
    expectSceneFrame(*first, scene, RenderMode::FINISHED);

    first->release();
    EXPECT_TRUE(first->isReleased());
    EXPECT_EQ(first->resolvedTexture(), 0U);
    EXPECT_EQ(first->resolvedFramebuffer(), 0U);
    EXPECT_EQ(first->mainProgram().programId(), 0U);
    EXPECT_EQ(first->meshes().size(), 0U);
    EXPECT_EQ(first->decalTextures().size(), 0U);
    EXPECT_EQ(first->unfinishedMaterials().size(), 0U);
    EXPECT_EQ(first->outlinePass().maskFramebuffer(), 0U);
    EXPECT_EQ(first->fxaaPass().outputTexture(), 0U);
    EXPECT_EQ(first->caretsPass().program().programId(), 0U);
    EXPECT_EQ(first->geometryPass().transparency().framebuffer(), 0U);
    EXPECT_EQ(first->shadowPass().framebuffer(), 0U);
    EXPECT_EQ(first->shadowPass().depthTexture(), 0U);
    EXPECT_EQ(first->shadowPass().program().programId(), 0U);
    EXPECT_EQ(first->ambientOcclusionPass().outputTexture(), 0U);
    EXPECT_EQ(first->ambientOcclusionPass().program().programId(), 0U);
    first->release();
    expectNoError("after the first renderer was released");

    // The second draws on, its objects its own.
    expectSceneFrame(*second, scene, RenderMode::XRAY);
    second->release();
    expectNoError("after the second renderer was released");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
