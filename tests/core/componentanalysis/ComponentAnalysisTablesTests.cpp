#include "QtRocket/componentanalysis/ComponentAnalysisTables.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "aero/BarrowmanTestRockets.h"
#include "componentanalysis/ComponentAnalysisTablesPins.h"
#include "goldens/GoldenDesign.h"
#include "goldens/GoldenExamples.h"
#include "rocket/TestRockets.h"

namespace
{

using QtRocket::CAParameters;
using QtRocket::ComponentAnalysisTables;
using QtRocket::FlightConditions;
using QtRocket::FlightConfiguration;
using QtRocket::RocketComponent;
using QtRocket::Test::DragPin;
using QtRocket::Test::RollPin;
using QtRocket::Test::StabilityPin;
using QtRocket::Test::TablesPin;

using StabilityRow = ComponentAnalysisTables::StabilityRow;
using DragRow      = ComponentAnalysisTables::DragRow;
using RollRow      = ComponentAnalysisTables::RollRow;

// ------------------------------------------ ComponentAnalysisGeneralPanelTest's static tests

// Port of ComponentAnalysisGeneralPanelTest.stagesAreShownInEveryGeneralTable.
TEST(ComponentAnalysisTables, StagesAreShownInEveryGeneralTable)
{
    const QtRocket::AxialStage stage;

    EXPECT_TRUE(ComponentAnalysisTables::isComponentSupportedInStabilityTable(stage));
    EXPECT_TRUE(ComponentAnalysisTables::isComponentSupportedInDragTable(stage));
    EXPECT_TRUE(ComponentAnalysisTables::isComponentSupportedInRollTable(stage));
}

// Port of ComponentAnalysisGeneralPanelTest.rocketTotalsAreShownInEveryGeneralTable.
TEST(ComponentAnalysisTables, RocketTotalsAreShownInEveryGeneralTable)
{
    const QtRocket::Rocket rocket;

    EXPECT_TRUE(ComponentAnalysisTables::isComponentSupportedInStabilityTable(rocket));
    EXPECT_TRUE(ComponentAnalysisTables::isComponentSupportedInDragTable(rocket));
    EXPECT_TRUE(ComponentAnalysisTables::isComponentSupportedInRollTable(rocket));
}

// Port of ComponentAnalysisGeneralPanelTest.individualComponentsKeepTheirExistingTableMembership.
TEST(ComponentAnalysisTables, IndividualComponentsKeepTheirExistingTableMembership)
{
    const QtRocket::BodyTube bodyTube;

    EXPECT_TRUE(ComponentAnalysisTables::isComponentSupportedInStabilityTable(bodyTube));
    EXPECT_TRUE(ComponentAnalysisTables::isComponentSupportedInDragTable(bodyTube));
    EXPECT_FALSE(ComponentAnalysisTables::isComponentSupportedInRollTable(bodyTube));
}

// Port of ComponentAnalysisGeneralPanelTest.componentHierarchyDepthCountsAncestors.
TEST(ComponentAnalysisTables, ComponentHierarchyDepthCountsAncestors)
{
    QtRocket::Rocket          rocket;
    QtRocket::AxialStage&     stage    = rocket.addChild(std::make_unique<QtRocket::AxialStage>());
    const QtRocket::BodyTube& bodyTube = stage.addChild(std::make_unique<QtRocket::BodyTube>());

    EXPECT_EQ(0, ComponentAnalysisTables::getComponentHierarchyDepth(rocket));
    EXPECT_EQ(1, ComponentAnalysisTables::getComponentHierarchyDepth(stage));
    EXPECT_EQ(2, ComponentAnalysisTables::getComponentHierarchyDepth(bodyTube));
}

/// The index of the source of @p sources that is the component @p component, or the size.
[[nodiscard]] std::size_t indexOfComponent(
    const std::vector<ComponentAnalysisTables::StabilityTableSource>& sources,
    const RocketComponent&                                            component)
{
    const auto found =
        std::ranges::find(sources, ComponentAnalysisTables::StabilityTableSource{&component});
    return static_cast<std::size_t>(std::distance(sources.begin(), found));
}

// Port of ComponentAnalysisGeneralPanelTest.activeMotorImmediatelyFollowsItsMount.
TEST(ComponentAnalysisTables, ActiveMotorImmediatelyFollowsItsMount)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    const FlightConfiguration&              configuration =
        alpha.rocket->getFlightConfigurationByIndex(0, false);
    ASSERT_FALSE(configuration.getActiveMotors().empty());
    const QtRocket::MotorConfiguration& motorConfiguration =
        configuration.getActiveMotors().front();

