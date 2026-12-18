#include "dialogs/optimization/OptimizationTestSupport.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QGroupBox>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QObject>
#include <QPushButton>
#include <QScrollArea>
#include <QString>
#include <QTableView>
#include <QTreeView>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/dialogs/optimization/OptimizationWorker.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/DescriptionArea.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/optimization/DefaultSimulationModifierService.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationCache.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/AutomaticDimensions.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenOptimizer.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::GoldenOptimizerCase;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;

/// The most turns of the event loop a test waits for a run's end (a failure, never a hang).
constexpr int kMaxRunTurns = 20000;

/// @p items joined by '|'.
[[nodiscard]] std::string joinedItems(const std::vector<std::string>& items)
{
    std::string joined;
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        joined += (i > 0 ? "|" : "") + items[i];
    }
    return joined;
}

/// " disabled", " hidden" and " tip=<tip>", as the widget's state says.
[[nodiscard]] std::string stateSuffix(bool enabled, bool visible, const std::string& tip)
{
    std::string suffix;
    if (!enabled)
    {
        suffix += " disabled";
    }
    if (!visible)
    {
        suffix += " hidden";
    }
    if (!tip.empty())
    {
        suffix += " tip=" + tip;
    }
    return suffix;
}

/// The line of @p widget without its state; nullopt for a container the walk enters.
[[nodiscard]] std::optional<std::string> describeOptimizationWidget(const QWidget& widget)
{
    if (qobject_cast<const DescriptionArea*>(&widget) != nullptr)
    {
        return "DESCRIPTION";
    }
    if (const auto* const table = qobject_cast<const QTableView*>(&widget))
    {
        const QAbstractItemModel& model = *table->model();
        std::vector<std::string>  columns;
        columns.reserve(static_cast<std::size_t>(model.columnCount()));
        for (int column = 0; column < model.columnCount(); ++column)
        {
            columns.push_back(
                QtStrings::toUtf8(model.headerData(column, Qt::Horizontal).toString()));
        }
        return "TABLE columns=" + joinedItems(columns) +
               " rows=" + std::to_string(model.rowCount());
    }
    if (qobject_cast<const QTreeView*>(&widget) != nullptr)
    {
        return "TREE";
    }
    if (const auto* const spinBox = qobject_cast<const UnitSpinBox*>(&widget))
    {
        const DoubleBinding& binding = *spinBox->binding();
        return "SPINNER " + QtStrings::toUtf8(spinBox->text()) +
               " value=" + Strings::javaDoubleToString(binding.value()) +
               " unit=" + QtStrings::toUtf8(QtStrings::unitSymbol(binding.getCurrentUnit()));
    }
    if (const auto* const selector = qobject_cast<const UnitSelector*>(&widget))
    {
        return "UNIT " + QtStrings::toUtf8(QtStrings::unitSymbol(selector->getSelectedUnit()));
    }
    if (const auto* const combo = qobject_cast<const QComboBox*>(&widget))
    {
        std::vector<std::string> items;
        items.reserve(static_cast<std::size_t>(combo->count()));
        for (int index = 0; index < combo->count(); ++index)
        {
            items.push_back(QtStrings::toUtf8(combo->itemText(index)));
        }
        return "COMBO " + QtStrings::toUtf8(combo->currentText()) + " items=" + joinedItems(items) +
               " selected=" + std::to_string(combo->currentIndex());
    }
    if (const auto* const check = qobject_cast<const QCheckBox*>(&widget))
    {
        return "CHECK " + QtStrings::toUtf8(check->text()) +
               (check->isChecked() ? " selected" : "");
    }
    if (const auto* const button = qobject_cast<const QPushButton*>(&widget))
    {
        if (button->isCheckable())
        {
            return "TOGGLE " + QtStrings::toUtf8(button->text()) +
                   (button->isChecked() ? " selected" : "");
        }
        return "BUTTON " + QtStrings::toUtf8(button->text());
    }
    if (const auto* const label = qobject_cast<const QLabel*>(&widget))
    {
        return "LABEL " + QtStrings::toUtf8(label->text());
    }
    return std::nullopt;
}

