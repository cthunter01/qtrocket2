#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include <QAbstractItemModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintableKind.h"

namespace QtRocket
{
class Rocket;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The model of the print dialog's tree of what can be printed, a check box in every row
/// (OpenRocket's RocketPrintTree with its CheckTreeManager, CheckTreeSelectionModel,
/// CheckTreeCellRenderer and CheckBoxNode, swing gui/print/components/). One column. PrintTreeView
/// shows it.
///
/// Two shapes (RocketPrintTree's two create()):
/// - UNSTAGED: the rocket's row, below it the eight kinds (kAllPrintableKinds);
/// - STAGED: a row per stage with "Parts detail" and "Fin templates" (the stage specific kinds)
///   below it, then the six other kinds beside the stages; all of it below the rocket's row when
///   there is more than one stage, else at the top level.
/// The dialog shows the staged one for a design of more than one stage ("Show by stage").
///
/// The ticks of the kinds' rows are the only state. A row with rows below it is ticked exactly
/// while everything below it is, and draws as unticked else (the renderer knows two states: it
/// shows isPathSelected(path, true), never isPartiallySelected()); ticking or unticking it sets
/// everything below it. That is what CheckTreeSelectionModel's bookkeeping comes to, which keeps
/// the topmost ticked paths. A kind's row starts as isInitiallySelected() says: every kind but the
/// Monte Carlo analysis report.
///
/// The model holds texts, kinds and stage numbers, never a component: the design may change
/// while it lives (the dialog is modal, but its flow runs simulations).
///
/// OpenRocket bugs fixed here:
/// - bug 246, "The ticks to print are read from state that only painting updates":
///   getToBePrinted() (RocketPrintTree.java:200-221) reads the CheckBoxNodes' own flags, which
///   CheckTreeCellRenderer (:70-74) sets when it paints a row, so that a row that was not painted
///   since its tick changed (one scrolled out of sight) prints as before. selection() reads the
///   ticks.
/// - bug 247, "A staged tree with one top-level stage starts with only the stage ticked": the
///   renderer, called while the tree measures its visible rows after setCellRenderer(), writes
///   "not selected" into the CheckBoxNodes of the top-level rows before CheckTreeManager's
///   initializeSelections() (:44-58) reads them; the rows hidden below a collapsed parent keep
///   their defaults. So a staged tree without a rocket's row starts with the stage's two rows
///   ticked and the six others not. Here the defaults go by kind, whatever the shape.
/// - bug 248, "With 'Show by stage' off the stage kinds print stage 0 only; parallel stages are in
///   neither tree": the unstaged tree's rows have no stage (NamedVector's number stays 0, :75-79),
///   and the staged tree is made of rocket.getChildren() (PrintDialog.java:121), which holds no
///   parallel stage. selection() of the unstaged tree gives the stage specific kinds every stage
///   of the design, and stagesOf() every stage of getStageList(), parallel ones too.
class PrintTreeModel final : public QAbstractItemModel
{
    Q_OBJECT

public:
    /// A stage of the design.
    struct Stage
    {
        /// Its stage number (AxialStage::getStageNumber()).
        int     number{0};
        QString name;

        [[nodiscard]] bool operator==(const Stage&) const = default;
    };

    /// How the tree is arranged (see the class comment).
    enum class Shape
    {
        UNSTAGED,
        STAGED,
    };

    /// The tree of a rocket named @p rocketName (shown as it is, also when it is empty) with the
    /// stages @p stages (stagesOf()), the kinds' rows ticked as they start.
    PrintTreeModel(Shape shape, const QString& rocketName, std::vector<Stage> stages,
                   QObject* parent = nullptr);
    ~PrintTreeModel() override;
    PrintTreeModel(const PrintTreeModel&)            = delete;
    PrintTreeModel& operator=(const PrintTreeModel&) = delete;
    PrintTreeModel(PrintTreeModel&&)                 = delete;
    PrintTreeModel& operator=(PrintTreeModel&&)      = delete;

    /// The stages of @p rocket by number (Rocket::getStageList()), parallel stages too (bug 248).
    [[nodiscard]] static std::vector<Stage> stagesOf(const Rocket& rocket);

    // ------------------------------------------------------------------- QAbstractItemModel