    const std::vector<ComponentAnalysisTables::StabilityTableSource> sources =
        ComponentAnalysisTables::getStabilityTableSources(configuration);
    const std::size_t mountIndex =
        indexOfComponent(sources, QtRocket::asComponent(motorConfiguration.getMount()));

    ASSERT_LT(mountIndex + 1, sources.size());
    EXPECT_EQ(sources.at(mountIndex + 1),
              ComponentAnalysisTables::StabilityTableSource{&motorConfiguration});
}

TEST(ComponentAnalysisTables, TheSourcesAreEveryComponentInTreeOrder)
{
    // Inactive stages included (FlightConfiguration::getAllComponents()); a motor of an inactive
    // stage is no active motor.
    const QtRocket::Test::TestBeta beta;
    FlightConfiguration&           configuration = beta.rocket->getSelectedConfiguration();
    configuration.setOnlyStage(0);
    const std::vector<ComponentAnalysisTables::StabilityTableSource> sources =
        ComponentAnalysisTables::getStabilityTableSources(configuration);
    const std::vector<RocketComponent*> components = configuration.getAllComponents();
    EXPECT_EQ(sources.size(), components.size() + configuration.getActiveMotors().size());
    EXPECT_EQ(sources.front(), ComponentAnalysisTables::StabilityTableSource{beta.rocket.get()});
    EXPECT_LT(indexOfComponent(sources, *components.back()), sources.size());
}

// --------------------------------------------------------------- the tables against Java's

/// Whether @p actual is OpenRocket's @p expected: both NaN, or within 1e-9 of the larger, plus
/// 1e-12 for values that are zero but for rounding (O-M7-10's tolerance of the component
/// analysis: masses and CGs are sums in another order, CP, CNa and drag go through trigonometry).
[[nodiscard]] bool matchesTableValue(double expected, double actual)
{
    if (std::isnan(expected) || std::isnan(actual))
    {
        return std::isnan(expected) && std::isnan(actual);
    }
    return std::abs(actual - expected) <=
           (1e-9 * std::max(std::abs(expected), std::abs(actual))) + 1e-12;
}

/// Collects what differs from OpenRocket's tables, one line each.
class TableDifferences
{
public:
    explicit TableDifferences(std::string context) : m_context(std::move(context)) { }

    void number(std::string_view where, double expected, double actual)
    {
        if (!matchesTableValue(expected, actual))
        {
            m_text +=
                std::format("{}: {}: expected {}, got {}\n", m_context, where, expected, actual);
        }
    }

    void optionalNumber(std::string_view where, double expected,
                        const std::optional<double>& actual)
    {
        if (!actual)
        {
            m_text += std::format("{}: {}: expected {}, got none\n", m_context, where, expected);
            return;
        }
        number(where, expected, *actual);
    }

    void text(std::string_view where, std::string_view expected, std::string_view actual)
    {
        if (expected != actual)
        {
            m_text += std::format("{}: {}: expected \"{}\", got \"{}\"\n", m_context, where,
                                  expected, actual);
        }
    }

    void problem(std::string_view what) { m_text += std::format("{}: {}\n", m_context, what); }

    [[nodiscard]] const std::string& report() const noexcept { return m_text; }

private:
    std::string m_context;
    std::string m_text;
};

/// The Java class name of a row's source: the component's, "Motor" for a motor.
[[nodiscard]] std::string_view kindOf(const ComponentAnalysisTables::RowComponent& row)
{
    return row.kind ? QtRocket::className(*row.kind) : std::string_view{"Motor"};
}

