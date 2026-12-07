// The 3D view's materials, bindings and draws (Material3DFactory, MaterialBinding,
// TransparencyPolicy and the FramePlan; Milestone 6, run 2, part M1; the exit E1's second golden)
// against the gui-pins family figure3d-materials (tests/data/goldens/gui/figure3d-materials/;
// README.md, "figure3d-materials"), within the tolerances of decision O-M6-12
// (Figure3DMaterialPinChecks.h; the values are Figure3DMaterialSupport.h's):
// - Figure3DMaterialGolden, one test per design of the index (the 66 designs of
//   OpenDesignsExitGolden, each with its own pins alone): the scene's objects of its selected
//   flight configuration at HIGH (RocketMeshBuilder's snapshot and objects, a decal whose image the
//   document cannot read without a texture), grouped per component and role as the pins group them,
//   each with its instances, its material and, in "3D Finished", "3D Unfinished" and "3D Figure",
//   the frame plan's binding and draws; the motors' identities; and, for a design's own document
//   (not an example's re-save with its example's values), Java's values of each fix the document
//   records (OpenRocket bugs 115-117, group C's), taken back one fix at a time
//   (withJavaValuesOf()), refused in every object the fix changes;
// - Figure3DMaterialGoldenCases: every case of cases.json replayed with QtRocket's setters on its
//   design (save-as-default-style, bug 117; decal-mirror, bug 115; translucent-paints; qualities;
//   fin-set-inside; hidden-component), each record compared, and Java's values of every fix of
//   cases.json refused in every record object the fix changes.

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>  // IWYU pragma: keep (Result<nlohmann::json> needs the complete type)
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/RocketSceneSnapshot.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DMaterialPinChecks.h"
#include "figure3d/Figure3DMaterialPins.h"
#include "figure3d/Figure3DMaterialSupport.h"
#include "figure3d/Figure3DMeshPins.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{
namespace
{

using Differences = std::vector<std::string>;

/// The designs' modes, the pins' order.
constexpr std::array kAllModes{MaterialPinMode::FINISHED, MaterialPinMode::UNFINISHED,
                               MaterialPinMode::XRAY};

void appendAll(Differences& out, const Differences& differences)
{
    out.insert(out.end(), differences.begin(), differences.end());
}

/// The designs of the family's index.json, in its order (the test's parameters; empty when the
/// index does not read, which Figure3DMaterialGoldenCases.ListsEveryDesignOfTheIndex reports).
[[nodiscard]] std::vector<std::string> pinnedDesignNames()
{
    const Result<nlohmann::json> index =
        loadGoldenJson(figure3DMaterialPinsDirectory() / "index.json");
    std::vector<std::string> names;
    if (!index.has_value() || !index->contains("designs"))
    {
        return names;
    }
    for (const nlohmann::json& design : index->at("designs"))
    {
        names.push_back(design.at("design").get<std::string>());
    }
    return names;
}

/// The index's entry of @p design, or null.
[[nodiscard]] const MaterialIndexDesignPin* listedDesign(const Figure3DMaterialPins& pins,
                                                         std::string_view            design)
{
    for (const MaterialIndexDesignPin& listed : pins.index)
    {
        if (listed.design == design)
        {
            return &listed;
        }
    }
    return nullptr;
}

/// A scene of a rocket in some modes, as the pins record it.
struct SceneRecord
{
    std::string            configuration;
    Figure3DMaterialRecord record;
};

/// The scene of @p rocket (@p tree its components in tree order) at @p quality in @p modes: the
/// snapshot's objects with @p loads, their frame plans with @p preferences and
/// @p unfinishedMaterials, grouped as the pins group them.
[[nodiscard]] SceneRecord sceneRecordOf(const Rocket&                              rocket,
                                        std::span<const RocketComponent* const>    tree,
                                        std::span<const MaterialPinMode>           modes,
                                        RenderQuality                              quality,
                                        const Material3DFactory::TextureLoadCheck& loads,
                                        const Preferences&                         preferences,
                                        UnfinishedMaterialCache& unfinishedMaterials)
{
    const RocketSceneSnapshot      snapshot = RocketMeshBuilder::buildSnapshot(rocket, quality);
    const std::vector<SceneObject> objects =
        RocketMeshBuilder::prepareSnapshotObjects(snapshot, loads);
    const std::map<MaterialPinMode, FramePlan> plans =
        figure3DMaterialPlansOf(objects, modes, quality, preferences, unfinishedMaterials);
    return SceneRecord{.configuration = snapshot.getFlightConfigurationId().toString(),
                       .record        = figure3DMaterialRecordOf(objects, plans, tree)};
}

/// The differences between the pinned objects @p expected and @p record's: its own problems, the
/// objects and the motors.
[[nodiscard]] Differences recordDifferences(std::span<const MaterialObjectPin> expected,
                                            const Figure3DMaterialRecord&      record,
                                            std::string_view                   what)
{
    Differences out;
    for (const std::string& problem : record.problems)
    {
        out.push_back(std::format("{}: {}", what, problem));
    }
    appendAll(out, materialObjectsDifferences(expected, record.objects, what));
    appendAll(out, figure3DMaterialMotorDifferences(expected, record, what));
    return out;
}

/// The index after the token @p key of the JSON pointer @p entry ("/objects/3/modes/..." has 3
/// after "objects"), or nullopt.
[[nodiscard]] std::optional<std::size_t> indexAfter(std::string_view entry, std::string_view key)
{
    const std::string token = std::format("/{}/", key);
    const std::size_t at    = entry.find(token);
    if (at == std::string_view::npos)
    {
        return std::nullopt;
    }
    std::size_t index  = 0;
    std::size_t digits = 0;
    for (const char c : entry.substr(at + token.size()))
    {
        if (c < '0' || c > '9')
        {
            break;
        }
        index = (index * 10) + static_cast<std::size_t>(c - '0');
        ++digits;
    }
    return digits == 0 ? std::nullopt : std::optional(index);
}

/// The objects the entries of the fix @p bug in @p fixes name (a design document's
/// "/objects/<n>/..."), each once.
[[nodiscard]] std::set<std::size_t> fixedObjects(std::span<const MaterialToolFixEntriesPin> fixes,
                                                 int                                        bug)
{
    std::set<std::size_t> objects;
    for (const MaterialToolFixEntriesPin& fix : fixes)
    {
        for (const std::string& entry : fix.entries)
        {
            if (const std::optional<std::size_t> object = indexAfter(entry, "objects");
                fix.bug == bug && object.has_value())
            {
                objects.insert(*object);
            }
        }
    }
    return objects;
}

/// The bugs @p fixes records, each once.
[[nodiscard]] std::set<int> bugsOf(std::span<const MaterialToolFixEntriesPin> fixes)
{
    std::set<int> bugs;
    for (const MaterialToolFixEntriesPin& fix : fixes)
    {
        bugs.insert(fix.bug);
    }
    return bugs;
}

/// Whether QtRocket's @p actual refuses the pinned object @p java (Java's values of a fix).
[[nodiscard]] bool refusesObject(const MaterialObjectPin&              java,
                                 std::span<const MaterialObjectValues> actual, std::size_t index)
{
    return index >= actual.size() ||
           !materialObjectDifferences(java, actual[index], "java").empty();
}

// ------------------------------------------------------------------------------------ the designs

/// The decals of a design that QtRocket's loader ignores, by OpenRocket's names of their images.
struct IgnoredDecals
{
    std::string_view                  design;
    std::span<const std::string_view> images;
};

// OpenRocket's plain re-save of "Parallel booster staging" names its six built-in textures by the
// absolute paths "/datafiles/textures/*", files outside the design's directory, which QtRocket's
// loader does not read: it ignores those decals with a warning (decision D8 of 2026-10-14,
// LoaderWarnings::decalFileOutsideDesign(); the warnings are pinned by GoldenExamples.h and
// OpenDesignsExitGolden's kTextureWarnings). OpenRocket keeps each such decal with an image it
// names "decals/<file name>" and cannot find (DecalNotFoundException), which the pins record as the
// material's "missingImage". Both draw those components SOLID with nothing bound; QtRocket's
// material, of no decal, has no image to name, so the comparison takes these pinned images away
// (every one of them must be met, and nothing else changes).
constexpr std::array<std::string_view, 6> kParallelBoosterTextures{
    "decals/wadding.png", "decals/spiral-wound-alpha.png", "decals/balsa.jpg",
    "decals/wood.jpg",    "decals/hardboard.jpg",          "decals/chute.jpg"};
constexpr std::array kIgnoredDecals{IgnoredDecals{
    .design = "resave_example_parallel_booster_staging", .images = kParallelBoosterTextures}};

/// @p objects without the missing images of the decals QtRocket's loader ignores in @p design
/// (kIgnoredDecals); @p out gets a problem when one of those images is met nowhere.
[[nodiscard]] std::vector<MaterialObjectPin> withoutIgnoredDecals(
    std::vector<MaterialObjectPin> objects, std::string_view design, Differences& out)
{
    for (const IgnoredDecals& ignored : kIgnoredDecals)
    {
        if (ignored.design != design)
        {
            continue;
        }
        std::set<std::string_view> met;
        for (MaterialObjectPin& object : objects)
        {
            const std::optional<std::string>& image = object.material.missingImage;
            const auto found = image.has_value() ? std::ranges::find(ignored.images, *image)
                                                 : ignored.images.end();
            if (found != ignored.images.end())
            {
                met.insert(*found);
                object.material.missingImage.reset();
            }
        }
        if (met.size() != ignored.images.size())
        {
            out.push_back(std::format("{}: {} of the {} ignored decals' images pinned", design,
                                      met.size(), ignored.images.size()));
        }
    }
    return objects;
}

/// What a design's test compared.
struct DesignComparison
{
    std::size_t objects{0};
    std::size_t refused{0};
    Differences differences;
    Differences unrefused;
};

/// The objects of @p design's own document that QtRocket's @p record does not refuse with Java's
/// values of each fix put back alone; @p refused counts those it refuses.
[[nodiscard]] Differences unrefusedFixes(const MaterialIndexDesignPin& listed,
                                         const MaterialDesignPin&      pin,
                                         const Figure3DMaterialRecord& record, std::size_t& refused)
{
    if (!listed.sameAs.empty() || pin.toolFixes.empty())
    {
        return {};
    }
    const Result<nlohmann::json> raw =
        loadGoldenJson(figure3DMaterialPinsDirectory() / listed.pins);
    if (!raw.has_value())
    {
        return {raw.error().message};
    }
    Differences out;
    for (const int bug : bugsOf(pin.toolFixes))
    {
        const std::string               what = std::format("{} fix {}", listed.design, bug);
        const Result<nlohmann::json>    java = withJavaValuesOf(*raw, std::to_string(bug));
        const Result<MaterialDesignPin> javaPin =
            java.has_value() ? parseFigure3DMaterialDesign(*java)
                             : Result<MaterialDesignPin>(std::unexpected(java.error()));
        if (!javaPin.has_value())
        {
            out.push_back(std::format("{}: {}", what, javaPin.error().message));
            continue;
        }
        Differences                          ignored;
        const std::vector<MaterialObjectPin> javaObjects =
            withoutIgnoredDecals(javaPin->objects, listed.design, ignored);
        for (const std::size_t object : fixedObjects(pin.toolFixes, bug))
        {
            if (object < javaObjects.size() &&
                refusesObject(javaObjects[object], record.objects, object))
            {
                ++refused;
            }
            else
            {
                out.push_back(
                    std::format("{}: object {} with Java's values not refused", what, object));
            }
        }
    }
    return out;
}

/// The comparison of the design @p design with its pins.
[[nodiscard]] DesignComparison compareDesign(const std::string& design)
{
    DesignComparison                   comparison;
    const Result<Figure3DMaterialPins> pins =
        loadFigure3DMaterialDesignPins(figure3DMaterialPinsDirectory(), design);
    if (!pins.has_value())
    {
        comparison.differences.push_back(pins.error().message);
        return comparison;
    }
    const MaterialIndexDesignPin* const listed = listedDesign(*pins, design);
    const MaterialDesignPin* const      pin    = pins->design(design);
    if (listed == nullptr || pin == nullptr)
    {
        comparison.differences.push_back(std::format("{}: not pinned", design));
        return comparison;
    }
    const Result<Figure3DPinDesign> loaded =
        loadFigure3DPinDesign(listed->design, listed->kind, std::filesystem::path(listed->file));
    if (!loaded.has_value())
    {
        comparison.differences.push_back(std::format("{}: {}", design, loaded.error().message));
        return comparison;
    }
    const Material3DFactory::TextureLoadCheck loads = documentTextureLoadCheck(*loaded->document);
    const InMemoryPreferences                 preferences;
    UnfinishedMaterialCache                   unfinishedMaterials(loads);
    const std::vector<const RocketComponent*> tree = loaded->components();
    const SceneRecord scene = sceneRecordOf(loaded->rocket(), tree, kAllModes, RenderQuality::HIGH,
                                            loads, preferences, unfinishedMaterials);
    if (scene.configuration != pin->configuration)
    {
        comparison.differences.push_back(std::format("{}: the configuration {}, not {}", design,
                                                     scene.configuration, pin->configuration));
    }
    comparison.objects = scene.record.objects.size();
    appendAll(comparison.differences,
              recordDifferences(withoutIgnoredDecals(pin->objects, design, comparison.differences),
                                scene.record, design));
    comparison.unrefused = unrefusedFixes(*listed, *pin, scene.record, comparison.refused);
    return comparison;
}

class Figure3DMaterialGolden : public ::testing::TestWithParam<std::string>
{ };

TEST_P(Figure3DMaterialGolden, BindsAndDrawsThePinnedObjectsAndRefusesJavasValuesOfTheFixes)
{
    const DesignComparison comparison = compareDesign(GetParam());
    EXPECT_GT(comparison.objects, 0U);
    EXPECT_EQ(comparison.differences, Differences{});
    EXPECT_EQ(comparison.unrefused, Differences{});
    RecordProperty("objects", std::to_string(comparison.objects));
    RecordProperty("refusedObjects", std::to_string(comparison.refused));
}

// The test's name is the design's (index.json's names are identifiers).
INSTANTIATE_TEST_SUITE_P(Designs, Figure3DMaterialGolden, ::testing::ValuesIn(pinnedDesignNames()),
                         [](const ::testing::TestParamInfo<std::string>& param) {
                             return param.param;
                         });

// -------------------------------------------------------------------------------------- the cases

/// @p color as a Color.
[[nodiscard]] Color colorOf(const std::array<int, 4>& color) noexcept
{
    return {color[0], color[1], color[2], color[3]};
}

/// A case being replayed: its design, preferences and binder's cache, and its records.
class CaseReplay
{
public:
    explicit CaseReplay(Figure3DPinDesign design)
      : m_design{std::move(design)},
        m_loads{documentTextureLoadCheck(*m_design.document)},
        m_unfinishedMaterials{m_loads}
    {
    }

