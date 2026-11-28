#include "QtRocket/figure/CaliperSnapRegistry.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/CoaxialSnapProvider.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/figure/FinSetSnapProvider.h"
#include "QtRocket/figure/MassObjectSnapProvider.h"
#include "QtRocket/figure/RailButtonSnapProvider.h"
#include "QtRocket/figure/TransitionSnapProvider.h"
#include "QtRocket/figure/TubeFinSetSnapProvider.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InstanceContext.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/Transformation.h"
#include "QtRocket/util/Uuid.h"
#include "figure/CaliperSnapTestSupport.h"
#include "rocket/TestRockets.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::CaliperMode;
using QtRocket::CaliperSnapTarget;
using QtRocket::CenteringRing;
using QtRocket::ComponentFactory;
using QtRocket::ComponentKind;
using QtRocket::Coordinate;
using QtRocket::EllipticalFinSet;
using QtRocket::FigureView;
using QtRocket::FlightConfiguration;
using QtRocket::FreeformFinSet;
using QtRocket::MassComponent;
using QtRocket::NoseCone;
using QtRocket::Point2D;
using QtRocket::RailButton;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::Transformation;
using QtRocket::Transition;
using QtRocket::TrapezoidFinSet;
using QtRocket::TubeFinSet;
using QtRocket::Uuid;
using QtRocket::Test::snapTargetLines;
using QtRocket::Test::TestEstesAlphaIII;
using SnapType = QtRocket::CaliperSnapTarget::SnapType;
using Targets  = std::vector<CaliperSnapTarget>;

namespace CaliperSnapRegistry = QtRocket::CaliperSnapRegistry;

/// The registry's targets of @p component with the identity transformation (the Java test's
/// identityTransform).
[[nodiscard]] Targets identityTargets(const RocketComponent& component, FigureView view,
                                      CaliperMode caliperMode)
{
    return CaliperSnapRegistry::getSnapTargets(component, view, caliperMode,
                                               Transformation::kIdentity);
}

/// A coordinate of a point, as the Java test reads it with getX(), getY() or getZ().
enum class Axis
{
    X,
    Y,
    Z,
};

[[nodiscard]] double coordinateOf(const Coordinate& c, Axis axis) noexcept
{
    switch (axis)
    {
        case Axis::X:
            return c.x;
        case Axis::Y:
            return c.y;
        case Axis::Z:
            return c.z;
    }
    return c.x;
}

/// Whether a LINE target of @p orientation (any orientation when it is BOTH, which no line has)
/// has its start's @p axis within 0.001 of @p value: the Java test's
/// `type == LINE && orientation == ... && Math.abs(getLineStart().getX() - value) < 0.001`.
[[nodiscard]] bool hasLineStartingNear(const Targets& targets, CaliperMode orientation, Axis axis,
                                       double value)
{
    return std::ranges::any_of(targets, [orientation, axis, value](const CaliperSnapTarget& t) {
        const bool orientationMatches =
            orientation == CaliperMode::BOTH || t.getOrientation() == orientation;
        const auto& start = t.getLineStart();
        return t.getType() == SnapType::LINE && orientationMatches && start.has_value() &&
               std::abs(coordinateOf(*start, axis) - value) < 0.001;
    });
}

/// Whether a POINT target has its position's @p axis within 0.001 of @p value.
[[nodiscard]] bool hasPointNear(const Targets& targets, Axis axis, double value)
{
    return std::ranges::any_of(targets, [axis, value](const CaliperSnapTarget& t) {
        return t.getType() == SnapType::POINT &&
               std::abs(coordinateOf(t.getPosition(), axis) - value) < 0.001;
    });
}

/// The number of POINT targets.
[[nodiscard]] std::ptrdiff_t pointCount(const Targets& targets)
{
    return std::ranges::count_if(
        targets, [](const CaliperSnapTarget& t) { return t.getType() == SnapType::POINT; });
}

/// Whether every target is compatible with @p caliperMode or with BOTH (the Java test's
/// assertion of testSnapTargetModeCompatibility).
[[nodiscard]] bool allCompatibleWith(const Targets& targets, CaliperMode caliperMode)
{
    return std::ranges::all_of(targets, [caliperMode](const CaliperSnapTarget& t) {
        return t.isCompatibleWith(caliperMode) || t.isCompatibleWith(CaliperMode::BOTH);
    });
}