/// What is wrong with @p row's component in @p rocket: an id that is no component of it, or one
/// whose name, kind, mass component type or depth is not the row's.
[[nodiscard]] std::string rowComponentProblem(const QtRocket::Rocket&                      rocket,
                                              const ComponentAnalysisTables::RowComponent& row)
{
    if (!row.componentId)
    {
        return row.kind || row.massComponentType ? "a motor row with a kind" : "";
    }
    const RocketComponent* const component = rocket.findComponent(*row.componentId);
    if (component == nullptr)
    {
        return "no component of that id";
    }
    const auto* const mass         = dynamic_cast<const QtRocket::MassComponent*>(component);
    const bool        sameMassType = mass != nullptr
                                         ? row.massComponentType == mass->getMassComponentType()
                                         : !row.massComponentType.has_value();
    const std::string name = row.isRocket() ? std::string(ComponentAnalysisTables::kRocketTotalName)
                                            : component->getName();
    if (row.kind != component->kind() || !sameMassType || row.name != name ||
        row.hierarchyDepth != ComponentAnalysisTables::getComponentHierarchyDepth(*component))
    {
        return std::format("not the row of the component '{}'", component->getName());
    }
    return "";
}

void compareRowComponent(TableDifferences& d, const QtRocket::Rocket& rocket,
                         std::string_view where, std::string_view kind, std::string_view name,
                         const ComponentAnalysisTables::RowComponent& row)
{
    d.text(std::format("{} class", where), kind, kindOf(row));
    d.text(std::format("{} name", where), name, row.name);
    if (const std::string problem = rowComponentProblem(rocket, row); !problem.empty())
    {
        d.problem(std::format("{}: {}", where, problem));
    }
}

void compareStability(TableDifferences& d, const QtRocket::Rocket& rocket,
                      std::span<const StabilityPin> expected, const std::vector<StabilityRow>& rows)
{
    if (expected.size() != rows.size())
    {
        d.problem(std::format("{} stability rows, expected {}", rows.size(), expected.size()));
        return;
    }
    for (std::size_t i = 0; i < rows.size(); i++)
    {
        const StabilityPin& pin   = expected[i];
        const StabilityRow& row   = rows[i];
        const std::string   where = std::format("stability row {} ({})", i, pin.name);
        compareRowComponent(d, rocket, where, pin.kind, pin.name, row.component);
        if (row.component.hierarchyDepth != pin.depth)
        {
            d.problem(std::format("{}: depth {}, expected {}", where, row.component.hierarchyDepth,
                                  pin.depth));
        }
        d.number(std::format("{} each mass", where), pin.eachMass, row.eachMass);
        d.number(std::format("{} aggregate mass", where), pin.aggregateMass, row.aggregateMass);
        d.number(std::format("{} CG", where), pin.cg, row.cg);
        d.optionalNumber(std::format("{} CP", where), pin.cp, row.cp);
        d.optionalNumber(std::format("{} CNa", where), pin.cna, row.cna);
    }
}

void compareDrag(TableDifferences& d, const QtRocket::Rocket& rocket,
                 std::span<const DragPin> expected, const ComponentAnalysisTables& tables)
{
    const std::vector<DragRow>& rows = tables.dragRows();
    if (expected.size() != rows.size())
    {
        d.problem(std::format("{} drag rows, expected {}", rows.size(), expected.size()));
        return;
    }
    for (std::size_t i = 0; i < rows.size(); i++)
    {
        const DragPin&    pin   = expected[i];
        const DragRow&    row   = rows[i];
        const std::string where = std::format("drag row {} ({})", i, pin.name);
        compareRowComponent(d, rocket, where, pin.kind, pin.name, row.component);
        d.number(std::format("{} pressure CD", where), pin.pressureCD, row.pressureCD);
        d.number(std::format("{} base CD", where), pin.baseCD, row.baseCD);
        d.number(std::format("{} friction CD", where), pin.frictionCD, row.frictionCD);
        d.number(std::format("{} per-instance CD", where), pin.perInstanceCD, row.perInstanceCD);
        d.number(std::format("{} total CD", where), pin.totalCD, row.totalCD);
        d.number(std::format("{} total CD share", where), pin.totalShare,
                 tables.dragShare(row.totalCD));
    }
}

void compareRoll(TableDifferences& d, const QtRocket::Rocket& rocket,
                 std::span<const RollPin> expected, const std::vector<RollRow>& rows)
{
    if (expected.size() != rows.size())
    {
        d.problem(std::format("{} roll rows, expected {}", rows.size(), expected.size()));
        return;
    }
    for (std::size_t i = 0; i < rows.size(); i++)
    {
        const RollPin&    pin   = expected[i];
        const RollRow&    row   = rows[i];
        const std::string where = std::format("roll row {} ({})", i, pin.name);
        compareRowComponent(d, rocket, where, pin.kind, pin.name, row.component);
        d.number(std::format("{} forcing", where), pin.forcing, row.rollForcing);
        d.number(std::format("{} damping", where), pin.damping, row.rollDamping);
        d.number(std::format("{} total", where), pin.total, row.totalRoll);
    }
}

