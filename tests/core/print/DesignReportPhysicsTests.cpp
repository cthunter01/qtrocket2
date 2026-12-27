#include "QtRocket/print/DesignReportPhysics.h"

#include <cmath>
#include <string>

#include <gtest/gtest.h>

#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/mass/MassCalculator.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "print/DesignReportTestSupport.h"
#include "unit/DefaultUnitsGuard.h"

// DesignReportPhysics: the design report's mass, CG, CP and stability and their four texts, as
// OpenRocket's hidden design view has them (RocketPanel.updateExtras() and RocketInfo), of the
// configuration the caller gives.

namespace
{

using QtRocket::BarrowmanCalculator;
using QtRocket::Coordinate;
using QtRocket::DesignReportPhysics;
using QtRocket::FlightConditions;
using QtRocket::FlightConfiguration;
using QtRocket::InMemoryPreferences;
using QtRocket::LoadedDocument;
using QtRocket::MassCalculator;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::unitGroup;
using QtRocket::UnitGroupId;
using QtRocket::WarningSet;
using QtRocket::Test::DefaultUnitsGuard;
using QtRocket::Test::loadDesignReportDesign;

/// The physics of the selected configuration of @p rocket with every stage active, as the report
/// asks for them, with @p preferences.
[[nodiscard]] DesignReportPhysics physicsOfEveryStage(const Rocket&              rocket,
                                                      const InMemoryPreferences& preferences)
{
    FlightConfiguration configuration = rocket.getSelectedConfiguration().clone();
    configuration.setAllStages();
    return DesignReportPhysics::compute(rocket, configuration, preferences);
}

}  // namespace

// The numbers and the texts of the golden family's first case (design-report-example-a-simple-
// model-rocket.json: "71.3 g", "2.83 cal / 16.6 %", "26 cm", "33.1 cm").
TEST(DesignReportPhysics, ComputesTheSimpleModelRocket)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("example-a-simple-model-rocket");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const InMemoryPreferences preferences;

    const DesignReportPhysics physics =
        physicsOfEveryStage(loaded->document->getRocket(), preferences);

    EXPECT_NEAR(physics.mass, 0.07125913050521777, 1e-12);
    EXPECT_NEAR(physics.cg, 0.259812312416435, 1e-12);
    EXPECT_NEAR(physics.cp, 0.33055802703513604, 1e-12);
    EXPECT_EQ(physics.stability, physics.cp - physics.cg);
    EXPECT_NEAR(physics.stabilityPrimary, 2.829828584748042, 1e-9);
    EXPECT_NEAR(physics.stabilitySecondary, 16.630398358886, 1e-9);
    EXPECT_EQ(physics.massText, "71.3 g");
    EXPECT_EQ(physics.stabilityText, "2.83 cal / 16.6 %");
    EXPECT_EQ(physics.cgText, "26 cm");
    EXPECT_EQ(physics.cpText, "33.1 cm");
}

// RocketPanel.updateExtras() of a design view without conditions: the launch mass's centre, and
// the worst CP at the preferences' default Mach number without an angle of attack or a roll.
TEST(DesignReportPhysics, IsTheLaunchMassAndTheWorstCpAtTheDefaultMachNumber)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-parallel");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const Rocket&       rocket = loaded->document->getRocket();
    InMemoryPreferences preferences;
    preferences.setDefaultMach(0.7);
    FlightConfiguration configuration = rocket.getSelectedConfiguration().clone();
    configuration.setAllStages();

    const DesignReportPhysics physics =
        DesignReportPhysics::compute(rocket, configuration, preferences);

    const Coordinate cg = MassCalculator::calculateLaunch(configuration).getCM();
    FlightConditions conditions(configuration);
    conditions.setMach(0.7);
    conditions.setAOA(0);
    conditions.setRollRate(0);
    WarningSet       warnings;
    const Coordinate cp = BarrowmanCalculator().getWorstCP(configuration, conditions, &warnings);
    EXPECT_EQ(physics.mass, cg.weight);
    EXPECT_EQ(physics.cg, cg.x);
    EXPECT_EQ(physics.cp, cp.x);
    EXPECT_EQ(physics.stability, cp.x - cg.x);

    // Another Mach number, another CP.
    const InMemoryPreferences defaults;
    EXPECT_NE(DesignReportPhysics::compute(rocket, configuration, defaults).cp, physics.cp);
}

// RocketInfo.getStabilityCombined(): the secondary unit's value is left out when the preference
// says so.
TEST(DesignReportPhysics, LeavesTheSecondaryStabilityOutWhenThePreferenceIsOff)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    InMemoryPreferences preferences;
    const std::string   both =
        physicsOfEveryStage(loaded->document->getRocket(), preferences).stabilityText;
    preferences.setDisplaySecondaryStability(false);

    const DesignReportPhysics physics =
        physicsOfEveryStage(loaded->document->getRocket(), preferences);

    EXPECT_EQ(both, "2.03 cal / 13.7 %");
    EXPECT_EQ(physics.stabilityText, "2.03 cal");
    // The numbers stay.
    EXPECT_NEAR(physics.stabilitySecondary, 13.697936775048156, 1e-9);
}

