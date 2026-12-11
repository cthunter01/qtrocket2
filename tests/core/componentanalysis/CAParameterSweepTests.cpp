#include "QtRocket/componentanalysis/CAParameterSweep.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/aero/AerodynamicCalculator.h"
#include "QtRocket/aero/AerodynamicForces.h"
#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/aero/ForceMap.h"
#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Uuid.h"
#include "aero/BarrowmanTestRockets.h"
#include "componentanalysis/ComponentAnalysisTablesPins.h"
#include "goldens/GoldenExamples.h"
#include "rocket/TestRockets.h"
#include "util/BigDecimalSweepPins.h"

namespace
{

using QtRocket::AerodynamicCalculator;
using QtRocket::AerodynamicForces;
using QtRocket::CADataBranch;
using QtRocket::CADataType;
using QtRocket::CADataTypeId;
using QtRocket::CADomainDataType;
using QtRocket::CAParameters;
using QtRocket::CAParameterSweep;
using QtRocket::Coordinate;
using QtRocket::FlightConditions;
using QtRocket::FlightConfiguration;
using QtRocket::ForceMap;
using QtRocket::Result;
using QtRocket::RocketComponent;
using QtRocket::Uuid;
using QtRocket::WarningSet;

constexpr double kEpsilon = 1e-9;

[[nodiscard]] const CADataType& caType(CADataTypeId id)
{
    return CADataType::get(id);
}

[[nodiscard]] const CADomainDataType& domainType(CADataTypeId id)
{
    return CADomainDataType::get(id);
}

/// The value of @p branch's column of @p id and @p componentId in row @p index, NaN when the
/// branch has no such column (Java's getByIndex() gives null).
[[nodiscard]] double valueAt(const CADataBranch& branch, CADataTypeId id, const Uuid& componentId,
                             std::size_t index)
{
    return branch.getByIndex(caType(id), componentId, index)
        .value_or(std::numeric_limits<double>::quiet_NaN());
}

/// The values of @p branch's column of the domain type @p id (empty when it has none).
[[nodiscard]] std::vector<double> domainValues(const CADataBranch& branch, CADataTypeId id)
{
    const std::vector<double>* const values = branch.getView(CADomainDataType::get(id));
    return values != nullptr ? *values : std::vector<double>{};
}

/// The branch of a sweep that has to succeed; an empty branch (and a failed expectation) when it
/// failed.
[[nodiscard]] CADataBranch succeeded(Result<CADataBranch> sweep)
{
    if (!sweep)
    {
        ADD_FAILURE() << "the sweep failed: " << sweep.error().message;
        return CADataBranch{"failed"};
    }
    return std::move(*sweep);
}

/// The test's AerodynamicCalculator (Java's Mockito mock): getForceAnalysis() hands out the
/// prepared force analyses in turn, the last one again when they run out, and records the
/// conditions it was given. Nothing else is called by a sweep.
class RecordingCalculator final : public AerodynamicCalculator
{
public:
    explicit RecordingCalculator(std::vector<ForceMap> results) : m_results(std::move(results)) { }

    [[nodiscard]] const std::vector<FlightConditions>& conditions() const noexcept
    {
        return m_conditions;
    }

    [[nodiscard]] double getStallAngle() const override { return 0.0; }

    [[nodiscard]] Coordinate getCP(const FlightConfiguration& /*configuration*/,
                                   const FlightConditions& /*conditions*/,
                                   WarningSet* /*warnings*/) override
    {
        return Coordinate{0.0};
    }

    [[nodiscard]] AerodynamicForces getAerodynamicForces(
        const FlightConfiguration& /*configuration*/, const FlightConditions& /*conditions*/,
        WarningSet* /*warnings*/) override
    {
        return AerodynamicForces{};
    }

    [[nodiscard]] Result<ForceMap> getForceAnalysis(const FlightConfiguration& /*configuration*/,
                                                    const FlightConditions& conditions,
                                                    WarningSet*             warnings) override
    {
        EXPECT_NE(warnings, nullptr) << "Java's sweep passes a WarningSet of its own";
        m_conditions.push_back(conditions);
        const std::size_t next = std::min(m_conditions.size(), m_results.size()) - 1;
        return m_results.at(next);
    }

    Coordinate getWorstCP(const FlightConfiguration& /*configuration*/,
                          FlightConditions& /*conditions*/, WarningSet* /*warnings*/) override
    {
        return Coordinate{0.0};
    }

    [[nodiscard]] std::unique_ptr<AerodynamicCalculator> newInstance() const override
    {
        return std::make_unique<RecordingCalculator>(m_results);
    }

    void checkGeometry(const FlightConfiguration& /*configuration*/,
                       const RocketComponent& /*component*/, WarningSet* /*warnings*/) override
    {
    }

