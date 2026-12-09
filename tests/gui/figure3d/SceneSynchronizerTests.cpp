#include "QtRocket/gui/figure3d/SceneSynchronizer.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/LightVisualizer.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Uuid.h"
#include "SceneSynchronizerTestSupport.h"
#include "SimulationRunTestSupport.h"

// The 3D scene's synchronizer (SceneSynchronizer: OpenRocket's RocketSceneSynchronizer) over a
// real scene of "A simple model rocket" (the core's Scene3DOrchestrator, the design's rocket) and
// a recording host in place of the 3D view: Java's RocketSceneSynchronizerTest, 10 of its 12
// tests, adapted from its mocks to the real scene and from SwingUtilities.invokeLater() to the
// zero-time QTimer, with the classification of the events, the rebuild that waits while the view
// does not render or has no surface, and the appearance updates dropped while a rebuild waits.

namespace QtRocket::Gui
{

namespace
{

using SceneSynchronizerTest = Gui::Test::GuiTest;
using Gui::Test::ExampleDesign;
using Gui::Test::sceneObjectIdsOf;
using Gui::Test::settleSceneEvents;
using CameraUpdate = SceneSynchronizer::CameraUpdate;

/// The scene's window and framebuffer size (a few hundred pixels).
constexpr int kWindowWidth  = 400;
constexpr int kWindowHeight = 200;

/// The 3D view as the synchronizer's host: whether it renders and has a surface (both at first),
/// the texture lookup of its surface (every texture loads; the calls counted), and the scene's
/// changes it is told of.
class RecordingSceneHost final : public SceneSynchronizer::Host
{
public:
    RecordingSceneHost()
      : m_loads([this](const TextureSource& /*source*/) {
            ++m_lookups;
            return true;
        })
    {
    }

    [[nodiscard]] bool rendersScene() const noexcept override { return m_rendering; }
    [[nodiscard]] const Material3DFactory::TextureLoadCheck* sceneTextureLoadCheck()
        const noexcept override
    {
        return m_surface ? &m_loads : nullptr;
    }
    void sceneChanged(bool rebuilt) override
    {
        if (rebuilt)
        {
            ++m_rebuilds;
        }
        else
        {
            ++m_updates;
        }
    }

    void setRendering(bool rendering) noexcept { m_rendering = rendering; }
    void setSurface(bool surface) noexcept { m_surface = surface; }
    /// How many rebuilds and in-place updates the host was told of.
    [[nodiscard]] int rebuilds() const noexcept { return m_rebuilds; }
    [[nodiscard]] int updates() const noexcept { return m_updates; }
    /// How many times the surface's lookup was asked.
    [[nodiscard]] int lookups() const noexcept { return m_lookups; }

private:
    bool                                m_rendering{true};
    bool                                m_surface{true};
    int                                 m_rebuilds{0};
    int                                 m_updates{0};
    int                                 m_lookups{0};
    Material3DFactory::TextureLoadCheck m_loads;
};

/// "A simple model rocket"'s scene as the 3D view makes it: the orchestrator of a 400 x 200
/// window, a selection, the recording host and the synchronizer, which made the first objects;
/// then the fit (GLScenePanel.createScene()).
class SynchronizedScene
{
public:
    SynchronizedScene()
      : m_design(ExampleDesign::kSimpleModelRocket),
        m_orchestrator(m_design.document().getRocket(), m_preferences, kWindowWidth, kWindowHeight,
                       kWindowWidth, kWindowHeight),
        m_synchronizer(std::make_unique<SceneSynchronizer>(m_design.document().getRocket(),
                                                           m_orchestrator, m_selection, m_host))
    {
        m_synchronizer->rebuildRocketScene(false);
        m_orchestrator.focusOnRocket();
    }
    ~SynchronizedScene()                                   = default;
    SynchronizedScene(const SynchronizedScene&)            = delete;
    SynchronizedScene& operator=(const SynchronizedScene&) = delete;
    SynchronizedScene(SynchronizedScene&&)                 = delete;
    SynchronizedScene& operator=(SynchronizedScene&&)      = delete;

