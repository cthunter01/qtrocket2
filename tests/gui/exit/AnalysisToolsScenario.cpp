#include "exit/AnalysisToolsScenario.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractButton>
#include <QAbstractItemModel>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QGridLayout>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QList>
#include <QMenu>
#include <QModelIndex>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QSpinBox>
#include <QString>
#include <QTableView>
#include <QTest>
#include <QWidget>
#include <Qt>

#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/IntBinding.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionPanel.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionBuilderDialog.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionSelectorDialog.h"
#include "QtRocket/gui/dialogs/customexpression/OperatorSelector.h"
#include "QtRocket/gui/dialogs/customexpression/VariableSelector.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTable.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionParameterModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionComboBox.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConfigDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExtensionList.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExtensionMenu.h"
#include "QtRocket/gui/dialogs/simulation/SimulationOptionsPanel.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/ComponentAnalysisRequests.h"
#include "QtRocket/gui/main/CustomExpressionRequests.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/simulation/SimulationPanel.h"
#include "QtRocket/gui/simulation/SimulationTableView.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/IconButton.h"
#include "QtRocket/gui/widgets/IntSpinBox.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Config.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Strings.h"
#include "dialogs/optimization/OptimizationDialogInput.h"
#include "exit/AnalysisExitSupport.h"
#include "exit/DesignTabScenario.h"
#include "exit/FromScratchScenario.h"
#include "exit/ScenarioInput.h"
#include "goldens/GoldenGeometry.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GoldenOptimizer.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::GuiAnalysisToolsState;
using QtRocket::Test::GuiComponentAnalysisAnswer;
using QtRocket::Test::GuiComponentAnalysisState;
using QtRocket::Test::GuiConditionEdit;
using QtRocket::Test::GuiConfiguratorAnswer;
using QtRocket::Test::GuiConfiguratorEdit;
using QtRocket::Test::GuiConfiguratorFieldState;
using QtRocket::Test::GuiCopyMenuState;
using QtRocket::Test::GuiCustomExpressionsDialogState;
using QtRocket::Test::GuiExpressionBuilderAnswer;
using QtRocket::Test::GuiExpressionBuilderState;
using QtRocket::Test::GuiExpressionEdit;
using QtRocket::Test::GuiExpressionEditKind;
using QtRocket::Test::GuiExtensionRowState;
using QtRocket::Test::GuiExtensionsPanelState;
using QtRocket::Test::GuiLandingDispersionAnswer;
using QtRocket::Test::GuiLandingDispersionState;
using QtRocket::Test::GuiMonteCarloEdit;
using QtRocket::Test::GuiOptimizationDialogState;
using QtRocket::Test::GuiOptimizationEdit;
using QtRocket::Test::GuiOptimizationEditKind;
using QtRocket::Test::GuiOptimizationValueState;
using QtRocket::Test::GuiQuestion;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiSelectorState;
using QtRocket::Test::GuiSettingsDialogState;
using QtRocket::Test::GuiSettingsEdit;
using QtRocket::Test::GuiSettingsEditKind;
using QtRocket::Test::GuiStepKind;
using QtRocket::Test::GuiStepRecord;
namespace Input = ScenarioInput;

/// How many turns of the event loop a run of the optimizer may take before the step fails (a
/// stability run of the scenario takes a few dozen: one evaluation per turn).
constexpr int kMaxOptimizationTurns = 100000;

/// @p text as UTF-8.
[[nodiscard]] std::string utf8(const QString& text)
{
    return QtStrings::toUtf8(text);
}

/// The text of a LED as the records write it (the tool's icon descriptions).
[[nodiscard]] std::string_view ledText(Icons::Led led)
{
    return led == Icons::Led::GREEN ? "OK" : "Bad";
}

/// @p value in Java's Double.toString.
[[nodiscard]] std::string javaText(double value)
{
    return Strings::javaDoubleToString(value);
}

/// The Monte Carlo parameter of the saver's name @p name; nullopt for none.
[[nodiscard]] std::optional<MonteCarloParameter> parameterNamed(std::string_view name)
{
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        if (orkName(parameter) == name)
        {
            return parameter;
        }
    }
    return std::nullopt;
}

/// The distribution of the saver's name @p name; nullopt for none.
[[nodiscard]] std::optional<MonteCarloDistribution> distributionNamed(std::string_view name)
{
    for (const MonteCarloDistribution distribution : kAllMonteCarloDistributions)
    {
        if (orkName(distribution) == name)
        {
            return distribution;
        }
    }
    return std::nullopt;
}

/// A simulation's extensions as an edit must change them: the objects, and each one's id and
/// configuration.
struct ExtensionsSnapshot
{
    std::vector<const SimulationExtension*> objects;
    std::vector<std::string>                ids;
    std::vector<Config>                     configs;
};

[[nodiscard]] ExtensionsSnapshot extensionsSnapshot(const Simulation& simulation)
{
    ExtensionsSnapshot snapshot;
    for (const std::shared_ptr<SimulationExtension>& extension :
         simulation.getSimulationExtensions())
    {
        snapshot.objects.push_back(extension.get());
        snapshot.ids.push_back(extension->getId());
        snapshot.configs.push_back(extension->getConfig());
    }
    return snapshot;
}

/// Whether @p before and @p after hold the same extensions with the same configurations.
[[nodiscard]] bool sameExtensions(const ExtensionsSnapshot& before, const ExtensionsSnapshot& after)
{
    if (before.objects != after.objects || before.ids != after.ids)
    {
        return false;
    }
    for (std::size_t at = 0; at < before.configs.size(); ++at)
    {
        if (!before.configs[at].sameEntries(after.configs[at]))
        {
            return false;
        }
    }
    return true;
}

/// The texts of @p path joined as chooseExtensionMenuItem() takes them ("Launch conditions >
/// Air-start").
[[nodiscard]] std::string menuPath(const std::vector<std::string>& path)
{
    std::string text;
    for (const std::string& part : path)
    {
        text += (text.empty() ? "" : " > ") + part;
    }
    return text;
}

/// Every action of @p menu and of its submenus, enabled (the tool refuses a disabled submenu or
/// item of the path): the first disabled one's text, or "".
[[nodiscard]] std::string disabledOnPath(const QMenu& menu, std::span<const std::string> path)
{
    const QMenu* level = &menu;
    for (const std::string& part : path)
    {
        const QAction* found = nullptr;
        for (const QAction* const action : level->actions())
        {
            if (utf8(FromScratchScenario::shownMenuText(action->text())) == part)
            {
                found = action;
                break;
            }
        }
        if (found == nullptr)
        {
            return {};
        }
        if (!found->isEnabled())
        {
            return part;
        }
        level = found->menu();
        if (level == nullptr)
        {
            return {};
        }
    }
    return {};
}

/// The widget of @p grid at @p row and @p column; null for none.
[[nodiscard]] QWidget* gridWidget(const QGridLayout& grid, int row, int column)
{
    const QLayoutItem* const item = grid.itemAtPosition(row, column);
    return item == nullptr ? nullptr : item->widget();
}

/// The field of @p widget as a configurator's question holds it; nullopt for a widget that is
/// none of its fields.
[[nodiscard]] std::optional<GuiConfiguratorFieldState> configuratorField(const QWidget& widget)
{
    if (const auto* const number = qobject_cast<const UnitSpinBox*>(&widget); number != nullptr)
    {
        const DoubleBinding& binding = *number->binding();
        return GuiConfiguratorFieldState{.field = utf8(number->objectName()),
                                         .value = javaText(binding.value()),
                                         .unit  = binding.getCurrentUnit().getUnit(),
                                         .text  = std::nullopt};
    }
    if (const auto* const count = qobject_cast<const IntSpinBox*>(&widget); count != nullptr)
    {
        const IntBinding& binding = *count->binding();
        return GuiConfiguratorFieldState{.field = utf8(count->objectName()),
                                         .value = std::format("{}", binding.value()),
                                         .unit  = std::nullopt,
                                         .text  = std::nullopt};
    }
    if (const auto* const line = qobject_cast<const QLineEdit*>(&widget);
        line != nullptr && line->objectName() == QStringLiteral("finSetName"))
    {
        return GuiConfiguratorFieldState{.field = "finSetName",
                                         .value = std::nullopt,
                                         .unit  = std::nullopt,
                                         .text  = utf8(line->text())};
    }
    return std::nullopt;
}

/// A condition of the General tab @p panel: its field and its unit selector (named after the
/// condition); null widgets for none.
struct ConditionWidgets
{
    UnitSpinBox*  spinBox{nullptr};
    UnitSelector* selector{nullptr};
};

[[nodiscard]] ConditionWidgets conditionWidgets(const ComponentAnalysisGeneralPanel& panel,
                                                std::string_view                     field)
{
    const QString name = QtStrings::fromUtf8(field);
    return {.spinBox  = panel.findChild<UnitSpinBox*>(name),
            .selector = panel.findChild<UnitSelector*>(name)};
}

