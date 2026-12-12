// The component analysis dialog's shell (OpenRocket's ComponentAnalysisDialog; OpenRocket has no
// JUnit test of it): its title, tabs and buttons, how it closes, and the settings a dialog keeps
// for the next one of the same design (Java's statics retainedDocument and retainedSettings, kept
// by main/ComponentAnalysisRequests). The General tab's own behaviour is in
// ComponentAnalysisGeneralPanelTests.cpp.

#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

#include <QDialog>
#include <QList>
#include <QPushButton>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QTest>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/componentanalysis/CADomainRange.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAExportPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/settings/CsvOptionPreferences.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/componentanalysis/ComponentAnalysisTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using ComponentAnalysisDialogTest = Gui::Test::GuiTest;

/// The texts of @p tabs' tabs.
[[nodiscard]] QStringList tabTextsOf(const QTabWidget& tabs)
{
    QStringList texts;
    for (int tab = 0; tab < tabs.count(); ++tab)
    {
        texts.append(tabs.tabText(tab));
    }
    return texts;
}

/// Whether a push button of @p dialog is or may become the default one (Enter would click it).
[[nodiscard]] bool hasADefaultButton(const QDialog& dialog)
{
    return std::ranges::any_of(dialog.findChildren<QPushButton*>(), [](const QPushButton* button) {
        return button->isDefault() || button->autoDefault();
    });
}

TEST_F(ComponentAnalysisDialogTest, TheDialogIsOpenRockets)
{
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    EXPECT_EQ(dialog->objectName(), QStringLiteral("componentAnalysisDialog"));
    EXPECT_EQ(dialog->windowTitle(), QStringLiteral("Component analysis"));
    EXPECT_FALSE(dialog->isModal());
    EXPECT_EQ(&dialog->document(), &design.document());
    EXPECT_EQ(dialog->rocketPanel(), &design.panel());

    EXPECT_EQ(dialog->tabs().objectName(), QStringLiteral("tabbedPane"));
    EXPECT_EQ(tabTextsOf(dialog->tabs()),
              (QStringList{QStringLiteral("General"), QStringLiteral("Plot / Export")}));
    EXPECT_EQ(dialog->tabs().widget(0), &dialog->generalPanel());
    EXPECT_EQ(dialog->tabs().widget(1), &dialog->plotExportTab());
    EXPECT_EQ(&dialog->plotExportTab(), &dialog->plotExportPanel());
    EXPECT_EQ(dialog->plotExportTab().objectName(), QStringLiteral("plotExportTab"));
    EXPECT_EQ(dialog->tabs().currentIndex(), 0);

    EXPECT_EQ(dialog->closeButton().text(), QStringLiteral("Close"));
    EXPECT_EQ(dialog->closeButton().objectName(), QStringLiteral("closeButton"));
    EXPECT_FALSE(hasADefaultButton(*dialog));
    // The Plot / Export tab's OK button ("tag cancel", after Close), shown on that tab only (the
    // Plot / Export tab of run 2's part G4 gives it: before it there was none).
    const QPushButton* const ok = dialog->okButton();
    ASSERT_NE(ok, nullptr);
    EXPECT_EQ(ok->text(), QStringLiteral("Plot"));
    EXPECT_EQ(ok->parentWidget(), dialog->closeButton().parentWidget());
    EXPECT_FALSE(ok->isVisibleTo(dialog.get()));
    dialog->tabs().setCurrentIndex(1);
    EXPECT_TRUE(ok->isVisibleTo(dialog.get()));
    dialog->showOkButton(false);
    EXPECT_FALSE(ok->isVisibleTo(dialog.get()));
    EXPECT_FALSE(dialog->isClosed());
}