    /// Runs @p step; a problem goes to @p out.
    void run(const MaterialCaseStepPin& step, Differences& out)
    {
        if (step.op == "record")
        {
            record(step, out);
        }
        else if (step.op == "setDefaultColor")
        {
            m_preferences.setDefaultColor(step.className,
                                          colorOf(step.color.value_or(std::array{0, 0, 0, 255})));
        }
        else if (RocketComponent* const component = componentAt(step.tree); component == nullptr)
        {
            out.push_back(std::format("no component {}", step.tree));
        }
        else
        {
            change(*component, step, out);
        }
    }

    /// The records made so far, by label.
    [[nodiscard]] const std::map<std::string, Figure3DMaterialRecord, std::less<>>& records()
        const noexcept
    {
        return m_records;
    }

private:
    [[nodiscard]] RocketComponent* componentAt(std::size_t tree) const
    {
        const std::vector<const RocketComponent*> components = m_design.components();
        return tree < components.size() ? m_design.rocket().findComponent(components[tree]->getId())
                                        : nullptr;
    }

    void record(const MaterialCaseStepPin& step, Differences& out)
    {
        const std::optional<RenderQuality> quality = renderQualityNamed(step.quality);
        if (!quality.has_value())
        {
            out.push_back(std::format("{}: the quality {}", step.label, step.quality));
            return;
        }
        const std::vector<const RocketComponent*> tree = m_design.components();
        SceneRecord scene = sceneRecordOf(m_design.rocket(), tree, step.modes, *quality, m_loads,
                                          m_preferences, m_unfinishedMaterials);
        m_records.insert_or_assign(step.label, std::move(scene.record));
    }