/// The value a condition the answer did not change shows while the design view holds NaN for it
/// (the tool's initialValue(): the angle of attack and the roll rate 0; the Mach number the
/// preferences' default, which the General tab shows).
[[nodiscard]] bool showsTheDefaultOf(std::string_view field, double value, double defaultMach)
{
    if (field == "Mach")
    {
        return value == defaultMach;
    }
    return (field == "AOA" || field == "RollRate") && value == 0.0;
}

/// Whether two doubles are the same value bit for bit (NaN any NaN).
[[nodiscard]] bool sameBits(double a, double b)
{
    return (std::isnan(a) && std::isnan(b)) ||
           std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

/// What is wrong with the design view @p panel after the General tab @p general was answered, or
/// "": the design view holds the tab's four conditions (a condition the answer left at its value
/// may stay unset, NaN), and its figure is turned to the wind direction (the tool's
/// requireTypedConditions()).
[[nodiscard]] std::string conditionsProblem(const ComponentAnalysisGeneralPanel& general,
                                            const RocketPanel&                   panel)
{
    const DesignPhysics& physics = panel.physics();
    const double         mach    = general.machBinding()->value();
    const std::array<std::pair<std::string_view, std::pair<double, double>>, 4> conditions{
        std::pair{std::string_view("Theta"),
                  std::pair{physics.cpTheta(), general.thetaBinding()->value()}},
        std::pair{std::string_view("AOA"),
                  std::pair{physics.cpAOA(), general.aoaBinding()->value()}},
        std::pair{std::string_view("Mach"), std::pair{physics.cpMach(), mach}},
        std::pair{std::string_view("RollRate"),
                  std::pair{physics.cpRoll(), general.rollRateBinding()->value()}},
    };
    for (const auto& [field, values] : conditions)
    {
        const auto [held, shown] = values;
        if (!sameBits(held, shown) &&
            !(std::isnan(held) &&
              showsTheDefaultOf(field, shown, panel.preferences().getDefaultMach())))
        {
            return std::format("the design view's {} is {}, the dialog's {}", field, held, shown);
        }
    }
    if (!sameBits(panel.figure().rotation(), physics.cpTheta()))
    {
        return std::format("the figure's rotation {} is not the wind direction {}",
                           panel.figure().rotation(), physics.cpTheta());
    }
    return {};
}

/// The table @p table's cell at @p index made the current one with a click, as a user clicks it;
/// what went wrong, or "".
[[nodiscard]] std::string clickCell(QTableView& table, const QModelIndex& index,
                                    std::string_view name)
{
    table.scrollTo(index);
    const QRect rect = table.visualRect(index);
    if (!table.viewport()->rect().contains(rect.center()))
    {
        return std::format("the cell {} is out of view", name);
    }
    if (!Input::activateWindowOf(table))
    {
        return "the window of the table does not become active";
    }
    QTest::mouseClick(table.viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
    Input::settle();
    return {};
}

/// The editor of the cell @p index of @p table opened as a user opens it (the cell clicked, then
/// double-clicked: the tables' DoubleClicked trigger, on every platform; Qt's edit key is F2 but
/// Enter on macOS, where the Monte Carlo table's Enter moves to the next row, as run 4's
/// typeSpread() of analysis_interop_tests.cpp does); null with what went wrong in @p problem
/// otherwise.
template <class Editor>
[[nodiscard]] Editor* openCellEditor(QTableView& table, const QModelIndex& index,
                                     std::string_view name, std::string& problem)
{
    problem = clickCell(table, index, name);
    if (!problem.empty())
    {
        return nullptr;
    }
    if (table.indexWidget(index) == nullptr)
    {
        // QTest::mouseDClick() sends the double click alone: the release that ends it follows.
        const QPoint middle = table.visualRect(index).center();
        QTest::mouseDClick(table.viewport(), Qt::LeftButton, Qt::NoModifier, middle);
        QTest::mouseRelease(table.viewport(), Qt::LeftButton, Qt::NoModifier, middle);
        Input::settle();
    }
    auto* const editor = qobject_cast<Editor*>(table.indexWidget(index));
    if (editor == nullptr)
    {
        problem = std::format("the cell {} opens no editor", name);
    }
    return editor;
}

/// What a simulation told its listeners (Simulation::changed()) during an edit of its extensions.
struct ExtensionNotifications
{
    /// The change events.
    std::size_t count{0};
    /// The change events before its configurator opened; none without a configurator.
    std::optional<std::size_t> atConfigurator;
    /// Whether the configurator's answer edited its fields (each edit changes its field).
    bool configuratorEdited{false};
};

/// Why the change events @p notifications of an edit of the kind @p kind that changed a
/// simulation's extensions are not those of QtRocket's fix of OpenRocket bug 136
/// (SimulationExtensionList: every real change followed by Simulation::notifyExtensionsChanged()),
/// whose records the tool lists at every edit: an addition (an item of Add extension) tells the
/// listeners before its configurator opens, a configurator whose fields the answer edited after
/// it closed, and any edit at least once; "" when they are.
[[nodiscard]] std::string extensionNotificationProblem(GuiSettingsEditKind           kind,
                                                       const ExtensionNotifications& notifications)
{
    if (notifications.count == 0)
    {
        return "the edit changed the simulation's extensions and told nobody (QtRocket's fix of "
               "OpenRocket bug 136)";
    }
    const std::size_t atConfigurator = notifications.atConfigurator.value_or(notifications.count);
    if (kind == GuiSettingsEditKind::EXTENSION_MENU && notifications.atConfigurator.has_value() &&
        atConfigurator == 0)
    {
        return "the addition told nobody before its configurator opened (QtRocket's fix of "
               "OpenRocket bug 136)";
    }
    if (notifications.configuratorEdited && notifications.count == atConfigurator)
    {
        return "the configurator's edits told nobody (QtRocket's fix of OpenRocket bug 136)";
    }
    return {};
}

/// The goal box's index of the goal @p id (kGuiOptimizationGoals' order, the box's); -1 for none.
[[nodiscard]] int goalIndex(std::string_view id)
{
    for (std::size_t at = 0; at < QtRocket::Test::kGuiOptimizationGoals.size(); ++at)
    {
        if (QtRocket::Test::kGuiOptimizationGoals.at(at) == id)
        {
            return static_cast<int>(at);
        }
    }
    return -1;
}

/// The id of the goal of @p dialog.
[[nodiscard]] std::string_view goalId(const GeneralOptimizationDialog& dialog)
{
    switch (dialog.selectedGoal())
    {
        case GeneralOptimizationDialog::Goal::MAXIMIZE:
            return "maximize";
        case GeneralOptimizationDialog::Goal::MINIMIZE:
            return "minimize";
        case GeneralOptimizationDialog::Goal::SEEK:
            return "seek";
    }
    return "?";
}

/// A value of the dialog with its unit, as the records hold it: @p checked, the binding's SI
/// value and its unit.
[[nodiscard]] GuiOptimizationValueState optimizationValue(bool checked, const UnitSpinBox& spinBox)
{
    const DoubleBinding& binding = *spinBox.binding();
    return {.checked = checked,
            .value   = javaText(binding.value()),
            .unit    = binding.getCurrentUnit().getUnit()};
}

/// The stability limit of @p dialog an edit names: its box, field and unit selector.
struct StabilityWidgets
{
    QCheckBox*    box;
    UnitSpinBox*  spinBox;
    UnitSelector* selector;
    const char*   name;
};

[[nodiscard]] StabilityWidgets stabilityWidgets(const GeneralOptimizationDialog& dialog,
                                                GuiOptimizationEditKind          kind)
{
    if (kind == GuiOptimizationEditKind::MINIMUM_STABILITY)
    {
        return {.box      = &dialog.minimumStabilityBox(),
                .spinBox  = &dialog.minimumStabilitySpinBox(),
                .selector = &dialog.minimumStabilityUnitSelector(),
                .name     = "Minimum stability"};
    }
    return {.box      = &dialog.maximumStabilityBox(),
            .spinBox  = &dialog.maximumStabilitySpinBox(),
            .selector = &dialog.maximumStabilityUnitSelector(),
            .name     = "Maximum stability"};
}

/// A box of @p dialog's combo box @p combo, named @p name, its item @p text chosen as a user
/// chooses it (an item it shows already is refused); what went wrong, or "".
[[nodiscard]] std::string chooseItemText(QComboBox& combo, const std::string& text,
                                         std::string_view name)
{
    const int index = combo.findText(QtStrings::fromUtf8(text), Qt::MatchExactly);
    if (index < 0)
    {
        return std::format("the box {} has no item {}", name, text);
    }
    return Input::chooseComboItem(combo, index, name);
}

/// A Minimum or Maximum cell of @p dialog's table typed (see the class comment); what went wrong,
/// or "".
[[nodiscard]] std::string rangeEdit(const GeneralOptimizationDialog& dialog,
                                    const GuiOptimizationEdit&       edit)
{
    const ParameterSelectionTableModel& model = dialog.tableModel();
    if (edit.row < 0 || edit.row >= model.rowCount())
    {
        return std::format("the table has no row {} ({} rows)", edit.row, model.rowCount());
    }
    const int         column = edit.column == "min" ? ParameterSelectionTableModel::kMinColumn
                                                    : ParameterSelectionTableModel::kMaxColumn;
    const QModelIndex index  = model.index(edit.row, column);
    const double      before = index.data(Qt::EditRole).toDouble();
    const std::string name   = std::format("{} of row {}", edit.column, edit.row);
    std::string       problem;
    auto* const       editor =
        openCellEditor<UnitSpinBox>(dialog.table(), model.index(edit.row, column), name, problem);
    if (editor == nullptr)
    {
        return problem;
    }
    if (problem = Input::typeNumber(*editor, name, edit.text); !problem.empty())
    {
        return problem;
    }
    if (dialog.table().indexWidget(index) != nullptr)
    {
        return std::format("Enter leaves the editor of the cell {} open", name);
    }
    if (model.index(edit.row, column).data(Qt::EditRole).toDouble() == before)
    {
        return std::format("the cell {} shows {} already", name, edit.text);
    }
    return {};
}

/// A modifier of the edit added through the tree (addGoldenModifierAsAUser()); what went wrong,
/// or "".
[[nodiscard]] std::string addModifierEdit(const GeneralOptimizationDialog& dialog,
                                          const GuiOptimizationEdit&       edit)
{
    const Result<const RocketComponent*> component =
        QtRocket::Test::resolveGuiComponentPath(dialog.workingCopy().getRocket(), edit.component);
    if (!component)
    {
        return component.error().message;
    }
    const RocketComponent&                  found = **component;
    const int                               rows  = dialog.tableModel().rowCount();
    QtRocket::Test::GoldenOptimizerModifier wanted;
    wanted.path      = QtRocket::Test::goldenPathOf(found);
    wanted.component = found.getName();
    wanted.name      = edit.modifier;
    if (std::string problem = addGoldenModifierAsAUser(dialog, wanted); !problem.empty())
    {
        return problem;
    }
    if (dialog.tableModel().rowCount() != rows + 1)
    {
        return "Add chose no new modifier";
    }
    // OpenRocket bug 167: a negative current value gets a range the other way round; the scenario
    // chooses none (the tool refuses it).
    const QModelIndex current =
        dialog.tableModel().index(rows, ParameterSelectionTableModel::kCurrentColumn);
    if (current.data(Qt::EditRole).toDouble() < 0)
    {
        return std::format("bug 167: the current value of {} of {} is negative", edit.modifier,
                           found.getName());
    }
    return {};
}

/// A stability limit's box or field (see the class comment); what went wrong, or "".
[[nodiscard]] std::string stabilityEdit(const GeneralOptimizationDialog& dialog,
                                        const GuiOptimizationEdit&       edit)
{
    const StabilityWidgets widgets = stabilityWidgets(dialog, edit.kind);
    if (edit.checked.has_value())
    {
        return Input::setChecked(*widgets.box, *edit.checked, widgets.name);
    }
    return Input::typeValue(*widgets.spinBox, widgets.selector, edit.unit, edit.text, widgets.name);
}

/// An item of "Add extension" of @p panel chosen (see the class comment), its configurator
/// answered by @p answer (none: it opens none); what went wrong, or "".
[[nodiscard]] std::string extensionMenuEdit(const SimulationOptionsPanel&  panel,
                                            const GuiSettingsEdit&         edit,
                                            const NextModalDialog::Action& answer)
{
    if (std::string problem = Input::bringIntoView(panel.addExtensionButton()); !problem.empty())
    {
        return problem;
    }
    if (const std::string disabled = disabledOnPath(panel.extensionMenu(), edit.extensionPath);
        !disabled.empty())
    {
        return std::format("the entry {} of Add extension is disabled", disabled);
    }
    return chooseExtensionMenuItem(panel, menuPath(edit.extensionPath), answer);
}

/// The Configure or Delete of the edit's row of @p panel's extensions clicked, a configurator
/// answered by @p answer (none: it opens none); what went wrong, or "".
[[nodiscard]] std::string extensionRowEdit(const SimulationOptionsPanel&  panel,
                                           const GuiSettingsEdit&         edit,
                                           const NextModalDialog::Action& answer)
{
    const SimulationExtensionList& list = panel.extensionList();
    if (edit.extensionRow < 0 || std::cmp_greater_equal(edit.extensionRow, list.extensionCount()))
    {
        return std::format("the simulation has no extension row {} ({} rows)", edit.extensionRow,
                           list.extensionCount());
    }
    const auto             row      = static_cast<std::size_t>(edit.extensionRow);
    const bool             deletion = edit.kind == GuiSettingsEditKind::DELETE_EXTENSION;
    QPushButton* const     button = deletion ? &list.deleteButton(row) : list.configureButton(row);
    const std::string_view name   = deletion ? "Delete" : "Configure";
    if (button == nullptr)
    {
        return std::format("the extension row {} has no Configure", row);
    }
    if (std::string problem = Input::bringIntoView(*button); !problem.empty())
    {
        return problem;
    }
    if (!answer)
    {
        return Input::click(*button, name);
    }
    const NextModalDialog configurator(answer);
    std::string           problem = Input::click(*button, name);
    if (problem.empty() && !configurator.acted())
    {
        problem = std::format("{} opened no configurator", name);
    }
    return problem;
}

/// One edit of the Monte Carlo setup dialog @p dialog's table (see the class comment); what went
/// wrong, or "".
[[nodiscard]] std::string monteCarloEdit(const LandingDispersionDialog& dialog,
                                         const GuiMonteCarloEdit&       edit)
{
    const std::optional<MonteCarloParameter> parameter = parameterNamed(edit.parameter);
    if (!parameter.has_value())
    {
        return std::format("no Monte Carlo parameter {}", edit.parameter);
    }
    if (edit.distribution.has_value() == edit.spread.has_value())
    {
        return "an edit of the table has exactly one of distribution and spread";
    }
    const LandingDispersionParameterModel& model = dialog.parameterModel();
    QTableView&                            table = dialog.parameterTable();
    const int                              row   = static_cast<int>(*parameter);
    if (model.row(row).parameter != *parameter)
    {
        return std::format("the table's row {} is not the parameter {}", row, edit.parameter);
    }
    using Model = LandingDispersionParameterModel;
    if (edit.distribution.has_value())
    {
        const std::optional<MonteCarloDistribution> chosen = distributionNamed(*edit.distribution);
        if (!chosen.has_value())
        {
            return std::format("no distribution {}", *edit.distribution);
        }
        if (model.row(row).distribution == *chosen)
        {
            return std::format("the row shows {} already", *edit.distribution);
        }
        // A click on the cell opens its editor with its list dropped down.
        const OffscreenPopupWarnings popup;
        if (std::string problem =
                clickCell(table, model.index(row, Model::kDistributionColumn), "Distribution");
            !problem.empty())
        {
            return problem;
        }
        auto* const editor = qobject_cast<MonteCarloDistributionComboBox*>(
            table.indexWidget(model.index(row, Model::kDistributionColumn)));
        if (editor == nullptr)
        {
            return "the Distribution cell opens no editor";
        }
        editor->hidePopup();
        editor->setCurrentIndex(MonteCarloDistributionComboBox::indexOf(*chosen));
        Q_EMIT editor->activated(editor->currentIndex());
        Input::settle();
        return model.row(row).distribution == *chosen
                   ? std::string()
                   : std::format("the row's Distribution refused {}", *edit.distribution);
    }
    const double before = model.row(row).spread;
    std::string  problem;
    auto* const  editor =
        openCellEditor<QLineEdit>(table, model.index(row, Model::kSpreadColumn), "Spread", problem);
    if (editor == nullptr)
    {
        return problem;
    }
    editor->selectAll();
    QTest::keyClicks(editor, QtStrings::fromUtf8(*edit.spread));
    QTest::keyClick(editor, Qt::Key_Return);
    Input::settle();
    if (table.indexWidget(model.index(row, Model::kSpreadColumn)) != nullptr)
    {
        return std::format("the Spread cell refuses {}", *edit.spread);
    }
    const double after = model.row(row).spread;
    if (after == before)
    {
        return std::format("the row's Spread shows {} already", *edit.spread);
    }
    return after >= 0 && std::isfinite(after)
               ? std::string()
               : std::format("a spread is finite and not negative: {}", *edit.spread);
}

/// One edit of the component analysis dialog's General tab @p panel (see the class comment); what
/// went wrong, or "".
[[nodiscard]] std::string conditionEdit(const ComponentAnalysisGeneralPanel& panel,
                                        const GuiConditionEdit&              edit)
{
    if (edit.worst.has_value())
    {
        QPushButton& worst = panel.worstToggle();
        if (worst.isChecked() == *edit.worst)
        {
            return std::format("Worst is {} already", *edit.worst ? "on" : "off");
        }
        if (std::string problem = Input::click(worst, "Worst"); !problem.empty())
        {
            return problem;
        }
        return worst.isChecked() == *edit.worst ? std::string()
                                                : std::string("a click left Worst as it was");
    }
    const ConditionWidgets widgets = conditionWidgets(panel, edit.field);
    if (widgets.spinBox == nullptr || widgets.selector == nullptr)
    {
        return std::format("the General tab has no condition {}", edit.field);
    }
    return Input::typeValue(*widgets.spinBox, widgets.selector, edit.unit, edit.text, edit.field);
}

/// Whether the run of @p dialog (null: gone) goes on: it runs, its worker is there, or its Start
/// toggle is still locked.
[[nodiscard]] bool runGoesOn(const GeneralOptimizationDialog* dialog)
{
    return dialog != nullptr && (dialog->isRunning() || dialog->worker() != nullptr ||
                                 !dialog->startButton().isEnabled());
}

}  // namespace

// ================================================================================ the scenario

AnalysisToolsScenario::AnalysisToolsScenario(const std::filesystem::path& directory)
  : DesignTabScenario(directory)
{
}

AnalysisToolsScenario::~AnalysisToolsScenario()
{
    // The dialogs go with their window, which the application closes.
    if (GeneralOptimizationDialog* const dialog = m_optimization.data(); dialog != nullptr)
    {
        dialog->close();
    }
    if (CustomExpressionDialog* const dialog = m_customExpressions.data(); dialog != nullptr)
    {
        dialog->close();
    }
}

CustomExpressionDialog* AnalysisToolsScenario::customExpressionsDialog() const noexcept
{
    return m_customExpressions.data();
}

GeneralOptimizationDialog* AnalysisToolsScenario::optimizationDialog() const noexcept
{
    return m_optimization.data();
}

CustomExpressionDialog& AnalysisToolsScenario::openExpressionsDialog() const
{
    // Through a plain pointer that is checked (GCC's -Wnull-dereference sees no check through
    // QPointer's operator->).
    CustomExpressionDialog* const dialog = m_customExpressions.data();
    QTROCKET_ASSERT(dialog != nullptr);
    return *dialog;
}

GeneralOptimizationDialog& AnalysisToolsScenario::openOptimizationDialog() const
{
    GeneralOptimizationDialog* const dialog = m_optimization.data();
    QTROCKET_ASSERT(dialog != nullptr);
    return *dialog;
}

GuiStepRecord AnalysisToolsScenario::record(const GuiScenarioStep& step) const
{
    GuiStepRecord           record = DesignTabScenario::record(step);
    const MainWindow* const shown  = window();
    if (shown == nullptr)
    {
        return record;
    }
    if (QtRocket::Test::isGuiAnalysisStep(step.kind))
    {
        record.questions = stepQuestions();
        record.clipboardText.reset();
    }
    if (m_customExpressions != nullptr)
    {
        record.window = std::string(QtRocket::Test::kGuiCustomExpressionsWindow);
        record.windowComponent.reset();
    }
    else if (m_optimization != nullptr)
    {
        record.window = std::string(QtRocket::Test::kGuiOptimizationWindow);
        record.windowComponent.reset();
    }
    record.analysisTools =
        analysisToolsState(*shown, m_customExpressions.data(), m_optimization.data());
    return record;
}

// ============================================================================== the records

GuiAnalysisToolsState AnalysisToolsScenario::analysisToolsState(
    const MainWindow& window, const CustomExpressionDialog* expressions,
    const GeneralOptimizationDialog* optimization)
{
    GuiAnalysisToolsState     state;
    const OpenRocketDocument& document = window.document();
    state.customExpressions            = QtRocket::Test::guiCustomExpressions(document);
    state.simulationExtensions         = QtRocket::Test::guiSimulationExtensions(document);
    state.landingDispersionSettings    = QtRocket::Test::guiLandingDispersionSettings(document);
    if (const RocketPanel* const panel = window.componentRocketPanel(); panel != nullptr)
    {
        const DesignPhysics& physics = panel->physics();
        state.cpConditions           = {.aoa      = javaText(physics.cpAOA()),
                                        .theta    = javaText(physics.cpTheta()),
                                        .mach     = javaText(physics.cpMach()),
                                        .rollRate = javaText(physics.cpRoll())};
        state.figureRotation         = javaText(panel->figure().rotation());
    }
    if (expressions != nullptr)
    {
        state.customExpressionsDialog = customExpressionsState(*expressions);
    }
    if (optimization != nullptr)
    {
        state.optimizationDialog = optimizationState(*optimization);
    }
    return state;
}

GuiCustomExpressionsDialogState AnalysisToolsScenario::customExpressionsState(
    const CustomExpressionDialog& dialog)
{
    GuiCustomExpressionsDialogState state;
    state.title                        = utf8(dialog.windowTitle());
    const CustomExpressionPanel& panel = dialog.panel();
    for (std::size_t at = 0; at < panel.rowCount(); ++at)
    {
        const CustomExpressionPanel::Row& row = panel.row(at);
        state.rows.push_back({.name   = utf8(row.name->text()),
                              .symbol = utf8(row.symbol->text()),
                              .unit   = utf8(row.unitSelector->text()),
                              .up     = row.upButton->isVisibleTo(row.panel),
                              .down   = row.downButton->isVisibleTo(row.panel)});
    }
    return state;
}

GuiExpressionBuilderState AnalysisToolsScenario::builderState(
    const ExpressionBuilderDialog& builder)
{
    return {.name          = utf8(builder.nameField().text()),
            .symbol        = utf8(builder.symbolField().text()),
            .unit          = utf8(builder.unitField().text()),
            .expression    = utf8(builder.expressionField().text()),
            .nameLed       = std::string(ledText(builder.nameLed())),
            .unitLed       = std::string(ledText(builder.unitLed())),
            .expressionLed = std::string(ledText(builder.expressionLed())),
            .ok            = builder.okButton().isEnabled()};
}

GuiSelectorState AnalysisToolsScenario::selectorState(const ExpressionSelectorDialog& selector)
{
    const std::optional<QString> selected = selector.selectedText();
    return {.rows          = selector.table().model()->rowCount(),
            .selected      = selected.has_value() ? std::optional(utf8(*selected)) : std::nullopt,
            .insertEnabled = selector.insertButton().isEnabled()};
}

std::vector<GuiConfiguratorFieldState> AnalysisToolsScenario::configuratorState(
    const SimulationExtensionConfiguratorDialog& dialog)
{
    std::vector<GuiConfiguratorFieldState> fields;
    const QGridLayout&                     grid = dialog.configurationGrid();
    for (int row = 0; row < grid.rowCount(); ++row)
    {
        for (int column = 0; column < grid.columnCount(); ++column)
        {
            // A widget that spans columns is the item of each: its first column alone.
            const QWidget* const widget = gridWidget(grid, row, column);
            if (widget == nullptr || (column > 0 && gridWidget(grid, row, column - 1) == widget))
            {
                continue;
            }
            if (std::optional<GuiConfiguratorFieldState> field = configuratorField(*widget))
            {
                fields.push_back(std::move(*field));
            }
        }
    }
    return fields;
}

GuiExtensionsPanelState AnalysisToolsScenario::extensionsPanelState(
    const SimulationOptionsPanel& panel)
{
    GuiExtensionsPanelState        state;
    const SimulationExtensionList& list = panel.extensionList();
    for (std::size_t at = 0; at < list.extensionCount(); ++at)
    {
        GuiExtensionRowState row{.name = utf8(list.nameLabel(at).text()), .buttons = {}};
        if (list.configureButton(at) != nullptr)
        {
            row.buttons.emplace_back("configure");
        }
        if (list.helpButton(at) != nullptr)
        {
            row.buttons.emplace_back("help");
        }
        row.buttons.emplace_back("delete");
        state.rows.push_back(std::move(row));
    }
    if (const StyledLabel* const empty = list.noExtensionsLabel();
        empty != nullptr && state.rows.empty())
    {
        state.empty = utf8(empty->text());
    }
    if (const QMenu* const copy = panel.extensionMenu().copyExtensionMenu(); copy != nullptr)
    {
        std::vector<GuiCopyMenuState> simulations;
        for (const QAction* const simulation : copy->actions())
        {
            GuiCopyMenuState entry{
                .simulation = utf8(FromScratchScenario::shownMenuText(simulation->text())),
                .extensions = {}};
            if (const QMenu* const items = simulation->menu(); items != nullptr)
            {
                for (const QAction* const item : items->actions())
                {
                    entry.extensions.push_back(
                        utf8(FromScratchScenario::shownMenuText(item->text())));
                }
            }
            simulations.push_back(std::move(entry));
        }
        state.copyMenu = std::move(simulations);
    }
    return state;
}

GuiLandingDispersionState AnalysisToolsScenario::landingDispersionState(
    const LandingDispersionDialog& dialog, bool withSeed)
{
    GuiLandingDispersionState state;
    state.runs = dialog.runCountSpinner().value();
    if (withSeed)
    {
        state.seed = utf8(dialog.seedField().text());
    }
    for (const LandingDispersionParameterModel::Row& row : dialog.parameterModel().rows())
    {
        state.rows.push_back({.parameter    = std::string(orkName(row.parameter)),
                              .distribution = std::string(orkName(row.distribution)),
                              .spread       = javaText(row.spread),
                              .unit         = utf8(row.unit)});
    }
    return state;
}

GuiComponentAnalysisState AnalysisToolsScenario::componentAnalysisState(
    const ComponentAnalysisGeneralPanel& panel)
{
    GuiComponentAnalysisState state;
    state.worst = panel.worstToggle().isChecked();
    for (const std::string_view field : QtRocket::Test::kGuiConditionFields)
    {
        if (state.worst && field == "Theta")
        {
            continue;
        }
        const ConditionWidgets widgets = conditionWidgets(panel, field);
        if (widgets.spinBox == nullptr)
        {
            state.fields.push_back({.field = std::string(field), .value = "(none)", .unit = ""});
            continue;
        }
        const DoubleBinding& binding = *widgets.spinBox->binding();
        state.fields.push_back({.field = std::string(field),
                                .value = javaText(binding.value()),
                                .unit  = binding.getCurrentUnit().getUnit()});
    }
    return state;
}

GuiOptimizationDialogState AnalysisToolsScenario::optimizationState(
    const GeneralOptimizationDialog& dialog)
{
    GuiOptimizationDialogState          state;
    const ParameterSelectionTableModel& model = dialog.tableModel();
    state.title                               = utf8(dialog.windowTitle());
    for (int row = 0; row < model.rowCount(); ++row)
    {
        const auto cell = [&model, row](int column) {
            return javaText(model.index(row, column).data(Qt::EditRole).toDouble());
        };
        state.modifiers.push_back(
            {.parameter = utf8(model.index(row, ParameterSelectionTableModel::kParameterColumn)
                                   .data(Qt::DisplayRole)
                                   .toString()),
             .current   = cell(ParameterSelectionTableModel::kCurrentColumn),
             .min       = cell(ParameterSelectionTableModel::kMinColumn),
             .max       = cell(ParameterSelectionTableModel::kMaxColumn),
             .unit      = model.unitOf(row).getUnit()});
    }
    state.simulation = utf8(dialog.simulationCombo().currentText());
    state.parameter  = utf8(dialog.parameterCombo().currentText());
    state.goal       = std::string(goalId(dialog));
    if (dialog.seekSpinBox().isVisibleTo(&dialog))
    {
        const DoubleBinding& seek = *dialog.seekSpinBox().binding();
        state.seek = GuiOptimizationValueState{.checked = false,
                                               .value   = javaText(seek.value()),
                                               .unit    = seek.getCurrentUnit().getUnit()};
    }
    state.minimumStability = optimizationValue(dialog.minimumStabilityBox().isChecked(),
                                               dialog.minimumStabilitySpinBox());
    state.maximumStability = optimizationValue(dialog.maximumStabilityBox().isChecked(),
                                               dialog.maximumStabilitySpinBox());
    state.bestValue        = utf8(dialog.bestValueLabel().text());
    state.stepCount        = utf8(dialog.stepCountLabel().text());
    state.stepSize         = utf8(dialog.stepSizeLabel().text());
    state.startText        = utf8(FromScratchScenario::shownMenuText(dialog.startButton().text()));
    state.startSelected    = dialog.startButton().isChecked();
    state.plotPath         = dialog.plotButton().isEnabled();
    state.savePath         = dialog.saveButton().isEnabled();
    return state;
}

GuiSettingsDialogState AnalysisToolsScenario::settingsDialogState(
    const SimulationConfigDialog& dialog) const
{
    GuiSettingsDialogState state = DesignTabScenario::settingsDialogState(dialog);
    state.extensions             = extensionsPanelState(dialog.optionsPanel());
    return state;
}

// =================================================================================== the steps

std::string AnalysisToolsScenario::refusedSettingsStep(const GuiScenarioStep& step) const
{
    // OpenRocket bug 137: its undo shares the extension objects with the history (QtRocket's
    // Simulation::loadFrom() clones them), so that an undo or a redo after an edit of the
    // extensions would not give QtRocket's reference.
    if ((step.kind == GuiStepKind::UNDO || step.kind == GuiStepKind::REDO) && m_extensionsEdited)
    {
        return "bug 137: an undo or a redo after an edit of the simulation extensions";
    }
    // QtRocket's Cancel of the settings dialog undoes an edit of the extensions (an edit of the
    // simulation), OpenRocket's keeps it (bug 136: no edit of OpenRocket's simulation).
    if (step.settings.has_value() && step.settings->button == "cancel" &&
        std::ranges::any_of(step.settings->edits, [](const GuiSettingsEdit& edit) {
            return QtRocket::Test::isGuiExtensionEdit(edit);
        }))
    {
        return "the settings dialog's Cancel after an edit of the simulation extensions "
               "(QtRocket's "
               "Cancel undoes it, OpenRocket's keeps it)";
    }
    return {};
}

std::string AnalysisToolsScenario::perform(const GuiScenarioStep& step)
{
    const GuiStepKind kind     = step.kind;
    const bool        inDialog = QtRocket::Test::isGuiCustomExpressionsDialogStep(kind) ||
                                 QtRocket::Test::isGuiOptimizationDialogStep(kind) ||
                                 kind == GuiStepKind::CLOSE;
    if (m_customExpressions != nullptr && !QtRocket::Test::isGuiCustomExpressionsDialogStep(kind) &&
        kind != GuiStepKind::CLOSE)
    {
        return "the step is no step of the open custom expressions dialog";
    }
    if (m_optimization != nullptr && !QtRocket::Test::isGuiOptimizationDialogStep(kind) &&
        kind != GuiStepKind::CLOSE)
    {
        return "the step is no step of the open Rocket optimization dialog";
    }
    if (inDialog && m_customExpressions == nullptr && m_optimization == nullptr)
    {
        return "the step needs an open dialog of the Tools menu";
    }
    if (std::string refused = refusedSettingsStep(step); !refused.empty())
    {
        return refused;
    }
    if (!QtRocket::Test::isGuiAnalysisStep(kind))
    {
        return DesignTabScenario::perform(step);
    }
    beginStep(step);
    m_problem.clear();
    if (window() == nullptr)
    {
        return "the scenario's window is not open";
    }
    switch (kind)
    {
        case GuiStepKind::CUSTOM_EXPRESSIONS:
            return openCustomExpressions();
        case GuiStepKind::NEW_EXPRESSION:
            return newExpression(step);
        case GuiStepKind::EDIT_EXPRESSION:
            return editExpression(step);
        case GuiStepKind::DELETE_EXPRESSION:
        case GuiStepKind::MOVE_EXPRESSION:
            return rowButton(step);
        case GuiStepKind::CLOSE:
            return close();
        case GuiStepKind::LANDING_DISPERSION:
            return landingDispersion(step);
        case GuiStepKind::COMPONENT_ANALYSIS:
            return componentAnalysis(step);
        case GuiStepKind::ROCKET_OPTIMIZATION:
            return openOptimization();
        case GuiStepKind::OPTIMIZATION_SETUP:
            return optimizationSetup(step);
        case GuiStepKind::START_OPTIMIZATION:
            return startOptimization();
        case GuiStepKind::APPLY_OPTIMIZATION:
            return applyOptimization();
        default:
            return "no step of the analysis tools";
    }
}

void AnalysisToolsScenario::fail(const std::string& problem)
{
    if (m_problem.empty() && !problem.empty())
    {
        m_problem = problem;
    }
}

// ------------------------------------------------------------------ the custom expressions dialog

std::string AnalysisToolsScenario::openCustomExpressions()
{
    const MainWindow& shown = scenarioWindow();
    if (std::string problem = Input::triggerAction(shown.menus().customExpressionsAction(),
                                                   "Tools > Custom expressions");
        !problem.empty())
    {
        return problem;
    }
    Input::settle();
    CustomExpressionDialog* const dialog = session().customExpressionRequests().dialog(shown);
    if (dialog == nullptr || !dialog->isVisible())
    {
        return "Tools > Custom expressions opened no dialog";
    }
    m_customExpressions = dialog;
    return {};
}

std::string AnalysisToolsScenario::newExpression(const GuiScenarioStep& step)
{
    if (!step.builder.has_value())
    {
        return "the step has no answer to the Expression Builder";
    }
    return withBuilder(openExpressionsDialog().panel().newExpressionButton(), *step.builder);
}

std::string AnalysisToolsScenario::editExpression(const GuiScenarioStep& step)
{
    const CustomExpressionPanel& panel = openExpressionsDialog().panel();
    if (step.row < 0 || std::cmp_greater_equal(step.row, panel.rowCount()))
    {
        return std::format("the custom expressions dialog has no row {} ({} rows)", step.row,
                           panel.rowCount());
    }
    if (!step.builder.has_value())
    {
        return "the step has no answer to the Expression Builder";
    }
    return withBuilder(*panel.row(static_cast<std::size_t>(step.row)).editButton, *step.builder);
}

std::string AnalysisToolsScenario::rowButton(const GuiScenarioStep& step)
{
    const CustomExpressionPanel& panel = openExpressionsDialog().panel();
    if (step.row < 0 || std::cmp_greater_equal(step.row, panel.rowCount()))
    {
        return std::format("the custom expressions dialog has no row {} ({} rows)", step.row,
                           panel.rowCount());
    }
    const CustomExpressionPanel::Row& row = panel.row(static_cast<std::size_t>(step.row));
    QPushButton*                      button{nullptr};
    std::string_view                  name;
    if (step.kind == GuiStepKind::DELETE_EXPRESSION)
    {
        button = row.deleteButton;
        name   = "Delete";
    }
    else if (step.direction == "up")
    {
        button = row.upButton;
        name   = "Up";
    }
    else
    {
        button = row.downButton;
        name   = "Down";
    }
    QTROCKET_ASSERT(button != nullptr);
    std::string problem = Input::click(*button, name);
    Input::settleAndDelete();
    return problem;
}

std::string AnalysisToolsScenario::close()
{
    QPushButton* button{nullptr};
    QWidget*     dialog{nullptr};
    if (CustomExpressionDialog* const expressions = m_customExpressions.data();
        expressions != nullptr)
    {
        button = &expressions->panel().closeButton();
        dialog = expressions;
    }
    else if (GeneralOptimizationDialog* const optimization = m_optimization.data();
             optimization != nullptr)
    {
        button = &optimization->closeButton();
        dialog = optimization;
    }
    QTROCKET_ASSERT(button != nullptr && dialog != nullptr);
    const QPointer<QWidget> alive(dialog);
    std::string             problem = Input::click(*button, "Close");
    Input::settleAndDelete();
    // Through a raw pointer: GCC's -Wnull-dereference flags QPointer's operator->.
    if (const QWidget* const still = alive.data();
        problem.empty() && still != nullptr && still->isVisible())
    {
        problem = "Close left the dialog open";
    }
    m_customExpressions = nullptr;
    m_optimization      = nullptr;
    return problem;
}

std::string AnalysisToolsScenario::withBuilder(QWidget&                          button,
                                               const GuiExpressionBuilderAnswer& answer)
{
    auto* const clicked = qobject_cast<QAbstractButton*>(&button);
    QTROCKET_ASSERT(clicked != nullptr);
    std::string problem;
    {
        const NextModalDialog builder(
            [this, &answer](QWidget& shown) { answerBuilder(shown, answer); });
        problem = Input::click(*clicked, utf8(FromScratchScenario::shownMenuText(clicked->text())));
        if (problem.empty() && !builder.acted())
        {
            problem = "the button opened no Expression Builder";
        }
    }
    Input::settleAndDelete();
    return problem.empty() ? m_problem : problem;
}

void AnalysisToolsScenario::answerBuilder(QWidget& shown, const GuiExpressionBuilderAnswer& answer)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    if (builder == nullptr)
    {
        fail("the button opened another dialog than the Expression Builder: " +
             Input::shortClassName(shown));
        shown.close();
        return;
    }
    GuiQuestion question;
    question.kind         = GuiQuestionKind::EXPRESSION_BUILDER;
    question.title        = utf8(builder->windowTitle());
    question.builderShown = builderState(*builder);
    const std::size_t at  = stepQuestions().size();
    stepQuestions().push_back(question);
    std::string                                                                   problem;
    const std::array<std::pair<const std::optional<std::string>*, QLineEdit*>, 3> fields{
        std::pair{&answer.name, &builder->nameField()},
        std::pair{&answer.symbol, &builder->symbolField()},
        std::pair{&answer.unit, &builder->unitField()}};
    const std::array<std::string_view, 3> names{"name", "symbol", "unit"};
    for (std::size_t field = 0; field < fields.size() && problem.empty(); ++field)
    {
        const auto [text, line] = fields.at(field);
        if (!text->has_value())
        {
            continue;
        }
        problem = line->text() == QtStrings::fromUtf8(**text)
                      ? std::format("the {} field shows '{}' already", names.at(field), **text)
                      : Input::typeText(*line, names.at(field), **text);
    }
    for (std::size_t edit = 0; edit < answer.expression.size() && problem.empty(); ++edit)
    {
        problem = expressionEdit(*builder, answer.expression[edit]);
        if (!problem.empty())
        {
            problem = std::format("edit {} of the expression: {}", edit, problem);
        }
    }
    stepQuestions()[at].builderAnswered = builderState(*builder);
    if (!problem.empty())
    {
        fail(problem);
        builder->reject();
        return;
    }
    if (answer.button == "ok")
    {
        fail(builder->okButton().isEnabled()
                 ? closeWithClick(*builder, builder->okButton(), "OK")
                 : std::string("the button OK is disabled: a LED is red"));
    }
    else
    {
        fail(closeWithClick(*builder, builder->cancelButton(), "Cancel"));
    }
    if (builder->isVisible())
    {
        builder->reject();
    }
}

