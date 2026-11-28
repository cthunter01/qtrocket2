#include "QtRocket/figure/TransitionSnapProvider.h"

#include <memory>
#include <numbers>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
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
using QtRocket::FigureView;
using QtRocket::NoseCone;
using QtRocket::Transformation;
using QtRocket::Transition;
using QtRocket::TransitionShape;
using QtRocket::Test::isSnapLine;
using QtRocket::Test::isSnapPoint;
using QtRocket::Test::kTranscendentalTolerance;
using QtRocket::Test::snapDescriptions;
using QtRocket::Test::snapTargetLines;
using Targets = std::vector<CaliperSnapTarget>;

namespace TransitionSnapProvider = QtRocket::TransitionSnapProvider;

/// A transition 0.15 m long from a radius of 0.05 m to 0.025 m, with a fore shoulder (0.02 m,
/// radius 0.045 m) and an aft shoulder (0.03 m, radius 0.02 m).
[[nodiscard]] std::unique_ptr<Transition> makeShoulderedTransition()
{
    auto transition = std::make_unique<Transition>();
    transition->setLength(0.15);
    transition->setForeRadius(0.05);
    transition->setAftRadius(0.025);
    transition->setForeShoulderLength(0.02);
    transition->setForeShoulderRadius(0.045);
    transition->setAftShoulderLength(0.03);
    transition->setAftShoulderRadius(0.02);
    return transition;
}

/// Where the transition of makeShoulderedTransition() is put: 0.1 m aft.
constexpr Transformation kAt = Transformation::translation(0.1, 0, 0);

TEST(TransitionSnapProvider, TheSideViewsVerticalTargetsAreTheEndsAndTheShouldersOuterEdges)
{
    const std::unique_ptr<Transition> transition = makeShoulderedTransition();
    const Targets targets = TransitionSnapProvider::getSnapTargets(*transition, FigureView::SIDE,
                                                                   CaliperMode::VERTICAL, kAt);
    ASSERT_EQ(targets.size(), 4U);
    const double x0 = 0 + 0.1;
    const double x1 = 0.15 + 0.1;
    EXPECT_TRUE(isSnapLine(targets[0], CaliperMode::VERTICAL, "Fore end", Coordinate{x0, -0.05, 0},
                           Coordinate{x0, 0.05, 0}));
    EXPECT_TRUE(isSnapLine(targets[1], CaliperMode::VERTICAL, "Aft end", Coordinate{x1, -0.025, 0},
                           Coordinate{x1, 0.025, 0}));
    EXPECT_TRUE(isSnapLine(targets[2], CaliperMode::VERTICAL, "Fore shoulder left",
                           Coordinate{-0.02 + 0.1, -0.045, 0}, Coordinate{-0.02 + 0.1, 0.045, 0}));
    EXPECT_TRUE(isSnapLine(targets[3], CaliperMode::VERTICAL, "Aft shoulder right",
                           Coordinate{0.15 + 0.03 + 0.1, -0.02, 0},
                           Coordinate{0.15 + 0.03 + 0.1, 0.02, 0}));
}