    static void change(RocketComponent& component, const MaterialCaseStepPin& step,
                       Differences& out)
    {
        if (step.op == "setColor")
        {
            component.setColor(step.color.has_value() ? std::optional(colorOf(*step.color))
                                                      : std::nullopt);
        }
        else if (step.op == "setVisible")
        {
            component.setVisible(step.value);
        }
        else if (step.op == "setSeparateInside" || step.op == "setInsidePaint")
        {
            changeInside(component, step, out);
        }
        else
        {
            changeAppearance(component, step, out);
        }
    }

    /// setSeparateInside, setInsidePaint: the component's InsideColorComponentHandler.
    static void changeInside(RocketComponent& component, const MaterialCaseStepPin& step,
                             Differences& out)
    {
        auto* const inside = dynamic_cast<InsideColorComponent*>(&component);
        if (inside == nullptr)
        {
            out.push_back(std::format("{}: no inside appearance", component.getName()));
            return;
        }
        InsideColorComponentHandler& handler = inside->getInsideColorComponentHandler();
        if (step.op == "setSeparateInside")
        {
            handler.setSeparateInsideOutside(step.value);
        }
        else
        {
            handler.setInsideAppearance(step.color.has_value()
                                            ? std::optional(Appearance(colorOf(*step.color), 0.0))
                                            : std::nullopt);
        }
    }

