#include "QtRocket/figure/RailButtonSnapProvider.h"

#include <numbers>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/RailButton.h"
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
using QtRocket::RailButton;
using QtRocket::Transformation;
using QtRocket::Test::isSnapLine;
using QtRocket::Test::isSnapPoint;
using QtRocket::Test::kTranscendentalTolerance;
using QtRocket::Test::snapDescriptions;
using QtRocket::Test::snapTargetLines;
using Targets = std::vector<CaliperSnapTarget>;

namespace RailButtonSnapProvider = QtRocket::RailButtonSnapProvider;

/// The rail button of ComponentSnapProviderTest (outer diameter 0.011 m, inner 0.006 m, total
/// height 0.008 m, base and flange 0.002 m), standing straight up: its angle offset 0, so that
/// with an unrotated figure the view angle is exactly 0 (sin 0, cos 1).
[[nodiscard]] RailButton& setUpRailButton(RailButton& button)
{
    button.setOuterDiameter(0.011);
    button.setInnerDiameter(0.006);
    button.setTotalHeight(0.008);
    button.setBaseHeight(0.002);
    button.setFlangeHeight(0.002);
    button.setAngleOffset(0);
    return button;
}

/// The descriptions of a side view section, in Java's order (the edges only in VERTICAL mode).
[[nodiscard]] std::vector<std::string> sideSection(const std::string& name, bool edges)
{
    std::vector<std::string> names;
    if (edges)
    {
        names.push_back(name + " left edge");
        names.push_back(name + " right edge");
    }
    for (const char* ellipse : {" top ellipse ", " bottom ellipse "})
    {
        for (const char* point : {"top", "left", "right", "bottom"})
        {
            names.push_back(name + ellipse + point);
        }
    }
    return names;
}

/// sideSection() of the base, the inner part and the flange.
[[nodiscard]] std::vector<std::string> sideSections(bool edges)
{
    std::vector<std::string> names;
    for (const char* section : {"Base", "Inner", "Flange"})
    {
        const std::vector<std::string> part = sideSection(section, edges);
        names.insert(names.end(), part.begin(), part.end());
    }
    return names;
}

TEST(RailButtonSnapProvider, TheSideViewStacksTheThreeCylinders)
{
    RailButton        button;
    const RailButton& railButton = setUpRailButton(button);
    const double      inner      = railButton.getInnerHeight();

    const Targets vertical = RailButtonSnapProvider::getSnapTargets(
        railButton, FigureView::SIDE, CaliperMode::VERTICAL, Transformation::kIdentity);
    EXPECT_EQ(snapDescriptions(vertical), sideSections(true));
    ASSERT_EQ(vertical.size(), 30U);
    // The base from y = 0 to 0.002, its edges at -+ the outer radius; its top ellipse at 0.002.
    EXPECT_TRUE(isSnapLine(vertical[0], CaliperMode::VERTICAL, "Base left edge",
                           Coordinate{-0.0055, 0, 0}, Coordinate{-0.0055, 0.002, 0}));
    EXPECT_TRUE(isSnapLine(vertical[1], CaliperMode::VERTICAL, "Base right edge",
                           Coordinate{0.0055, 0, 0}, Coordinate{0.0055, 0.002, 0}));
    EXPECT_TRUE(isSnapPoint(vertical[2], CaliperMode::BOTH, "Base top ellipse top",
                            Coordinate{0, 0.002, 0}));
    EXPECT_TRUE(isSnapPoint(vertical[3], CaliperMode::BOTH, "Base top ellipse left",
                            Coordinate{-0.0055, 0.002, 0}));
    // The inner part from 0.002 up by its height, of the inner radius.
    EXPECT_TRUE(isSnapLine(vertical[10], CaliperMode::VERTICAL, "Inner left edge",
                           Coordinate{-0.003, 0.002, 0}, Coordinate{-0.003, 0.002 + inner, 0}));
    // The flange above it.
    EXPECT_TRUE(isSnapLine(vertical[21], CaliperMode::VERTICAL, "Flange right edge",
                           Coordinate{0.0055, 0.002 + inner, 0},
                           Coordinate{0.0055, 0.002 + inner + 0.002, 0}));

    // HORIZONTAL mode: the ellipses' points only.
    EXPECT_EQ(
        snapDescriptions(RailButtonSnapProvider::getSnapTargets(
            railButton, FigureView::SIDE, CaliperMode::HORIZONTAL, Transformation::kIdentity)),
        sideSections(false));
}