    [[nodiscard]] OpenRocketDocument&  document() const noexcept { return m_design.document(); }
    [[nodiscard]] Rocket&              rocket() const noexcept { return document().getRocket(); }
    [[nodiscard]] Scene3DOrchestrator& orchestrator() noexcept { return m_orchestrator; }
    [[nodiscard]] SceneSelection&      selection() noexcept { return m_selection; }
    [[nodiscard]] RecordingSceneHost&  host() noexcept { return m_host; }
    [[nodiscard]] SceneSynchronizer&   synchronizer() const noexcept { return *m_synchronizer; }
    /// The synchronizer destroyed (Java's dispose()).
    void destroySynchronizer() noexcept { m_synchronizer.reset(); }

    /// The component named @p name.
    [[nodiscard]] RocketComponent& component(std::string_view name) const
    {
        return Gui::Test::componentNamed(document(), name);
    }
    /// The body tube (0.3 m long).
    [[nodiscard]] BodyTube& bodyTube() const
    {
        return dynamic_cast<BodyTube&>(component("Body tube"));
    }

    /// The camera's distance and centre of interest.
    [[nodiscard]] float    distance() noexcept { return m_orchestrator.getCamera().getDistance(); }
    [[nodiscard]] Vector3f centre() noexcept
    {
        return m_orchestrator.getCamera().getCenterOfInterest();
    }

