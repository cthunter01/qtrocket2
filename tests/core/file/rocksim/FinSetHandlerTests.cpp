#include "QtRocket/file/rocksim/FinSetHandler.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// FinSetHandler: a RockSim fin set, made when its element ends. Ports of OpenRocket's
// FinSetHandlerTest (Java's null context is the fixture's here, and its reflective call of the
// private toCoordinates() a call of the public static one), then QtRocket's tests: OpenRocket
// bugs 173, 174, 175 and 177 (each fails on Java's behaviour, which crashes or loses a save) and
// what the ports do not reach.

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::Coordinate;
using QtRocket::EllipticalFinSet;
using QtRocket::FinCrossSection;
using QtRocket::Finish;
using QtRocket::FinSet;
using QtRocket::FinSetHandler;
using QtRocket::FreeformFinSet;
using QtRocket::LoaderWarnings;
using QtRocket::TrapezoidFinSet;
using QtRocket::WarningSet;
using QtRocket::Test::closeElementOf;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;
using Texts = std::vector<std::string>;

constexpr double kEpsilon = QtRocket::MathUtil::kEpsilon;

/// Closes each element of @p elements, (element, content), with @p handler.
void closeFinElements(FinSetHandler&                                                 handler,
                      std::span<const std::pair<std::string_view, std::string_view>> elements,
                      WarningSet&                                                    warnings)
{
    for (const auto& [element, content] : elements)
    {
        EXPECT_TRUE(closeElementOf(handler, element, content, warnings)) << element;
    }
}

/// The elements testAsOpenRocket closes, in its order.
constexpr std::array<std::pair<std::string_view, std::string_view>, 17> kAsOpenRocketElements{
    {{"Name", "The name"},
     {"ShapeCode", "0"},
     {"Xb", "2"},
     {"FinCount", "4"},
     {"RootChord", "100"},
     {"TipChord", "50"},
     {"SemiSpan", "12"},
     {"MidChordLen", "13"},
     {"SweepDistance", "14"},
     {"Thickness", "200"},
     {"TipShapeCode", "1"},
     {"TabLength", "40"},
     {"TabDepth", "50"},
     {"TabOffset", "30"},
     {"RadialAngle", ".123"},
     {"PointList", "20,0|2,2|0,0"},
     {"LocationMode", "0"}}};

/// testAsOpenRocket's checks of what every shape has: the name, count and thickness.
void expectCommonFinValues(const FinSet& fins)
{
    EXPECT_EQ(fins.getName(), "The name");
    EXPECT_EQ(4, fins.getFinCount()) << "imported fin count does not match.";
    EXPECT_NEAR(0.2, fins.getThickness(), kEpsilon) << "imported fin thickness does not match.";
}

/// testAsOpenRocket's checks of what every shape has: the tab and the rotation.
void expectCommonFinTab(const FinSet& fins)
{
    EXPECT_NEAR(0.04, fins.getTabLength(), kEpsilon) << "imported fin tab length does not match";
    EXPECT_NEAR(0.05, fins.getTabHeight(), kEpsilon) << "imported fin tab height does not match";
    EXPECT_NEAR(0.03, fins.getTabOffset(), kEpsilon) << "imported fin shift does not match.";
    EXPECT_NEAR(0.123, fins.getBaseRotation(), kEpsilon) << "imported fin rotation does not match.";
}

// Port of FinSetHandlerTest.testAsOpenRocket.
TEST(FinSetHandler, AsOpenRocket)
{
    HandlerFixture fixture;
    BodyTube       tube;
    FinSetHandler  dto(fixture.context(), tube);
    WarningSet     warnings;
    closeFinElements(dto, kAsOpenRocketElements, warnings);

    WarningSet                    set;
    const std::unique_ptr<FinSet> fins = dto.asOpenRocket(set);
    ASSERT_NE(fins, nullptr);
    EXPECT_EQ(0U, set.size());
    const auto* const trapezoid = dynamic_cast<const TrapezoidFinSet*>(fins.get());
    ASSERT_NE(trapezoid, nullptr);
    expectCommonFinValues(*fins);
    expectCommonFinTab(*fins);
    EXPECT_NEAR(0.012, trapezoid->getHeight(), kEpsilon) << "imported fin height does not match.";
    EXPECT_NEAR(0.012, fins->getSpan(), kEpsilon) << "imported fin span does not match.";

    EXPECT_TRUE(closeElementOf(dto, "ShapeCode", "1", warnings));

    const std::unique_ptr<FinSet> ellipse = dto.asOpenRocket(set);
    ASSERT_NE(ellipse, nullptr);
    EXPECT_EQ(0U, set.size());
    EXPECT_NE(dynamic_cast<const EllipticalFinSet*>(ellipse.get()), nullptr);
    expectCommonFinValues(*ellipse);
    expectCommonFinTab(*ellipse);
}