/// The Java test's TrapezoidFinSet: root chord 0.1, tip chord 0.05, sweep 0.02, height 0.05,
/// thickness 0.003, no cant.
[[nodiscard]] std::unique_ptr<TrapezoidFinSet> makeJavaTestTrapezoidFins()
{
    auto finSet = std::make_unique<TrapezoidFinSet>();
    finSet->setRootChord(0.1);
    finSet->setTipChord(0.05);
    finSet->setSweep(0.02);
    finSet->setHeight(0.05);
    finSet->setThickness(0.003);
    finSet->setCantAngle(0.0);  // No cant for simpler testing
    return finSet;
}

/// The Java test's RailButton: outer diameter 0.011, inner 0.006, total height 0.008, base and
/// flange 0.002.
[[nodiscard]] std::unique_ptr<RailButton> makeJavaTestRailButton()
{
    auto railButton = std::make_unique<RailButton>();
    railButton->setOuterDiameter(0.011);
    railButton->setInnerDiameter(0.006);
    railButton->setTotalHeight(0.008);
    railButton->setBaseHeight(0.002);
    railButton->setFlangeHeight(0.002);
    return railButton;
}

/// The Java test's BodyTube of length 0.2 and outer radius 0.025.
[[nodiscard]] std::unique_ptr<BodyTube> makeJavaTestBodyTube()
{
    auto bodyTube = std::make_unique<BodyTube>();
    bodyTube->setLength(0.2);
    bodyTube->setOuterRadius(0.025);
    return bodyTube;
}

// ---------------------------------------------------------------------------------------------
// Ports of ComponentSnapProviderTest (swing/src/test/.../scalefigure/caliper/snap/): every
// method, with Java's tolerances. Java's assertNotNull(targets) has no counterpart: the registry
// returns a vector, never null.
// ---------------------------------------------------------------------------------------------

TEST(CaliperSnapRegistry, CoaxialSnapProviderForBodyTube)
{
    // Port of ComponentSnapProviderTest.testCoaxialSnapProviderForBodyTube
    BodyTube bodyTube;
    bodyTube.setLength(0.2);
    bodyTube.setOuterRadius(0.025);
    bodyTube.setInnerRadius(0.020);

    const Targets targets = identityTargets(bodyTube, FigureView::SIDE, CaliperMode::VERTICAL);

    EXPECT_FALSE(targets.empty()) << "BodyTube should have snap targets in side view";
}

TEST(CaliperSnapRegistry, BodyTubeSideViewVerticalMode)
{
    // Port of ComponentSnapProviderTest.testBodyTubeSideViewVerticalMode
    const std::unique_ptr<BodyTube> bodyTube = makeJavaTestBodyTube();

    const Targets targets = identityTargets(*bodyTube, FigureView::SIDE, CaliperMode::VERTICAL);

    // Should have left and right edges (vertical lines)
    EXPECT_GE(targets.size(), 2U) << "Should have at least left and right edges";
    EXPECT_TRUE(hasLineStartingNear(targets, CaliperMode::VERTICAL, Axis::X, 0.0))
        << "Should have left edge at x=0";
    EXPECT_TRUE(hasLineStartingNear(targets, CaliperMode::VERTICAL, Axis::X, 0.2))
        << "Should have right edge at x=length";
}

TEST(CaliperSnapRegistry, BodyTubeSideViewHorizontalMode)
{
    // Port of ComponentSnapProviderTest.testBodyTubeSideViewHorizontalMode
    const std::unique_ptr<BodyTube> bodyTube = makeJavaTestBodyTube();

    const Targets targets = identityTargets(*bodyTube, FigureView::SIDE, CaliperMode::HORIZONTAL);

    // Should have top and bottom edges (horizontal lines)
    EXPECT_GE(targets.size(), 2U) << "Should have at least top and bottom edges";
    EXPECT_TRUE(hasLineStartingNear(targets, CaliperMode::HORIZONTAL, Axis::Y, 0.025))
        << "Should have top edge at y=+radius";
    EXPECT_TRUE(hasLineStartingNear(targets, CaliperMode::HORIZONTAL, Axis::Y, -0.025))
        << "Should have bottom edge at y=-radius";
}