    /// Turns the rocket by a left drag of (120, 40) window pixels (the scene pins' rocket drag).
    void turnTheRocket()
    {
        m_orchestrator.getInput().drag(
            120.0F, 40.0F, SceneInput::dragModeOf(SceneInput::Button::LEFT, false, false, false),
            true);
    }

private:
    InMemoryPreferences                m_preferences;
    ExampleDesign                      m_design;
    Scene3DOrchestrator                m_orchestrator;
    SceneSelection                     m_selection;
    RecordingSceneHost                 m_host;
    std::unique_ptr<SceneSynchronizer> m_synchronizer;
};

/// The objects of @p objects whose component is @p componentId and whose role is @p role (the
/// motors grouped with it when @p motors).
[[nodiscard]] std::vector<const SceneObject*> objectsOf(std::span<const SceneObject> objects,
                                                        const Uuid& componentId, bool motors,
                                                        ComponentAppearanceRole role)
{
    std::vector<const SceneObject*> found;
    for (const SceneObject& object : objects)
    {
        if (object.getComponentId() == componentId && object.isMotor() == motors &&
            (motors || object.getEffectiveAppearanceRole() == role))
        {
            found.push_back(&object);
        }
    }
    return found;
}

/// The component parts of @p componentId's role @p role in @p objects.
[[nodiscard]] std::vector<const SceneObject*> partsOf(
    std::span<const SceneObject> objects, const Uuid& componentId,
    ComponentAppearanceRole role = ComponentAppearanceRole::PRIMARY)
{
    return objectsOf(objects, componentId, false, role);
}

/// The motors grouped with the mount @p mountId in @p objects.
[[nodiscard]] std::vector<const SceneObject*> motorsOf(std::span<const SceneObject> objects,
                                                       const Uuid&                  mountId)
{
    return objectsOf(objects, mountId, true, ComponentAppearanceRole::PRIMARY);
}

/// What differs between @p scene's objects and those made afresh from its rocket (every texture
/// loads, as the host's lookup says), turned with its rocket's rotation: nothing when the scene
/// follows the design.
[[nodiscard]] std::vector<std::string> sceneDifferences(SynchronizedScene& scene)
{
    return Gui::Test::sceneDifferencesFromAFreshBuild(
        scene.orchestrator().getObjects(), scene.rocket(),
        scene.orchestrator().getRenderingConfiguration(), scene.orchestrator().getRocketRotation(),
        {});
}

/// The material colour (linear) of every object of @p objects, expected to be @p colour (Java's
/// assertEquals(x, getColor().x, 1.0e-6f) per channel); at least one object.
void expectColours(std::span<const SceneObject* const> objects, const Vector3f& colour)
{
    ASSERT_FALSE(objects.empty());
    for (const SceneObject* const object : objects)
    {
        const Vector3f& actual = object->getMaterial().getColor();
        EXPECT_NEAR(actual.x, colour.x, 1.0e-6F);
        EXPECT_NEAR(actual.y, colour.y, 1.0e-6F);
        EXPECT_NEAR(actual.z, colour.z, 1.0e-6F);
    }
}

// ============================================================================ the events

/// One event's classification (RocketSceneSynchronizer.java:118-128, 200-218).
struct EventCase
{
    const char*  what;
    int          type;
    bool         fromExternalComponent;
    bool         appearanceOnly;
    CameraUpdate cameraUpdate;
};

/// The case @p what: an event of @p type from the body tube (@p fromExternalComponent) or the
/// inner tube, appearance-only or not, with its camera update.
[[nodiscard]] constexpr EventCase eventCase(const char* what, int type, bool fromExternalComponent,
                                            bool appearanceOnly, CameraUpdate cameraUpdate)
{
    return {.what                  = what,
            .type                  = type,
            .fromExternalComponent = fromExternalComponent,
            .appearanceOnly        = appearanceOnly,
            .cameraUpdate          = cameraUpdate};
}

constexpr std::array kEventCases{
    eventCase("non-functional", ComponentChangeEvent::kNonFunctionalChange, true, true,
              CameraUpdate::NONE),
    eventCase("texture", ComponentChangeEvent::kTextureChange, false, true, CameraUpdate::NONE),
    eventCase("non-functional and graphic",
              ComponentChangeEvent::kNonFunctionalChange | ComponentChangeEvent::kGraphicChange,
              false, true, CameraUpdate::NONE),
    eventCase("visibility (pure graphic)", ComponentChangeEvent::kGraphicChange, true, false,
              CameraUpdate::NONE),
    eventCase("finish of an external component",
              ComponentChangeEvent::kAerodynamicChange | ComponentChangeEvent::kGraphicChange, true,
              true, CameraUpdate::NONE),
    eventCase("aerodynamic and graphic of another component",
              ComponentChangeEvent::kAerodynamicChange | ComponentChangeEvent::kGraphicChange,
              false, false, CameraUpdate::NONE),
    eventCase("aerodynamic", ComponentChangeEvent::kAerodynamicChange, true, false,
              CameraUpdate::NONE),
    eventCase("mass", ComponentChangeEvent::kMassChange, true, false, CameraUpdate::REFIT_IF_FIT),
    eventCase("aerodynamic and mass", ComponentChangeEvent::kAeromassChange, true, false,
              CameraUpdate::REFIT_IF_FIT),
    eventCase("tree (a stage renamed)", ComponentChangeEvent::kTreeChange, false, false,
              CameraUpdate::NONE),
    eventCase("tree and mass",
              ComponentChangeEvent::kTreeChange | ComponentChangeEvent::kMassChange, false, false,
              CameraUpdate::REFIT_IF_FIT),
    eventCase("tree and aerodynamic",
              ComponentChangeEvent::kTreeChange | ComponentChangeEvent::kAerodynamicChange, false,
              false, CameraUpdate::REFIT_IF_FIT),
    eventCase("tree children", ComponentChangeEvent::kTreeChangeChildren, false, false,
              CameraUpdate::REFIT_IF_FIT),
    eventCase("undo",
              ComponentChangeEvent::kUndoChange | ComponentChangeEvent::kNonFunctionalChange |
                  ComponentChangeEvent::kTreeChange | ComponentChangeEvent::kMassChange,
              false, false, CameraUpdate::NONE),
    eventCase("motor", ComponentChangeEvent::kMotorChange, false, false, CameraUpdate::NONE),
    eventCase("stages (the stage selector)",
              ComponentChangeEvent::kAeromassChange | ComponentChangeEvent::kMotorChange |
                  ComponentChangeEvent::kTreeChangeChildren,
              false, false, CameraUpdate::REFIT_IF_FIT),
};

/// Expects @p eventCase's classification, its source the body tube (an external component) or
/// the inner tube.
void expectClassification(const EventCase& eventCase, RocketComponent& external,
                          RocketComponent& other)
{
    const ComponentChangeEvent event(eventCase.fromExternalComponent ? &external : &other,
                                     eventCase.type);
    EXPECT_EQ(SceneSynchronizer::isAppearanceOnlySceneChange(event), eventCase.appearanceOnly)
        << eventCase.what;
    EXPECT_EQ(SceneSynchronizer::cameraUpdateOf(event), eventCase.cameraUpdate) << eventCase.what;
}

TEST_F(SceneSynchronizerTest, ClassifiesTheEventsAsJava)
{
    const SynchronizedScene scene;
    for (const EventCase& eventCase : kEventCases)
    {
        expectClassification(eventCase, scene.component("Body tube"),
                             scene.component("Inner Tube"));
    }
}

// ================================================================ the appearance updates

/// One edit of the configuration dialog of @p primary with @p other selected too
/// (ComponentSelection::applyToEach(): one freeze, one merged event from @p primary): @p primary
/// painted blue, @p other red.
void paintInOneEdit(RocketComponent& primary, RocketComponent& other)
{
    const std::array<RocketComponent*, 1> others{&other};
    const auto selection = std::make_shared<ComponentSelection>(primary, others);
    selection->applyToEach([&primary](RocketComponent& component) {
        component.setAppearance(
            Appearance(&component == &primary ? Color(0, 0, 255) : Color(255, 0, 0), 0.3));
    });
}

TEST_F(SceneSynchronizerTest, AppearanceOnlyMultiEditRefreshesEveryEditedComponent)
{
    // Port of RocketSceneSynchronizerTest.appearanceOnlyMultiEditRefreshesConfigListeners,
    // adapted: QtRocket has no config listeners; a multi-component edit of the configuration
    // dialog (ComponentSelection::apply(), one freeze) reaches the scene as one merged event from
    // the main component, and every edited component's objects take their new appearance in
    // place.
    SynchronizedScene       scene;
    RocketComponent&        primary  = scene.component("Nose cone");
    RocketComponent&        listener = scene.component("Body tube");
    const std::vector<Uuid> before   = sceneObjectIdsOf(scene.orchestrator().getObjects());
    paintInOneEdit(primary, listener);

    EXPECT_EQ(scene.synchronizer().appearanceUpdateCount(), 1);
    EXPECT_EQ(scene.host().updates(), 1);
    EXPECT_FALSE(scene.synchronizer().isRebuildPending());
    const std::span<const SceneObject> objects = scene.orchestrator().getObjects();
    expectColours(partsOf(objects, primary.getId()), Vector3f(0.0F, 0.0F, 1.0F));
    expectColours(partsOf(objects, listener.getId()), Vector3f(1.0F, 0.0F, 0.0F));
    EXPECT_EQ(sceneObjectIdsOf(objects), before);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 1);
}

TEST_F(SceneSynchronizerTest, AppearanceEditRefreshesPrimaryAndSecondarySurfaceMaterials)
{
    // Port of RocketSceneSynchronizerTest
    // .appearanceEditRefreshesPrimaryAndSecondarySurfaceMaterialsIndependently, adapted: the
    // separate inside (a GRAPHIC change, which partitions the tube's mesh) is a rebuild; then the
    // outside's and the inside's appearances are updated in place, each in its own role.
    SynchronizedScene scene;
    BodyTube&         tube = scene.bodyTube();
    tube.getInsideColorComponentHandler().setSeparateInsideOutside(true);
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 2);
    const std::vector<Uuid> before = sceneObjectIdsOf(scene.orchestrator().getObjects());

