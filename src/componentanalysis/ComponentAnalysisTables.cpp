#include "QtRocket/componentanalysis/ComponentAnalysisTables.h"

#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "QtRocket/aero/AerodynamicCalculator.h"
#include "QtRocket/aero/AerodynamicForces.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/aero/ForceMap.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/mass/CMAnalysisEntry.h"
#include "QtRocket/mass/MassCalculator.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

using RowComponent = ComponentAnalysisTables::RowComponent;

/// The Component column of @p component's rows: named "Total (Rocket)" for the rocket, after the
/// component otherwise (Java: the CM analysis entry's name in the stability table, toString() in
/// the others, the same name).
[[nodiscard]] RowComponent rowComponentOf(const RocketComponent& component, std::string name)
{
    RowComponent row;
    row.name        = component.kind() == ComponentKind::ROCKET
                          ? std::string(ComponentAnalysisTables::kRocketTotalName)
                          : std::move(name);
    row.componentId = component.getId();
    row.kind        = component.kind();
    if (const auto* const mass = dynamic_cast<const MassComponent*>(&component))
    {
        row.massComponentType = mass->getMassComponentType();
    }
    row.hierarchyDepth = ComponentAnalysisTables::getComponentHierarchyDepth(component);
    return row;
}

/// The stability row of an active motor (Java: the motor's CM analysis entry, by designation).
[[nodiscard]] std::optional<ComponentAnalysisTables::StabilityRow> motorRow(
    const MotorConfiguration& motorConfig, const CMAnalysisMap& cmMap, bool aerodynamics)
{
    // An active motor configuration always has a motor (FlightConfiguration::updateMotors()).
    QTROCKET_ASSERT(motorConfig.getMotor() != nullptr);
    const auto cmEntry = cmMap.find(CMAnalysisEntry::keyOf(*motorConfig.getMotor()));
    if (cmEntry == cmMap.end())
    {
        return std::nullopt;
    }
    ComponentAnalysisTables::StabilityRow row;
    row.component.name = cmEntry->second.name;
    row.component.hierarchyDepth =
        ComponentAnalysisTables::getComponentHierarchyDepth(asComponent(motorConfig.getMount())) +
        1;
    row.eachMass      = cmEntry->second.eachMass;
    row.aggregateMass = cmEntry->second.totalCM.weight;
    row.cg            = cmEntry->second.totalCM.x;
    if (aerodynamics)
    {
        row.cp  = 0.0;
        row.cna = 0.0;
    }
    return row;
}

/// The rows of a component in the three tables (Java's stateChanged() for one component).
struct ComponentRows
{
    ComponentAnalysisTables::StabilityRow           stability;
    std::optional<ComponentAnalysisTables::DragRow> drag;
    std::optional<ComponentAnalysisTables::RollRow> roll;
};

/// The rows of @p component, nullopt when it has no row in the CM analysis @p cmMap (an inactive
/// component: Java logs "Could not find massData entry for component") or none in the Stability
/// table. With the force analysis @p aeroData (null when it failed: no CP, no CNa, no drag or
/// roll row), the CP and CNa from its forces (NaN for an assembly without lift; 0 when it has no
/// forces: a component that is not aerodynamic), and a drag row and a roll row where the tables
/// take the component.
[[nodiscard]] std::optional<ComponentRows> componentRows(const RocketComponent& component,
                                                         const CMAnalysisMap&   cmMap,
                                                         const ForceMap*        aeroData)
{
    const auto cmEntry = cmMap.find(CMAnalysisEntry::keyOf(component));
    if (cmEntry == cmMap.end() ||
        !ComponentAnalysisTables::isComponentSupportedInStabilityTable(component))
    {
        return std::nullopt;
    }

    ComponentRows rows;
    rows.stability.component     = rowComponentOf(component, cmEntry->second.name);
    rows.stability.eachMass      = cmEntry->second.eachMass;
    rows.stability.aggregateMass = cmEntry->second.totalCM.weight;
    rows.stability.cg            = cmEntry->second.totalCM.x;
    if (aeroData == nullptr)
    {
        return rows;
    }

    const AerodynamicForces* const forces = aeroData->get(&component);
    if (forces == nullptr)
    {
        rows.stability.cp  = 0.0;
        rows.stability.cna = 0.0;
        return rows;
    }
    const Coordinate cp = forces->getCP();
    rows.stability.cp   = (isAssembly(component.kind()) && cp.weight < MathUtil::kEpsilon)
                              ? std::numeric_limits<double>::quiet_NaN()
                              : cp.x;
    rows.stability.cna  = cp.weight;

    // Include aerodynamic components and every aggregation level with calculated drag data.
    if (!std::isnan(forces->getCD()) &&
        ComponentAnalysisTables::isComponentSupportedInDragTable(component))
    {
        rows.drag = ComponentAnalysisTables::DragRow{.component     = rows.stability.component,
                                                     .pressureCD    = forces->getPressureCD(),
                                                     .baseCD        = forces->getBaseCD(),
                                                     .frictionCD    = forces->getFrictionCD(),
                                                     .perInstanceCD = forces->getCD(),
                                                     .totalCD       = forces->getCDTotal()};
    }
    // Roll forces are available both per fin set and as assembly totals.
    if (ComponentAnalysisTables::isComponentSupportedInRollTable(component))
    {
        rows.roll = ComponentAnalysisTables::RollRow{.component   = rows.stability.component,
                                                     .rollForcing = forces->getCrollForce(),
                                                     .rollDamping = forces->getCrollDamp(),
                                                     .totalRoll   = forces->getCroll()};
    }
    return rows;
}

}  // namespace