    [[nodiscard]] QtRocket::ModId modId() const override { return QtRocket::ModId::zero(); }

private:
    std::vector<ForceMap>         m_results;
    std::vector<FlightConditions> m_conditions;
};

/// CAParameterSweepTest.createRocketForces().
[[nodiscard]] AerodynamicForces rocketForces(const RocketComponent& component, double cpX,
                                             double cna, double pressureCd, double baseCd,
                                             double frictionCd, double perInstanceCd)
{
    AerodynamicForces forces;
    forces.setComponent(&component);
    forces.setCP(Coordinate(cpX, 0, 0, cna));
    forces.setPressureCD(pressureCd);
    forces.setBaseCD(baseCd);
    forces.setFrictionCD(frictionCd);
    forces.setCD(perInstanceCd);
    return forces;
}

/// CAParameterSweepTest.createFinSetForces().
[[nodiscard]] AerodynamicForces finSetForces(const RocketComponent& component, double cpX,
                                             double cna, double pressureCd, double baseCd,
                                             double frictionCd, double perInstanceCd,
                                             double rollForce, double rollDamp)
{
    AerodynamicForces forces =
        rocketForces(component, cpX, cna, pressureCd, baseCd, frictionCd, perInstanceCd);
    forces.setCrollForce(rollForce);
    forces.setCrollDamp(rollDamp);
    return forces;
}

/// CAParameterSweepTest's fixture (Java's ComponentAnalysisTestBase.createRocket() and setUp()):
/// the rocket of a new document, its parameters at theta 0.15, an angle of attack of 0.2, Mach 0.3
/// and a roll rate of 0.4, and a stage and a fin set that are in no rocket.
struct SweepFixture
{
    std::unique_ptr<QtRocket::OpenRocketDocument> document =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    QtRocket::InMemoryPreferences              preferences;
    CAParameters                               parameters{document->getRocket(), 0.15, preferences};
    std::unique_ptr<QtRocket::AxialStage>      stage = std::make_unique<QtRocket::AxialStage>();
    std::unique_ptr<QtRocket::TrapezoidFinSet> finSet =
        std::make_unique<QtRocket::TrapezoidFinSet>();

    SweepFixture()
    {
        parameters.setAOA(0.2);
        parameters.setMach(0.3);
        parameters.setRollRate(0.4);
    }

    [[nodiscard]] const QtRocket::Rocket& rocket() const { return document->getRocket(); }

