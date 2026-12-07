// Figure3DSceneGolden (Milestone 6's exit E1, the third core golden): QtRocket's 3D design view
// against the gui-pins family figure3d-scene (README.md, "figure3d-scene"), design by design. Each
// design of OpenDesignsExitGolden is loaded and settled as the probe loads it (G1's
// loadFigure3DPinDesign()), each case of cases.json replayed (replayFigure3DPinCase()); its view is
// a Scene3DOrchestrator, made as Scene3DOrchestrator.create() makes it (the application's default
// preferences under the design's own), given the scene's objects and fitted as
// GLScenePanel.createScene() does it (the snapshot of the selected configuration at the view's
// quality, RocketMeshBuilder::buildSnapshot() and prepareSnapshot(), unrotated, then
// replaceRocketObjects(), then focusOnRocket()), and driven through the family's 19 steps by the
// probe's input handed over as the GUI's interaction hands it (SceneInput: a drag's button and
// first movement, the wheel's notches at a window point, F, the zoom selector, zoom to fit, a
// resize), each step a frame. It compares the components the objects select (the run's
// "components": tree index, class and name, the codes in order); after each step the camera and
// the scene (sceneCameraDifferences()); after the steps that pick ("initial", "rocket-drag" and
// "camera-orbit": the objects turned with the rocket by the drag, incrementally, as OpenRocket
// turns them, and back by zoom to fit), the rays of the pinned cells through the framebuffer
// (scenePickRayDifferences()), the component picked at the centre of each of the 40 x 20 cells
// (ScenePicker over the view's objects: the nearest selectable hit, a motor's mount;
// scenePickDifferences(): the neighbour rule and its converse) and the samples
// (scenePickSampleDifferences(): the component exactly, the hit's distance). The cases: the six of
// cases.txt at HIGH (the fixed geometry of OpenRocket bugs 104, 106, 107 and 108, a hidden mount
// and fin set, an inactive stage), "A simple model rocket" in a framebuffer of 1000 x 500 (its
// camera the design's, its rays and picks at the rounded framebuffer pixels) and with the drag
// sensitivities 2.5 and 0.3.
//
// One ctest process per design (parametrized by design: every quality and step of a design in one
// test), each reading only its design's pins (loadFigure3DSceneDesignPins()); the picker's
// prefilter (ScenePinsProbe.candidates(), the probe's own) keeps the 2,400 picks of a run bounded
// (scene_click_design_tests.cpp shows on designs' objects that it picks what every object
// picks).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <map>
#include <optional>
#include <ostream>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/RocketSceneSnapshot.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/ScenePicker.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DMeshPins.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "figure3d/Figure3DScenePins.h"
#include "figure3d/Figure3DSceneSupport.h"