std::string AnalysisToolsScenario::expressionEdit(ExpressionBuilderDialog& builder,
                                                  const GuiExpressionEdit& edit)
{
    QLineEdit& field = builder.expressionField();
    switch (edit.kind)
    {
        case GuiExpressionEditKind::TEXT:
            if (field.text() == QtStrings::fromUtf8(edit.text))
            {
                return std::format("the expression field shows '{}' already", edit.text);
            }
            return Input::typeText(field, "expression", edit.text);
        case GuiExpressionEditKind::TYPE:
        {
            if (edit.text.empty())
            {
                return "nothing to type";
            }
            if (std::string problem = Input::focusOn(field, "expression"); !problem.empty())
            {
                return problem;
            }
            QTest::keyClicks(&field, QtStrings::fromUtf8(edit.text));
            Input::settle();
            return {};
        }
        case GuiExpressionEditKind::OPERATOR:
        case GuiExpressionEditKind::VARIABLE:
        {
            const bool   operatorEdit = edit.kind == GuiExpressionEditKind::OPERATOR;
            QPushButton& insert =
                operatorEdit ? builder.insertOperatorButton() : builder.insertVariableButton();
            const GuiQuestionKind kind = operatorEdit ? GuiQuestionKind::OPERATOR_SELECTOR
                                                      : GuiQuestionKind::VARIABLE_SELECTOR;
            const NextModalDialog selector(
                [this, kind, &edit](QWidget& shown) { answerSelector(shown, kind, edit.text); });
            std::string problem =
                Input::click(insert, operatorEdit ? "Insert Operator" : "Insert Variable");
            if (problem.empty() && !selector.acted())
            {
                problem = "the button opened no selector";
            }
            Input::settle();
            return problem;
        }
    }
    return "an edit of the expression the driver does not know";
}