    tube.setAppearance(Appearance(Color(255, 0, 0), 0.3));
    tube.getInsideColorComponentHandler().setInsideAppearance(Appearance(Color(0, 0, 255), 0.7));
    const std::span<const SceneObject> objects = scene.orchestrator().getObjects();
    expectColours(partsOf(objects, tube.getId(), ComponentAppearanceRole::PRIMARY),
                  Vector3f(1.0F, 0.0F, 0.0F));
    expectColours(partsOf(objects, tube.getId(), ComponentAppearanceRole::SECONDARY),
                  Vector3f(0.0F, 0.0F, 1.0F));
    EXPECT_EQ(scene.synchronizer().appearanceUpdateCount(), 2);
    EXPECT_EQ(sceneObjectIdsOf(objects), before);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

TEST_F(SceneSynchronizerTest, MountAppearanceEditKeepsItsMotorsMaterial)
{
    // Port of RocketSceneSynchronizerTest
    // .mountAppearanceEditDoesNotReplaceSelectionGroupedMotorAppearance: the motor objects, which
    // select their mount, keep their own material; the mount's objects take the new one.
    SynchronizedScene             scene;
    const RocketComponent&        mount = scene.component("Inner Tube");
    const std::vector<Material3D> motors =
        Gui::Test::motorMaterialsOf(scene.orchestrator().getObjects(), mount.getId());
    ASSERT_FALSE(motors.empty());

    scene.component("Inner Tube").setAppearance(Appearance(Color(0, 0, 255), 0.3));
    const std::span<const SceneObject> objects = scene.orchestrator().getObjects();
    expectColours(partsOf(objects, mount.getId()), Vector3f(0.0F, 0.0F, 1.0F));
    EXPECT_EQ(Gui::Test::motorMaterialsOf(objects, mount.getId()), motors);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

TEST_F(SceneSynchronizerTest, AppearanceUpdatesWaitForAPendingRebuild)
{
    // queueAppearanceUpdate() and flushRebuild(): an appearance change while a rebuild waits is
    // dropped; the rebuild captures it.
    SynchronizedScene scene;
    scene.bodyTube().setLength(0.35);
    EXPECT_TRUE(scene.synchronizer().isRebuildPending());
    scene.component("Nose cone").setAppearance(Appearance(Color(0, 255, 0), 0.5));
    EXPECT_EQ(scene.synchronizer().appearanceUpdateCount(), 0);
    EXPECT_EQ(scene.host().updates(), 0);
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 2);
    expectColours(partsOf(scene.orchestrator().getObjects(), scene.component("Nose cone").getId()),
                  Vector3f(0.0F, 1.0F, 0.0F));
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

// =========================================================================== the camera

TEST_F(SceneSynchronizerTest, UndoLeavesTheCameraWhereTheUserPutIt)
{
    // Port of RocketSceneSynchronizerTest.undoLeavesTheCameraWhereTheUserPutIt, adapted: a longer
    // body tube refits the fitted camera; its undo and redo (Rocket::loadFrom(): UNDO, TREE, ...)
    // rebuild the scene but leave the camera, although the rocket's bounds are not the last fit's.
    SynchronizedScene scene;
    scene.document().addUndoPosition("Length");
    scene.bodyTube().setLength(0.4);
    settleSceneEvents();
    ASSERT_TRUE(scene.orchestrator().getCameraController().isZoomFitting());
    const float    distance = scene.distance();
    const Vector3f centre   = scene.centre();

    scene.document().undo();
    EXPECT_EQ(scene.synchronizer().pendingCameraUpdate(), CameraUpdate::NONE);
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 3);
    EXPECT_EQ(scene.distance(), distance);
    EXPECT_EQ(scene.centre(), centre);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");

    scene.document().redo();
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 4);
    EXPECT_EQ(scene.distance(), distance);
    EXPECT_EQ(scene.centre(), centre);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

TEST_F(SceneSynchronizerTest, ZoomFittedRebuildReframesWithoutRestoringTheDefaultView)
{
    // Port of RocketSceneSynchronizerTest.zoomFittedRebuildReframesWithoutRestoringTheDefaultView,
    // adapted: a MASS change of the rocket's bounds while the camera fits fits it again
    // (refitOnRocketBoundsChange()); the rocket stays turned (no resetViewAndFocusOnRocket()).
    SynchronizedScene scene;
    scene.turnTheRocket();
    const float yaw  = scene.orchestrator().getRocketRotation().getYaw();
    const float roll = scene.orchestrator().getRocketRotation().getRoll();
    ASSERT_NE(yaw, 0.0F);
    const float distance = scene.distance();

    scene.bodyTube().setLength(0.4);
    EXPECT_EQ(scene.synchronizer().pendingCameraUpdate(), CameraUpdate::REFIT_IF_FIT);
    settleSceneEvents();
    EXPECT_GT(scene.distance(), distance);
    EXPECT_EQ(scene.distance(), scene.orchestrator().getCameraController().getFocusedDistance());
    EXPECT_TRUE(scene.orchestrator().getCameraController().isZoomFitting());
    EXPECT_EQ(scene.orchestrator().getRocketRotation().getYaw(), yaw);
    EXPECT_EQ(scene.orchestrator().getRocketRotation().getRoll(), roll);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

/// Adds a body tube at the end of @p scene's stage and removes its launch lug, in one turn of the
/// event loop (two TREE|AEROMASS events); the rocket gets longer.
void addAndRemoveComponents(const SynchronizedScene& scene)
{
    scene.component("Sustainer").addChild(std::make_unique<BodyTube>());
    const RocketComponent&                 lug     = scene.component("Launch lug");
    const std::unique_ptr<RocketComponent> removed = scene.bodyTube().removeChild(&lug);
    ASSERT_NE(removed, nullptr);
}

TEST_F(SceneSynchronizerTest, ComponentAdditionAndDeletionEventsKeepManualZoomAndView)
{
    // Port of RocketSceneSynchronizerTest.componentAdditionAndDeletionEventsKeepManualZoomAndView,
    // adapted: a component added and one deleted while the user's zoom is not the fit; the scene
    // is made again once, turned with the rocket, and the camera stays.
    SynchronizedScene scene;
    scene.turnTheRocket();
    scene.orchestrator().getCameraController().setZoomScale(2.0);
    ASSERT_FALSE(scene.orchestrator().getCameraController().isZoomFitting());
    const float    distance = scene.distance();
    const Vector3f centre   = scene.centre();

    addAndRemoveComponents(scene);
    EXPECT_EQ(scene.synchronizer().pendingCameraUpdate(), CameraUpdate::REFIT_IF_FIT);
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 2);
    EXPECT_EQ(scene.host().rebuilds(), 2);
    EXPECT_EQ(scene.distance(), distance);
    EXPECT_EQ(scene.centre(), centre);
    EXPECT_NEAR(scene.orchestrator().getCameraController().getZoomScale(), 2.0, 1e-5);
    EXPECT_NE(scene.orchestrator().getRocketRotation().getYaw(), 0.0F);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

TEST_F(SceneSynchronizerTest, ComponentAdditionAndDeletionEventsRefitAtHundredPercent)
{
    // Port of RocketSceneSynchronizerTest
    // .componentAdditionAndDeletionEventsRefitAtHundredPercentWithoutResettingView, adapted: the
    // same edits while the camera fits; it fits the longer rocket, which stays turned.
    SynchronizedScene scene;
    scene.turnTheRocket();
    const float yaw      = scene.orchestrator().getRocketRotation().getYaw();
    const float distance = scene.distance();

    addAndRemoveComponents(scene);
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 2);
    EXPECT_GT(scene.distance(), distance);
    EXPECT_TRUE(scene.orchestrator().getCameraController().isZoomFitting());
    EXPECT_NEAR(scene.orchestrator().getCameraController().getZoomScale(), 1.0, 1e-6);
    EXPECT_EQ(scene.orchestrator().getRocketRotation().getYaw(), yaw);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

TEST_F(SceneSynchronizerTest, TreeMetadataChangeDoesNotMoveCamera)
{
    // Port of RocketSceneSynchronizerTest.treeMetadataChangeDoesNotMoveCamera, adapted: the
    // camera fits again (its flag), but its last fit is of a shorter rocket; a stage's new name (a
    // pure TREE change) rebuilds without a refit, a MASS change of the rocket (Java's event)
    // refits.
    SynchronizedScene scene;
    CameraController& controller = scene.orchestrator().getCameraController();
    controller.setZoomScale(2.0);
    scene.bodyTube().setLength(0.4);
    settleSceneEvents();
    controller.setZoomFitting(true);
    const float distance = scene.distance();

    scene.component("Sustainer").setName("Booster");
    EXPECT_EQ(scene.synchronizer().pendingCameraUpdate(), CameraUpdate::NONE);
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 3);
    EXPECT_EQ(scene.distance(), distance);

    scene.rocket().fireComponentChangeEvent(ComponentChangeEvent::kMassChange);
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 4);
    EXPECT_NE(scene.distance(), distance);
    EXPECT_EQ(scene.distance(), controller.getFocusedDistance());
}

