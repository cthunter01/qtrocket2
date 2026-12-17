#pragma once

#include <memory>
#include <span>
#include <vector>

#include <QObject>
#include <QTreeView>

class QAbstractItemModel;
class QMouseEvent;
class QWidget;

namespace QtRocket
{
class SimulationModifier;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class SimulationModifierTreeModel;

/// The Rocket optimization dialog's tree of available parameters (OpenRocket's
/// SimulationModifierTree, a BasicTree; the field availableModifierTree of
/// GeneralOptimizationDialog, whose object name it takes): a QTreeView of a
/// SimulationModifierTreeModel.
///
/// - BasicTree's look: the rocket's row without an expand handle (showsRootHandles false), 26
///   pixels of indentation per level (ComponentTreeView::kIndentation), a double-click that does
///   not expand or collapse (toggleClickCount 0); no header, one column; several rows selectable
///   at once (JTree's DISCONTIGUOUS_TREE_SELECTION: Ctrl adds a row, Shift a range); nothing is
///   edited, dragged or dropped.
/// - Java's expandComponents(): every component's row is made visible (its ancestors expanded),
///   the "Optimization Parameters" groups and the components with only modifiers stay collapsed;
///   at construction and after every reset of the model (populate(): Java's resetDesign() calls
///   expandComponents() after populateTree()).
/// - A double-click while exactly one modifier is selected asks for it to be added
///   (addRequested(): GeneralOptimizationDialog's mouse listener on the tree, which adds it and
///   clears the history); the dialog answers.
/// - selectModifiers() selects modifiers as JTree.setSelectionPaths() does, making them visible
///   (JTree's expandsSelectedPaths).
///
/// The model must outlive the view; the view shows no other (setModel() is a BugError).
class SimulationModifierTree final : public QTreeView
{
    Q_OBJECT

public:
    /// The view of @p model, which must outlive it.
    explicit SimulationModifierTree(SimulationModifierTreeModel& model, QWidget* parent = nullptr);
    ~SimulationModifierTree() override;
    SimulationModifierTree(const SimulationModifierTree&)            = delete;
    SimulationModifierTree& operator=(const SimulationModifierTree&) = delete;
    SimulationModifierTree(SimulationModifierTree&&)                 = delete;
    SimulationModifierTree& operator=(SimulationModifierTree&&)      = delete;

    /// The model, set at construction.
    [[nodiscard]] SimulationModifierTreeModel& modifierModel() const noexcept { return *m_model; }

    /// A BugError: the view shows its own model only.
    void setModel(QAbstractItemModel* model) override;

    /// Java's expandComponents(): makes every component's row visible (see the class comment).
    void expandComponents();

    /// The modifiers of the selected rows, in the order of the selection (Java's
    /// getSelectedAvailableModifiers(): the selection's paths whose node is a modifier).
    [[nodiscard]] std::vector<std::shared_ptr<SimulationModifier>> selectedModifiers() const;

    /// Selects the rows of the tree's modifiers equal to each of @p modifiers
    /// (SimulationModifier::equals()), in that order, in place of the selection, each made
    /// visible; a modifier the tree does not have is skipped.
    void selectModifiers(std::span<const std::shared_ptr<SimulationModifier>> modifiers);

Q_SIGNALS:
    /// A double-click with exactly @p modifiers selected (one modifier): add it to the
    /// optimization.
    void addRequested(std::vector<std::shared_ptr<SimulationModifier>> modifiers);

protected:
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    SimulationModifierTreeModel* m_model;
};

}  // namespace QtRocket::Gui