    /// The two force analyses of sweepCollectsDomainAndComponentDataAcrossMultipleSteps.
    [[nodiscard]] std::vector<ForceMap> twoAnalyses() const
    {
        std::vector<ForceMap> analyses(2);
        analyses[0].put(&rocket(), rocketForces(rocket(), 1.2, 4.0, 0.11, 0.02, 0.31, 0.4));
        analyses[0].put(stage.get(),
                        finSetForces(*stage, 1.0, 3.5, 0.09, 0.01, 0.20, 0.3, 0.4, -0.08));
        analyses[0].put(finSet.get(),
                        finSetForces(*finSet, 0.6, 2.5, 0.05, 0.04, 0.03, 0.07, 0.5, -0.1));
        analyses[1].put(&rocket(), rocketForces(rocket(), 1.4, 5.5, 0.12, 0.03, 0.29, 0.45));
        analyses[1].put(stage.get(),
                        finSetForces(*stage, 1.1, 4.7, 0.10, 0.02, 0.21, 0.35, 0.5, -0.1));
        analyses[1].put(finSet.get(),
                        finSetForces(*finSet, 0.7, 3.0, 0.06, 0.05, 0.02, 0.09, 0.6, -0.15));
        return analyses;
    }
};

// Port of CAParameterSweepTest.sweepCollectsDomainAndComponentDataAcrossMultipleSteps.
TEST(CAParameterSweep, SweepCollectsDomainAndComponentDataAcrossMultipleSteps)
{
    const SweepFixture     fixture;
    RecordingCalculator    calculator(fixture.twoAnalyses());
    const CAParameterSweep sweep(fixture.parameters, calculator, fixture.rocket());

    const double       initialMach = fixture.parameters.getMach();
    const CADataBranch branch =
        succeeded(sweep.sweep(domainType(CADataTypeId::MACH), 0.5, 0.6, 0.1));

    EXPECT_EQ(domainValues(branch, CADataTypeId::MACH), (std::vector<double>{0.5, 0.6}));

    const Uuid& rocket = fixture.rocket().getId();
    const Uuid& stage  = fixture.stage->getId();
    const Uuid& finSet = fixture.finSet->getId();
    EXPECT_NEAR(1.2, valueAt(branch, CADataTypeId::CP_X, rocket, 0), kEpsilon);
    EXPECT_NEAR(4.0, valueAt(branch, CADataTypeId::CNA, rocket, 0), kEpsilon);
    EXPECT_NEAR(0.4, valueAt(branch, CADataTypeId::PER_INSTANCE_CD, rocket, 0), kEpsilon);
    EXPECT_NEAR(1.4, valueAt(branch, CADataTypeId::CP_X, rocket, 1), kEpsilon);
    EXPECT_NEAR(5.5, valueAt(branch, CADataTypeId::CNA, rocket, 1), kEpsilon);
    EXPECT_NEAR(0.45, valueAt(branch, CADataTypeId::PER_INSTANCE_CD, rocket, 1), kEpsilon);

    EXPECT_NEAR(0.6, valueAt(branch, CADataTypeId::CP_X, finSet, 0), kEpsilon);
    EXPECT_NEAR(2.5, valueAt(branch, CADataTypeId::CNA, finSet, 0), kEpsilon);
    EXPECT_NEAR(0.07, valueAt(branch, CADataTypeId::PER_INSTANCE_CD, finSet, 0), kEpsilon);
    EXPECT_NEAR(0.7, valueAt(branch, CADataTypeId::CP_X, finSet, 1), kEpsilon);
    EXPECT_NEAR(3.0, valueAt(branch, CADataTypeId::CNA, finSet, 1), kEpsilon);
    EXPECT_NEAR(0.09, valueAt(branch, CADataTypeId::PER_INSTANCE_CD, finSet, 1), kEpsilon);

    EXPECT_NEAR(1.0, valueAt(branch, CADataTypeId::CP_X, stage, 0), kEpsilon);
    EXPECT_NEAR(3.5, valueAt(branch, CADataTypeId::CNA, stage, 0), kEpsilon);
    // OpenRocket bug 129: the forcing less the damping, 0.4 - (-0.08); Java expects 0.32.
    EXPECT_NEAR(0.48, valueAt(branch, CADataTypeId::TOTAL_ROLL_COEFFICIENT, stage, 0), kEpsilon);
    EXPECT_NEAR(1.1, valueAt(branch, CADataTypeId::CP_X, stage, 1), kEpsilon);
    EXPECT_NEAR(4.7, valueAt(branch, CADataTypeId::CNA, stage, 1), kEpsilon);
    // OpenRocket bug 129: 0.5 - (-0.1); Java expects 0.4.
    EXPECT_NEAR(0.6, valueAt(branch, CADataTypeId::TOTAL_ROLL_COEFFICIENT, stage, 1), kEpsilon);

    EXPECT_NEAR(0.5, valueAt(branch, CADataTypeId::ROLL_FORCING_COEFFICIENT, rocket, 0), kEpsilon);
    EXPECT_NEAR(-0.1, valueAt(branch, CADataTypeId::ROLL_DAMPING_COEFFICIENT, rocket, 0), kEpsilon);
    // OpenRocket bug 129: 0.5 - (-0.1); Java expects 0.4.
    EXPECT_NEAR(0.6, valueAt(branch, CADataTypeId::TOTAL_ROLL_COEFFICIENT, rocket, 0), kEpsilon);
    EXPECT_NEAR(0.6, valueAt(branch, CADataTypeId::ROLL_FORCING_COEFFICIENT, rocket, 1), kEpsilon);
    EXPECT_NEAR(-0.15, valueAt(branch, CADataTypeId::ROLL_DAMPING_COEFFICIENT, rocket, 1),
                kEpsilon);
    // OpenRocket bug 129: 0.6 - (-0.15); Java expects 0.45.
    EXPECT_NEAR(0.75, valueAt(branch, CADataTypeId::TOTAL_ROLL_COEFFICIENT, rocket, 1), kEpsilon);

    EXPECT_NEAR(initialMach, fixture.parameters.getMach(), kEpsilon);

    const std::vector<FlightConditions>& captured = calculator.conditions();
    ASSERT_EQ(captured.size(), 2U);
    EXPECT_NEAR(0.5, captured[0].getMach(), kEpsilon);
    EXPECT_NEAR(0.6, captured[1].getMach(), kEpsilon);
    EXPECT_NEAR(0.2, captured[0].getAOA(), kEpsilon);
    EXPECT_NEAR(0.2, captured[1].getAOA(), kEpsilon);
    EXPECT_NEAR(0.15, captured[0].getTheta(), kEpsilon);
    EXPECT_NEAR(0.15, captured[1].getTheta(), kEpsilon);
    EXPECT_NEAR(0.4, captured[0].getRollRate(), kEpsilon);
    EXPECT_NEAR(0.4, captured[1].getRollRate(), kEpsilon);

    EXPECT_EQ(branch.getLength(), 2U);
}

/// The first index whose value is not @p delta (within 1e-6) after the one before, or 0.
[[nodiscard]] std::size_t firstUnevenStep(const std::vector<double>& values, double delta)
{
    for (std::size_t i = 1; i < values.size(); i++)
    {
        if (!(std::abs(delta - (values[i] - values[i - 1])) <= 1e-6))
        {
            return i;
        }
    }
    return 0;
}

// Port of CAParameterSweepTest.sweepWithAFineStepKeepsTheDomainValuesMonotonic.
TEST(CAParameterSweep, SweepWithAFineStepKeepsTheDomainValuesMonotonic)
{
    const SweepFixture     fixture;
    RecordingCalculator    calculator({ForceMap{}});
    const CAParameterSweep sweep(fixture.parameters, calculator, fixture.rocket());

    // The smallest wind direction step the GUI allows. Its plain string form has enough decimals
    // that scaling the domain values by 10^decimals used to run past the range of a long.
    const double       delta  = std::numbers::pi / 1800;
    const CADataBranch branch = succeeded(
        sweep.sweep(domainType(CADataTypeId::WIND_DIRECTION), 6.0, 2 * std::numbers::pi, delta));

    const std::vector<double> direction = domainValues(branch, CADataTypeId::WIND_DIRECTION);
    EXPECT_EQ(branch.getLength(), direction.size());
    EXPECT_EQ(firstUnevenStep(direction, delta), 0U) << "domain values are not evenly spaced";
    EXPECT_EQ(direction.size(), 163U);
}

/// The sum of @p branch's last total CDs of the active aerodynamic components of @p rocket below
/// @p stage.
[[nodiscard]] double totalCdOfAerodynamicDescendants(const CADataBranch&         branch,
                                                     const QtRocket::Rocket&     rocket,
                                                     const QtRocket::AxialStage& stage)
{
    double total = 0;
    for (const RocketComponent* const component :
         rocket.getSelectedConfiguration().getAllActiveComponents())
    {
        if (component->isAerodynamic() && stage.isAncestor(*component))
        {
            total += branch.getLast(caType(CADataTypeId::TOTAL_CD), component->getId());
        }
    }
    return total;
}

// Port of CAParameterSweepTest.sweepStoresCalculatedStageAndRocketTotals.
TEST(CAParameterSweep, SweepStoresCalculatedStageAndRocketTotals)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    const QtRocket::Rocket&                 rocket = *alpha.rocket;
    const QtRocket::AxialStage&             stage  = *rocket.getStage(0);
    const QtRocket::InMemoryPreferences     preferences;
    CAParameters                            parameters(rocket, 0, preferences);
    parameters.setRollRate(2.0);
    QtRocket::BarrowmanCalculator calculator;
    const CAParameterSweep        sweep(parameters, calculator, rocket);