// ======================================================================== the rebuilds

TEST_F(SceneSynchronizerTest, RebuildEventsCoalesceIntoOneRebuildOfTheNewestState)
{
    // Port of RocketSceneSynchronizerTest.rebuildEventsCoalesceSnapshotConstructionAndGlWork,
    // adapted to the zero-time timer: two MASS changes in one turn of the event loop make one
    // rebuild, of the newest state, and tell the view once.
    SynchronizedScene scene;
    scene.bodyTube().setLength(0.35);
    scene.bodyTube().setLength(0.4);
    EXPECT_TRUE(scene.synchronizer().isRebuildPending());
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 1);
    settleSceneEvents();
    EXPECT_FALSE(scene.synchronizer().isRebuildPending());
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 2);
    EXPECT_EQ(scene.host().rebuilds(), 2);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

TEST_F(SceneSynchronizerTest, ADestroyedSynchronizerRunsNoDeferredRebuild)
{
    // Port of RocketSceneSynchronizerTest.disposeCancelsADeferredSnapshotBuild, adapted: the
    // synchronizer (its timer's context) destroyed with a rebuild waiting; nothing runs.
    SynchronizedScene       scene;
    const std::vector<Uuid> before = sceneObjectIdsOf(scene.orchestrator().getObjects());
    scene.bodyTube().setLength(0.4);
    ASSERT_TRUE(scene.synchronizer().isRebuildPending());
    scene.destroySynchronizer();
    settleSceneEvents();
    EXPECT_EQ(scene.host().rebuilds(), 1);
    EXPECT_EQ(sceneObjectIdsOf(scene.orchestrator().getObjects()), before);
    // And no event reaches it any more.
    scene.bodyTube().setLength(0.45);
    scene.component("Nose cone").setAppearance(Appearance(Color(0, 255, 0), 0.5));
    settleSceneEvents();
    EXPECT_EQ(scene.host().rebuilds(), 1);
    EXPECT_EQ(scene.host().updates(), 0);
}

