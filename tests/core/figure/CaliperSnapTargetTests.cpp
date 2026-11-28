#include "QtRocket/figure/CaliperSnapTarget.h"

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Uuid.h"

namespace
{

using QtRocket::CaliperMode;
using QtRocket::CaliperSnapTarget;
using QtRocket::Coordinate;
using QtRocket::FigureView;
using QtRocket::Uuid;
using SnapType = QtRocket::CaliperSnapTarget::SnapType;

/// An id for the targets of these tests.
constexpr Uuid kComponent{0x0123456789abcdefU, 0xfedcba9876543210U};

/// A point target at @p position for calipers of @p orientation.
[[nodiscard]] CaliperSnapTarget pointAt(const Coordinate& position,
                                        CaliperMode       orientation = CaliperMode::BOTH)
{
    return CaliperSnapTarget{position, orientation, kComponent, "point"};
}

/// A line target from @p start to @p end for calipers of @p orientation.
[[nodiscard]] CaliperSnapTarget lineFrom(const Coordinate& start, const Coordinate& end,
                                         CaliperMode orientation = CaliperMode::VERTICAL)
{
    return CaliperSnapTarget{start, end, orientation, kComponent, "line"};
}

TEST(CaliperSnapTarget, APointTargetHasNoLine)
{
    const CaliperSnapTarget target{Coordinate{0.1, 0.2, 0.3}, CaliperMode::HORIZONTAL, kComponent,
                                   "Fore end top"};
    EXPECT_EQ(target.getType(), SnapType::POINT);
    EXPECT_EQ(target.getOrientation(), CaliperMode::HORIZONTAL);
    EXPECT_TRUE(target.getPosition().exactlyEquals(Coordinate{0.1, 0.2, 0.3}));
    EXPECT_EQ(target.getComponentId(), kComponent);
    EXPECT_EQ(target.getDescription(), "Fore end top");
    EXPECT_FALSE(target.getLineStart().has_value());
    EXPECT_FALSE(target.getLineEnd().has_value());
}

TEST(CaliperSnapTarget, ALineTargetsPositionIsItsMidpoint)
{
    const CaliperSnapTarget target{Coordinate{0.1, -0.0125, 0.3}, Coordinate{0.2, 0.0125, 0.5},
                                   CaliperMode::VERTICAL, kComponent, "Aft end"};
    EXPECT_EQ(target.getType(), SnapType::LINE);
    EXPECT_TRUE(target.getLineStart()
                    .value_or(Coordinate::kNaN)
                    .exactlyEquals(Coordinate{0.1, -0.0125, 0.3}));
    EXPECT_TRUE(
        target.getLineEnd().value_or(Coordinate::kNaN).exactlyEquals(Coordinate{0.2, 0.0125, 0.5}));
    // (start + end) / 2.0 of each coordinate, the weight 0.
    EXPECT_TRUE(target.getPosition().exactlyEquals(
        Coordinate{(0.1 + 0.2) / 2.0, (-0.0125 + 0.0125) / 2.0, (0.3 + 0.5) / 2.0}));
}

TEST(CaliperSnapTarget, BothTargetsServeVerticalAndHorizontalCalipers)
{
    // CaliperSnapTarget.isCompatibleWith: a BOTH target serves both kinds of calipers, but no
    // caliper mode BOTH; any other target only its own kind.
    const CaliperSnapTarget both = pointAt(Coordinate{}, CaliperMode::BOTH);
    EXPECT_TRUE(both.isCompatibleWith(CaliperMode::VERTICAL));
    EXPECT_TRUE(both.isCompatibleWith(CaliperMode::HORIZONTAL));
    EXPECT_FALSE(both.isCompatibleWith(CaliperMode::BOTH));

    const CaliperSnapTarget vertical = pointAt(Coordinate{}, CaliperMode::VERTICAL);
    EXPECT_TRUE(vertical.isCompatibleWith(CaliperMode::VERTICAL));
    EXPECT_FALSE(vertical.isCompatibleWith(CaliperMode::HORIZONTAL));
    EXPECT_FALSE(vertical.isCompatibleWith(CaliperMode::BOTH));

    const CaliperSnapTarget horizontal =
        lineFrom(Coordinate{}, Coordinate{1, 0, 0}, CaliperMode::HORIZONTAL);
    EXPECT_FALSE(horizontal.isCompatibleWith(CaliperMode::VERTICAL));
    EXPECT_TRUE(horizontal.isCompatibleWith(CaliperMode::HORIZONTAL));
    EXPECT_FALSE(horizontal.isCompatibleWith(CaliperMode::BOTH));
}

TEST(CaliperSnapTarget, APointsDistanceIsMeasuredInTheViewPlane)
{
    // (x, y) in the side and top views, (z, y) in the back view: the other coordinate is ignored.
    const CaliperSnapTarget target = pointAt(Coordinate{3, 4, 100});
    EXPECT_EQ(target.getDistanceToPoint(Coordinate{0, 0, -7}, FigureView::SIDE), 5.0);
    EXPECT_EQ(target.getDistanceToPoint(Coordinate{0, 0, 0}, FigureView::TOP), 5.0);
    EXPECT_EQ(target.getDistanceToPoint(Coordinate{-50, 0, 103}, FigureView::BACK), 5.0);
    EXPECT_EQ(target.getDistanceToPoint(Coordinate{3, 4, 0}, FigureView::SIDE), 0.0);
}

TEST(CaliperSnapTarget, ALinesDistanceIsToTheNearestPointOfTheSegment)
{
    const CaliperSnapTarget side = lineFrom(Coordinate{0, 0, 9}, Coordinate{0, 10, 9});
    // Beside the segment: the perpendicular distance.
    EXPECT_EQ(side.getDistanceToPoint(Coordinate{3, 5, 0}, FigureView::SIDE), 3.0);
    // Beyond either end: the distance to that end (t clamped to [0, 1]).
    EXPECT_EQ(side.getDistanceToPoint(Coordinate{0, 14, 0}, FigureView::SIDE), 4.0);
    EXPECT_EQ(side.getDistanceToPoint(Coordinate{-3, -4, 0}, FigureView::SIDE), 5.0);

    // The back view measures in (z, y).
    const CaliperSnapTarget back =
        lineFrom(Coordinate{7, 0, 0}, Coordinate{-7, 0, 10}, CaliperMode::HORIZONTAL);
    EXPECT_EQ(back.getDistanceToPoint(Coordinate{0, 3, 5}, FigureView::BACK), 3.0);
    EXPECT_EQ(back.getDistanceToPoint(Coordinate{0, 4, 13}, FigureView::BACK), 5.0);
}

TEST(CaliperSnapTarget, AVeryShortLineCountsAsItsStartPoint)
{
    // A segment whose squared length is below 1e-10 (shorter than 1e-5 m) is a point: its start.
    const CaliperSnapTarget shortLine = lineFrom(Coordinate{0, 0, 0}, Coordinate{0, 9e-6, 0});
    EXPECT_EQ(shortLine.getDistanceToPoint(Coordinate{3, 4, 0}, FigureView::SIDE), 5.0);
    // A longer one measures to the segment: (3, 4) lies 3 beside it.
    const CaliperSnapTarget longer = lineFrom(Coordinate{0, 0, 0}, Coordinate{0, 8, 0});
    EXPECT_EQ(longer.getDistanceToPoint(Coordinate{3, 4, 0}, FigureView::SIDE), 3.0);
}

TEST(CaliperSnapTarget, TheSnapValueIsTheMovedCoordinate)
{
    // VERTICAL calipers take x, or z in the back view; any other mode y. A line gives its
    // start's (a vertical line has a constant x, a horizontal one a constant y), a point its
    // position's.
    const CaliperSnapTarget line = lineFrom(Coordinate{1, 2, 3}, Coordinate{4, 5, 6});
    EXPECT_EQ(line.getSnapValue(CaliperMode::VERTICAL, FigureView::SIDE), 1.0);
    EXPECT_EQ(line.getSnapValue(CaliperMode::VERTICAL, FigureView::TOP), 1.0);
    EXPECT_EQ(line.getSnapValue(CaliperMode::VERTICAL, FigureView::BACK), 3.0);
    EXPECT_EQ(line.getSnapValue(CaliperMode::HORIZONTAL, FigureView::SIDE), 2.0);
    EXPECT_EQ(line.getSnapValue(CaliperMode::HORIZONTAL, FigureView::BACK), 2.0);
    EXPECT_EQ(line.getSnapValue(CaliperMode::BOTH, FigureView::SIDE), 2.0);

    const CaliperSnapTarget point = pointAt(Coordinate{7, 8, 9});
    EXPECT_EQ(point.getSnapValue(CaliperMode::VERTICAL, FigureView::SIDE), 7.0);
    EXPECT_EQ(point.getSnapValue(CaliperMode::VERTICAL, FigureView::BACK), 9.0);
    EXPECT_EQ(point.getSnapValue(CaliperMode::HORIZONTAL, FigureView::TOP), 8.0);
}

TEST(CaliperSnapTarget, ToStringNamesTypeOrientationDescriptionAndCoordinates)
{
    EXPECT_EQ(
        CaliperSnapTarget(Coordinate{0.1, 0.25, 0}, CaliperMode::BOTH, kComponent, "Fin point 0")
            .toString(),
        "POINT BOTH [Fin point 0] (0.1,0.25,0)");
    EXPECT_EQ(lineFrom(Coordinate{0.1, -0.0125, 0}, Coordinate{0.1, 0.0125, 0}).toString(),
              "LINE VERTICAL [line] (0.1,-0.0125,0)-(0.1,0.0125,0)");
}

}  // namespace