TEST(CaliperSnapRegistry, BodyTubeBackView)
{
    // Port of ComponentSnapProviderTest.testBodyTubeBackView
    BodyTube bodyTube;
    bodyTube.setOuterRadius(0.025);
    bodyTube.setInnerRadius(0.020);

    // Test vertical mode
    const Targets targetsVertical =
        identityTargets(bodyTube, FigureView::BACK, CaliperMode::VERTICAL);

    // Should have points on outer and inner circles
    EXPECT_FALSE(targetsVertical.empty()) << "Should have snap targets in back view vertical mode";
    // Check for points at z = +-outerRadius
    EXPECT_TRUE(hasPointNear(targetsVertical, Axis::Z, -0.025) ||
                hasPointNear(targetsVertical, Axis::Z, 0.025))
        << "Should have points on outer circle";

    // Test horizontal mode
    const Targets targetsHorizontal =
        identityTargets(bodyTube, FigureView::BACK, CaliperMode::HORIZONTAL);

    EXPECT_FALSE(targetsHorizontal.empty())
        << "Should have snap targets in back view horizontal mode";
}

TEST(CaliperSnapRegistry, TransitionSnapProvider)
{
    // Port of ComponentSnapProviderTest.testTransitionSnapProvider
    Transition transition;
    transition.setLength(0.15);
    transition.setForeRadius(0.05);
    transition.setAftRadius(0.025);

    const Targets targets = identityTargets(transition, FigureView::SIDE, CaliperMode::VERTICAL);

    EXPECT_FALSE(targets.empty()) << "Transition should have snap targets";
}

TEST(CaliperSnapRegistry, TransitionZeroRadius)
{
    // Port of ComponentSnapProviderTest.testTransitionZeroRadius
    Transition transition;
    transition.setLength(0.15);
    transition.setForeRadius(0.0);  // Zero radius at fore end
    transition.setAftRadius(0.025);

    const Targets targets = identityTargets(transition, FigureView::SIDE, CaliperMode::VERTICAL);

    // Should have a point at fore end (x=0) since radius is 0
    EXPECT_TRUE(hasPointNear(targets, Axis::X, 0.0))
        << "Should have a point at fore end when radius is 0";
}

TEST(CaliperSnapRegistry, TubeFinSetSnapProvider)
{
    // Port of ComponentSnapProviderTest.testTubeFinSetSnapProvider
    TubeFinSet tubeFinSet;
    tubeFinSet.setOuterRadius(0.01);
    tubeFinSet.setLength(0.05);
    tubeFinSet.setFinCount(4);

    const Targets targets = identityTargets(tubeFinSet, FigureView::SIDE, CaliperMode::VERTICAL);

    EXPECT_FALSE(targets.empty()) << "TubeFinSet should have snap targets";
}

TEST(CaliperSnapRegistry, FinSetSnapProviderForTrapezoidFinSet)
{
    // Port of ComponentSnapProviderTest.testFinSetSnapProviderForTrapezoidFinSet
    const std::unique_ptr<TrapezoidFinSet> finSet = makeJavaTestTrapezoidFins();

    const Targets targets = identityTargets(*finSet, FigureView::SIDE, CaliperMode::VERTICAL);

    EXPECT_FALSE(targets.empty()) << "TrapezoidFinSet should have snap targets";
}

TEST(CaliperSnapRegistry, TrapezoidFinSetZeroCant)
{
    // Port of ComponentSnapProviderTest.testTrapezoidFinSetZeroCant
    const std::unique_ptr<TrapezoidFinSet> finSet = makeJavaTestTrapezoidFins();

    // Test horizontal mode - should have root and tip chord lines
    const Targets targets = identityTargets(*finSet, FigureView::SIDE, CaliperMode::HORIZONTAL);

    // Should have root chord and tip chord lines when cant is 0
    const bool hasRootChord = hasLineStartingNear(targets, CaliperMode::HORIZONTAL, Axis::Y, 0.0);
    const bool hasTipChord  = hasLineStartingNear(targets, CaliperMode::HORIZONTAL, Axis::Y, 0.05);
    EXPECT_TRUE(hasRootChord || hasTipChord)
        << "Should have root or tip chord lines when cant is 0";
}

