#include "QtRocket/componentanalysis/CAParameters.h"

#include <memory>
#include <numbers>
#include <optional>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Signal.h"

namespace
{

using QtRocket::BugError;
using QtRocket::CAParameters;

constexpr double kEpsilon = 1e-9;

/// ComponentAnalysisTestBase.createRocket(): the rocket of a new document, with test preferences.
struct NewRocket
{
    std::unique_ptr<QtRocket::OpenRocketDocument> document =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    QtRocket::InMemoryPreferences preferences;

    [[nodiscard]] const QtRocket::Rocket& rocket() const { return document->getRocket(); }
};

// Port of CAParametersTest.constructorInitializesValuesAndConfiguration.
TEST(CAParameters, ConstructorInitializesValuesAndConfiguration)
{
    const NewRocket    design;
    const double       initialTheta = 30 * std::numbers::pi / 180;  // Math.toRadians(30)
    const CAParameters parameters(design.rocket(), initialTheta, design.preferences);

    EXPECT_NEAR(initialTheta, parameters.getTheta(), kEpsilon);
    EXPECT_NEAR(initialTheta, parameters.getInitialTheta(), kEpsilon);
    EXPECT_NEAR(0.0, parameters.getAOA(), kEpsilon);
    EXPECT_NEAR(0.0, parameters.getRollRate(), kEpsilon);

    const QtRocket::FlightConfiguration& configuration = design.rocket().getSelectedConfiguration();
    EXPECT_EQ(&configuration, &parameters.getSelectedConfiguration());
    EXPECT_TRUE(parameters.isMutable());
}

TEST(CAParameters, TheMachNumberIsThePreferencesDefault)
{
    // Java's test does not pin it: OpenRocket's test preferences give 0 for every double, so
    // its ComponentAnalysisTypesProbe printed mach=0.0; the application's default is 0.3.
    NewRocket design;
    EXPECT_EQ(CAParameters(design.rocket(), 0.0, design.preferences).getMach(), 0.3);
    design.preferences.setDefaultMach(0.75);
    EXPECT_EQ(CAParameters(design.rocket(), 0.0, design.preferences).getMach(), 0.75);
    EXPECT_EQ(CAParameters(design.rocket(), 0.0, design.preferences).getThetaUnit(), nullptr);
}

/// The last value each signal of a CAParameters gave, and how often changed() was emitted.
struct RecordedParameters
{
    std::optional<double> thetaRef;
    std::optional<double> aoaRef;
    std::optional<double> machRef;
    std::optional<double> rollRateRef;
    int                   changes{0};
};

/// Records what the signals of @p parameters give while it lives (Java's test listener).
class ParameterRecorder
{
public:
    explicit ParameterRecorder(CAParameters& parameters)
      : m_recorded(std::make_shared<RecordedParameters>()),
        m_theta(parameters.thetaChanged().connect(
            [recorded = m_recorded](double theta) { recorded->thetaRef = theta; })),
        m_aoa(parameters.aoaChanged().connect(
            [recorded = m_recorded](double aoa) { recorded->aoaRef = aoa; })),
        m_mach(parameters.machChanged().connect(
            [recorded = m_recorded](double mach) { recorded->machRef = mach; })),
        m_rollRate(parameters.rollRateChanged().connect(
            [recorded = m_recorded](double rollRate) { recorded->rollRateRef = rollRate; })),
        m_changed(parameters.changed().connect([recorded = m_recorded] { ++recorded->changes; }))
    {
    }

