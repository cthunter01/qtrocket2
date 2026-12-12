#include "QtRocket/optimization/SimulationModifierDefinitions.h"

#include <cmath>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"

namespace
{

using QtRocket::ComponentKind;
using QtRocket::ComponentModifierDefinition;
using QtRocket::RocketComponent;
using QtRocket::UnitGroupId;
namespace Definitions = QtRocket::SimulationModifierDefinitions;

/// What a row of the table is: its key, unit group and multiplier, and whether it has an automatic
/// gate.
struct RowPin
{
    std::string_view key;
    UnitGroupId      unitGroup;
    double           multiplier;
    bool             gated;
};

/// The keys, unit groups, multipliers and gates of @p kind's rows, against @p expected.
testing::AssertionResult rowsAre(ComponentKind kind, const std::vector<RowPin>& expected)
{
    const std::span<const ComponentModifierDefinition> rows = Definitions::forKind(kind);
    if (rows.size() != expected.size())
    {
        return testing::AssertionFailure() << rows.size() << " rows, not " << expected.size();
    }
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const ComponentModifierDefinition& row = rows[i];
        const RowPin&                      pin = expected[i];
        if (row.texts.nameKey != pin.key ||
            row.texts.descriptionKey != std::string(pin.key) + ".desc" ||
            row.unitGroup != pin.unitGroup || row.multiplier != pin.multiplier ||
            (row.automatic != nullptr) != pin.gated || row.componentKind != kind ||
            row.getter == nullptr || row.setter == nullptr || row.texts.name.empty() ||
            row.texts.description.empty())
        {
            return testing::AssertionFailure()
                   << "row " << i << " (" << row.texts.nameKey << ") is not " << pin.key;
        }
    }
    return testing::AssertionSuccess();
}

/// Whether every row of @p component's kind reads back what it writes (within a relative 1e-12:
/// the streamer's aspect ratio is a quotient) for a value @p factor times the current one.
testing::AssertionResult rowsReadWhatTheyWrite(RocketComponent& component, double factor)
{
    for (const ComponentModifierDefinition& row : Definitions::forKind(component.kind()))
    {
        const double value = row.getter(component) * factor;
        row.setter(component, value);
        const double read = row.getter(component);
        if (std::abs(read - value) > 1e-12 * std::abs(value))
        {
            return testing::AssertionFailure()
                   << row.texts.nameKey << " wrote " << value << " and read " << read;
        }
    }
    return testing::AssertionSuccess();
}

// DefaultSimulationModifierService.java:59-61.
TEST(SimulationModifierDefinitions, NoseConeHasLengthDiameterAndThickness)
{
    EXPECT_TRUE(
        rowsAre(ComponentKind::NOSE_CONE,
                {{"optimization.modifier.nosecone.length", UnitGroupId::LENGTH, 1.0, false},
                 {"optimization.modifier.nosecone.diameter", UnitGroupId::LENGTH, 2.0, true},
                 {"optimization.modifier.nosecone.thickness", UnitGroupId::LENGTH, 1.0, true}}));
}

// DefaultSimulationModifierService.java:63-66.
TEST(SimulationModifierDefinitions, TransitionHasLengthBothDiametersAndThickness)
{
    EXPECT_TRUE(
        rowsAre(ComponentKind::TRANSITION,
                {{"optimization.modifier.transition.length", UnitGroupId::LENGTH, 1.0, false},
                 {"optimization.modifier.transition.forediameter", UnitGroupId::LENGTH, 2.0, true},
                 {"optimization.modifier.transition.aftdiameter", UnitGroupId::LENGTH, 2.0, true},
                 {"optimization.modifier.transition.thickness", UnitGroupId::LENGTH, 1.0, true}}));
}

// DefaultSimulationModifierService.java:68-70.
TEST(SimulationModifierDefinitions, BodyTubeHasLengthOuterDiameterAndThickness)
{
    EXPECT_TRUE(
        rowsAre(ComponentKind::BODY_TUBE,
                {{"optimization.modifier.bodytube.length", UnitGroupId::LENGTH, 1.0, false},
                 {"optimization.modifier.bodytube.outerDiameter", UnitGroupId::LENGTH, 2.0, true},
                 {"optimization.modifier.bodytube.thickness", UnitGroupId::LENGTH, 1.0, true}}));
}