namespace QtRocket::Test
{
namespace
{

using Mismatches = std::vector<std::string>;

/// The relative tolerance of the rocket's bounds: the probe writes a double with 8 significant
/// digits (CanonicalJson.f64(), "%.7e"), which is within 5e-8 of it relative to its magnitude;
/// QtRocket's doubles are Java's but for libm's last bits. (A bound of 0 is written "0".)
constexpr double kBoundsTolerance = 1e-7;
/// The absolute floor of that tolerance, for a bound of 0 but for rounding.
constexpr double kBoundsFloor = 1e-12;

/// The cases of cases.json that have a run, in its order: the six of cases.txt, the scaled run and
/// the two sensitivities (its two "marker" cases are Figure3DSceneMarkerGolden's).
constexpr std::array<std::string_view, 9> kSceneCaseRuns{
    "tube-fins",   "mass-component-off-axis", "motor-in-unticked-mount",
    "fins-canted", "hidden-components",       "inactive-stage",
    "scaled-1.25", "sensitivity-2.5",         "sensitivity-0.3",
};

/// A run of the family: a design of OpenDesignsExitGolden, or a case of cases.json.
struct SceneGoldenRun
{
    std::string name;
    bool        isCase{false};
};

/// gtest's printer of a run (its name, not its bytes).
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const SceneGoldenRun& run, std::ostream* out)
{
    *out << (run.isCase ? "case " : "") << run.name;
}

/// Every design of the family (figure3DPinDesigns(): the goldens' manifest, which the index
/// follows; Figure3DSceneGoldenRuns checks it), then every case with a run.
[[nodiscard]] std::vector<SceneGoldenRun> sceneGoldenRuns()
{
    std::vector<SceneGoldenRun> runs;
    const auto                  designs = figure3DPinDesigns();
    if (designs.has_value())
    {
        for (const auto& [name, kind] : *designs)
        {
            runs.push_back(SceneGoldenRun{.name = name, .isCase = false});
        }
    }
    for (const std::string_view name : kSceneCaseRuns)
    {
        runs.push_back(SceneGoldenRun{.name = std::string(name), .isCase = true});
    }
    return runs;
}

/// Whether @p c is no letter and no digit of ASCII (a test's name has those alone).
[[nodiscard]] bool isNotNameCharacter(char c) noexcept
{
    const bool digit  = c >= '0' && c <= '9';
    const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    return !digit && !letter;
}

/// The test's name of a run: the design's, or "case_" and the case's, with '_' for anything but a
/// letter or a digit ("case_scaled_1_25").
[[nodiscard]] std::string sceneGoldenRunName(const ::testing::TestParamInfo<SceneGoldenRun>& param)
{
    std::string name = param.param.isCase ? "case_" + param.param.name : param.param.name;
    std::ranges::replace_if(name, isNotNameCharacter, '_');
    return name;
}

/// What a run sets on the view besides the preferences' defaults (the probe's own inputs, which
/// the run records in its settings).
struct RunSettings
{
    /// A case's quality (ScenePinsProbe.caseConfiguration()).
    std::optional<MeshPinQuality> quality;
    /// A sensitivity case's drag sensitivity (ScenePinsProbe.sensitivity()).
    std::optional<double> dragSensitivity;
};

/// The name of @p quality as the pins write it.
[[nodiscard]] std::string qualityName(RenderQuality quality)
{
    for (const MeshPinQuality pinned :
         {MeshPinQuality::LOW, MeshPinQuality::MEDIUM, MeshPinQuality::HIGH})
    {
        if (renderQualityOf(pinned) == quality)
        {
            return std::string(meshPinQualityName(pinned));
        }
    }
    return "?";
}

/// The differences of @p rocket's bounds (Rocket::getBoundingBox(), which the camera fits) from
/// the run's.
void appendBoundsMismatches(const Rocket& rocket, const SceneRunPin& run, std::string_view what,
                            Mismatches& out)
{
    const BoundingBox           bounds = rocket.getBoundingBox();
    const std::array<double, 6> values{bounds.min().x, bounds.min().y, bounds.min().z,
                                       bounds.max().x, bounds.max().y, bounds.max().z};
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const double pin = run.bounds.at(i);
        if (std::abs(values.at(i) - pin) > (kBoundsTolerance * std::abs(pin)) + kBoundsFloor)
        {
            out.push_back(
                std::format("{}: bounds[{}] {} instead of {}", what, i, values.at(i), pin));
        }
    }
}

/// The differences of @p view's 3D settings from the run's.
void appendSettingsMismatches(const Scene3DOrchestrator& view, const SceneRunPin& run,
                              std::string_view what, Mismatches& out)
{
    const RenderingConfiguration& configuration = view.getRenderingConfiguration();
    const std::string             quality = qualityName(configuration.getQuality().getQuality());
    if (quality != run.settings.quality)
    {
        out.push_back(
            std::format("{}: quality {} instead of {}", what, quality, run.settings.quality));
    }
    if (configuration.getVisualEffects().isRotateRocketOnDrag() != run.settings.rotateRocketOnDrag)
    {
        out.push_back(std::format("{}: another rotateRocketOnDrag", what));
    }
    // The pins write the float of the setting as its shortest decimal (CanonicalJson.f32()).
    const float sensitivity = configuration.getVisualEffects().getDragRotationSensitivity();
    if (sensitivity != static_cast<float>(run.settings.dragSensitivity))
    {
        out.push_back(std::format("{}: drag sensitivity {} instead of {}", what, sensitivity,
                                  run.settings.dragSensitivity));
    }
}

