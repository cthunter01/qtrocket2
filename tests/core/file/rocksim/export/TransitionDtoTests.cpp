#include "QtRocket/file/rocksim/export/TransitionDto.h"

// The transition of the RockSim export, rule by rule (OpenRocket's TransitionDTO.java:50-59 and
// AbstractTransitionDTO.java:78-123, the fields a transition shares with a nose cone).
// OpenRocket's JUnit tests pin none of this: the expectations are the Java source's.

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::RockSimExportContext;
using QtRocket::Transition;
using QtRocket::TransitionDto;
using QtRocket::TransitionShape;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktTextOf;

/// The text of the transition element of @p transition, made with a context of its own.
[[nodiscard]] std::string transitionTextOf(Transition& transition)
{
    RockSimExportContext context;
    return rktTextOf(TransitionDto(transition, context));
}

/// A conical transition 50 mm long from a radius of 12.5 mm to one of 20 mm, 1.5 mm thick, with
/// a fore shoulder of 15 mm by 11 mm and an aft one of 25 mm by 18 mm.
void shape(Transition& transition)
{
    transition.setShapeType(TransitionShape::CONICAL);
    transition.setForeRadiusAutomatic(false);
    transition.setForeRadius(0.0125);
    transition.setAftRadiusAutomatic(false);
    transition.setAftRadius(0.02);
    transition.setLength(0.05);
    transition.setThickness(0.0015);
    transition.setForeShoulderLength(0.015);
    transition.setForeShoulderRadius(0.011);
    transition.setAftShoulderLength(0.025);
    transition.setAftShoulderRadius(0.018);
}

// JAXB's order: the base part's fields, the five a transition shares with a nose cone, then the
// transition's six.
TEST(TransitionDto, ATransitionWritesItsFieldsAfterTheSharedOnes)
{
    Transition transition;
    shape(transition);
    const std::string text = transitionTextOf(transition);
    EXPECT_TRUE(text.starts_with("<Transition>\n"));
    EXPECT_TRUE(text.ends_with("\n</Transition>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 31U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"ShapeCode", "ConstructionType", "WallThickness",
                                        "ShapeParameter", "AttachedParts", "FrontShoulderLen",
                                        "RearShoulderLen", "FrontShoulderDia", "RearShoulderDia",
                                        "FrontDia", "RearDia"}));
}

// The shoulders' lengths and the six diameters in millimetres, the fore end as RockSim's front
// and the aft end as its rear (TransitionDTO.java:52-58).
TEST(TransitionDto, TheDiametersAndLengthsAreInMillimetres)
{
    Transition transition;
    shape(transition);
    const std::string text = transitionTextOf(transition);
    EXPECT_EQ(rktElementNumber(text, "FrontShoulderLen"), 0.015 * 1000);
    EXPECT_EQ(rktElementText(text, "FrontShoulderLen"), "15.0");
    EXPECT_EQ(rktElementNumber(text, "RearShoulderLen"), 0.025 * 1000);
    EXPECT_EQ(rktElementText(text, "RearShoulderLen"), "25.0");
    EXPECT_EQ(rktElementNumber(text, "FrontShoulderDia"), 0.011 * 2000);
    EXPECT_EQ(rktElementText(text, "FrontShoulderDia"), "22.0");
    EXPECT_EQ(rktElementNumber(text, "RearShoulderDia"), 0.018 * 2000);
    EXPECT_EQ(rktElementText(text, "RearShoulderDia"), "36.0");
    EXPECT_EQ(rktElementNumber(text, "FrontDia"), 0.0125 * 2000);
    EXPECT_EQ(rktElementText(text, "FrontDia"), "25.0");
    EXPECT_EQ(rktElementNumber(text, "RearDia"), 0.02 * 2000);
    EXPECT_EQ(rktElementText(text, "RearDia"), "40.0");
    EXPECT_EQ(rktElementNumber(text, "WallThickness"), 0.0015 * 1000);
    EXPECT_EQ(rktElementText(text, "WallThickness"), "1.5");
    EXPECT_EQ(rktElementText(text, "Len"), "50.0");
}

/// The element @p name of a transition of the shape @p shapeType with the shape parameter 0.25.
[[nodiscard]] std::optional<std::string> elementOfAShape(TransitionShape  shapeType,
                                                         std::string_view name)
{
    Transition transition;
    shape(transition);
    transition.setShapeType(shapeType);
    transition.setShapeParameter(0.25);
    return rktElementText(transitionTextOf(transition), name);
}