// DefaultSimulationModifierService.java:72-82: the cant angle's key is shared by the three fin set
// classes.
TEST(SimulationModifierDefinitions, FinSetsHaveTheirDimensionsAndTheCantAngle)
{
    EXPECT_TRUE(rowsAre(
        ComponentKind::TRAPEZOID_FIN_SET,
        {{"optimization.modifier.trapezoidfinset.rootChord", UnitGroupId::LENGTH, 1.0, false},
         {"optimization.modifier.trapezoidfinset.tipChord", UnitGroupId::LENGTH, 1.0, false},
         {"optimization.modifier.trapezoidfinset.sweep", UnitGroupId::LENGTH, 1.0, false},
         {"optimization.modifier.trapezoidfinset.height", UnitGroupId::LENGTH, 1.0, false},
         {"optimization.modifier.finset.cant", UnitGroupId::ANGLE, 1.0, false}}));
    EXPECT_TRUE(
        rowsAre(ComponentKind::ELLIPTICAL_FIN_SET,
                {{"optimization.modifier.ellipticalfinset.length", UnitGroupId::LENGTH, 1.0, false},
                 {"optimization.modifier.ellipticalfinset.height", UnitGroupId::LENGTH, 1.0, false},
                 {"optimization.modifier.finset.cant", UnitGroupId::ANGLE, 1.0, false}}));
    EXPECT_TRUE(rowsAre(ComponentKind::FREEFORM_FIN_SET,
                        {{"optimization.modifier.finset.cant", UnitGroupId::ANGLE, 1.0, false}}));
}

// DefaultSimulationModifierService.java:84-97.
TEST(SimulationModifierDefinitions, LugMassParachuteAndStreamerRows)
{
    EXPECT_TRUE(
        rowsAre(ComponentKind::LAUNCH_LUG,
                {{"optimization.modifier.launchlug.length", UnitGroupId::LENGTH, 1.0, false},
                 {"optimization.modifier.launchlug.outerDiameter", UnitGroupId::LENGTH, 2.0, false},
                 {"optimization.modifier.launchlug.thickness", UnitGroupId::LENGTH, 1.0, false}}));
    EXPECT_TRUE(rowsAre(ComponentKind::MASS_COMPONENT, {{"optimization.modifier.masscomponent.mass",
                                                         UnitGroupId::MASS, 1.0, false}}));
    EXPECT_TRUE(
        rowsAre(ComponentKind::PARACHUTE,
                {{"optimization.modifier.parachute.diameter", UnitGroupId::LENGTH, 1.0, false},
                 {"optimization.modifier.parachute.coefficient", UnitGroupId::NONE, 1.0, false}}));
    EXPECT_TRUE(
        rowsAre(ComponentKind::STREAMER,
                {{"optimization.modifier.streamer.length", UnitGroupId::LENGTH, 1.0, false},
                 {"optimization.modifier.streamer.width", UnitGroupId::LENGTH, 1.0, false},
                 {"optimization.modifier.streamer.aspectRatio", UnitGroupId::NONE, 1.0, false},
                 {"optimization.modifier.streamer.coefficient", UnitGroupId::NONE, 1.0, true}}));
}

// Java's definitions.get(c.getClass()) is null for the other classes.
TEST(SimulationModifierDefinitions, TheOtherKindsHaveNoRows)
{
    for (const ComponentKind kind :
         {ComponentKind::ROCKET, ComponentKind::AXIAL_STAGE, ComponentKind::PARALLEL_STAGE,
          ComponentKind::POD_SET, ComponentKind::TUBE_FIN_SET, ComponentKind::RAIL_BUTTON,
          ComponentKind::INNER_TUBE, ComponentKind::TUBE_COUPLER, ComponentKind::ENGINE_BLOCK,
          ComponentKind::CENTERING_RING, ComponentKind::BULKHEAD, ComponentKind::SHOCK_CORD})
    {
        EXPECT_TRUE(Definitions::forKind(kind).empty()) << QtRocket::className(kind);
    }
}