    /// setPaint, setOpacityAffectsTexture, setDecalEdgeMode: the component's own appearance with
    /// that one value changed.
    static void changeAppearance(RocketComponent& component, const MaterialCaseStepPin& step,
                                 Differences& out)
    {
        if (!component.getAppearance().has_value())
        {
            out.push_back(std::format("{}: no appearance of its own", component.getName()));
            return;
        }
        const Appearance&    appearance = *component.getAppearance();
        Color                paint      = appearance.getPaint();
        bool                 affects    = appearance.isOpacityAffectsTexture();
        std::optional<Decal> decal      = appearance.getTexture();
        if (step.op == "setPaint" && step.color.has_value())
        {
            paint = colorOf(*step.color);
        }
        else if (step.op == "setOpacityAffectsTexture")
        {
            affects = step.value;
        }
        else if (const auto mode = edgeModeFromName(step.edgeMode);
                 step.op == "setDecalEdgeMode" && decal.has_value() && mode.has_value())
        {
            decal = Decal(decal->getOffset(), decal->getCenter(), decal->getScale(),
                          decal->getRotation(), decal->getImageName(), *mode);
        }
        else
        {
            out.push_back(
                std::format("{}: the step {} not replayed", component.getName(), step.op));
            return;
        }
        component.setAppearance(Appearance(paint, appearance.getShine(), decal, affects));
    }

