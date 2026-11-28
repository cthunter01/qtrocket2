#include "QtRocket/figure/CaliperSnapSearch.h"

#include <cstddef>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/Uuid.h"

namespace
{

using QtRocket::CaliperMode;
using QtRocket::CaliperSnapTarget;
using QtRocket::Coordinate;
using QtRocket::FigureView;
using QtRocket::Point2D;
using QtRocket::Uuid;
using Targets = std::vector<CaliperSnapTarget>;

namespace CaliperSnapSearch = QtRocket::CaliperSnapSearch;

constexpr Uuid kFirst{1, 1};
constexpr Uuid kSecond{2, 2};

/// Two coinciding vertical edges (a nose cone's aft end and the body tube's front), a horizontal
/// edge and a BOTH point, in that order.
[[nodiscard]] Targets sampleTargets()
{
    return {
        CaliperSnapTarget{Coordinate{0.1, -0.0125, 0}, Coordinate{0.1, 0.0125, 0},
                          CaliperMode::VERTICAL, kFirst, "Aft end"},
        CaliperSnapTarget{Coordinate{0.1, -0.0125, 0}, Coordinate{0.1, 0.0125, 0},
                          CaliperMode::VERTICAL, kSecond, "Left edge"},
        CaliperSnapTarget{Coordinate{0.1, 0.0125, 0}, Coordinate{0.4, 0.0125, 0},
                          CaliperMode::HORIZONTAL, kSecond, "Top edge"},
        CaliperSnapTarget{Coordinate{0.3, 0.04, 0.02}, CaliperMode::BOTH, kSecond, "Fin point 1"}};
}

TEST(CaliperSnapSearch, TheNearestCompatibleTargetWithinTheToleranceIsFound)
{
    const Targets targets = sampleTargets();
    // Beside the two vertical edges: the first of the two equally near (tree order).
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTarget(targets, Point2D{0.102, 0}, FigureView::SIDE,
                                                       CaliperMode::VERTICAL, 0.005),
              std::optional<std::size_t>{0});
    // The horizontal edge serves HORIZONTAL calipers only.
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTarget(
                  targets, Point2D{0.2, 0.013}, FigureView::SIDE, CaliperMode::HORIZONTAL, 0.005),
              std::optional<std::size_t>{2});
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTarget(
                  targets, Point2D{0.2, 0.013}, FigureView::SIDE, CaliperMode::VERTICAL, 0.005),
              std::nullopt);
    // A BOTH point serves both.
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTarget(
                  targets, Point2D{0.3, 0.041}, FigureView::TOP, CaliperMode::VERTICAL, 0.005),
              std::optional<std::size_t>{3});
}

TEST(CaliperSnapSearch, TheToleranceIsStrict)
{
    // A point exactly 0.625 away ((0.375, 0.5), all binary fractions) is not within 0.625.
    const Targets targets{
        CaliperSnapTarget{Coordinate{0.5, 0.25, 0}, CaliperMode::BOTH, kFirst, "point"}};
    const Point2D atDistance{0.5 + 0.375, 0.25 + 0.5};  // 0.625 away
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTarget(targets, atDistance, FigureView::SIDE,
                                                       CaliperMode::HORIZONTAL, 0.625),
              std::nullopt);
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTarget(targets, atDistance, FigureView::SIDE,
                                                       CaliperMode::HORIZONTAL, 0.6251),
              std::optional<std::size_t>{0});
}

TEST(CaliperSnapSearch, TheBackViewSearchesInZAndY)
{
    // The view point's x is the model's z there.
    const Targets targets{CaliperSnapTarget{Coordinate{0.7, 0.01, -0.02}, CaliperMode::BOTH, kFirst,
                                            "Outer circle left"}};
    EXPECT_EQ(CaliperSnapSearch::viewPointCoordinate(FigureView::BACK, Point2D{-0.02, 0.01}).z,
              -0.02);
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTarget(
                  targets, Point2D{-0.02, 0.0101}, FigureView::BACK, CaliperMode::VERTICAL, 0.001),
              std::optional<std::size_t>{0});
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTarget(
                  targets, Point2D{0.7, 0.01}, FigureView::BACK, CaliperMode::VERTICAL, 0.001),
              std::nullopt);
}

TEST(CaliperSnapSearch, ADraggedCaliperSnapsByTheMovedCoordinateOnly)
{
    // getOneDimensionalDistance: a vertical caliper compares x (z in the back view), a
    // horizontal one y; the other coordinate does not count.
    const Targets targets = sampleTargets();
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTargetForCaliper(
                  targets, CaliperMode::VERTICAL, 0.105, 5.0, FigureView::SIDE, 0.01),
              std::optional<std::size_t>{0});
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTargetForCaliper(
                  targets, CaliperMode::HORIZONTAL, -3.0, 0.013, FigureView::SIDE, 0.01),
              std::optional<std::size_t>{2});
    // The fin point is 0.0075 from x = 0.3075, the edges 0.2075.
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTargetForCaliper(targets, CaliperMode::VERTICAL,
                                                                 0.3075, 0, FigureView::SIDE, 0.01),
              std::optional<std::size_t>{3});
    // In the back view the fin point's z (0.02) counts.
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTargetForCaliper(targets, CaliperMode::VERTICAL,
                                                                 0.021, 0, FigureView::BACK, 0.01),
              std::optional<std::size_t>{3});
    EXPECT_EQ(CaliperSnapSearch::findNearestSnapTargetForCaliper(targets, CaliperMode::VERTICAL,
                                                                 0.5, 0, FigureView::SIDE, 0.01),
              std::nullopt);
}

TEST(CaliperSnapSearch, TheOneDimensionalDistanceIsAbsolute)
{
    const CaliperSnapTarget target{Coordinate{0.25, 0.5, 0.125}, CaliperMode::BOTH, kFirst, "p"};
    EXPECT_EQ(CaliperSnapSearch::oneDimensionalDistance(target, Coordinate{0.5, 0, 0},
                                                        CaliperMode::VERTICAL, FigureView::SIDE),
              0.25);
    EXPECT_EQ(CaliperSnapSearch::oneDimensionalDistance(target, Coordinate{9, 0.25, 0},
                                                        CaliperMode::HORIZONTAL, FigureView::BACK),
              0.25);
    EXPECT_EQ(CaliperSnapSearch::oneDimensionalDistance(target, Coordinate{9, 9, 0},
                                                        CaliperMode::VERTICAL, FigureView::BACK),
              0.125);
}

TEST(CaliperSnapSearch, ThePixelTolerancesAreJavas)
{
    // CaliperManager's SNAP_PIXEL_TOLERANCE and SHIFT_DRAG_SNAP_PIXEL_TOLERANCE.
    EXPECT_EQ(CaliperSnapSearch::kSnapPixelTolerance, 8.0);
    EXPECT_EQ(CaliperSnapSearch::kShiftDragSnapPixelTolerance, 20.0);
}

}  // namespace
