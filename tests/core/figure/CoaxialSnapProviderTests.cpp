#include "QtRocket/figure/CoaxialSnapProvider.h"

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Transformation.h"
#include "figure/CaliperSnapTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::CaliperMode;
using QtRocket::CaliperSnapTarget;
using QtRocket::Coordinate;
using QtRocket::FigureView;
using QtRocket::InnerTube;
using QtRocket::LaunchLug;
using QtRocket::NoseCone;
using QtRocket::Rocket;
using QtRocket::Transformation;
using QtRocket::TransitionShape;
using QtRocket::Test::isSnapLine;
using QtRocket::Test::isSnapPoint;
using QtRocket::Test::snapDescriptions;
using QtRocket::Test::snapTargetLines;
using Targets = std::vector<CaliperSnapTarget>;

namespace CoaxialSnapProvider = QtRocket::CoaxialSnapProvider;

/// Where the components of these tests are put: 0.1 m aft.
constexpr Transformation kAt = Transformation::translation(0.1, 0, 0);

TEST(CoaxialSnapProvider, ATubesVerticalTargetsAreItsEnds)
{
    const BodyTube body{0.3, 0.0125};
    const Targets  targets =
        CoaxialSnapProvider::getSnapTargets(body, FigureView::SIDE, CaliperMode::VERTICAL, kAt);
    ASSERT_EQ(targets.size(), 2U);
    EXPECT_TRUE(isSnapLine(targets[0], CaliperMode::VERTICAL, "Left edge",
                           Coordinate{0.1, -0.0125, 0}, Coordinate{0.1, 0.0125, 0}));
    EXPECT_TRUE(isSnapLine(targets[1], CaliperMode::VERTICAL, "Right edge",
                           Coordinate{0.1 + 0.3, -0.0125, 0}, Coordinate{0.1 + 0.3, 0.0125, 0}));
}

TEST(CoaxialSnapProvider, ATubesHorizontalTargetsAreItsSides)
{
    // Every mode but VERTICAL gets the sides (Java's else branch), BOTH included.
    const BodyTube body{0.3, 0.0125};
    for (const CaliperMode mode : {CaliperMode::HORIZONTAL, CaliperMode::BOTH})
    {
        const Targets targets =
            CoaxialSnapProvider::getSnapTargets(body, FigureView::TOP, mode, kAt);
        ASSERT_EQ(targets.size(), 2U);
        EXPECT_TRUE(isSnapLine(targets[0], CaliperMode::HORIZONTAL, "Top edge",
                               Coordinate{0.1, 0.0125, 0}, Coordinate{0.1 + 0.3, 0.0125, 0}));
        EXPECT_TRUE(isSnapLine(targets[1], CaliperMode::HORIZONTAL, "Bottom edge",
                               Coordinate{0.1, -0.0125, 0}, Coordinate{0.1 + 0.3, -0.0125, 0}));
    }
}

TEST(CoaxialSnapProvider, TheBackViewHasTheOuterCirclesFourPoints)
{
    // The inner circle is not drawn from behind and has no targets (commented out in Java).
    InnerTube inner;
    inner.setOuterRadius(0.009);
    inner.setInnerRadius(0.008);
    const Targets targets =
        CoaxialSnapProvider::getSnapTargets(inner, FigureView::BACK, CaliperMode::VERTICAL, kAt);
    ASSERT_EQ(targets.size(), 4U);
    EXPECT_TRUE(isSnapPoint(targets[0], CaliperMode::BOTH, "Outer circle left",
                            Coordinate{0.1, 0, -0.009}));
    EXPECT_TRUE(isSnapPoint(targets[1], CaliperMode::BOTH, "Outer circle right",
                            Coordinate{0.1, 0, 0.009}));
    EXPECT_TRUE(
        isSnapPoint(targets[2], CaliperMode::BOTH, "Outer circle top", Coordinate{0.1, 0.009, 0}));
    EXPECT_TRUE(isSnapPoint(targets[3], CaliperMode::BOTH, "Outer circle bottom",
                            Coordinate{0.1, -0.009, 0}));
    // Whatever the mode.
    EXPECT_EQ(snapTargetLines(CoaxialSnapProvider::getSnapTargets(inner, FigureView::BACK,
                                                                  CaliperMode::HORIZONTAL, kAt)),
              snapTargetLines(targets));
}

TEST(CoaxialSnapProvider, AnOffAxisTubeIsMeasuredFromItsTransformedOrigin)
{
    // A launch lug turned about the axis: the rectangle stands at the transformed origin, its
    // radius added in the figure's y, as LaunchLugShapes draws it.
    LaunchLug lug;
    lug.setOuterRadius(0.0035);
    lug.setLength(0.035);
    const Transformation t =
        QtRocket::figureRotation(FigureView::SIDE, 0.4)
            .applyTransformation(Transformation::translation(0.25, 0.016, 0.004));
    const Coordinate c = t.transform(Coordinate::kZero);
    const Targets    targets =
        CoaxialSnapProvider::getSnapTargets(lug, FigureView::SIDE, CaliperMode::HORIZONTAL, t);
    ASSERT_EQ(targets.size(), 2U);
    EXPECT_TRUE(isSnapLine(targets[0], CaliperMode::HORIZONTAL, "Top edge",
                           Coordinate{c.x, c.y + 0.0035, c.z},
                           Coordinate{c.x + 0.035, c.y + 0.0035, c.z}));
    EXPECT_TRUE(isSnapLine(targets[1], CaliperMode::HORIZONTAL, "Bottom edge",
                           Coordinate{c.x, c.y - 0.0035, c.z},
                           Coordinate{c.x + 0.035, c.y - 0.0035, c.z}));
}

TEST(CoaxialSnapProvider, ComponentsThatAreNotCoaxialHaveNone)
{
    // Java's registry hands this provider every class it has no other provider for (it claims
    // RocketComponent), and the provider gives nothing to one that is not Coaxial.
    const NoseCone nose{TransitionShape::OGIVE, 0.1, 0.0125};
    const Rocket   rocket;
    for (const FigureView view : QtRocket::kAllFigureViews)
    {
        EXPECT_EQ(snapDescriptions(CoaxialSnapProvider::getSnapTargets(
                      nose, view, CaliperMode::VERTICAL, Transformation::kIdentity)),
                  std::vector<std::string>{});
        EXPECT_EQ(snapDescriptions(CoaxialSnapProvider::getSnapTargets(
                      rocket, view, CaliperMode::HORIZONTAL, Transformation::kIdentity)),
                  std::vector<std::string>{});
    }
}

}  // namespace