/// What differs between @p tables of @p rocket and OpenRocket's @p expected.
[[nodiscard]] std::string tablesDifferences(const TablesPin&               expected,
                                            const QtRocket::Rocket&        rocket,
                                            const ComponentAnalysisTables& tables)
{
    TableDifferences d(std::string(expected.design));
    d.number("reference length", expected.referenceLength, tables.referenceLength());
    d.number("reference area", expected.referenceArea, tables.referenceArea());
    compareStability(d, rocket, expected.stability, tables.stabilityRows());
    compareDrag(d, rocket, expected.drag, tables);
    compareRoll(d, rocket, expected.roll, tables.rollRows());
    if (!tables.warnings().empty() || tables.forceAnalysisError())
    {
        d.problem(std::format("warnings {}", tables.warnings().toString()));
    }
    return d.report();
}

/// The parameters of @p rocket at the conditions of @p expected.
[[nodiscard]] std::unique_ptr<CAParameters> parametersOf(
    const QtRocket::Rocket& rocket, const TablesPin& expected,
    const QtRocket::InMemoryPreferences& preferences)
{
    auto parameters = std::make_unique<CAParameters>(rocket, expected.theta, preferences);
    parameters->setAOA(expected.aoa);
    parameters->setMach(expected.mach);
    parameters->setRollRate(expected.rollRate);
    return parameters;
}

/// What is wrong with the tables of @p rocket as the dialog opens (the figure's rotation 0, the
/// Worst toggle on) against OpenRocket's @p expected: the wind direction found has to be one of
/// those getWorstCP() tries and as bad as OpenRocket's (the rocket's CP the same: which of several
/// equally bad directions is found depends on rounding, see compareWorstTheta() in GoldenDesign.h),
/// and the parameters set to it give the same direction again without a new theta.
[[nodiscard]] std::string worstProblems(const TablesPin& expected, const QtRocket::Rocket& rocket)
{
    const QtRocket::InMemoryPreferences preferences;  // the default Mach number 0.3
    CAParameters                        parameters(rocket, 0.0, preferences);
    QtRocket::BarrowmanCalculator       calculator;
    const FlightConfiguration&          configuration = rocket.getSelectedConfiguration();
    FlightConditions                    conditions(configuration);
    const ComponentAnalysisTables       opened =
        ComponentAnalysisTables::compute(configuration, calculator, parameters, true, conditions);

    TableDifferences d(std::format("{} with Worst", expected.design));
    if (!QtRocket::Test::isWorstCpDirection(opened.theta()))
    {
        d.problem(std::format("theta {} is none of getWorstCP()'s directions", opened.theta()));
    }
    if (opened.worstTheta().value_or(0.0) != opened.theta() ||
        conditions.getTheta() != opened.theta())
    {
        d.problem(std::format("worst theta {}, tables at {}", opened.worstTheta().value_or(0.0),
                              opened.theta()));
    }
    if (!opened.stabilityRows().empty())
    {
        d.optionalNumber("the rocket's CP", expected.stability.front().cp,
                         opened.stabilityRows().front().cp);
    }
    // The dialog sets the theta found, which computes again: the same direction, no new theta.
    parameters.setTheta(opened.theta());
    const ComponentAnalysisTables again =
        ComponentAnalysisTables::compute(configuration, calculator, parameters, true, conditions);
    if (again.worstTheta() || again.theta() != opened.theta())
    {
        d.problem(std::format("computed again: theta {}", again.theta()));
    }
    return d.report();
}