ComponentAnalysisTables ComponentAnalysisTables::compute(const FlightConfiguration& configuration,
                                                         AerodynamicCalculator&     calculator,
                                                         const CAParameters& parameters, bool worst,
                                                         FlightConditions& conditions)
{
    ComponentAnalysisTables tables;
    WarningSet              warnings;
    conditions.setAOA(parameters.getAOA());
    conditions.setTheta(parameters.getTheta());
    conditions.setMach(parameters.getMach());
    conditions.setRollRate(parameters.getRollRate());
    conditions.setReference(configuration);

    if (worst)
    {
        calculator.getWorstCP(configuration, conditions, nullptr);
        if (!MathUtil::equals(conditions.getTheta(), parameters.getTheta()))
        {
            // Java sets the theta model (0 to 2 pi), which computes everything again at that
            // direction (and finds it again): the tables below are that computation.
            tables.m_worstTheta = MathUtil::clamp(conditions.getTheta(), 0.0, 2 * std::numbers::pi);
            conditions.setTheta(*tables.m_worstTheta);
        }
    }
    tables.m_theta           = conditions.getTheta();
    tables.m_referenceLength = conditions.getRefLength();
    tables.m_referenceArea   = conditions.getRefArea();

    // keyed by the component's hashCode() or the motor's designation's (CMAnalysisEntry::keyOf())
    const CMAnalysisMap cmMap = MassCalculator::getCMAnalysis(configuration);

    const Result<ForceMap> aeroData =
        calculator.getForceAnalysis(configuration, conditions, &warnings);
    if (!aeroData)
    {
        // OpenRocket bug 135: Java dies of a NullPointerException here; the masses are shown
        // without the aerodynamics, and the Error is a warning.
        tables.m_forceAnalysisError = aeroData.error();
    }

    for (const StabilityTableSource& source : getStabilityTableSources(configuration))
    {
        if (const auto* const motorConfig = std::get_if<const MotorConfiguration*>(&source))
        {
            if (auto row = motorRow(**motorConfig, cmMap, aeroData.has_value()))
            {
                tables.m_stability.push_back(std::move(*row));
            }
            continue;
        }

        std::optional<ComponentRows> rows = componentRows(*std::get<const RocketComponent*>(source),
                                                          cmMap, aeroData ? &*aeroData : nullptr);
        if (!rows)
        {
            continue;
        }
        tables.m_stability.push_back(std::move(rows->stability));
        if (rows->drag)
        {
            tables.m_drag.push_back(std::move(*rows->drag));
        }
        if (rows->roll)
        {
            tables.m_roll.push_back(std::move(*rows->roll));
        }
    }

    tables.m_warnings = std::move(warnings);
    if (tables.m_forceAnalysisError)
    {
        tables.m_warnings.add(tables.m_forceAnalysisError->message);
    }
    return tables;
}

bool ComponentAnalysisTables::isComponentSupportedInStabilityTable(const RocketComponent& component)
{
    return !isAssembly(component.kind()) ||
           CADataType::isComponentRelevantForType(component, CADataType::get(CADataTypeId::CNA));
}

bool ComponentAnalysisTables::isComponentSupportedInDragTable(const RocketComponent& component)
{
    return CADataType::isComponentRelevantForType(component,
                                                  CADataType::get(CADataTypeId::TOTAL_CD));
}

bool ComponentAnalysisTables::isComponentSupportedInRollTable(const RocketComponent& component)
{
    return CADataType::isComponentRelevantForType(
        component, CADataType::get(CADataTypeId::TOTAL_ROLL_COEFFICIENT));
}

std::vector<ComponentAnalysisTables::StabilityTableSource>
ComponentAnalysisTables::getStabilityTableSources(const FlightConfiguration& configuration)
{
    std::vector<StabilityTableSource> sources;
    for (const RocketComponent* const component : configuration.getAllComponents())
    {
        sources.emplace_back(component);
        for (const MotorConfiguration& motorConfig : configuration.getActiveMotors())
        {
            if (&asComponent(motorConfig.getMount()) == component)
            {
                sources.emplace_back(&motorConfig);
            }
        }
    }
    return sources;
}

int ComponentAnalysisTables::getComponentHierarchyDepth(const RocketComponent& component) noexcept
{
    int depth = 0;
    for (const RocketComponent* ancestor = component.getParent(); ancestor != nullptr;
         ancestor                        = ancestor->getParent())
    {
        depth++;
    }
    return depth;
}

double ComponentAnalysisTables::dragShareReference() const noexcept
{
    return m_drag.empty() ? std::numeric_limits<double>::quiet_NaN() : m_drag.front().perInstanceCD;
}

double ComponentAnalysisTables::dragShare(double cd) const noexcept
{
    return 100 * cd / dragShareReference();
}

}  // namespace QtRocket