// The shape's code and parameter as a nose cone's (AbstractTransitionDTO.java:80-88).
TEST(TransitionDto, TheShapeCodeAndParameterAreThoseOfANoseCone)
{
    EXPECT_EQ(elementOfAShape(TransitionShape::CONICAL, "ShapeCode"), "0");
    EXPECT_EQ(elementOfAShape(TransitionShape::OGIVE, "ShapeCode"), "1");
    EXPECT_EQ(elementOfAShape(TransitionShape::ELLIPSOID, "ShapeCode"), "3");
    EXPECT_EQ(elementOfAShape(TransitionShape::POWER, "ShapeCode"), "4");
    EXPECT_EQ(elementOfAShape(TransitionShape::PARABOLIC, "ShapeCode"), "5");
    EXPECT_EQ(elementOfAShape(TransitionShape::HAACK, "ShapeCode"), "6");

    EXPECT_EQ(elementOfAShape(TransitionShape::CONICAL, "ShapeParameter"), "0.0");
    EXPECT_EQ(elementOfAShape(TransitionShape::OGIVE, "ShapeParameter"), "0.0");
    EXPECT_EQ(elementOfAShape(TransitionShape::ELLIPSOID, "ShapeParameter"), "0.0");
    EXPECT_EQ(elementOfAShape(TransitionShape::POWER, "ShapeParameter"), "0.25");
    EXPECT_EQ(elementOfAShape(TransitionShape::PARABOLIC, "ShapeParameter"), "0.25");
    EXPECT_EQ(elementOfAShape(TransitionShape::HAACK, "ShapeParameter"), "0.25");
}

TEST(TransitionDto, AFilledTransitionIsOfTheSolidConstruction)
{
    Transition transition;
    shape(transition);
    EXPECT_EQ(rktElementText(transitionTextOf(transition), "ConstructionType"), "1");
    transition.setFilled(true);
    EXPECT_EQ(rktElementText(transitionTextOf(transition), "ConstructionType"), "0");
}

// A flipped nose cone, a tail cone, is written as a transition (StageDTO.java:104-109): its base
// is the front, its tip the rear, and its shoulder the front one.
TEST(TransitionDto, AFlippedNoseConeIsATransitionWithItsBaseInFront)
{
    QtRocket::NoseCone tail(TransitionShape::ELLIPSOID, 0.05, 0.03);
    tail.setFlipped(true);
    tail.setForeShoulderLength(0.015);
    tail.setForeShoulderRadius(0.028);
    ASSERT_EQ(tail.getForeRadius(), 0.03);
    ASSERT_EQ(tail.getAftRadius(), 0.0);
    const std::string text = transitionTextOf(tail);
    EXPECT_TRUE(text.starts_with("<Transition>\n"));
    EXPECT_EQ(rktElementText(text, "ShapeCode"), "3");
    EXPECT_EQ(rktElementText(text, "FrontDia"), "60.0");
    EXPECT_EQ(rktElementText(text, "RearDia"), "0.0");
    EXPECT_EQ(rktElementText(text, "FrontShoulderLen"), "15.0");
    EXPECT_EQ(rktElementText(text, "FrontShoulderDia"), "56.0");
    EXPECT_EQ(rktElementText(text, "RearShoulderLen"), "0.0");
    EXPECT_EQ(rktElementText(text, "RearShoulderDia"), "0.0");
    EXPECT_EQ(rktElementText(text, "BaseDia"), std::nullopt);
}

/// The Java class the export reports as not ported yet for a transition with a new @p C in it,
/// or "" when it reports none.
template <class C>
[[nodiscard]] std::string unportedOfATransitionWithANew()
{
    Transition transition;
    shape(transition);
    transition.addChild(std::make_unique<C>());
    RockSimExportContext context;
    const TransitionDto  part(transition, context);
    // Nothing is attached for a kind that is not ported.
    EXPECT_TRUE(rktTextOf(part).contains("    <AttachedParts/>\n"));
    EXPECT_EQ(context.lastSerialNumber(), 1);
    return context.firstUnported().value_or("");
}

// Not ported yet: each kind Java attaches to a transition (AbstractTransitionDTO.java:93-121) is
// reported by its Java class, a mass component and a shock cord as the MassObject they are.
TEST(TransitionDto, AnAttachedPartOfAKindThatIsNotPortedYetIsReported)
{
    EXPECT_EQ(unportedOfATransitionWithANew<QtRocket::InnerTube>(), "InnerTube");
    EXPECT_EQ(unportedOfATransitionWithANew<QtRocket::EngineBlock>(), "EngineBlock");
    EXPECT_EQ(unportedOfATransitionWithANew<QtRocket::TubeCoupler>(), "TubeCoupler");
    EXPECT_EQ(unportedOfATransitionWithANew<QtRocket::CenteringRing>(), "CenteringRing");
    EXPECT_EQ(unportedOfATransitionWithANew<QtRocket::Bulkhead>(), "Bulkhead");
    EXPECT_EQ(unportedOfATransitionWithANew<QtRocket::Parachute>(), "Parachute");
    EXPECT_EQ(unportedOfATransitionWithANew<QtRocket::Streamer>(), "Streamer");
    EXPECT_EQ(unportedOfATransitionWithANew<QtRocket::MassComponent>(), "MassObject");
    EXPECT_EQ(unportedOfATransitionWithANew<QtRocket::ShockCord>(), "MassObject");
    EXPECT_EQ(unportedOfATransitionWithANew<QtRocket::FreeformFinSet>(), "FreeformFinSet");
}

// The kind of the first child in the transition's order is the one reported.
TEST(TransitionDto, TheFirstKindThatIsNotPortedIsTheOneReported)
{
    Transition transition;
    shape(transition);
    transition.addChild(std::make_unique<QtRocket::Parachute>());
    transition.addChild(std::make_unique<QtRocket::InnerTube>());
    RockSimExportContext context;
    const TransitionDto  part(transition, context);
    EXPECT_EQ(context.firstUnported(), "Parachute");
}

}  // namespace