void AnalysisToolsScenario::answerSelector(QWidget& shown, GuiQuestionKind kind,
                                           const std::string& text)
{
    const bool  operatorKind = kind == GuiQuestionKind::OPERATOR_SELECTOR;
    auto* const selector     = qobject_cast<ExpressionSelectorDialog*>(&shown);
    if (selector == nullptr || (operatorKind ? qobject_cast<OperatorSelector*>(&shown) == nullptr
                                             : qobject_cast<VariableSelector*>(&shown) == nullptr))
    {
        fail("the button opened another dialog than its selector: " + Input::shortClassName(shown));
        shown.close();
        return;
    }
    GuiQuestion question;
    question.kind          = kind;
    question.title         = utf8(selector->windowTitle());
    question.selectorShown = selectorState(*selector);
    const std::size_t at   = stepQuestions().size();
    stepQuestions().push_back(question);
    // The row whose inserted text is the edit's (exactly one), clicked.
    QTableView&               table = selector->table();
    const QAbstractItemModel& model = *table.model();
    std::optional<int>        found;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        if (model.index(row, selector->insertedColumn()).data(Qt::DisplayRole).toString() ==
            QtStrings::fromUtf8(text))
        {
            if (found.has_value())
            {
                fail(std::format("the selector has two rows of {}", text));
            }
            found = row;
        }
    }
    std::string problem =
        found.has_value() ? clickCell(table, model.index(*found, selector->insertedColumn()), text)
                          : std::format("the selector has no row of {}", text);
    stepQuestions()[at].selectorAnswered = selectorState(*selector);
    if (problem.empty() && !selector->insertButton().isEnabled())
    {
        problem = std::format("Insert is disabled with the row of {} selected", text);
    }
    if (!problem.empty())
    {
        fail(problem);
        selector->reject();
        return;
    }
    fail(closeWithClick(*selector, selector->insertButton(), "Insert"));
}