    const CADataBranch branch =
        succeeded(sweep.sweep(domainType(CADataTypeId::MACH), 0.3, 0.3, 0.1));

    EXPECT_FALSE(branch.get(caType(CADataTypeId::CNA), stage.getId()).empty());
    EXPECT_NEAR(branch.getLast(caType(CADataTypeId::CP_X), rocket.getId()),
                branch.getLast(caType(CADataTypeId::CP_X), stage.getId()), kEpsilon);
    EXPECT_NEAR(branch.getLast(caType(CADataTypeId::CNA), rocket.getId()),
                branch.getLast(caType(CADataTypeId::CNA), stage.getId()), kEpsilon);
    const double expectedStageCD = totalCdOfAerodynamicDescendants(branch, rocket, stage);
    EXPECT_GT(expectedStageCD, 0);
    EXPECT_NEAR(expectedStageCD, branch.getLast(caType(CADataTypeId::TOTAL_CD), stage.getId()),
                kEpsilon);
    EXPECT_NEAR(branch.getLast(caType(CADataTypeId::TOTAL_ROLL_COEFFICIENT), rocket.getId()),
                branch.getLast(caType(CADataTypeId::TOTAL_ROLL_COEFFICIENT), stage.getId()),
                kEpsilon);
}

/// Whether CAParameterSweep::generateSweepValues() gives the values of OpenRocket's own sweep
/// @p expected (BigDecimalProbe's SWEEP line: their scale, number and digest).
[[nodiscard]] testing::AssertionResult sweepsAsOpenRocket(const QtRocket::Test::SweepCase& expected)
{
    const auto                delta  = std::bit_cast<double>(expected.deltaBits);
    const std::vector<double> values = CAParameterSweep::generateSweepValues(
        std::bit_cast<double>(expected.minBits), std::bit_cast<double>(expected.maxBits), delta);
    const std::int32_t scale  = CAParameterSweep::determineScale(delta);
    const std::string  digest = QtRocket::Test::sweepValuesDigest(values);
    if (scale == expected.scale && values.size() == expected.count && digest == expected.digest)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << expected.name << ": scale " << scale << ", " << values.size() << " values, digest "
           << digest << "; OpenRocket: scale " << expected.scale << ", " << expected.count
           << " values, digest " << expected.digest;
}

TEST(CAParameterSweep, TheSweepValuesAreOpenRocketsOwn)
{
    // BigDecimalProbe ran OpenRocket's private generateSweepValues() and determineScale() on the
    // four default ranges, the same at their smallest steps, and others a user can set.
    for (const QtRocket::Test::SweepCase& expected : QtRocket::Test::kSweepCases)
    {
        EXPECT_TRUE(sweepsAsOpenRocket(expected));
    }
}