TEST(CaliperSnapRegistry, MassObjectSnapProvider)
{
    // Port of ComponentSnapProviderTest.testMassObjectSnapProvider
    MassComponent massObject;
    massObject.setLength(0.1);
    massObject.setRadius(0.02);

    const Targets targets = identityTargets(massObject, FigureView::SIDE, CaliperMode::VERTICAL);

    EXPECT_FALSE(targets.empty()) << "MassComponent should have snap targets";
}

TEST(CaliperSnapRegistry, MassObjectFullCircle)
{
    // Port of ComponentSnapProviderTest.testMassObjectFullCircle: its only assertion,
    // assertNotNull(targets, "Should have snap targets"), holds for any vector; Java computes
    // hasPointTarget ("May have points if edges are fully arched") and asserts nothing about it.
    MassComponent massObject;
    // Set dimensions so that arc width >= 2*radius (full circle)
    massObject.setLength(0.1);
    massObject.setRadius(0.05);  // Large radius relative to length

    const Targets targets = identityTargets(massObject, FigureView::SIDE, CaliperMode::VERTICAL);

    // QtRocket's own check of what Java's provider gives here: the class comment's points for a
    // fully rounded edge do not exist in its code, so there are the two vertical lines only.
    EXPECT_EQ(pointCount(targets), 0);
    EXPECT_EQ(targets.size(), 2U);
}

TEST(CaliperSnapRegistry, RailButtonSnapProvider)
{
    // Port of ComponentSnapProviderTest.testRailButtonSnapProvider
    const std::unique_ptr<RailButton> railButton = makeJavaTestRailButton();

    const Targets targets = identityTargets(*railButton, FigureView::SIDE, CaliperMode::VERTICAL);

    EXPECT_FALSE(targets.empty()) << "RailButton should have snap targets";
}

TEST(CaliperSnapRegistry, RailButtonBackView)
{
    // Port of ComponentSnapProviderTest.testRailButtonBackView
    const std::unique_ptr<RailButton> railButton = makeJavaTestRailButton();

    const Targets targets = identityTargets(*railButton, FigureView::BACK, CaliperMode::VERTICAL);

    // Should have corner points for each rectangle section
    EXPECT_GE(pointCount(targets), 4) << "Should have corner points for rectangles in back view";
}

TEST(CaliperSnapRegistry, SnapTargetModeCompatibility)
{
    // Port of ComponentSnapProviderTest.testSnapTargetModeCompatibility
    const std::unique_ptr<BodyTube> bodyTube = makeJavaTestBodyTube();

    // Vertical mode should only return vertical-compatible targets
    const Targets verticalTargets =
        identityTargets(*bodyTube, FigureView::SIDE, CaliperMode::VERTICAL);
    EXPECT_TRUE(allCompatibleWith(verticalTargets, CaliperMode::VERTICAL))
        << "All targets in vertical mode should be compatible with vertical or both";

    // Horizontal mode should only return horizontal-compatible targets
    const Targets horizontalTargets =
        identityTargets(*bodyTube, FigureView::SIDE, CaliperMode::HORIZONTAL);
    EXPECT_TRUE(allCompatibleWith(horizontalTargets, CaliperMode::HORIZONTAL))
        << "All targets in horizontal mode should be compatible with horizontal or both";
}

/// The assertions of testSnapTargetCoordinatesValid for one target: at least one coordinate of
/// the position is a number (Java's assertNotNull(getPosition()) holds for a value), and a LINE
/// target has its start and end.
void expectValidCoordinates(const CaliperSnapTarget& target)
{
    const Coordinate& position = target.getPosition();
    EXPECT_FALSE(std::isnan(position.x) && std::isnan(position.y) && std::isnan(position.z))
        << "Target position should have at least one valid coordinate";
    if (target.getType() == SnapType::LINE)
    {
        EXPECT_TRUE(target.getLineStart().has_value()) << "Line start should not be null";
        EXPECT_TRUE(target.getLineEnd().has_value()) << "Line end should not be null";
    }
}

