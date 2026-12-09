#include "QtRocket/gui/figure/DesignViewZoomModel.h"

#include <QSignalSpy>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"
#include "QtRocket/gui/figure/ScrollAreaZoomModel.h"
#include "QtRocket/gui/figure/ZoomModel.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Geometry2D.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "TestScaleFigure.h"

namespace QtRocket::Gui
{

namespace
{

using DesignViewZoomModelTest = Test::GuiTest;
using Test::ExampleDesign;
using Test::TestGuiServices;
using Test::TestScaleFigure;

/// "A simple model rocket.ork" in the side view (ScrollAreaZoomModelTests' bounds).
constexpr Rectangle2D kSimpleSide{.x      = 0.0,
                                  .y      = -0.05589616641898764,
                                  .width  = 0.42539999999999994,
                                  .height = 0.11179233283797528};

/// A TestScaleFigure in a fitted ScaleScrollArea of 800 x 600 pixels, shown (offscreen).
struct FittedArea
{
    FittedArea() : figure(makeChild<TestScaleFigure>(&holder, kSimpleSide, FigureView::SIDE))
    {
        area.resize(800, 600);
        area.show();
        area.setFitting(true);
    }

    QWidget          holder;  // the figure's parent until the area takes it over
    TestScaleFigure* figure;
    ScaleScrollArea  area{figure, nullptr};
};

// RocketPanel's zoom model in 2D: the scroll pane's scale relative to the fit; switched to 3D
// without a 3D view, 1 and fitting, its requests doing nothing.
TEST_F(DesignViewZoomModelTest, IsTheTwoDFiguresZoomUntilItShowsTheThreeDOne)
{
    FittedArea          fitted;
    DesignViewZoomModel model(&fitted.area, nullptr);
    EXPECT_FALSE(model.shows3D());
    EXPECT_EQ(model.view3D(), nullptr);
    EXPECT_EQ(model.twoDimensionalModel().kind(), ScrollAreaZoomModel::Kind::RELATIVE_TO_FIT);
    EXPECT_EQ(model.scale(), 1.0);
    EXPECT_TRUE(model.isFit());
    const QSignalSpy changes(&model, &ZoomModel::changed);
    model.setScale(1.5);
    EXPECT_EQ(fitted.area.relativeScale(), 1.5);
    EXPECT_EQ(model.scale(), 1.5);
    EXPECT_FALSE(model.isFit());
    EXPECT_GE(changes.count(), 1);

    // go3D()'s scaleSelector.update(): one change at the switch, none for a switch to the same.
    const int before = static_cast<int>(changes.count());
    model.setShows3D(true);
    model.setShows3D(true);
    EXPECT_EQ(changes.count(), before + 1);
    EXPECT_EQ(model.scale(), 1.0);
    EXPECT_TRUE(model.isFit());
    model.setScale(3.0);
    model.setFit();
    EXPECT_EQ(fitted.area.relativeScale(), 1.5);
    EXPECT_FALSE(fitted.area.isFitting());
    EXPECT_THROW(model.setView3D(nullptr), BugError);

    model.setShows3D(false);
    EXPECT_EQ(changes.count(), before + 2);
    model.setFit();
    EXPECT_TRUE(fitted.area.isFitting());
}

// In 3D: the 3D view's zoom both ways (getZoomScale(), isZoomFitting(), setZoomScale(),
// zoomToFit()), its changes the model's, and the 2D figure's still heard (Java's listeners on
// both figures); the 3D view is set once.
TEST_F(DesignViewZoomModelTest, IsTheThreeDViewsZoomInThreeD)
{
    FittedArea          fitted;
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(400, 200);
    view.startRendering();
    DesignViewZoomModel model(&fitted.area, nullptr);
    model.setView3D(&view);
    EXPECT_EQ(model.view3D(), &view);
    EXPECT_THROW(model.setView3D(&view), BugError);
    model.setShows3D(true);
    EXPECT_EQ(model.scale(), 1.0);
    EXPECT_TRUE(model.isFit());

    const QSignalSpy changes(&model, &ZoomModel::changed);
    model.setScale(2.0);
    EXPECT_NEAR(view.zoomScale(), 2.0, 1e-5);
    EXPECT_NEAR(model.scale(), 2.0, 1e-5);
    EXPECT_FALSE(model.isFit());
    EXPECT_EQ(changes.count(), 1);
    EXPECT_TRUE(fitted.area.isFitting());
    view.setZoomScale(4.0);
    EXPECT_EQ(changes.count(), 2);
    EXPECT_NEAR(model.scale(), 4.0, 1e-5);
    model.setFit();
    EXPECT_TRUE(view.isZoomFitting());
    EXPECT_TRUE(model.isFit());
    EXPECT_EQ(changes.count(), 3);

    // The 2D figure's changes are heard in 3D too.
    fitted.area.setRelativeScaling(0.5);
    EXPECT_GE(changes.count(), 4);
    EXPECT_EQ(model.scale(), 1.0);
}

}  // namespace

}  // namespace QtRocket::Gui
