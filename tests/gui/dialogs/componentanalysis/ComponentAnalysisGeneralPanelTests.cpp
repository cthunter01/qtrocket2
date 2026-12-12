// The General tab of the component analysis dialog (OpenRocket's ComponentAnalysisGeneralPanel):
// its controls, the Worst rule, one computation per pass of the event loop, the tables of "A simple
// model rocket" against OpenRocket's (A's pins, tests/core/componentanalysis/
// ComponentAnalysisTablesPins.h, from the probe component-analysis-tables), a row's component
// selected in the design window, the design view's CP conditions (kept after the close) and
// OpenRocket bug 135's display. OpenRocket's ComponentAnalysisGeneralPanelTest: its tool tip test
// is ComponentAnalysisTableModelTests.cpp's, its five static tests the core's
// (ComponentAnalysisTablesTests.cpp).

#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QFont>
#include <QGroupBox>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLatin1Char>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QModelIndex>
#include <QPushButton>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QTableView>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/componentanalysis/ComponentAnalysisTables.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisTableModel.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/ConfigurationComboBox.h"
#include "QtRocket/gui/widgets/RichTextHeaderView.h"
#include "QtRocket/gui/widgets/StageSelector.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"
#include "TestGuiServices.h"
#include "aero/BarrowmanTestRockets.h"
#include "componentanalysis/ComponentAnalysisTablesPins.h"
#include "dialogs/componentanalysis/ComponentAnalysisTestSupport.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using ComponentAnalysisGeneralPanelTest = Gui::Test::GuiTest;
using QtRocket::Test::DragPin;
using QtRocket::Test::RollPin;
using QtRocket::Test::StabilityPin;
using QtRocket::Test::TablesPin;

/// Delivers the queued calls (the coalesced computation).
void runPendingComputations()
{
    QCoreApplication::processEvents();
}

/// The texts of the QLabels of @p panel, in the order they were made.
[[nodiscard]] QStringList labelTexts(const QWidget& panel)
{
    QStringList texts;
    for (const QLabel* const label : panel.findChildren<QLabel*>())
    {
        if (!label->text().isEmpty())
        {
            texts.append(label->text());
        }
    }
    return texts;
}

/// The tab texts of @p tabs.
[[nodiscard]] QStringList tabTexts(const QTabWidget& tabs)
{
    QStringList texts;
    for (int tab = 0; tab < tabs.count(); ++tab)
    {
        texts.append(tabs.tabText(tab) + QStringLiteral(" / ") + tabs.tabToolTip(tab));
    }
    return texts;
}

/// What the row of @p panel named @p property shows over @p binding: whether its spin box, unit
/// selector and slider are all of the binding, whether the binding's unit group is @p group and
/// its unit the group's default, the binding's bounds, and whether the slider's mapping is linear
/// and its range.
[[nodiscard]] std::string rowFacts(const ComponentAnalysisGeneralPanel&  panel,
                                   const QString&                        property,
                                   const std::shared_ptr<DoubleBinding>& binding,
                                   const UnitGroup&                      group)
{
    const auto* spinBox  = panel.findChild<UnitSpinBox*>(property);
    const auto* selector = panel.findChild<UnitSelector*>(property);
    const auto* slider   = panel.findChild<ValueSlider*>(property);
    if (spinBox == nullptr || selector == nullptr || slider == nullptr)
    {
        return "missing widgets";
    }
    const bool bound = spinBox->binding() == binding && selector->binding() == binding &&
                       slider->binding() == binding;
    return std::format("bound {} group {} default {} [{}, {}] slider {} [{}, {}]", bound,
                       &binding->getUnitGroup() == &group,
                       &binding->getCurrentUnit() == &group.getDefaultUnit(), binding->minimum(),
                       binding->maximum(), slider->mapping().isLinear(), slider->mapping().getMin(),
                       slider->mapping().getMax());
}

/// rowFacts() of a row bound throughout in the default unit, from @p min to @p max, its linear
/// slider from @p sliderMin to @p sliderMax.
[[nodiscard]] std::string expectedRowFacts(double min, double max, double sliderMin,
                                           double sliderMax)
{
    return std::format("bound true group true default true [{}, {}] slider true [{}, {}]", min, max,
                       sliderMin, sliderMax);
}