/// The points FinSetHandler::toCoordinates() gives @p list, with its warnings in @p warnings.
[[nodiscard]] std::vector<Coordinate> pointsOfList(std::optional<std::string_view> list,
                                                   WarningSet&                     warnings)
{
    return FinSetHandler::toCoordinates(list, warnings);
}

// Port of FinSetHandlerTest.testToCoordinates.
TEST(FinSetHandler, ToCoordinates)
{
    WarningSet warnings;
    // Null finlist
    EXPECT_EQ(0U, pointsOfList(std::nullopt, warnings).size());
    // Empty string finlist
    EXPECT_EQ(0U, pointsOfList("", warnings).size());
    // Invalid finlist (only x coordinate)
    EXPECT_EQ(0U, pointsOfList("10.0", warnings).size());
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();
    // Invalid finlist (non-numeric character)
    EXPECT_EQ(0U, pointsOfList("10.0,asdf", warnings).size());
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();
    // Invalid finlist (all delimiters)
    EXPECT_EQ(0U, pointsOfList("||||||", warnings).size());
    EXPECT_EQ(0U, warnings.size());
    warnings.clear();
    // One point finlist - from a parsing view it's valid; from a practical view it may not be,
    // but that's outside the scope of this test case
    EXPECT_EQ(1U, pointsOfList("10.0,5.0", warnings).size());
    EXPECT_EQ(0U, warnings.size());
    warnings.clear();
    // Two point finlist - from a parsing view it's valid; from a practical view it may not be,
    // but that's outside the scope of this test case
    EXPECT_EQ(2U, pointsOfList("10.0,5.0|3.3,4.4", warnings).size());
    EXPECT_EQ(0U, warnings.size());
    warnings.clear();
}

/// testToCoordinates' checks of a four-point list that ends or starts at the origin.
void expectFourFinPoints(std::string_view list)
{
    WarningSet                    warnings;
    const std::vector<Coordinate> result = FinSetHandler::toCoordinates(list, warnings);
    ASSERT_EQ(4U, result.size()) << list;
    EXPECT_EQ(Coordinate(0.0, 0.0), result.front()) << list;
    EXPECT_EQ(Coordinate(0.51816, 0.0), result.back()) << list;
    EXPECT_EQ(0U, warnings.size()) << list;
}

// Port of FinSetHandlerTest.testToCoordinates, its normal lists.
TEST(FinSetHandler, ToCoordinatesOfNormalLists)
{
    // Normal four point finlist.
    expectFourFinPoints("518.16,0|517.494,37.2145|1.31261,6.77283|0,0|");
    // Normal four point finlist with spaces.
    expectFourFinPoints("518.16 , 0 | 517.494 , 37.2145 | 1.31261,6.77283|0,0|");
    // Reversed Normal four point finlist.
    expectFourFinPoints("0,0|1.31261,6.77283|517.494,37.2145|518.16,0|");
}

// ------------------------------------------------------------------------- QtRocket's tests

/// What @p xml, a <FinSet> or <CustomFinSet>, gives the parent @p parent: the run, with the fin
/// set it attached (or none).
struct FinSetRun
{
    HandlerRun    run;
    const FinSet* finSet{nullptr};
};

[[nodiscard]] FinSetRun runFinSet(HandlerFixture& fixture, QtRocket::RocketComponent& parent,
                                  std::string_view xml)
{
    FinSetHandler     handler(fixture.context(), parent);
    const std::size_t before = parent.getChildCount();
    FinSetRun         result{.run = runHandler(handler, xml), .finSet = nullptr};
    if (parent.getChildCount() > before)
    {
        result.finSet = dynamic_cast<const FinSet*>(&parent.getChild(parent.getChildCount() - 1));
    }
    return result;
}