TEST(CAParameterSweep, ARangeItCannotSweepGivesNoValues)
{
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
    // As Java: a step that is not positive, a NaN bound, a maximum below the minimum.
    EXPECT_TRUE(CAParameterSweep::generateSweepValues(0, 1, 0).empty());
    EXPECT_TRUE(CAParameterSweep::generateSweepValues(0, 1, -0.1).empty());
    EXPECT_TRUE(CAParameterSweep::generateSweepValues(0, 1, kNaN).empty());
    EXPECT_TRUE(CAParameterSweep::generateSweepValues(kNaN, 1, 0.1).empty());
    EXPECT_TRUE(CAParameterSweep::generateSweepValues(0, kNaN, 0.1).empty());
    EXPECT_TRUE(CAParameterSweep::generateSweepValues(1, 0, 0.1).empty());
    // Where Java's BigDecimal throws (or its loop runs out of memory): no value either.
    EXPECT_TRUE(CAParameterSweep::generateSweepValues(0, 1, kInfinity).empty());
    EXPECT_TRUE(CAParameterSweep::generateSweepValues(0, kInfinity, 0.1).empty());
    EXPECT_TRUE(CAParameterSweep::generateSweepValues(-kInfinity, 0, 0.1).empty());

    EXPECT_EQ(CAParameterSweep::determineScale(0.0), 0);
    EXPECT_EQ(CAParameterSweep::determineScale(-0.025), 3);
    EXPECT_EQ(CAParameterSweep::determineScale(100), 0);
    EXPECT_THROW(static_cast<void>(CAParameterSweep::determineScale(kNaN)), QtRocket::BugError);
    EXPECT_THROW(static_cast<void>(CAParameterSweep::determineScale(kInfinity)),
                 QtRocket::BugError);

    // An empty range is a branch with the domain type and no rows: no force analysis is made.
    const SweepFixture     fixture;
    RecordingCalculator    calculator({ForceMap{}});
    const CAParameterSweep sweep(fixture.parameters, calculator, fixture.rocket());
    const CADataBranch branch = succeeded(sweep.sweep(domainType(CADataTypeId::AOA), 1, 0, 0.1));
    EXPECT_EQ(branch.getName(), "Parameter Sweep");
    EXPECT_EQ(branch.getLength(), 0U);
    EXPECT_TRUE(domainValues(branch, CADataTypeId::AOA).empty());
    EXPECT_TRUE(calculator.conditions().empty());
}

/// Counts the changes a CAParameters announces while it lives.
class ChangeCounter
{
public:
    explicit ChangeCounter(CAParameters& parameters)
      : m_count(std::make_shared<int>(0)),
        m_connection(parameters.changed().connect([count = m_count] { ++*count; }))
    {
    }

    [[nodiscard]] int count() const noexcept { return *m_count; }

private:
    std::shared_ptr<int>                 m_count;
    QtRocket::Signal<>::ScopedConnection m_connection;
};

/// What differs in @p captured from an angle of attack @p aoa, a wind direction @p theta and a
/// roll rate @p rollRate, one line each.
[[nodiscard]] std::string conditionsDifferences(const std::vector<FlightConditions>& captured,
                                                double aoa, double theta, double rollRate)
{
    std::string text;
    for (std::size_t i = 0; i < captured.size(); i++)
    {
        const FlightConditions& conditions = captured[i];
        if (!(std::abs(conditions.getAOA() - aoa) <= kEpsilon) ||
            !(std::abs(conditions.getTheta() - theta) <= kEpsilon) ||
            !(std::abs(conditions.getRollRate() - rollRate) <= kEpsilon))
        {
            text +=
                std::format("point {}: aoa {}, theta {}, roll rate {}\n", i, conditions.getAOA(),
                            conditions.getTheta(), conditions.getRollRate());
        }
    }
    return text;
}

TEST(CAParameterSweep, ASweepUsesTheLiveParametersAndLeavesThemAlone)
{
    // OpenRocket bug 128: Java's sweep clones the parameters when it is made (when the dialog
    // opens), so the angle of attack set afterwards on the General tab does not reach a sweep of
    // the Mach number (only a sweep of the angle of attack leaves its clone at the General tab's
    // value, for the sweeps after it), and the clone shares the listeners, so every value of the
    // sweep drives the design view. Here every sweep copies the parameters as they are then,
    // without their connections.
    SweepFixture           fixture;
    RecordingCalculator    calculator({ForceMap{}});
    const CAParameterSweep sweep(fixture.parameters, calculator, fixture.rocket());

    fixture.parameters.setAOA(0.25);
    fixture.parameters.setTheta(1.5);
    const ChangeCounter changes(fixture.parameters);

    const CADataBranch branch =
        succeeded(sweep.sweep(domainType(CADataTypeId::MACH), 0.5, 0.7, 0.1));
    EXPECT_EQ(branch.getLength(), 3U);
    const std::vector<FlightConditions>& captured = calculator.conditions();
    ASSERT_EQ(captured.size(), 3U);
    // Java: the angle of attack 0.2 and the wind direction 0.15 of its clone.
    EXPECT_EQ(conditionsDifferences(captured, 0.25, 1.5, 0.4), "");
    EXPECT_NEAR(0.7, captured[2].getMach(), kEpsilon);

    // Java's clone announced each Mach number of the sweep to the original's listeners, and the
    // reset to the initial value at the end.
    EXPECT_EQ(changes.count(), 0);
    EXPECT_EQ(fixture.parameters.getMach(), 0.3);
    EXPECT_EQ(fixture.parameters.getAOA(), 0.25);

    // The next sweep sees the next change.
    fixture.parameters.setRollRate(-2.0);
    static_cast<void>(succeeded(sweep.sweep(domainType(CADataTypeId::WIND_DIRECTION), 0, 0, 1)));
    ASSERT_EQ(calculator.conditions().size(), 4U);
    EXPECT_NEAR(-2.0, calculator.conditions()[3].getRollRate(), kEpsilon);
    EXPECT_NEAR(0.0, calculator.conditions()[3].getTheta(), kEpsilon);
    EXPECT_NEAR(0.3, calculator.conditions()[3].getMach(), kEpsilon);
}