// ... and when the two units are the same one.
TEST(DesignReportPhysics, LeavesTheSecondaryStabilityOutWhenItsUnitIsThePrimaryOne)
{
    const DefaultUnitsGuard      units;
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const InMemoryPreferences preferences;
    ASSERT_TRUE(unitGroup(UnitGroupId::STABILITY).setDefaultUnit("%"));

    const DesignReportPhysics physics =
        physicsOfEveryStage(loaded->document->getRocket(), preferences);

    EXPECT_EQ(physics.stabilityText, "13.7 %");
    EXPECT_NEAR(physics.stabilityPrimary, 13.697936775048156, 1e-9);
}

// The texts are in the default units of the moment.
TEST(DesignReportPhysics, ItsTextsAreInTheDefaultUnits)
{
    const DefaultUnitsGuard      units;
    const Result<LoadedDocument> loaded = loadDesignReportDesign("example-a-simple-model-rocket");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const InMemoryPreferences preferences;
    ASSERT_TRUE(unitGroup(UnitGroupId::MASS).setDefaultUnit("oz"));
    ASSERT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit("in"));

    const DesignReportPhysics physics =
        physicsOfEveryStage(loaded->document->getRocket(), preferences);

    EXPECT_EQ(physics.massText, "2.51 oz");
    EXPECT_EQ(physics.cgText, "10.229 in");
    EXPECT_EQ(physics.cpText, "13.014 in");
}

// OpenRocket bug 233, "The design report's mass, stability, CG and CP are of the stages active in
// the design view" (DesignReportPhysics.h): the numbers are of the configuration given, and the
// report gives one with every stage. The design's booster is inactive in its selected
// configuration.
TEST(DesignReportPhysics, IsOfTheStagesOfTheConfigurationItIsGiven)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-inactive-stage");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const Rocket&              rocket   = loaded->document->getRocket();
    const FlightConfiguration& selected = rocket.getSelectedConfiguration();
    ASSERT_TRUE(selected.isStageActive(0));
    ASSERT_FALSE(selected.isStageActive(1));
    const InMemoryPreferences preferences;

    const DesignReportPhysics sustainer =
        DesignReportPhysics::compute(rocket, selected, preferences);
    const DesignReportPhysics everyStage = physicsOfEveryStage(rocket, preferences);

    // The sustainer with its A8, and both stages with the B6 too: the stage masses of the golden
    // family's motor table.
    EXPECT_NEAR(sustainer.mass, 0.0601, 5e-5);
    EXPECT_NEAR(everyStage.mass, 0.10082387090231118, 1e-12);
    EXPECT_EQ(everyStage.massText, "101 g");
    EXPECT_EQ(everyStage.stabilityText, "1.96 cal / 10.4 %");
    EXPECT_EQ(everyStage.cgText, "33 cm");
    EXPECT_EQ(everyStage.cpText, "37.9 cm");
    EXPECT_NE(sustainer.cgText, everyStage.cgText);
    // Nothing of the design changed.
    EXPECT_FALSE(selected.isStageActive(1));
}

// A design without components: no mass and no CP, so both centres are 0, the stability is 0 and
// its percentage of a length of 0 is not a number. (Kept as OpenRocket prints it; OpenRocket bug
// 236, "An empty design prints 'Stability: 0 cal / NaN %' and divides by a zero figure width" is
// the figure's, DesignReportFigure.h.)
TEST(DesignReportPhysics, AnEmptyDesignHasNoCentres)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-empty");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const InMemoryPreferences preferences;

    const DesignReportPhysics physics =
        physicsOfEveryStage(loaded->document->getRocket(), preferences);

    EXPECT_EQ(physics.mass, 0.0);
    EXPECT_EQ(physics.cg, 0.0);
    EXPECT_EQ(physics.cp, 0.0);
    EXPECT_EQ(physics.stability, 0.0);
    EXPECT_EQ(physics.stabilityPrimary, 0.0);
    EXPECT_TRUE(std::isnan(physics.stabilitySecondary));
    EXPECT_EQ(physics.massText, "0 g");
    EXPECT_EQ(physics.stabilityText, "0 cal / NaN %");
    EXPECT_EQ(physics.cgText, "0 cm");
    EXPECT_EQ(physics.cpText, "0 cm");
    // No carets on a design without a length.
    EXPECT_TRUE(std::isnan(physics.cgCaret.x));
    EXPECT_TRUE(std::isnan(physics.cgCaret.y));
    EXPECT_TRUE(std::isnan(physics.cpCaret.x));
    EXPECT_TRUE(std::isnan(physics.cpCaret.y));
}

// RocketPanel.updateExtras(): the carets stand at the centres, in the figure's metres, the CP's
// on the axis.
TEST(DesignReportPhysics, TheCaretsStandAtTheCentres)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("example-a-simple-model-rocket");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const InMemoryPreferences preferences;

    const DesignReportPhysics physics =
        physicsOfEveryStage(loaded->document->getRocket(), preferences);

    EXPECT_EQ(physics.cgCaret.x, physics.cg);
    EXPECT_EQ(physics.cpCaret.x, physics.cp);
    // The CG is a tenth of a millimetre off the axis (the launch lug), as the golden family's
    // figure record has it; the CP is on it.
    EXPECT_NEAR(physics.cgCaret.y, 9.52418032191465e-05, 1e-12);
    EXPECT_EQ(physics.cpCaret.y, 0.0);
}
