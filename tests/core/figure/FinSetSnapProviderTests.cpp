#include "QtRocket/figure/FinSetSnapProvider.h"

#include <cstddef>
#include <format>
#include <numbers>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Transformation.h"
#include "figure/CaliperSnapTestSupport.h"
#include "figure/FigureTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::CaliperMode;
using QtRocket::CaliperSnapTarget;
using QtRocket::Coordinate;
using QtRocket::EllipticalFinSet;
using QtRocket::FigureView;
using QtRocket::FreeformFinSet;
using QtRocket::Transformation;
using QtRocket::TrapezoidFinSet;
using QtRocket::Test::isSnapLine;
using QtRocket::Test::isSnapPoint;
using QtRocket::Test::kTranscendentalTolerance;
using QtRocket::Test::snapDescriptions;
using QtRocket::Test::snapTargetLines;
using Targets = std::vector<CaliperSnapTarget>;

namespace FinSetSnapProvider = QtRocket::FinSetSnapProvider;

/// Success when @p targets begin with "Fin point i" for every point of @p points, BOTH points at
/// the points transformed by @p t (within @p tolerance).
[[nodiscard]] ::testing::AssertionResult finPointsAt(const Targets&                 targets,
                                                     const std::vector<Coordinate>& points,
                                                     const Transformation& t, double tolerance = 0)
{
    if (targets.size() < points.size())
    {
        return ::testing::AssertionFailure() << targets.size() << " targets";
    }
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const ::testing::AssertionResult result =
            isSnapPoint(targets[i], CaliperMode::BOTH, std::format("Fin point {}", i),
                        t.transform(points[i]), tolerance);
        if (!result)
        {
            return result;
        }
    }
    return ::testing::AssertionSuccess();
}

/// The index of the first fin point of the greatest y.
[[nodiscard]] std::size_t tipIndex(const std::vector<Coordinate>& points)
{
    std::size_t tip = 0;
    for (std::size_t i = 1; i < points.size(); ++i)
    {
        if (points[i].y > points[tip].y)
        {
            tip = i;
        }
    }
    return tip;
}

TEST(FinSetSnapProvider, ATrapezoidFinsPointsAreTargetsInEitherMode)
{
    const TrapezoidFinSet         fins{3, 0.1, 0.05, 0.02, 0.05};
    const std::vector<Coordinate> points = fins.getFinPoints();
    ASSERT_EQ(points.size(), 4U);
    const Transformation t = Transformation::translation(0.3, 0.0125, 0);

    const Targets vertical =
        FinSetSnapProvider::getSnapTargets(fins, FigureView::SIDE, CaliperMode::VERTICAL, t);
    EXPECT_EQ(vertical.size(), 4U);
    EXPECT_TRUE(finPointsAt(vertical, points, t));

    // An uncanted trapezoid fin adds its root and tip chords in HORIZONTAL mode.
    const Targets horizontal =
        FinSetSnapProvider::getSnapTargets(fins, FigureView::SIDE, CaliperMode::HORIZONTAL, t);
    ASSERT_EQ(horizontal.size(), 6U);
    EXPECT_TRUE(finPointsAt(horizontal, points, t));
    EXPECT_TRUE(isSnapLine(horizontal[4], CaliperMode::HORIZONTAL, "Root chord",
                           t.transform(points[0]), t.transform(points[3])));
    EXPECT_TRUE(isSnapLine(horizontal[5], CaliperMode::HORIZONTAL, "Tip chord",
                           t.transform(points[1]), t.transform(points[2])));
}

TEST(FinSetSnapProvider, ACantedFinHasItsRotatedPointsAndNoChords)
{
    // The points go through the cant rotation first, as FinSetShapes draws them.
    TrapezoidFinSet fins{3, 0.1, 0.05, 0.02, 0.05};
    fins.setCantAngle(0.05);
    const std::vector<Coordinate> points = fins.getFinPoints();
    const Transformation          t      = Transformation::translation(0.3, 0.0125, 0);
    const Transformation          canted = t.applyTransformation(fins.getCantRotation());

    const Targets horizontal =
        FinSetSnapProvider::getSnapTargets(fins, FigureView::SIDE, CaliperMode::HORIZONTAL, t);
    EXPECT_EQ(horizontal.size(), 4U);
    EXPECT_TRUE(finPointsAt(horizontal, points, canted));

    // From behind only an uncanted fin has targets.
    EXPECT_TRUE(FinSetSnapProvider::getSnapTargets(fins, FigureView::BACK, CaliperMode::VERTICAL, t)
                    .empty());
}

TEST(FinSetSnapProvider, AnEllipticalFinHasItsStartEndAndTop)
{
    const EllipticalFinSet        fins;
    const std::vector<Coordinate> points = fins.getFinPoints();
    ASSERT_GT(points.size(), 3U);
    const Transformation t = Transformation::translation(0.3, 0.0125, 0);

    const Targets targets =
        FinSetSnapProvider::getSnapTargets(fins, FigureView::SIDE, CaliperMode::HORIZONTAL, t);
    ASSERT_EQ(targets.size(), 3U);
    EXPECT_TRUE(isSnapPoint(targets[0], CaliperMode::BOTH, "Fin start", t.transform(points[0])));
    EXPECT_TRUE(isSnapPoint(targets[1], CaliperMode::BOTH, "Fin end", t.transform(points.back())));
    EXPECT_TRUE(isSnapPoint(targets[2], CaliperMode::BOTH, "Fin top",
                            t.transform(points[tipIndex(points)])));
}