/// The worst wind direction OpenRocket's panel would set for @p rocket as it opens (a
/// computation with Worst on from the theta 0); nullopt when it is 0.
[[nodiscard]] std::optional<double> openingWorstTheta(const Rocket& rocket)
{
    const Gui::Test::TestGuiServices services;
    const CAParameters               parameters(rocket, 0.0, services.services().preferences());
    FlightConditions                 conditions(rocket.getSelectedConfiguration());
    BarrowmanCalculator              calculator;
    return ComponentAnalysisTables::compute(rocket.getSelectedConfiguration(), calculator,
                                            parameters, true, conditions)
        .worstTheta();
}

/// Sets @p text as @p spinBox's edited text and commits it, as a user's typing ends.
void typeValue(UnitSpinBox& spinBox, const QString& text)
{
    QLineEdit* const editor = Gui::Test::editorOf(spinBox);
    ASSERT_NE(editor, nullptr);
    editor->setText(text);
    editor->setModified(true);
    EXPECT_TRUE(spinBox.commitEdit());
}

// ------------------------------------------------------------------------ pinned tables' texts

/// The text the drag table shows of @p cd, whose share is of @p reference.
[[nodiscard]] QString pinnedDragText(double cd, double reference)
{
    return ComponentAnalysisTableModel::numberText(cd) + QStringLiteral("  (") +
           QtStrings::fromUtf8(Strings::formatFixed(100 * cd / reference, 0)) +
           QStringLiteral("%)");
}

/// The texts of @p model's row @p row.
[[nodiscard]] QStringList rowTexts(const ComponentAnalysisTableModel& model, int row)
{
    QStringList texts;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        texts.append(model.data(model.index(row, column), Qt::DisplayRole).toString());
    }
    return texts;
}

/// The Stability rows of @p model against @p pins, in grams and centimetres.
void expectStabilityPins(const ComponentAnalysisTableModel& model,
                         std::span<const StabilityPin>      pins)
{
    const Unit& gram       = unitGroup(UnitGroupId::MASS).getDefaultUnit();
    const Unit& centimetre = unitGroup(UnitGroupId::LENGTH).getDefaultUnit();
    ASSERT_EQ(model.rowCount(), static_cast<int>(pins.size()));
    for (std::size_t row = 0; row < pins.size(); ++row)
    {
        const StabilityPin& pin = pins[row];
        const auto          at  = static_cast<int>(row);
        EXPECT_EQ(
            rowTexts(model, at),
            (QStringList{QtStrings::fromUtf8(pin.name),
                         ComponentAnalysisTableModel::numberText(gram.toUnit(pin.eachMass)),
                         ComponentAnalysisTableModel::numberText(gram.toUnit(pin.aggregateMass)),
                         ComponentAnalysisTableModel::numberText(centimetre.toUnit(pin.cg)),
                         ComponentAnalysisTableModel::numberText(centimetre.toUnit(pin.cp)),
                         ComponentAnalysisTableModel::numberText(pin.cna)}))
            << row;
        EXPECT_EQ(model.data(model.index(at, 0), ComponentAnalysisTableModel::kHierarchyDepthRole)
                      .toInt(),
                  pin.depth)
            << row;
        EXPECT_EQ(model.componentIdAt(at).has_value(), pin.kind != "Motor") << row;
    }
}

/// The Drag rows of @p model against @p pins.
void expectDragPins(const ComponentAnalysisTableModel& model, std::span<const DragPin> pins)
{
    ASSERT_EQ(model.rowCount(), static_cast<int>(pins.size()));
    ASSERT_FALSE(pins.empty());
    const double reference = pins.front().perInstanceCD;
    for (std::size_t row = 0; row < pins.size(); ++row)
    {
        const DragPin& pin = pins[row];
        EXPECT_EQ(
            rowTexts(model, static_cast<int>(row)),
            (QStringList{
                QtStrings::fromUtf8(pin.name), pinnedDragText(pin.pressureCD, reference),
                pinnedDragText(pin.baseCD, reference), pinnedDragText(pin.frictionCD, reference),
                row == 0 ? QString() : ComponentAnalysisTableModel::numberText(pin.perInstanceCD),
                ComponentAnalysisTableModel::numberText(pin.totalCD) + QStringLiteral("  (") +
                    QtStrings::fromUtf8(Strings::formatFixed(pin.totalShare, 0)) +
                    QStringLiteral("%)")}))
            << row;
    }
}