// ------------------------------------------------------------------ the simulation extensions

std::string AnalysisToolsScenario::extensionEdit(SimulationConfigDialog& dialog,
                                                 const GuiSettingsEdit&  edit)
{
    if (dialog.simulations().size() != 1)
    {
        // The tool refuses a multi-simulation OK that replaces the other simulations' extensions.
        return "an edit of the simulation extensions in a settings dialog of several simulations";
    }
    const SimulationOptionsPanel&      panel      = dialog.optionsPanel();
    const std::shared_ptr<Simulation>& simulation = panel.simulation();
    QTROCKET_ASSERT(simulation != nullptr);
    const ExtensionsSnapshot before = extensionsSnapshot(*simulation);
    m_problem.clear();
    // What the simulation told its listeners during the edit (QtRocket's fix of OpenRocket bug 136,
    // which the tool's records list at every edit: extensionNotificationProblem()).
    ExtensionNotifications           notifications;
    const Signal<>::ScopedConnection counting{
        simulation->changed().connect([&notifications] { ++notifications.count; })};
    // The configurator's answer, when the edit has one (a dialog that opens without one fails).
    const GuiConfiguratorAnswer configurator =
        edit.configurator.value_or(GuiConfiguratorAnswer{.edits = {}, .button = {}});
    NextModalDialog::Action answer;
    if (edit.configurator.has_value())
    {
        answer = [this, &configurator, &notifications](QWidget& shown) {
            notifications.atConfigurator = notifications.count;
            notifications.configuratorEdited =
                answerConfigurator(shown, configurator) && !configurator.edits.empty();
        };
    }
    std::string problem = edit.kind == GuiSettingsEditKind::EXTENSION_MENU
                              ? extensionMenuEdit(panel, edit, answer)
                              : extensionRowEdit(panel, edit, answer);
    Input::settle();
    if (problem.empty())
    {
        problem = m_problem;
    }
    if (problem.empty() && sameExtensions(before, extensionsSnapshot(*simulation)))
    {
        problem = "the edit left the simulation's extensions as they were";
    }
    if (problem.empty())
    {
        problem = extensionNotificationProblem(edit.kind, notifications);
    }
    m_extensionsEdited = m_extensionsEdited || problem.empty();
    return problem;
}

