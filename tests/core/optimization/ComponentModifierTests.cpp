#include "QtRocket/optimization/ComponentModifier.h"

#include <memory>
#include <tuple>

#include <gtest/gtest.h>

#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "optimization/RocketOptimizationTestSupport.h"
#include "rocket/TestRockets.h"

namespace
{

using QtRocket::ComponentKind;
using QtRocket::ComponentModifier;
using QtRocket::ComponentModifierDefinition;
using QtRocket::ErrorCode;
using QtRocket::Result;
using QtRocket::Simulation;
using QtRocket::UnitGroupId;
using QtRocket::Test::bodyTubeOuterDiameterDefinition;
using QtRocket::Test::noseConeLengthDefinition;
using QtRocket::Test::TestEstesAlphaIII;

/// The Estes Alpha III with a simulation of it.
class ComponentModifierTest : public testing::Test
{
protected:
    TestEstesAlphaIII m_estes;
    Simulation        m_simulation{*m_estes.rocket};
};

TEST_F(ComponentModifierTest, IsTheDefinitionForTheComponent)
{
    const ComponentModifier modifier(noseConeLengthDefinition(), m_estes.nose->getId());
    EXPECT_EQ(modifier.getName(), "Length");
    EXPECT_EQ(modifier.getNameKey(), "optimization.modifier.nosecone.length");
    EXPECT_EQ(modifier.getDescription(), "Optimize the nose cone length.");
    EXPECT_EQ(modifier.getDescriptionKey(), "optimization.modifier.nosecone.length.desc");
    EXPECT_EQ(modifier.getUnitGroup(), UnitGroupId::LENGTH);
    EXPECT_EQ(modifier.getMultiplier(), 1.0);
    EXPECT_EQ(modifier.getRelatedComponent().id, m_estes.nose->getId());
    EXPECT_EQ(modifier.getRelatedComponent().kind, ComponentKind::NOSE_CONE);
    EXPECT_EQ(modifier.getComponentId(), m_estes.nose->getId());
    EXPECT_EQ(modifier.getDefinition().texts.nameKey, "optimization.modifier.nosecone.length");
}

// GenericModifier.java:286-305: the getter times the multiplier; the setter gets the SI value the
// scaled value stands for, divided by the multiplier (a radius optimized as a diameter).
TEST_F(ComponentModifierTest, ReadsAndWritesTheComponentTimesItsMultiplier)
{
    ComponentModifier modifier(bodyTubeOuterDiameterDefinition(), m_estes.body->getId());
    EXPECT_EQ(modifier.getCurrentSIValue(m_simulation).value_or(0.0), 0.024);
    modifier.setMinValue(0.02);
    modifier.setMaxValue(0.04);
    ASSERT_TRUE(modifier.modify(m_simulation, 0.5).has_value());
    EXPECT_EQ(m_estes.body->getOuterRadius(), 0.015);
    EXPECT_EQ(modifier.getCurrentSIValue(m_simulation).value_or(0.0), 0.03);
    EXPECT_NEAR(modifier.getCurrentScaledValue(m_simulation).value_or(0.0), 0.5, 1e-12);
}

// GenericComponentModifier.java:56: the component is the one with the id in the rocket of the
// simulation it is given, not the one the modifier was made for.
TEST_F(ComponentModifierTest, ModifiesTheComponentOfTheSimulationsRocket)
{
    const ComponentModifier           modifier(noseConeLengthDefinition(), m_estes.nose->getId());
    const std::unique_ptr<Simulation> copy = m_simulation.duplicateForIndependentSimulation();
    ASSERT_TRUE(modifier.modify(*copy, 1.0).has_value());
    EXPECT_EQ(modifier.getCurrentSIValue(*copy).value_or(0.0), 1.0);
    EXPECT_EQ(m_estes.nose->getLength(), 0.07);
    EXPECT_EQ(modifier.getCurrentSIValue(m_simulation).value_or(0.0), 0.07);
}

// GenericComponentModifier.java:56-58: OptimizationException "Could not find component of type
// <class> with correct ID".
TEST_F(ComponentModifierTest, FailsForAComponentNotInTheRocket)
{
    const ComponentModifier modifier(noseConeLengthDefinition(), QtRocket::Uuid::random());
    const Result<double>    read = modifier.getCurrentSIValue(m_simulation);
    ASSERT_FALSE(read.has_value());
    EXPECT_EQ(read.error().code, ErrorCode::NOT_FOUND);
    EXPECT_EQ(read.error().message, "Could not find component of type NoseCone with correct ID");
    const Result<void> modified = modifier.modify(m_simulation, 0.5);
    ASSERT_FALSE(modified.has_value());
    EXPECT_EQ(modified.error().message, read.error().message);
    EXPECT_FALSE(modifier.getCurrentScaledValue(m_simulation).has_value());
}

// Java's reflection refuses a component of another class: a BugError here.
TEST_F(ComponentModifierTest, RefusesAComponentOfAnotherKind)
{
    const ComponentModifier modifier(noseConeLengthDefinition(), m_estes.body->getId());
    EXPECT_THROW(std::ignore = modifier.getCurrentSIValue(m_simulation), QtRocket::BugError);
    EXPECT_THROW(std::ignore = modifier.modify(m_simulation, 0.5), QtRocket::BugError);
}

TEST(ComponentModifier, RefusesADefinitionWithoutGetterOrSetter)
{
    ComponentModifierDefinition noGetter = noseConeLengthDefinition();
    noGetter.getter                      = nullptr;
    EXPECT_THROW(ComponentModifier(noGetter, QtRocket::Uuid::random()), QtRocket::BugError);
    ComponentModifierDefinition noSetter = noseConeLengthDefinition();
    noSetter.setter                      = nullptr;
    EXPECT_THROW(ComponentModifier(noSetter, QtRocket::Uuid::random()), QtRocket::BugError);
}

// The gate is the service's (DefaultSimulationModifierService.java:138-143); the modifier itself
// reads and writes a value whose gate says it is automatic.
TEST_F(ComponentModifierTest, KeepsTheDefinitionsGate)
{
    const ComponentModifierDefinition definition = bodyTubeOuterDiameterDefinition();
    ASSERT_NE(definition.automatic, nullptr);
    EXPECT_FALSE(definition.automatic(*m_estes.body));
    m_estes.body->setOuterRadiusAutomatic(true);
    EXPECT_TRUE(definition.automatic(*m_estes.body));
    const ComponentModifier modifier(definition, m_estes.body->getId());
    EXPECT_TRUE(modifier.getCurrentSIValue(m_simulation).has_value());
}

// Equality: the same definition for the same component id (a modifier of the design equals its
// counterpart of a copy of the design, as the dialog's Reset maps them).
TEST_F(ComponentModifierTest, EqualsTheModifierOfTheSameComponentAndDefinition)
{
    const ComponentModifier modifier(noseConeLengthDefinition(), m_estes.nose->getId());
    EXPECT_TRUE(
        modifier.equals(ComponentModifier(noseConeLengthDefinition(), m_estes.nose->getId())));
    EXPECT_FALSE(
        modifier.equals(ComponentModifier(noseConeLengthDefinition(), m_estes.body->getId())));
    EXPECT_FALSE(modifier.equals(
        ComponentModifier(bodyTubeOuterDiameterDefinition(), m_estes.nose->getId())));
}

}  // namespace