/// The Roll rows of @p model against @p pins.
void expectRollPins(const ComponentAnalysisTableModel& model, std::span<const RollPin> pins)
{
    ASSERT_EQ(model.rowCount(), static_cast<int>(pins.size()));
    for (std::size_t row = 0; row < pins.size(); ++row)
    {
        const RollPin& pin = pins[row];
        EXPECT_EQ(rowTexts(model, static_cast<int>(row)),
                  (QStringList{QtStrings::fromUtf8(pin.name),
                               ComponentAnalysisTableModel::numberText(pin.forcing),
                               ComponentAnalysisTableModel::numberText(pin.damping),
                               ComponentAnalysisTableModel::numberText(pin.total)}))
            << row;
    }
}

/// The pinned tables of @p design with or without Worst.
[[nodiscard]] const TablesPin* pinnedTables(std::string_view design, bool worst)
{
    for (const TablesPin& pin : QtRocket::Test::kTablesPins)
    {
        if (pin.design == design && pin.worst == worst)
        {
            return &pin;
        }
    }
    ADD_FAILURE() << "No pinned tables of " << design;
    return nullptr;
}

// ----------------------------------------------------------------------------------- the tests

TEST_F(ComponentAnalysisGeneralPanelTest, TheControlsAreOpenRockets)
{
    Gui::Test::CADesignView design(Gui::Test::caEstesAlphaIIIDocument());
    // The design view's rotation, before the opening computation turns it to the worst direction.
    const double                                   rotation = design.panel().figure().rotation();
    const std::unique_ptr<ComponentAnalysisDialog> dialog   = design.makeDialog();
    const ComponentAnalysisGeneralPanel&           panel    = dialog->generalPanel();
    EXPECT_EQ(panel.objectName(), QStringLiteral("generalTab"));

    EXPECT_EQ(
        labelTexts(panel),
        (QStringList{QStringLiteral("Wind direction:"), QStringLiteral("Angle of attack:"),
                     QStringLiteral("Mach number:"), QStringLiteral("Roll rate:"),
                     QStringLiteral("Active stages:"), QStringLiteral("Motor configuration:"),
                     QStringLiteral("Reference length:"), QStringLiteral("Reference area:")}));
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    EXPECT_EQ(rowFacts(panel, QStringLiteral("Theta"), panel.thetaBinding(),
                       unitGroup(UnitGroupId::ANGLE)),
              expectedRowFacts(0, 2 * std::numbers::pi, 0, 2 * std::numbers::pi));
    EXPECT_EQ(
        rowFacts(panel, QStringLiteral("AOA"), panel.aoaBinding(), unitGroup(UnitGroupId::ANGLE)),
        expectedRowFacts(0, std::numbers::pi, 0, std::numbers::pi));
    EXPECT_EQ(rowFacts(panel, QStringLiteral("Mach"), panel.machBinding(),
                       unitGroup(UnitGroupId::COEFFICIENT)),
              expectedRowFacts(0, 6, 0, 3));
    EXPECT_EQ(
        rowFacts(panel, QStringLiteral("RollRate"), panel.rollRateBinding(),
                 unitGroup(UnitGroupId::ROLL)),
        expectedRowFacts(-kInfinity, kInfinity, -40 * std::numbers::pi, 40 * std::numbers::pi));
    // The units chosen are the parameters' (the export writes them).
    EXPECT_EQ(panel.parameters().getThetaUnit(), &panel.thetaBinding()->getCurrentUnit());
    EXPECT_EQ(panel.parameters().getAOAUnit(), &panel.aoaBinding()->getCurrentUnit());
    EXPECT_EQ(panel.parameters().getMachUnit(), &panel.machBinding()->getCurrentUnit());
    EXPECT_EQ(panel.parameters().getRollRateUnit(), &panel.rollRateBinding()->getCurrentUnit());

    // The figure's rotation, no angle of attack, the preferences' Mach number, no roll; Worst on.
    EXPECT_EQ(panel.parameters().getInitialTheta(), rotation);
    EXPECT_EQ(panel.parameters().getAOA(), 0.0);
    EXPECT_EQ(panel.parameters().getMach(), design.services().preferences().getDefaultMach());
    EXPECT_EQ(panel.parameters().getRollRate(), 0.0);
    EXPECT_TRUE(panel.worstToggle().isCheckable());
    EXPECT_TRUE(panel.worstToggle().isChecked());
    EXPECT_EQ(panel.worstToggle().text(), QStringLiteral("Worst"));
    EXPECT_FALSE(panel.worstToggle().autoDefault());

    // The warnings: "No warnings." in grey italics.
    const auto* warnings = dynamic_cast<const QGroupBox*>(panel.warningList().parentWidget());
    ASSERT_NE(warnings, nullptr);
    EXPECT_EQ(warnings->title(), QStringLiteral("Warnings:"));
    EXPECT_EQ(panel.warningTexts(), QStringList{QStringLiteral("No warnings.")});
    const QListWidgetItem* const noWarnings = panel.warningList().item(0);
    ASSERT_NE(noWarnings, nullptr);
    EXPECT_TRUE(noWarnings->font().italic());
    EXPECT_EQ(noWarnings->foreground().color(), QColor(128, 128, 128));

    EXPECT_EQ(panel.stageSelector().objectName(), QStringLiteral("stageSelector"));
    EXPECT_EQ(&panel.stageSelector().rocket(), &design.rocket());
    EXPECT_EQ(panel.configurationComboBox().objectName(), QStringLiteral("configComboBox"));
    EXPECT_TRUE(panel.configurationComboBox().updatesRocketConfig());
    EXPECT_EQ(tabTexts(panel.analysisTabs()),
              (QStringList{QStringLiteral("Stability / Stability information"),
                           QStringLiteral("Drag characteristics / Drag characteristics"),
                           QStringLiteral("Roll dynamics / Roll dynamics")}));
    EXPECT_EQ(panel.analysisTabs().objectName(), QStringLiteral("analysisTabbedPane"));
    EXPECT_EQ(panel.stabilityTable().objectName(), QStringLiteral("stabilityTable"));
    EXPECT_NE(dynamic_cast<RichTextHeaderView*>(panel.dragTable().horizontalHeader()), nullptr);
    EXPECT_EQ(panel.rollTable().model(), &panel.rollModel());

    // The references, a point smaller: the conditions' values in their units.
    EXPECT_EQ(panel.referenceLengthSelector().display(), UnitSelector::Display::VALUE);
    EXPECT_EQ(panel.referenceLengthSelector().text(),
              QtStrings::fromUtf8(unitGroup(UnitGroupId::LENGTH)
                                      .getDefaultUnit()
                                      .toStringUnit(panel.conditions().getRefLength())));
    EXPECT_EQ(panel.referenceAreaSelector().text(),
              QtStrings::fromUtf8(unitGroup(UnitGroupId::AREA)
                                      .getDefaultUnit()
                                      .toStringUnit(panel.conditions().getRefArea())));
    EXPECT_LT(panel.referenceAreaSelector().font().pointSizeF(), panel.font().pointSizeF());
}

