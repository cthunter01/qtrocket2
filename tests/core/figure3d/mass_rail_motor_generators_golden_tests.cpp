// The mass object, rail button and motor generators (MassObjectGenerator, RailButtonGenerator,
// MotorGenerator; Milestone 6, run 2, part G2) against the gui-pins family figure3d-meshes
// (tests/data/goldens/gui/figure3d-meshes/; README.md, "figure3d-meshes"), within the tolerances of
// decision O-M6-12 (Figure3DMeshPinChecks.h):
// - the cases of cases.txt whose recorded component is a mass object or a rail button, or a motor
//   mount drawing its motor, replayed with QtRocket's setters: the meshes dumped vertex by vertex
//   (rail-button-screw, -no-base, -no-flange, -no-inner, -unstepped, mass-component-off-axis and
//   inner-tube-motor's motor), and the digests of all of them (rail-button too);
// - Java's values of the fixes of OpenRocket's bugs 106, 113 and 114, each taken back alone,
//   refused;
// - every MassComponent, Parachute, Streamer, ShockCord and RailButton and every drawn motor of the
//   66 designs at every pinned quality: its digest (a component's one PRIMARY part, a motor's
//   mesh). One test over all of them (one process; the builder's golden, Figure3DMeshGolden, is the
//   one parametrized by design).
// The case inner-tube-motor-unticked holds no motor of QtRocket's (OpenRocket bug 107, the mesh
// builder's: part G4); the motor generator's mesh of it is inner-tube-motor's.

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>  // IWYU pragma: keep (Result<nlohmann::json> needs the complete type)
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/figure3d/MassObjectGenerator.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MotorGenerator.h"
#include "QtRocket/figure3d/RailButtonGenerator.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{
namespace
{

using Differences = std::vector<std::string>;

/// Appends @p more to @p out.
void append(Differences& out, Differences more)
{
    for (std::string& difference : more)
    {
        out.push_back(std::move(difference));
    }
}

/// The mesh this part's generators make of @p component at @p quality, as
/// RocketMeshBuilder.createComponentMesh() dispatches (a RailButton, then a MassObject: a mass
/// component, a parachute, a streamer or a shock cord), or nullopt for a component of another
/// generator.
[[nodiscard]] std::optional<Mesh> massOrRailButtonMesh(const RocketComponent& component,
                                                       RenderQuality          quality)
{
    if (const auto* const railButton = dynamic_cast<const RailButton*>(&component))
    {
        return RailButtonGenerator::create(*railButton, quality);
    }
    if (const auto* const massObject = dynamic_cast<const MassObject*>(&component))
    {
        return MassObjectGenerator::create(*massObject, quality);
    }
    return std::nullopt;
}

/// The motor of the mount @p component in the configuration @p fcid (RocketMeshBuilder's
/// ((MotorMount) component).getMotorConfig(fcid).getMotor()), or null.
[[nodiscard]] const Motor* motorOf(const RocketComponent&       component,
                                   const FlightConfigurationId& fcid)
{
    const auto* const mount = dynamic_cast<const MotorMount*>(&component);
    if (mount == nullptr)
    {
        return nullptr;
    }
    return mount->getMotorConfig(fcid).getMotor().get();
}

/// Whether @p pin is one PRIMARY part: the whole mesh, which the generator gives.
[[nodiscard]] bool isWholeMesh(const MeshComponentPin& pin)
{
    return pin.parts.size() == 1 && pin.parts.front().role == "PRIMARY";
}

/// What a comparison of a component compared: its own mesh, its motor's.
struct Compared
{
    std::size_t massObjects{0};
    std::size_t railButtons{0};
    std::size_t motors{0};
    std::size_t partitioned{0};
};

/// The differences between the pinned component @p pin and this part's meshes of @p component at
/// @p quality in the configuration @p fcid: the digest of its one part when a MassObject or a
/// RailButton, and of its motor's mesh when it draws one (with the motor's designation and the
/// floats MotorGenerator reads); @p compared counts them.
[[nodiscard]] Differences componentDifferences(const MeshComponentPin&      pin,
                                               const RocketComponent&       component,
                                               RenderQuality                quality,
                                               const FlightConfigurationId& fcid,
                                               std::string_view what, Compared& compared)
{
    Differences out;
    if (const std::optional<Mesh> mesh = massOrRailButtonMesh(component, quality); mesh.has_value())
    {
        if (isWholeMesh(pin))
        {
            append(out, meshDigestDifferences(pin.parts.front().digest,
                                              computeMeshDigest(meshValuesOf(*mesh), 0), what));
            if (dynamic_cast<const RailButton*>(&component) != nullptr)
            {
                ++compared.railButtons;
            }
            else
            {
                ++compared.massObjects;
            }
        }
        else
        {
            // The inside/outside partition is the mesh builder's (part G4).
            ++compared.partitioned;
        }
    }
    if (pin.motor.has_value())
    {
        const Motor* const motor = motorOf(component, fcid);
        if (motor == nullptr)
        {
            out.push_back(std::format("{}: no motor, pinned {}", what, pin.motor->designation));
            return out;
        }
        if (motor->getDesignation() != pin.motor->designation ||
            static_cast<float>(motor->getLength()) != static_cast<float>(pin.motor->length) ||
            static_cast<float>(motor->getDiameter()) != static_cast<float>(pin.motor->diameter))
        {
            out.push_back(std::format("{}: the motor {} ({} x {}), pinned {} ({} x {})", what,
                                      motor->getDesignation(), motor->getLength(),
                                      motor->getDiameter(), pin.motor->designation,
                                      pin.motor->length, pin.motor->diameter));
        }
        append(out, meshDigestDifferences(
                        pin.motor->mesh,
                        computeMeshDigest(meshValuesOf(MotorGenerator::create(*motor, quality)), 0),
                        std::string(what) + " motor"));
        ++compared.motors;
    }
    return out;
}

/// How many records and dumps of the cases were compared.
struct CaseComparisons
{
    Compared    records;
    std::size_t dumps{0};
};

/// The differences between this part's meshes of the case @p pin's recorded component @p record
/// (the replayed @p component, at @p quality in @p fcid) and the case's dumps of it: its PRIMARY
/// part (a mass object, a rail button) and its MOTOR; @p compared counts them.
[[nodiscard]] Differences dumpDifferences(const MeshCasePin& pin, const MeshComponentPin& record,
                                          const RocketComponent& component, RenderQuality quality,
                                          const FlightConfigurationId& fcid, std::size_t& compared)
{
    Differences       out;
    const std::string what = std::format("{} {} {}", pin.name, record.tree, record.className);
    for (const MeshDumpPin& dump : pin.dumps)
    {
        if (dump.tree != record.tree)
        {
            continue;
        }
        std::optional<Mesh> mesh;
        if (dump.role == "PRIMARY" && isWholeMesh(record))
        {
            mesh = massOrRailButtonMesh(component, quality);
        }
        else if (const Motor* const motor = motorOf(component, fcid);
                 dump.role == "MOTOR" && motor != nullptr)
        {
            mesh = MotorGenerator::create(*motor, quality);
        }
        if (mesh.has_value())
        {
            append(out, meshDumpDifferences(dump, meshValuesOf(*mesh), 0,
                                            std::format("{} {} dump", what, dump.role)));
            ++compared;
        }
    }
    return out;
}

/// The differences between the case @p pin replayed and its records and dumps of this part's
/// meshes; @p compared counts them.
[[nodiscard]] Differences caseDifferences(const MeshCasePin& pin, CaseComparisons& compared)
{
    const Result<Figure3DPinCase> replayed = replayFigure3DPinCase(pin);
    if (!replayed.has_value() || !pin.quality.has_value())
    {
        return {std::format("{}: not replayed", pin.name)};
    }
    const std::vector<const RocketComponent*> tree    = replayed->treeComponents();
    const RenderQuality                       quality = renderQualityOf(*pin.quality);
    Differences                               out;
    for (const MeshComponentPin& record : pin.recorded)
    {
        const RocketComponent& component = *tree.at(record.tree);
        const std::string what = std::format("{} {} {}", pin.name, record.tree, record.className);
        append(out, componentDifferences(record, component, quality, replayed->configuration, what,
                                         compared.records));
        append(out, dumpDifferences(pin, record, component, quality, replayed->configuration,
                                    compared.dumps));
    }
    return out;
}

/// The differences of every case of @p cases (caseDifferences()).
[[nodiscard]] Differences casesDifferences(const std::vector<MeshCasePin>& cases,
                                           CaseComparisons&                compared)
{
    Differences out;
    for (const MeshCasePin& pin : cases)
    {
        if (pin.kind == "case")
        {
            append(out, caseDifferences(pin, compared));
        }
    }
    return out;
}

/// The cases whose values the fix @p fix of cases.json changes (its pointers' /cases/<i>).
[[nodiscard]] std::set<std::size_t> casesOfFix(const std::vector<MeshToolFixEntriesPin>& fixes,
                                               std::string_view                          fix)
{
    std::set<std::size_t> cases;
    for (const MeshToolFixEntriesPin& entries : fixes)
    {
        if (std::to_string(entries.bug) != fix)
        {
            continue;
        }
        for (const std::string& entry : entries.entries)
        {
            constexpr std::string_view kPrefix = "/cases/";
            const std::size_t          end     = entry.find('/', kPrefix.size());
            cases.insert(std::stoull(entry.substr(kPrefix.size(), end - kPrefix.size())));
        }
    }
    return cases;
}

/// The differences between this part's meshes of the pinned components of every design of
/// figure3d-meshes and their pinned digests; @p compared counts them.
[[nodiscard]] Differences designsDifferences(const Figure3DMeshPins& pins, Compared& compared)
{
    Differences out;
    static_cast<void>(
        visitFigure3DPinComponents(pins, [&out, &compared](const Figure3DPinComponentVisit& visit) {
            const std::string what = std::format("{} {} {} {} {}", visit.design->listed->design,
                                                 meshPinQualityName(visit.quality), visit.pin->tree,
                                                 visit.pin->className, visit.pin->name);
            const FlightConfigurationId& fcid =
                visit.design->design->rocket().getSelectedConfiguration().getId();
            append(out, componentDifferences(*visit.pin, *visit.component, visit.renderQuality(),
                                             fcid, what, compared));
        }));
    return out;
}

TEST(MassRailMotorGeneratorsGolden, MakeTheMeshesOfTheCases)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshCasePins(figure3DMeshPinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    CaseComparisons compared;
    EXPECT_EQ(casesDifferences(pins->cases, compared), Differences{});
    // The six rail buttons of rail-button*, the mass component of mass-component-off-axis and the
    // motor of inner-tube-motor (hidden-components' mount is hidden with its motor).
    EXPECT_EQ(compared.records.railButtons, 6U);
    EXPECT_EQ(compared.records.massObjects, 1U);
    EXPECT_EQ(compared.records.motors, 1U);
    EXPECT_EQ(compared.records.partitioned, 0U);
    // The PRIMARY dumps of rail-button-screw, -no-base, -no-flange, -no-inner, -unstepped and
    // mass-component-off-axis, and inner-tube-motor's MOTOR.
    EXPECT_EQ(compared.dumps, 7U);
}

/// How many meshes and dumps @p compared compared.
[[nodiscard]] std::size_t comparisonsIn(const CaseComparisons& compared) noexcept
{
    return compared.records.massObjects + compared.records.railButtons + compared.records.motors +
           compared.dumps;
}

/// Whether @p differences hold a case that was not replayed (caseDifferences()), which compares
/// nothing.
[[nodiscard]] bool holdsAnUnreplayedCase(const Differences& differences)
{
    return std::ranges::any_of(differences, [](const std::string& difference) {
        return difference.ends_with(": not replayed");
    });
}

/// Checks that the case @p fixed (QtRocket's values) gives no difference and the same case with
/// Java's values of a fix, @p java, gives some, having compared at least one mesh or dump.
void expectRefused(const MeshCasePin& fixed, const MeshCasePin& java)
{
    SCOPED_TRACE(fixed.name);
    CaseComparisons   ownCompared;
    const Differences own = caseDifferences(fixed, ownCompared);
    EXPECT_EQ(own, Differences{}) << "QtRocket's values";
    CaseComparisons   javaCompared;
    const Differences javas = caseDifferences(java, javaCompared);
    EXPECT_FALSE(javas.empty()) << "Java's values";
    EXPECT_FALSE(holdsAnUnreplayedCase(javas));
    EXPECT_GT(comparisonsIn(javaCompared), 0U) << "Java's values compared nothing";
}

TEST(MassRailMotorGeneratorsGolden, RefuseJavasValuesOfTheFixesOfBugs106And113And114)
{
    const Result<nlohmann::json> raw = loadGoldenJson(figure3DMeshPinsDirectory() / "cases.json");
    ASSERT_TRUE(raw.has_value()) << raw.error().message;
    const auto fixes = parseFigure3DMeshCases(*raw);
    ASSERT_TRUE(fixes.has_value()) << fixes.error().message;
    // The cases each fix changes: mass-component-off-axis (106); the motors' nozzle cones of
    // inner-tube-motor and inner-tube-motor-unticked (113; in the unticked mount only Java draws
    // a motor, OpenRocket bug 107, so QtRocket's values there hold none); rail-button,
    // rail-button-screw and rail-button-no-base (114).
    const std::vector<std::pair<std::string_view, std::set<std::size_t>>> fixedCases{
        {"106", {29}}, {"113", {12, 13}}, {"114", {23, 24, 25}}};
    for (const auto& [fix, expectedCases] : fixedCases)
    {
        SCOPED_TRACE(std::format("OpenRocket bug {}", fix));
        const Result<nlohmann::json> java = withJavaValuesOf(*raw, fix);
        ASSERT_TRUE(java.has_value()) << java.error().message;
        const auto javaCases = parseFigure3DMeshCases(*java);
        ASSERT_TRUE(javaCases.has_value()) << javaCases.error().message;
        const std::set<std::size_t> cases = casesOfFix(fixes->second, fix);
        EXPECT_EQ(cases, expectedCases);
        for (const std::size_t index : cases)
        {
            expectRefused(fixes->first.at(index), javaCases->first.at(index));
        }
    }
}

TEST(MassRailMotorGeneratorsGolden,
     MakeTheMeshOfEveryPinnedMassObjectRailButtonAndMotorOfTheDesigns)
{
    const Result<Figure3DMeshPins>& pins = figure3DMeshPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    Compared          compared;
    const Differences differences = designsDifferences(*pins, compared);
    EXPECT_EQ(differences, Differences{});
    // Every mass component, parachute, streamer, shock cord and rail button of the 66 designs at
    // their pinned qualities (the pins' components of those classes, each one PRIMARY part), and
    // every motor they draw (the pins' motor meshes); none is drawn in two parts.
    EXPECT_EQ(compared.massObjects, 293U);
    EXPECT_EQ(compared.railButtons, 22U);
    EXPECT_EQ(compared.motors, 112U);
    EXPECT_EQ(compared.partitioned, 0U);
    RecordProperty("massObjects", std::to_string(compared.massObjects));
    RecordProperty("railButtons", std::to_string(compared.railButtons));
    RecordProperty("motors", std::to_string(compared.motors));
}

}  // namespace
}  // namespace QtRocket::Test
