#include "QtRocket/print/DesignReportPhysics.h"

#include <cmath>
#include <limits>
#include <memory>
#include <string>

#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/mass/MassCalculator.h"
#include "QtRocket/mass/RigidBody.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/StabilityUnits.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// A caret's place for the centre @p centre (RocketPanel.updateExtras(), :1518-1529): its x, and
/// its y and z mapped into the figure's plane at DesignReportPhysics::kCaretRotation; NaN for a
/// centre whose weight is not above @p minimumWeight.
[[nodiscard]] Point2D caretOf(const Coordinate& centre, double minimumWeight)
{
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    if (!(centre.weight > minimumWeight))
    {
        return {kNaN, kNaN};
    }
    // map the 3D value into the 2D Display Panel
    const double rotation = DesignReportPhysics::kCaretRotation;
    return {centre.x, (centre.y * std::cos(rotation)) + (centre.z * std::sin(rotation))};
}

/// RocketInfo.getStabilityCombined() of @p stability in @p unit and @p secondaryUnit.
[[nodiscard]] std::string combinedStabilityText(double stability, const Unit& unit,
                                                const Unit&        secondaryUnit,
                                                const Preferences& preferences)
{
    std::string text = unit.toStringUnit(stability);
    // Don't display secondary units if the stability is NaN, or if the secondary unit is the same
    // as the primary unit, or if it is disabled in the preferences
    if (std::isnan(stability) || secondaryUnit.equals(unit) ||
        !preferences.isDisplaySecondaryStability())
    {
        return text;
    }
    text += " / ";
    text += secondaryUnit.toStringUnit(stability);
    return text;
}

}  // namespace

DesignReportPhysics DesignReportPhysics::compute(const Rocket&              rocket,
                                                 const FlightConfiguration& configuration,
                                                 const Preferences&         preferences)
{
    // RocketPanel.updateExtras() of a design view in which no condition was set (its cpMach,
    // cpAOA, cpRoll and cpTheta are NaN): the default Mach number, no angle of attack, no roll,
    // and the worst CP over the wind direction.
    FlightConditions conditions(configuration);
    conditions.setMach(preferences.getDefaultMach());
    conditions.setAOA(0);
    conditions.setRollRate(0);

    // RocketInfoContextHelper.computePhysics() and calculateCp().
    const double        length = configuration.getLength();
    BarrowmanCalculator calculator;
    WarningSet          warnings;
    calculator.checkGeometry(configuration, rocket, &warnings);
    const Coordinate cp = calculator.getWorstCP(configuration, conditions, &warnings);
    const Coordinate cg = MassCalculator::calculateLaunch(configuration).getCM();

    DesignReportPhysics physics;
    // RocketInfoContextHelper.applyCgAndCp().
    physics.cg        = cg.weight > MassCalculator::kMinMass ? cg.x : 0;
    physics.cp        = cp.weight > MathUtil::kEpsilon ? cp.x : 0;
    physics.mass      = cg.weight;
    physics.stability = physics.cp - physics.cg;

    // RocketInfo.setCurrentConfig(): the units bound to the configuration. They read it when
    // they convert, so every text is made here, while the caller's configuration is alive.
    const std::unique_ptr<UnitGroup::StabilityUnitGroup> stabilityUnits =
        StabilityUnits::stabilityUnits(configuration);
    const std::unique_ptr<UnitGroup::StabilityUnitGroup> secondaryStabilityUnits =
        StabilityUnits::secondaryStabilityUnits(configuration);
    const Unit& stabilityUnit          = stabilityUnits->getDefaultUnit();
    const Unit& secondaryStabilityUnit = secondaryStabilityUnits->getDefaultUnit();
    physics.stabilityPrimary           = stabilityUnit.toUnit(physics.stability);
    physics.stabilitySecondary         = secondaryStabilityUnit.toUnit(physics.stability);

    physics.massText = unitGroup(UnitGroupId::MASS).getDefaultUnit().toStringUnit(physics.mass);
    physics.stabilityText  = combinedStabilityText(physics.stability, stabilityUnit,
                                                   secondaryStabilityUnit, preferences);
    const Unit& lengthUnit = unitGroup(UnitGroupId::LENGTH).getDefaultUnit();
    physics.cgText         = lengthUnit.toStringUnit(physics.cg);
    physics.cpText         = lengthUnit.toStringUnit(physics.cp);

    // RocketPanel.updateExtras(), :1543-1560: carets only for a design that has a length (the
    // side view is the report's).
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    physics.cpCaret       = {kNaN, kNaN};
    physics.cgCaret       = {kNaN, kNaN};
    if (length > 0)
    {
        physics.cpCaret = caretOf(cp, MathUtil::kEpsilon);
        physics.cgCaret = caretOf(cg, MassCalculator::kMinMass);
    }
    return physics;
}

}  // namespace QtRocket