bool AnalysisToolsScenario::answerConfigurator(QWidget& shown, const GuiConfiguratorAnswer& answer)
{
    auto* const dialog = qobject_cast<SimulationExtensionConfiguratorDialog*>(&shown);
    if (dialog == nullptr)
    {
        fail("the edit opened another dialog than a configurator: " + Input::shortClassName(shown));
        shown.close();
        return false;
    }
    GuiQuestion question;
    question.kind              = GuiQuestionKind::CONFIGURATOR;
    question.title             = utf8(dialog->windowTitle());
    question.configuratorShown = configuratorState(*dialog);
    const std::size_t at       = stepQuestions().size();
    stepQuestions().push_back(question);
    std::string problem;
    for (std::size_t edit = 0; edit < answer.edits.size() && problem.empty(); ++edit)
    {
        problem = configuratorEdit(*dialog, answer.edits[edit]);
        if (!problem.empty())
        {
            problem = std::format("edit {} of the configurator: {}", edit, problem);
        }
        Input::settle();
    }
    stepQuestions()[at].configuratorAnswered = configuratorState(*dialog);
    if (problem.empty() && answer.button != "close")
    {
        problem = "a configurator is closed with close";
    }
    const bool answered = problem.empty();
    fail(problem);
    fail(closeWithClick(*dialog, dialog->closeButton(), "Close"));
    return answered;
}