TEST(CaliperSnapRegistry, SnapTargetCoordinatesValid)
{
    // Port of ComponentSnapProviderTest.testSnapTargetCoordinatesValid
    const std::unique_ptr<BodyTube> bodyTube = makeJavaTestBodyTube();

    const Targets targets = identityTargets(*bodyTube, FigureView::SIDE, CaliperMode::VERTICAL);

    for (const CaliperSnapTarget& target : targets)
    {
        expectValidCoordinates(target);
    }
}

TEST(CaliperSnapRegistry, TransformationApplied)
{
    // Port of ComponentSnapProviderTest.testTransformationApplied
    const std::unique_ptr<BodyTube> bodyTube = makeJavaTestBodyTube();

    // Apply a translation transformation
    const Transformation translation = Transformation::translation(Coordinate{0.1, 0.05, 0.0});

    const Targets targets = CaliperSnapRegistry::getSnapTargets(*bodyTube, FigureView::SIDE,
                                                                CaliperMode::VERTICAL, translation);

    // Left edge should be at x = 0.1 (translated from 0.0)
    EXPECT_TRUE(hasLineStartingNear(targets, CaliperMode::BOTH, Axis::X, 0.1))
        << "Should have left edge at translated position x=0.1";
}

TEST(CaliperSnapRegistry, CenteringRingSnapProvider)
{
    // Port of ComponentSnapProviderTest.testCenteringRingSnapProvider
    CenteringRing ring;
    ring.setOuterRadius(0.025);
    ring.setInnerRadius(0.020);
    ring.setThickness(0.003);

    const Targets targets = identityTargets(ring, FigureView::BACK, CaliperMode::VERTICAL);

    EXPECT_FALSE(targets.empty()) << "CenteringRing should have snap targets in back view";
}

TEST(CaliperSnapRegistry, NoseConeSnapProvider)
{
    // Port of ComponentSnapProviderTest.testNoseConeSnapProvider
    NoseCone noseCone;
    noseCone.setLength(0.1);
    noseCone.setBaseRadius(0.025);

    const Targets targets = identityTargets(noseCone, FigureView::SIDE, CaliperMode::VERTICAL);

    EXPECT_FALSE(targets.empty()) << "NoseCone should have snap targets";
}

TEST(CaliperSnapRegistry, FreeformFinSetSnapProvider)
{
    // Port of ComponentSnapProviderTest.testFreeformFinSetSnapProvider
    FreeformFinSet finSet;
    // Add some fin points
    const std::vector<Coordinate> points{Coordinate{0.0, 0.0, 0.0}, Coordinate{0.1, 0.0, 0.0},
                                         Coordinate{0.1, 0.05, 0.0}, Coordinate{0.0, 0.05, 0.0}};
    finSet.setPoints(points);
    finSet.setThickness(0.003);
    finSet.setCantAngle(0.0);

    const Targets targets = identityTargets(finSet, FigureView::SIDE, CaliperMode::VERTICAL);

    EXPECT_FALSE(targets.empty()) << "FreeformFinSet should have snap targets";
}

TEST(CaliperSnapRegistry, EllipticalFinSetSnapProvider)
{
    // Port of ComponentSnapProviderTest.testEllipticalFinSetSnapProvider
    EllipticalFinSet finSet;
    finSet.setHeight(0.05);
    finSet.setLength(0.1);
    finSet.setThickness(0.003);
    finSet.setCantAngle(0.0);

    const Targets targets = identityTargets(finSet, FigureView::SIDE, CaliperMode::VERTICAL);

    EXPECT_FALSE(targets.empty()) << "EllipticalFinSet should have snap targets";

    // Should have start point, end point, and top point
    EXPECT_GE(pointCount(targets), 3)
        << "EllipticalFinSet should have at least 3 point targets (start, end, top)";
}

TEST(CaliperSnapRegistry, ComponentWithoutProvider)
{
    // Port of ComponentSnapProviderTest.testComponentWithoutProvider
    // Create a component that doesn't have a snap provider
    // For example, a Rocket component itself
    const Rocket rocket;

    const Targets targets = identityTargets(rocket, FigureView::SIDE, CaliperMode::VERTICAL);

    // Should return empty list, not null
    EXPECT_TRUE(targets.empty()) << "Components without providers should return empty list";
}