/// A <FinSet> of a trapezoidal fin set, with the elements @p extra at its end.
[[nodiscard]] std::string trapezoidXml(std::string_view extra)
{
    return "<FinSet><Name>Fins</Name><ShapeCode>0</ShapeCode><FinCount>3</FinCount>"
           "<RootChord>50</RootChord><TipChord>25</TipChord><SemiSpan>40</SemiSpan>"
           "<SweepDistance>20</SweepDistance><Thickness>3</Thickness>" +
           std::string(extra) + "</FinSet>";
}

// OpenRocket bug 173: a shape code that is none of RockSim's three makes Java's asOpenRocket()
// return null and endHandler() die of a NullPointerException: the design does not open. Here the
// fin set is ignored with a warning.
TEST(FinSetHandler, AnUnknownShapeCodeIgnoresTheFinSetWithAWarning)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    const FinSetRun ignored = runFinSet(fixture, tube, trapezoidXml("<ShapeCode>3</ShapeCode>"));
    EXPECT_TRUE(ignored.run.result.has_value());
    EXPECT_EQ(ignored.finSet, nullptr);
    EXPECT_EQ(tube.getChildCount(), 0U);
    EXPECT_EQ(ignored.run.texts(), (Texts{LoaderWarnings::rockSimUnknownFinShape(3)}));

    FinSetHandler handler(fixture.context(), tube);
    WarningSet    warnings;
    EXPECT_TRUE(closeElementOf(handler, "ShapeCode", "-1", warnings));
    EXPECT_EQ(handler.asOpenRocket(warnings), nullptr);
}

// OpenRocket bug 174: without a <LocationMode> Java sets a null axial method and dies of a
// NullPointerException. Here the fin set is placed from the front of its parent, the default of
// every other part, and its <Xb> is not negated.
TEST(FinSetHandler, WithoutALocationModeTheFinSetIsPlacedFromTheTop)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    const FinSetRun run = runFinSet(fixture, tube, trapezoidXml("<Xb>12.5</Xb>"));
    EXPECT_TRUE(run.run.result.has_value());
    ASSERT_NE(run.finSet, nullptr);
    EXPECT_EQ(run.finSet->getAxialMethod(), AxialMethod::TOP);
    EXPECT_EQ(run.finSet->getAxialOffset(), 0.0125);
    EXPECT_EQ(run.run.texts(), Texts{});
}

// The distance from the back of the parent is negated, whichever of <Xb> and <LocationMode>
// comes first (OpenRocket's issue 881), and 0 from the back gives -0.0.
TEST(FinSetHandler, ADistanceFromTheBottomIsNegatedInEitherOrder)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    const FinSetRun xbFirst =
        runFinSet(fixture, tube, trapezoidXml("<Xb>10</Xb><LocationMode>2</LocationMode>"));
    ASSERT_NE(xbFirst.finSet, nullptr);
    EXPECT_EQ(xbFirst.finSet->getAxialMethod(), AxialMethod::BOTTOM);
    EXPECT_EQ(xbFirst.finSet->getAxialOffset(), -0.01);
    const FinSetRun modeFirst =
        runFinSet(fixture, tube, trapezoidXml("<LocationMode>2</LocationMode><Xb>10</Xb>"));
    ASSERT_NE(modeFirst.finSet, nullptr);
    EXPECT_EQ(modeFirst.finSet->getAxialOffset(), -0.01);
    const FinSetRun zero =
        runFinSet(fixture, tube, trapezoidXml("<LocationMode>2</LocationMode><Xb>0</Xb>"));
    ASSERT_NE(zero.finSet, nullptr);
    EXPECT_TRUE(std::signbit(zero.finSet->getAxialOffset()));
}