std::string AnalysisToolsScenario::configuratorEdit(
    const SimulationExtensionConfiguratorDialog& dialog, const GuiConfiguratorEdit& edit)
{
    const QString name = QtStrings::fromUtf8(edit.field);
    if (edit.field == "finSetName")
    {
        auto* const line = dialog.findChild<QLineEdit*>(name);
        if (line == nullptr)
        {
            return "the configurator has no fin set name";
        }
        if (line->text() == QtStrings::fromUtf8(edit.text))
        {
            return std::format("the field {} shows '{}' already", edit.field, edit.text);
        }
        if (std::string problem = Input::typeText(*line, edit.field, edit.text); !problem.empty())
        {
            return problem;
        }
        // Its commit at the focus loss (the tool's commitByFocusLoss()): the focus moved on.
        QTest::keyClick(line, Qt::Key_Tab);
        Input::settle();
        return line->hasFocus() ? std::string("Tab leaves the focus in the fin set name")
                                : std::string();
    }
    if (auto* const count = dialog.findChild<IntSpinBox*>(name); count != nullptr)
    {
        if (edit.unit.has_value())
        {
            return std::format("the field {} has no unit", edit.field);
        }
        const IntBinding& binding = *count->binding();
        const int         before  = binding.value();
        if (std::string problem = Input::typeNumber(*count, edit.field, edit.text);
            !problem.empty())
        {
            return problem;
        }
        return binding.value() == before
                   ? std::format("the field {} shows {} already", edit.field, edit.text)
                   : std::string();
    }
    auto* const number = dialog.findChild<UnitSpinBox*>(name);
    if (number == nullptr)
    {
        return std::format("the configurator has no field {}", edit.field);
    }
    return Input::typeValue(*number, dialog.findChild<UnitSelector*>(name), edit.unit, edit.text,
                            edit.field);
}

// ------------------------------------------------------------------ the Monte Carlo settings

std::string AnalysisToolsScenario::landingDispersion(const GuiScenarioStep& step)
{
    if (!step.landingDispersion.has_value())
    {
        return "the step has no answer to the Monte Carlo dialog";
    }
    const MainWindow&            shown = scenarioWindow();
    const SimulationPanel* const panel = simulationsTab();
    if (panel == nullptr || shown.selectedTab() != MainWindow::kSimulationTab)
    {
        return "the Flight simulations tab is not shown";
    }
    const std::vector<std::shared_ptr<Simulation>> selected = panel->table().selectedSimulations();
    if (selected.size() != 1)
    {
        return std::format("{} simulations are selected, not one", selected.size());
    }
    const bool        withSeed = selected.front()->getLandingDispersionSettings().has_value();
    IconButton* const button   = panel->landingDispersionButton();
    if (button == nullptr)
    {
        return "the tab has no Monte Carlo button";
    }
    if (!withSeed && !step.landingDispersion->seed.has_value())
    {
        return "the Monte Carlo dialog shows a random seed: the answer types one";
    }
    if (std::string problem = Input::click(*button, "Monte Carlo"); !problem.empty())
    {
        return problem;
    }
    Input::settleAndDelete();
    auto* const opened =
        shown.findChild<LandingDispersionDialog*>(QString(), Qt::FindDirectChildrenOnly);
    if (opened == nullptr || !opened->isVisible())
    {
        return "the Monte Carlo button opened no setup dialog";
    }
    const QPointer<LandingDispersionDialog> alive(opened);
    std::string problem = answerLandingDispersion(*opened, *step.landingDispersion, withSeed);
    // Through a raw pointer: GCC's -Wnull-dereference flags QPointer's operator->.
    if (LandingDispersionDialog* const still = alive.data(); still != nullptr && still->isVisible())
    {
        if (problem.empty())
        {
            problem = "the answer left the Monte Carlo dialog open";
        }
        still->reject();
    }
    Input::settleAndDelete();
    return problem;
}

std::string AnalysisToolsScenario::answerLandingDispersion(LandingDispersionDialog&          dialog,
                                                           const GuiLandingDispersionAnswer& answer,
                                                           bool withSeed)
{
    GuiQuestion question;
    question.kind            = GuiQuestionKind::LANDING_DISPERSION;
    question.title           = utf8(dialog.windowTitle());
    question.dispersionShown = landingDispersionState(dialog, withSeed);
    const std::size_t at     = stepQuestions().size();
    stepQuestions().push_back(question);
    std::string problem;
    if (answer.runs.has_value())
    {
        QSpinBox& runs   = dialog.runCountSpinner();
        const int before = runs.value();
        problem          = Input::typeNumber(runs, "Dispersed runs", *answer.runs);
        if (problem.empty() && (runs.value() == before || dialog.isRunning()))
        {
            problem =
                std::format("the run count {} is refused, shown already, or runs", *answer.runs);
        }
    }
    if (problem.empty() && answer.seed.has_value())
    {
        problem = dialog.seedField().text() == QtStrings::fromUtf8(*answer.seed)
                      ? std::format("the seed field shows {} already", *answer.seed)
                      : Input::typeText(dialog.seedField(), "Master seed", *answer.seed);
    }
    for (std::size_t edit = 0; edit < answer.edits.size() && problem.empty(); ++edit)
    {
        problem = monteCarloEdit(dialog, answer.edits[edit]);
        if (!problem.empty())
        {
            problem = std::format("edit {} of the Monte Carlo dialog: {}", edit, problem);
        }
        Input::settle();
    }
    stepQuestions()[at].dispersionAnswered = landingDispersionState(dialog, true);
    if (problem.empty() && answer.button != "close")
    {
        problem = "the Monte Carlo dialog is closed with close (Run starts an analysis)";
    }
    if (!problem.empty())
    {
        return problem;
    }
    problem = Input::click(dialog.closeButton(), "Close");
    Input::settleAndDelete();
    return problem;
}