TEST(TransitionSnapProvider, TheSideViewsHorizontalTargetsAreTheCornersAndTheShouldersEdges)
{
    const std::unique_ptr<Transition> transition = makeShoulderedTransition();
    const Targets                     targets    = TransitionSnapProvider::getSnapTargets(
        *transition, FigureView::TOP, CaliperMode::HORIZONTAL, Transformation::kIdentity);
    ASSERT_EQ(targets.size(), 8U);
    EXPECT_TRUE(
        isSnapPoint(targets[0], CaliperMode::HORIZONTAL, "Fore end top", Coordinate{0, 0.05, 0}));
    EXPECT_TRUE(isSnapPoint(targets[1], CaliperMode::HORIZONTAL, "Fore end bottom",
                            Coordinate{0, -0.05, 0}));
    EXPECT_TRUE(isSnapPoint(targets[2], CaliperMode::HORIZONTAL, "Aft end top",
                            Coordinate{0.15, 0.025, 0}));
    EXPECT_TRUE(isSnapPoint(targets[3], CaliperMode::HORIZONTAL, "Aft end bottom",
                            Coordinate{0.15, -0.025, 0}));
    EXPECT_TRUE(isSnapLine(targets[4], CaliperMode::HORIZONTAL, "Fore shoulder top",
                           Coordinate{-0.02, 0.045, 0}, Coordinate{0, 0.045, 0}));
    EXPECT_TRUE(isSnapLine(targets[5], CaliperMode::HORIZONTAL, "Fore shoulder bottom",
                           Coordinate{-0.02, -0.045, 0}, Coordinate{0, -0.045, 0}));
    EXPECT_TRUE(isSnapLine(targets[6], CaliperMode::HORIZONTAL, "Aft shoulder top",
                           Coordinate{0.15, 0.02, 0}, Coordinate{0.15 + 0.03, 0.02, 0}));
    EXPECT_TRUE(isSnapLine(targets[7], CaliperMode::HORIZONTAL, "Aft shoulder bottom",
                           Coordinate{0.15, -0.02, 0}, Coordinate{0.15 + 0.03, -0.02, 0}));
}

TEST(TransitionSnapProvider, EndsAndShouldersOfAMillimetreOrLessAreNoFeatures)
{
    // A nose cone's tip is a point; a shoulder no longer or wider than MINFEATURE (1 mm) has no
    // targets.
    NoseCone nose{TransitionShape::OGIVE, 0.1, 0.0125};
    nose.setAftShoulderLength(0.001);
    nose.setAftShoulderRadius(0.012);
    const Targets vertical = TransitionSnapProvider::getSnapTargets(
        nose, FigureView::SIDE, CaliperMode::VERTICAL, Transformation::kIdentity);
    EXPECT_EQ(snapDescriptions(vertical), (std::vector<std::string>{"Fore end", "Aft end"}));
    ASSERT_EQ(vertical.size(), 2U);
    EXPECT_TRUE(isSnapPoint(vertical[0], CaliperMode::VERTICAL, "Fore end", Coordinate{0, 0, 0}));

    const Targets horizontal = TransitionSnapProvider::getSnapTargets(
        nose, FigureView::SIDE, CaliperMode::HORIZONTAL, Transformation::kIdentity);
    EXPECT_EQ(snapDescriptions(horizontal),
              (std::vector<std::string>{"Fore end", "Aft end top", "Aft end bottom"}));

    // In the back view the tip has no circle.
    const Targets back = TransitionSnapProvider::getSnapTargets(
        nose, FigureView::BACK, CaliperMode::VERTICAL, Transformation::kIdentity);
    EXPECT_EQ(snapDescriptions(back),
              (std::vector<std::string>{"Aft outer left", "Aft outer right", "Aft outer top",
                                        "Aft outer bottom"}));
}

TEST(TransitionSnapProvider, TheBackViewHasBothEndsCircles)
{
    const std::unique_ptr<Transition> transition = makeShoulderedTransition();
    const Targets targets = TransitionSnapProvider::getSnapTargets(*transition, FigureView::BACK,
                                                                   CaliperMode::VERTICAL, kAt);
    ASSERT_EQ(targets.size(), 8U);
    const double x1 = 0.15 + 0.1;
    EXPECT_TRUE(
        isSnapPoint(targets[0], CaliperMode::BOTH, "Fore outer left", Coordinate{0.1, 0, -0.05}));
    EXPECT_TRUE(
        isSnapPoint(targets[1], CaliperMode::BOTH, "Fore outer right", Coordinate{0.1, 0, 0.05}));
    EXPECT_TRUE(
        isSnapPoint(targets[2], CaliperMode::BOTH, "Aft outer left", Coordinate{x1, 0, -0.025}));
    EXPECT_TRUE(
        isSnapPoint(targets[3], CaliperMode::BOTH, "Aft outer right", Coordinate{x1, 0, 0.025}));
    EXPECT_TRUE(
        isSnapPoint(targets[4], CaliperMode::BOTH, "Fore outer top", Coordinate{0.1, 0.05, 0}));
    EXPECT_TRUE(
        isSnapPoint(targets[5], CaliperMode::BOTH, "Fore outer bottom", Coordinate{0.1, -0.05, 0}));
    EXPECT_TRUE(
        isSnapPoint(targets[6], CaliperMode::BOTH, "Aft outer top", Coordinate{x1, 0.025, 0}));
    EXPECT_TRUE(
        isSnapPoint(targets[7], CaliperMode::BOTH, "Aft outer bottom", Coordinate{x1, -0.025, 0}));
    // Whatever the mode.
    EXPECT_EQ(snapTargetLines(TransitionSnapProvider::getSnapTargets(*transition, FigureView::BACK,
                                                                     CaliperMode::HORIZONTAL, kAt)),
              snapTargetLines(targets));
}