/// Success when the "Fin top" of @p fins, turned @p angle about the axis (a fin of its set at that
/// angle) 0.3 m aft, is its tip, which lies below the axis for these angles (Java's "Fin top"
/// would be the root's start, (0.3, 0, 0)).
[[nodiscard]] ::testing::AssertionResult topIsTheTipBelowTheAxis(const EllipticalFinSet& fins,
                                                                 double                  angle)
{
    const std::vector<Coordinate> points = fins.getFinPoints();
    const Transformation          t =
        Transformation::translation(0.3, 0, 0).applyTransformation(Transformation::rotateX(angle));
    const Targets targets =
        FinSetSnapProvider::getSnapTargets(fins, FigureView::SIDE, CaliperMode::VERTICAL, t);
    if (targets.size() != 3)
    {
        return ::testing::AssertionFailure() << targets.size() << " targets";
    }
    const ::testing::AssertionResult top = isSnapPoint(targets[2], CaliperMode::BOTH, "Fin top",
                                                       t.transform(points[tipIndex(points)]));
    if (!top)
    {
        return top;
    }
    if (targets[2].getPosition().y >= -0.001)
    {
        return ::testing::AssertionFailure() << targets[2].toString() << " is not below the axis";
    }
    return ::testing::AssertionSuccess();
}

TEST(FinSetSnapProvider, AnEllipticalFinsTopIsItsTipWhereverItPoints)
{
    // OpenRocket bug 87, fixed: Java took the transformed point of the greatest figure y, the
    // root's first point for a fin pointing down (a fin set's fins at 120 and 240 degrees, the
    // example "Clustered motors"), so the tip was no target. The top is the tip of the fin.
    const EllipticalFinSet        fins;
    const std::vector<Coordinate> points = fins.getFinPoints();
    const std::size_t             tip    = tipIndex(points);
    ASSERT_NE(tip, 0U);
    EXPECT_TRUE(topIsTheTipBelowTheAxis(fins, 2 * std::numbers::pi / 3));
    EXPECT_TRUE(topIsTheTipBelowTheAxis(fins, 4 * std::numbers::pi / 3));
    EXPECT_TRUE(topIsTheTipBelowTheAxis(fins, std::numbers::pi));

    // The top view turns every fin a further quarter: the top is still the tip.
    const Transformation top = QtRocket::figureRotation(FigureView::TOP, 0);
    const Targets        targets =
        FinSetSnapProvider::getSnapTargets(fins, FigureView::TOP, CaliperMode::VERTICAL, top);
    ASSERT_EQ(targets.size(), 3U);
    EXPECT_TRUE(isSnapPoint(targets[2], CaliperMode::BOTH, "Fin top", top.transform(points[tip]),
                            kTranscendentalTolerance));
}

TEST(FinSetSnapProvider, AFreeformFinsPointsAreAllTargets)
{
    FreeformFinSet                fins;
    const std::vector<Coordinate> outline{Coordinate{0, 0}, Coordinate{0.02, 0.04},
                                          Coordinate{0.07, 0.04}, Coordinate{0.09, 0}};
    fins.setPoints(outline);
    const std::vector<Coordinate> points = fins.getFinPoints();
    for (const CaliperMode mode : {CaliperMode::VERTICAL, CaliperMode::HORIZONTAL})
    {
        const Targets targets = FinSetSnapProvider::getSnapTargets(fins, FigureView::SIDE, mode,
                                                                   Transformation::kIdentity);
        EXPECT_EQ(targets.size(), points.size());
        EXPECT_TRUE(finPointsAt(targets, points, Transformation::kIdentity));
    }
}

TEST(FinSetSnapProvider, TheBackViewHasTheCornersOfAnUncantedFin)
{
    // The rectangle (0, 0, -+t/2) to (0, span, +-t/2), moved by the smallest fin point y (0 for
    // a fin set off a body), whatever the mode.
    TrapezoidFinSet fins{3, 0.1, 0.05, 0.02, 0.05};
    fins.setThickness(0.004);
    const Transformation t    = Transformation::translation(0.3, 0.0125, 0);
    const double         span = fins.getSpan();
    const Targets        targets =
        FinSetSnapProvider::getSnapTargets(fins, FigureView::BACK, CaliperMode::VERTICAL, t);
    ASSERT_EQ(targets.size(), 4U);
    EXPECT_TRUE(isSnapPoint(targets[0], CaliperMode::BOTH, "Bottom left",
                            t.transform(Coordinate{0, 0, -0.002})));
    EXPECT_TRUE(isSnapPoint(targets[1], CaliperMode::BOTH, "Bottom right",
                            t.transform(Coordinate{0, 0, 0.002})));
    EXPECT_TRUE(isSnapPoint(targets[2], CaliperMode::BOTH, "Top right",
                            t.transform(Coordinate{0, span, 0.002})));
    EXPECT_TRUE(isSnapPoint(targets[3], CaliperMode::BOTH, "Top left",
                            t.transform(Coordinate{0, span, -0.002})));
    EXPECT_EQ(snapTargetLines(FinSetSnapProvider::getSnapTargets(fins, FigureView::BACK,
                                                                 CaliperMode::HORIZONTAL, t)),
              snapTargetLines(targets));
}

TEST(FinSetSnapProvider, OtherComponentsHaveNone)
{
    // Java's instanceof check: no targets for a component that is not a FinSet.
    const BodyTube body{0.3, 0.0125};
    EXPECT_TRUE(FinSetSnapProvider::getSnapTargets(body, FigureView::SIDE, CaliperMode::VERTICAL,
                                                   Transformation::kIdentity)
                    .empty());
    EXPECT_EQ(snapDescriptions(FinSetSnapProvider::getSnapTargets(
                  body, FigureView::BACK, CaliperMode::VERTICAL, Transformation::kIdentity)),
              std::vector<std::string>{});
}

}  // namespace