/// A run's design: its components in tree order (the pins' "tree" indices) and each one's index by
/// its id (what a scene object holds).
class RunTree
{
public:
    explicit RunTree(std::span<const RocketComponent* const> components)
      : m_components(components.begin(), components.end())
    {
        for (std::size_t i = 0; i < m_components.size(); ++i)
        {
            m_indices.emplace(m_components.at(i)->getId(), i);
        }
    }

    /// The component at the tree index @p index.
    [[nodiscard]] const RocketComponent& at(std::size_t index) const
    {
        return *m_components.at(index);
    }

    /// The tree index of the component @p id, or nullopt for none of the tree's.
    [[nodiscard]] std::optional<std::size_t> indexOf(const Uuid& id) const
    {
        const auto found = m_indices.find(id);
        return found == m_indices.end() ? std::nullopt : std::optional(found->second);
    }

private:
    std::vector<const RocketComponent*> m_components;
    std::map<Uuid, std::size_t>         m_indices;
};

/// The tree index of the component @p id selects, or nullopt with a mismatch for an object of no
/// component or of a component outside the tree.
[[nodiscard]] std::optional<std::size_t> selectedTreeIndex(const std::optional<Uuid>& id,
                                                           const RunTree&             tree,
                                                           std::string_view what, Mismatches& out)
{
    if (!id.has_value())
    {
        out.push_back(std::format("{}: a selectable object of no component", what));
        return std::nullopt;
    }
    const std::optional<std::size_t> index = tree.indexOf(*id);
    if (!index.has_value())
    {
        out.push_back(std::format("{}: an object of a component outside the tree", what));
    }
    return index;
}

/// The differences of the components @p objects select (SceneSelection::clickedComponentId() of
/// each selectable object: its component, a motor's mount) from the run's "components" (each with
/// its tree index, class and name, the codes @p codes in tree order).
void appendComponentMismatches(std::span<const SceneObject> objects, const RunTree& tree,
                               const SceneRunPin& run, std::string_view codes,
                               std::string_view what, Mismatches& out)
{
    std::set<std::size_t> selected;
    for (std::size_t i = 0; i < objects.size(); ++i)
    {
        if (objects[i].isSelectable())
        {
            const std::optional<std::size_t> index =
                selectedTreeIndex(SceneSelection::clickedComponentId(objects, i), tree, what, out);
            if (index.has_value())
            {
                selected.insert(*index);
            }
        }
    }
    if (selected.size() != run.components.size())
    {
        out.push_back(std::format("{}: the objects select {} components instead of {}", what,
                                  selected.size(), run.components.size()));
        return;
    }
    std::size_t position = 0;
    for (const std::size_t index : selected)
    {
        const SceneComponentPin& pin       = run.components.at(position);
        const RocketComponent&   component = tree.at(index);
        const char code = position < codes.size() ? codes.at(position) : kScenePickNothing;
        if (pin.tree != index || pin.className != className(component.kind()) ||
            pin.name != component.getName() || pin.code != code)
        {
            out.push_back(
                std::format("{}: the selected component {} is {} {} '{}' ({}), not {} {} "
                            "'{}' ({})",
                            what, position, index, className(component.kind()), component.getName(),
                            code, pin.tree, pin.className, pin.name, pin.code));
        }
        ++position;
    }
}

/// QtRocket's picks of a step's grid: each cell's component (ScenePickValues) and the distance of
/// its hit along the cell centre's ray (0 where nothing is hit).
struct GridPicks
{
    ScenePickValues    values;
    std::vector<float> distances;
};