// OpenRocket bug 175: a free form fin set whose point list gives no point makes Java's
// setPoints() die of an IndexOutOfBoundsException. Here the fin set keeps its default outline,
// with the .ork loader's warning; a pair that cannot be read gives Java's warning first.
TEST(FinSetHandler, AFreeFormFinSetWithoutPointsKeepsItsOutlineWithAWarning)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    const FreeformFinSet outline;
    const std::size_t    defaultPoints = outline.getFinPoints().size();
    const std::string    illegal       = "Illegal fin points specification, ignoring.";

    const FinSetRun empty =
        runFinSet(fixture, tube,
                  "<CustomFinSet><ShapeCode>2</ShapeCode><PointList></PointList></CustomFinSet>");
    ASSERT_NE(empty.finSet, nullptr);
    EXPECT_NE(dynamic_cast<const FreeformFinSet*>(empty.finSet), nullptr);
    EXPECT_EQ(empty.finSet->getFinPoints().size(), defaultPoints);
    EXPECT_EQ(empty.run.texts(), (Texts{illegal}));

    const FinSetRun missing =
        runFinSet(fixture, tube, "<CustomFinSet><ShapeCode>2</ShapeCode></CustomFinSet>");
    ASSERT_NE(missing.finSet, nullptr);
    EXPECT_EQ(missing.run.texts(), (Texts{illegal}));

    const FinSetRun invalid = runFinSet(
        fixture, tube,
        "<CustomFinSet><ShapeCode>2</ShapeCode><PointList>1|x,2</PointList></CustomFinSet>");
    ASSERT_NE(invalid.finSet, nullptr);
    EXPECT_EQ(invalid.run.texts(),
              (Texts{"Invalid fin point pair.", "Fin point not in numeric format.", illegal}));
}

// OpenRocket bug 177: without a <FinishCode> Java sets a null finish, and the next save of the
// design dies of a NullPointerException. Here the fin set keeps the finish NORMAL.
TEST(FinSetHandler, WithoutAFinishCodeTheFinishIsNormal)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    const FinSetRun run = runFinSet(fixture, tube, trapezoidXml(""));
    ASSERT_NE(run.finSet, nullptr);
    EXPECT_EQ(run.finSet->getFinish(), Finish::NORMAL);
    const FinSetRun polished = runFinSet(fixture, tube, trapezoidXml("<FinishCode>0</FinishCode>"));
    ASSERT_NE(polished.finSet, nullptr);
    EXPECT_EQ(polished.finSet->getFinish(), Finish::POLISHED);
}

// A fin set without a name has its component's name (Java's setName(null)).
TEST(FinSetHandler, WithoutANameTheFinSetHasItsComponentName)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    const FinSetRun run = runFinSet(
        fixture, tube, "<FinSet><ShapeCode>1</ShapeCode><SemiSpan>30</SemiSpan></FinSet>");
    ASSERT_NE(run.finSet, nullptr);
    EXPECT_EQ(run.finSet->getName(), run.finSet->getComponentName());
}

// A trapezoidal fin set on a transition, which takes free form fins only, becomes a free form one
// (FinSetHandler.java:292-294); RockSimLoaderTest.testFinsOnTransitions pins its outline.
TEST(FinSetHandler, ATrapezoidOnATransitionBecomesFreeForm)
{
    HandlerFixture       fixture;
    QtRocket::Transition transition;
    const FinSetRun      run = runFinSet(fixture, transition, trapezoidXml("<Xb>5</Xb>"));
    EXPECT_EQ(run.run.texts(), Texts{});
    ASSERT_NE(run.finSet, nullptr);
    EXPECT_NE(dynamic_cast<const FreeformFinSet*>(run.finSet), nullptr);
    EXPECT_EQ(run.finSet->getName(), "Fins");
    EXPECT_EQ(run.finSet->getFinCount(), 3);
    EXPECT_EQ(run.finSet->getFinPoints().size(), 4U);
}

// A parent that takes no fin set gets the fin set's own component name in its warning, not a
// Java class name (FinSetHandler.java:314-315).
TEST(FinSetHandler, AParentThatTakesNoFinsGetsTheFinSetsComponentName)
{
    HandlerFixture   fixture;
    QtRocket::PodSet pods;
    const FinSetRun  run = runFinSet(fixture, pods, trapezoidXml(""));
    EXPECT_EQ(run.finSet, nullptr);
    EXPECT_EQ(run.run.texts(),
              (Texts{"Trapezoidal Fin Set can not be attached to Pod Set, ignoring component."}));
}

