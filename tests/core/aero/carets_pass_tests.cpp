// Port of OpenRocket's swing test info.openrocket.swing.gui.figure3d.rendering.passes.
// CaretsPassTest (Milestone 6, run 2, part M2; decision O-M6-16). The 3D centre-of-pressure caret
// used to be computed inside CaretsPass from default flight conditions, which ignored the Mach,
// angle of attack and roll overrides of the design view (the component analysis's) and disagreed
// with the 2D figure and the overlay. QtRocket's 3D carets take the design view's CG and CP
// (DesignPhysics; the core's CaretsPassState::setPositions()), and CaretsPass's own fallback is
// not ported. The test does not touch the pass: it pins the premise of that decision, that the
// centre of pressure moves with Mach, through QtRocket's BarrowmanCalculator and
// FlightConditions.

#include <cmath>

#include <gtest/gtest.h>

#include "QtRocket/aero/AerodynamicCalculator.h"
#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Coordinate.h"
#include "rocket/TestRockets.h"

namespace QtRocket::Test
{
namespace
{

/// cpAtMach(): the CP of @p configuration at @p mach, an angle of attack of 0 and a roll rate of
/// 0.
[[nodiscard]] Coordinate cpAtMach(AerodynamicCalculator&     calculator,
                                  const FlightConfiguration& configuration, double mach)
{
    FlightConditions conditions(configuration);
    conditions.setMach(mach);
    conditions.setAOA(0);
    conditions.setRollRate(0);
    WarningSet warnings;
    return calculator.getCP(configuration, conditions, &warnings);
}

// Port of CaretsPassTest.centreOfPressureMovesWithMach
TEST(CaretsPassPremise, CentreOfPressureMovesWithMach)
{
    // buildRocket(): TestRockets.makeBigBlue() with every stage active.
    const TestBigBlue blue;
    blue.rocket->getSelectedConfiguration().setAllStages();
    const FlightConfiguration& configuration = blue.rocket->getSelectedConfiguration();
    BarrowmanCalculator        calculator;

    const Coordinate subsonic  = cpAtMach(calculator, configuration, 0.3);
    const Coordinate transonic = cpAtMach(calculator, configuration, 0.9);

    EXPECT_GT(subsonic.weight, 0.0) << "the test rocket should have a usable CP";
    EXPECT_GT(transonic.weight, 0.0) << "the test rocket should have a usable CP";
    // assertNotEquals(subsonic.getX(), transonic.getX(), 1.0e-6): they differ by more than 1e-6.
    EXPECT_GT(std::abs(subsonic.x - transonic.x), 1.0e-6)
        << "CP must depend on Mach, otherwise the caret could safely ignore it";
}

}  // namespace
}  // namespace QtRocket::Test