TEST(CAParameterSweep, TheRocketsRollSumsLeaveTubeFinSetsOutAsOpenRocketsDo)
{
    // Kept from OpenRocket (an inconsistency reported to the user, no bug number yet;
    // CAParameterSweep.java:151-155, :178-193): the rocket's roll columns get its own forces
    // first, which merge the tube fin sets' roll damping, then the sums over the fin sets, which
    // leave a tube fin set out (it is no FinSet); the running extremes keep the first values.
    const SweepFixture         fixture;
    const QtRocket::TubeFinSet tubeFins;
    ForceMap                   analysis;
    analysis.put(&fixture.rocket(),
                 finSetForces(fixture.rocket(), 1.2, 4.0, 0.11, 0.02, 0.31, 0.4, 0.5, 0.3));
    analysis.put(fixture.finSet.get(),
                 finSetForces(*fixture.finSet, 0.6, 2.5, 0.05, 0.04, 0.03, 0.07, 0.5, 0.1));
    analysis.put(&tubeFins, finSetForces(tubeFins, 0.7, 1.0, 0.01, 0.0, 0.02, 0.03, 0.0, 0.2));
    RecordingCalculator    calculator({analysis});
    const CAParameterSweep sweep(fixture.parameters, calculator, fixture.rocket());

    const CADataBranch branch =
        succeeded(sweep.sweep(domainType(CADataTypeId::MACH), 0.5, 0.5, 0.1));
    ASSERT_EQ(branch.getLength(), 1U);

    const Uuid&       rocket  = fixture.rocket().getId();
    const CADataType& damping = caType(CADataTypeId::ROLL_DAMPING_COEFFICIENT);
    EXPECT_NEAR(0.5, valueAt(branch, CADataTypeId::ROLL_FORCING_COEFFICIENT, rocket, 0), kEpsilon);
    EXPECT_NEAR(0.1, valueAt(branch, CADataTypeId::ROLL_DAMPING_COEFFICIENT, rocket, 0), kEpsilon);
    EXPECT_NEAR(0.4, valueAt(branch, CADataTypeId::TOTAL_ROLL_COEFFICIENT, rocket, 0), kEpsilon);
    // The rocket's own damping, 0.3, and total, 0.2, written first, stay in the extremes.
    EXPECT_NEAR(0.1, branch.getMinimum(damping, rocket), kEpsilon);
    EXPECT_NEAR(0.3, branch.getMaximum(damping, rocket), kEpsilon);
    EXPECT_NEAR(0.2, branch.getMinimum(caType(CADataTypeId::TOTAL_ROLL_COEFFICIENT), rocket),
                kEpsilon);
    // The tube fin set has no roll columns of its own, as in Java.
    EXPECT_FALSE(branch.getClone(damping, tubeFins.getId()).has_value());
    EXPECT_TRUE(branch.getClone(caType(CADataTypeId::TOTAL_CD), tubeFins.getId()).has_value());
}

TEST(CAParameterSweep, TheColumnsAreKeyedByTheComponentsIds)
{
    // The force analysis holds pointers; the branch keeps the ids, and holds no pointer to a
    // component (an undo replaces every component).
    SweepFixture           fixture;
    RecordingCalculator    calculator(fixture.twoAnalyses());
    const CAParameterSweep sweep(fixture.parameters, calculator, fixture.rocket());
    const CADataBranch     branch =
        succeeded(sweep.sweep(domainType(CADataTypeId::MACH), 0.5, 0.6, 0.1));

    const Uuid finSetId = fixture.finSet->getId();
    const int  finCount = fixture.finSet->getInstanceCount();
    fixture.finSet.reset();
    EXPECT_EQ(branch.getClone(caType(CADataTypeId::CNA), finSetId),
              (std::optional<std::vector<double>>{std::vector<double>{2.5, 3.0}}));
    // The fin set's total CD is its per-instance CD times its instance count (its three fins).
    EXPECT_EQ(finCount, 3);
    EXPECT_EQ(branch.getLast(caType(CADataTypeId::TOTAL_CD), finSetId), 0.09 * finCount);
    EXPECT_EQ(branch.getLast(caType(CADataTypeId::ROLL_FORCING_COEFFICIENT), finSetId), 0.6);
    // Every value written counts for the running extremes: the rocket's roll coefficients are
    // written from its own forces (NaN here) and then as the sums.
    EXPECT_EQ(
        branch.getMinimum(caType(CADataTypeId::ROLL_DAMPING_COEFFICIENT), fixture.rocket().getId()),
        -0.15);
}

