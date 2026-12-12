#include "QtRocket/gui/dialogs/componentanalysis/CAPlotDialog.h"

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QList>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Series.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "GuiTestSupport.h"
#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/dialogs/plot/PlotDialog.h"
#include "QtRocket/gui/plot/CAPlot.h"
#include "QtRocket/gui/plot/DataPlot.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/CAPlotModel.h"
#include "QtRocket/plot/PlotPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "TestGuiServices.h"
#include "dialogs/plot/PlotDialogTestSupport.h"
#include "goldens/GoldenExamples.h"
#include "plot/CAPlotGoldenChecks.h"
#include "plot/CAPlotGoldens.h"
#include "plot/CAPlotTestSupport.h"
#include "plot/PlotReadback.h"

// OpenRocket has no JUnit test of CAPlotDialog. It is PlotDialog with a CAPlot and no hook of its
// own (CAPlotDialog.java): what PlotDialog's controls do is in dialogs/plot/PlotDialogTests.cpp;
// here, what the component analysis plot's dialog is (its title, its controls, "Show events"
// doing nothing, its modality over the component analysis dialog) and, against OpenRocket's own
// plot (the core's goldens, tests/data/goldens/plots/ca-plots.json), the default plot the Plot /
// Export tab opens it with.

namespace QtRocket::Gui
{

namespace
{

using CAPlotDialogTest   = Gui::Test::GuiTest;
using CAPlotDialogGolden = Gui::Test::GuiTest;

/// The dialog of the hand-made design's three rows, as the Plot / Export tab makes it
/// (CAPlotDialog::plotModel()).
class DialogUnderTest
{
public:
    [[nodiscard]] Gui::Test::TestGuiServices& services() noexcept { return m_services; }

    /// A dialog of the plot (not shown).
    [[nodiscard]] std::unique_ptr<CAPlotDialog> make() const
    {
        auto dialog = std::make_unique<CAPlotDialog>(
            m_services.services(),
            CAPlotDialog::plotModel(m_design.data, Gui::Test::caThreeRows(m_design),
                                    m_design.rocket));
        dialog->plot().setReadoutHook(Gui::Test::silentReadout());
        return dialog;
    }

