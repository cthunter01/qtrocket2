#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QPointer>
#include <QSize>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "HeadlessView3DSurface.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/gui/figure3d/SceneSynchronizer.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/widgets/StageSelector.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Uuid.h"
#include "SceneSynchronizerTestSupport.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"

// The 3D view (View3D) on the tests' headless surface following "A simple model rocket" through
// the edits a user makes (Milestone 6 run 3, part H2: its scene synchronizer): a colour, a finish
// and a decal update the scene's objects in place (their ids kept, as Java keeps its SceneObjects);
// a decal image's change too; a length, a component added and one deleted, a hidden component,
// an undo and a redo and another flight configuration make them again at the next turn of the
// event loop. After each, the objects are those made afresh from the design (with the surface's
// texture lookup), the surface's next frame records them and the plan of them, and every object
// names a component of the rocket (the objects hold ids, never a component). And the view's life:
// the edits made in 2D wait for the next switch to 3D, those made after the surface failed for
// the next surface, and a view destroyed with a rebuild waiting runs nothing.

namespace QtRocket::Gui
{

namespace
{

using View3DDesignEdits = Gui::Test::GuiTest;
using Gui::Test::ExampleDesign;
using Gui::Test::HeadlessView3DSurface;
using Gui::Test::sceneObjectIdsOf;
using Gui::Test::settleSceneEvents;
using Gui::Test::TestGuiServices;

/// The view's size in the tests (a few hundred pixels: the recorder's plans are cheap).
constexpr QSize kViewSize{400, 200};

/// An example ("A simple model rocket" unless another is named) in a live 3D view of the test
/// services: started, its first frame recorded.
class LiveDesignView
{
public:
    explicit LiveDesignView(const std::string& fileName = ExampleDesign::kSimpleModelRocket)
      : m_design(fileName),
        m_view(std::make_unique<View3D>(m_design.document(), m_services.services(), nullptr))
    {
        m_view->resize(kViewSize);
        m_view->startRendering();
        settleSceneEvents();
    }
    ~LiveDesignView()                                = default;
    LiveDesignView(const LiveDesignView&)            = delete;
    LiveDesignView& operator=(const LiveDesignView&) = delete;
    LiveDesignView(LiveDesignView&&)                 = delete;
    LiveDesignView& operator=(LiveDesignView&&)      = delete;