    Figure3DPinDesign                                          m_design;
    Material3DFactory::TextureLoadCheck                        m_loads;
    InMemoryPreferences                                        m_preferences;
    UnfinishedMaterialCache                                    m_unfinishedMaterials;
    std::map<std::string, Figure3DMaterialRecord, std::less<>> m_records;
};

/// The case @p pin replayed on its design (listed in @p pins' index): its records by label, or
/// none after a problem in @p out.
[[nodiscard]] std::map<std::string, Figure3DMaterialRecord, std::less<>> replayCase(
    const Figure3DMaterialPins& pins, const MaterialCasePin& pin, Differences& out)
{
    const MaterialIndexDesignPin* const listed = listedDesign(pins, pin.design);
    if (listed == nullptr)
    {
        out.push_back(std::format("{}: no design {}", pin.name, pin.design));
        return {};
    }
    Result<Figure3DPinDesign> loaded =
        loadFigure3DPinDesign(listed->design, listed->kind, std::filesystem::path(listed->file));
    if (!loaded.has_value())
    {
        out.push_back(std::format("{}: {}", pin.name, loaded.error().message));
        return {};
    }
    CaseReplay  replay(std::move(*loaded));
    Differences problems;
    for (const MaterialCaseStepPin& step : pin.steps)
    {
        replay.run(step, problems);
    }
    for (const std::string& problem : problems)
    {
        out.push_back(std::format("{}: {}", pin.name, problem));
    }
    return replay.records();
}

/// The records of every case, by case name.
using CaseRecords =
    std::map<std::string, std::map<std::string, Figure3DMaterialRecord, std::less<>>, std::less<>>;

/// The family's index and cases, or none of them after a failure.
[[nodiscard]] Figure3DMaterialPins casePins()
{
    Result<Figure3DMaterialPins> pins =
        loadFigure3DMaterialCasePins(figure3DMaterialPinsDirectory());
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return {};
    }
    return std::move(*pins);
}