// ------------------------------------------------------------------ the component analysis

std::string AnalysisToolsScenario::componentAnalysis(const GuiScenarioStep& step)
{
    if (!step.componentAnalysis.has_value())
    {
        return "the step has no answer to the component analysis dialog";
    }
    const ComponentAnalysisRequests& requests = session().componentAnalysisRequests();
    if (requests.dialog() != nullptr)
    {
        return "a component analysis dialog is open already";
    }
    const MainWindow& shown = scenarioWindow();
    if (std::string problem = Input::triggerAction(shown.menus().componentAnalysisAction(),
                                                   "Tools > Component analysis");
        !problem.empty())
    {
        return problem;
    }
    Input::settle();
    const ComponentAnalysisDialog* const dialog = requests.dialog();
    if (dialog == nullptr || !dialog->isVisible())
    {
        return "Tools > Component analysis opened no dialog";
    }
    std::string problem = answerConditions(dialog->generalPanel(), *step.componentAnalysis);
    if (problem.empty())
    {
        // The dialog goes at the next deletion (ComponentAnalysisRequests).
        problem = Input::click(dialog->closeButton(), "Close");
    }
    Input::settleAndDelete();
    if (ComponentAnalysisDialog* const open = requests.dialog(); open != nullptr)
    {
        if (problem.empty())
        {
            problem = "Close left the component analysis dialog open";
        }
        open->close();
        Input::settleAndDelete();
    }
    return problem;
}

std::string AnalysisToolsScenario::answerConditions(ComponentAnalysisGeneralPanel&    panel,
                                                    const GuiComponentAnalysisAnswer& answer)
{
    GuiQuestion question;
    question.kind            = GuiQuestionKind::COMPONENT_ANALYSIS;
    question.title           = utf8(panel.window()->windowTitle());
    question.conditionsShown = componentAnalysisState(panel);
    const std::size_t at     = stepQuestions().size();
    stepQuestions().push_back(question);
    std::string problem;
    bool        thetaTyped = false;
    for (std::size_t edit = 0; edit < answer.edits.size() && problem.empty(); ++edit)
    {
        const GuiConditionEdit& condition = answer.edits[edit];
        thetaTyped                        = thetaTyped || condition.field == "Theta";
        problem                           = conditionEdit(panel, condition);
        if (!problem.empty())
        {
            problem = std::format("edit {} of the component analysis dialog: {}", edit, problem);
        }
        Input::settle();
    }
    stepQuestions()[at].conditionsAnswered = componentAnalysisState(panel);
    if (!problem.empty())
    {
        return problem;
    }
    if (answer.button != "close")
    {
        return "the component analysis dialog is closed with close";
    }
    if (panel.worstToggle().isChecked())
    {
        return "Worst is on at Close: the design view would keep the worst wind direction";
    }
    if (!thetaTyped)
    {
        return "the wind direction was not typed: the design view would keep the worst one";
    }
    const RocketPanel* const view = scenarioWindow().componentRocketPanel();
    return view == nullptr ? std::string("the window has no design view")
                           : conditionsProblem(panel, *view);
}

// ------------------------------------------------------------------ the rocket optimization

std::string AnalysisToolsScenario::openOptimization()
{
    const MainWindow& shown = scenarioWindow();
    const bool        saved = shown.document().isSaved();
    if (std::string problem =
            Input::triggerAction(shown.menus().optimizationAction(), "Tools > Rocket optimization");
        !problem.empty())
    {
        return problem;
    }
    Input::settle();
    const QList<GeneralOptimizationDialog*> dialogs =
        shown.findChildren<GeneralOptimizationDialog*>();
    if (dialogs.size() != 1 || !dialogs.front()->isVisible())
    {
        return std::format("{} Rocket optimization dialogs over the window", dialogs.size());
    }
    GeneralOptimizationDialog* const dialog = dialogs.front();
    dialog->setPurgeInterval(std::chrono::milliseconds{0});
    dialog->setStartLockInterval(std::chrono::milliseconds{0});
    m_optimization = dialog;
    // OpenRocket bug 162: OpenRocket's copy() can mark the design modified; QtRocket's never does.
    return shown.document().isSaved() == saved
               ? std::string()
               : std::string(
                     "opening the Rocket optimization dialog changed the design's saved "
                     "state");
}

std::string AnalysisToolsScenario::optimizationSetup(const GuiScenarioStep& step)
{
    if (step.optimizationEdits.empty())
    {
        return "the step has no edits of the Rocket optimization dialog";
    }
    for (std::size_t edit = 0; edit < step.optimizationEdits.size(); ++edit)
    {
        if (std::string problem =
                optimizationEdit(openOptimizationDialog(), step.optimizationEdits[edit]);
            !problem.empty())
        {
            return std::format("edit {} of the Rocket optimization dialog: {}", edit, problem);
        }
        Input::settle();
    }
    return {};
}

std::string AnalysisToolsScenario::optimizationEdit(GeneralOptimizationDialog& dialog,
                                                    const GuiOptimizationEdit& edit)
{
    const bool limit = edit.kind == GuiOptimizationEditKind::RANGE ||
                       edit.kind == GuiOptimizationEditKind::MINIMUM_STABILITY ||
                       edit.kind == GuiOptimizationEditKind::MAXIMUM_STABILITY;
    if (limit && !dialog.optimizationPath().empty())
    {
        // OpenRocket bug 164: QtRocket clears the run's results, OpenRocket keeps them.
        return "bug 164: a range or a stability limit changed after a run";
    }
    switch (edit.kind)
    {
        case GuiOptimizationEditKind::ADD_MODIFIER:
            return addModifierEdit(dialog, edit);
        case GuiOptimizationEditKind::RANGE:
            return rangeEdit(dialog, edit);
        case GuiOptimizationEditKind::SIMULATION:
            return chooseItemText(dialog.simulationCombo(), edit.item, "Optimize simulation:");
        case GuiOptimizationEditKind::PARAMETER:
            return chooseItemText(dialog.parameterCombo(), edit.item, "Optimized value:");
        case GuiOptimizationEditKind::GOAL:
        {
            const int index = goalIndex(edit.item);
            return index < 0
                       ? std::format("no goal {}", edit.item)
                       : Input::chooseComboItem(dialog.goalCombo(), index, "Optimization goal:");
        }
        case GuiOptimizationEditKind::SEEK:
            return Input::typeValue(dialog.seekSpinBox(), &dialog.seekUnitSelector(), edit.unit,
                                    edit.text, "Seek value of");
        case GuiOptimizationEditKind::MINIMUM_STABILITY:
        case GuiOptimizationEditKind::MAXIMUM_STABILITY:
            return stabilityEdit(dialog, edit);
    }
    return "an edit of the Rocket optimization dialog the driver does not know";
}

std::string AnalysisToolsScenario::startOptimization()
{
    GeneralOptimizationDialog& dialog = openOptimizationDialog();
    if (dialog.isRunning() || dialog.startButton().isChecked())
    {
        return "a run is going on";
    }
    if (dialog.tableModel().rowCount() == 0)
    {
        return "no parameter is chosen: Start would show its message";
    }
    if (std::string problem = Input::click(dialog.startButton(), "Start optimization");
        !problem.empty())
    {
        return problem;
    }
    if (!dialog.isRunning() && dialog.optimizationPath().empty())
    {
        return "Start started no run";
    }
    // The run hands over at every turn of the event loop (a stability goal flies nothing), then
    // done() and the toggle's lock of no time.
    const QPointer<GeneralOptimizationDialog> alive(&dialog);
    for (int turn = 0; turn < kMaxOptimizationTurns && runGoesOn(alive.data()); ++turn)
    {
        QCoreApplication::processEvents();
    }
    Input::settleAndDelete();
    if (alive.isNull())
    {
        return "the Rocket optimization dialog went during the run";
    }
    if (dialog.isRunning() || dialog.worker() != nullptr || !dialog.startButton().isEnabled())
    {
        return "the run did not end";
    }
    return {};
}

std::string AnalysisToolsScenario::applyOptimization()
{
    const GeneralOptimizationDialog& dialog = openOptimizationDialog();
    std::string problem = Input::click(dialog.applyButton(), "Apply optimization");
    Input::settleAndDelete();
    return problem;
}

}  // namespace QtRocket::Gui::Test