// The English texts are those of messages.properties (two of them, with their double spaces).
TEST(SimulationModifierDefinitions, TextsAreOpenRocketsEnglish)
{
    const ComponentModifierDefinition& cd = Definitions::forKind(ComponentKind::PARACHUTE)[1];
    EXPECT_EQ(cd.texts.name, "Drag coefficient");
    EXPECT_EQ(cd.texts.description,
              "Optimize the drag coefficient of the parachute.  Typical parachutes have a drag "
              "coefficient of about 0.8.");
    const ComponentModifierDefinition& ratio = Definitions::forKind(ComponentKind::STREAMER)[2];
    EXPECT_EQ(ratio.texts.name, "Aspect ratio");
    EXPECT_EQ(ratio.texts.description,
              "Optimize the aspect ratio of the streamer (length/width).  You should NOT select "
              "streamer length or width at the same time with the aspect ratio.");
    const ComponentModifierDefinition& root =
        Definitions::forKind(ComponentKind::ELLIPTICAL_FIN_SET)[0];
    EXPECT_EQ(root.texts.name, "Root chord");
    EXPECT_EQ(root.texts.description, "Optimize the root chord length of the fin set.");
}

TEST(SimulationModifierDefinitions, RowsReadWhatTheyWrite)
{
    QtRocket::NoseCone         nose;
    QtRocket::Transition       transition;
    QtRocket::BodyTube         tube;
    QtRocket::TrapezoidFinSet  trapezoid;
    QtRocket::EllipticalFinSet elliptical;
    QtRocket::FreeformFinSet   freeform;
    QtRocket::LaunchLug        lug;
    QtRocket::MassComponent    mass;
    QtRocket::Parachute        parachute;
    QtRocket::Streamer         streamer;
    EXPECT_TRUE(rowsReadWhatTheyWrite(nose, 0.75));
    EXPECT_TRUE(rowsReadWhatTheyWrite(transition, 0.75));
    EXPECT_TRUE(rowsReadWhatTheyWrite(tube, 0.75));
    EXPECT_TRUE(rowsReadWhatTheyWrite(trapezoid, 0.75));
    EXPECT_TRUE(rowsReadWhatTheyWrite(elliptical, 0.75));
    freeform.setCantAngle(0.05);
    EXPECT_TRUE(rowsReadWhatTheyWrite(freeform, 0.5));
    EXPECT_TRUE(rowsReadWhatTheyWrite(lug, 0.75));
    EXPECT_TRUE(rowsReadWhatTheyWrite(mass, 0.75));
    EXPECT_TRUE(rowsReadWhatTheyWrite(parachute, 0.75));
    EXPECT_TRUE(rowsReadWhatTheyWrite(streamer, 0.75));
}

// The gates are Java's autoMethod: isBaseRadiusAutomatic(), isFilled(), isForeRadiusAutomatic(),
// isAftRadiusAutomatic(), isOuterRadiusAutomatic(), isCDAutomatic().
TEST(SimulationModifierDefinitions, GatesAreTheAutomaticFlags)
{
    QtRocket::Transition transition;
    transition.setForeRadiusAutomatic(false);
    transition.setAftRadiusAutomatic(true);
    transition.setFilled(true);
    const std::span<const ComponentModifierDefinition> rows =
        Definitions::forKind(ComponentKind::TRANSITION);
    EXPECT_FALSE(rows[1].automatic(transition));
    EXPECT_TRUE(rows[2].automatic(transition));
    EXPECT_TRUE(rows[3].automatic(transition));
    QtRocket::Streamer                 streamer;
    const ComponentModifierDefinition& cd = Definitions::forKind(ComponentKind::STREAMER)[3];
    EXPECT_TRUE(cd.automatic(streamer));
    streamer.setCDAutomatic(false);
    EXPECT_FALSE(cd.automatic(streamer));
}