/// What @p view picks at the centre of each cell of the grid (ScenePicker over its objects as they
/// are, the ray of Scene3DOrchestrator::rayAt(), as ScenePinsProbe.pick() casts it), in row-major
/// order.
[[nodiscard]] GridPicks gridPicksOf(const Scene3DOrchestrator& view, const RunTree& tree,
                                    std::string_view what, Mismatches& out)
{
    const ScenePicker picker(view.getObjects());
    GridPicks         grid;
    grid.values.cells.reserve(kScenePickRows * kScenePickColumns);
    grid.distances.reserve(kScenePickRows * kScenePickColumns);
    for (std::size_t row = 0; row < kScenePickRows; ++row)
    {
        for (std::size_t column = 0; column < kScenePickColumns; ++column)
        {
            const auto [x, y]                             = scenePickCellCentre(row, column);
            const std::optional<ScenePicker::Pick> picked = picker.pick(view.rayAt(x, y));
            if (picked.has_value())
            {
                grid.values.cells.push_back(
                    selectedTreeIndex(picked->componentId, tree, what, out));
                grid.distances.push_back(picked->distance);
            }
            else
            {
                grid.values.cells.emplace_back();
                grid.distances.push_back(0.0F);
            }
        }
    }
    return grid;
}

/// The differences of @p view's picks after a step from the pinned @p pick of @p run: the grid
/// (the neighbour rule and its converse) and the samples (the component of the sample's cell
/// exactly, its hit's distance).
void appendPickMismatches(const Scene3DOrchestrator& view, const RunTree& tree,
                          const SceneRunPin& run, const ScenePickPin& pick, std::string_view what,
                          Mismatches& out)
{
    const GridPicks grid  = gridPicksOf(view, tree, what, out);
    Mismatches      found = scenePickDifferences(run, pick, grid.values, what);
    out.insert(out.end(), found.begin(), found.end());
    for (const ScenePickSamplePin& sample : pick.samples)
    {
        const std::size_t cell = (sample.row * kScenePickColumns) + sample.column;
        found                  = scenePickSampleDifferences(sample, grid.values.cells.at(cell),
                                                            grid.distances.at(cell), what);
        out.insert(out.end(), found.begin(), found.end());
    }
}

/// The differences of @p view's camera and scene after the step @p step from the run's, and of
/// its rays and picks where the step picks.
void appendStepMismatches(const Scene3DOrchestrator& view, const RunTree& tree,
                          const SceneRunPin& run, std::string_view step, std::string_view what,
                          Mismatches& out)
{
    const SceneCameraPin* const pin = run.step(step);
    if (pin == nullptr)
    {
        out.push_back(std::format("{}: no step {}", what, step));
        return;
    }
    const std::string where = std::format("{} {}", what, step);
    Mismatches        found = sceneCameraDifferences(*pin, sceneCameraValuesOf(view), where);
    out.insert(out.end(), found.begin(), found.end());
    if (const ScenePickPin* const pick = run.pick(step); pick != nullptr)
    {
        found = scenePickRaysDifferences(view, *pick, where);
        out.insert(out.end(), found.begin(), found.end());
        appendPickMismatches(view, tree, run, *pick, where, out);
    }
}