    [[nodiscard]] const RecordedParameters& recorded() const noexcept { return *m_recorded; }

private:
    std::shared_ptr<RecordedParameters>        m_recorded;
    QtRocket::Signal<double>::ScopedConnection m_theta;
    QtRocket::Signal<double>::ScopedConnection m_aoa;
    QtRocket::Signal<double>::ScopedConnection m_mach;
    QtRocket::Signal<double>::ScopedConnection m_rollRate;
    QtRocket::Signal<>::ScopedConnection       m_changed;
};

// Port of CAParametersTest.listenersReceiveUpdatesForAllParameters (signals for the listener
// interface; changed() is QtRocket's).
TEST(CAParameters, ListenersReceiveUpdatesForAllParameters)
{
    const NewRocket         design;
    CAParameters            parameters(design.rocket(), 0.0, design.preferences);
    const ParameterRecorder listener(parameters);

    parameters.setTheta(0.2);
    parameters.setAOA(0.3);
    parameters.setMach(0.8);
    parameters.setRollRate(1.5);

    EXPECT_NEAR(0.2, listener.recorded().thetaRef.value_or(0.0), kEpsilon);
    EXPECT_NEAR(0.3, listener.recorded().aoaRef.value_or(0.0), kEpsilon);
    EXPECT_NEAR(0.8, listener.recorded().machRef.value_or(0.0), kEpsilon);
    EXPECT_NEAR(1.5, listener.recorded().rollRateRef.value_or(0.0), kEpsilon);
    EXPECT_EQ(listener.recorded().changes, 4);
}

TEST(CAParameters, EverySetterAnnouncesEvenAnUnchangedValue)
{
    // As Java's setters, which call the listeners on every call.
    const NewRocket         design;
    CAParameters            parameters(design.rocket(), 0.0, design.preferences);
    const ParameterRecorder listener(parameters);

    parameters.setAOA(0.0);
    parameters.setAOA(0.0);
    EXPECT_EQ(listener.recorded().aoaRef, 0.0);
    EXPECT_EQ(listener.recorded().changes, 2);
    EXPECT_FALSE(listener.recorded().thetaRef.has_value());

    // The units are no change.
    parameters.setThetaUnit(&QtRocket::unitGroup(QtRocket::UnitGroupId::ANGLE).getDefaultUnit());
    EXPECT_EQ(listener.recorded().changes, 2);
}

// Port of CAParametersTest.immutePreventsFurtherUpdates (BugError for IllegalStateException).
TEST(CAParameters, ImmutePreventsFurtherUpdates)
{
    const NewRocket design;
    CAParameters    parameters(design.rocket(), 0.0, design.preferences);
    parameters.immute();

    EXPECT_FALSE(parameters.isMutable());
    EXPECT_THROW(parameters.setTheta(0.1), BugError);
    EXPECT_THROW(parameters.setAOA(0.2), BugError);
    EXPECT_THROW(parameters.setMach(0.3), BugError);
    EXPECT_THROW(parameters.setRollRate(0.4), BugError);
}

// Port of CAParametersTest.cloneProducesIndependentStateForValues (a copy for Java's clone()).
TEST(CAParameters, CloneProducesIndependentStateForValues)
{
    const NewRocket design;
    CAParameters    parameters(design.rocket(), 0.25, design.preferences);
    parameters.setAOA(0.35);
    parameters.setMach(0.65);
    parameters.setRollRate(0.12);
    parameters.setTheta(0.25);

    CAParameters clone(parameters);
    clone.setTheta(0.4);
    clone.setAOA(0.45);
    clone.setMach(0.9);
    clone.setRollRate(0.22);

    EXPECT_NEAR(0.25, parameters.getTheta(), kEpsilon);
    EXPECT_NEAR(0.35, parameters.getAOA(), kEpsilon);
    EXPECT_NEAR(0.65, parameters.getMach(), kEpsilon);
    EXPECT_NEAR(0.12, parameters.getRollRate(), kEpsilon);

    EXPECT_NEAR(0.4, clone.getTheta(), kEpsilon);
    EXPECT_NEAR(0.45, clone.getAOA(), kEpsilon);
    EXPECT_NEAR(0.9, clone.getMach(), kEpsilon);
    EXPECT_NEAR(0.22, clone.getRollRate(), kEpsilon);
}

// OpenRocket bug 128 (the parameters' part): Java's clone() shares the listener list, so a
// setter of the clone calls the original's listeners (ComponentAnalysisTypesProbe: "original's
// listener called 2 times by two setters of the clone") and, as the sweep sets its clone at
// every point, the design view follows every sweep. A copy here has no connections.
TEST(CAParameters, ACopyHasNoConnections)
{
    const NewRocket         design;
    CAParameters            parameters(design.rocket(), 0.25, design.preferences);
    const ParameterRecorder listener(parameters);

    CAParameters copy(parameters);
    copy.setMach(0.8);
    copy.setAOA(0.1);

    EXPECT_FALSE(listener.recorded().machRef.has_value());
    EXPECT_FALSE(listener.recorded().aoaRef.has_value());
    EXPECT_EQ(listener.recorded().changes, 0);
    EXPECT_TRUE(copy.machChanged().empty());
    EXPECT_TRUE(copy.changed().empty());
    EXPECT_FALSE(parameters.machChanged().empty());
    EXPECT_EQ(parameters.getMach(), 0.3);
}

TEST(CAParameters, ACopyKeepsTheUnitsTheRocketAndTheMutability)
{
    const NewRocket            design;
    CAParameters               parameters(design.rocket(), 0.25, design.preferences);
    const QtRocket::UnitGroup& angles = QtRocket::unitGroup(QtRocket::UnitGroupId::ANGLE);
    const QtRocket::UnitGroup& rolls  = QtRocket::unitGroup(QtRocket::UnitGroupId::ROLL);
    parameters.setThetaUnit(&angles.getDefaultUnit());
    parameters.setAOAUnit(&angles.getDefaultUnit());
    parameters.setMachUnit(
        &QtRocket::unitGroup(QtRocket::UnitGroupId::COEFFICIENT).getDefaultUnit());
    parameters.setRollRateUnit(&rolls.getDefaultUnit());

    const CAParameters copy(parameters);
    EXPECT_EQ(copy.getThetaUnit(), &angles.getDefaultUnit());
    EXPECT_EQ(copy.getAOAUnit(), &angles.getDefaultUnit());
    EXPECT_EQ(copy.getMachUnit(), parameters.getMachUnit());
    EXPECT_EQ(copy.getRollRateUnit(), &rolls.getDefaultUnit());
    EXPECT_EQ(copy.getInitialTheta(), 0.25);
    EXPECT_EQ(&copy.getSelectedConfiguration(), &parameters.getSelectedConfiguration());

    // Java's clone shares the Mutable, so immuting the clone made the original immutable
    // (ComponentAnalysisTypesProbe: "original.isMutable()=false"); a copy has its own.
    CAParameters other(parameters);
    other.immute();
    EXPECT_TRUE(parameters.isMutable());
    parameters.immute();
    const CAParameters ofImmutable(parameters);
    EXPECT_FALSE(ofImmutable.isMutable());
}

}  // namespace
