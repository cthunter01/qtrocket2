#include "QtRocket/gui/dialogs/optimization/OptimizationPlotDialog.h"

#include <memory>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QSize>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/text.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/plot/PlotDialog.h"
#include "QtRocket/gui/plot/OptimizationPlot.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/WindowGeometry.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/MaximumAltitudeParameter.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/StabilityParameter.h"
#include "QtRocket/plot/OptimizationPlotModel.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/unit/UnitGroup.h"
#include "TestGuiServices.h"
#include "dialogs/plot/PlotDialogTestSupport.h"
#include "plot/OptimizationPlotTestSupport.h"
#include "plot/PlotReadback.h"

// OpenRocket's OptimizationPlotDialog (swing gui/dialogs/optimization), on the probe
// optimization-plot's evaluation histories (the plot itself: tests/gui/plot/OptimizationPlotTests
// and tests/core/plot/OptimizationPlotModelTests).

namespace QtRocket::Gui
{

namespace
{

using OptimizationPlotDialogTest = Gui::Test::GuiTest;

/// A size another dialog of the kind left behind (within the offscreen screen's 800 x 600, which a
/// restored geometry is kept within).
constexpr int kRememberedWidth  = 700;
constexpr int kRememberedHeight = 500;

/// The probe's case "1d-sorted-tooltips" as "Plot path" makes its model
/// (OptimizationPlotDialog::plotModel()).
[[nodiscard]] OptimizationPlotModel optimizationResultModel()
{
    const std::unique_ptr<QtRocket::Test::OptimizationPlotDesign> design =
        QtRocket::Test::makeOptimizationPlotDesign();
    const std::vector<FunctionEvaluationData> history =
        QtRocket::Test::optimizationPlotGoldenSectionHistory();
    const std::vector<OptimizationPoint> path{history[0].point, history[2].point, history[3].point};
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        QtRocket::Test::optimizationPlotNoseLength(*design, 0.05, 0.15)};
    const MaximumAltitudeParameter apogee;
    return OptimizationPlotDialog::plotModel(
        path, history, modifiers, apogee,
        QtRocket::Test::optimizationPlotUnit(UnitGroupId::DISTANCE, "m"), design->rocket);
}

/// A dialog of a model over the test's services.
class OptimizationDialogUnderTest
{
public:
    [[nodiscard]] Gui::Test::TestGuiServices& services() noexcept { return m_services; }

    /// A dialog of @p model (not shown).
    [[nodiscard]] std::unique_ptr<OptimizationPlotDialog> make(OptimizationPlotModel model) const
    {
        auto dialog =
            std::make_unique<OptimizationPlotDialog>(m_services.services(), std::move(model));
        dialog->plot().setReadoutHook(Gui::Test::silentReadout());
        return dialog;
    }

