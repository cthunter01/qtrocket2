#pragma once

#include <string>

#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

// The comment is formatted by hand: the marker of the OpenRocket bug stays on one line, unbroken,
// so that it is found when the bug gets its number.
// clang-format off
/// The mass and the stability the design report prints below its figure, and where its figure
/// has the two carets: what OpenRocket's DesignReport reads from the RocketInfo and the carets of
/// a hidden design view (RocketPanel.updateExtras(), RocketPanel.java:1472-1565, with
/// RocketInfoContextHelper.computePhysics() and RocketInfo's getMassWithMotors(Unit),
/// getStabilityCombined(), getCg() and getCp()), computed here without a view.
///
/// It repeats, Qt-free, what the GUI's DesignPhysics and RocketInfo compute for the design view
/// (gui/src/figure/DesignPhysics.cpp, RocketInfo.cpp): the core cannot include the GUI, and the
/// GUI's are bound to a figure widget.
///
/// compute() is given the configuration to report on. The design report gives it a copy of the
/// selected configuration with every stage active (DesignReport):
///
/// OpenRocket bug (to be numbered): The design report's mass, stability, CG and CP are of the stages active in the design view
///
/// OpenRocket takes the numbers and the carets from the design view made when the report is
/// made, for the stages active then, and makes every stage active only afterwards
/// (DesignReport.java:209 and :231-243): the figure shows every stage, the numbers do not.
// clang-format on
struct DesignReportPhysics
{
    /// The mass at launch, with the motors, in kg (RocketInfo's massWithMotors: the weight of
    /// MassCalculator::calculateLaunch()'s centre of mass).
    double mass{0.0};
    /// The CG's and the CP's distance from the nose tip in metres, as RocketInfo holds them: 0
    /// for a centre without weight (RocketInfoContextHelper.applyCgAndCp(): a CG of a mass up to
    /// MassCalculator::kMinMass, a CP of a weight up to MathUtil::kEpsilon, the sentinel of a
    /// design without normal force).
    double cg{0.0};
    double cp{0.0};
    /// cp - cg, in metres.
    double stability{0.0};
    /// The stability in the default units of the configuration's stability units and of its
    /// secondary ones (UnitGroup.stabilityUnits() and secondaryStabilityUnits(): calibers and
    /// per cent of the length as OpenRocket starts), as the units convert it.
    double stabilityPrimary{0.0};
    double stabilitySecondary{0.0};

    /// The mass in the default mass unit, with the unit ("71.3 g").
    std::string massText;
    /// RocketInfo.getStabilityCombined(): the stability in its unit, then " / " and the
    /// stability in the secondary unit ("2.83 cal / 16.6 %"); the secondary one is left out when
    /// the stability is NaN, when the two units are equal and when the preferences say so
    /// (Preferences::isDisplaySecondaryStability()). An empty design prints "0 cal / NaN %", as
    /// OpenRocket (its length is 0).
    std::string stabilityText;
    /// The CG and the CP in the default length unit, with the unit ("26 cm").
    std::string cgText;
    std::string cpText;

    /// Where the figure has the CG and the CP caret, in the figure's metres (x along the rocket,
    /// y up): the centre's x, and its y and z turned into the figure's plane; NaN for a centre
    /// without weight, and both NaN for a configuration without length. The plane is that of
    /// kCaretRotation, whatever the report's figure rotation: see there.
    Point2D cgCaret;
    Point2D cpCaret;

    /// The rotation the carets' y is computed for: OpenRocket's carets are those of the hidden
    /// design view, whose own figure is never turned (RocketPanel.java:1479 reads its figure's
    /// rotation, 0; DesignReport turns only the PrintFigure, DesignReport.java:237). Kept as
    /// OpenRocket has it: a CG beside the axis (a launch lug's fraction of a millimetre) stands
    /// where the unturned view has it, also in a turned figure.
    static constexpr double kCaretRotation = 0.0;

    /// The values and the texts of @p configuration, a configuration of @p rocket (one the
    /// rocket holds or a clone()), with @p preferences' default Mach number and secondary
    /// stability switch: FlightConditions of the configuration at that Mach number, angle of
    /// attack 0 and roll rate 0, the worst CP over the wind direction (a new
    /// BarrowmanCalculator, after its geometry check of @p rocket), the CG and the mass of
    /// MassCalculator::calculateLaunch(). The texts are in the process-wide default units.
    /// Nothing of @p rocket or @p configuration changes but the configuration's caches.
    [[nodiscard]] static DesignReportPhysics compute(const Rocket&              rocket,
                                                     const FlightConfiguration& configuration,
                                                     const Preferences&         preferences);
};

}  // namespace QtRocket
