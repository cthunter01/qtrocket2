// The component analysis dialog's Plot / Export tab (OpenRocket's ComponentAnalysisPlotExportPanel
// with its CAPlotPanel, CAPlotTypeSelector and CAExportPanel; OpenRocket has no JUnit test of
// them): the X axis box and its ranges (OpenRocket bug 130, Min and Max bounding each other), the
// inner tabs and the OK button, a plot of "A simple model rocket" against the plot model of the
// same sweep, the sweep at the General tab's conditions now (bug 128), a chosen component removed
// while the dialog is open (bug 132), the export's bytes against the core's CsvExport and its
// question (bug 127), a sweep that fails (bug 135), and the settings kept for the next dialog.
// The core's sweep and plot model are tested against OpenRocket's in tests/core; the plot dialog
// in CAPlotDialogTests.cpp.

#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "DesignTextChecks.h"
#include "GuiTestSupport.h"
#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/componentanalysis/CAParameterSweep.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/CsvExport.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChoice.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChooser.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAExportPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAPlotDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAPlotPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAPlotTypeSelector.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h"
#include "QtRocket/gui/plot/CAPlot.h"
#include "QtRocket/gui/settings/CsvOptionPreferences.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/DataTypeComboBox.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/CAPlotModel.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "aero/BarrowmanTestRockets.h"
#include "dialogs/componentanalysis/ComponentAnalysisTestSupport.h"
#include "dialogs/plot/PlotDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using ComponentAnalysisPlotExportPanelTest = Gui::Test::GuiTest;
using Prompts                              = Gui::Test::ScriptedUserPrompts;

[[nodiscard]] const CADomainDataType& domain(CADataTypeId id)
{
    return CADomainDataType::get(id);
}

/// The texts of @p combo's items.
[[nodiscard]] QStringList itemTexts(const QComboBox& combo)
{
    QStringList texts;
    for (int index = 0; index < combo.count(); ++index)
    {
        texts.append(combo.itemText(index));
    }
    return texts;
}

/// The id of the first fin set of @p rocket (TestRockets' Estes Alpha III's "Fins", the
/// example's fin set).
[[nodiscard]] Uuid finSetIdOf(Rocket& rocket)
{
    std::optional<Uuid> id;
    rocket.forEach([&id](RocketComponent& component) {
        if (!id.has_value() && isFinSet(component.kind()))
        {
            id = component.getId();
        }
    });
    if (!id.has_value())
    {
        ADD_FAILURE() << "no fin set";
        return rocket.getId();
    }
    return *id;
}

/// Removes the component @p id from @p rocket (as the design window's Delete).
void removeComponent(Rocket& rocket, const Uuid& id)
{
    RocketComponent* const component = rocket.findComponent(id);
    ASSERT_NE(component, nullptr);
    static_cast<void>(component->getParent()->removeChild(component));
}

/// A chooser that answers @p answer and records what it was asked.
class ScriptedChooser
{
public:
    explicit ScriptedChooser(std::optional<std::vector<Uuid>> answer) : m_answer(std::move(answer))
    {
    }

    [[nodiscard]] CAComponentChooser::Chooser chooser()
    {
        return [this](QWidget* /*parent*/, const std::vector<Uuid>& offered,
                      const std::vector<Uuid>& selected) {
            m_offered  = offered;
            m_selected = selected;
            ++m_asked;
            return m_answer;
        };
    }

    [[nodiscard]] int                      asked() const noexcept { return m_asked; }
    [[nodiscard]] const std::vector<Uuid>& offered() const noexcept { return m_offered; }
    [[nodiscard]] const std::vector<Uuid>& selected() const noexcept { return m_selected; }

private:
    std::optional<std::vector<Uuid>> m_answer;
    std::vector<Uuid>                m_offered;
    std::vector<Uuid>                m_selected;
    int                              m_asked{0};
};

/// The plot dialog the Plot / Export tab of @p dialog opened, or null.
[[nodiscard]] CAPlotDialog* plotDialogOf(const ComponentAnalysisDialog& dialog)
{
    return dialog.findChild<CAPlotDialog*>();
}

/// Clicks the dialog's OK button on its Plot / Export tab's inner tab @p innerTab.
void clickOk(const ComponentAnalysisDialog& dialog, int innerTab)
{
    dialog.tabs().setCurrentIndex(1);
    dialog.plotExportPanel().tabs().setCurrentIndex(innerTab);
    ASSERT_NE(dialog.okButton(), nullptr);
    dialog.okButton()->click();
}