TEST(CaliperSnapRegistry, SnapTargetComponentReference)
{
    // Port of ComponentSnapProviderTest.testSnapTargetComponentReference: a target holds the id
    // of its component where Java holds the component (assertNotNull and assertSame).
    const std::unique_ptr<BodyTube> bodyTube = makeJavaTestBodyTube();

    const Targets targets = identityTargets(*bodyTube, FigureView::SIDE, CaliperMode::VERTICAL);

    ASSERT_FALSE(targets.empty());
    for (const CaliperSnapTarget& target : targets)
    {
        EXPECT_NE(target.getComponentId(), Uuid{}) << "Target should have a component reference";
        EXPECT_EQ(target.getComponentId(), bodyTube->getId())
            << "Target component should match the input component";
    }
}

// ---------------------------------------------------------------------------------------------
// QtRocket's own tests: the dispatch by kind and the figure's targets.
// ---------------------------------------------------------------------------------------------

/// The provider Java's registry ends at for @p kind (see CaliperSnapRegistry.h).
[[nodiscard]] Targets expectedProviderTargets(ComponentKind kind, const RocketComponent& component,
                                              FigureView view, CaliperMode caliperMode)
{
    const Transformation& t = Transformation::kIdentity;
    switch (kind)
    {
        case ComponentKind::TRANSITION:
        case ComponentKind::NOSE_CONE:
            return QtRocket::TransitionSnapProvider::getSnapTargets(component, view, caliperMode,
                                                                    t);
        case ComponentKind::TUBE_FIN_SET:
            return QtRocket::TubeFinSetSnapProvider::getSnapTargets(component, view, caliperMode,
                                                                    t);
        case ComponentKind::TRAPEZOID_FIN_SET:
        case ComponentKind::ELLIPTICAL_FIN_SET:
        case ComponentKind::FREEFORM_FIN_SET:
            return QtRocket::FinSetSnapProvider::getSnapTargets(component, view, caliperMode, t);
        case ComponentKind::MASS_COMPONENT:
        case ComponentKind::SHOCK_CORD:
        case ComponentKind::PARACHUTE:
        case ComponentKind::STREAMER:
            return QtRocket::MassObjectSnapProvider::getSnapTargets(component, view, caliperMode,
                                                                    t);
        case ComponentKind::RAIL_BUTTON:
            return QtRocket::RailButtonSnapProvider::getSnapTargets(component, view, caliperMode,
                                                                    t);
        case ComponentKind::ROCKET:
        case ComponentKind::AXIAL_STAGE:
        case ComponentKind::PARALLEL_STAGE:
        case ComponentKind::POD_SET:
            return {};
        case ComponentKind::BODY_TUBE:
        case ComponentKind::LAUNCH_LUG:
        case ComponentKind::INNER_TUBE:
        case ComponentKind::TUBE_COUPLER:
        case ComponentKind::ENGINE_BLOCK:
        case ComponentKind::CENTERING_RING:
        case ComponentKind::BULKHEAD:
            return QtRocket::CoaxialSnapProvider::getSnapTargets(component, view, caliperMode, t);
    }
    return {};
}

/// Success when the registry gives @p component of @p kind its provider's targets in every view
/// and mode, and the component has targets unless it is the rocket, a stage or a pod set.
[[nodiscard]] ::testing::AssertionResult dispatchedAsJava(ComponentKind          kind,
                                                          const RocketComponent& component)
{
    const bool assembly = kind == ComponentKind::ROCKET || kind == ComponentKind::AXIAL_STAGE ||
                          kind == ComponentKind::PARALLEL_STAGE || kind == ComponentKind::POD_SET;
    for (const FigureView view : QtRocket::kAllFigureViews)
    {
        for (const CaliperMode mode : {CaliperMode::VERTICAL, CaliperMode::HORIZONTAL})
        {
            const Targets actual = identityTargets(component, view, mode);
            if (snapTargetLines(actual) !=
                snapTargetLines(expectedProviderTargets(kind, component, view, mode)))
            {
                return ::testing::AssertionFailure() << "another provider's targets";
            }
            if (actual.empty() != assembly)
            {
                return ::testing::AssertionFailure() << actual.size() << " targets";
            }
        }
    }
    return ::testing::AssertionSuccess();
}