TEST(CAParameterSweep, AFailedForceAnalysisStopsTheSweep)
{
    // An active stage below two inactive ones: the force analysis is an Error, which Java's
    // sweep dies of (a NullPointerException in getForceAnalysis()).
    const QtRocket::Test::TestBoostersOnBoostersRocket nested;
    FlightConfiguration& configuration = nested.rocket->getSelectedConfiguration();
    configuration.setOnlyStage(QtRocket::Test::TestBoostersOnBoostersRocket::kInnerStageNumber);
    const QtRocket::InMemoryPreferences preferences;
    const CAParameters                  parameters(*nested.rocket, 0, preferences);
    QtRocket::BarrowmanCalculator       calculator;
    const CAParameterSweep              sweep(parameters, calculator, *nested.rocket);

    const Result<CADataBranch> failed = sweep.sweep(domainType(CADataTypeId::MACH), 0.1, 0.5, 0.1);
    ASSERT_FALSE(failed.has_value());
    EXPECT_EQ(failed.error().code, QtRocket::ErrorCode::INVALID_ARGUMENT);
    EXPECT_EQ(failed.error().message, QtRocket::BarrowmanCalculator::unsupportedStageSelectionText(
                                          "Inner Boosters", "Booster Stage", "Core Stage"));

    configuration.setAllStages();
    EXPECT_EQ(succeeded(sweep.sweep(domainType(CADataTypeId::MACH), 0.1, 0.5, 0.1)).getLength(),
              5U);
}

// ------------------------------------------------- OpenRocket's sweep of A simple model rocket

/// Whether @p actual is OpenRocket's @p expected: both NaN, or within 1e-9 of the larger, plus
/// 1e-12 for values that are zero but for rounding (O-M7-10's tolerance of the component
/// analysis).
[[nodiscard]] bool matchesSweepValue(double expected, double actual)
{
    if (std::isnan(expected) || std::isnan(actual))
    {
        return std::isnan(expected) && std::isnan(actual);
    }
    return std::abs(actual - expected) <=
           (1e-9 * std::max(std::abs(expected), std::abs(actual))) + 1e-12;
}

/// The component of a SweepRowPin.
[[nodiscard]] const RocketComponent& sweptComponent(const QtRocket::Rocket& rocket,
                                                    std::string_view        name)
{
    if (name == "rocket")
    {
        return rocket;
    }
    const QtRocket::AxialStage& stage = *rocket.getStage(0);
    if (name == "stage")
    {
        return stage;
    }
    for (const RocketComponent* const component : rocket.getAllChildren())
    {
        if (component->kind() == QtRocket::ComponentKind::TRAPEZOID_FIN_SET)
        {
            return *component;
        }
    }
    QTROCKET_UNREACHABLE();
}

/// What differs between @p branch and OpenRocket's row @p expected, one line each.
[[nodiscard]] std::string sweepRowDifferences(const CADataBranch&                branch,
                                              const QtRocket::Rocket&            rocket,
                                              const QtRocket::Test::SweepRowPin& expected)
{
    constexpr std::array kTypes = {
        CADataTypeId::CP_X,
        CADataTypeId::CNA,
        CADataTypeId::PRESSURE_CD,
        CADataTypeId::BASE_CD,
        CADataTypeId::FRICTION_CD,
        CADataTypeId::PER_INSTANCE_CD,
        CADataTypeId::TOTAL_CD,
        CADataTypeId::ROLL_FORCING_COEFFICIENT,
        CADataTypeId::ROLL_DAMPING_COEFFICIENT,
        CADataTypeId::TOTAL_ROLL_COEFFICIENT,
    };
    const auto        index = static_cast<std::size_t>(expected.index);
    const Uuid&       id    = sweptComponent(rocket, expected.component).getId();
    std::string       text;
    const std::string where =
        std::format("row {} ({}) {}", expected.index, expected.domainValue, expected.component);
    const double domain = branch.getByIndex(domainType(expected.domain), index)
                              .value_or(std::numeric_limits<double>::quiet_NaN());
    if (std::bit_cast<std::uint64_t>(domain) != std::bit_cast<std::uint64_t>(expected.domainValue))
    {
        text += std::format("{}: domain value {}, OpenRocket's {}\n", where, domain,
                            expected.domainValue);
    }
    for (std::size_t t = 0; t < kTypes.size(); t++)
    {
        double wanted = expected.values.at(t);
        if (kTypes.at(t) == CADataTypeId::TOTAL_ROLL_COEFFICIENT)
        {
            // OpenRocket bug 129: Java's total is forcing + damping; here forcing - damping.
            wanted = expected.values.at(7) - expected.values.at(8);
        }
        const double actual = valueAt(branch, kTypes.at(t), id, index);
        if (!matchesSweepValue(wanted, actual))
        {
            text += std::format("{}: {} = {}, OpenRocket's {}\n", where,
                                caType(kTypes.at(t)).getSymbol(), actual, wanted);
        }
    }
    return text;
}