// DefaultSimulationModifierService.java:155-173, 181-187, 206-244: the conditional modifiers'
// keys, of the component's own kind.
TEST(SimulationModifierDefinitions, ConditionalDefinitionsTakeTheComponentsKind)
{
    const ComponentModifierDefinition mass = Definitions::overrideMass(ComponentKind::AXIAL_STAGE);
    EXPECT_EQ(mass.texts.nameKey, "optimization.modifier.rocketcomponent.overrideMass");
    EXPECT_EQ(mass.texts.name, "Override mass");
    EXPECT_EQ(mass.unitGroup, UnitGroupId::MASS);
    EXPECT_EQ(mass.componentKind, ComponentKind::AXIAL_STAGE);
    const ComponentModifierDefinition cg = Definitions::overrideCg(ComponentKind::BULKHEAD);
    EXPECT_EQ(cg.texts.nameKey, "optimization.modifier.rocketcomponent.overrideCG");
    EXPECT_EQ(cg.texts.name, "Override CG");
    EXPECT_EQ(cg.unitGroup, UnitGroupId::LENGTH);
    EXPECT_EQ(cg.componentKind, ComponentKind::BULKHEAD);
    const ComponentModifierDefinition overhang =
        Definitions::motorOverhang(ComponentKind::INNER_TUBE);
    EXPECT_EQ(overhang.texts.nameKey, "optimization.modifier.motormount.overhang");
    EXPECT_EQ(overhang.componentKind, ComponentKind::INNER_TUBE);
    EXPECT_EQ(Definitions::internalComponentPosition(ComponentKind::PARACHUTE).texts.nameKey,
              "optimization.modifier.internalcomponent.position");
    EXPECT_EQ(Definitions::finSetPosition(ComponentKind::FREEFORM_FIN_SET).texts.description,
              "Optimize the fin set position along the rocket body.");
    EXPECT_EQ(Definitions::launchLugPosition(ComponentKind::LAUNCH_LUG).texts.nameKey,
              "optimization.modifier.launchlug.position");
}

TEST(SimulationModifierDefinitions, ConditionalDefinitionsReadWhatTheyWrite)
{
    QtRocket::InnerTube inner;
    inner.setMotorMount(true);
    // Java's getOverrideMass() and getOverrideCGX() give the computed values unless overridden.
    inner.setMassOverridden(true);
    inner.setCGOverridden(true);
    const ComponentModifierDefinition overhang =
        Definitions::motorOverhang(ComponentKind::INNER_TUBE);
    overhang.setter(inner, 0.004);
    EXPECT_EQ(overhang.getter(inner), 0.004);
    const ComponentModifierDefinition mass = Definitions::overrideMass(ComponentKind::INNER_TUBE);
    mass.setter(inner, 0.03);
    EXPECT_EQ(mass.getter(inner), 0.03);
    const ComponentModifierDefinition cg = Definitions::overrideCg(ComponentKind::INNER_TUBE);
    cg.setter(inner, 0.02);
    EXPECT_EQ(cg.getter(inner), 0.02);
    const ComponentModifierDefinition position =
        Definitions::internalComponentPosition(ComponentKind::INNER_TUBE);
    position.setter(inner, 0.01);
    EXPECT_EQ(position.getter(inner), 0.01);
    EXPECT_EQ(inner.getAxialOffset(), 0.01);
    QtRocket::NoseCone                nose;
    const ComponentModifierDefinition shape = Definitions::shapeParameter(ComponentKind::NOSE_CONE);
    nose.setShapeType(QtRocket::TransitionShape::POWER);
    shape.setter(nose, 0.25);
    EXPECT_EQ(shape.getter(nose), 0.25);
    EXPECT_EQ(nose.getShapeParameter(), 0.25);
}

// Java: "optimization.modifier." + c.getClass().getSimpleName().toLowerCase(Locale.ENGLISH) +
// ".shapeparameter".
TEST(SimulationModifierDefinitions, ShapeParameterKeyFollowsTheClass)
{
    const ComponentModifierDefinition nose = Definitions::shapeParameter(ComponentKind::NOSE_CONE);
    EXPECT_EQ(nose.texts.nameKey, "optimization.modifier.nosecone.shapeparameter");
    EXPECT_EQ(nose.texts.descriptionKey, "optimization.modifier.nosecone.shapeparameter.desc");
    EXPECT_EQ(nose.texts.description, "Optimize the nose cone shape parameter.");
    EXPECT_EQ(nose.unitGroup, UnitGroupId::NONE);
    const ComponentModifierDefinition transition =
        Definitions::shapeParameter(ComponentKind::TRANSITION);
    EXPECT_EQ(transition.texts.nameKey, "optimization.modifier.transition.shapeparameter");
    EXPECT_EQ(transition.texts.description, "Optimize the transition shape parameter.");
    EXPECT_THROW(static_cast<void>(Definitions::shapeParameter(ComponentKind::BODY_TUBE)),
                 QtRocket::BugError);
}

}  // namespace