    [[nodiscard]] QModelIndex index(int row, int column,
                                    const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QModelIndex parent(const QModelIndex& child) const override;
    [[nodiscard]] int         rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] int         columnCount(const QModelIndex& parent = QModelIndex()) const override;
    /// Qt::DisplayRole: the rocket's or the stage's name, or the kind's text (printableKindText());
    /// Qt::CheckStateRole: Qt::Checked while isTicked(), else Qt::Unchecked.
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    /// With Qt::CheckStateRole: ticks (Qt::Checked) or unticks (Qt::Unchecked) the row, a row with
    /// rows below it with everything below it; then dataChanged() for every row whose shown state
    /// changed, the parents' included, and ticksChanged() once (neither for an edit that changes
    /// nothing). False, and nothing done, for another role or value or an index that is not one of
    /// this model's.
    bool setData(const QModelIndex& index, const QVariant& value, int role) override;
    /// Every row is enabled, selectable and user checkable.
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;

    // -------------------------------------------------------------------------- the rows
    // An invalid index and one of another model are no row: no kind, no stage, not ticked.

    [[nodiscard]] Shape shape() const noexcept { return m_shape; }

    /// The kind of the row at @p index; nullopt for the rocket's and a stage's row.
    [[nodiscard]] std::optional<PrintableKind> kindOf(const QModelIndex& index) const;

    /// In the staged tree the number of the stage whose row, or a row below whose row, is at
    /// @p index; nullopt for every other row.
    [[nodiscard]] std::optional<int> stageOf(const QModelIndex& index) const;

    /// Whether the row at @p index shows a tick: a kind's own, a parent's while everything below it
    /// is ticked.
    [[nodiscard]] bool isTicked(const QModelIndex& index) const;

    /// Whether any kind's row is ticked: there is something to print (OpenRocket bug 251 is the
    /// dialog's, which enables its outputs by this).
    [[nodiscard]] bool anyTicked() const noexcept;

    /// What the ticks choose to print (Java's getToBePrinted(), read from the ticks: bug 246): a
    /// stage specific kind for the stage of its row in the staged tree, for every stage of the
    /// design in the unstaged one (bug 248; for none when the design has no stage), the other
    /// kinds without a stage.
    [[nodiscard]] PrintSelection selection() const;

Q_SIGNALS:
    /// The ticks changed: after the dataChanged() of the rows, once per edit.
    void ticksChanged();

private:
    /// A row, in m_rows by its place in pre-order (its QModelIndex's internal id).
    struct Row
    {
        QString                      text;
        std::optional<PrintableKind> kind;
        std::optional<int>           stage;
        /// The parent's place in m_rows; nullopt at the top level.
        std::optional<std::size_t> parent;
        /// The places of the rows directly below.
        std::vector<std::size_t> children;
        /// The row's number among its parent's.
        int row{0};
        /// A kind's tick; unused for a row with rows below it.
        bool ticked{false};
    };

    /// Adds a row below @p parent (nullopt: at the top level) and returns its place.
    std::size_t append(std::optional<std::size_t> parent, const QString& text);
    /// Adds the row of @p kind, of the stage @p stage when given, ticked as it starts.
    void appendKind(std::optional<std::size_t> parent, PrintableKind kind,
                    std::optional<int> stage);
    void buildUnstaged(const QString& rocketName);
    void buildStaged(const QString& rocketName);

    /// The place of the row at @p index, or nullopt when it is not one of this model's.
    [[nodiscard]] std::optional<std::size_t>      placeOf(const QModelIndex& index) const noexcept;
    [[nodiscard]] QModelIndex                     indexAt(std::size_t place) const;
    [[nodiscard]] const std::vector<std::size_t>& childrenOf(
        std::optional<std::size_t> parent) const;
    /// Whether the row at @p place shows a tick.
    [[nodiscard]] bool tickedAt(std::size_t place) const;
    /// Every row's shown state, in pre-order.
    [[nodiscard]] std::vector<bool> shownTicks() const;
    /// Sets the kinds' rows at and below @p place.
    void setTicked(std::size_t place, bool ticked);
    /// Adds the ticked kind @p kind, whose row is of the stage @p stage, to @p selection.
    void addTo(PrintSelection& selection, PrintableKind kind, std::optional<int> stage) const;

    Shape                    m_shape;
    std::vector<Stage>       m_stages;
    std::vector<Row>         m_rows;
    std::vector<std::size_t> m_topLevel;
};

}  // namespace QtRocket::Gui