    /// The dialog of @p model shown over @p parent (OptimizationPlotDialog::showPlot()).
    [[nodiscard]] OptimizationPlotDialog& show(OptimizationPlotModel model, QWidget& parent) const
    {
        OptimizationPlotDialog& dialog =
            OptimizationPlotDialog::showPlot(m_services.services(), std::move(model), parent);
        dialog.plot().setReadoutHook(Gui::Test::silentReadout());
        return dialog;
    }

private:
    Gui::Test::TestGuiServices m_services;
};

/// @p widget's rectangle in @p dialog's coordinates.
[[nodiscard]] QRect rectInOptimizationDialog(const QWidget& widget, const QWidget& dialog)
{
    return {widget.mapTo(&dialog, QPoint(0, 0)), widget.size()};
}

/// Delivers the deferred deletions.
void deliverDeferredDeletions()
{
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

TEST_F(OptimizationPlotDialogTest, IsTitledOptimizationResultsAroundItsChart)
{
    const OptimizationDialogUnderTest             test;
    const std::unique_ptr<OptimizationPlotDialog> dialog = test.make(optimizationResultModel());
    // trans.get("title") of OptimizationPlotDialog: OptimizationPlotDialog.title.
    EXPECT_EQ(OptimizationPlotDialog::title(), QStringLiteral("Optimization results"));
    EXPECT_EQ(dialog->windowTitle(), QStringLiteral("Optimization results"));
    EXPECT_EQ(dialog->objectName(), QStringLiteral("OptimizationPlotDialog"));
    EXPECT_EQ(dialog->findChild<OptimizationPlot*>(QStringLiteral("chart")), &dialog->plot());
    EXPECT_EQ(Gui::Test::readPlot(dialog->plot().plotWidget()).title,
              rocketplot::literalText(QStringLiteral("Optimization result")));
    EXPECT_FALSE(dialog->isVisible());
}

TEST_F(OptimizationPlotDialogTest, ThePlotModelHasTheGuisTexts)
{
    const OptimizationPlotModel model = optimizationResultModel();
    EXPECT_EQ(model.getTitle(), "Optimization result");
    EXPECT_EQ(model.getXLabel(), "Nose cone: Length / cm");
    EXPECT_EQ(model.getYLabel(), "Apogee altitude / m");
    EXPECT_EQ(model.getOptimumLabel(), "Optimum");
    EXPECT_EQ(model.getPoints().size(), 5U);
}

TEST_F(OptimizationPlotDialogTest, HasTheHelpTextAndCloseUnderTheChart)
{
    const OptimizationDialogUnderTest             test;
    const std::unique_ptr<OptimizationPlotDialog> dialog = test.make(optimizationResultModel());
    EXPECT_EQ(OptimizationPlotDialog::helpText(),
              QStringLiteral("left click drag to zoom area. shift-left click drag to pan. mouse "
                             "wheel to zoom, %1-mouse wheel x axis only, shift-mouse wheel y axis "
                             "only. double click to reset. right click for the menu.")
                  .arg(PlotDialog::controlKeyName()));
    const StyledLabel& help = dialog->helpLabel();
    EXPECT_EQ(help.text(), OptimizationPlotDialog::helpText());
    EXPECT_EQ(help.objectName(), QStringLiteral("label"));
    EXPECT_EQ(help.textFormat(), Qt::PlainText);
    EXPECT_TRUE(help.wordWrap());
    // StyledLabel(-2).
    EXPECT_DOUBLE_EQ(help.font().pointSizeF(), dialog->font().pointSizeF() - 2.0);
    const QPushButton& close = dialog->closeButton();
    EXPECT_EQ(close.text(), QStringLiteral("Close"));
    EXPECT_EQ(close.objectName(), QStringLiteral("close"));
    EXPECT_TRUE(close.isDefault());
}

TEST_F(OptimizationPlotDialogTest, OpensWithTheChartAtChartPanelsPreferredSize)
{
    const OptimizationDialogUnderTest             test;
    const std::unique_ptr<OptimizationPlotDialog> dialog = test.make(optimizationResultModel());
    // pack(), not limited to the screen as QWidget::adjustSize() limits a window.
    EXPECT_EQ(dialog->size(), dialog->sizeHint());
    dialog->show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(dialog.get()));
    EXPECT_EQ(dialog->plot().size(), QSize(1024, 768));
    const QRect chart = rectInOptimizationDialog(dialog->plot(), *dialog);
    const QRect help  = rectInOptimizationDialog(dialog->helpLabel(), *dialog);
    const QRect close = rectInOptimizationDialog(dialog->closeButton(), *dialog);
    // "span, grow, wrap para", then the label and Close "right" on one row.
    EXPECT_GE(help.top() - (chart.bottom() + 1), OptimizationPlotDialog::kParagraphGap);
    EXPECT_EQ(help.left(), chart.left());
    EXPECT_EQ(close.right(), chart.right());
    EXPECT_GT(close.left(), help.left());
    EXPECT_GT(close.top(), chart.bottom());
    dialog->close();
}

TEST_F(OptimizationPlotDialogTest, ShowPlotOpensItModalToTheApplicationAndDeletesItWhenClosed)
{
    const OptimizationDialogUnderTest test;
    // The Rocket optimization dialog that opens the plot.
    QDialog optimization;
    optimization.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&optimization));
    OptimizationPlotDialog& dialog = test.show(optimizationResultModel(), optimization);
    const QPointer<OptimizationPlotDialog> shown(&dialog);
    EXPECT_EQ(dialog.parentWidget(), &optimization);
    EXPECT_TRUE(dialog.isWindow());
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_TRUE(dialog.isModal());
    // APPLICATION_MODAL.
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    dialog.closeButton().click();
    EXPECT_FALSE(dialog.isVisible());
    deliverDeferredDeletions();
    EXPECT_TRUE(shown.isNull());
}

