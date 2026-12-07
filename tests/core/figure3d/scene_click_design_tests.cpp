// The core part of a click in the 3D view, over the scene objects of the pin families' designs and
// cases (Milestone 6, run 2, part S4; group C's fix notes, "the click path"): the picker's nearest
// selectable hit (ScenePicker: the camera's ray through the framebuffer pixel of the window point,
// the probe's prefilter), then SceneSelection::clickedComponentId(), which gives a motor's mount.
// Each rule on the objects RocketMeshBuilder makes of a design (prepareSnapshot() of its selected
// configuration's snapshot at the view's quality) in a Scene3DOrchestrator fitted to it, as
// Figure3DSceneGolden makes its views: a fin instance selects its fin set, a motor its mount, an
// origin axis nothing (the axes as OpenRocket's createOriginAxes() makes them, Milestone 6 run 4's
// O2), and what the view does not draw (a hidden component with its motor, the components of an
// inactive stage) is not hit. And the prefilter (ScenePinsProbe.candidates(), which
// Figure3DSceneGolden's picks go through) picks on designs' objects what every object picks.

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <format>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/AxesGenerator.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/Raycaster.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/ScenePicker.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DScenePins.h"
#include "figure3d/Figure3DSceneSupport.h"

namespace QtRocket::Test
{
namespace
{

/// The picks of a grid: each cell's pick, row-major.
using GridPicks = std::vector<std::optional<ScenePicker::Pick>>;

/// The design @p name of the family's index (figure3d-scene's index.json), loaded and settled as
/// Figure3DSceneGolden loads it.
[[nodiscard]] Result<Figure3DPinDesign> loadSceneDesign(std::string_view name)
{
    const Result<Figure3DScenePins> pins = loadFigure3DSceneCasePins(figure3DScenePinsDirectory());
    if (!pins.has_value())
    {
        return std::unexpected(pins.error());
    }
    const auto listed = std::ranges::find(pins->index, name, &SceneIndexDesignPin::design);
    if (listed == pins->index.end())
    {
        return fail(ErrorCode::NOT_FOUND, std::format("no design {} in figure3d-scene", name));
    }
    return loadFigure3DPinDesign(listed->design, listed->kind, listed->file);
}

/// The case @p name of the family's cases.json, replayed and settled.
[[nodiscard]] Result<Figure3DPinCase> replaySceneCase(std::string_view name)
{
    const Result<Figure3DScenePins> pins = loadFigure3DSceneCasePins(figure3DScenePinsDirectory());
    if (!pins.has_value())
    {
        return std::unexpected(pins.error());
    }
    const SceneCasePin* const pin = pins->findCase(name);
    if (pin == nullptr || pin->kind != "case")
    {
        return fail(ErrorCode::NOT_FOUND, std::format("no case {} in figure3d-scene", name));
    }
    return replayFigure3DPinCase(pin->components, pin->stagesActive);
}

/// @p view's objects made again from @p rocket (the snapshot of its selected configuration at the
/// view's quality, RocketMeshBuilder::prepareSnapshot(), unrotated, then replaceRocketObjects(),
/// which turns them with the rocket), and @p extra (origin axes) after them.
void rebuildObjects(Scene3DOrchestrator& view, const Rocket& rocket,
                    std::span<const SceneObject> extra = {})
{
    const RenderingConfiguration& configuration = view.getRenderingConfiguration();
    std::vector<SceneObject>      objects       = RocketMeshBuilder::prepareSnapshot(
        RocketMeshBuilder::buildSnapshot(rocket, configuration), configuration, {});
    objects.insert(objects.end(), extra.begin(), extra.end());
    view.replaceRocketObjects(std::move(objects));
}

/// The design view of @p rocket as Figure3DSceneGolden makes it: the orchestrator in the pins'
/// window of 800 x 400 (the application's default preferences under the design's), the scene's
/// objects (rebuildObjects(), with @p extra), the fit and a frame.
[[nodiscard]] std::unique_ptr<Scene3DOrchestrator> designView(
    const Rocket& rocket, std::span<const SceneObject> extra = {})
{
    const InMemoryPreferences preferences;
    auto view = std::make_unique<Scene3DOrchestrator>(rocket, preferences, kSceneRunWindowWidth,
                                                      kSceneRunWindowHeight, kSceneRunWindowWidth,
                                                      kSceneRunWindowHeight);
    rebuildObjects(*view, rocket, extra);
    view->focusOnRocket();
    view->update();
    return view;
}

/// A left drag of (@p dx, @p dy) on @p view: the rocket turns ("Rotate rocket when dragging", the
/// default), or the camera orbits with @p orbitCamera ("Rotate rocket when dragging" turned off).
void dragView(Scene3DOrchestrator& view, float dx, float dy, bool orbitCamera)
{
    if (orbitCamera)
    {
        view.getRenderingConfiguration().getVisualEffects().setRotateRocketOnDrag(false);
    }
    view.getInput().drag(
        dx, dy, SceneInput::dragModeOf(SceneInput::Button::LEFT, false, false, false), true);
}

/// What @p view picks at the centre of every cell of the pins' grid (40 x 20 cells of 20 window
/// pixels), row-major.
[[nodiscard]] GridPicks gridPicksOf(const Scene3DOrchestrator& view)
{
    const ScenePicker picker(view.getObjects());
    GridPicks         picks;
    picks.reserve(kScenePickRows * kScenePickColumns);
    for (std::size_t row = 0; row < kScenePickRows; ++row)
    {
        for (std::size_t column = 0; column < kScenePickColumns; ++column)
        {
            const auto [x, y] = scenePickCellCentre(row, column);
            picks.push_back(picker.pick(view.rayAt(x, y)));
        }
    }
    return picks;
}

/// The grid picks of @p view in the pins' three picked views: the scene made, after a rocket drag
/// of (120, 40) and after a camera orbit of (100, 50) (ScenePinsProbe's "initial", "rocket-drag"
/// and, after zoom to fit, "camera-orbit").
[[nodiscard]] std::vector<GridPicks> pickedViewsOf(Scene3DOrchestrator& view)
{
    std::vector<GridPicks> views;
    views.push_back(gridPicksOf(view));
    dragView(view, 120.0F, 40.0F, false);
    views.push_back(gridPicksOf(view));
    view.resetViewAndFocusOnRocket();
    dragView(view, 100.0F, 50.0F, true);
    views.push_back(gridPicksOf(view));
    return views;
}

/// The components the picks of @p views select.
[[nodiscard]] std::set<Uuid> pickedComponentsOf(std::span<const GridPicks> views)
{
    std::set<Uuid> picked;
    for (const GridPicks& picks : views)
    {
        for (const std::optional<ScenePicker::Pick>& pick : picks)
        {
            if (pick.has_value() && pick->componentId.has_value())
            {
                picked.insert(*pick->componentId);
            }
        }
    }
    return picked;
}

/// The ids of the objects of @p objects that belong to a component.
[[nodiscard]] std::set<Uuid> objectComponentsOf(std::span<const SceneObject> objects)
{
    std::set<Uuid> ids;
    for (const SceneObject& object : objects)
    {
        if (object.getComponentId().has_value())
        {
            ids.insert(*object.getComponentId());
        }
    }
    return ids;
}

// ------------------------------------------------------------------------------- the prefilter

/// The designs on which the prefilter is compared with every object: a small rocket, tube fins
/// (six tubes about the body) and a rocket with motor pods (pods side by side, motors in them);
/// every kind of object of the scene. (Every object of a design is a full raycast of 14,000 to
/// 19,000 triangles per ray: a few designs and every other cell keep the sweep at a few seconds.)
constexpr std::array<std::string_view, 3> kPrefilterDesigns{
    "example_a_simple_model_rocket",
    "example_tube_fin_rocket",
    "testrocket_estes_alpha_iii_with_motor_pods",
};

/// The sweep's cells: every kPrefilterStride-th row and column of the pins' grid.
constexpr std::size_t kPrefilterStride = 2;

/// What a sweep of the prefilter found.
struct PrefilterSweep
{
    std::size_t rays{0};
    std::size_t hits{0};
    /// The candidates of every ray, and the selectable objects of every ray.
    std::size_t              candidates{0};
    std::size_t              selectable{0};
    std::vector<std::string> differences;
};

/// The pick of the ray @p ray through the picker @p picker (its prefilter) against the raycaster's
/// over every object of @p objects: the same object, distance and component.
void comparePrefilter(const ScenePicker& picker, std::span<const SceneObject> objects,
                      const Raycaster& ray, std::string_view what, PrefilterSweep& sweep)
{
    const std::optional<Raycaster::Hit>    everyObject = ray.intersect(objects);
    const std::optional<ScenePicker::Pick> picked      = picker.pick(ray);
    const std::optional<ScenePicker::Pick> expected =
        everyObject.has_value()
            ? std::optional(ScenePicker::Pick{.objectIndex = everyObject->objectIndex,
                                              .distance    = everyObject->distance,
                                              .componentId = SceneSelection::clickedComponentId(
                                                  objects, everyObject->objectIndex)})
            : std::nullopt;
    if (picked != expected)
    {
        sweep.differences.push_back(std::format("{}: the prefilter picks another object", what));
    }
    ++sweep.rays;
    sweep.hits += picked.has_value() ? 1U : 0U;
    sweep.candidates += picker.candidates(ray).size();
    sweep.selectable += static_cast<std::size_t>(
        std::ranges::count_if(objects, [](const SceneObject& o) { return o.isSelectable(); }));
}

/// comparePrefilter() at the centre of every kPrefilterStride-th cell of every
/// kPrefilterStride-th row of the grid of @p view.
void sweepPrefilter(const Scene3DOrchestrator& view, std::string_view what, PrefilterSweep& sweep)
{
    const std::span<const SceneObject> objects = view.getObjects();
    const ScenePicker                  picker(objects);
    for (std::size_t row = 0; row < kScenePickRows; row += kPrefilterStride)
    {
        for (std::size_t column = 0; column < kScenePickColumns; column += kPrefilterStride)
        {
            const auto [x, y] = scenePickCellCentre(row, column);
            comparePrefilter(picker, objects, view.rayAt(x, y),
                             std::format("{} ({}, {})", what, row, column), sweep);
        }
    }
}

/// The sweep of the prefilter on the designs kPrefilterDesigns, each in its fitted view and after a
/// rocket drag (the objects turned with the rocket).
[[nodiscard]] PrefilterSweep sweepPrefilterOnDesigns()
{
    PrefilterSweep sweep;
    for (const std::string_view name : kPrefilterDesigns)
    {
        const Result<Figure3DPinDesign> design = loadSceneDesign(name);
        if (!design.has_value())
        {
            sweep.differences.push_back(std::format("{}: {}", name, design.error().message));
            continue;
        }
        const std::unique_ptr<Scene3DOrchestrator> view = designView(design->rocket());
        sweepPrefilter(*view, std::format("{} initial", name), sweep);
        dragView(*view, 120.0F, 40.0F, false);
        sweepPrefilter(*view, std::format("{} rocket-drag", name), sweep);
    }
    return sweep;
}

// The picker's prefilter (the probe's widened world bounds and slab test) picks on the objects of
// designs what the raycaster picks over every object (the same object, distance and component) at
// the centres of a quarter of the pins' grid's cells, fitted and with the rocket turned, though it
// leaves most objects out of most rays: Figure3DSceneGolden's picks are the click's.
TEST(ScenePickerOnDesigns, ThePrefilterPicksWhatEveryObjectPicks)
{
    const PrefilterSweep sweep = sweepPrefilterOnDesigns();
    EXPECT_EQ(sweep.differences, std::vector<std::string>{});
    EXPECT_EQ(sweep.rays, kPrefilterDesigns.size() * 2U * (kScenePickRows / kPrefilterStride) *
                              (kScenePickColumns / kPrefilterStride));
    EXPECT_GT(sweep.hits, 0U);
    EXPECT_LT(sweep.hits, sweep.rays);
    EXPECT_LT(sweep.candidates * 4U, sweep.selectable);
}

// -------------------------------------------------------------------------------- the click

/// The fin sets of @p rocket's tree.
[[nodiscard]] std::vector<const FinSet*> finSetsOf(std::span<const RocketComponent* const> tree)
{
    std::vector<const FinSet*> finSets;
    for (const RocketComponent* const component : tree)
    {
        if (const auto* const finSet = dynamic_cast<const FinSet*>(component); finSet != nullptr)
        {
            finSets.push_back(finSet);
        }
    }
    return finSets;
}

/// What the picks of a design's picked views found on its fins: the picks whose hit object belongs
/// to a fin set (the object's component, found in the rocket by its id, is a FinSet), the distinct
/// objects hit, and the picks whose selection (the pick's component, found in the rocket) is not
/// the fin set of the hit object.
struct FinSetPicks
{
    std::size_t           picks{0};
    std::set<std::size_t> objects;
    std::size_t           otherSelection{0};
};

/// FinSetPicks of the picks of @p picks on @p objects of @p rocket, whose one fin set is
/// @p finSet.
void collectFinSetPicks(const GridPicks& picks, std::span<const SceneObject> objects,
                        const Rocket& rocket, const FinSet& finSet, FinSetPicks& found)
{
    for (const std::optional<ScenePicker::Pick>& pick : picks)
    {
        if (!pick.has_value())
        {
            continue;
        }
        const auto* const hitFinSet =
            dynamic_cast<const FinSet*>(objects[pick->objectIndex].findComponentIn(rocket));
        if (hitFinSet == nullptr)
        {
            continue;
        }
        ++found.picks;
        found.objects.insert(pick->objectIndex);
        const RocketComponent* const selected =
            pick->componentId.has_value() ? rocket.findComponent(*pick->componentId) : nullptr;
        found.otherSelection += selected == hitFinSet && hitFinSet == &finSet ? 0U : 1U;
    }
}

/// The picks of the fins of @p rocket (whose one fin set is @p finSet) in the three picked views of
/// @p view (pickedViewsOf()).
[[nodiscard]] FinSetPicks finSetPicksOf(Scene3DOrchestrator& view, const Rocket& rocket,
                                        const FinSet& finSet)
{
    FinSetPicks found;
    for (const GridPicks& picks : pickedViewsOf(view))
    {
        collectFinSetPicks(picks, view.getObjects(), rocket, finSet, found);
    }
    return found;
}

/// The distinct model matrices of the objects @p indices of @p objects: one per fin instance (the
/// objects of one instance, its parts, share its matrix; every object turned alike since).
[[nodiscard]] std::vector<Matrix4f> distinctModelMatricesOf(std::span<const SceneObject> objects,
                                                            const std::set<std::size_t>& indices)
{
    std::vector<Matrix4f> matrices;
    for (const std::size_t index : indices)
    {
        const Matrix4f& matrix = objects[index].getModelMatrix();
        if (std::ranges::find(matrices, matrix) == matrices.end())
        {
            matrices.push_back(matrix);
        }
    }
    return matrices;
}

// A fin set's fins are objects of their own (one per fin and part, each with its instance's model
// matrix), and a click on any of them selects the fin set: in "A simple model rocket"'s fitted
// view, after a rocket drag and after a camera orbit, every pick of an object whose component
// (found in the rocket by the object's id) is a fin set selects that fin set (the pick's component,
// found in the rocket), and several fins (objects of distinct model matrices) are picked.
TEST(SceneClickOnDesigns, AFinInstanceSelectsItsFinSet)
{
    const Result<Figure3DPinDesign> design = loadSceneDesign("example_a_simple_model_rocket");
    ASSERT_TRUE(design.has_value()) << design.error().message;
    const std::vector<const RocketComponent*> tree    = design->components();
    const std::vector<const FinSet*>          finSets = finSetsOf(tree);
    ASSERT_EQ(finSets.size(), 1U);
    const FinSet&                              finSet = *finSets.front();
    const Rocket&                              rocket = design->rocket();
    const std::unique_ptr<Scene3DOrchestrator> view   = designView(rocket);

    const std::span<const SceneObject> objects = view->getObjects();
    const auto                         finObjects =
        std::ranges::count(objects, std::optional(finSet.getId()), &SceneObject::getComponentId);
    EXPECT_GE(finObjects, finSet.getFinCount());
    const FinSetPicks found = finSetPicksOf(*view, rocket, finSet);
    EXPECT_GT(found.picks, 0U);
    EXPECT_EQ(found.otherSelection, 0U);
    EXPECT_GE(distinctModelMatricesOf(view->getObjects(), found.objects).size(), 2U);
}

/// A camera of the design view (FOV 10 degrees, the window's aspect) looking at @p target from
/// the yaw @p yaw (0 from the side, pi/2 from behind, -pi/2 from the front) at the pitch 0, from
/// @p distance world units.
[[nodiscard]] Camera cameraLookingAt(const Vector3f& target, float yaw, float distance)
{
    Camera camera = Camera::builder()
                        .withFieldOfView(MathUtil::javaToRadians(10.0))
                        .withAspectRatio(2.0F)
                        .withClippingPlanes(0.1F, 100.0F)
                        .withFixedCenterOfInterest(false)
                        .build();
    camera.setAngleX(yaw);
    camera.setAngleY(0.0F);
    camera.setDistance(distance);
    camera.setCenterOfInterest(target);
    camera.update();
    return camera;
}

/// The viewport of the pins' runs.
[[nodiscard]] ViewportDimensions sceneRunViewport()
{
    return ViewportDimensions{kSceneRunWindowWidth, kSceneRunWindowHeight, kSceneRunWindowWidth,
                              kSceneRunWindowHeight};
}

/// What a click at the centre of the window picks when the camera looks at @p target from behind
/// the rocket (along the rocket's axis, towards its nose).
[[nodiscard]] std::optional<ScenePicker::Pick> pickFromBehind(const ScenePicker& picker,
                                                              const Vector3f&    target)
{
    const Camera camera =
        cameraLookingAt(target, static_cast<float>(std::numbers::pi / 2.0), 20.0F);
    return picker.pickAt(kSceneRunWindowWidth / 2, kSceneRunWindowHeight / 2, sceneRunViewport(),
                         camera);
}

/// The middle of the world bounds @p bounds, a quarter of its half height above its axis (off the
/// fans' centres).
[[nodiscard]] Vector3f aimOf(const ScenePicker::Bounds& bounds)
{
    const float y = (bounds[1] + bounds[4]) / 2.0F;
    return {(bounds[0] + bounds[3]) / 2.0F, y + ((bounds[4] - y) / 4.0F),
            (bounds[2] + bounds[5]) / 2.0F};
}

/// What the clicks on the motors of a scene found: how many motor objects there are, and how the
/// clicks differ from what they should select.
struct MotorClicks
{
    std::size_t              motors{0};
    std::vector<std::string> differences;
};

/// The differences of a click on the motor object @p index of @p objects (@p picker's), seen from
/// behind the rocket: it hits that object and selects its mount, a motor mount of @p rocket.
[[nodiscard]] std::vector<std::string> motorClickDifferences(const ScenePicker&           picker,
                                                             std::span<const SceneObject> objects,
                                                             std::size_t                  index,
                                                             const Rocket&                rocket)
{
    const SceneObject&                     motor = objects[index];
    const std::optional<ScenePicker::Pick> pick =
        pickFromBehind(picker, aimOf(ScenePicker::worldBoundsOf(motor)));
    if (!pick.has_value())
    {
        return {std::format("motor object {}: the click hits nothing", index)};
    }
    const RocketComponent* const mount      = motor.findComponentIn(rocket);
    const auto* const            motorMount = dynamic_cast<const MotorMount*>(mount);
    if (motorMount == nullptr || !motorMount->isMotorMount())
    {
        return {std::format("motor object {}: of no motor mount", index)};
    }
    std::vector<std::string> differences;
    if (pick->objectIndex != index)
    {
        differences.push_back(
            std::format("motor object {}: the click hits object {}", index, pick->objectIndex));
    }
    if (pick->componentId != mount->getId() ||
        SceneSelection::clickedComponentId(objects, index) != mount->getId())
    {
        differences.push_back(std::format("motor object {}: the click selects another", index));
    }
    return differences;
}

/// The clicks on every motor object of @p view's scene, seen from behind the rocket.
[[nodiscard]] MotorClicks motorClicksOf(const Scene3DOrchestrator& view, const Rocket& rocket)
{
    const std::span<const SceneObject> objects = view.getObjects();
    const ScenePicker                  picker(objects);
    MotorClicks                        clicks;
    for (std::size_t i = 0; i < objects.size(); ++i)
    {
        if (objects[i].isMotor())
        {
            ++clicks.motors;
            const std::vector<std::string> found =
                motorClickDifferences(picker, objects, i, rocket);
            clicks.differences.insert(clicks.differences.end(), found.begin(), found.end());
        }
    }
    return clicks;
}

// A motor is an object of its own, which turns with the rocket and is drawn with its own look, but
// a click on it selects its mount: in "Clustered motors", a click on each motor instance, seen
// from behind the rocket along its axis, hits that motor and selects the mount whose motor it is.
TEST(SceneClickOnDesigns, AMotorSelectsItsMount)
{
    const Result<Figure3DPinDesign> design = loadSceneDesign("example_clustered_motors");
    ASSERT_TRUE(design.has_value()) << design.error().message;
    const std::unique_ptr<Scene3DOrchestrator> view   = designView(design->rocket());
    const MotorClicks                          clicks = motorClicksOf(*view, design->rocket());
    EXPECT_GE(clicks.motors, 2U);
    EXPECT_EQ(clicks.differences, std::vector<std::string>{});
}

/// OpenRocket's origin axes (RocketMeshBuilder.createOriginAxes(), which Milestone 6 run 4 (O2)
/// adds to prepareSnapshot()): one arrow mesh of a shaft of 0.8 by 0.01 and a head of 0.2 by 0.04,
/// scaled by 2, along x, turned 90 degrees about z (y) and about y (z); not selectable, on top.
[[nodiscard]] std::vector<SceneObject> originAxes()
{
    const auto arrow =
        std::make_shared<const Mesh>(AxesGenerator::createArrowMesh(0.8F, 0.01F, 0.2F, 0.04F));
    const auto               angle = static_cast<float>(MathUtil::javaToRadians(90.0));
    std::vector<SceneObject> axes;
    axes.push_back(SceneObject::originAxis(arrow, Material3D{}, true));
    axes.back().getModelMatrix().scale(2.0F);
    axes.push_back(SceneObject::originAxis(arrow, Material3D{}, true));
    axes.back().getModelMatrix().rotate(angle, 0.0F, 0.0F, 1.0F).scale(2.0F);
    axes.push_back(SceneObject::originAxis(arrow, Material3D{}, true));
    axes.back().getModelMatrix().rotate(angle, 0.0F, 1.0F, 0.0F).scale(2.0F);
    for (SceneObject& axis : axes)
    {
        axis.setSelectable(false);
    }
    return axes;
}

/// What the rays of a window column found about the origin axes.
struct AxisRays
{
    /// Rays that meet an axis, and those where the axis lies before the object picked.
    std::size_t axisHits{0};
    std::size_t axisInFront{0};
    /// Picks that differ from the picks without the axes, and picks of an axis.
    std::size_t differing{0};
    std::size_t axisPicks{0};
};

/// The nearest distance along @p ray at which it meets one of the origin axes among @p objects,
/// or nullopt.
[[nodiscard]] std::optional<float> nearestAxisHit(const Raycaster&             ray,
                                                  std::span<const SceneObject> objects)
{
    std::optional<float> nearest;
    for (const SceneObject& object : objects)
    {
        if (object.isOriginAxis())
        {
            const float distance = ray.intersects(*object.getMesh(), object.getModelMatrix());
            if (distance >= 0.0F && (!nearest.has_value() || distance < *nearest))
            {
                nearest = distance;
            }
        }
    }
    return nearest;
}

/// The window rows of the axis sweep: every kAxisRowStride-th (in the front view every ray runs
/// along the whole rocket, whose every object it meets: a few seconds for every row).
constexpr int kAxisRowStride = 4;

/// The rays of the centre column of the window (every kAxisRowStride-th window row) of @p camera,
/// picked over @p withAxes (the design's objects and the origin axes after them) and @p without
/// (the design's objects alone).
void sweepAxisColumn(const Camera& camera, std::span<const SceneObject> withAxes,
                     std::span<const SceneObject> without, AxisRays& found)
{
    const ScenePicker        picker(withAxes);
    const ScenePicker        reference(without);
    const ViewportDimensions viewport = sceneRunViewport();
    for (int y = 0; y < kSceneRunWindowHeight; y += kAxisRowStride)
    {
        const Raycaster ray = ScenePicker::rayAt(kSceneRunWindowWidth / 2, y, viewport, camera);
        const std::optional<ScenePicker::Pick> pick = picker.pick(ray);
        found.differing += pick == reference.pick(ray) ? 0U : 1U;
        found.axisPicks += pick.has_value() && withAxes[pick->objectIndex].isOriginAxis() ? 1U : 0U;
        if (const std::optional<float> axis = nearestAxisHit(ray, withAxes); axis.has_value())
        {
            ++found.axisHits;
            found.axisInFront += pick.has_value() && *axis < pick->distance ? 1U : 0U;
        }
    }
}

/// sweepAxisColumn() from the side (the column runs up the y axis's arrow) and from the front
/// (the column meets the y axis's arrow before the nose cone), both looking at (0, 0.5, 0).
[[nodiscard]] AxisRays sweepAxes(std::span<const SceneObject> withAxes,
                                 std::span<const SceneObject> without)
{
    AxisRays       found;
    const Vector3f target(0.0F, 0.5F, 0.0F);
    sweepAxisColumn(cameraLookingAt(target, 0.0F, 10.0F), withAxes, without, found);
    sweepAxisColumn(cameraLookingAt(target, static_cast<float>(-std::numbers::pi / 2.0), 10.0F),
                    withAxes, without, found);
    return found;
}

/// @p objects with the origin axes among them made selectable.
[[nodiscard]] std::vector<SceneObject> withSelectableAxes(std::span<const SceneObject> objects)
{
    std::vector<SceneObject> selectable(objects.begin(), objects.end());
    for (SceneObject& object : selectable)
    {
        object.setSelectable(object.isSelectable() || object.isOriginAxis());
    }
    return selectable;
}

/// How many of @p objects belong to the rocket (component parts and motors).
[[nodiscard]] std::size_t rocketObjectCount(std::span<const SceneObject> objects)
{
    return static_cast<std::size_t>(std::ranges::count_if(objects, &SceneObject::isRocketObject));
}

// The origin axes are never picked: with OpenRocket's three axes in the scene of "A simple model
// rocket" (at the nose's tip), every ray of a window column that runs up the y axis's arrow, from
// the side and from the front (where the arrow lies before the nose cone), picks what it picks
// without the axes, and none picks an axis; the same axes made selectable would be picked.
TEST(SceneClickOnDesigns, TheOriginAxesAreNeverPicked)
{
    const Result<Figure3DPinDesign> design = loadSceneDesign("example_a_simple_model_rocket");
    ASSERT_TRUE(design.has_value()) << design.error().message;
    const std::vector<SceneObject>             axes     = originAxes();
    const std::unique_ptr<Scene3DOrchestrator> view     = designView(design->rocket(), axes);
    const std::span<const SceneObject>         withAxes = view->getObjects();
    ASSERT_EQ(rocketObjectCount(withAxes) + axes.size(), withAxes.size());
    const std::vector<SceneObject> without(withAxes.begin(), withAxes.end() - 3);

    const AxisRays found = sweepAxes(withAxes, without);
    EXPECT_EQ(found.axisPicks, 0U);
    EXPECT_EQ(found.differing, 0U);
    EXPECT_GT(found.axisHits, 0U);
    EXPECT_GT(found.axisInFront, 0U);
    EXPECT_GT(sweepAxes(withSelectableAxes(withAxes), without).axisPicks, 0U);
}

/// The components a case's lines @p lines name, by id.
[[nodiscard]] std::set<Uuid> idsOf(std::span<RocketComponent* const> components,
                                   std::span<const std::size_t>      lines)
{
    std::set<Uuid> ids;
    for (const std::size_t line : lines)
    {
        ids.insert(components[line]->getId());
    }
    return ids;
}

/// How many of @p ids @p among holds.
[[nodiscard]] std::size_t countAmong(const std::set<Uuid>& ids, const std::set<Uuid>& among)
{
    return static_cast<std::size_t>(
        std::ranges::count_if(ids, [&among](const Uuid& id) { return among.contains(id); }));
}

/// How many of @p ids the objects of @p view's scene belong to.
[[nodiscard]] std::size_t objectsOf(const std::set<Uuid>& ids, const Scene3DOrchestrator& view)
{
    return countAmong(ids, objectComponentsOf(view.getObjects()));
}

/// How many of @p ids the clicks on @p view's grid select, in the three picked views
/// (pickedViewsOf()).
[[nodiscard]] std::size_t picksOf(const std::set<Uuid>& ids, Scene3DOrchestrator& view)
{
    return countAmong(ids, pickedComponentsOf(pickedViewsOf(view)));
}

/// Whether one of the objects of @p view's scene is a motor.
[[nodiscard]] bool hasMotorObject(const Scene3DOrchestrator& view)
{
    return std::ranges::any_of(view.getObjects(), &SceneObject::isMotor);
}

// What the view does not draw it does not pick (RocketMeshBuilder.java:254-258): in the case
// "hidden-components", a hidden mount (with its motor, which sticks out of the body tube) and a
// hidden fin set have no object, and no click in the three picked views selects them; shown, they
// have objects (the motor among them) and clicks select them.
TEST(SceneClickOnDesigns, AHiddenComponentAndItsMotorAreNotHit)
{
    Result<Figure3DPinCase> replayed = replaySceneCase("hidden-components");
    ASSERT_TRUE(replayed.has_value()) << replayed.error().message;
    ASSERT_EQ(replayed->components.size(), 3U);
    const std::set<Uuid> hidden = idsOf(replayed->components, std::array<std::size_t, 2>{1, 2});

    std::unique_ptr<Scene3DOrchestrator> view = designView(*replayed->rocket);
    EXPECT_EQ(objectsOf(hidden, *view), 0U);
    EXPECT_FALSE(hasMotorObject(*view));
    EXPECT_EQ(picksOf(hidden, *view), 0U);

    replayed->components[1]->setVisible(true);
    replayed->components[2]->setVisible(true);
    view = designView(*replayed->rocket);
    EXPECT_EQ(objectsOf(hidden, *view), 2U);
    EXPECT_TRUE(hasMotorObject(*view));
    EXPECT_EQ(picksOf(hidden, *view), 2U);
}

// The components of an inactive stage are not drawn (FlightConfiguration::getActiveInstances())
// and so not picked: in the case "inactive-stage", the inactive booster's body tube and fin set
// have no object and no click in the three picked views selects them; with the stage active they
// have objects and clicks select them.
TEST(SceneClickOnDesigns, AnInactiveStageIsNotHit)
{
    Result<Figure3DPinCase> replayed = replaySceneCase("inactive-stage");
    ASSERT_TRUE(replayed.has_value()) << replayed.error().message;
    ASSERT_EQ(replayed->components.size(), 4U);
    ASSERT_EQ(replayed->stages.size(), 2U);
    const std::set<Uuid> booster = idsOf(replayed->components, std::array<std::size_t, 2>{2, 3});

    std::unique_ptr<Scene3DOrchestrator> view = designView(*replayed->rocket);
    EXPECT_EQ(objectsOf(booster, *view), 0U);
    EXPECT_EQ(picksOf(booster, *view), 0U);

    replayed->rocket->getSelectedConfiguration().setStageActive(
        replayed->stages[1]->getStageNumber(), true);
    view = designView(*replayed->rocket);
    EXPECT_EQ(objectsOf(booster, *view), 2U);
    EXPECT_EQ(picksOf(booster, *view), 2U);
}

}  // namespace
}  // namespace QtRocket::Test