    /// The dialog shown over @p parent (CAPlotDialog::showPlot()).
    [[nodiscard]] CAPlotDialog& show(QWidget& parent) const
    {
        CAPlotDialog& dialog = CAPlotDialog::showPlot(
            m_services.services(),
            CAPlotDialog::plotModel(m_design.data, Gui::Test::caThreeRows(m_design),
                                    m_design.rocket),
            parent);
        dialog.plot().setReadoutHook(Gui::Test::silentReadout());
        return dialog;
    }

private:
    Gui::Test::TestGuiServices m_services;
    Gui::Test::CASweptDesign   m_design;
};

/// The marker of each series of @p plot.
[[nodiscard]] std::vector<rocketplot::Marker> markersOf(const rocketplot::PlotWidget& plot)
{
    std::vector<rocketplot::Marker> markers;
    for (const Gui::Test::SeriesReadback& series : Gui::Test::readAllSeries(plot))
    {
        markers.push_back(series.marker);
    }
    return markers;
}

/// The object names of @p parent's children of type T, in their order.
template <class T>
[[nodiscard]] QStringList namesOf(const QWidget& parent)
{
    QStringList names;
    for (const T* const child : parent.findChildren<T*>(Qt::FindDirectChildrenOnly))
    {
        names.append(child->objectName());
    }
    return names;
}

/// Delivers the deferred deletions.
void deleteLater()
{
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// The plot panel's preset ("Total CD vs. Mach number") with the components its row selector
/// chooses on @p rocket (none chosen: the rocket), as the Plot / Export tab opens with it.
[[nodiscard]] CAPlotConfiguration defaultPlotOn(const Rocket& rocket)
{
    CAPlotConfiguration preset = CAPlotConfiguration::defaultConfigurations().front();
    for (std::size_t row = 0; row < preset.getDataCount(); ++row)
    {
        const std::vector<RocketComponent*> offered = CADataType::calculateComponentsForType(
            rocket.getSelectedConfiguration(), preset.getType(row));
        preset.setPlotDataComponents(
            row, CAPlotConfiguration::retainValidComponentsOrRocket({}, offered));
    }
    return preset;
}

/// The differences between the dialog's default plot of "A simple model rocket" (the preset over
/// the default Mach range at the table's conditions) and OpenRocket's.
[[nodiscard]] std::string defaultPlotDifferences(std::size_t& compared)
{
    const Result<QtRocket::Test::GoldenCAPlotTable>& table = QtRocket::Test::goldenCAPlotTable();
    const QtRocket::Test::GoldenExample* const       example =
        QtRocket::Test::findGoldenExample("example-a-simple-model-rocket");
    if (!table || example == nullptr)
    {
        return "no table or no example";
    }
    const QtRocket::Test::GoldenCAPlot* const golden =
        table->find("example-a-simple-model-rocket", "preset");
    const Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
    if (golden == nullptr || !loaded)
    {
        return "no plot or no design";
    }
    const Rocket&        rocket = loaded->document->getRocket();
    Result<CADataBranch> sweep =
        QtRocket::Test::goldenCAPlotSweep(*golden, table->conditions, rocket,
                                          QtRocket::Test::goldenExampleEnvironment().preferences());
    if (!sweep)
    {
        return sweep.error().message;
    }
    const Gui::Test::TestGuiServices services;
    CAPlotDialog dialog(services.services(),
                        CAPlotDialog::plotModel(std::move(*sweep), defaultPlotOn(rocket), rocket));
    dialog.plot().setReadoutHook(Gui::Test::silentReadout());
    dialog.show();
    if (!QTest::qWaitForWindowExposed(&dialog))
    {
        return "the dialog is not shown";
    }
    return Gui::Test::compareCAPlotChart(dialog.plot(), *golden, compared);
}

TEST_F(CAPlotDialogTest, IsAWindowModalDialogTitledComponentAnalysisPlot)
{
    const DialogUnderTest               test;
    const std::unique_ptr<CAPlotDialog> dialog = test.make();
    // CAPlotPanel.doPlot(): trans.get("CAPlotPanel.lbl.PlotTitle"), JDialog(parent, name) and the
    // CAPlot's title; DOCUMENT_MODAL.
    EXPECT_EQ(CAPlotDialog::plotTitle(), QStringLiteral("Component Analysis Plot"));
    EXPECT_EQ(dialog->windowTitle(), QStringLiteral("Component Analysis Plot"));
    EXPECT_EQ(Gui::Test::readPlot(dialog->plot().plotWidget()).title,
              rocketplot::literalText(QStringLiteral("Component Analysis Plot")));
    EXPECT_EQ(dialog->windowModality(), Qt::WindowModal);
    EXPECT_EQ(dialog->objectName(), QStringLiteral("CAPlotDialog"));
    EXPECT_EQ(dialog->geometryName(), QStringLiteral("CAPlotDialog"));
    EXPECT_FALSE(dialog->isVisible());
}

TEST_F(CAPlotDialogTest, ItsChartIsTheComponentAnalysisPlot)
{
    const DialogUnderTest               test;
    const std::unique_ptr<CAPlotDialog> dialog = test.make();
    EXPECT_EQ(&dialog->chart(), static_cast<const DataPlot*>(&dialog->plot()));
    EXPECT_EQ(dialog->findChild<DataPlot*>(QStringLiteral("chartPanel")), &dialog->chart());
    // CAPlotDialog.create(): the plot of the sweep as the configuration says.
    const CAPlotModel& model = dialog->plot().model();
    EXPECT_EQ(model.getTitle(), "Component Analysis Plot");
    EXPECT_EQ(model.getSubtitle(), "Custom");
    EXPECT_EQ(model.getSeries().size(), 4U);
    EXPECT_EQ(dialog->plot().seriesCount(), 4U);
}

TEST_F(CAPlotDialogTest, HasPlotDialogsControlsAndNoOthers)
{
    // CAPlotDialog overrides none of PlotDialog's hooks: no warning under the help text, no
    // "Show errors", no stage box.
    const DialogUnderTest               test;
    const std::unique_ptr<CAPlotDialog> dialog = test.make();
    const QWidget* const bar = dialog->findChild<QWidget*>(QStringLiteral("buttons"));
    ASSERT_NE(bar, nullptr);
    EXPECT_EQ(namesOf<QCheckBox>(*bar),
              (QStringList{QStringLiteral("checkData"), QStringLiteral("checkEvents")}));
    EXPECT_EQ(namesOf<QPushButton>(*bar),
              (QStringList{QStringLiteral("zoomIn"), QStringLiteral("resetZoom"),
                           QStringLiteral("zoomOut"), QStringLiteral("exportImage"),
                           QStringLiteral("close")}));
    EXPECT_EQ(dialog->findChild<QComboBox*>(), nullptr);
    const QWidget* const rows = dialog->findChild<QWidget*>(QStringLiteral("controls"));
    ASSERT_NE(rows, nullptr);
    EXPECT_EQ(namesOf<StyledLabel>(*rows), QStringList{QStringLiteral("chartHelp")});
    EXPECT_EQ(dialog->showPointsBox().text(), QStringLiteral("Show data points"));
    EXPECT_EQ(dialog->showEventsBox().text(), QStringLiteral("Show events"));
    EXPECT_EQ(dialog->closeButton().text(), QStringLiteral("Close"));
}

TEST_F(CAPlotDialogTest, ShowEventsIsThereAndDrawsNothing)
{
    // As OpenRocket: the box is shown, checked as the preference says (true by default), and its
    // clicks are stored; the component analysis plot has no events (Plot.setShowEvents()).
    DialogUnderTest                     test;
    const std::unique_ptr<CAPlotDialog> dialog = test.make();
    QCheckBox&                          events = dialog->showEventsBox();
    EXPECT_TRUE(events.isVisibleTo(dialog.get()));
    EXPECT_TRUE(events.isChecked());
    const rocketplot::PlotWidget&        plot   = dialog->plot().plotWidget();
    const Gui::Test::AnnotationsReadback before = Gui::Test::readAnnotations(plot);
    ASSERT_EQ(before.lines.size(), 2U);

    events.click();
    EXPECT_FALSE(events.isChecked());
    EXPECT_FALSE(PlotPreferences::isShowEvents(test.services().preferences()));
    EXPECT_EQ(Gui::Test::readAnnotations(plot).lines, before.lines);
    events.click();
    EXPECT_TRUE(PlotPreferences::isShowEvents(test.services().preferences()));
    const Gui::Test::AnnotationsReadback after = Gui::Test::readAnnotations(plot);
    EXPECT_EQ(after.lines, before.lines);
    EXPECT_TRUE(after.events.empty());
    EXPECT_TRUE(after.icons.empty());
    EXPECT_EQ(Gui::Test::readAllSeries(plot).size(), 4U);
}

TEST_F(CAPlotDialogTest, ShowDataPointsMarksEverySquareAndStoresTheChoice)
{
    DialogUnderTest                     test;
    const std::unique_ptr<CAPlotDialog> dialog = test.make();
    using rocketplot::Marker;
    // The preference "Show data points": false by default.
    EXPECT_FALSE(dialog->showPointsBox().isChecked());
    EXPECT_EQ(markersOf(dialog->plot().plotWidget()), (std::vector<Marker>(4, Marker::NONE)));
    dialog->showPointsBox().click();
    EXPECT_TRUE(PlotPreferences::isShowPoints(test.services().preferences()));
    EXPECT_EQ(markersOf(dialog->plot().plotWidget()), (std::vector<Marker>(4, Marker::SQUARE)));
}

TEST_F(CAPlotDialogTest, TheBoxesOpenAsThePreferencesSay)
{
    DialogUnderTest test;
    PlotPreferences::setShowPoints(test.services().preferences(), true);
    PlotPreferences::setShowEvents(test.services().preferences(), false);
    const std::unique_ptr<CAPlotDialog> dialog = test.make();
    EXPECT_TRUE(dialog->showPointsBox().isChecked());
    EXPECT_TRUE(dialog->plot().showsPoints());
    EXPECT_FALSE(dialog->showEventsBox().isChecked());
    EXPECT_EQ(Gui::Test::readAnnotations(dialog->plot().plotWidget()).lines.size(), 2U);
}

TEST_F(CAPlotDialogTest, ShowPlotOpensItModalOverTheComponentAnalysisDialogAndDeletesItWhenClosed)
{
    const DialogUnderTest test;
    // The component analysis dialog that opens the plot.
    QDialog analysis;
    analysis.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&analysis));
    CAPlotDialog&                dialog = test.show(analysis);
    const QPointer<CAPlotDialog> shown(&dialog);
    EXPECT_EQ(dialog.parentWidget(), &analysis);
    EXPECT_TRUE(dialog.isWindow());
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_TRUE(dialog.isModal());
    EXPECT_EQ(dialog.windowModality(), Qt::WindowModal);
    dialog.closeButton().click();
    deleteLater();
    EXPECT_TRUE(shown.isNull());
}

TEST_F(CAPlotDialogTest, EscapeClosesAPlotShownAndDeletesIt)
{
    const DialogUnderTest        test;
    QDialog                      analysis;
    CAPlotDialog&                dialog = test.show(analysis);
    const QPointer<CAPlotDialog> shown(&dialog);
    QTest::keyClick(&dialog.chart(), Qt::Key_Escape);
    EXPECT_FALSE(dialog.isVisible());
    deleteLater();
    EXPECT_TRUE(shown.isNull());
}

TEST_F(CAPlotDialogTest, APlotOpenWhenTheComponentAnalysisDialogGoesGoesWithIt)
{
    const DialogUnderTest test;
    auto                  analysis = std::make_unique<QDialog>();
    analysis->show();
    CAPlotDialog&                dialog = test.show(*analysis);
    const QPointer<CAPlotDialog> shown(&dialog);
    ASSERT_TRUE(QTest::qWaitForWindowExposed(shown.data()));
    analysis.reset();
    EXPECT_TRUE(shown.isNull());
    deleteLater();
}

// The dialog's default plot of "A simple model rocket" (the plot panel's preset, the rocket chosen,
// over the default Mach range at the component analysis goldens' fixed conditions) is OpenRocket's
// plot "preset" of the example.
TEST_F(CAPlotDialogGolden, TheDefaultPlotIsOpenRockets)
{
    std::size_t compared = 0;
    EXPECT_EQ(defaultPlotDifferences(compared), "");
    EXPECT_GT(compared, std::size_t{400});
}

}  // namespace

}  // namespace QtRocket::Gui
