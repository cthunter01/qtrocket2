#pragma once

#include <functional>
#include <memory>

#include <QObject>
#include <QString>
#include <QStyledItemDelegate>

class QAbstractItemModel;
class QEvent;
class QModelIndex;
class QStyleOptionViewItem;
class QWidget;

namespace QtRocket::Gui
{

class DoubleBinding;

/// The delegate of a table whose cells hold a number in a unit (OpenRocket's DoubleCellEditor,
/// swing gui/components/: a JSpinner over a DoubleModel; the optimizer's Minimum and Maximum
/// cells, the wind levels' table, the fin points' table). It edits the cells in one of two ways:
///
/// - Made with a BindingProvider, it edits a cell in a UnitSpinBox over the binding the provider
///   gives for it (object name "cellEditor", no frame), and opens no editor where the provider
///   gives none: the spin box shows the binding's value in its current unit and steps it by the
///   unit's steps, and the view's commit (a focus loss, Enter, Tab: setModelData()) commits the
///   typed text into the binding (UnitSpinBox::commitEdit()), which writes its source; the model
///   is not written (it shows the source's value). Escape drops the typed text and closes the
///   editor without a commit (Qt's delegate would close it, and the spin box commit its text when
///   it loses the focus then).
/// - Made without one, it edits a cell as Qt's delegate does: a line edit on the model's
///   Qt::EditRole text, the number in the column's unit, which the model's setData() parses (the
///   fin points' table).
///
/// Either way an editor the user has typed in keeps its text when the model's data change: Qt's
/// view sets the data of every open editor again at dataChanged(), Java's JTable never sets an
/// open editor's value again. A spin box over a binding shows the binding, which follows its
/// source, so the delegate never sets its data; a line edit takes the model's text until the user
/// types in it.
///
/// What the provider throws, and a commit's BugError, is reported (Guard) under the context given
/// to the constructor; the provider's cell then gets no editor. The Opened callback hears of every
/// editor the delegate opens, with its cell (the wind table keeps the open one). A table that
/// draws its cells its own way derives from this delegate (initStyleOption()).
class DoubleCellDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    /// The binding a cell is edited through, or null for a cell that gets no editor.
    using BindingProvider = std::function<std::shared_ptr<DoubleBinding>(const QModelIndex&)>;
    /// Told of every editor the delegate opens, with its cell.
    using Opened = std::function<void(QWidget&, const QModelIndex&)>;

    /// A delegate whose cells are edited through the bindings of @p provider (an empty provider:
    /// every cell as text, as the other constructor), telling @p opened (which may be empty) of
    /// each editor, with @p context as the context of its reports.
    DoubleCellDelegate(BindingProvider provider, Opened opened, QString context, QObject* parent);
    /// A delegate whose cells are all edited as text (Qt's line edit on the model's text).
    explicit DoubleCellDelegate(QObject* parent);
    ~DoubleCellDelegate() override;
    DoubleCellDelegate(const DoubleCellDelegate&)            = delete;
    DoubleCellDelegate& operator=(const DoubleCellDelegate&) = delete;
    DoubleCellDelegate(DoubleCellDelegate&&)                 = delete;
    DoubleCellDelegate& operator=(DoubleCellDelegate&&)      = delete;

    /// A UnitSpinBox over the cell's binding (none without one), or Qt's editor for a delegate
    /// without a provider.
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                          const QModelIndex& index) const override;
    /// Nothing for a spin box (it shows its binding) or a line edit the user has typed in; Qt's
    /// otherwise.
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    /// Commits a spin box's text into its binding; Qt's for another editor.
    void setModelData(QWidget* editor, QAbstractItemModel* model,
                      const QModelIndex& index) const override;

protected:
    /// Escape drops a spin box's edit before it closes (see the class comment).
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    BindingProvider m_provider;
    Opened          m_opened;
    QString         m_context;
};

}  // namespace QtRocket::Gui