/// What differs between the tables QtRocket computes of @p expected's design and OpenRocket's.
[[nodiscard]] std::string designDifferences(const TablesPin& expected)
{
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample(expected.design);
    if (example == nullptr)
    {
        return std::format("no example {}\n", expected.design);
    }
    const QtRocket::Result<QtRocket::LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenExample(*example);
    if (!loaded)
    {
        return std::format("{}: {}\n", expected.design, loaded.error().message);
    }
    const QtRocket::Rocket&             rocket = loaded->document->getRocket();
    const QtRocket::InMemoryPreferences preferences;
    // Java's tables: those at the wind direction OpenRocket found, with Worst off.
    const std::unique_ptr<CAParameters> parameters = parametersOf(rocket, expected, preferences);
    QtRocket::BarrowmanCalculator       calculator;
    const FlightConfiguration&          configuration = rocket.getSelectedConfiguration();
    FlightConditions                    conditions(configuration);
    const ComponentAnalysisTables       tables =
        ComponentAnalysisTables::compute(configuration, calculator, *parameters, false, conditions);
    std::string report = tablesDifferences(expected, rocket, tables);
    if (tables.worstTheta() || tables.theta() != expected.theta)
    {
        report += std::format("{}: Worst off, the tables at {}\n", expected.design, tables.theta());
    }
    if (expected.worst)
    {
        report += worstProblems(expected, rocket);
    }
    return report;
}

/// designDifferences() of every pinned design whose tables are those of the dialog as it opens
/// (@p worst) or of fixed conditions.
[[nodiscard]] std::string pinnedDesignsDifferences(bool worst)
{
    std::string report;
    for (const TablesPin& expected : QtRocket::Test::kTablesPins)
    {
        if (expected.worst == worst)
        {
            report += designDifferences(expected);
        }
    }
    return report;
}

TEST(ComponentAnalysisTables, TheTablesAsTheDialogOpensAreOpenRockets)
{
    // ComponentAnalysisTablesProbe's TABLES lines: OpenRocket's own ComponentAnalysisGeneralPanel
    // on four examples (their automatic dimensions settled), as it opens: the figure's rotation 0,
    // Worst on, the angle of attack 0, Mach 0.3, the roll rate 0. Compared at the wind direction
    // OpenRocket found (with the motor rows of the clustered motors, which share their
    // designation's row, an assembly without lift's CP of NaN in the pods' design, the booster
    // set's rows, and the drag shares), then with Worst as the dialog opens.
    EXPECT_EQ(pinnedDesignsDifferences(true), "");
}

TEST(ComponentAnalysisTables, TheTablesAtFixedConditionsAreOpenRockets)
{
    // The same at the wind direction 30 degrees, the angle of attack 5 degrees, Mach 0.8 and the
    // roll rate 1 rad/s, set with Worst off: the body tubes' lift and the fins' roll damping.
    EXPECT_EQ(pinnedDesignsDifferences(false), "");
}

/// The text of the last warning of @p warnings ("" without one).
[[nodiscard]] std::string lastWarningText(const QtRocket::WarningSet& warnings)
{
    std::string text;
    for (const QtRocket::Warning& warning : warnings)
    {
        text = warning.toString();
    }
    return text;
}