TEST_F(ComponentAnalysisDialogTest, EscapeCloseAndTheWindowsCloseEndIt)
{
    // Java: Escape (GUIUtil.installEscapeCloseOperation()), Close (dispose()) and the window's
    // close (DISPOSE_ON_CLOSE) close it; its windowClosed listeners end the General tab.
    Gui::Test::CADesignView design(Gui::Test::caEstesAlphaIIIDocument());

    const std::unique_ptr<ComponentAnalysisDialog> escaped = design.makeDialog();
    const QSignalSpy                               escapedSpy(escaped.get(), &QDialog::finished);
    QTest::keyClick(escaped.get(), Qt::Key_Escape);
    EXPECT_EQ(escapedSpy.count(), 1);
    EXPECT_TRUE(escaped->isClosed());
    EXPECT_TRUE(escaped->generalPanel().isStopped());

    const std::unique_ptr<ComponentAnalysisDialog> closed = design.makeDialog();
    const QSignalSpy                               closedSpy(closed.get(), &QDialog::finished);
    closed->closeButton().click();
    EXPECT_EQ(closedSpy.count(), 1);
    EXPECT_TRUE(closed->isClosed());
    EXPECT_TRUE(closed->generalPanel().isStopped());

    const std::unique_ptr<ComponentAnalysisDialog> windowClosed = design.makeDialog();
    const QSignalSpy windowClosedSpy(windowClosed.get(), &QDialog::finished);
    windowClosed->show();
    EXPECT_TRUE(windowClosed->close());
    EXPECT_EQ(windowClosedSpy.count(), 1);
    EXPECT_TRUE(windowClosed->isClosed());
    EXPECT_TRUE(windowClosed->generalPanel().isStopped());
    EXPECT_FALSE(windowClosed->isVisible());

    // A dialog closed before it was shown ends too (finished() tells nothing then).
    const std::unique_ptr<ComponentAnalysisDialog> hidden = design.makeDialog();
    EXPECT_TRUE(hidden->close());
    EXPECT_TRUE(hidden->isClosed());
    EXPECT_TRUE(hidden->generalPanel().isStopped());
}