/// The run of the family on @p rocket's design view (@p tree its components in tree order, @p codes
/// the family's codes) as ScenePinsProbe.run() makes it and ScenePinsProbe.steps() drives it: the
/// differences of the bounds, the settings, the selected components, and the camera, the rays and
/// the picks after every step.
[[nodiscard]] Mismatches runMismatches(const Rocket& rocket, const RunTree& tree,
                                       const SceneRunPin& run, const RunSettings& settings,
                                       std::string_view codes, std::string_view what)
{
    Mismatches out;
    appendBoundsMismatches(rocket, run, what, out);
    if (run.viewport[0] != kSceneRunWindowWidth || run.viewport[1] != kSceneRunWindowHeight)
    {
        out.push_back(std::format("{}: a window of another size", what));
        return out;
    }
    // Scene3DOrchestrator.create(): the application's defaults (a fresh store) under the design's.
    const InMemoryPreferences preferences;
    Scene3DOrchestrator view(rocket, preferences, run.viewport[0], run.viewport[1], run.viewport[2],
                             run.viewport[3]);
    if (settings.quality.has_value())
    {
        view.getRenderingConfiguration().getQuality().setQuality(
            renderQualityOf(*settings.quality));
    }
    if (settings.dragSensitivity.has_value())
    {
        view.getRenderingConfiguration().getVisualEffects().setDragRotationSensitivity(
            static_cast<float>(*settings.dragSensitivity));
    }
    appendSettingsMismatches(view, run, what, out);

    // GLScenePanel.createScene(): the scene's objects (rebuildRocketScene(false): the snapshot of
    // the selected configuration at the view's quality, unrotated, the rocket's rotation applied),
    // focusOnRocket(), then the first frame.
    const RenderingConfiguration& configuration = view.getRenderingConfiguration();
    const RocketSceneSnapshot snapshot = RocketMeshBuilder::buildSnapshot(rocket, configuration);
    view.replaceRocketObjects(RocketMeshBuilder::prepareSnapshot(snapshot, configuration, {}));
    appendComponentMismatches(view.getObjects(), tree, run, codes, what, out);
    view.focusOnRocket();
    view.update();
    const std::vector<std::string>& steps = sceneProbeStepNames();
    appendStepMismatches(view, tree, run, steps.front(), what, out);
    for (std::size_t i = 1; i < steps.size(); ++i)
    {
        if (!applySceneProbeStep(view, steps.at(i), run.viewport))
        {
            out.push_back(std::format("{}: no step {}", what, steps.at(i)));
            return out;
        }
        appendStepMismatches(view, tree, run, steps.at(i), what, out);
    }
    return out;
}

/// The differences of the design @p name's run, the design loaded and settled.
[[nodiscard]] Mismatches designRunMismatches(std::string_view name)
{
    const Result<Figure3DScenePins> pins =
        loadFigure3DSceneDesignPins(figure3DScenePinsDirectory(), name);
    if (!pins.has_value())
    {
        return {pins.error().message};
    }
    const auto listed = std::ranges::find(pins->index, name, &SceneIndexDesignPin::design);
    const SceneDesignPin* const document = pins->design(name);
    if (listed == pins->index.end() || document == nullptr)
    {
        return {std::format("{}: not in the family", name)};
    }
    const Result<Figure3DPinDesign> design =
        loadFigure3DPinDesign(listed->design, listed->kind, listed->file);
    if (!design.has_value())
    {
        return {std::format("{}: {}", name, design.error().message)};
    }
    Mismatches        out;
    const std::string selected = design->rocket().getSelectedConfiguration().getId().toString();
    if (selected != document->configuration)
    {
        out.push_back(std::format("{}: the configuration {} is selected, not {}", name, selected,
                                  document->configuration));
    }
    Mismatches found = runMismatches(design->rocket(), RunTree(design->components()), document->run,
                                     {}, pins->constants.codes, name);
    out.insert(out.end(), found.begin(), found.end());
    return out;
}

/// The differences of the case @p pin's run: a case of cases.txt replayed and settled, or the
/// scaled or a sensitivity run of its design, loaded and settled.
[[nodiscard]] Mismatches caseRunMismatches(const Figure3DScenePins& pins, const SceneCasePin& pin)
{
    const std::string what = "case " + pin.name;
    if (!pin.run.has_value())
    {
        return {std::format("{}: no run", what)};
    }
    if (pin.kind == "case")
    {
        const Result<Figure3DPinCase> replayed =
            replayFigure3DPinCase(pin.components, pin.stagesActive);
        if (!replayed.has_value())
        {
            return {std::format("{}: {}", what, replayed.error().message)};
        }
        return runMismatches(*replayed->rocket, RunTree(replayed->treeComponents()), *pin.run,
                             {.quality = pin.quality, .dragSensitivity = std::nullopt},
                             pins.constants.codes, what);
    }
    const auto listed = std::ranges::find(pins.index, pin.design, &SceneIndexDesignPin::design);
    if (listed == pins.index.end())
    {
        return {std::format("{}: no design {}", what, pin.design)};
    }
    const Result<Figure3DPinDesign> design =
        loadFigure3DPinDesign(listed->design, listed->kind, listed->file);
    if (!design.has_value())
    {
        return {std::format("{}: {}", what, design.error().message)};
    }
    RunSettings settings;
    if (pin.kind == "sensitivity")
    {
        settings.dragSensitivity = pin.run->settings.dragSensitivity;
    }
    return runMismatches(design->rocket(), RunTree(design->components()), *pin.run, settings,
                         pins.constants.codes, what);
}