/// The sweep of @p panel's selected parameter over @p rocket at its parameters now, by a
/// calculator of its own.
[[nodiscard]] CADataBranch sweepOf(const ComponentAnalysisPlotExportPanel& panel,
                                   const Rocket& rocket, double min, double max, double delta)
{
    BarrowmanCalculator    calculator;
    const CAParameterSweep sweep(panel.parameters(), calculator, rocket);
    Result<CADataBranch>   branch = sweep.sweep(panel.selectedParameter(), min, max, delta);
    if (!branch.has_value())
    {
        ADD_FAILURE() << branch.error().message;
        return CADataBranch(std::string(CAParameterSweep::kBranchName));
    }
    return std::move(*branch);
}

/// The differences between the series of @p shown and of @p expected (names, x and y exactly).
[[nodiscard]] std::string seriesDifferences(const CAPlotModel& shown, const CAPlotModel& expected)
{
    if (shown.getSeries().size() != expected.getSeries().size())
    {
        return "the plots have another number of series";
    }
    std::string differences;
    for (std::size_t i = 0; i < shown.getSeries().size(); ++i)
    {
        const CAPlotModel::Series& a = shown.getSeries()[i];
        const CAPlotModel::Series& b = expected.getSeries()[i];
        if (a.name != b.name || a.componentId != b.componentId || a.x != b.x || a.y != b.y)
        {
            differences += "series " + std::to_string(i) + " (" + a.name + ") differs; ";
        }
    }
    return differences;
}

/// The bytes of the file @p file as text; empty, with a failure, when it cannot be read.
[[nodiscard]] std::string fileBytes(const std::filesystem::path& file)
{
    const Result<std::vector<std::byte>> bytes = readFile(file);
    if (!bytes.has_value())
    {
        ADD_FAILURE() << bytes.error().message;
        return {};
    }
    std::string text;
    for (const std::byte byte : *bytes)
    {
        text.push_back(static_cast<char>(byte));
    }
    return text;
}

/// The components chosen for the row @p row of @p panel's plot, none for none (GCC's -O3 sees a
/// null dereference in an EXPECT_EQ of an optional vector).
[[nodiscard]] std::vector<Uuid> rowComponents(const ComponentAnalysisPlotExportPanel& panel,
                                              std::size_t                             row)
{
    return panel.plotTab().getConfiguration().getComponents(row).value_or(std::vector<Uuid>{});
}

/// The answer of the file question: @p name in @p directory.
[[nodiscard]] UserPrompts::SaveFileAnswer csvFileIn(const QtRocket::Test::TempDir& directory,
                                                    const std::string&             name)
{
    return {.file               = directory.resolve(name),
            .directory          = directory.path(),
            .saveSimulationData = std::nullopt,
            .selectedNameFilter = FileNames::csvFilter(),
            .csvOptions         = std::nullopt};
}

/// How many prompts of @p kind @p prompts recorded.
[[nodiscard]] std::size_t promptCount(const Prompts& prompts, Prompts::Kind kind)
{
    std::size_t count = 0;
    for (const Prompts::Prompt& prompt : prompts.prompts())
    {
        if (prompt.kind == kind)
        {
            ++count;
        }
    }
    return count;
}