TEST_F(SceneSynchronizerTest, ARebuildWaitsWhileTheViewDoesNotRender)
{
    // Java's GL tasks run at the next frame: in 2D the rebuild waits for runPendingRebuild(),
    // also one queued before the view stopped rendering.
    SynchronizedScene scene;
    scene.host().setRendering(false);
    scene.bodyTube().setLength(0.4);
    settleSceneEvents();
    EXPECT_TRUE(scene.synchronizer().isRebuildPending());
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 1);
    scene.host().setRendering(true);
    scene.synchronizer().runPendingRebuild();
    EXPECT_FALSE(scene.synchronizer().isRebuildPending());
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 2);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
    scene.synchronizer().runPendingRebuild();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 2);

    scene.bodyTube().setLength(0.3);
    scene.host().setRendering(false);
    settleSceneEvents();
    EXPECT_TRUE(scene.synchronizer().isRebuildPending());
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 2);
    scene.host().setRendering(true);
    scene.synchronizer().runPendingRebuild();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 3);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

TEST_F(SceneSynchronizerTest, WithoutASurfaceTheSceneWaitsForTheNextOne)
{
    // After the view's surface failed: no texture lookup, so an appearance change becomes a
    // rebuild that waits, and so does a rebuild asked for at once; the next surface's rebuild
    // does it, with the camera update that waited.
    SynchronizedScene scene;
    scene.host().setSurface(false);
    scene.host().setRendering(false);
    scene.component("Nose cone").setAppearance(Appearance(Color(0, 255, 0), 0.5));
    EXPECT_EQ(scene.synchronizer().appearanceUpdateCount(), 0);
    EXPECT_TRUE(scene.synchronizer().isRebuildPending());
    scene.bodyTube().setLength(0.4);
    scene.synchronizer().rebuildRocketScene(false);
    EXPECT_TRUE(scene.synchronizer().isRebuildPending());
    EXPECT_EQ(scene.synchronizer().pendingCameraUpdate(), CameraUpdate::REFIT_IF_FIT);
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 1);

    const float distance = scene.distance();
    scene.host().setSurface(true);
    scene.host().setRendering(true);
    scene.synchronizer().rebuildRocketScene(false);
    EXPECT_FALSE(scene.synchronizer().isRebuildPending());
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 2);
    EXPECT_GT(scene.distance(), distance);
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