TEST_F(ComponentAnalysisGeneralPanelTest, WorstTakesTheWorstWindDirectionUntilTheUserSetsOne)
{
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::optional<double>                    worst  = openingWorstTheta(design.rocket());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    ComponentAnalysisGeneralPanel&                 panel  = dialog->generalPanel();

    // As it opens: the worst direction is the parameters' (Java's fake change), Worst stays on and
    // the design view turns to it (only when it moved: a set of the same theta is no change).
    EXPECT_TRUE(panel.worstToggle().isChecked());
    EXPECT_EQ(panel.parameters().getTheta(), worst.value_or(0.0));
    EXPECT_EQ(panel.tables().theta(), worst.value_or(0.0));
    EXPECT_EQ(panel.tables().worstTheta(), worst);
    EXPECT_EQ(std::isnan(design.panel().physics().cpTheta()), !worst.has_value());

    // The user's wind direction turns Worst off and computes there, and the design view turns.
    auto* thetaBox = panel.findChild<UnitSpinBox*>(QStringLiteral("Theta"));
    ASSERT_NE(thetaBox, nullptr);
    typeValue(*thetaBox, QStringLiteral("45"));
    EXPECT_FALSE(panel.worstToggle().isChecked());
    EXPECT_DOUBLE_EQ(panel.parameters().getTheta(), std::numbers::pi / 4);
    EXPECT_EQ(design.panel().physics().cpTheta(), panel.parameters().getTheta());
    EXPECT_EQ(design.panel().figure().rotation(), panel.parameters().getTheta());
    runPendingComputations();
    EXPECT_FALSE(panel.worstToggle().isChecked());
    EXPECT_EQ(panel.tables().theta(), panel.parameters().getTheta());

    // Worst again: the next computation takes the worst direction and keeps Worst on.
    panel.worstToggle().click();
    EXPECT_TRUE(panel.worstToggle().isChecked());
    runPendingComputations();
    EXPECT_TRUE(panel.worstToggle().isChecked());
    EXPECT_EQ(panel.parameters().getTheta(), worst.value_or(0.0));
    EXPECT_EQ(panel.tables().theta(), worst.value_or(0.0));

    // A change of the wind direction's unit is the user's too (Java's slider listener).
    auto* thetaUnit = panel.findChild<UnitSelector*>(QStringLiteral("Theta"));
    ASSERT_NE(thetaUnit, nullptr);
    thetaUnit->setSelectedUnit(unitGroup(UnitGroupId::ANGLE).getSIUnit());
    EXPECT_FALSE(panel.worstToggle().isChecked());
    EXPECT_EQ(panel.parameters().getThetaUnit(), &unitGroup(UnitGroupId::ANGLE).getSIUnit());
}