TEST_F(ComponentAnalysisPlotExportPanelTest, TheTabIsOpenRockets)
{
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    const ComponentAnalysisPlotExportPanel&        panel  = dialog->plotExportPanel();
    EXPECT_EQ(&dialog->plotExportTab(), &panel);
    EXPECT_EQ(panel.objectName(), QStringLiteral("plotExportTab"));
    EXPECT_GE(panel.minimumHeight(), ComponentAnalysisPlotExportPanel::kHeight);

    // "X axis:": CADomainDataType.ALL_DOMAIN_TYPES, the Mach number first selected.
    EXPECT_EQ(itemTexts(panel.parameterSelector()),
              (QStringList{QStringLiteral("Wind direction"), QStringLiteral("Mach number"),
                           QStringLiteral("Angle of attack"), QStringLiteral("Roll rate")}));
    EXPECT_EQ(&panel.selectedParameter(), &domain(CADataTypeId::MACH));
    EXPECT_EQ(panel.parameterSelector().toolTip(),
              QStringLiteral("The X axis (domain type) for the parameter sweep."));
    EXPECT_EQ(panel.minSpinner().toolTip(),
              QStringLiteral("Minimum value for the parameter sweep."));
    EXPECT_EQ(panel.maxSpinner().toolTip(),
              QStringLiteral("Maximum value for the parameter sweep."));
    EXPECT_EQ(panel.deltaSpinner().toolTip(),
              QStringLiteral("Step size (increments) for the parameter sweep."));
    EXPECT_EQ(panel.minBinding()->value(), 0.0);
    EXPECT_EQ(panel.maxBinding()->value(), 5.0);
    EXPECT_EQ(panel.deltaBinding()->value(), 0.025);

    // The inner tabs, and the OK button after them, shown on the Plot / Export tab only.
    EXPECT_EQ(panel.tabs().tabText(0), QStringLiteral("Plot"));
    EXPECT_EQ(panel.tabs().tabText(1), QStringLiteral("Export"));
    EXPECT_EQ(panel.tabs().widget(0), &panel.plotTab());
    EXPECT_EQ(panel.tabs().widget(1), &panel.exportTab());
    ASSERT_EQ(dialog->okButton(), &panel.okButton());
    EXPECT_EQ(panel.okButton().objectName(), QStringLiteral("okButton"));
    EXPECT_EQ(panel.okButton().text(), QStringLiteral("Plot"));
    EXPECT_FALSE(panel.okButton().isVisibleTo(dialog.get()));
    dialog->tabs().setCurrentIndex(1);
    EXPECT_TRUE(panel.okButton().isVisibleTo(dialog.get()));
    panel.tabs().setCurrentIndex(1);
    EXPECT_EQ(panel.okButton().text(), QStringLiteral("Export"));

    // The plot: the preset (its name's HTML removed) and "Custom", the total CD of the rocket.
    EXPECT_EQ(itemTexts(panel.plotTab().configurationSelector()),
              (QStringList{QStringLiteral("Total CD vs. Mach number"), QStringLiteral("Custom")}));
    EXPECT_FALSE(panel.plotTab().hasXAxisLine());
    ASSERT_EQ(panel.plotTab().selectorCount(), 1U);
    EXPECT_EQ(panel.plotTab().caSelector(0).typeSelector().shownText(), QStringLiteral("Total CD"));
    EXPECT_EQ(panel.plotTab().caSelector(0).componentChoice().namesText(),
              QtStrings::fromUtf8(design.rocket().getName()));
    EXPECT_EQ(rowComponents(panel, 0), std::vector<Uuid>{design.rocket().getId()});

    // The export: the ten types, their names with HTML, the "Components" column, the options.
    EXPECT_EQ(panel.types().size(), 10U);
    const CAExportPanel& exportTab = panel.exportTab();
    EXPECT_EQ(exportTab.rowCount(), 10U);
    EXPECT_EQ(exportTab.name(6), QStringLiteral("<html>Total C<sub>D</sub>"));
    EXPECT_EQ(exportTab.exportCheckBox(6)->accessibleName(), QStringLiteral("Total CD"));
    EXPECT_EQ(exportTab.selectedCount(), 0U);
    EXPECT_EQ(exportTab.componentChoice(0).namesText(),
              QtStrings::fromUtf8(design.rocket().getName()));
    EXPECT_EQ(exportTab.csvOptions().baseClassName(), "CAExportPanel");
    EXPECT_EQ(exportTab.csvOptions().optionCount(), 2U);
}

// The types' names are QtRocket's own HTML, which the export's table, whose names are plain text
// otherwise, is told of.
TEST_F(ComponentAnalysisPlotExportPanelTest, TheExportShowsNoTagOfItsTypesNames)
{
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    const CAExportPanel& exportTab                        = dialog->plotExportPanel().exportTab();
    ASSERT_EQ(exportTab.rowCount(), 10U);
    EXPECT_TRUE(Gui::Test::showsPlainly(*exportTab.nameLabel(6), QStringLiteral("Total CD")));
    for (std::size_t row = 0; row < exportTab.rowCount(); ++row)
    {
        EXPECT_TRUE(Gui::Test::showsPlainly(*exportTab.nameLabel(row),
                                            exportTab.exportCheckBox(row)->accessibleName()));
    }
}