/// The differences of the case @p name's run.
[[nodiscard]] Mismatches caseRunMismatches(std::string_view name)
{
    const Result<Figure3DScenePins> pins = loadFigure3DSceneCasePins(figure3DScenePinsDirectory());
    if (!pins.has_value())
    {
        return {pins.error().message};
    }
    const SceneCasePin* const pin = pins->findCase(name);
    if (pin == nullptr)
    {
        return {std::format("no case {}", name)};
    }
    return caseRunMismatches(*pins, *pin);
}

class Figure3DSceneGolden : public ::testing::TestWithParam<SceneGoldenRun>
{ };

// The design view of the design or case (Scene3DOrchestrator: OpenRocket's camera of FOV 10
// degrees, the design's settings over the defaults, the scene's objects of the snapshot at the
// view's quality, the fit to its bounds) through the 19 steps, each as the GUI's input gives it:
// the objects select the run's components; every step's camera, controller, rocket rotation,
// marker and light are OpenRocket's within O-M6-12 (1e-5 max(1, |v|)); after "initial",
// "rocket-drag" and "camera-orbit" the rays of the cells (0, 0), (10, 20) and (19, 39) too,
// through the framebuffer (1.25 times the window in "scaled-1.25", where 12.5 rounds to 13), the
// component picked at each cell's centre (the pinned one of the cell or of a neighbour, and every
// pinned pick found within a cell of where it is pinned) and each sample's component and distance.
TEST_P(Figure3DSceneGolden, TheCameraThePicksAndTheRaysFollowEveryStep)
{
    const SceneGoldenRun& run = GetParam();
    EXPECT_EQ(run.isCase ? caseRunMismatches(run.name) : designRunMismatches(run.name),
              Mismatches{});
}

INSTANTIATE_TEST_SUITE_P(Runs, Figure3DSceneGolden, ::testing::ValuesIn(sceneGoldenRuns()),
                         sceneGoldenRunName);

/// The family's designs in its index's order.
[[nodiscard]] std::vector<std::string> indexDesigns(const Figure3DScenePins& pins)
{
    std::vector<std::string> names;
    names.reserve(pins.index.size());
    for (const SceneIndexDesignPin& listed : pins.index)
    {
        names.push_back(listed.design);
    }
    return names;
}

/// The family's cases that have a run, in cases.json's order.
[[nodiscard]] std::vector<std::string> casesWithRuns(const Figure3DScenePins& pins)
{
    std::vector<std::string> names;
    for (const SceneCasePin& pin : pins.cases)
    {
        if (pin.run.has_value())
        {
            names.push_back(pin.name);
        }
    }
    return names;
}

/// The runs of Figure3DSceneGolden: the designs' names, then the cases'.
[[nodiscard]] std::pair<std::vector<std::string>, std::vector<std::string>> testedRuns()
{
    std::pair<std::vector<std::string>, std::vector<std::string>> runs;
    for (const SceneGoldenRun& run : sceneGoldenRuns())
    {
        (run.isCase ? runs.second : runs.first).push_back(run.name);
    }
    return runs;
}

// Figure3DSceneGolden runs every design and every case with a run that the family holds, and the
// probe's steps are the family's.
TEST(Figure3DSceneGoldenRuns, AreTheFamilysDesignsCasesAndSteps)
{
    const Result<Figure3DScenePins> pins = loadFigure3DSceneCasePins(figure3DScenePinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const auto [designs, cases] = testedRuns();
    EXPECT_EQ(designs.size(), 66U);
    EXPECT_EQ(designs, indexDesigns(*pins));
    EXPECT_EQ(cases, casesWithRuns(*pins));
    EXPECT_EQ(sceneProbeStepNames(), pins->constants.steps);
}

}  // namespace
}  // namespace QtRocket::Test