TEST_F(SceneSynchronizerTest, ASelectedConfigurationChangeRebuildsTheMotors)
{
    // hasSelectedConfigurationChanged(): the rocket's NONFUNCTIONAL event of a new selected
    // configuration is a rebuild (not an appearance update), and the scene follows its motors.
    SynchronizedScene           scene;
    const FlightConfigurationId selected = scene.rocket().getSelectedConfiguration().getId();
    EXPECT_EQ(scene.synchronizer().selectedConfigurationId(), selected);
    const Uuid mount = scene.component("Inner Tube").getId();
    ASSERT_FALSE(motorsOf(scene.orchestrator().getObjects(), mount).empty());

    scene.rocket().setSelectedConfiguration(FlightConfigurationId::defaultValueId());
    EXPECT_TRUE(scene.synchronizer().isRebuildPending());
    EXPECT_EQ(scene.synchronizer().appearanceUpdateCount(), 0);
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 2);
    EXPECT_EQ(scene.synchronizer().selectedConfigurationId(),
              scene.rocket().getSelectedConfiguration().getId());
    EXPECT_TRUE(motorsOf(scene.orchestrator().getObjects(), mount).empty());
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");

    scene.rocket().setSelectedConfiguration(selected);
    settleSceneEvents();
    EXPECT_EQ(scene.synchronizer().rebuildCount(), 3);
    EXPECT_FALSE(motorsOf(scene.orchestrator().getObjects(), mount).empty());
    EXPECT_EQ(Gui::Test::sceneDifferenceText(sceneDifferences(scene)), "");
}

