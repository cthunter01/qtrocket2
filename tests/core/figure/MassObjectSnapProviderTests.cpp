#include "QtRocket/figure/MassObjectSnapProvider.h"

#include <cmath>
#include <numbers>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/Parachute.h"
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
using QtRocket::MassComponent;
using QtRocket::Parachute;
using QtRocket::Transformation;
using QtRocket::Test::isSnapLine;
using QtRocket::Test::isSnapPoint;
using QtRocket::Test::snapDescriptions;
using QtRocket::Test::snapTargetLines;
using Targets = std::vector<CaliperSnapTarget>;

namespace MassObjectSnapProvider = QtRocket::MassObjectSnapProvider;

/// Where the mass objects of these tests are put: 0.15 m aft.
constexpr Transformation kAt = Transformation::translation(0.15, 0, 0);

/// The transformed axis position of a mass object at radial position @p rp in direction @p phi:
/// kAt.transform((0, rp cos(phi), rp sin(phi))), as MassComponentShapes computes it.
[[nodiscard]] Coordinate renderPositionAt(double rp, double phi)
{
    return kAt.transform(Coordinate{0, rp * std::cos(phi), rp * std::sin(phi)});
}

TEST(MassObjectSnapProvider, TheSideViewHasTheStraightPartsOfTheRoundedRectangle)
{
    // Length 0.05 m, radius 0.01 m: the corners' arc is min(0.05, 0.02) * 0.7, half of it at each
    // end of every edge.
    MassComponent mass{0.05, 0.01, 0.1};
    mass.setRadialPosition(0.005);
    mass.setRadialDirection(std::numbers::pi / 2);
    const Coordinate p       = renderPositionAt(0.005, std::numbers::pi / 2);
    const double     halfArc = (0.02 * 0.7) / 2.0;
    const double     y0      = p.y - 0.01;

    const Targets horizontal = MassObjectSnapProvider::getSnapTargets(mass, FigureView::SIDE,
                                                                      CaliperMode::HORIZONTAL, kAt);
    ASSERT_EQ(horizontal.size(), 2U);
    // Java's names: "Top edge" is the lower one.
    EXPECT_TRUE(isSnapLine(horizontal[0], CaliperMode::HORIZONTAL, "Top edge",
                           Coordinate{p.x + halfArc, y0, p.z},
                           Coordinate{p.x + 0.05 - halfArc, y0, p.z}));
    EXPECT_TRUE(isSnapLine(horizontal[1], CaliperMode::HORIZONTAL, "Bottom edge",
                           Coordinate{p.x + halfArc, y0 + (2 * 0.01), p.z},
                           Coordinate{p.x + 0.05 - halfArc, y0 + (2 * 0.01), p.z}));

    const Targets vertical =
        MassObjectSnapProvider::getSnapTargets(mass, FigureView::SIDE, CaliperMode::VERTICAL, kAt);
    ASSERT_EQ(vertical.size(), 2U);
    EXPECT_TRUE(isSnapLine(vertical[0], CaliperMode::VERTICAL, "Left edge",
                           Coordinate{p.x, y0 + halfArc, p.z},
                           Coordinate{p.x, y0 + (2 * 0.01) - halfArc, p.z}));
    EXPECT_TRUE(isSnapLine(vertical[1], CaliperMode::VERTICAL, "Right edge",
                           Coordinate{p.x + 0.05, y0 + halfArc, p.z},
                           Coordinate{p.x + 0.05, y0 + (2 * 0.01) - halfArc, p.z}));
}

TEST(MassObjectSnapProvider, BothModeGetsEveryEdge)
{
    const Parachute chute;
    EXPECT_EQ(snapDescriptions(MassObjectSnapProvider::getSnapTargets(
                  chute, FigureView::TOP, CaliperMode::BOTH, Transformation::kIdentity)),
              (std::vector<std::string>{"Top edge", "Bottom edge", "Left edge", "Right edge"}));
}

TEST(MassObjectSnapProvider, TheBackViewHasTheCirclesFourPoints)
{
    MassComponent mass{0.05, 0.01, 0.1};
    mass.setRadialPosition(0.005);
    mass.setRadialDirection(std::numbers::pi / 3);
    const Coordinate p = renderPositionAt(0.005, std::numbers::pi / 3);
    const Targets    targets =
        MassObjectSnapProvider::getSnapTargets(mass, FigureView::BACK, CaliperMode::VERTICAL, kAt);
    ASSERT_EQ(targets.size(), 4U);
    EXPECT_TRUE(
        isSnapPoint(targets[0], CaliperMode::BOTH, "Top", Coordinate{p.x, p.y + 0.01, p.z}));
    EXPECT_TRUE(
        isSnapPoint(targets[1], CaliperMode::BOTH, "Bottom", Coordinate{p.x, p.y - 0.01, p.z}));
    EXPECT_TRUE(
        isSnapPoint(targets[2], CaliperMode::BOTH, "Left", Coordinate{p.x, p.y, p.z - 0.01}));
    EXPECT_TRUE(
        isSnapPoint(targets[3], CaliperMode::BOTH, "Right", Coordinate{p.x, p.y, p.z + 0.01}));
    // Whatever the mode.
    EXPECT_EQ(snapTargetLines(MassObjectSnapProvider::getSnapTargets(mass, FigureView::BACK,
                                                                     CaliperMode::HORIZONTAL, kAt)),
              snapTargetLines(targets));
}

TEST(MassObjectSnapProvider, OtherComponentsHaveNone)
{
    // Java's instanceof check: no targets for a component that is not a MassObject.
    const BodyTube body{0.3, 0.0125};
    EXPECT_TRUE(
        MassObjectSnapProvider::getSnapTargets(body, FigureView::SIDE, CaliperMode::VERTICAL, kAt)
            .empty());
}

}  // namespace