/// Success when @p nose's HORIZONTAL side view targets under @p t have "Aft end top" 0.0125 m
/// above @p aftCenter and "Aft end bottom" as far below (within the sin/cos tolerance), where
/// TransitionShapes draws the outline.
[[nodiscard]] ::testing::AssertionResult aftCornersAround(const NoseCone&       nose,
                                                          const Transformation& t,
                                                          const Coordinate&     aftCenter)
{
    const Targets targets =
        TransitionSnapProvider::getSnapTargets(nose, FigureView::SIDE, CaliperMode::HORIZONTAL, t);
    if (targets.size() != 3)
    {
        return ::testing::AssertionFailure() << targets.size() << " targets";
    }
    const ::testing::AssertionResult top =
        isSnapPoint(targets[1], CaliperMode::HORIZONTAL, "Aft end top", aftCenter.add(0, 0.0125, 0),
                    kTranscendentalTolerance);
    if (!top)
    {
        return top;
    }
    return isSnapPoint(targets[2], CaliperMode::HORIZONTAL, "Aft end bottom",
                       aftCenter.add(0, -0.0125, 0), kTranscendentalTolerance);
}

TEST(TransitionSnapProvider, AnUpsideDownBoostersOutlineKeepsItsTopAbove)
{
    // OpenRocket bug 86 also applies unrotated: the rotation of a pod or booster set's instance
    // is in the transformation too. A booster at 180 degrees turned Java's (L, +r, 0) below the
    // booster's axis ("Aft end top" was its bottom corner); at 90 degrees the corners collapsed
    // onto it.
    const NoseCone   nose{TransitionShape::OGIVE, 0.1, 0.0125};
    const Coordinate axis{0.5, -0.03, 0};
    for (const double angle : {std::numbers::pi, std::numbers::pi / 2})
    {
        const Transformation t =
            Transformation::translation(axis).applyTransformation(Transformation::rotateX(angle));
        EXPECT_TRUE(aftCornersAround(nose, t, Coordinate{0.5 + 0.1, axis.y, 0})) << angle;
    }
}

TEST(TransitionSnapProvider, TheTargetsFollowTheOutlineOfARotatedFigure)
{
    // OpenRocket bug 86, fixed: at a figure rotation of 30 degrees Java puts the aft end's top
    // corner at (0.1, r cos 30, r sin 30) = (0.1, 0.010825, 0.00625), below the drawn outline at
    // r = 0.0125. The centre of the axis is (0.1, 0, 0) whatever the rotation.
    const NoseCone       nose{TransitionShape::OGIVE, 0.1, 0.0125};
    const double         rotation = std::numbers::pi / 6;
    const Transformation t        = QtRocket::figureRotation(FigureView::SIDE, rotation);
    const Targets        targets =
        TransitionSnapProvider::getSnapTargets(nose, FigureView::SIDE, CaliperMode::HORIZONTAL, t);
    ASSERT_EQ(targets.size(), 3U);
    EXPECT_TRUE(isSnapPoint(targets[1], CaliperMode::HORIZONTAL, "Aft end top",
                            Coordinate{0.1, 0.0125, 0}, kTranscendentalTolerance));
    EXPECT_TRUE(isSnapPoint(targets[2], CaliperMode::HORIZONTAL, "Aft end bottom",
                            Coordinate{0.1, -0.0125, 0}, kTranscendentalTolerance));
    EXPECT_EQ(targets[1].getSnapValue(CaliperMode::HORIZONTAL, FigureView::SIDE), 0.0125);

    const Targets vertical =
        TransitionSnapProvider::getSnapTargets(nose, FigureView::SIDE, CaliperMode::VERTICAL, t);
    ASSERT_EQ(vertical.size(), 2U);
    EXPECT_TRUE(isSnapLine(vertical[1], CaliperMode::VERTICAL, "Aft end",
                           Coordinate{0.1, -0.0125, 0}, Coordinate{0.1, 0.0125, 0},
                           kTranscendentalTolerance));
}