TEST_F(ComponentAnalysisGeneralPanelTest, ThereIsOneComputationPerPassOfTheEventLoop)
{
    // Java computes at every change event and every change of a model; here once per pass.
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    const ComponentAnalysisGeneralPanel&           panel  = dialog->generalPanel();
    const QSignalSpy computed(&panel, &ComponentAnalysisGeneralPanel::tablesComputed);

    panel.aoaBinding()->setValue(std::numbers::pi / 36);
    panel.machBinding()->setValue(0.8);
    panel.rollRateBinding()->setValue(1.0);
    design.rocket().getChild(0).setName("Booster");
    EXPECT_EQ(computed.count(), 0);
    runPendingComputations();
    EXPECT_EQ(computed.count(), 1);
    EXPECT_EQ(panel.conditions().getAOA(), std::numbers::pi / 36);
    EXPECT_EQ(panel.conditions().getMach(), 0.8);
    EXPECT_EQ(panel.conditions().getRollRate(), 1.0);
    EXPECT_EQ(panel.stabilityModel().index(1, 0).data().toString(), QStringLiteral("Booster"));

    // A click on Worst computes too.
    panel.worstToggle().click();
    runPendingComputations();
    EXPECT_EQ(computed.count(), 2);
    runPendingComputations();
    EXPECT_EQ(computed.count(), 2);
}