/// The differences between every record of @p pins' cases and QtRocket's @p replayed.
[[nodiscard]] Differences caseDifferences(const Figure3DMaterialPins& pins,
                                          const CaseRecords&          replayed)
{
    Differences out;
    for (const MaterialCasePin& pin : pins.cases)
    {
        const auto records = replayed.find(pin.name);
        for (const MaterialCaseRecordPin& expected : pin.records)
        {
            const std::string what = std::format("case {}, {}", pin.name, expected.label);
            const auto actual = records == replayed.end() ? decltype(records->second.end()){}
                                                          : records->second.find(expected.label);
            if (records == replayed.end() || actual == records->second.end())
            {
                out.push_back(what + ": not recorded");
                continue;
            }
            appendAll(out, recordDifferences(expected.objects, actual->second, what));
        }
    }
    return out;
}

/// A record object a fix of cases.json changes: its case, record and object.
using CaseObject = std::array<std::size_t, 3>;

/// The record objects the entries of the fix @p bug in @p fixes name
/// ("/cases/<c>/records/<r>/objects/<o>/..."), each once.
[[nodiscard]] std::set<CaseObject> fixedCaseObjects(
    std::span<const MaterialToolFixEntriesPin> fixes, int bug)
{
    std::set<CaseObject> objects;
    for (const MaterialToolFixEntriesPin& fix : fixes)
    {
        for (const std::string& entry : fix.entries)
        {
            const std::optional<std::size_t> c = indexAfter(entry, "cases");
            const std::optional<std::size_t> r = indexAfter(entry, "records");
            const std::optional<std::size_t> o = indexAfter(entry, "objects");
            if (fix.bug == bug && c.has_value() && r.has_value() && o.has_value())
            {
                objects.insert(CaseObject{*c, *r, *o});
            }
        }
    }
    return objects;
}

/// Whether QtRocket's @p replayed refuses the record object @p object of Java's cases @p java.
[[nodiscard]] bool refusesCaseObject(std::span<const MaterialCasePin> java,
                                     const CaseRecords& replayed, const CaseObject& object)
{
    const auto [c, r, o] = object;
    if (c >= java.size() || r >= java[c].records.size() || o >= java[c].records[r].objects.size())
    {
        return false;
    }
    const MaterialCaseRecordPin& record  = java[c].records[r];
    const auto                   records = replayed.find(java[c].name);
    if (records == replayed.end())
    {
        return false;
    }
    const auto actual = records->second.find(record.label);
    return actual == records->second.end() ||
           refusesObject(record.objects[o], actual->second.objects, o);
}