TEST(RailButtonSnapProvider, ABaseOrFlangeOfNoHeightHasNoTargets)
{
    RailButton button;
    setUpRailButton(button).setBaseHeight(0);
    button.setFlangeHeight(0);
    EXPECT_EQ(snapDescriptions(RailButtonSnapProvider::getSnapTargets(
                  button, FigureView::SIDE, CaliperMode::VERTICAL, Transformation::kIdentity)),
              sideSection("Inner", true));
    EXPECT_EQ(snapDescriptions(RailButtonSnapProvider::getSnapTargets(
                  button, FigureView::BACK, CaliperMode::VERTICAL, Transformation::kIdentity)),
              (std::vector<std::string>{"Inner corner 1", "Inner corner 2", "Inner corner 3",
                                        "Inner corner 4"}));
}

TEST(RailButtonSnapProvider, TheBackViewHasTheRectanglesCorners)
{
    RailButton        button;
    const RailButton& railButton = setUpRailButton(button);
    const double      inner      = railButton.getInnerHeight();
    const Targets     targets    = RailButtonSnapProvider::getSnapTargets(
        railButton, FigureView::BACK, CaliperMode::VERTICAL, Transformation::kIdentity);
    ASSERT_EQ(targets.size(), 12U);
    // The base's rectangle in (z, y), x = 0 as Java writes it.
    EXPECT_TRUE(
        isSnapPoint(targets[0], CaliperMode::BOTH, "Base corner 1", Coordinate{0, 0, -0.0055}));
    EXPECT_TRUE(
        isSnapPoint(targets[1], CaliperMode::BOTH, "Base corner 2", Coordinate{0, 0.002, -0.0055}));
    EXPECT_TRUE(
        isSnapPoint(targets[2], CaliperMode::BOTH, "Base corner 3", Coordinate{0, 0.002, 0.0055}));
    EXPECT_TRUE(
        isSnapPoint(targets[3], CaliperMode::BOTH, "Base corner 4", Coordinate{0, 0, 0.0055}));
    // The inner one stands on the base, the flange's on the inner one.
    EXPECT_TRUE(
        isSnapPoint(targets[4], CaliperMode::BOTH, "Inner corner 1", Coordinate{0, 0.002, -0.003}));
    EXPECT_TRUE(isSnapPoint(targets[10], CaliperMode::BOTH, "Flange corner 3",
                            Coordinate{0, 0.002 + inner + 0.002, 0.0055}));
    // Whatever the mode.
    EXPECT_EQ(
        snapTargetLines(RailButtonSnapProvider::getSnapTargets(
            railButton, FigureView::BACK, CaliperMode::HORIZONTAL, Transformation::kIdentity)),
        snapTargetLines(targets));
}

TEST(RailButtonSnapProvider, TheButtonsAngleTurnsItsTargets)
{
    // At an angle offset of PI (a new button's) the button hangs down: its base's top ellipse
    // lies 0.002 m below the axis, the ellipse's half height R |sin PI| (about 7e-19).
    RailButton button;
    setUpRailButton(button).setAngleOffset(std::numbers::pi);
    const Targets vertical = RailButtonSnapProvider::getSnapTargets(
        button, FigureView::SIDE, CaliperMode::VERTICAL, Transformation::kIdentity);
    ASSERT_EQ(vertical.size(), 30U);
    EXPECT_TRUE(isSnapLine(vertical[0], CaliperMode::VERTICAL, "Base left edge",
                           Coordinate{-0.0055, 0, 0}, Coordinate{-0.0055, -0.002, 0},
                           kTranscendentalTolerance));
    EXPECT_TRUE(isSnapPoint(vertical[2], CaliperMode::BOTH, "Base top ellipse top",
                            Coordinate{0, -0.002, 0}, kTranscendentalTolerance));
    const Targets back = RailButtonSnapProvider::getSnapTargets(
        button, FigureView::BACK, CaliperMode::VERTICAL, Transformation::kIdentity);
    ASSERT_EQ(back.size(), 12U);
    EXPECT_TRUE(isSnapPoint(back[1], CaliperMode::BOTH, "Base corner 2",
                            Coordinate{0, -0.002, 0.0055}, kTranscendentalTolerance));
}

TEST(RailButtonSnapProvider, OtherComponentsHaveNone)
{
    // Java's instanceof check: no targets for a component that is not a RailButton.
    const BodyTube body{0.3, 0.0125};
    EXPECT_TRUE(RailButtonSnapProvider::getSnapTargets(
                    body, FigureView::SIDE, CaliperMode::VERTICAL, Transformation::kIdentity)
                    .empty());
}

}  // namespace