void walkOptimizationWidget(const QWidget& widget, const QWidget& root, const std::string& indent,
                            std::vector<std::string>& lines);

void walkOptimizationLayout(const QLayout& layout, const QWidget& root, const std::string& indent,
                            std::vector<std::string>& lines)
{
    for (int index = 0; index < layout.count(); ++index)
    {
        QLayoutItem* const item = layout.itemAt(index);
        if (const QLayout* const inner = item->layout(); inner != nullptr)
        {
            walkOptimizationLayout(*inner, root, indent, lines);
        }
        else if (const QWidget* const widget = item->widget(); widget != nullptr)
        {
            walkOptimizationWidget(*widget, root, indent, lines);
        }
    }
}

void walkOptimizationWidget(const QWidget& widget, const QWidget& root, const std::string& indent,
                            std::vector<std::string>& lines)
{
    if (const std::optional<std::string> line = describeOptimizationWidget(widget);
        line.has_value())
    {
        lines.push_back(indent + *line +
                        stateSuffix(widget.isEnabled(), widget.isVisibleTo(&root),
                                    QtStrings::toUtf8(widget.toolTip())));
        return;
    }
    std::string inner = indent;
    if (const auto* const box = qobject_cast<const QGroupBox*>(&widget);
        box != nullptr && !box->title().isEmpty())
    {
        lines.push_back(indent + "BORDER " + QtStrings::toUtf8(box->title()));
        inner += "  ";
    }
    if (const auto* const scrollArea = qobject_cast<const QScrollArea*>(&widget);
        scrollArea != nullptr && scrollArea->widget() != nullptr)
    {
        walkOptimizationWidget(*scrollArea->widget(), root, inner, lines);
        return;
    }
    if (const QLayout* const layout = widget.layout(); layout != nullptr)
    {
        walkOptimizationLayout(*layout, root, inner, lines);
    }
}

/// The line of the pins' @p entry without its indentation and state.
[[nodiscard]] std::string pinLine(const SwingEntryPin& entry)
{
    const std::string text(entry.textOrEmpty());
    switch (entry.kind)
    {
        case SwingEntryKind::LABEL:
            return "LABEL " + text;
        case SwingEntryKind::BUTTON:
            return "BUTTON " + text;
        case SwingEntryKind::TOGGLE:
            return "TOGGLE " + text + (entry.selected ? " selected" : "");
        case SwingEntryKind::CHECK:
            return "CHECK " + text + (entry.selected ? " selected" : "");
        case SwingEntryKind::COMBO:
            return "COMBO " + text + " items=" + joinedItems(entry.items) +
                   " selected=" + std::to_string(entry.selectedIndex.value_or(-1));
        case SwingEntryKind::SPINNER:
            return "SPINNER " + text + " value=" +
                   (entry.value.has_value() ? Strings::javaDoubleToString(*entry.value) : "none") +
                   " unit=" + entry.unit.value_or("");
        case SwingEntryKind::UNIT:
            return "UNIT " + text;
        case SwingEntryKind::TABLE:
            return "TABLE columns=" + joinedItems(entry.columns) +
                   " rows=" + std::to_string(entry.rows.value_or(-1));
        case SwingEntryKind::TREE:
            return "TREE";
        case SwingEntryKind::DESCRIPTION:
            return "DESCRIPTION";
        case SwingEntryKind::BORDER:
            return "BORDER " + text;
        default:
            ADD_FAILURE() << "a widget the optimization dialog does not have: "
                          << QtRocket::Test::swingEntryKindName(entry.kind);
            return std::string(QtRocket::Test::swingEntryKindName(entry.kind));
    }
}

}  // namespace