TEST(TransitionSnapProvider, TheTopViewKeepsTheRadius)
{
    // OpenRocket bug 86, fixed: the top view's further quarter turn collapsed Java's corners
    // onto the axis (y = r cos(-90 degrees), about 7.7e-19), so a horizontal caliper snapped to
    // a nose cone's aft corner measured 0 and the end line was a dot.
    const NoseCone       nose{TransitionShape::OGIVE, 0.1, 0.0125};
    const Transformation t = QtRocket::figureRotation(FigureView::TOP, 0);
    const Targets        targets =
        TransitionSnapProvider::getSnapTargets(nose, FigureView::TOP, CaliperMode::HORIZONTAL, t);
    ASSERT_EQ(targets.size(), 3U);
    EXPECT_EQ(targets[1].getSnapValue(CaliperMode::HORIZONTAL, FigureView::TOP), 0.0125);
    EXPECT_EQ(targets[2].getSnapValue(CaliperMode::HORIZONTAL, FigureView::TOP), -0.0125);

    const Targets vertical =
        TransitionSnapProvider::getSnapTargets(nose, FigureView::TOP, CaliperMode::VERTICAL, t);
    ASSERT_EQ(vertical.size(), 2U);
    EXPECT_TRUE(isSnapLine(vertical[1], CaliperMode::VERTICAL, "Aft end",
                           Coordinate{0.1, -0.0125, 0}, Coordinate{0.1, 0.0125, 0},
                           kTranscendentalTolerance));
}

TEST(TransitionSnapProvider, AnUnrotatedTransitionOffTheAxisGetsJavasTargets)
{
    // Without a rotation the fix changes nothing: the centre of a translated transition plus
    // the radius is the translated point Java computes, bit for bit.
    const std::unique_ptr<Transition> transition = makeShoulderedTransition();
    const Transformation              t          = Transformation::translation(0.1, 0.03, -0.02);
    const Targets targets = TransitionSnapProvider::getSnapTargets(*transition, FigureView::SIDE,
                                                                   CaliperMode::HORIZONTAL, t);
    ASSERT_EQ(targets.size(), 8U);
    EXPECT_TRUE(isSnapPoint(targets[0], CaliperMode::HORIZONTAL, "Fore end top",
                            t.transform(Coordinate{0, 0.05, 0})));
    EXPECT_TRUE(isSnapPoint(targets[3], CaliperMode::HORIZONTAL, "Aft end bottom",
                            t.transform(Coordinate{0.15, -0.025, 0})));
    EXPECT_TRUE(isSnapLine(targets[6], CaliperMode::HORIZONTAL, "Aft shoulder top",
                           t.transform(Coordinate{0.15, 0.02, 0}),
                           t.transform(Coordinate{0.15 + 0.03, 0.02, 0})));
}

TEST(TransitionSnapProvider, OtherComponentsHaveNone)
{
    // Java's instanceof check: no targets for a component that is not a Transition.
    const BodyTube body{0.3, 0.0125};
    EXPECT_TRUE(TransitionSnapProvider::getSnapTargets(
                    body, FigureView::SIDE, CaliperMode::VERTICAL, Transformation::kIdentity)
                    .empty());
}

}  // namespace
