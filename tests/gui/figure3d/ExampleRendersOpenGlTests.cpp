// The example renders (gui.opengl; Milestone 6 run 3's exit, plan 13.6 E3's renders): each of
// OpenRocket's sixteen example designs (data/examples, loaded as the exit suites load them:
// exit/OpenDesigns.h, then settled as a design window's 2D view leaves it), its scene made as the
// 3D host makes it (RocketMeshBuilder's snapshot and objects with the texture lookup of the
// design's images and the built-in ones, Scene3DOrchestrator's fit), drawn by RealisticRenderer at
// LOW quality into a small frame in "3D Figure", "3D Unfinished" and "3D Finished"; one at MEDIUM
// with multisampling (its samples clamped to the context's GL_MAX_SAMPLES), and one with a
// selection (the outline) and the design's carets; three with shadows and ambient occlusion on, and
// with both paused while an interaction reduces the effects. Structural checks (no OpenGL error,
// complete framebuffers, the plan of the scene's objects and its passes, FXAA run when the plan
// runs it, the scene target's samples, the texture of every textured object drawn uploaded and no
// upload failed) and, of each frame, only what U-M6-4 allows (FrameCoverage): each frame is drawn
// twice, on an opaque black and an opaque white background (a design's black paint is the black
// background's colour, its white paint the white's), neither is uniformly its background, and the
// union of their drawn bounding boxes lies within +-2 pixels of the CPU's projection of the scene's
// objects: the pixels whose samples (the centre, or the multisampled target's samples) their
// triangles cover (projectedCoveredPixels(), so that a sharp tip that covers none near its end
// does not count; llvmpipe: every edge within 1 pixel, FXAA's), widened by the outline's 5 pixels
// around the selection and by the carets' billboards where they are drawn (the shadows and the
// occlusion only darken what is drawn: the same projection).

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <iterator>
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
#include "OpenGlTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/LightVisualizer.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/RocketSceneSnapshot.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/figure3d/CameraPointOfInterestPass.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"
#include "QtRocket/gui/figure3d/RealisticRenderer.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/AutomaticDimensions.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "RendererTestSupport.h"
#include "exit/OpenDesigns.h"