/// The record objects of cases.json that QtRocket's @p replayed does not refuse with Java's values
/// of each fix put back alone; @p refused counts those it refuses.
[[nodiscard]] Differences unrefusedCaseFixes(const Figure3DMaterialPins& pins,
                                             const CaseRecords& replayed, std::size_t& refused)
{
    const Result<nlohmann::json> raw =
        loadGoldenJson(figure3DMaterialPinsDirectory() / "cases.json");
    if (!raw.has_value())
    {
        return {raw.error().message};
    }
    Differences out;
    for (const int bug : bugsOf(pins.caseToolFixes))
    {
        const Result<nlohmann::json> java = withJavaValuesOf(*raw, std::to_string(bug));
        const auto                   javaCases =
            java.has_value()
                ? parseFigure3DMaterialCases(*java)
                : decltype(parseFigure3DMaterialCases(*java))(std::unexpected(java.error()));
        if (!javaCases.has_value())
        {
            out.push_back(std::format("fix {}: {}", bug, javaCases.error().message));
            continue;
        }
        for (const CaseObject& object : fixedCaseObjects(pins.caseToolFixes, bug))
        {
            if (refusesCaseObject(javaCases->first, replayed, object))
            {
                ++refused;
            }
            else
            {
                out.push_back(
                    std::format("fix {}: case {}, record {}, object {} with Java's "
                                "values not refused",
                                bug, object[0], object[1], object[2]));
            }
        }
    }
    return out;
}

TEST(Figure3DMaterialGoldenCases, ReplaysEveryCaseAndRefusesJavasValuesOfTheFixes)
{
    const Figure3DMaterialPins pins = casePins();
    ASSERT_EQ(pins.cases.size(), 6U);
    Differences problems;
    CaseRecords replayed;
    for (const MaterialCasePin& pin : pins.cases)
    {
        replayed.emplace(pin.name, replayCase(pins, pin, problems));
    }
    EXPECT_EQ(problems, Differences{});
    EXPECT_EQ(caseDifferences(pins, replayed), Differences{});
    std::size_t refused = 0;
    EXPECT_EQ(unrefusedCaseFixes(pins, replayed, refused), Differences{});
    EXPECT_EQ(bugsOf(pins.caseToolFixes), (std::set<int>{115, 116, 117}));
    EXPECT_GT(refused, 0U);
    RecordProperty("refusedObjects", std::to_string(refused));
}

/// The names of figure3DPinDesigns(), in order.
[[nodiscard]] std::vector<std::string> exitSuiteDesignNames()
{
    const Result<std::vector<std::pair<std::string, std::string>>> designs = figure3DPinDesigns();
    std::vector<std::string>                                       names;
    if (designs.has_value())
    {
        for (const auto& [name, kind] : *designs)
        {
            names.push_back(name);
        }
    }
    return names;
}

// The reader's loads of one design's pins and of the cases alone (the tests above take them).
TEST(Figure3DMaterialGoldenCases, LoadsOneDesignsPinsAlone)
{
    const Result<Figure3DMaterialPins> resave = loadFigure3DMaterialDesignPins(
        figure3DMaterialPinsDirectory(), "resave_example_two_stage_high_power_rocket");
    ASSERT_TRUE(resave.has_value()) << resave.error().message;
    EXPECT_EQ(resave->index.size(), 66U);
    ASSERT_EQ(resave->documents.size(), 1U) << "the example's document alone";
    EXPECT_TRUE(resave->documents.contains("example_two_stage_high_power_rocket"));
    EXPECT_EQ(resave->design("resave_example_two_stage_high_power_rocket"),
              resave->design("example_two_stage_high_power_rocket"));
    EXPECT_TRUE(resave->cases.empty());
    EXPECT_EQ(resave->classDefaults.size(), 18U);

    const Result<Figure3DMaterialPins> unknown =
        loadFigure3DMaterialDesignPins(figure3DMaterialPinsDirectory(), "no_such_design");
    ASSERT_FALSE(unknown.has_value());
    EXPECT_EQ(unknown.error().code, ErrorCode::NOT_FOUND);

    const Figure3DMaterialPins cases = casePins();
    EXPECT_TRUE(cases.documents.empty());
    EXPECT_EQ(cases.cases.size(), 6U);
    EXPECT_EQ(cases.toolFixes.size(), 3U);
}

TEST(Figure3DMaterialGoldenCases, ListsEveryDesignOfTheIndex)
{
    const std::vector<std::string> names = pinnedDesignNames();
    EXPECT_EQ(names.size(), 66U);
    EXPECT_EQ(names, exitSuiteDesignNames());
}

}  // namespace
}  // namespace QtRocket::Test