TEST_F(OptimizationPlotDialogTest, EscapeClosesAPlotShownAndDeletesIt)
{
    const OptimizationDialogUnderTest test;
    QDialog                           optimization;
    OptimizationPlotDialog&           dialog = test.show(optimizationResultModel(), optimization);
    const QPointer<OptimizationPlotDialog> shown(&dialog);
    QTest::keyClick(&dialog.plot(), Qt::Key_Escape);
    EXPECT_FALSE(dialog.isVisible());
    deliverDeferredDeletions();
    EXPECT_TRUE(shown.isNull());
}

TEST_F(OptimizationPlotDialogTest, APlotOpenWhenTheOptimizationDialogGoesGoesWithIt)
{
    const OptimizationDialogUnderTest test;
    auto                              optimization = std::make_unique<QDialog>();
    OptimizationPlotDialog&           dialog = test.show(optimizationResultModel(), *optimization);
    const QPointer<OptimizationPlotDialog> shown(&dialog);
    optimization.reset();
    EXPECT_TRUE(shown.isNull());
    deliverDeferredDeletions();
}

TEST_F(OptimizationPlotDialogTest, TheSizeAndPlaceAreRememberedForTheNextPlot)
{
    OptimizationDialogUnderTest                   test;
    const std::unique_ptr<OptimizationPlotDialog> dialog = test.make(optimizationResultModel());
    dialog->show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(dialog.get()));
    dialog->resize(kRememberedWidth, kRememberedHeight);
    QCoreApplication::processEvents();
    dialog->close();
    const Preferences* const windows =
        test.services().preferences().findNode(GuiPreferenceKeys::kNodeWindows);
    ASSERT_NE(windows, nullptr);
    EXPECT_TRUE(
        windows->get(WindowGeometry::key(QStringLiteral("OptimizationPlotDialog"))).has_value());

    const std::unique_ptr<OptimizationPlotDialog> next = test.make(optimizationResultModel());
    EXPECT_EQ(next->size(), QSize(kRememberedWidth, kRememberedHeight));
}

// OpenRocket bug 169: OpenRocket's "Plot path" fails on a 2D path none of whose points was
// evaluated (a start outside the unit square); here the dialog shows the evaluations without an
// optimum.
TEST_F(OptimizationPlotDialogTest, APathWithoutAnEvaluatedPointIsShown)
{
    const std::unique_ptr<QtRocket::Test::OptimizationPlotDesign> design =
        QtRocket::Test::makeOptimizationPlotDesign();
    const std::vector<FunctionEvaluationData> history{
        QtRocket::Test::optimizationPlotTwoDimensionalHistory().front()};
    const std::vector<OptimizationPoint>                   path{OptimizationPoint{-0.5, -0.5},
                                                                OptimizationPoint{-0.5, -0.5}};
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        QtRocket::Test::optimizationPlotNoseLength(*design, 0.05, 0.15),
        QtRocket::Test::optimizationPlotTubeLength(*design, 0.2, 0.4)};
    const StabilityParameter          stability(false, 0.3);
    const OptimizationDialogUnderTest test;
    QDialog                           optimization;
    OptimizationPlotDialog&           dialog =
        test.show(OptimizationPlotDialog::plotModel(
                      path, history, modifiers, stability,
                      unitGroup(UnitGroupId::STABILITY_CALIBERS).getDefaultUnit(), design->rocket),
                  optimization);
    const QPointer<OptimizationPlotDialog> shown(&dialog);
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_FALSE(dialog.plot().model().getOptimum().has_value());
    EXPECT_TRUE(Gui::Test::readAnnotations(dialog.plot().plotWidget()).texts.empty());
    dialog.closeButton().click();
    deliverDeferredDeletions();
    EXPECT_TRUE(shown.isNull());
}

}  // namespace

}  // namespace QtRocket::Gui