namespace QtRocket::Gui::Test
{

namespace
{

using PassKind = FramePlan::PassKind;

/// The frame: a few hundred pixels, twice as wide as high (a rocket is long).
constexpr QSize kFrameSize(320, 160);
/// A background a frame is drawn on: opaque black or opaque white, exact in every encoding
/// (FrameCoverage).
struct Background
{
    /// Its name in a failure.
    std::string_view name;
    /// Its channels (0 or 1), linear and sRGB alike.
    float channel{0.0F};
    /// The pixel it gives.
    QRgb pixel{0};
};
/// The two backgrounds of every frame.
constexpr std::array<Background, 2> kBackgrounds{
    Background{.name = "black", .channel = 0.0F, .pixel = qRgba(0, 0, 0, 255)},
    Background{.name = "white", .channel = 1.0F, .pixel = qRgba(255, 255, 255, 255)}};
/// The tolerance of a drawn box (FrameCoverage: the rasteriser, multisampling and FXAA).
constexpr int kTolerance = 2;

/// The camera's pan in window pixels that moves the rocket away from the frame's centre, where the
/// pivot marker stays while "Rotate rocket when dragging" is off.
constexpr float kPivotPan = 50.0F;
/// The outline's width (OutlinePass::kSelectionOutlineWidth).
constexpr int kOutlineWidth = 5;
/// The three modes, in the view selector's order.
constexpr std::array<RenderMode, 3> kModes{RenderMode::XRAY, RenderMode::UNFINISHED,
                                           RenderMode::FINISHED};

/// A GPU's memory profile, injected (O-M6-19): llvmpipe's own is constrained or not by chance.
[[nodiscard]] GpuMemoryProfile unconstrainedProfile()
{
    return {false, QStringLiteral("test"), QStringLiteral("test"), QStringLiteral("test"),
            QStringLiteral("test")};
}

/// The name of @p mode in a failure.
[[nodiscard]] std::string_view modeName(RenderMode mode)
{
    switch (mode)
    {
        case RenderMode::FINISHED:
            return "3D Finished";
        case RenderMode::UNFINISHED:
            return "3D Unfinished";
        case RenderMode::XRAY:
            return "3D Figure";
    }
    return "?";
}

/// The sixteen example designs (data/examples), in the open-design list's order.
[[nodiscard]] std::vector<OpenDesign> exampleRenderDesigns()
{
    std::vector<OpenDesign> examples;
    std::ranges::copy_if(openDesigns(), std::back_inserter(examples), [](const OpenDesign& design) {
        return design.source == OpenDesignSource::EXAMPLE;
    });
    return examples;
}

/// The example named @p name of exampleRenderDesigns(), or null after a test failure.
[[nodiscard]] const OpenDesign* exampleNamed(std::string_view name)
{
    const OpenDesign* const design = findOpenDesign(name);
    if (design == nullptr || design->source != OpenDesignSource::EXAMPLE)
    {
        ADD_FAILURE() << "no example " << name;
        return nullptr;
    }
    return design;
}

/// @p design loaded as the exit suites load it (loadOpenDesign()), its automatic dimensions then
/// settled (settleAutomaticDimensions()): as a design window leaves them before its first switch to
/// 3D (its 2D figure, its tree and its numbers read every one), where a design read by nothing
/// else yet gives its mass objects' meshes the stale packed length of the file with the fresh
/// radius (MassObject::getLength() before getRadius(): NaN vertices in "Dual parachute
/// deployment"'s parachute; OpenRocket's MassObjectGenerator reads them alike).
[[nodiscard]] Result<LoadedOpenDesign> loadSettledDesign(const OpenDesign& design)
{
    Result<LoadedOpenDesign> loaded = loadOpenDesign(design);
    if (!loaded.has_value())
    {
        return loaded;
    }
    if (const Result<int> settled = settleAutomaticDimensions(loaded->document->getRocket());
        !settled.has_value())
    {
        return std::unexpected(settled.error());
    }
    return loaded;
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

/// Whether @p plan, of a frame in @p mode, runs the passes every such frame runs (the clear, the
/// post-processing of LOW quality and the present), and @p renderer, which drew it, ran FXAA for
/// it (@p fxaaFrames frames of FxaaPass for it: 1), chained its post-processing as the plan says
/// (chainedItsPostProcessing()) and has the texture of every textured object it drew
/// (texturesUploaded()).
[[nodiscard]] ::testing::AssertionResult planOfAFrame(const FramePlan& plan, RenderMode mode,
                                                      const RealisticRenderer& renderer,
                                                      std::size_t              fxaaFrames)
{
    if (plan.mode() != mode)
    {
        return ::testing::AssertionFailure() << "a plan in another mode";
    }
    for (const PassKind pass : {PassKind::CLEAR, PassKind::FXAA, PassKind::PRESENT})
    {
        if (!plan.runs(pass))
        {
            return ::testing::AssertionFailure() << FramePlan::passName(pass) << " does not run";
        }
    }
    if (fxaaFrames != 1)
    {
        return ::testing::AssertionFailure() << "FXAA ran " << fxaaFrames << " times for the frame";
    }
    if (const ::testing::AssertionResult chained = chainedItsPostProcessing(renderer); !chained)
    {
        return chained;
    }
    return texturesUploaded(plan, renderer.decalTextures());
}

/// Whether @p renderer's last frame outlined its @p selected objects and drew both carets.
[[nodiscard]] ::testing::AssertionResult outlinedAndDrewCarets(const RealisticRenderer& renderer,
                                                               std::size_t              selected)
{
    const std::optional<FramePlan>& plan = renderer.lastPlan();
    if (!plan.has_value())
    {
        return ::testing::AssertionFailure() << "no plan";
    }
    if (plan->pass(PassKind::OUTLINE).draws.size() != selected ||
        !renderer.outlinePass().hasSelection())
    {
        return ::testing::AssertionFailure()
               << "the outline draws " << plan->pass(PassKind::OUTLINE).draws.size()
               << " objects, of " << selected << " selected";
    }
    if (!plan->runs(PassKind::CARETS) || renderer.caretsPass().lastDrawCount() != 2)
    {
        return ::testing::AssertionFailure()
               << "the carets' pass drew " << renderer.caretsPass().lastDrawCount() << " carets";
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p renderer's last frame drew the three origin axes, the light's visualizer on top and
/// the rotation pivot marker.
[[nodiscard]] ::testing::AssertionResult drewTheVisualEffects(const RealisticRenderer& renderer)
{
    const std::optional<FramePlan>& plan = renderer.lastPlan();
    if (!plan.has_value())
    {
        return ::testing::AssertionFailure() << "no plan";
    }
    if (plan->pass(PassKind::ORIGIN_AXES).draws.size() != 3)
    {
        return ::testing::AssertionFailure() << "not the three origin axes";
    }
    if (plan->pass(PassKind::ON_TOP_OPAQUE).draws.size() != LightVisualizer::kDirectionalParts)
    {
        return ::testing::AssertionFailure() << "not the visualizer's parts on top";
    }
    if (!plan->runs(PassKind::POINT_OF_INTEREST))
    {
        return ::testing::AssertionFailure() << "no pivot marker";
    }
    return ::testing::AssertionSuccess();
}

/// The scene the 3D host holds of a design (View3D's createScene()): the orchestrator of the
/// frame's size over the design's rocket and the application's preferences (the configuration of
/// the design's 3D settings, at the quality asked), the objects of the rocket's snapshot made with
/// the surface's texture check, the camera fitted to the rocket; the view's selection, the
/// design's carets.
class ExampleScene
{
public:
    ExampleScene(const OpenRocketDocument& document, const Preferences& preferences,
                 const Material3DFactory::TextureLoadCheck& loads, RenderQuality quality)
      : m_document(&document),
        m_preferences(&preferences),
        m_orchestrator(document.getRocket(), preferences, kFrameSize.width(), kFrameSize.height(),
                       kFrameSize.width(), kFrameSize.height())
    {
        RenderingConfiguration& config = m_orchestrator.getRenderingConfiguration();
        config.getQuality().setQuality(quality);
        const RocketSceneSnapshot snapshot =
            RocketMeshBuilder::buildSnapshot(document.getRocket(), config);
        m_orchestrator.replaceRocketObjects(
            RocketMeshBuilder::prepareSnapshot(snapshot, config, loads));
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

    /// Selects the objects of the component @p componentId (the tree's selection in the view).
    void select(const Uuid& componentId)
    {
        m_selection.setComponents(m_orchestrator.getObjects(),
                                  std::span<const Uuid>(&componentId, 1));
    }

    /// The design view's carets: the CG and the CP at @p cgFraction and @p cpFraction of the
    /// rocket's length, on the axis.
    void showCarets(double cgFraction, double cpFraction)
    {
        const double length = m_document->getRocket().getLength();
        m_carets =
            RealisticRenderer::DesignCarets{.cg = Coordinate(cgFraction * length, 0.0, 0.0, 0.05),
                                            .cp = Coordinate(cpFraction * length, 0.0, 0.0, 2.0),
                                            .length = length};
    }

    /// Whether the user is interacting (the frame's interactionMode).
    void setInteraction(bool interaction) noexcept { m_interaction = interaction; }

    /// The frame's input on @p background, as the 3D host gives it.
    [[nodiscard]] RealisticRenderer::FrameInput input(const Background& background) const
    {
        return RealisticRenderer::FrameInput{
            .objects       = m_orchestrator.getObjects(),
            .selection     = &m_selection,
            .configuration = &m_orchestrator.getRenderingConfiguration(),
            .frame = FramePlan::Frame{.framebufferWidth  = kFrameSize.width(),
                                      .framebufferHeight = kFrameSize.height(),
                                      .background = Vector4f(background.channel, background.channel,
                                                             background.channel, 1.0F),
                                      .renderBackground = true,
                                      .interactionMode  = m_interaction},
            .preferences  = m_preferences,
            .camera       = &m_orchestrator.getCamera(),
            .rotation     = &m_orchestrator.getRocketRotation(),
            .lights       = &m_orchestrator.getLightModel(),
            .carets       = m_carets,
            .displayScale = 1.0F};
    }

    /// The pixels whose @p samples the CPU projects the scene's objects' triangles over.
    [[nodiscard]] QRect projectedPixels(std::span<const QPointF> samples = kPixelCentre) const
    {
        return projectedCoveredPixels(m_orchestrator.getObjects(), m_orchestrator.getCamera(),
                                      kFrameSize, samples);
    }

    /// View settings' Advanced tab's "Show origin axes", "Show light visualizers" and "Show
    /// rotation pivot" on, as the 3D view follows them: the axes made again
    /// (RocketMeshBuilder::rebuildOriginAxes()), the light's visualizer's parts made.
    void showVisualEffects()
    {
        VisualEffectsSettings& effects = config().getVisualEffects();
        effects.setOriginAxesVisible(true);
        effects.setLightVisualizersVisible(true);
        effects.setCameraPointOfInterestVisible(true);
        RocketMeshBuilder::rebuildOriginAxes(m_orchestrator, config(), true, true);
        m_orchestrator.getLightModel().setVisualizersVisible(true);
    }

    /// The camera panned by (@p dx, @p dy) window pixels (the middle button's drag,
    /// CameraController::handlePan()): the rocket moves in the frame, the camera's look-at point
    /// stays at its centre.
    void panCamera(float dx, float dy)
    {
        m_orchestrator.getCameraController().handlePan(dx, dy, kFrameSize.width(),
                                                       kFrameSize.height());
        m_orchestrator.update();
    }

    /// The camera fitted to the rocket again (as made).
    void fitTheCamera()
    {
        m_orchestrator.focusOnRocket();
        m_orchestrator.update();
    }

    /// The pixels the CPU projects the rotation pivot marker onto (CameraPointOfInterestPass).
    [[nodiscard]] QRect projectedMarkerPixels() const
    {
        return projectedPointOfInterestPixels(
            CameraPointOfInterestPass::markerPosition(
                m_orchestrator.getRenderingConfiguration().getVisualEffects(),
                m_orchestrator.getRocketRotation(), m_orchestrator.getCamera()),
            m_orchestrator.getCamera(), kFrameSize);
    }

    /// The pixel centres the CPU projects the selected objects' triangles over.
    [[nodiscard]] QRect projectedSelectionPixels() const
    {
        std::vector<SceneObject> selected;
        std::ranges::copy_if(
            m_orchestrator.getObjects(), std::back_inserter(selected),
            [this](const SceneObject& object) { return m_selection.isSelected(object); });
        return projectedCoveredPixels(selected, m_orchestrator.getCamera(), kFrameSize);
    }

    /// The number of selected objects.
    [[nodiscard]] std::size_t selectedObjects() const
    {
        return static_cast<std::size_t>(std::ranges::count_if(
            m_orchestrator.getObjects(),
            [this](const SceneObject& object) { return m_selection.isSelected(object); }));
    }

private:
    const OpenRocketDocument*       m_document;
    const Preferences*              m_preferences;
    Scene3DOrchestrator             m_orchestrator;
    SceneSelection                  m_selection;
    RealisticRenderer::DesignCarets m_carets;
    bool                            m_interaction = false;
};

/// The fixture: the gl suites' own, with an example loaded, its scene and its renderer.
class ExampleRendersOpenGl : public OpenGlTest
{
protected:
    /// The texture lookup of @p document's images and the built-in ones (the surface's), for this
    /// context's largest texture.
    [[nodiscard]] std::unique_ptr<DecalTextureLookup> makeLookup(
        const OpenRocketDocument& document) const
    {
        GlSceneState::configure(currentGlFunctions());
        return std::make_unique<DecalTextureLookup>(integerState(GL_MAX_TEXTURE_SIZE),
                                                    DecalTextureLookup::imagesOf(document));
    }

    /// The renderer of @p scene's configuration and the frame's size, or null after a test
    /// failure.
    [[nodiscard]] std::unique_ptr<RealisticRenderer> makeRenderer(DecalTextureLookup& lookup,
                                                                  ExampleScene&       scene) const
    {
        Result<std::unique_ptr<RealisticRenderer>> renderer = Gui::RealisticRenderer::create(
            currentGlFunctions(), lookup, scene.config(), kFrameSize.width(), kFrameSize.height(),
            unconstrainedProfile());
        if (!renderer.has_value())
        {
            ADD_FAILURE() << renderer.error().message;
            return nullptr;
        }
        return std::move(*renderer);
    }

    /// Whether the framebuffer object @p framebuffer is complete (its binding restored).
    [[nodiscard]] bool framebufferComplete(GLuint framebuffer) const
    {
        const GLint previous = integerState(GL_FRAMEBUFFER_BINDING);
        functions().glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        const GLenum status = functions().glCheckFramebufferStatus(GL_FRAMEBUFFER);
        functions().glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previous));
        return status == GL_FRAMEBUFFER_COMPLETE;
    }

    /// One frame of @p scene in @p mode on @p background drawn by @p renderer and presented into a
    /// framebuffer of the test's, with its structural checks: what FrameCoverage says of it (not
    /// valid after a failure, which names @p when).
    [[nodiscard]] FrameCoverage renderFrame(RealisticRenderer& renderer, ExampleScene& scene,
                                            RenderMode mode, const Background& background,
                                            const std::string& when) const
    {
        scene.config().getDisplay().setMode(mode);
        const QOpenGLFramebufferObject presented(kFrameSize);
        const std::size_t              fxaaBefore = renderer.fxaaPass().framesRendered();
        const Result<void> drawn = renderer.render(scene.input(background), presented.handle());
        if (!drawn.has_value())
        {
            ADD_FAILURE() << when << ": " << drawn.error().message;
            return {};
        }
        expectNoError(when);
        EXPECT_TRUE(framebufferComplete(renderer.resolvedFramebuffer())) << when;
        EXPECT_TRUE(framebufferComplete(presented.handle())) << when;
        EXPECT_EQ(renderer.resolvedTexture(), renderer.sceneTarget().colorTexture()) << when;
        const std::optional<FramePlan>& plan = renderer.lastPlan();
        if (!plan.has_value())
        {
            ADD_FAILURE() << when << ": no plan";
            return {};
        }
        EXPECT_TRUE(planNamesItsObjects(*plan, scene.orchestrator().getObjects())) << when;
        EXPECT_TRUE(
            planOfAFrame(*plan, mode, renderer, renderer.fxaaPass().framesRendered() - fxaaBefore))
            << when;
        return frameCoverage(readFramebuffer(presented.handle(), kFrameSize), background.pixel);
    }

    /// The frame of @p scene in @p mode drawn by @p renderer on each of kBackgrounds
    /// (renderFrame()).
    [[nodiscard]] std::array<FrameCoverage, 2> renderOnBothBackgrounds(
        RealisticRenderer& renderer, ExampleScene& scene, RenderMode mode,
        const std::string& when) const
    {
        std::array<FrameCoverage, 2> coverages;
        for (std::size_t index = 0; index < kBackgrounds.size(); ++index)
        {
            const Background& background = kBackgrounds.at(index);
            coverages.at(index) = renderFrame(renderer, scene, mode, background,
                                              when + ", on " + std::string(background.name));
        }
        return coverages;
    }

    /// Frames that draw something on both backgrounds, whose drawn boxes together lie within
    /// kTolerance of @p expected.
    static void expectDrawnWithin(const std::array<FrameCoverage, 2>& coverages,
                                  const QRect& expected, const std::string& when)
    {
        QRect drawn;
        for (std::size_t index = 0; index < coverages.size(); ++index)
        {
            const FrameCoverage& coverage = coverages.at(index);
            EXPECT_TRUE(coverage.valid) << when << ", on " << kBackgrounds.at(index).name;
            EXPECT_FALSE(coverage.uniform) << when << ", on " << kBackgrounds.at(index).name;
            drawn = drawn.united(coverage.drawnBounds);
        }
        EXPECT_TRUE(boundsWithin(drawn, expected, kTolerance)) << when;
    }

    /// @p design loaded, its scene at @p quality drawn in the three modes, each frame within
    /// kTolerance of the CPU's projection of the scene, by a renderer whose scene target has
    /// @p samples samples.
    void expectEveryModeOf(const OpenDesign& design, RenderQuality quality, int samples) const
    {
        Result<LoadedOpenDesign> loaded = loadSettledDesign(design);
        ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
        const OpenRocketDocument&                 document = *loaded->document;
        const std::unique_ptr<DecalTextureLookup> lookup   = makeLookup(document);
        ExampleScene scene(document, m_preferences, lookup->loadCheck(), quality);
        ASSERT_FALSE(scene.orchestrator().getObjects().empty());
        const std::unique_ptr<RealisticRenderer> renderer = makeRenderer(*lookup, scene);
        ASSERT_NE(renderer, nullptr);
        EXPECT_EQ(renderer->sceneSampleCount(), samples);
        // Where the scene target's samples lie in a pixel (its centre without multisampling).
        const std::vector<QPointF> sampleOffsets =
            sampleOffsetsOf(currentGlFunctions(), renderer->sceneTarget().multisampleFramebuffer(),
                            renderer->sceneSampleCount());
        for (const RenderMode mode : kModes)
        {
            const std::string when = design.name + ", " + std::string(modeName(mode));
            expectDrawnWithin(renderOnBothBackgrounds(*renderer, scene, mode, when),
                              scene.projectedPixels(sampleOffsets), when);
        }
        // The samples the frames were drawn with (each frame sets them again from its plan).
        EXPECT_EQ(renderer->sceneSampleCount(), samples) << design.name << ": after the frames";
        EXPECT_EQ(renderer->meshes().size(), renderer->meshes().uploadCount());
        renderer->release();
        expectNoError(design.name + ": after the renderer was released");
    }

    /// A frame of @p scene in @p mode with its selection and carets: the plan's outline draws the
    /// selected objects, both carets are drawn, and the frame lies within kTolerance of the CPU's
    /// projection of the scene, of the selection kOutlineWidth pixels wider and of the carets.
    void expectOutlinedWithCarets(RealisticRenderer& renderer, ExampleScene& scene,
                                  RenderMode mode) const
    {
        const std::string when = std::string(modeName(mode)) + ", selected, carets";
        const std::array<FrameCoverage, 2> coverages =
            renderOnBothBackgrounds(renderer, scene, mode, when);
        EXPECT_TRUE(outlinedAndDrewCarets(renderer, scene.selectedObjects())) << when;
        const QRect carets = projectedCaretPixels(
            renderer.caretsState(), scene.config().getVisualEffects(),
            scene.orchestrator().getRocketRotation(), scene.orchestrator().getCamera(), kFrameSize);
        expectDrawnWithin(coverages,
                          scene.projectedPixels()
                              .united(grownBy(scene.projectedSelectionPixels(), kOutlineWidth))
                              .united(carets),
                          when);
    }

    /// @p design loaded, its scene at LOW quality with shadows and ambient occlusion on drawn in
    /// the three modes (expectShadowedFrames()), then a frame while an interaction reduces the
    /// effects (expectPausedFrame()).
    void expectShadowsAndOcclusionOf(const OpenDesign& design) const
    {
        Result<LoadedOpenDesign> loaded = loadSettledDesign(design);
        ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
        const OpenRocketDocument&                 document = *loaded->document;
        const std::unique_ptr<DecalTextureLookup> lookup   = makeLookup(document);
        ExampleScene scene(document, m_preferences, lookup->loadCheck(), RenderQuality::LOW);
        scene.config().getQuality().setShadowsEnabled(true);
        scene.config().getQuality().setAmbientOcclusionEnabled(true);
        scene.config().getQuality().setReduceEffectsDuringInteraction(true);
        const std::unique_ptr<RealisticRenderer> renderer = makeRenderer(*lookup, scene);
        ASSERT_NE(renderer, nullptr);
        expectShadowedFrames(*renderer, scene, design.name);
        expectPausedFrame(*renderer, scene, design.name);
        renderer->release();
        expectNoError(design.name + ": after the renderer was released");
    }

    /// The frames of @p scene in the three modes on both backgrounds, shadows and ambient occlusion
    /// on: each within kTolerance of the CPU's projection of the scene, the shadow map drawn once
    /// for the six (nothing it depends on changes), the occlusion at every frame.
    void expectShadowedFrames(RealisticRenderer& renderer, ExampleScene& scene,
                              const std::string& name) const
    {
        for (const RenderMode mode : kModes)
        {
            const std::string when = name + ", " + std::string(modeName(mode)) + ", shadows";
            expectDrawnWithin(renderOnBothBackgrounds(renderer, scene, mode, when),
                              scene.projectedPixels(), when);
            EXPECT_TRUE(ranShadowsAndOcclusion(renderer, true)) << when;
        }
        EXPECT_TRUE(drewTheMapAndTheOcclusion(renderer, 1, 6)) << name;
    }

    /// A frame of @p scene while an interaction reduces the effects: neither the shadows nor the
    /// occlusion run, the frame is still within kTolerance of the CPU's projection of the scene.
    void expectPausedFrame(RealisticRenderer& renderer, ExampleScene& scene,
                           const std::string& name) const
    {
        scene.setInteraction(true);
        const std::string when = name + ", interacting";
        expectDrawnWithin(renderOnBothBackgrounds(renderer, scene, RenderMode::FINISHED, when),
                          scene.projectedPixels(), when);
        EXPECT_TRUE(ranShadowsAndOcclusion(renderer, false)) << when;
        EXPECT_TRUE(drewTheMapAndTheOcclusion(renderer, 1, 6)) << when;
        scene.setInteraction(false);
    }

    /// Frames of @p scene in "3D Finished" on both backgrounds with "Show rotation pivot" alone on
    /// (no origin axis, no visualizer) and the marker at the camera's look-at point ("Rotate rocket
    /// when dragging" off), the camera panned so that the marker, at the frame's centre, reaches
    /// more than twice kTolerance past the rocket's projection: the marker decides edges of the
    /// expected box (a frame without it fails), drawn without the depth test where the CPU projects
    /// it with the rocket. Then the default settings and the fit again.
    void expectThePivotMarkerAlone(RealisticRenderer& renderer, ExampleScene& scene) const
    {
        VisualEffectsSettings& effects = scene.config().getVisualEffects();
        effects.setCameraPointOfInterestVisible(true);
        effects.setRotateRocketOnDrag(false);
        scene.panCamera(0.0F, kPivotPan);
        const std::string when   = "3D Finished, the pivot marker alone";
        const QRect       rocket = scene.projectedPixels();
        const QRect       marker = scene.projectedMarkerPixels();
        EXPECT_FALSE(grownBy(rocket, 2 * kTolerance).contains(marker))
            << when << ": rocket " << rocket.x() << ' ' << rocket.y() << ' ' << rocket.width()
            << 'x' << rocket.height() << ", marker " << marker.x() << ' ' << marker.y() << ' '
            << marker.width() << 'x' << marker.height();
        const std::array<FrameCoverage, 2> coverages =
            renderOnBothBackgrounds(renderer, scene, RenderMode::FINISHED, when);
        EXPECT_TRUE(drewThePivotMarkerAlone(renderer)) << when;
        expectDrawnWithin(coverages, rocket.united(marker), when);
        effects.setCameraPointOfInterestVisible(false);
        effects.setRotateRocketOnDrag(true);
        scene.fitTheCamera();
    }

    /// Whether @p renderer's last plan drew the pivot marker and neither an origin axis nor
    /// anything on top.
    [[nodiscard]] static ::testing::AssertionResult drewThePivotMarkerAlone(
        const RealisticRenderer& renderer)
    {
        const std::optional<FramePlan>& plan = renderer.lastPlan();
        if (!plan.has_value())
        {
            return ::testing::AssertionFailure() << "no plan";
        }
        if (!plan->runs(PassKind::POINT_OF_INTEREST) || plan->runs(PassKind::ORIGIN_AXES) ||
            !plan->pass(PassKind::ON_TOP_OPAQUE).draws.empty())
        {
            return ::testing::AssertionFailure() << "not the pivot marker alone";
        }
        return ::testing::AssertionSuccess();
    }

    /// Whether @p renderer drew its shadow map @p maps times and the occlusion @p occlusions
    /// times.
    [[nodiscard]] static ::testing::AssertionResult drewTheMapAndTheOcclusion(
        const RealisticRenderer& renderer, std::size_t maps, std::size_t occlusions)
    {
        if (renderer.shadowPass().mapsDrawn() != maps ||
            renderer.ambientOcclusionPass().framesRendered() != occlusions)
        {
            return ::testing::AssertionFailure()
                   << "the map was drawn " << renderer.shadowPass().mapsDrawn()
                   << " times, the occlusion " << renderer.ambientOcclusionPass().framesRendered();
        }
        return ::testing::AssertionSuccess();
    }

    /// Whether @p renderer's last plan ran the shadows and the occlusion (@p ran) or neither, its
    /// shadow pass has a shadow then (a map bound for unit 2 either way), and the occlusion fed the
    /// outline then (none otherwise).
    [[nodiscard]] static ::testing::AssertionResult ranShadowsAndOcclusion(
        const RealisticRenderer& renderer, bool ran)
    {
        const std::optional<FramePlan>& plan = renderer.lastPlan();
        if (!plan.has_value())
        {
            return ::testing::AssertionFailure() << "no plan";
        }
        if (plan->runs(PassKind::SHADOWS) != ran || plan->runs(PassKind::AMBIENT_OCCLUSION) != ran)
        {
            return ::testing::AssertionFailure()
                   << "the shadows and the occlusion " << (ran ? "did not run" : "ran");
        }
        if (ran && plan->pass(PassKind::SHADOWS).draws.empty())
        {
            return ::testing::AssertionFailure() << "no shadow caster";
        }
        if (renderer.shadowPass().state().hasShadowMap() != ran ||
            renderer.shadowPass().depthTexture() == 0)
        {
            return ::testing::AssertionFailure() << "the shadow map";
        }
        // The occlusion over the scene's colour, its output the outline's input
        // (RealisticRenderer.java:301-306); out of the chain while it pauses.
        const RealisticRenderer::PostProcessingChain& chain = renderer.lastPostProcessingChain();
        const GLuint expectedInput = ran ? renderer.sceneTarget().colorTexture() : 0U;
        const GLuint expectedOutlineInput =
            ran ? renderer.ambientOcclusionPass().outputTexture() : chain.outlineInput;
        if (chain.ambientOcclusionInput != expectedInput ||
            chain.outlineInput != expectedOutlineInput)
        {
            return ::testing::AssertionFailure()
                   << "the occlusion took texture " << chain.ambientOcclusionInput
                   << ", the outline " << chain.outlineInput;
        }
        return ::testing::AssertionSuccess();
    }

    /// The samples a target asking for @p requested has in this context (RenderTarget's clamp).
    [[nodiscard]] int clampedSamples(int requested) const
    {
        const int maxSamples = integerState(GL_MAX_SAMPLES);
        return maxSamples > 1 ? std::min(requested, maxSamples) : 0;
    }

    [[nodiscard]] const InMemoryPreferences& preferences() const noexcept { return m_preferences; }

private:
    InMemoryPreferences m_preferences;
};

/// The suite of the sixteen examples, one test each.
class ExampleRendersOpenGlEach : public ExampleRendersOpenGl,
                                 public ::testing::WithParamInterface<OpenDesign>
{ };

TEST_P(ExampleRendersOpenGlEach, DrawsEachModeWhereTheCpuProjectsTheScene)
{
    expectEveryModeOf(GetParam(), RenderQuality::LOW, 0);
}

INSTANTIATE_TEST_SUITE_P(Examples, ExampleRendersOpenGlEach,
                         ::testing::ValuesIn(exampleRenderDesigns()), openDesignTestName);

TEST_F(ExampleRendersOpenGl, TheSixteenExamplesAreRendered)
{
    EXPECT_EQ(exampleRenderDesigns().size(), 16U);
}

TEST_F(ExampleRendersOpenGl, MultisamplesAtMediumQuality)
{
    // MEDIUM asks for 2 samples (LOW for none), which an unconstrained GPU gets up to its
    // GL_MAX_SAMPLES.
    const OpenDesign* const design = exampleNamed("example_a_simple_model_rocket");
    ASSERT_NE(design, nullptr);
    RecordProperty("gl_scene_samples", clampedSamples(2));
    expectEveryModeOf(*design, RenderQuality::MEDIUM, clampedSamples(2));
}

TEST_F(ExampleRendersOpenGl, DrawsShadowsAndAmbientOcclusion)
{
    // A small rocket; one of many objects and built-in textures; one of pods and winglets.
    for (const std::string_view name :
         {"example_a_simple_model_rocket", "example_parallel_booster_staging",
          "example_pods_airframes_and_winglets"})
    {
        const OpenDesign* const design = exampleNamed(name);
        ASSERT_NE(design, nullptr);
        expectShadowsAndOcclusionOf(*design);
    }
}

TEST_F(ExampleRendersOpenGl, DrawsTheOriginAxesTheLightsVisualizerAndThePivotMarker)
{
    // View settings' Advanced tab on an example: the origin axes in their own depth buffer, the
    // light's visualizer on top, the pivot marker over everything; each frame where the CPU
    // projects every object and the marker.
    const OpenDesign* const design = exampleNamed("example_a_simple_model_rocket");
    ASSERT_NE(design, nullptr);
    Result<LoadedOpenDesign> loaded = loadSettledDesign(*design);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    const OpenRocketDocument&                 document = *loaded->document;
    const std::unique_ptr<DecalTextureLookup> lookup   = makeLookup(document);
    ExampleScene scene(document, preferences(), lookup->loadCheck(), RenderQuality::LOW);
    const std::unique_ptr<RealisticRenderer> renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);
    // The marker alone first: within the rocket's box (and the axes' and the ray's below), it
    // would decide no edge.
    expectThePivotMarkerAlone(*renderer, scene);
    EXPECT_EQ(renderer->pointOfInterestPass().framesRendered(), 2U);

    scene.showVisualEffects();
    for (const RenderMode mode : kModes)
    {
        const std::string when = std::string(modeName(mode)) + ", axes, visualizer, pivot";
        const std::array<FrameCoverage, 2> coverages =
            renderOnBothBackgrounds(*renderer, scene, mode, when);
        EXPECT_TRUE(drewTheVisualEffects(*renderer)) << when;
        expectDrawnWithin(coverages, scene.projectedPixels().united(scene.projectedMarkerPixels()),
                          when);
    }
    EXPECT_EQ(renderer->pointOfInterestPass().framesRendered(), 2 + (2 * kModes.size()));
    renderer->release();
    expectNoError("after the renderer was released");
}

TEST_F(ExampleRendersOpenGl, OutlinesASelectionAndDrawsTheCarets)
{
    const OpenDesign* const design = exampleNamed("example_a_simple_model_rocket");
    ASSERT_NE(design, nullptr);
    Result<LoadedOpenDesign> loaded = loadSettledDesign(*design);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    const OpenRocketDocument&                 document = *loaded->document;
    const std::unique_ptr<DecalTextureLookup> lookup   = makeLookup(document);
    ExampleScene scene(document, preferences(), lookup->loadCheck(), RenderQuality::LOW);
    const std::unique_ptr<RealisticRenderer> renderer = makeRenderer(*lookup, scene);
    ASSERT_NE(renderer, nullptr);

    // The first stage's first component (the nose cone), and the CG and CP inside the rocket.
    const RocketComponent& stage = document.getRocket().getChild(0);
    ASSERT_GT(stage.getChildCount(), 0U);
    scene.select(stage.getChild(0).getId());
    ASSERT_GT(scene.selectedObjects(), 0U);
    scene.showCarets(0.55, 0.75);

    for (const RenderMode mode : kModes)
    {
        expectOutlinedWithCarets(*renderer, scene, mode);
    }
    renderer->release();
    expectNoError("after the renderer was released");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