TEST(ComponentAnalysisTables, AnUnsupportedStageSelectionShowsTheMassesAndAWarning)
{
    // OpenRocket bug 135: with only the inner boosters of the boosters on the boosters active,
    // OpenRocket's panel dies of a NullPointerException in getForceAnalysis() when it opens and at
    // every computation after (ComponentAnalysisTablesProbe's BUG135 lines). Here the masses are
    // shown without the aerodynamics, and the Error's text is a warning.
    const QtRocket::Test::TestBoostersOnBoostersRocket nested;
    FlightConfiguration& configuration = nested.rocket->getSelectedConfiguration();
    configuration.setOnlyStage(QtRocket::Test::TestBoostersOnBoostersRocket::kInnerStageNumber);
    const QtRocket::InMemoryPreferences preferences;
    const CAParameters                  parameters(*nested.rocket, 0.0, preferences);
    QtRocket::BarrowmanCalculator       calculator;
    FlightConditions                    conditions(configuration);

    const ComponentAnalysisTables tables =
        ComponentAnalysisTables::compute(configuration, calculator, parameters, true, conditions);

    ASSERT_TRUE(tables.forceAnalysisError().has_value());
    const QtRocket::Error error = tables.forceAnalysisError().value_or(QtRocket::Error{});
    EXPECT_EQ(error.code, QtRocket::ErrorCode::INVALID_ARGUMENT);
    const std::string text = QtRocket::BarrowmanCalculator::unsupportedStageSelectionText(
        "Inner Boosters", "Booster Stage", "Core Stage");
    EXPECT_EQ(error.message, text);
    ASSERT_FALSE(tables.warnings().empty());
    EXPECT_EQ(lastWarningText(tables.warnings()), text);
    EXPECT_TRUE(tables.dragRows().empty());
    EXPECT_TRUE(tables.rollRows().empty());
    EXPECT_EQ(tables.referenceLength(), 0.03);

    // The rocket, the inner boosters and their three components with their masses, no CP or CNa.
    ASSERT_EQ(tables.stabilityRows().size(), 5U);
    const StabilityRow& total = tables.stabilityRows().front();
    EXPECT_TRUE(total.component.isRocket());
    EXPECT_GT(total.aggregateMass, 0.0);
    EXPECT_TRUE(std::ranges::none_of(tables.stabilityRows(), [](const StabilityRow& row) {
        return row.cp.has_value() || row.cna.has_value() || std::isnan(row.cg);
    }));
    EXPECT_EQ(tables.stabilityRows().at(1).component.componentId, nested.innerStage->getId());

    // Every stage active: the aerodynamics are back.
    configuration.setAllStages();
    const ComponentAnalysisTables all =
        ComponentAnalysisTables::compute(configuration, calculator, parameters, true, conditions);
    EXPECT_FALSE(all.forceAnalysisError().has_value());
    EXPECT_TRUE(all.warnings().empty()) << all.warnings().toString();
    EXPECT_FALSE(all.dragRows().empty());
    EXPECT_TRUE(all.stabilityRows().front().cp.has_value());
}

TEST(ComponentAnalysisTables, EmptyTablesHaveNoRowsAndNoDragShareReference)
{
    const ComponentAnalysisTables empty;
    EXPECT_TRUE(empty.stabilityRows().empty());
    EXPECT_TRUE(empty.dragRows().empty());
    EXPECT_TRUE(empty.rollRows().empty());
    EXPECT_TRUE(empty.warnings().empty());
    EXPECT_FALSE(empty.worstTheta().has_value());
    EXPECT_FALSE(empty.forceAnalysisError().has_value());
    EXPECT_TRUE(std::isnan(empty.dragShareReference()));
    EXPECT_TRUE(std::isnan(empty.dragShare(0.5)));
}

TEST(ComponentAnalysisTables, TheConditionsGetTheParametersAndTheReference)
{
    // Java's stateChanged() writes the parameters and the reference into the dialog's
    // conditions, which show the reference length and area.
    const QtRocket::Test::TestEstesAlphaIII alpha;
    const FlightConfiguration&          configuration = alpha.rocket->getSelectedConfiguration();
    const QtRocket::InMemoryPreferences preferences;
    CAParameters                        parameters(*alpha.rocket, 0.5, preferences);
    parameters.setAOA(0.1);
    parameters.setMach(0.7);
    parameters.setRollRate(3.0);
    QtRocket::BarrowmanCalculator calculator;
    FlightConditions              conditions;  // no reference yet

    const ComponentAnalysisTables tables =
        ComponentAnalysisTables::compute(configuration, calculator, parameters, false, conditions);
    EXPECT_EQ(conditions.getAOA(), 0.1);
    EXPECT_EQ(conditions.getTheta(), 0.5);
    EXPECT_EQ(conditions.getMach(), 0.7);
    EXPECT_EQ(conditions.getRollRate(), 3.0);
    EXPECT_EQ(conditions.getRefLength(), FlightConditions(configuration).getRefLength());
    EXPECT_EQ(tables.referenceLength(), conditions.getRefLength());
    EXPECT_EQ(tables.referenceArea(), conditions.getRefArea());
    EXPECT_EQ(tables.theta(), 0.5);
    EXPECT_FALSE(tables.worstTheta().has_value());

    // The roll table's total is getCroll(), the forcing less the damping.
    ASSERT_FALSE(tables.rollRows().empty());
    const RollRow& rocketRoll = tables.rollRows().front();
    EXPECT_GT(rocketRoll.rollDamping, 0.0);
    EXPECT_DOUBLE_EQ(rocketRoll.totalRoll, rocketRoll.rollForcing - rocketRoll.rollDamping);
}

}  // namespace