TEST_F(ComponentAnalysisGeneralPanelTest, TheTablesOfASimpleModelRocketAreOpenRockets)
{
    // ComponentAnalysisTablesProbe's TABLES of "A simple model rocket" at the wind direction 30
    // degrees, the angle of attack 5 degrees, Mach 0.8 and the roll rate 1 rad/s, set with Worst
    // off (setting the wind direction turns it off), as the tables show them.
    const TablesPin* const pin = pinnedTables("A simple model rocket.ork", false);
    ASSERT_NE(pin, nullptr);
    Gui::Test::CADesignView                        design(Gui::Test::caSimpleModelRocketDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    const ComponentAnalysisGeneralPanel&           panel  = dialog->generalPanel();
    panel.thetaBinding()->setValue(pin->theta);
    panel.aoaBinding()->setValue(pin->aoa);
    panel.machBinding()->setValue(pin->mach);
    panel.rollRateBinding()->setValue(pin->rollRate);
    runPendingComputations();
    EXPECT_FALSE(panel.worstToggle().isChecked());
    EXPECT_EQ(panel.tables().theta(), pin->theta);

    expectStabilityPins(panel.stabilityModel(), pin->stability);
    expectDragPins(panel.dragModel(), pin->drag);
    expectRollPins(panel.rollModel(), pin->roll);
    EXPECT_EQ(panel.warningTexts(), QStringList{QStringLiteral("No warnings.")});
    EXPECT_EQ(
        panel.referenceLengthSelector().text(),
        QtStrings::fromUtf8(
            unitGroup(UnitGroupId::LENGTH).getDefaultUnit().toStringUnit(pin->referenceLength)));
    EXPECT_EQ(panel.referenceAreaSelector().text(),
              QtStrings::fromUtf8(
                  unitGroup(UnitGroupId::AREA).getDefaultUnit().toStringUnit(pin->referenceArea)));
}

TEST_F(ComponentAnalysisGeneralPanelTest, TheParametersAreTheDesignViewsConditionsAfterTheCloseToo)
{
    // RocketPanel.onAOAChanged() and the others; the conditions stay when the dialog closes
    // (ComponentAnalysisGeneralPanel.java:546), and the closed tab sets none any more.
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog  = design.makeDialog();
    ComponentAnalysisGeneralPanel&                 panel   = dialog->generalPanel();
    const DesignPhysics&                           physics = design.panel().physics();
    EXPECT_TRUE(std::isnan(physics.cpAOA()));
    EXPECT_TRUE(std::isnan(physics.cpMach()));

    panel.aoaBinding()->setValue(std::numbers::pi / 36);
    panel.machBinding()->setValue(0.8);
    panel.rollRateBinding()->setValue(1.0);
    panel.thetaBinding()->setValue(std::numbers::pi / 6);
    EXPECT_EQ(physics.cpAOA(), std::numbers::pi / 36);
    EXPECT_EQ(physics.cpMach(), 0.8);
    EXPECT_EQ(physics.cpRoll(), 1.0);
    EXPECT_EQ(physics.cpTheta(), std::numbers::pi / 6);
    EXPECT_EQ(design.panel().figure().rotation(), std::numbers::pi / 6);

    dialog->close();
    EXPECT_TRUE(panel.isStopped());
    EXPECT_EQ(physics.cpAOA(), std::numbers::pi / 36);
    EXPECT_EQ(physics.cpMach(), 0.8);
    EXPECT_EQ(physics.cpRoll(), 1.0);
    EXPECT_EQ(physics.cpTheta(), std::numbers::pi / 6);

    const QSignalSpy computed(&panel, &ComponentAnalysisGeneralPanel::tablesComputed);
    panel.parameters().setAOA(0.1);
    design.rocket().getChild(0).setName("Booster");
    runPendingComputations();
    EXPECT_EQ(physics.cpAOA(), std::numbers::pi / 36);
    EXPECT_EQ(computed.count(), 0);
}

/// The row of @p model whose component is @p component; -1 for none.
[[nodiscard]] int rowOf(const ComponentAnalysisTableModel& model, const RocketComponent& component)
{
    for (int row = 0; row < model.rowCount(); ++row)
    {
        if (model.componentIdAt(row) == component.getId())
        {
            return row;
        }
    }
    return -1;
}

/// The first motor row of @p model; -1 for none.
[[nodiscard]] int motorRowOf(const ComponentAnalysisTableModel& model)
{
    for (int row = 0; row < model.rowCount(); ++row)
    {
        if (!model.componentIdAt(row).has_value())
        {
            return row;
        }
    }
    return -1;
}

/// Selects the rows @p rows of @p table, as the user's clicks do.
void selectRows(const QTableView& table, std::initializer_list<int> rows)
{
    QItemSelectionModel& selection = *table.selectionModel();
    selection.clearSelection();
    for (const int row : rows)
    {
        selection.select(table.model()->index(row, 0),
                         QItemSelectionModel::Select | QItemSelectionModel::Rows);
    }
}

/// Expects none of @p panel's tables to have a selected row or a current row.
void expectNoTableSelection(const ComponentAnalysisGeneralPanel& panel)
{
    for (const QTableView* const table :
         {&panel.stabilityTable(), &panel.dragTable(), &panel.rollTable()})
    {
        EXPECT_FALSE(table->selectionModel()->hasSelection()) << table->objectName().toStdString();
        EXPECT_FALSE(table->selectionModel()->currentIndex().isValid())
            << table->objectName().toStdString();
    }
}

TEST_F(ComponentAnalysisGeneralPanelTest, ARowSelectsItsComponentInTheWindow)
{
    // CAListSelectionListener: the first selected row's component (RocketPanel.
    // setSelectedComponent()), a motor's row nothing; by id.
    const Gui::Test::TestGuiServices services;
    WindowManager manager(services.services(), WindowManager::LastWindowBehaviour::EXIT);
    MainWindow&   window = manager.addDocument(Gui::Test::caEstesAlphaIIIDocument());
    RocketPanel*  view   = window.componentRocketPanel();
    ASSERT_NE(view, nullptr);
    ASSERT_NE(view->selectionModel(), nullptr);
    // A child of the window, deleted before it.
    const auto dialog = std::make_unique<ComponentAnalysisDialog>(
        window.document(), *view, services.services(), std::nullopt, &window);
    const ComponentAnalysisGeneralPanel& panel     = dialog->generalPanel();
    DocumentSelectionModel&              selection = *view->selectionModel();
    Rocket&                              rocket    = window.document().getRocket();
    const RocketComponent&               body      = Gui::Test::componentNamed(rocket, "Body Tube");
    const RocketComponent&               fins      = Gui::Test::componentNamed(rocket, "3 Fin Set");

    const int bodyRow = rowOf(panel.stabilityModel(), body);
    const int finRow  = rowOf(panel.stabilityModel(), fins);
    ASSERT_GE(bodyRow, 0);
    ASSERT_GE(finRow, 0);
    selectRows(panel.stabilityTable(), {finRow, bodyRow});
    EXPECT_EQ(selection.selectedComponentIds(), std::vector<Uuid>{body.getId()});
    selectRows(panel.dragTable(), {rowOf(panel.dragModel(), fins)});
    EXPECT_EQ(selection.selectedComponentIds(), std::vector<Uuid>{fins.getId()});
    selectRows(panel.rollTable(), {0});
    EXPECT_EQ(selection.selectedComponentIds(), std::vector<Uuid>{rocket.getId()});

    // A motor's row and no row clear the window's selection.
    selectRows(panel.stabilityTable(), {motorRowOf(panel.stabilityModel())});
    EXPECT_TRUE(selection.selectedComponentIds().empty());
    selectRows(panel.dragTable(), {rowOf(panel.dragModel(), fins)});
    EXPECT_EQ(selection.selectedComponentIds(), std::vector<Uuid>{fins.getId()});
    panel.dragTable().selectionModel()->clearSelection();
    EXPECT_TRUE(selection.selectedComponentIds().empty());

    // A computation clears every table's selection, and then the window's (Java's
    // fireTableDataChanged(): the JTable clears its selection, and CAListSelectionListener selects
    // getComponentForRow(-1), null). Until the review of run 2 this block asserted that the table
    // kept its rows and the window its selection, citing Java for it.
    selectRows(panel.stabilityTable(), {bodyRow});
    selectRows(panel.rollTable(), {0});
    EXPECT_EQ(selection.selectedComponentIds(), std::vector<Uuid>{rocket.getId()});
    panel.machBinding()->setValue(0.5);
    runPendingComputations();
    expectNoTableSelection(panel);
    EXPECT_TRUE(selection.selectedComponentIds().empty());

    // Without a table's selection, a computation leaves the window's alone (no table tells it).
    selection.setSelectedComponent(fins);
    panel.machBinding()->setValue(0.6);
    runPendingComputations();
    expectNoTableSelection(panel);
    EXPECT_EQ(selection.selectedComponentIds(), std::vector<Uuid>{fins.getId()});
}

/// Every cell of @p model as a line per row, read in every role a view reads (a cell that still
/// referred to a component an undo replaced would read freed memory: ASan).
[[nodiscard]] QStringList everyCellOf(const ComponentAnalysisTableModel& model)
{
    QStringList lines;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        QStringList cells;
        for (int column = 0; column < model.columnCount(); ++column)
        {
            const QModelIndex index = model.index(row, column);
            cells.append(model.data(index, Qt::DisplayRole).toString());
            cells.append(model.data(index, Qt::ToolTipRole).toString());
            cells.append(model.data(index, Qt::DecorationRole).isValid() ? QStringLiteral("icon")
                                                                         : QString());
            cells.append(
                model.data(index, ComponentAnalysisTableModel::kComponentIdRole).toString());
        }
        lines.append(cells.join(QLatin1Char('|')));
    }
    return lines;
}