TEST(CaliperSnapRegistry, EveryKindGetsTheProviderJavasClassWalkFinds)
{
    for (const ComponentKind kind : QtRocket::kAllComponentKinds)
    {
        if (kind == ComponentKind::ROCKET)
        {
            const Rocket rocket;
            EXPECT_TRUE(dispatchedAsJava(kind, rocket));
            continue;
        }
        const std::unique_ptr<RocketComponent> component =
            ComponentFactory::createWithBuiltinMaterials(kind);
        EXPECT_TRUE(dispatchedAsJava(kind, *component)) << QtRocket::className(kind);
    }
}

TEST(CaliperSnapRegistry, ATubeFinSetIsNotTakenForACoaxialTube)
{
    // TubeFinSet is a Tube, so Coaxial, but its own provider comes first in Java's class walk:
    // its rectangle is about the tube fin's centre (0, R, 0), not the component's origin.
    TubeFinSet tubeFinSet;
    tubeFinSet.setOuterRadius(0.01);
    tubeFinSet.setLength(0.05);
    const Targets targets = identityTargets(tubeFinSet, FigureView::SIDE, CaliperMode::HORIZONTAL);
    ASSERT_EQ(targets.size(), 2U);
    EXPECT_EQ(targets[0].getDescription(), "Top edge");
    EXPECT_EQ(targets[0].getSnapValue(CaliperMode::HORIZONTAL, FigureView::SIDE), 0.02);
    EXPECT_EQ(targets[1].getSnapValue(CaliperMode::HORIZONTAL, FigureView::SIDE), 0.0);
    // Coaxial's would be about the origin.
    const Targets asCoaxial = QtRocket::CoaxialSnapProvider::getSnapTargets(
        tubeFinSet, FigureView::SIDE, CaliperMode::HORIZONTAL, Transformation::kIdentity);
    ASSERT_EQ(asCoaxial.size(), 2U);
    EXPECT_EQ(asCoaxial[0].getSnapValue(CaliperMode::HORIZONTAL, FigureView::SIDE), 0.01);
}

/// The targets figureSnapTargets() should give: the registry's targets of every visible
/// component's instances in tree order (the active instances), each with figureRotation(view,
/// rotation).applyTransformation(context.transform).
[[nodiscard]] Targets expectedFigureTargets(const FlightConfiguration& config, FigureView view,
                                            double rotation, CaliperMode caliperMode)
{
    Targets expected;
    for (const auto& [component, contexts] : config.getActiveInstances())
    {
        if (!component->isVisible())
        {
            continue;
        }
        for (const QtRocket::InstanceContext& context : contexts)
        {
            const Transformation t =
                QtRocket::figureRotation(view, rotation).applyTransformation(context.transform);
            for (CaliperSnapTarget& target :
                 CaliperSnapRegistry::getSnapTargets(*component, view, caliperMode, t))
            {
                expected.push_back(std::move(target));
            }
        }
    }
    return expected;
}

/// Success when figureSnapTargets() of @p config at @p rotation gives expectedFigureTargets() in
/// every view and caliper mode, and some targets.
[[nodiscard]] ::testing::AssertionResult figureTargetsInTreeOrder(const FlightConfiguration& config,
                                                                  double rotation)
{
    for (const FigureView view : QtRocket::kAllFigureViews)
    {
        for (const CaliperMode mode : {CaliperMode::VERTICAL, CaliperMode::HORIZONTAL})
        {
            const Targets targets =
                CaliperSnapRegistry::figureSnapTargets(config, view, rotation, mode);
            if (targets.empty() ||
                snapTargetLines(targets) !=
                    snapTargetLines(expectedFigureTargets(config, view, rotation, mode)))
            {
                return ::testing::AssertionFailure()
                       << QtRocket::figureViewName(view) << " " << caliperModeName(mode);
            }
        }
    }
    return ::testing::AssertionSuccess();
}

TEST(CaliperSnapRegistry, TheFiguresTargetsComeInTreeOrder)
{
    // Ties go to the first target (CaliperSnapSearch), so the order is the components' tree
    // order, each component's instances in order (the fin set's three fins), each instance's
    // targets in its provider's order.
    const TestEstesAlphaIII    alpha;
    const FlightConfiguration& config = alpha.rocket->getSelectedConfiguration();
    EXPECT_TRUE(figureTargetsInTreeOrder(config, 0.3));
    const Targets side =
        CaliperSnapRegistry::figureSnapTargets(config, FigureView::SIDE, 0, CaliperMode::VERTICAL);
    ASSERT_FALSE(side.empty());
    EXPECT_EQ(side.front().getComponentId(), alpha.nose->getId());
    EXPECT_EQ(side.front().getDescription(), "Fore end");
}

