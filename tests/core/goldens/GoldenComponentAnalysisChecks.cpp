#include "goldens/GoldenComponentAnalysisChecks.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <ostream>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/componentanalysis/CAParameterSweep.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/componentanalysis/ComponentAnalysisTables.h"
#include "QtRocket/file/CsvExport.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"
#include "goldens/GoldenComponentAnalysis.h"
#include "goldens/GoldenDesign.h"
#include "goldens/GoldenGeometry.h"
#include "goldens/GoldenMismatches.h"
#include "unit/DefaultUnitsGuard.h"

namespace QtRocket::Test
{

namespace
{

using Mismatches   = GoldenMismatches;
using RowComponent = ComponentAnalysisTables::RowComponent;

/// A number within the tolerances of GoldenComponentAnalysisChecks.h.
void value(Mismatches& m, std::string_view field, double expected, double actual)
{
    m.within(field, expected, actual, kGoldenCARelative, kGoldenCAZeroFloor);
}

/// The golden path of the component of @p row in @p rocket ("(motor)" for a motor row, "(not in
/// the rocket)" for an id the rocket does not hold).
[[nodiscard]] std::string pathOfRow(const Rocket& rocket, const RowComponent& row)
{
    if (!row.componentId.has_value())
    {
        return "(motor)";
    }
    const RocketComponent* const component = rocket.findComponent(*row.componentId);
    return component == nullptr ? std::string{"(not in the rocket)"} : goldenPathOf(*component);
}

/// The values of a stability row.
void compareStabilityValues(Mismatches& m, std::string_view what,
                            const GoldenCAStabilityRow&                  expected,
                            const ComponentAnalysisTables::StabilityRow& actual)
{
    value(m, std::format("{}.eachMass", what), expected.eachMass, actual.eachMass);
    value(m, std::format("{}.aggregateMass", what), expected.aggregateMass, actual.aggregateMass);
    value(m, std::format("{}.cg", what), expected.cg, actual.cg);
    if (!actual.cp.has_value() || !actual.cna.has_value())
    {
        m.note(std::format("{}: no CP or CNa (the force analysis failed)", what));
        return;
    }
    value(m, std::format("{}.cp", what), expected.cp, *actual.cp);
    value(m, std::format("{}.cna", what), expected.cna, *actual.cna);
}

/// The Stability rows: a motor's row has no component, and its golden path is its mount's, the
/// component of the row before it.
void compareStabilityRows(Mismatches& m, std::string_view prefix,
                          const std::vector<GoldenCAStabilityRow>&                  expected,
                          const std::vector<ComponentAnalysisTables::StabilityRow>& actual,
                          const Rocket& rocket, GoldenCACounts& counts)
{
    m.integer(std::format("{}.stability: rows", prefix), static_cast<std::int64_t>(expected.size()),
              static_cast<std::int64_t>(actual.size()));
    std::string mountPath;
    for (std::size_t i = 0; i < std::min(expected.size(), actual.size()); i++)
    {
        const GoldenCAStabilityRow&                  e = expected.at(i);
        const ComponentAnalysisTables::StabilityRow& a = actual.at(i);
        const std::string what                         = std::format("{}.stability[{}]", prefix, i);
        m.boolean(std::format("{}.motor", what), e.motor, a.component.isMotor());
        const std::string path = a.component.isMotor() ? mountPath : pathOfRow(rocket, a.component);
        if (!a.component.isMotor())
        {
            mountPath = path;
        }
        m.text(std::format("{}.path", what), e.path, path);
        m.text(std::format("{}.name", what), e.name, a.component.name);
        m.integer(std::format("{}.depth", what), e.depth, a.component.hierarchyDepth);
        compareStabilityValues(m, what, e, a);
        counts.rows++;
    }
}

void compareDragRows(Mismatches& m, std::string_view prefix,
                     const std::vector<GoldenCADragRow>&                  expected,
                     const std::vector<ComponentAnalysisTables::DragRow>& actual,
                     const Rocket& rocket, GoldenCACounts& counts)
{
    m.integer(std::format("{}.drag: rows", prefix), static_cast<std::int64_t>(expected.size()),
              static_cast<std::int64_t>(actual.size()));
    for (std::size_t i = 0; i < std::min(expected.size(), actual.size()); i++)
    {
        const GoldenCADragRow&                  e    = expected.at(i);
        const ComponentAnalysisTables::DragRow& a    = actual.at(i);
        const std::string                       what = std::format("{}.drag[{}]", prefix, i);
        m.text(std::format("{}.path", what), e.path, pathOfRow(rocket, a.component));
        m.text(std::format("{}.name", what), e.name, a.component.name);
        value(m, std::format("{}.pressureCD", what), e.pressureCD, a.pressureCD);
        value(m, std::format("{}.baseCD", what), e.baseCD, a.baseCD);
        value(m, std::format("{}.frictionCD", what), e.frictionCD, a.frictionCD);
        value(m, std::format("{}.perInstanceCD", what), e.perInstanceCD, a.perInstanceCD);
        value(m, std::format("{}.totalCD", what), e.totalCD, a.totalCD);
        counts.rows++;
    }
}

void compareRollRows(Mismatches& m, std::string_view prefix,
                     const std::vector<GoldenCARollRow>&                  expected,
                     const std::vector<ComponentAnalysisTables::RollRow>& actual,
                     const Rocket& rocket, GoldenCACounts& counts)
{
    m.integer(std::format("{}.roll: rows", prefix), static_cast<std::int64_t>(expected.size()),
              static_cast<std::int64_t>(actual.size()));
    for (std::size_t i = 0; i < std::min(expected.size(), actual.size()); i++)
    {
        const GoldenCARollRow&                  e    = expected.at(i);
        const ComponentAnalysisTables::RollRow& a    = actual.at(i);
        const std::string                       what = std::format("{}.roll[{}]", prefix, i);
        m.text(std::format("{}.path", what), e.path, pathOfRow(rocket, a.component));
        m.text(std::format("{}.name", what), e.name, a.component.name);
        value(m, std::format("{}.rollForcing", what), e.rollForcing, a.rollForcing);
        value(m, std::format("{}.rollDamping", what), e.rollDamping, a.rollDamping);
        value(m, std::format("{}.totalRoll", what), e.totalRoll, a.totalRoll);
        counts.rows++;
    }
}

void compareWarnings(Mismatches& m, std::string_view prefix,
                     const std::vector<std::string>& expected, const WarningSet& actual,
                     GoldenCACounts& counts)
{
    std::vector<std::string> texts;
    for (const Warning& warning : actual)
    {
        texts.push_back(warning.toString());
    }
    m.integer(std::format("{}.warnings: number", prefix),
              static_cast<std::int64_t>(expected.size()), static_cast<std::int64_t>(texts.size()));
    for (std::size_t i = 0; i < std::min(expected.size(), texts.size()); i++)
    {
        m.text(std::format("{}.warnings[{}]", prefix, i), expected.at(i), texts.at(i));
        counts.warnings++;
    }
}

/// Parameters of @p rocket at @p conditions.
void setConditions(CAParameters& parameters, const GoldenCAConditions& conditions)
{
    parameters.setTheta(conditions.theta);
    parameters.setAOA(conditions.aoa);
    parameters.setMach(conditions.mach);
    parameters.setRollRate(conditions.rollRate);
}

/// The configuration's header against @p expected.
void compareHeader(Mismatches& m, const GoldenCAConfiguration& expected,
                   const FlightConfiguration& config, bool randomConfigurationId,
                   const Preferences& preferences)
{
    m.boolean("isDefault", expected.isDefault, config.getId().isDefaultId());
    if (config.getId().isDefaultId() || !randomConfigurationId)
    {
        m.text("id", expected.id, config.getId().toString());
    }
    m.text("name", expected.name, config.getName(preferences));
}

/// The golden's own record of OpenRocket's Worst: a direction getWorstCP() tries, the tables'
/// theta, and a recomputation exactly when it is not the dialog's first theta.
void checkGoldenWorst(Mismatches& m, const GoldenCAConfiguration& expected,
                      const GoldenCAManifest& manifest)
{
    if (!isWorstCpDirection(expected.worstTheta))
    {
        m.note(std::format("the golden worst theta {} is none of getWorstCP()'s directions",
                           expected.worstTheta));
    }
    m.exact("worst.theta of the tables", expected.worstTheta, expected.worst.theta);
    m.boolean("worst.recomputed", !MathUtil::equals(expected.worstTheta, manifest.worst.theta),
              expected.worstRecomputed);
}

/// The tables of the selected configuration of @p rocket against @p expected: OpenRocket's as the
/// dialog opens at its worst direction, QtRocket's Worst, then at the fixed conditions.
void compareConfiguration(Mismatches& m, const GoldenCAConfiguration& expected,
                          const Rocket& rocket, const GoldenCAManifest& manifest,
                          const Preferences& preferences, GoldenCACounts& counts)
{
    const FlightConfiguration& config = rocket.getSelectedConfiguration();
    BarrowmanCalculator        calculator;
    FlightConditions           conditions(config);

    checkGoldenWorst(m, expected, manifest);
    CAParameters atJavasWorst(rocket, manifest.worst.theta, preferences);
    setConditions(atJavasWorst, manifest.worst);
    atJavasWorst.setTheta(expected.worstTheta);
    compareCATables(
        m, "worst", expected.worst,
        ComponentAnalysisTables::compute(config, calculator, atJavasWorst, false, conditions),
        rocket, counts);
    checkCAWorstTheta(m, expected.worst, rocket, manifest.worst, preferences);
    counts.worstThetas++;

    CAParameters fixed(rocket, manifest.fixed.theta, preferences);
    setConditions(fixed, manifest.fixed);
    compareCATables(m, "fixed", expected.fixed,
                    ComponentAnalysisTables::compute(config, calculator, fixed, false, conditions),
                    rocket, counts);
}

/// The lines of @p text, without their '\n' (a text that does not end with one has a last line
/// without it).
[[nodiscard]] std::vector<std::string_view> linesOf(std::string_view text)
{
    std::vector<std::string_view> lines;
    while (!text.empty())
    {
        const std::size_t end = std::min(text.find('\n'), text.size());
        lines.push_back(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return lines;
}

/// The export of @p branch (the manifest's sweep) against the golden text, line by line.
void compareExport(Mismatches& m, const GoldenCAManifest& manifest, const std::string& expected,
                   const CAParameters& parameters, const CADataBranch& branch,
                   const CADomainDataType& domain, const Rocket& rocket,
                   const Preferences& preferences, GoldenCACounts& counts)
{
    std::vector<const CADataType*> fields;
    std::vector<std::vector<Uuid>> components;
    std::vector<const Unit*>       units;
    for (const CADataTypeId id : manifest.csv.fields)
    {
        const CADataType& type = CADataType::get(id);
        fields.push_back(&type);
        components.push_back({rocket.getId()});
        units.push_back(&type.getUnitGroup().getDefaultUnit());
    }
    const CsvExport::ComponentAnalysisOptions options{
        .fieldSeparator      = manifest.csv.fieldSeparator,
        .decimalPlaces       = manifest.csv.decimalPlaces,
        .exponentialNotation = manifest.csv.exponentialNotation,
        .commentStarter      = manifest.csv.commentStarter,
        .analysisComments    = manifest.csv.analysisComments,
        .fieldDescriptions   = manifest.csv.fieldDescriptions};
    std::ostringstream stream;
    const Result<void> written = CsvExport::exportCsv(stream, parameters, branch, domain, fields,
                                                      components, units, preferences, options);
    if (!written)
    {
        m.note(std::format("export: {}", written.error().message));
        return;
    }
    const std::string                   text          = stream.str();
    const std::vector<std::string_view> expectedLines = linesOf(expected);
    const std::vector<std::string_view> actualLines   = linesOf(text);
    m.integer("export: lines", static_cast<std::int64_t>(expectedLines.size()),
              static_cast<std::int64_t>(actualLines.size()));
    m.boolean("export: the last line ends", expected.ends_with('\n'), text.ends_with('\n'));
    for (std::size_t i = 0; i < std::min(expectedLines.size(), actualLines.size()); i++)
    {
        m.text(std::format("export line {}", i + 1), expectedLines.at(i), actualLines.at(i));
    }
    counts.exports++;
}

/// The golden columns of @p expected against @p actual.
void compareColumns(Mismatches& m, const GoldenCASweepDefinition& definition,
                    const GoldenCASweep& expected, const CADataBranch& actual, const Rocket& rocket,
                    GoldenCACounts& counts)
{
    for (const GoldenCAColumn& column : expected.columns)
    {
        const std::vector<std::size_t> indices = definition.storedIndices(column.path);
        const std::string              what =
            std::format("{} {}", column.path, goldenCADataTypeName(column.type));
        const RocketComponent* const component = componentAtGoldenPath(rocket, column.path);
        if (component == nullptr)
        {
            m.note(std::format("{}: no such component", what));
            continue;
        }
        m.text(std::format("{}.name", what), column.name, component->getName());
        const CADataType&                        type   = CADataType::get(column.type);
        const std::optional<std::vector<double>> values = actual.getClone(type, component->getId());
        if (!values.has_value())
        {
            m.note(std::format("{}: QtRocket has no such column", what));
            continue;
        }
        value(m, std::format("{}.minimum", what), column.minimum,
              actual.getMinimum(type, component->getId()));
        value(m, std::format("{}.maximum", what), column.maximum,
              actual.getMaximum(type, component->getId()));
        m.integer(std::format("{}: values", what), static_cast<std::int64_t>(indices.size()),
                  static_cast<std::int64_t>(column.values.size()));
        for (std::size_t k = 0; k < std::min(indices.size(), column.values.size()); k++)
        {
            const std::size_t index = indices.at(k);
            if (index < values->size())
            {
                value(m, std::format("{}[{}]", what, index), column.values.at(k),
                      values->at(index));
                counts.values++;
            }
        }
        counts.columns++;
    }
}

/// QtRocket has a column exactly where the golden has one, of every component the sweep keeps
/// (all, or the assemblies).
void compareColumnSet(Mismatches& m, const GoldenCASweepDefinition& definition,
                      const GoldenCASweep& expected, const CADataBranch& actual,
                      const Rocket& rocket)
{
    std::set<std::pair<std::string, CADataTypeId>, std::less<>> golden;
    for (const GoldenCAColumn& column : expected.columns)
    {
        golden.emplace(column.path, column.type);
    }
    rocket.forEach([&](const RocketComponent& component) {
        if (!definition.allComponents && !isAssembly(component.kind()))
        {
            return;
        }
        const std::string path = goldenPathOf(component);
        for (const CADataType* const type : CADataType::allTypes())
        {
            const bool has = actual.getClone(*type, component.getId()).has_value();
            if (has != golden.contains(std::pair{path, type->getId()}))
            {
                m.note(std::format("{} {} ({}): QtRocket has {} column", path,
                                   goldenCADataTypeName(type->getId()), component.getName(),
                                   has ? "a" : "no"));
            }
        }
    });
}

/// The tables of the selected configuration of @p rocket at the manifest's supersonic conditions
/// (Worst off), with a BarrowmanCalculator and FlightConditions of their own.
void compareSupersonic(GoldenCAComparison& result, const Rocket& rocket, const GoldenCAInput& input,
                       const GoldenCAManifest& manifest, const Preferences& preferences)
{
    Mismatches                 m("supersonic");
    const FlightConfiguration& config = rocket.getSelectedConfiguration();
    BarrowmanCalculator        calculator;
    FlightConditions           conditions(config);
    CAParameters               parameters(rocket, manifest.supersonic.theta, preferences);
    setConditions(parameters, manifest.supersonic);
    compareCATables(
        m, "supersonic", input.supersonic,
        ComponentAnalysisTables::compute(config, calculator, parameters, false, conditions), rocket,
        result.compared);
    result.report += m.report();
}

/// Every sweep of the manifest on the selected configuration at the fixed conditions, and the
/// export of its sweep.
void compareSweeps(GoldenCAComparison& result, const Rocket& rocket, const GoldenCAInput& input,
                   const GoldenCAManifest& manifest, const Preferences& preferences)
{
    BarrowmanCalculator calculator;
    CAParameters        parameters(rocket, manifest.fixed.theta, preferences);
    setConditions(parameters, manifest.fixed);
    // The General tab's unit selectors give the parameters the default units.
    parameters.setThetaUnit(&unitGroup(UnitGroupId::ANGLE).getDefaultUnit());
    parameters.setAOAUnit(&unitGroup(UnitGroupId::ANGLE).getDefaultUnit());
    parameters.setMachUnit(&unitGroup(UnitGroupId::COEFFICIENT).getDefaultUnit());
    parameters.setRollRateUnit(&unitGroup(UnitGroupId::ROLL).getDefaultUnit());
    const CAParameterSweep sweep(parameters, calculator, rocket);
    for (const GoldenCASweepDefinition& definition : manifest.sweeps)
    {
        Mismatches                 m(std::format("sweep {}", definition.name));
        const GoldenCASweep* const expected = input.findSweep(definition.name);
        const CADomainDataType&    domain   = CADomainDataType::get(definition.domain);
        const Result<CADataBranch> branch =
            sweep.sweep(domain, definition.min, definition.max, definition.delta);
        if (expected == nullptr || !branch)
        {
            m.note(expected == nullptr ? std::string{"no golden sweep"} : branch.error().message);
            result.report += m.report();
            continue;
        }
        compareCASweep(m, definition, *expected, *branch, rocket, result.compared);
        if (definition.name == manifest.csv.sweep)
        {
            compareExport(m, manifest, input.csv, parameters, *branch, domain, rocket, preferences,
                          result.compared);
        }
        result.report += m.report();
    }
}

}  // namespace

GoldenCACounts& GoldenCACounts::operator+=(const GoldenCACounts& other)
{
    configurations += other.configurations;
    tables += other.tables;
    rows += other.rows;
    warnings += other.warnings;
    worstThetas += other.worstThetas;
    sweeps += other.sweeps;
    columns += other.columns;
    values += other.values;
    exports += other.exports;
    return *this;
}

std::string toText(const GoldenCACounts& counts)
{
    return std::format(
        "{} configurations, {} tables, {} rows, {} warnings, {} worst thetas, {} "
        "sweeps, {} columns, {} values, {} exports",
        counts.configurations, counts.tables, counts.rows, counts.warnings, counts.worstThetas,
        counts.sweeps, counts.columns, counts.values, counts.exports);
}

std::ostream& operator<<(std::ostream& out, const GoldenCACounts& counts)
{
    return out << toText(counts);
}

GoldenCACounts goldenCACounts(const GoldenCAInput& input)
{
    GoldenCACounts counts;
    for (const GoldenCAConfiguration& configuration : input.configurations)
    {
        counts.configurations++;
        counts.worstThetas++;
        for (const GoldenCATables* const tables : {&configuration.worst, &configuration.fixed})
        {
            counts.tables++;
            counts.rows += static_cast<int>(tables->stability.size() + tables->drag.size() +
                                            tables->roll.size());
            counts.warnings += static_cast<int>(tables->warnings.size());
        }
    }
    counts.tables++;
    counts.rows += static_cast<int>(input.supersonic.stability.size() +
                                    input.supersonic.drag.size() + input.supersonic.roll.size());
    counts.warnings += static_cast<int>(input.supersonic.warnings.size());
    for (const GoldenCASweep& sweep : input.sweeps)
    {
        counts.sweeps++;
        counts.columns += static_cast<int>(sweep.columns.size());
        for (const GoldenCAColumn& column : sweep.columns)
        {
            counts.values += static_cast<int>(column.values.size());
        }
    }
    counts.exports = input.csv.empty() ? 0 : 1;
    return counts;
}

void compareCATables(GoldenMismatches& m, std::string_view prefix, const GoldenCATables& expected,
                     const ComponentAnalysisTables& actual, const Rocket& rocket,
                     GoldenCACounts& counts)
{
    m.exact(std::format("{}.theta", prefix), expected.theta, actual.theta());
    value(m, std::format("{}.referenceLength", prefix), expected.referenceLength,
          actual.referenceLength());
    value(m, std::format("{}.referenceArea", prefix), expected.referenceArea,
          actual.referenceArea());
    if (actual.forceAnalysisError().has_value())
    {
        m.note(std::format("{}: the force analysis failed: {}", prefix,
                           actual.forceAnalysisError()->message));
    }
    compareStabilityRows(m, prefix, expected.stability, actual.stabilityRows(), rocket, counts);
    compareDragRows(m, prefix, expected.drag, actual.dragRows(), rocket, counts);
    compareRollRows(m, prefix, expected.roll, actual.rollRows(), rocket, counts);
    compareWarnings(m, prefix, expected.warnings, actual.warnings(), counts);
    counts.tables++;
}

void compareCASweep(GoldenMismatches& m, const GoldenCASweepDefinition& definition,
                    const GoldenCASweep& expected, const CADataBranch& actual, const Rocket& rocket,
                    GoldenCACounts& counts)
{
    m.integer("points of the golden sweep", static_cast<std::int64_t>(definition.values.size()),
              static_cast<std::int64_t>(expected.points));
    m.integer("points", static_cast<std::int64_t>(expected.points),
              static_cast<std::int64_t>(actual.getLength()));
    const std::vector<double>* const domain =
        actual.getView(CADomainDataType::get(definition.domain));
    if (domain == nullptr)
    {
        m.note("no domain column");
    }
    else
    {
        m.integer("domain values", static_cast<std::int64_t>(definition.values.size()),
                  static_cast<std::int64_t>(domain->size()));
        for (std::size_t i = 0; i < std::min(definition.values.size(), domain->size()); i++)
        {
            m.exact(std::format("domain[{}]", i), definition.values.at(i), domain->at(i));
        }
    }
    compareColumns(m, definition, expected, actual, rocket, counts);
    compareColumnSet(m, definition, expected, actual, rocket);
    counts.sweeps++;
}

void checkCAWorstTheta(GoldenMismatches& m, const GoldenCATables& expected, const Rocket& rocket,
                       const GoldenCAConditions& conditions, const Preferences& preferences)
{
    const FlightConfiguration& config = rocket.getSelectedConfiguration();
    BarrowmanCalculator        calculator;
    FlightConditions           flightConditions(config);
    CAParameters               parameters(rocket, conditions.theta, preferences);
    setConditions(parameters, conditions);
    const ComponentAnalysisTables opened =
        ComponentAnalysisTables::compute(config, calculator, parameters, true, flightConditions);
    if (!isWorstCpDirection(opened.theta()))
    {
        m.note(std::format("QtRocket's worst theta {} is none of getWorstCP()'s directions",
                           opened.theta()));
    }
    const bool moved = !MathUtil::equals(opened.theta(), conditions.theta);
    if (opened.worstTheta().has_value() != moved ||
        (moved && opened.worstTheta().value_or(0.0) != opened.theta()))
    {
        m.note(std::format("QtRocket's tables at {}, its worst theta {}", opened.theta(),
                           opened.worstTheta().value_or(conditions.theta)));
    }
    if (expected.stability.empty() || opened.stabilityRows().empty() ||
        !opened.stabilityRows().front().cp.has_value())
    {
        m.note("no rocket's CP to compare at QtRocket's worst theta");
    }
    else
    {
        value(m, "the rocket's CP at QtRocket's worst theta", expected.stability.front().cp,
              *opened.stabilityRows().front().cp);
    }
    // The dialog sets the direction found, which computes again: the same direction, no new one.
    parameters.setTheta(opened.theta());
    const ComponentAnalysisTables again =
        ComponentAnalysisTables::compute(config, calculator, parameters, true, flightConditions);
    if (again.worstTheta().has_value() || again.theta() != opened.theta())
    {
        m.note(std::format("QtRocket's Worst computed again at {} gives {}", opened.theta(),
                           again.theta()));
    }
}

GoldenCAComparison compareComponentAnalysis(Rocket& rocket, const GoldenCAInput& input,
                                            const GoldenCAManifest& manifest,
                                            bool                    randomConfigurationId,
                                            const Preferences&      preferences)
{
    const DefaultUnitsGuard units;  // the warnings and the export write values in units
    GoldenCAComparison      result;
    Mismatches              file("file");
    file.integer("schemaVersion", kGoldenCASchemaVersion, input.schemaVersion);
    file.integer("configurations: number", static_cast<std::int64_t>(input.configurations.size()),
                 static_cast<std::int64_t>(rocket.getConfigurationCount()) + 1);
    file.integer("selectedIndex", input.selectedIndex, selectedIndex(rocket));
    result.report += file.report();

    const FlightConfigurationId selected = rocket.getSelectedConfiguration().getId();
    for (const GoldenCAConfiguration& expected : input.configurations)
    {
        Mismatches m(std::format("configuration {}", expected.index));
        if (expected.index < 0 || expected.index > rocket.getConfigurationCount())
        {
            m.note("no such configuration in the rocket");
            result.report += m.report();
            continue;
        }
        const FlightConfiguration& config =
            rocket.getFlightConfigurationByIndex(expected.index, true);
        rocket.setSelectedConfiguration(config.getId());
        compareHeader(m, expected, config, randomConfigurationId, preferences);
        compareConfiguration(m, expected, rocket, manifest, preferences, result.compared);
        result.compared.configurations++;
        result.report += m.report();
    }
    rocket.setSelectedConfiguration(selected);

    compareSupersonic(result, rocket, input, manifest, preferences);
    compareSweeps(result, rocket, input, manifest, preferences);
    return result;
}

}  // namespace QtRocket::Test