/// Whether every row of @p model but a motor's is of a component of @p rocket.
[[nodiscard]] testing::AssertionResult everyRowIsOf(const ComponentAnalysisTableModel& model,
                                                    const Rocket&                      rocket)
{
    for (int row = 0; row < model.rowCount(); ++row)
    {
        const std::optional<Uuid> id = model.componentIdAt(row);
        if (id.has_value() && rocket.findComponent(*id) == nullptr)
        {
            return testing::AssertionFailure() << "row " << row << " is of no component";
        }
    }
    return testing::AssertionSuccess();
}

TEST_F(ComponentAnalysisGeneralPanelTest, AnUnsupportedStageSelectionShowsTheMassesAndTheReason)
{
    // OpenRocket bug 135: with only the inner boosters of the boosters on the boosters active,
    // OpenRocket's panel dies of a NullPointerException as it opens; here the masses and CGs are
    // shown with empty CP and CNa cells, no drag or roll rows, and the reason among the warnings.
    QtRocket::Test::TestBoostersOnBoostersRocket nested;
    std::unique_ptr<OpenRocketDocument>          document =
        OpenRocketDocumentFactory::createDocumentFromRocket(std::move(nested.rocket));
    document->getRocket().getSelectedConfiguration().setOnlyStage(
        QtRocket::Test::TestBoostersOnBoostersRocket::kInnerStageNumber);
    Gui::Test::CADesignView                        design(std::move(document));
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    const ComponentAnalysisGeneralPanel&           panel  = dialog->generalPanel();

    ASSERT_TRUE(panel.tables().forceAnalysisError().has_value());
    const ComponentAnalysisTableModel& stability = panel.stabilityModel();
    ASSERT_EQ(stability.rowCount(), 5);
    EXPECT_EQ(rowTexts(stability, 0).mid(4), (QStringList{QString(), QString()}));
    EXPECT_FALSE(rowTexts(stability, 0).at(2).isEmpty());
    EXPECT_EQ(panel.dragModel().rowCount(), 0);
    EXPECT_EQ(panel.rollModel().rowCount(), 0);
    ASSERT_FALSE(panel.warningTexts().isEmpty());
    EXPECT_EQ(panel.warningTexts().last(),
              QtStrings::fromUtf8(BarrowmanCalculator::unsupportedStageSelectionText(
                  "Inner Boosters", "Booster Stage", "Core Stage")));
}

