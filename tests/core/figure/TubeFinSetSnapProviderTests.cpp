#include "QtRocket/figure/TubeFinSetSnapProvider.h"

#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/TubeFinSet.h"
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
using QtRocket::Transformation;
using QtRocket::TubeFinSet;
using QtRocket::Test::isSnapLine;
using QtRocket::Test::isSnapPoint;
using Targets = std::vector<CaliperSnapTarget>;

namespace TubeFinSetSnapProvider = QtRocket::TubeFinSetSnapProvider;

/// On a body tube of radius 0.0125 m, 0.2 m aft.
constexpr Transformation kAt = Transformation::translation(0.2, 0.0125, 0);

TEST(TubeFinSetSnapProvider, TheRectangleIsAboutTheTubeFinsCentre)
{
    // The centre is the transformation's image of (0, R, 0), as TubeFinSetShapes draws it.
    // A tube fin of radius 0.01 m and 0.05 m long.
    TubeFinSet tubeFin;
    tubeFin.setOuterRadius(0.01);
    tubeFin.setLength(0.05);
    const Coordinate c = kAt.transform(Coordinate{0, 0.01, 0});

    const Targets vertical = TubeFinSetSnapProvider::getSnapTargets(tubeFin, FigureView::SIDE,
                                                                    CaliperMode::VERTICAL, kAt);
    ASSERT_EQ(vertical.size(), 2U);
    EXPECT_TRUE(isSnapLine(vertical[0], CaliperMode::VERTICAL, "Left edge",
                           Coordinate{c.x, c.y - 0.01, 0}, Coordinate{c.x, c.y + 0.01, 0}));
    EXPECT_TRUE(isSnapLine(vertical[1], CaliperMode::VERTICAL, "Right edge",
                           Coordinate{c.x + 0.05, c.y - 0.01, 0},
                           Coordinate{c.x + 0.05, c.y + 0.01, 0}));

    const Targets horizontal = TubeFinSetSnapProvider::getSnapTargets(tubeFin, FigureView::SIDE,
                                                                      CaliperMode::HORIZONTAL, kAt);
    ASSERT_EQ(horizontal.size(), 2U);
    EXPECT_TRUE(isSnapLine(horizontal[0], CaliperMode::HORIZONTAL, "Top edge",
                           Coordinate{c.x, c.y + 0.01, 0}, Coordinate{c.x + 0.05, c.y + 0.01, 0}));
    EXPECT_TRUE(isSnapLine(horizontal[1], CaliperMode::HORIZONTAL, "Bottom edge",
                           Coordinate{c.x, c.y - 0.01, 0}, Coordinate{c.x + 0.05, c.y - 0.01, 0}));
}

TEST(TubeFinSetSnapProvider, TheBackViewHasTheCirclesFourPoints)
{
    // A tube fin of radius 0.01 m and 0.05 m long.
    TubeFinSet tubeFin;
    tubeFin.setOuterRadius(0.01);
    tubeFin.setLength(0.05);
    const Coordinate c       = kAt.transform(Coordinate{0, 0.01, 0});
    const Targets    targets = TubeFinSetSnapProvider::getSnapTargets(tubeFin, FigureView::BACK,
                                                                      CaliperMode::VERTICAL, kAt);
    ASSERT_EQ(targets.size(), 4U);
    EXPECT_TRUE(isSnapPoint(targets[0], CaliperMode::BOTH, "Outer circle left",
                            Coordinate{c.x, c.y, c.z - 0.01}));
    EXPECT_TRUE(isSnapPoint(targets[1], CaliperMode::BOTH, "Outer circle right",
                            Coordinate{c.x, c.y, c.z + 0.01}));
    EXPECT_TRUE(isSnapPoint(targets[2], CaliperMode::BOTH, "Outer circle top",
                            Coordinate{c.x, c.y + 0.01, c.z}));
    EXPECT_TRUE(isSnapPoint(targets[3], CaliperMode::BOTH, "Outer circle bottom",
                            Coordinate{c.x, c.y - 0.01, c.z}));
}

TEST(TubeFinSetSnapProvider, OtherComponentsHaveNone)
{
    // Java's instanceof check: no targets for a component that is not a TubeFinSet.
    const BodyTube body{0.3, 0.0125};
    EXPECT_TRUE(
        TubeFinSetSnapProvider::getSnapTargets(body, FigureView::SIDE, CaliperMode::VERTICAL, kAt)
            .empty());
}

}  // namespace