TEST_F(ComponentAnalysisDialogTest, AClosedDialogKeepsItsSettingsForTheNextOne)
{
    // Java's DialogSettings: the outer tab, and the General tab's conditions, their units, Worst
    // and the table's tab, captured when the dialog closes.
    Gui::Test::CADesignView                  design(Gui::Test::caEstesAlphaIIIDocument());
    std::unique_ptr<ComponentAnalysisDialog> first = design.makeDialog();
    const ComponentAnalysisGeneralPanel&     panel = first->generalPanel();
    const UnitGroup&                         angle = unitGroup(UnitGroupId::ANGLE);
    const UnitGroup&                         roll  = unitGroup(UnitGroupId::ROLL);
    // The wind direction in radians (Worst goes off), the roll rate in rad/s.
    first->generalPanel()
        .findChild<UnitSelector*>(QStringLiteral("Theta"))
        ->setSelectedUnit(angle.getSIUnit());
    first->generalPanel()
        .findChild<UnitSelector*>(QStringLiteral("RollRate"))
        ->setSelectedUnit(roll.getSIUnit());
    panel.thetaBinding()->setValue(1.0);
    panel.aoaBinding()->setValue(0.1);
    panel.machBinding()->setValue(1.5);
    panel.rollRateBinding()->setValue(2.0);
    panel.analysisTabs().setCurrentIndex(2);
    first->tabs().setCurrentIndex(1);

    ComponentAnalysisDialog::Settings expected{
        .selectedTab = 1,
        .general     = {.theta         = 1.0,
                        .aoa           = 0.1,
                        .mach          = 1.5,
                        .rollRate      = 2.0,
                        .thetaUnit     = &angle.getSIUnit(),
                        .aoaUnit       = &angle.getDefaultUnit(),
                        .machUnit      = &unitGroup(UnitGroupId::COEFFICIENT).getDefaultUnit(),
                        .rollRateUnit  = &roll.getSIUnit(),
                        .worstSelected = false,
                        .selectedTab   = 2},
        .plotExport  = {}};
    // The Plot / Export tab's own, as they are (run 2's part G4 added them; its kept settings are
    // tested in ComponentAnalysisPlotExportPanelTests.cpp).
    expected.plotExport = first->plotExportPanel().settings();
    EXPECT_EQ(first->settings(), expected);
    first->close();
    // What it closed with, whatever comes after.
    panel.analysisTabs().setCurrentIndex(0);
    EXPECT_EQ(first->settings(), expected);
    first.reset();

    // A dialog of another design view (another window of the same design) starts from them;
    // its design view hears none of them (Java sets them before its listener).
    Gui::Test::CADesignView                        other(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> next = other.makeDialog(expected);
    // The outer tab and the General tab's settings as they were. (The Plot / Export tab's, which
    // run 2's part G4 added, keep chosen components by id, which this other document's components
    // do not have, so that its rows take its rocket: its kept settings are compared within one
    // design in ComponentAnalysisPlotExportPanelTests.cpp.)
    EXPECT_EQ(next->settings().selectedTab, expected.selectedTab);
    EXPECT_EQ(next->settings().general, expected.general);
    EXPECT_EQ(next->tabs().currentIndex(), 1);
    const ComponentAnalysisGeneralPanel& kept = next->generalPanel();
    EXPECT_FALSE(kept.worstToggle().isChecked());
    EXPECT_EQ(&kept.thetaBinding()->getCurrentUnit(), &angle.getSIUnit());
    EXPECT_EQ(kept.parameters().getThetaUnit(), &angle.getSIUnit());
    EXPECT_EQ(kept.analysisTabs().currentIndex(), 2);
    EXPECT_EQ(kept.tables().theta(), 1.0);
    EXPECT_TRUE(std::isnan(other.panel().physics().cpAOA()));
    EXPECT_TRUE(std::isnan(other.panel().physics().cpTheta()));
}

TEST_F(ComponentAnalysisDialogTest, ClosingStoresTheExportsChoicesUnlessItsWindowCloses)
{
    // Java's windowClosed listener: getSettings() of the Plot / Export tab stores the export's
    // ticks and CSV options, unless hideDialog() (the window closes) set retainSettingsOnClose
    // false. The sweep ranges outlive the dialog either way (Java's statics).
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> kept = design.makeDialog();
    EXPECT_TRUE(kept->retainsSettingsOnClose());
    kept->plotExportPanel().exportTab().setSelected(1, true);
    kept->plotExportPanel().maxBinding()->setValue(2.0);
    kept->close();
    const CADataType& cna = CADataType::get(CADataTypeId::CNA);
    EXPECT_TRUE(CsvOptionPreferences::isComponentAnalysisDataTypeExportSelected(
        design.services().preferences(), cna));
    EXPECT_EQ(design.services().preferences().getString("csvOptions.CAExportPanel.1", ""), "true");
    EXPECT_EQ(kept->ranges().of(CADomainDataType::get(CADataTypeId::MACH)).getMax(), 2.0);

    const std::unique_ptr<ComponentAnalysisDialog> hidden = design.makeDialog();
    EXPECT_TRUE(hidden->plotExportPanel().exportTab().isSelected(1));
    hidden->plotExportPanel().exportTab().setSelected(1, false);
    hidden->setRetainSettingsOnClose(false);
    hidden->close();
    EXPECT_TRUE(CsvOptionPreferences::isComponentAnalysisDataTypeExportSelected(
        design.services().preferences(), cna));
}

TEST_F(ComponentAnalysisDialogTest, TheDesignViewMustShowTheDesign)
{
    Gui::Test::CADesignView                   design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<OpenRocketDocument> other = OpenRocketDocumentFactory::createNewRocket();
    EXPECT_THROW(static_cast<void>(std::make_unique<ComponentAnalysisDialog>(
                     *other, design.panel(), design.services().services(), std::nullopt, nullptr)),
                 BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