TEST_F(ComponentAnalysisGeneralPanelTest, AnUndoWhileItIsOpenShowsTheDesignItRestores)
{
    // The dialog is modeless: an undo (Rocket::loadFrom(), every component replaced, with the
    // same ids) reaches it as a change of the rocket, and the rows, which keep component ids,
    // show the restored components. Worst off, so that the wind direction stays.
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    const ComponentAnalysisGeneralPanel&           panel  = dialog->generalPanel();
    panel.worstToggle().setChecked(false);
    panel.machBinding()->setValue(0.4);
    runPendingComputations();
    const QStringList stability = everyCellOf(panel.stabilityModel());
    const QStringList drag      = everyCellOf(panel.dragModel());

    design.document().addUndoPosition("Lengthen");
    auto& body =
        dynamic_cast<SymmetricComponent&>(Gui::Test::componentNamed(design.rocket(), "Body Tube"));
    body.setLength(2.0 * body.getLength());
    runPendingComputations();
    EXPECT_NE(everyCellOf(panel.stabilityModel()), stability);

    design.document().undo();
    runPendingComputations();
    EXPECT_EQ(everyCellOf(panel.stabilityModel()), stability);
    EXPECT_EQ(everyCellOf(panel.dragModel()), drag);
    EXPECT_TRUE(everyRowIsOf(panel.stabilityModel(), design.rocket()));
    EXPECT_TRUE(everyRowIsOf(panel.dragModel(), design.rocket()));
    EXPECT_TRUE(everyRowIsOf(panel.rollModel(), design.rocket()));
}

}  // namespace

}  // namespace QtRocket::Gui