TEST_F(SceneSynchronizerTest, TheSelectionSurvivesARebuildByItsComponents)
{
    // restoreSelectionAfterRebuild(): the selected components that still have objects stay
    // selected; a deleted one leaves the selection.
    SynchronizedScene       scene;
    const Uuid              noseCone = scene.component("Nose cone").getId();
    const Uuid              lug      = scene.component("Launch lug").getId();
    const std::vector<Uuid> selected{noseCone, lug};
    scene.selection().setComponents(scene.orchestrator().getObjects(), selected);
    scene.bodyTube().setLength(0.4);
    settleSceneEvents();
    EXPECT_TRUE(scene.selection().containsComponent(noseCone));
    EXPECT_TRUE(scene.selection().containsComponent(lug));

    const std::unique_ptr<RocketComponent> removed =
        scene.bodyTube().removeChild(&scene.component("Launch lug"));
    settleSceneEvents();
    EXPECT_TRUE(scene.selection().containsComponent(noseCone));
    EXPECT_FALSE(scene.selection().containsComponent(lug));
    EXPECT_EQ(scene.selection().getComponentIds(), std::vector<Uuid>{noseCone});
}

/// How many origin axes @p objects hold.
[[nodiscard]] std::size_t originAxesIn(std::span<const SceneObject> objects)
{
    return static_cast<std::size_t>(std::ranges::count_if(
        objects, [](const SceneObject& object) { return object.isOriginAxis(); }));
}

TEST_F(SceneSynchronizerTest, RebuildingTheOriginAxesKeepsTheRestOfTheScene)
{
    // View settings' "Show origin axes" (DisplaySettingsDialog.applyVisualEffectsChange():
    // RocketMeshBuilder.rebuildOriginAxes()): the axes alone made again, the rocket's objects and
    // the light's visualizer kept with their ids and the selection; the host told of an update.
    SynchronizedScene    scene;
    Scene3DOrchestrator& orchestrator = scene.orchestrator();
    orchestrator.getLightModel().setVisualizersVisible(true);
    const Uuid nose = scene.component("Nose cone").getId();
    scene.selection().setComponents(orchestrator.getObjects(), std::span<const Uuid>(&nose, 1));
    const std::vector<Uuid> before = sceneObjectIdsOf(orchestrator.getObjects());
    ASSERT_EQ(originAxesIn(orchestrator.getObjects()), 0U);

    orchestrator.getRenderingConfiguration().getVisualEffects().setOriginAxesVisible(true);
    scene.synchronizer().rebuildOriginAxes();
    EXPECT_EQ(scene.synchronizer().originAxesRebuildCount(), 1);
    EXPECT_EQ(scene.host().updates(), 1);
    EXPECT_EQ(scene.host().rebuilds(), 1);
    std::vector<Uuid> after = sceneObjectIdsOf(orchestrator.getObjects());
    ASSERT_EQ(after.size(), before.size() + 3);
    EXPECT_TRUE(std::equal(before.begin(), before.end(), after.begin()));
    EXPECT_EQ(originAxesIn(orchestrator.getObjects()), 3U);
    EXPECT_TRUE(scene.selection().containsComponent(nose));

    // A rebuild of the rocket makes them again with it (prepareSnapshot()), after the visualizer.
    scene.bodyTube().setLength(0.4);
    settleSceneEvents();
    EXPECT_EQ(scene.host().rebuilds(), 2);
    EXPECT_EQ(originAxesIn(orchestrator.getObjects()), 3U);
    EXPECT_EQ(orchestrator.lightVisualizerParts(0).size(), LightVisualizer::kDirectionalParts);
    EXPECT_EQ(orchestrator.getObjects().front().getId(),
              orchestrator.lightVisualizerParts(0).front());

    // Off: gone, the rest kept.
    after = sceneObjectIdsOf(orchestrator.getObjects());
    orchestrator.getRenderingConfiguration().getVisualEffects().setOriginAxesVisible(false);
    scene.synchronizer().rebuildOriginAxes();
    EXPECT_EQ(originAxesIn(orchestrator.getObjects()), 0U);
    EXPECT_EQ(sceneObjectIdsOf(orchestrator.getObjects()),
              std::vector<Uuid>(after.begin(), std::prev(after.end(), 3)));
    EXPECT_TRUE(scene.selection().containsComponent(nose));
}

}  // namespace

}  // namespace QtRocket::Gui