// An airfoil without an override of its own is overridden with the mass and CG RockSim computed
// (FinSetHandler.java:300-310); <UseKnownCG> overrides with the known ones.
TEST(FinSetHandler, AnAirfoilTakesTheComputedMassAsAnOverride)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    const FinSetRun airfoil = runFinSet(
        fixture, tube,
        trapezoidXml("<TipShapeCode>2</TipShapeCode><CalcMass>12</CalcMass><CalcCG>30</CalcCG>"));
    ASSERT_NE(airfoil.finSet, nullptr);
    EXPECT_EQ(airfoil.finSet->getCrossSection(), FinCrossSection::AIRFOIL);
    EXPECT_TRUE(airfoil.finSet->isMassOverridden());
    EXPECT_EQ(airfoil.finSet->getOverrideMass(), 0.012);
    EXPECT_EQ(airfoil.finSet->getOverrideCGX(), 0.03);

    const FinSetRun known = runFinSet(
        fixture, tube,
        trapezoidXml("<KnownMass>20</KnownMass><KnownCG>15</KnownCG><UseKnownCG>1</UseKnownCG>"
                     "<TipShapeCode>2</TipShapeCode><CalcMass>12</CalcMass>"));
    ASSERT_NE(known.finSet, nullptr);
    EXPECT_EQ(known.finSet->getOverrideMass(), 0.02);
    EXPECT_EQ(known.finSet->getOverrideCGX(), 0.015);
    EXPECT_FALSE(known.finSet->isSubcomponentsOverriddenMass());

    const FinSetRun square = runFinSet(fixture, tube, trapezoidXml("<CalcMass>12</CalcMass>"));
    ASSERT_NE(square.finSet, nullptr);
    EXPECT_FALSE(square.finSet->isMassOverridden());
}

// A number that cannot be read gives the import's warning, a NaN among them (decision L3 of the
// .ork loader: OpenRocket takes it); the fin set is made all the same.
TEST(FinSetHandler, ANumberThatCannotBeReadGivesTheWarningOfTheImport)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    const FinSetRun run = runFinSet(
        fixture, tube, trapezoidXml("<FinCount>three</FinCount><RootChord>NaN</RootChord>"));
    ASSERT_NE(run.finSet, nullptr);
    EXPECT_EQ(run.run.texts(),
              (Texts{"Could not convert FinCount value of three.  It is expected to be a number.",
                     "Could not convert RootChord value of NaN.  It is expected to be a number."}));
    EXPECT_EQ(run.finSet->getFinCount(), 3);
}

// The dimensions of a fin set are read as they are, unlike most of the other parts
// (FinSetHandler.java:222-249), and a fin set keeps a negative tab length as it is
// (FinSet::setTabLength()), as in Java; a negative height leaves the 0 of a new fin set
// (FinSet::setTabHeight()). One of the two alone makes no tab: it has no mass.
TEST(FinSetHandler, ANegativeTabLengthIsKeptAsInJavaAndMakesNoTab)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    const FinSetRun run = runFinSet(fixture, tube,
                                    trapezoidXml("<TabLength>-20</TabLength><TabDepth>5</TabDepth>"
                                                 "<TabOffset>0</TabOffset>"));
    ASSERT_NE(run.finSet, nullptr);
    EXPECT_EQ(run.run.texts(), Texts{});
    EXPECT_EQ(run.finSet->getTabLength(), -0.02);
    EXPECT_EQ(run.finSet->getTabHeight(), 0.005);
    EXPECT_FALSE(run.finSet->hasTab());
    EXPECT_TRUE(run.finSet->isTabTrivial());
}

// Not OpenRocket's: a fin set is attached within the .ork loader's bounds, its fins counted among
// the instances of the rocket (BaseHandler::fitsLoaderBounds()).
TEST(FinSetHandler, AFinSetBeyondTheBoundOnInstancesIsNotAttached)
{
    constexpr int     kPods = 30000;
    HandlerFixture    fixture;
    BodyTube          root;
    QtRocket::PodSet& pods = root.addChild(std::make_unique<QtRocket::PodSet>());
    pods.setInstanceCount(kPods);
    BodyTube&       tube = pods.addChild(std::make_unique<BodyTube>());
    const FinSetRun run  = runFinSet(fixture, tube, trapezoidXml(""));
    EXPECT_EQ(run.finSet, nullptr);
    EXPECT_EQ(tube.getChildCount(), 0U);
    EXPECT_EQ(run.run.texts(), (Texts{LoaderWarnings::tooManyInstances("Trapezoidal Fin Set")}));
}

// Every element is plain text: a fin set has no parts.
TEST(FinSetHandler, EveryElementIsPlainText)
{
    HandlerFixture fixture;
    BodyTube       tube;
    FinSetHandler  handler(fixture.context(), tube);
    WarningSet     warnings;
    EXPECT_EQ(handler.openElement("AttachedParts", {}, warnings).value_or(nullptr),
              &QtRocket::PlainTextHandler::instance());
}

}  // namespace