const Simulation* OptimizationExample::firstSimulation() const
{
    // The document keeps holding it.
    return copy->getSimulationCount() == 0 ? nullptr : copy->getSimulation(0).get();
}

const RocketComponent& OptimizationExample::rocket() const
{
    return copy->getRocket();
}

std::optional<OptimizationExample> loadOptimizationExample(std::string_view file)
{
    const QtRocket::Test::GoldenExample* const example = QtRocket::Test::findGoldenExample(file);
    if (example == nullptr)
    {
        ADD_FAILURE() << file << ": no such example";
        return std::nullopt;
    }
    Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
    if (!loaded.has_value())
    {
        ADD_FAILURE() << file << ": " << loaded.error().message;
        return std::nullopt;
    }
    OptimizationExample result{.loaded = std::move(*loaded), .copy = nullptr, .modifiers = {}};
    result.copy = result.loaded.document->copy();
    if (!settleAutomaticDimensions(result.copy->getRocket()).has_value())
    {
        ADD_FAILURE() << file << ": the copy does not settle";
        return std::nullopt;
    }
    result.modifiers = DefaultSimulationModifierService::getModifiers(*result.copy);
    return result;
}

std::shared_ptr<SimulationModifier> optimizationModifierOf(
    const std::vector<std::shared_ptr<SimulationModifier>>& modifiers,
    const RocketComponent& component, std::string_view name)
{
    for (const std::shared_ptr<SimulationModifier>& modifier : modifiers)
    {
        if (modifier->getRelatedComponent().id == component.getId() && modifier->getName() == name)
        {
            return modifier;
        }
    }
    ADD_FAILURE() << "no modifier " << name << " of " << component.getName();
    return nullptr;
}

std::unique_ptr<OpenRocketDocument> loadOptimizationDesign(std::string_view file)
{
    const QtRocket::Test::GoldenExample* const example = QtRocket::Test::findGoldenExample(file);
    if (example == nullptr)
    {
        ADD_FAILURE() << file << ": no such example";
        return nullptr;
    }
    Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
    if (!loaded.has_value())
    {
        ADD_FAILURE() << file << ": " << loaded.error().message;
        return nullptr;
    }
    return std::move(loaded->document);
}

std::vector<std::string> optimizationDialogWalk(const QWidget& root)
{
    std::vector<std::string> lines;
    walkOptimizationWidget(root, root, std::string(), lines);
    return lines;
}