TEST(CaliperSnapRegistry, HiddenComponentsHaveNoTargets)
{
    // RocketFigure.getComponentTransformations skips a component that is not visible (the
    // painter does not draw it); its children keep theirs.
    const TestEstesAlphaIII    alpha;
    const FlightConfiguration& config = alpha.rocket->getSelectedConfiguration();
    const Targets              shown =
        CaliperSnapRegistry::figureSnapTargets(config, FigureView::SIDE, 0, CaliperMode::VERTICAL);
    alpha.body->setVisible(false);
    const Targets hidden =
        CaliperSnapRegistry::figureSnapTargets(config, FigureView::SIDE, 0, CaliperMode::VERTICAL);
    EXPECT_EQ(hidden.size(), shown.size() - 2);
    for (const CaliperSnapTarget& target : hidden)
    {
        EXPECT_NE(target.getComponentId(), alpha.body->getId());
    }
    EXPECT_EQ(snapTargetLines(hidden), snapTargetLines(expectedFigureTargets(
                                           config, FigureView::SIDE, 0, CaliperMode::VERTICAL)));
}

TEST(CaliperSnapRegistry, TheCentersOfGravityAndPressureComeLast)
{
    const TestEstesAlphaIII    alpha;
    const FlightConfiguration& config = alpha.rocket->getSelectedConfiguration();
    const Targets              components =
        CaliperSnapRegistry::figureSnapTargets(config, FigureView::SIDE, 0, CaliperMode::VERTICAL);
    const Targets withCarets = CaliperSnapRegistry::figureSnapTargets(
        config, FigureView::SIDE, 0, CaliperMode::VERTICAL, Point2D{0.2, 0.001}, Point2D{0.25, 0});
    ASSERT_EQ(withCarets.size(), components.size() + 2);

    const CaliperSnapTarget& cg = withCarets[withCarets.size() - 2];
    EXPECT_EQ(cg.getType(), SnapType::POINT);
    EXPECT_EQ(cg.getOrientation(), CaliperMode::BOTH);
    EXPECT_EQ(cg.getDescription(), "Center of Gravity");
    EXPECT_EQ(cg.getComponentId(), alpha.rocket->getId());
    EXPECT_TRUE(cg.getPosition().exactlyEquals(Coordinate{0.2, 0.001, 0}));
    const CaliperSnapTarget& cp = withCarets.back();
    EXPECT_EQ(cp.getDescription(), "Center of Pressure");
    EXPECT_EQ(cp.getComponentId(), alpha.rocket->getId());
    EXPECT_TRUE(cp.getPosition().exactlyEquals(Coordinate{0.25, 0, 0}));

    // The top view has them too; a NaN coordinate leaves one out.
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    const Targets    top  = CaliperSnapRegistry::figureSnapTargets(
        config, FigureView::TOP, 0, CaliperMode::HORIZONTAL, Point2D{0.2, kNaN}, Point2D{0.25, 0});
    ASSERT_FALSE(top.empty());
    EXPECT_EQ(top.back().getDescription(), "Center of Pressure");
    EXPECT_NE(top[top.size() - 2].getDescription(), "Center of Gravity");
}

TEST(CaliperSnapRegistry, TheBackViewHasNoCentersOfGravityOrPressure)
{
    // CG and CP are positions of the side views only.
    const TestEstesAlphaIII    alpha;
    const FlightConfiguration& config = alpha.rocket->getSelectedConfiguration();
    EXPECT_EQ(
        snapTargetLines(CaliperSnapRegistry::figureSnapTargets(
            config, FigureView::BACK, 0, CaliperMode::VERTICAL, Point2D{0.2, 0}, Point2D{0.25, 0})),
        snapTargetLines(CaliperSnapRegistry::figureSnapTargets(config, FigureView::BACK, 0,
                                                               CaliperMode::VERTICAL)));
}

}  // namespace