TEST_F(ComponentAnalysisPlotExportPanelTest, MinAndMaxBoundEachOtherWithinTheDefaultRange)
{
    // OpenRocket bug 130: Java bounds new models by the values the user wrote last, so that a
    // narrowed range can never be widened again; here the bounds are the parameter's default
    // range. Min and Max bound each other (setMaxModel(), setMinModel()); the step is at least
    // the smallest step.
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    const ComponentAnalysisPlotExportPanel&        panel  = dialog->plotExportPanel();
    panel.maxBinding()->setValue(1.0);
    EXPECT_EQ(panel.minBinding()->maximum(), 1.0);
    panel.minBinding()->setValue(3.0);
    EXPECT_EQ(panel.minBinding()->value(), 1.0);
    EXPECT_EQ(panel.maxBinding()->minimum(), 1.0);
    panel.maxBinding()->setValue(-1.0);
    EXPECT_EQ(panel.maxBinding()->value(), 1.0);
    panel.minBinding()->setValue(0.5);
    panel.maxBinding()->setValue(0.25);
    EXPECT_EQ(panel.maxBinding()->value(), 0.5);
    panel.deltaBinding()->setValue(0.0);
    EXPECT_EQ(panel.deltaBinding()->value(), 0.001);
    panel.minBinding()->setValue(-1.0);
    EXPECT_EQ(panel.minBinding()->value(), 0.0);

    // Another parameter and back (Java: new models, bounded by the last values): the default
    // range again.
    panel.parameterSelector().setCurrentIndex(2);
    Q_EMIT panel.parameterSelector().activated(2);
    panel.parameterSelector().setCurrentIndex(1);
    Q_EMIT panel.parameterSelector().activated(1);
    panel.maxBinding()->setValue(6.0);
    EXPECT_EQ(panel.maxBinding()->value(), 5.0);
    EXPECT_EQ(panel.ranges().of(domain(CADataTypeId::MACH)).getMax(), 5.0);

    // A dialog of another design started from a narrowed range widens it too.
    ComponentAnalysisPlotExportPanel::Ranges narrowed;
    narrowed.of(domain(CADataTypeId::MACH)).setMax(2.0);
    narrowed.of(domain(CADataTypeId::MACH)).setMin(1.0);
    Gui::Test::CADesignView                        other(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> next = std::make_unique<ComponentAnalysisDialog>(
        other.document(), other.panel(), other.services().services(), std::nullopt, narrowed,
        nullptr);
    const ComponentAnalysisPlotExportPanel& kept = next->plotExportPanel();
    EXPECT_EQ(kept.minBinding()->value(), 1.0);
    EXPECT_EQ(kept.maxBinding()->value(), 2.0);
    EXPECT_EQ(next->ranges(), narrowed);
    kept.maxBinding()->setValue(5.0);
    kept.minBinding()->setValue(0.0);
    EXPECT_EQ(kept.ranges(), ComponentAnalysisPlotExportPanel::Ranges());
}

TEST_F(ComponentAnalysisPlotExportPanelTest, TheXAxisIsThePlotsDomainInTheDefaultUnits)
{
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    const ComponentAnalysisPlotExportPanel&        panel  = dialog->plotExportPanel();
    const UnitGroup&                               angles = unitGroup(UnitGroupId::ANGLE);

    // The wind direction: its range (0 to 2 pi in steps of pi/30) in degrees, the plot's domain.
    panel.parameterSelector().setCurrentIndex(0);
    Q_EMIT panel.parameterSelector().activated(0);
    EXPECT_EQ(&panel.selectedParameter(), &domain(CADataTypeId::WIND_DIRECTION));
    EXPECT_EQ(panel.maxBinding()->value(), 2 * std::numbers::pi);
    EXPECT_EQ(panel.deltaBinding()->value(), std::numbers::pi / 30);
    EXPECT_EQ(&panel.minUnitSelector().getSelectedUnit(), &angles.getDefaultUnit());
    EXPECT_EQ(&panel.plotTab().getConfiguration().getDomainAxisType(),
              &domain(CADataTypeId::WIND_DIRECTION));
    EXPECT_EQ(panel.plotTab().getConfiguration().getName(), "Custom");
    EXPECT_EQ(panel.plotTab().configurationSelector().currentIndex(), 1);

    // A unit chosen goes when the parameter is chosen again (Java's new models).
    panel.minUnitSelector().setSelectedUnit(angles.getSIUnit());
    EXPECT_EQ(&panel.minBinding()->getCurrentUnit(), &angles.getSIUnit());
    Q_EMIT panel.parameterSelector().activated(0);
    EXPECT_EQ(&panel.minBinding()->getCurrentUnit(), &angles.getDefaultUnit());

    // The preset over the Mach number takes the X axis back (onPlotConfigurationChanged()).
    panel.plotTab().configurationSelector().setCurrentIndex(0);
    EXPECT_EQ(&panel.selectedParameter(), &domain(CADataTypeId::MACH));
    EXPECT_EQ(&panel.plotTab().getConfiguration().getDomainAxisType(), &domain(CADataTypeId::MACH));
    EXPECT_EQ(panel.plotTab().getConfiguration().getNameKey(), "CAPlotConfiguration.TotalCD");
    EXPECT_EQ(panel.maxBinding()->value(), 5.0);
}

TEST_F(ComponentAnalysisPlotExportPanelTest, APlotOfASimpleModelRocketIsThePlotOfItsSweep)
{
    // CAPlotPanel.doPlot(): the sweep of the X axis' range, the plot of the configuration, in a
    // plot dialog over the component analysis dialog. OpenRocket bug 128: at the General tab's
    // conditions now (an angle of attack of 10 degrees changes the drag).
    Gui::Test::CADesignView                        design(Gui::Test::caSimpleModelRocketDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    const ComponentAnalysisPlotExportPanel&        panel  = dialog->plotExportPanel();
    // The preset's total CD and a row of the CNa, which the angle of attack changes.
    panel.plotTab().newYAxisPlotType();
    panel.plotTab().caSelector(1).typeSelector().setSelectedType(
        &CADataType::get(CADataTypeId::CNA));
    const CADataBranch atZero = sweepOf(panel, design.rocket(), 0.0, 5.0, 0.025);
    dialog->generalPanel().aoaBinding()->setValue(10 * std::numbers::pi / 180);

    clickOk(*dialog, ComponentAnalysisPlotExportPanel::kPlotIndex);
    CAPlotDialog* const plotDialog = plotDialogOf(*dialog);
    ASSERT_NE(plotDialog, nullptr);
    plotDialog->plot().setReadoutHook(Gui::Test::silentReadout());
    EXPECT_EQ(plotDialog->parentWidget(), dialog.get());
    EXPECT_EQ(plotDialog->windowModality(), Qt::WindowModal);

    const CAPlotModel expected =
        CAPlotDialog::plotModel(sweepOf(panel, design.rocket(), 0.0, 5.0, 0.025),
                                panel.plotTab().getConfiguration(), design.rocket());
    const CAPlotModel& shown = plotDialog->plot().model();
    EXPECT_EQ(shown.getSeries().size(), 2U);
    EXPECT_EQ(seriesDifferences(shown, expected), "");
    EXPECT_EQ(shown.getTitle(), "Component Analysis Plot");
    EXPECT_EQ(shown.getData().getLength(), 201U);
    const CAPlotModel before =
        CAPlotDialog::plotModel(atZero, panel.plotTab().getConfiguration(), design.rocket());
    EXPECT_NE(seriesDifferences(shown, before), "");
    // The sweep left the parameters and the design view as they were.
    EXPECT_EQ(panel.parameters().getAOA(), 10 * std::numbers::pi / 180);
    EXPECT_EQ(panel.parameters().getMach(), 0.3);
    plotDialog->reject();
}

TEST_F(ComponentAnalysisPlotExportPanelTest, AChosenComponentRemovedSinceIsDroppedFromPlotAndExport)
{
    // OpenRocket bug 132: Java's Plot fails with an IndexOutOfBoundsException and its Export with
    // a NullPointerException for a component chosen and then deleted in the window while the
    // modeless dialog stays open; here it is dropped, the rocket taking its place.
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    ComponentAnalysisPlotExportPanel&              panel  = dialog->plotExportPanel();
    const Uuid                                     fins   = finSetIdOf(design.rocket());
    ScriptedChooser                                chooser(std::vector<Uuid>{fins});
    panel.chooser().setChooser(chooser.chooser());
    panel.maxBinding()->setValue(0.5);
    panel.deltaBinding()->setValue(0.25);

    // The plot's row and the export's roll forcing coefficient get the fin set.
    panel.plotTab().caSelector(0).componentChoice().selectButton().click();
    EXPECT_EQ(rowComponents(panel, 0), std::vector<Uuid>{fins});
    const CAComponentChoice& rollChoice = panel.exportTab().componentChoice(7);
    rollChoice.selectButton().click();
    EXPECT_EQ(rollChoice.components(), std::vector<Uuid>{fins});
    EXPECT_EQ(chooser.asked(), 2);

    removeComponent(design.rocket(), fins);
    clickOk(*dialog, ComponentAnalysisPlotExportPanel::kPlotIndex);
    CAPlotDialog* const plotDialog = plotDialogOf(*dialog);
    ASSERT_NE(plotDialog, nullptr);
    plotDialog->plot().setReadoutHook(Gui::Test::silentReadout());
    const std::vector<Uuid> rocketOnly{design.rocket().getId()};
    EXPECT_EQ(rowComponents(panel, 0), rocketOnly);
    EXPECT_EQ(panel.plotTab().caSelector(0).componentChoice().namesText(),
              QtStrings::fromUtf8(design.rocket().getName()));
    ASSERT_EQ(plotDialog->plot().model().getSeries().size(), 1U);
    EXPECT_EQ(plotDialog->plot().model().getSeries().front().componentId, design.rocket().getId());
    plotDialog->reject();

    // The export of the roll forcing coefficient: the rocket's column, no question.
    const QtRocket::Test::TempDir directory;
    panel.exportTab().setSelected(7, true);
    design.services().prompts().answerSaveFile(csvFileIn(directory, "roll"));
    clickOk(*dialog, ComponentAnalysisPlotExportPanel::kExportIndex);
    EXPECT_EQ(rollChoice.components(), rocketOnly);
    EXPECT_TRUE(std::filesystem::exists(directory.resolve("roll.csv")));
    EXPECT_EQ(promptCount(design.services().prompts(), Prompts::Kind::YES_NO), 0U);
}

TEST_F(ComponentAnalysisPlotExportPanelTest, TheExportWritesTheCoresCsvAndAsksNothing)
{
    // CAExportPanel.doExport(): the sweep, the file (forced ".csv"), the options and ticks
    // stored, the ticked types with their components and units written by CSVExport. OpenRocket
    // bug 127: Java's inverted check asks "No components selected" at every export with a ticked
    // type; nothing is asked here, every ticked type having components.
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    ComponentAnalysisPlotExportPanel&              panel  = dialog->plotExportPanel();
    const Uuid                                     fins   = finSetIdOf(design.rocket());
    ScriptedChooser chooser(std::vector<Uuid>{fins, design.rocket().getId()});
    panel.chooser().setChooser(chooser.chooser());
    dialog->generalPanel().aoaBinding()->setValue(5 * std::numbers::pi / 180);
    panel.maxBinding()->setValue(1.0);
    panel.deltaBinding()->setValue(0.25);
    CAExportPanel& exportTab = panel.exportTab();
    exportTab.setSelected(0, true);  // CP, the fin set and the rocket
    exportTab.componentChoice(0).selectButton().click();
    exportTab.setSelected(6, true);  // the total CD of the rocket
    const Unit& millimetres = *unitGroup(UnitGroupId::LENGTH).getUnit("mm");
    exportTab.setSelectedUnit(0, millimetres);

    const QtRocket::Test::TempDir directory;
    design.services().prompts().answerSaveFile(csvFileIn(directory, "analysis"));
    clickOk(*dialog, ComponentAnalysisPlotExportPanel::kExportIndex);
    EXPECT_EQ(promptCount(design.services().prompts(), Prompts::Kind::YES_NO), 0U);
    EXPECT_EQ(promptCount(design.services().prompts(), Prompts::Kind::SAVE_FILE), 1U);

    // The same inputs through the core's export.
    std::ostringstream                   expected;
    const std::vector<const CADataType*> fields{&CADataType::get(CADataTypeId::CP_X),
                                                &CADataType::get(CADataTypeId::TOTAL_CD)};
    const std::vector<std::vector<Uuid>> components{{fins, design.rocket().getId()},
                                                    {design.rocket().getId()}};
    const std::vector<const Unit*> units{&millimetres,
                                         &unitGroup(UnitGroupId::COEFFICIENT).getDefaultUnit()};
    ASSERT_TRUE(CsvExport::exportCsv(
        expected, panel.parameters(), sweepOf(panel, design.rocket(), 0.0, 1.0, 0.25),
        panel.selectedParameter(), fields, components, units, design.services().preferences(),
        CsvExport::ComponentAnalysisOptions{}));
    EXPECT_EQ(fileBytes(directory.resolve("analysis.csv")), expected.str());

    // Stored: the ticks, the options, the default directory.
    const Preferences& preferences = design.services().preferences();
    EXPECT_TRUE(CsvOptionPreferences::isComponentAnalysisDataTypeExportSelected(
        preferences, CADataType::get(CADataTypeId::CP_X)));
    EXPECT_FALSE(CsvOptionPreferences::isComponentAnalysisDataTypeExportSelected(
        preferences, CADataType::get(CADataTypeId::CNA)));
    EXPECT_EQ(preferences.getString("csvOptions.CAExportPanel.0", "<absent>"), "true");
    EXPECT_EQ(preferences.getDefaultDirectory(), directory.path());

    // FileHelper.confirmWrite(): the file is there now; No leaves it as it was.
    design.services().prompts().answerSaveFile(csvFileIn(directory, "analysis.csv"));
    design.services().prompts().answerOverwrite(false);
    exportTab.setSelected(1, true);
    EXPECT_FALSE(panel.doExport());
    EXPECT_EQ(fileBytes(directory.resolve("analysis.csv")), expected.str());
    EXPECT_EQ(promptCount(design.services().prompts(), Prompts::Kind::OVERWRITE), 1U);
}

TEST_F(ComponentAnalysisPlotExportPanelTest, OnlyATickedTypeWithoutComponentsIsAskedAbout)
{
    // OpenRocket bug 127 (CAExportPanel.java:205: `if (!selectedComponents.isEmpty())`): the
    // question lists the ticked types left without components, none other.
    const CADataType&                    cp      = CADataType::get(CADataTypeId::CP_X);
    const CADataType&                    cna     = CADataType::get(CADataTypeId::CNA);
    const CADataType&                    totalCD = CADataType::get(CADataTypeId::TOTAL_CD);
    const std::vector<const CADataType*> types{&cp, &cna, &totalCD};
    const std::vector<std::vector<Uuid>> components{{Uuid::random()}, {}, {}};
    EXPECT_EQ(CAExportPanel::typesWithNoComponents(types, {true, false, true}, components),
              std::vector<const CADataType*>{&totalCD});
    EXPECT_TRUE(
        CAExportPanel::typesWithNoComponents(types, {true, false, false}, components).empty());

    const UserPrompts::Question question =
        CAExportPanel::missingComponentsQuestion(std::vector<const CADataType*>{&totalCD, &cna});
    EXPECT_EQ(question.severity, UserPrompts::Severity::WARNING);
    EXPECT_EQ(question.title, QStringLiteral("No components selected"));
    EXPECT_EQ(question.text,
              QString::fromUtf8("The following data type(s) have no selected components and will "
                                "be ignored during exporting:\n\n- Total CD\n- CN\xCE\xB1\n\nDo "
                                "you want to continue with the export?"));
}

TEST_F(ComponentAnalysisPlotExportPanelTest, ARowsChooserAndTypeKeepTheComponentsOffered)
{
    // CAPlotTypeSelector: "Select components" offers the type's components with the row's
    // selected; an empty confirmation gives the rocket; a new type keeps the components it has
    // (retainValidComponentsOrRocket()), else the rocket.
    Gui::Test::CADesignView                        design(Gui::Test::caEstesAlphaIIIDocument());
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    ComponentAnalysisPlotExportPanel&              panel  = dialog->plotExportPanel();
    const Uuid                                     fins   = finSetIdOf(design.rocket());
    const Uuid                                     rocket = design.rocket().getId();
    const CAPlotTypeSelector&                      row    = panel.plotTab().caSelector(0);

    ScriptedChooser nothing(std::vector<Uuid>{});
    panel.chooser().setChooser(nothing.chooser());
    row.componentChoice().selectButton().click();
    EXPECT_EQ(nothing.offered(),
              panel.chooser().offeredIds(CADataType::get(CADataTypeId::TOTAL_CD)));
    EXPECT_EQ(nothing.selected(), std::vector<Uuid>{rocket});
    EXPECT_EQ(rowComponents(panel, 0), std::vector<Uuid>{rocket});

    ScriptedChooser finsAndRocket(std::vector<Uuid>{fins, rocket});
    panel.chooser().setChooser(finsAndRocket.chooser());
    row.componentChoice().selectButton().click();
    EXPECT_EQ(rowComponents(panel, 0), (std::vector<Uuid>{fins, rocket}));
    EXPECT_EQ(row.componentChoice().namesText(),
              QtStrings::fromUtf8(design.rocket().findComponent(fins)->getName() + ", " +
                                  design.rocket().getName()));

    // The roll damping has values of both; a cancelled chooser changes nothing.
    row.typeSelector().setSelectedType(&CADataType::get(CADataTypeId::ROLL_DAMPING_COEFFICIENT));
    EXPECT_EQ(rowComponents(panel, 0), (std::vector<Uuid>{fins, rocket}));
    EXPECT_EQ(panel.plotTab().getConfiguration().getName(), "Custom");
    ScriptedChooser cancelled(std::nullopt);
    panel.chooser().setChooser(cancelled.chooser());
    row.componentChoice().selectButton().click();
    EXPECT_EQ(cancelled.asked(), 1);
    EXPECT_EQ(rowComponents(panel, 0), (std::vector<Uuid>{fins, rocket}));
}

TEST_F(ComponentAnalysisPlotExportPanelTest, ASweepThatFailsIsShownAndNothingIsMade)
{
    // OpenRocket bug 135: with only the inner boosters of the boosters on the boosters active,
    // Java's sweep fails with a NullPointerException; here its reason is shown, and neither a
    // plot nor a file question follows.
    QtRocket::Test::TestBoostersOnBoostersRocket nested;
    std::unique_ptr<OpenRocketDocument>          document =
        OpenRocketDocumentFactory::createDocumentFromRocket(std::move(nested.rocket));
    document->getRocket().getSelectedConfiguration().setOnlyStage(
        QtRocket::Test::TestBoostersOnBoostersRocket::kInnerStageNumber);
    Gui::Test::CADesignView                        design(std::move(document));
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    clickOk(*dialog, ComponentAnalysisPlotExportPanel::kPlotIndex);
    EXPECT_EQ(plotDialogOf(*dialog), nullptr);
    clickOk(*dialog, ComponentAnalysisPlotExportPanel::kExportIndex);
    const std::vector<Prompts::Prompt>& prompts = design.services().prompts().prompts();
    ASSERT_EQ(prompts.size(), 2U);
    EXPECT_EQ(prompts.at(0).kind, Prompts::Kind::MESSAGE);
    EXPECT_EQ(prompts.at(0).title, QStringLiteral("Component analysis"));
    EXPECT_TRUE(prompts.at(0)
                    .texts.join(QStringLiteral(" "))
                    .contains(QStringLiteral("cannot be made for this selection of stages")));
    EXPECT_EQ(prompts.at(1).kind, Prompts::Kind::MESSAGE);
}

TEST_F(ComponentAnalysisPlotExportPanelTest, ADialogStartsFromTheSettingsTheLastOneKept)
{
    // Java's Settings of the Plot / Export tab: the parameter, the inner tab, a copy of the plot
    // configuration, the export's ticks, units and components, the range's units.
    Gui::Test::CADesignView                  design(Gui::Test::caEstesAlphaIIIDocument());
    std::unique_ptr<ComponentAnalysisDialog> first = design.makeDialog();
    ComponentAnalysisPlotExportPanel&        panel = first->plotExportPanel();
    const Uuid                               fins  = finSetIdOf(design.rocket());
    ScriptedChooser                          chooser(std::vector<Uuid>{fins});
    panel.chooser().setChooser(chooser.chooser());
    panel.parameterSelector().setCurrentIndex(2);
    Q_EMIT panel.parameterSelector().activated(2);
    const UnitGroup& angles = unitGroup(UnitGroupId::ANGLE);
    panel.maxUnitSelector().setSelectedUnit(angles.getSIUnit());
    panel.plotTab().newYAxisPlotType();
    panel.plotTab().caSelector(1).componentChoice().selectButton().click();
    panel.exportTab().setSelected(3, true);
    panel.exportTab().componentChoice(3).selectButton().click();
    panel.exportTab().setSelectedUnit(0, *unitGroup(UnitGroupId::LENGTH).getUnit("mm"));
    panel.tabs().setCurrentIndex(1);
    first->close();
    const ComponentAnalysisDialog::Settings kept = first->settings();
    first.reset();

    const ComponentAnalysisPlotExportPanel::Settings& plotExport = kept.plotExport;
    EXPECT_EQ(plotExport.selectedParameter, &domain(CADataTypeId::AOA));
    EXPECT_EQ(plotExport.selectedTab, 1);
    EXPECT_EQ(plotExport.maxUnit, &angles.getSIUnit());
    EXPECT_EQ(plotExport.minUnit, &angles.getDefaultUnit());
    EXPECT_EQ(plotExport.plotConfiguration.has_value()
                  ? plotExport.plotConfiguration->getDataCount()
                  : std::size_t{0},
              2U);

    const std::unique_ptr<ComponentAnalysisDialog> next = design.makeDialog(kept);
    EXPECT_EQ(next->settings(), kept);
    const ComponentAnalysisPlotExportPanel& restored = next->plotExportPanel();
    EXPECT_EQ(&restored.selectedParameter(), &domain(CADataTypeId::AOA));
    EXPECT_EQ(&restored.maxBinding()->getCurrentUnit(), &angles.getSIUnit());
    EXPECT_EQ(restored.tabs().currentIndex(), 1);
    EXPECT_EQ(restored.okButton().text(), QStringLiteral("Export"));
    EXPECT_EQ(restored.plotTab().selectorCount(), 2U);
    EXPECT_EQ(restored.plotTab().caSelector(1).componentChoice().components(),
              std::vector<Uuid>{fins});
    EXPECT_TRUE(restored.exportTab().isSelected(3));
    EXPECT_EQ(restored.exportTab().componentChoice(3).components(), std::vector<Uuid>{fins});
    EXPECT_EQ(restored.exportTab().unit(0).getUnit(), "mm");
}

TEST_F(ComponentAnalysisPlotExportPanelTest, TheChosenComponentsAreNamedAsPlainText)
{
    const std::string       name = Gui::Test::pictureName();
    Gui::Test::CADesignView design(Gui::Test::caEstesAlphaIIIDocument());
    design.rocket().setName(name);
    const std::unique_ptr<ComponentAnalysisDialog> dialog = design.makeDialog();
    const QStringList                              loads  = Gui::Test::textsThatLoad(*dialog);
    EXPECT_EQ(loads, QStringList());
    const CAComponentChoice& choice =
        dialog->plotExportPanel().plotTab().caSelector(0).componentChoice();
    EXPECT_EQ(choice.namesText(), QtStrings::fromUtf8(name));
}

}  // namespace

}  // namespace QtRocket::Gui