/// The differences of a sweep of @p domain at the roll rate @p rollRate from OpenRocket's rows.
[[nodiscard]] std::string sweepDifferences(const QtRocket::Rocket& rocket, CADataTypeId domain,
                                           double rollRate, std::size_t points)
{
    const QtRocket::InMemoryPreferences preferences;  // the default Mach number 0.3
    CAParameters                        parameters(rocket, 0, preferences);
    parameters.setRollRate(rollRate);
    QtRocket::BarrowmanCalculator calculator;
    const CAParameterSweep        sweep(parameters, calculator, rocket);
    const CADomainDataType&       type = domainType(domain);
    const CADataBranch            branch =
        succeeded(sweep.sweep(type, type.getMin(), type.getMax(), type.getDelta()));

    std::string text;
    if (branch.getLength() != points)
    {
        text += std::format("{} points, OpenRocket's {}\n", branch.getLength(), points);
        return text;
    }
    for (const QtRocket::Test::SweepRowPin& row : QtRocket::Test::kSweepRowPins)
    {
        if (row.domain == domain && row.rollRate == rollRate)
        {
            text += sweepRowDifferences(branch, rocket, row);
        }
    }
    return text;
}

TEST(CAParameterSweep, TheSweepsOfASimpleModelRocketAreOpenRockets)
{
    // ComponentAnalysisTablesProbe's SWEEP and SROW lines: OpenRocket's own CAParameterSweep of
    // the example, its automatic dimensions settled, over the default Mach and angle of attack
    // ranges, the latter at a roll rate of 2 pi rad/s.
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample("A simple model rocket.ork");
    ASSERT_NE(example, nullptr);
    const Result<QtRocket::LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenExample(*example);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    const QtRocket::Rocket& rocket = loaded->document->getRocket();

    EXPECT_EQ(sweepDifferences(rocket, CADataTypeId::MACH, 0.0, 201), "");
    EXPECT_EQ(sweepDifferences(rocket, CADataTypeId::AOA, 2 * std::numbers::pi, 31), "");
}

/// What differs between @p branch's total roll coefficient of @p component and the Croll of the
/// force analysis @p analysis, which must have a positive damping.
[[nodiscard]] std::string totalRollDifference(const CADataBranch& branch, const ForceMap& analysis,
                                              const RocketComponent& component)
{
    const AerodynamicForces* const forces = analysis.get(&component);
    if (forces == nullptr)
    {
        return std::format("{}: no forces\n", component.getName());
    }
    const double total =
        branch.getLast(caType(CADataTypeId::TOTAL_ROLL_COEFFICIENT), component.getId());
    if (!(forces->getCrollDamp() > 0) || !(total < 0) ||
        !(std::abs(total - forces->getCroll()) <= 1e-12))
    {
        return std::format("{}: total {}, Croll {}, damping {}\n", component.getName(), total,
                           forces->getCroll(), forces->getCrollDamp());
    }
    return "";
}

TEST(CAParameterSweep, TheTotalRollCoefficientIsTheForceAnalysisCroll)
{
    // OpenRocket bug 129: Java's plots and exports show forcing + damping as the total roll
    // coefficient, its table getCroll(), the forcing less the damping. Here both are getCroll():
    // at a roll rate the fins damp, the sweep's total of the fin set, the stage and the rocket is
    // the force analysis' Croll at the same conditions (Java's sweep: +0.1275..., the table
    // -0.1275...: ComponentAnalysisTablesProbe's SROW lines at the roll rate 2 pi rad/s).
    const QtRocket::Test::TestEstesAlphaIII alpha;
    const QtRocket::Rocket&                 rocket = *alpha.rocket;
    const QtRocket::InMemoryPreferences     preferences;
    CAParameters                            parameters(rocket, 0, preferences);
    parameters.setRollRate(2 * std::numbers::pi);
    QtRocket::BarrowmanCalculator calculator;
    const CAParameterSweep        sweep(parameters, calculator, rocket);
    const CADataBranch            branch =
        succeeded(sweep.sweep(domainType(CADataTypeId::MACH), 0.5, 0.5, 0.1));

    FlightConditions conditions(rocket.getSelectedConfiguration());
    conditions.setMach(0.5);
    conditions.setRollRate(2 * std::numbers::pi);
    const Result<ForceMap> analysis =
        calculator.getForceAnalysis(rocket.getSelectedConfiguration(), conditions, nullptr);
    ASSERT_TRUE(analysis.has_value());
    EXPECT_EQ(totalRollDifference(branch, *analysis, rocket), "");
    EXPECT_EQ(totalRollDifference(branch, *analysis, *alpha.stage), "");
    EXPECT_EQ(totalRollDifference(branch, *analysis, *alpha.fins), "");
}

}  // namespace