    /// The application's preferences of the view's services.
    [[nodiscard]] const Preferences& preferences() const noexcept
    {
        return m_services.services().preferences();
    }
    [[nodiscard]] OpenRocketDocument&  document() const noexcept { return m_design.document(); }
    [[nodiscard]] Rocket&              rocket() const noexcept { return document().getRocket(); }
    [[nodiscard]] View3D&              view() const noexcept { return *m_view; }
    [[nodiscard]] Scene3DOrchestrator& scene() const noexcept { return *m_view->orchestrator(); }
    [[nodiscard]] SceneSynchronizer&   synchronizer() const noexcept
    {
        return *m_view->sceneSynchronizer();
    }
    /// The view's headless surface (null without one).
    [[nodiscard]] HeadlessView3DSurface* surface() const noexcept
    {
        return dynamic_cast<HeadlessView3DSurface*>(m_view->surface());
    }
    /// The frames its current surface recorded.
    [[nodiscard]] int frames() const noexcept
    {
        const HeadlessView3DSurface* const current = surface();
        return current != nullptr ? current->frameCount() : 0;
    }
    /// The quality of the last frame its current surface recorded (nullopt without one).
    [[nodiscard]] std::optional<RenderQuality> lastFrameQuality() const noexcept
    {
        const HeadlessView3DSurface* const current = surface();
        if (current == nullptr || current->lastFrame() == nullptr)
        {
            return std::nullopt;
        }
        return current->lastFrame()->plan.quality();
    }
    /// Its current surface fails at its next frame with @p reason (a test failure without one).
    void failTheSurface(const QString& reason) const
    {
        HeadlessView3DSurface* const current = surface();
        if (current == nullptr)
        {
            ADD_FAILURE() << "no surface";
            return;
        }
        current->failAtNextFrame(reason);
    }
    /// The ids of the scene's objects.
    [[nodiscard]] std::vector<Uuid> objectIds() const
    {
        return sceneObjectIdsOf(scene().getObjects());
    }
    /// The component named @p name.
    [[nodiscard]] RocketComponent& component(std::string_view name) const
    {
        return Gui::Test::componentNamed(document(), name);
    }
    /// The view destroyed.
    void destroyView() noexcept { m_view.reset(); }

private:
    TestGuiServices         m_services;
    ExampleDesign           m_design;
    std::unique_ptr<View3D> m_view;
};

/// Whether some object of @p objects belongs to the component @p componentId.
[[nodiscard]] bool drawsComponent(std::span<const SceneObject> objects, const Uuid& componentId)
{
    return std::ranges::any_of(objects, [&componentId](const SceneObject& object) {
        return object.getComponentId() == componentId;
    });
}

/// How many of @p objects are motors.
[[nodiscard]] std::size_t motorCountOf(std::span<const SceneObject> objects)
{
    std::size_t count = 0;
    for (const SceneObject& object : objects)
    {
        if (object.isMotor())
        {
            ++count;
        }
    }
    return count;
}

/// The material of the first part of the component @p componentId in @p objects (a test failure,
/// and the default, without one).
[[nodiscard]] Material3D materialOf(std::span<const SceneObject> objects, const Uuid& componentId)
{
    for (const SceneObject& object : objects)
    {
        if (object.getComponentId() == componentId && !object.isMotor())
        {
            return object.getMaterial();
        }
    }
    ADD_FAILURE() << "the component draws nothing";
    return {};
}

/// The decal of @p component's appearance, or nullopt.
[[nodiscard]] std::optional<Decal> decalOf(const RocketComponent& component)
{
    const std::optional<Appearance>& appearance = component.getAppearance();
    return appearance.has_value() ? appearance->getTexture() : std::nullopt;
}

/// The texture source of @p material (a test failure, and an empty source, without one).
[[nodiscard]] TextureSource textureSourceOf(const Material3D& material)
{
    const std::optional<TextureSource>& source = material.getTextureSource();
    if (!source.has_value())
    {
        ADD_FAILURE() << "the material has no texture";
        return {};
    }
    return *source;
}

/// Expects every object of @p objects to name a component of @p rocket (a motor: its mount).
void expectObjectsOfTheRocket(std::span<const SceneObject> objects, const Rocket& rocket)
{
    for (const SceneObject& object : objects)
    {
        const std::optional<Uuid>& component = object.getComponentId();
        EXPECT_TRUE(component.has_value() && rocket.findComponent(*component) != nullptr);
    }
}

/// Expects @p design's view to follow its design after the events settled: its objects those made
/// afresh from the rocket with its surface's lookup, each naming a component of the rocket, and
/// a frame recorded after @p framesBefore of exactly these objects, whose plan is the one of the
/// scene, the selection and the configuration now.
void expectTheViewFollowsTheDesign(const LiveDesignView& design, int framesBefore)
{
    settleSceneEvents();
    const HeadlessView3DSurface* const surface = design.surface();
    ASSERT_NE(surface, nullptr);
    const Scene3DOrchestrator&    scene  = design.scene();
    const RenderingConfiguration& config = scene.getRenderingConfiguration();
    EXPECT_EQ(Gui::Test::sceneDifferenceText(Gui::Test::sceneDifferencesFromAFreshBuild(
                  scene.getObjects(), design.rocket(), config, scene.getRocketRotation(),
                  surface->textureLoadCheck())),
              "");
    expectObjectsOfTheRocket(scene.getObjects(), design.rocket());

    EXPECT_GT(surface->frameCount(), framesBefore);
    ASSERT_NE(surface->lastFrame(), nullptr);
    const HeadlessView3DSurface::RecordedFrame& frame = *surface->lastFrame();
    EXPECT_EQ(sceneObjectIdsOf(frame.objects), sceneObjectIdsOf(scene.getObjects()));
    UnfinishedMaterialCache cache(surface->textureLoadCheck());
    EXPECT_TRUE(frame.plan == FramePlan::create(scene.getObjects(), design.view().selection(),
                                                config, frame.plan.frame(), design.preferences(),
                                                cache));
}

// ================================================================== edits in place

TEST_F(View3DDesignEdits, AColourAndAFinishUpdateTheObjectsInPlace)
{
    // RocketSceneSynchronizer's appearance-only changes: a NONFUNCTIONAL appearance and an
    // external component's finish (AERODYNAMIC|GRAPHIC) keep the objects (Java keeps its
    // SceneObjects and updates their Appearance3D).
    const LiveDesignView    design;
    const std::vector<Uuid> ids      = design.objectIds();
    RocketComponent&        noseCone = design.component("Nose cone");
    int                     frames   = design.frames();

    noseCone.setAppearance(Appearance(Color(0, 128, 255), 0.8));
    EXPECT_EQ(design.synchronizer().appearanceUpdateCount(), 1);
    EXPECT_EQ(design.objectIds(), ids);
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(design.objectIds(), ids);

    frames             = design.frames();
    const Uuid  tube   = design.component("Body tube").getId();
    const float before = materialOf(design.scene().getObjects(), tube).getRoughnessAmount();
    dynamic_cast<ExternalComponent&>(design.component("Body tube")).setFinish(Finish::ROUGH);
    EXPECT_EQ(design.synchronizer().appearanceUpdateCount(), 2);
    EXPECT_NE(materialOf(design.scene().getObjects(), tube).getRoughnessAmount(), before);
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(design.objectIds(), ids);
    EXPECT_EQ(design.synchronizer().rebuildCount(), 1);
}

TEST_F(View3DDesignEdits, ADecalAndItsImagesChangeUpdateTheObjectsInPlace)
{
    // A decal given to the nose cone (the body tube's image, BodyStripe.png), then the image's
    // change (the document fires TEXTURE_CHANGE on the components that show it): both in place.
    const LiveDesignView       design;
    const std::vector<Uuid>    ids      = design.objectIds();
    RocketComponent&           noseCone = design.component("Nose cone");
    const std::optional<Decal> stripe   = decalOf(design.component("Body tube"));
    ASSERT_TRUE(stripe.has_value());
    int frames = design.frames();

    noseCone.setAppearance(Appearance(Color(255, 255, 255), 0.5, stripe));
    const Material3D    textured = materialOf(design.scene().getObjects(), noseCone.getId());
    const TextureSource source   = textureSourceOf(textured);
    EXPECT_EQ(source.kind, TextureSource::Kind::DOCUMENT_IMAGE);
    EXPECT_EQ(textured.getStyle(), Material3D::RenderStyle::TEXTURED);
    expectTheViewFollowsTheDesign(design, frames);

    frames                                  = design.frames();
    const int                         count = design.synchronizer().appearanceUpdateCount();
    const std::shared_ptr<DecalImage> image = design.document().findDecalImage(source.name);
    ASSERT_NE(image, nullptr);
    image->fireChangeEvent();
    // The body tube and the nose cone show it.
    EXPECT_EQ(design.synchronizer().appearanceUpdateCount(), count + 2);
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(design.objectIds(), ids);
    EXPECT_EQ(design.synchronizer().rebuildCount(), 1);
}

// ======================================================================== rebuilds

TEST_F(View3DDesignEdits, ALengthMakesTheObjectsAgainAtTheNextTurn)
{
    // A geometry change: one rebuild at the next turn of the event loop (the length typed twice
    // in it), new objects, the fitted camera fitted to the longer rocket.
    const LiveDesignView    design;
    const std::vector<Uuid> ids      = design.objectIds();
    const float             distance = design.scene().getCamera().getDistance();
    const int               frames   = design.frames();
    auto&                   tube     = dynamic_cast<BodyTube&>(design.component("Body tube"));
    tube.setLength(0.35);
    tube.setLength(0.4);
    EXPECT_EQ(design.objectIds(), ids);
    EXPECT_TRUE(design.synchronizer().isRebuildPending());
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(design.synchronizer().rebuildCount(), 2);
    EXPECT_NE(design.objectIds(), ids);
    EXPECT_EQ(design.objectIds().size(), ids.size());
    EXPECT_GT(design.scene().getCamera().getDistance(), distance);
    EXPECT_TRUE(design.view().isZoomFitting());
}

TEST_F(View3DDesignEdits, AComponentAddedAndOneDeletedAreInTheSceneAndOutOfIt)
{
    const LiveDesignView design;
    const Uuid           lug    = design.component("Launch lug").getId();
    const int            frames = design.frames();
    const MassComponent& added =
        design.component("Body tube").addChild(std::make_unique<MassComponent>());
    const Uuid                             mass = added.getId();
    const std::unique_ptr<RocketComponent> removed =
        design.component("Body tube").removeChild(&design.component("Launch lug"));
    ASSERT_NE(removed, nullptr);
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_TRUE(drawsComponent(design.scene().getObjects(), mass));
    EXPECT_FALSE(drawsComponent(design.scene().getObjects(), lug));
    EXPECT_EQ(design.synchronizer().rebuildCount(), 2);
}

TEST_F(View3DDesignEdits, UndoAndRedoMakeTheObjectsAgainAndKeepTheCameraAndTheHighlight)
{
    // Rocket::loadFrom() replaces every component (new objects, the same component ids): the
    // highlight stays on the same ids (SceneSelection's deviation), the camera where it was.
    const LiveDesignView    design;
    const Uuid              noseCone = design.component("Nose cone").getId();
    const std::vector<Uuid> highlighted{noseCone};
    design.view().setHighlightedComponents(highlighted);
    design.document().addUndoPosition("Length");
    dynamic_cast<BodyTube&>(design.component("Body tube")).setLength(0.4);
    settleSceneEvents();
    const float distance = design.scene().getCamera().getDistance();

    int frames = design.frames();
    design.document().undo();
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(design.scene().getCamera().getDistance(), distance);
    EXPECT_TRUE(design.view().selection().containsComponent(noseCone));

    frames = design.frames();
    design.document().redo();
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(design.scene().getCamera().getDistance(), distance);
    EXPECT_TRUE(design.view().selection().containsComponent(noseCone));
    EXPECT_EQ(design.synchronizer().rebuildCount(), 4);
}

TEST_F(View3DDesignEdits, AnotherFlightConfigurationAndAHiddenComponentMakeTheObjectsAgain)
{
    // The selected configuration (the rocket's NONFUNCTIONAL event) and a visibility (a pure
    // GRAPHIC change) are rebuilds, not appearance updates.
    const LiveDesignView        design;
    const FlightConfigurationId selected = design.rocket().getSelectedConfiguration().getId();
    ASSERT_GT(motorCountOf(design.scene().getObjects()), 0U);
    int frames = design.frames();
    design.rocket().setSelectedConfiguration(FlightConfigurationId::defaultValueId());
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(motorCountOf(design.scene().getObjects()), 0U);
    frames = design.frames();
    design.rocket().setSelectedConfiguration(selected);
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_GT(motorCountOf(design.scene().getObjects()), 0U);

    const Uuid lug = design.component("Launch lug").getId();
    frames         = design.frames();
    design.component("Launch lug").setVisible(false);
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_FALSE(drawsComponent(design.scene().getObjects(), lug));
    frames = design.frames();
    design.component("Launch lug").setVisible(true);
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_TRUE(drawsComponent(design.scene().getObjects(), lug));
    EXPECT_EQ(design.synchronizer().appearanceUpdateCount(), 0);
}

TEST_F(View3DDesignEdits, AClustersMountKeepsItsMotorsMaterialsAndTheConfigurationTakesThem)
{
    // "Clustered motors": the cluster's mount takes a new appearance in place, its motors (one
    // object per instance, selecting the mount) keep theirs; the configuration without motors
    // takes them out of the scene.
    const LiveDesignView          design(ExampleDesign::kClusteredMotors);
    const Uuid                    mount = design.component("Clustered Inner Tube").getId();
    const std::vector<Uuid>       ids   = design.objectIds();
    const std::vector<Material3D> motors =
        Gui::Test::motorMaterialsOf(design.scene().getObjects(), mount);
    ASSERT_GT(motors.size(), 1U);
    int frames = design.frames();
    design.component("Clustered Inner Tube").setAppearance(Appearance(Color(255, 0, 0), 0.2));
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(design.objectIds(), ids);
    EXPECT_EQ(Gui::Test::motorMaterialsOf(design.scene().getObjects(), mount), motors);

    frames = design.frames();
    design.rocket().setSelectedConfiguration(FlightConfigurationId::defaultValueId());
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(motorCountOf(design.scene().getObjects()), 0U);
}

TEST_F(View3DDesignEdits, ABoosterStagesToggleAndAnImagesChangeFollowTheDesign)
{
    // "Parallel booster staging": the stage selector's toggle of the booster set
    // (AEROMASS|MOTOR|TREE_CHILDREN) takes its components out of the scene and back, and a change
    // of one of the design's own images (its /datafiles/textures/ copies) updates the components
    // that show it in place.
    const LiveDesignView design("Parallel booster staging.ork");
    const auto&          booster = dynamic_cast<const AxialStage&>(design.component("Booster Set"));
    const Uuid           tube    = design.component("Booster Body Tube").getId();
    ASSERT_TRUE(drawsComponent(design.scene().getObjects(), tube));
    int frames = design.frames();
    StageSelector::toggleStage(design.rocket(), booster.getStageNumber());
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_FALSE(drawsComponent(design.scene().getObjects(), tube));
    frames = design.frames();
    StageSelector::toggleStage(design.rocket(), booster.getStageNumber());
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_TRUE(drawsComponent(design.scene().getObjects(), tube));

    const std::vector<Uuid>           ids   = design.objectIds();
    const int                         count = design.synchronizer().appearanceUpdateCount();
    const std::shared_ptr<DecalImage> image =
        design.document().findDecalImage("/datafiles/textures/balsa.jpg");
    ASSERT_NE(image, nullptr);
    frames = design.frames();
    image->fireChangeEvent();
    EXPECT_GT(design.synchronizer().appearanceUpdateCount(), count);
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(design.objectIds(), ids);
}

// ======================================================================= the life

TEST_F(View3DDesignEdits, EditsIn2DWaitForTheNextSwitchTo3D)
{
    // Java's GL tasks wait for the next frame: in 2D the design's changes (a length, a new
    // quality of View settings) are made into objects at the next startRendering(), before its
    // first frame; an appearance change is updated at once.
    const LiveDesignView    design;
    const std::vector<Uuid> ids = design.objectIds();
    design.view().stopRendering();
    const int frames = design.frames();
    dynamic_cast<BodyTube&>(design.component("Body tube")).setLength(0.4);
    RenderingConfiguration& config = *design.view().renderingConfiguration();
    config.getQuality().setQuality(RenderQuality::LOW);
    config.notifyListeners();
    design.view().updateFigure();
    settleSceneEvents();
    EXPECT_EQ(design.objectIds(), ids);
    EXPECT_TRUE(design.synchronizer().isRebuildPending());
    EXPECT_EQ(design.frames(), frames);

    design.view().startRendering();
    EXPECT_FALSE(design.synchronizer().isRebuildPending());
    EXPECT_NE(design.objectIds(), ids);
    EXPECT_EQ(design.synchronizer().sceneQuality(), RenderQuality::LOW);
    expectTheViewFollowsTheDesign(design, frames);
    EXPECT_EQ(design.frames(), frames + 1);
    EXPECT_EQ(design.lastFrameQuality(), RenderQuality::LOW);
}

TEST_F(View3DDesignEdits, EditsAfterASurfaceFailureWaitForTheNextSurface)
{
    // The failed surface's lookup is gone: the edits wait (an appearance change too) and the next
    // surface's scene is made from the design as it is then.
    const LiveDesignView design;
    design.failTheSurface(QStringLiteral("the frame's framebuffer is incomplete"));
    settleSceneEvents();
    ASSERT_EQ(design.view().surface(), nullptr);
    dynamic_cast<BodyTube&>(design.component("Body tube")).setLength(0.4);
    design.component("Nose cone").setAppearance(Appearance(Color(0, 255, 0), 0.5));
    settleSceneEvents();
    EXPECT_TRUE(design.synchronizer().isRebuildPending());
    EXPECT_EQ(design.synchronizer().appearanceUpdateCount(), 0);

    design.view().startRendering();
    ASSERT_NE(design.surface(), nullptr);
    EXPECT_FALSE(design.synchronizer().isRebuildPending());
    expectTheViewFollowsTheDesign(design, 0);
}

TEST_F(View3DDesignEdits, AViewDestroyedWithARebuildWaitingRunsNothing)
{
    // RocketSceneSynchronizerTest.disposeCancelsADeferredSnapshotBuild in the view: the view goes
    // (RocketFigure3d's cleanup) with a rebuild queued; nothing runs, and the rocket's later
    // changes reach nothing of it.
    LiveDesignView design;
    auto&          tube = dynamic_cast<BodyTube&>(design.component("Body tube"));
    tube.setLength(0.4);
    ASSERT_TRUE(design.synchronizer().isRebuildPending());
    const QPointer<HeadlessView3DSurface> surface(design.surface());
    ASSERT_FALSE(surface.isNull());
    const std::size_t listeners = design.rocket().getListenerCount();
    design.destroyView();
    // The synchronizer's listener went with the view, and so did its surface.
    EXPECT_EQ(design.rocket().getListenerCount(), listeners - 1);
    settleSceneEvents();
    EXPECT_TRUE(surface.isNull());
    tube.setLength(0.45);
    design.component("Nose cone").setAppearance(Appearance(Color(0, 255, 0), 0.5));
    settleSceneEvents();
    EXPECT_EQ(design.rocket().getListenerCount(), listeners - 1);
    EXPECT_EQ(tube.getLength(), 0.45);
}

}  // namespace

}  // namespace QtRocket::Gui