std::vector<std::string> optimizationPinWalk(const std::vector<SwingEntryPin>& walk)
{
    std::vector<std::string> lines;
    lines.reserve(walk.size());
    for (const SwingEntryPin& entry : walk)
    {
        std::string indent;
        for (std::optional<std::size_t> parent = entry.parent; parent.has_value();
             parent                            = walk[*parent].parent)
        {
            indent += "  ";
        }
        std::string line = indent + pinLine(entry);
        if (entry.kind != SwingEntryKind::BORDER)
        {
            line += stateSuffix(entry.enabled, entry.visible, entry.tip.value_or(""));
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

void hearOptimizationRun(OptimizationWorker& worker, const GeneralOptimizationDialog& dialog,
                         OptimizationRunRecord& record)
{
    QObject::connect(&worker, &OptimizationWorker::functionEvaluated, &worker,
                     [&record](const std::vector<FunctionEvaluationData>& evaluations) {
                         record.heard.insert(record.heard.end(), evaluations.begin(),
                                             evaluations.end());
                     });
    QObject::connect(&worker, &OptimizationWorker::optimizationStepTaken, &worker,
                     [&record](const std::vector<OptimizationStepData>& steps) {
                         record.steps.insert(record.steps.end(), steps.begin(), steps.end());
                     });
    QObject::connect(&worker, &OptimizationWorker::done, &worker,
                     [&record, &worker, &dialog](const std::optional<Error>& error) {
                         ++record.doneCount;
                         record.error     = error;
                         record.run.error = error;
                         record.run.steps = record.steps;
                         record.run.heard = record.heard;
                         if (const FunctionOptimizer* const optimizer = worker.optimizer();
                             optimizer != nullptr)
                         {
                             record.run.status       = optimizer->status();
                             record.run.evaluations  = optimizer->cache().evaluations();
                             record.run.optimum      = optimizer->optimumPoint();
                             record.run.optimumValue = optimizer->optimumValue();
                         }
                         record.startEnabledAtDone = dialog.startButton().isEnabled();
                         record.startTextAtDone    = dialog.startButton().text();
                     });
}

bool turnUntilTheOptimizationEnds(const OptimizationRunRecord& record)
{
    for (int turn = 0; turn < kMaxRunTurns && record.doneCount == 0; ++turn)
    {
        QCoreApplication::processEvents();
    }
    return record.doneCount > 0;
}

std::optional<GoldenOptimizerCase> goldenOptimizerCaseNamed(std::string_view name)
{
    Result<GoldenOptimizerCase> golden = QtRocket::Test::loadGoldenOptimizerCase(name);
    if (!golden.has_value())
    {
        ADD_FAILURE() << "the optimizer golden " << name << ": " << golden.error().message;
        return std::nullopt;
    }
    return std::move(*golden);
}

testing::AssertionResult takesTheGoldensPath(const GoldenOptimizerCase&   golden,
                                             const OptimizationRunRecord& record)
{
    const std::vector<std::string> differences =
        QtRocket::Test::goldenOptimizerDifferences(golden, record.run);
    if (differences.empty())
    {
        return testing::AssertionSuccess();
    }
    testing::AssertionResult failure = testing::AssertionFailure();
    failure << golden.name << "'s path differs from OpenRocket's in " << differences.size()
            << " ways:";
    for (const std::string& difference : differences)
    {
        failure << "\n  " << difference;
    }
    return failure;
}

testing::AssertionResult showsTheEndOfTheGoldenRun(const GeneralOptimizationDialog& dialog,
                                                   const GoldenOptimizerCase&       golden,
                                                   const OptimizationRunRecord&     record)
{
    const std::size_t steps = golden.steps.size();
    if (dialog.isRunning() || dialog.worker() != nullptr ||
        dialog.startButton().text() != GeneralOptimizationDialog::startText() ||
        dialog.startButton().isChecked())
    {
        return testing::AssertionFailure() << "the run is not over";
    }
    if (dialog.stepCount() != static_cast<int>(steps) ||
        dialog.stepCountLabel().text() != QString::number(steps) ||
        dialog.evaluationCount() != static_cast<int>(golden.evaluations.size()) ||
        dialog.evaluationHistory().size() != golden.evaluations.size() ||
        dialog.optimizationPath().size() != steps + 1)
    {
        return testing::AssertionFailure()
               << "the counters: " << dialog.stepCount() << " steps, " << dialog.evaluationCount()
               << " evaluations, " << dialog.optimizationPath().size() << " points";
    }
    if (record.steps.empty() || dialog.stepSize() != record.steps.back().stepSize)
    {
        return testing::AssertionFailure() << "the step size is " << dialog.stepSize();
    }
    // Plot path needs a path and one or two modifiers (Java's updateComponents()).
    const bool plottable = golden.modifiers.size() <= 2;
    if (dialog.plotButton().isEnabled() != plottable || !dialog.saveButton().isEnabled())
    {
        return testing::AssertionFailure()
               << "Plot path is " << (dialog.plotButton().isEnabled() ? "enabled" : "disabled")
               << " and Save path " << (dialog.saveButton().isEnabled() ? "enabled" : "disabled");
    }
    if (record.startEnabledAtDone ||
        record.startTextAtDone != GeneralOptimizationDialog::startText())
    {
        return testing::AssertionFailure() << "the toggle was not locked as the run ended";
    }
    return testing::AssertionSuccess();
}

}  // namespace QtRocket::Gui::Test
