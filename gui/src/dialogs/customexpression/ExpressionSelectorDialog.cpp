#include "QtRocket/gui/dialogs/customexpression/ExpressionSelectorDialog.h"

#include <cmath>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QModelIndex>
#include <QObject>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QTableView>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/gui/dialogs/customexpression/SelectorRowSorter.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the selectors' error reports.
[[nodiscard]] QString selectorContext()
{
    return QStringLiteral("Expression selector");
}

/// The selector's table (Java: a JTable in a JScrollPane): the size it asks for is JTable's
/// preferred viewport with the header and the frame; the Enter key without a modifier (but the
/// keypad's) inserts the selected row (Java's WHEN_ANCESTOR_OF_FOCUSED_COMPONENT binding of
/// VK_ENTER), and typing selects no row (Qt's keyboard search; Java's table has none).
class SelectorTableView final : public QTableView
{
public:
    SelectorTableView(std::function<void()> onEnter, QWidget* parent)
      : QTableView(parent), m_onEnter(std::move(onEnter))
    {
    }

    [[nodiscard]] QSize sizeHint() const override
    {
        const int frame = 2 * frameWidth();
        return {ExpressionSelectorDialog::kViewportWidth + frame,
                ExpressionSelectorDialog::kViewportHeight +
                    horizontalHeader()->sizeHint().height() + frame};
    }

    void keyboardSearch(const QString& /*search*/) override { }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        const Qt::KeyboardModifiers modifiers = event->modifiers() & ~Qt::KeypadModifier;
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
            modifiers == Qt::NoModifier)
        {
            event->accept();
            Guard::run(m_onEnter, selectorContext());
            return;
        }
        QTableView::keyPressEvent(event);
    }

private:
    std::function<void()> m_onEnter;
};

/// A button of the selector's row, named @p name: 100 to 200 pixels wide, never a default button
/// (Return in the table inserts; Java's dialog has no default button).
[[nodiscard]] QPushButton* selectorButton(QWidget* parent, const QString& text, const QString& name)
{
    auto* button = makeChild<QPushButton>(parent, text);
    button->setObjectName(name);
    button->setAutoDefault(false);
    button->setMinimumWidth(ExpressionSelectorDialog::kButtonWidth);
    button->setMaximumWidth(ExpressionSelectorDialog::kButtonMaximumWidth);
    return button;
}

}  // namespace

ExpressionSelectorDialog::ExpressionSelectorDialog(QWidget* parent) : QDialog(parent)
{
    // DOCUMENT_MODAL: the builder and its window wait.
    setWindowModality(Qt::WindowModal);

    auto* layout = makeChild<QVBoxLayout>(this);
    m_table      = makeChild<SelectorTableView>(this, [this] { insertSelectedRow(); });
    m_table->setObjectName(QStringLiteral("table"));
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(false);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->horizontalHeader()->setStretchLastSection(true);
    // The columns stay in their places (a deviation, see the class comment).
    m_table->horizontalHeader()->setSectionsMovable(false);
    // "wrap, push, grow".
    layout->addWidget(m_table, 1);

    // "right, width :100:200, split 2": Cancel, then Insert, at the right.
    auto* buttonPanel = makeChild<QWidget>(this);
    auto* buttonRow   = makeChild<QHBoxLayout>(buttonPanel);
    buttonRow->setContentsMargins(0, 0, 0, 0);
    buttonRow->addStretch(1);
    //: dlg.but.cancel
    m_cancelButton = selectorButton(buttonPanel, tr("Cancel"), QStringLiteral("cancelButton"));
    buttonRow->addWidget(m_cancelButton);
    // The subclass gives the text ("Insert Operator", "Insert Variable").
    m_insertButton = selectorButton(buttonPanel, QString(), QStringLiteral("insertButton"));
    // Disabled by default, only enabled when a row is selected (Java's comment).
    m_insertButton->setEnabled(false);
    buttonRow->addWidget(m_insertButton);
    layout->addWidget(buttonPanel);

    connect(m_cancelButton, &QPushButton::clicked, this, [this] { reject(); });
    connect(m_insertButton, &QPushButton::clicked, this,
            guarded([this] { insertSelectedRow(); }, selectorContext()));
    connect(m_table, &QAbstractItemView::doubleClicked, this,
            guarded([this] { insertSelectedRow(); }, selectorContext()));
}

ExpressionSelectorDialog::~ExpressionSelectorDialog() = default;

void ExpressionSelectorDialog::setTableModel(QAbstractItemModel& model, int insertedColumn,
                                             std::span<const double> columnShares)
{
    if (m_table->model() != nullptr)
    {
        bug("ExpressionSelectorDialog: the table has a model already");
    }
    if (insertedColumn < 0 || insertedColumn >= model.columnCount())
    {
        bug("ExpressionSelectorDialog: the column " + std::to_string(insertedColumn) +
            " is not one of the model's");
    }
    m_insertedColumn = insertedColumn;
    m_rowSorter      = makeChild<SelectorRowSorter>(this, model);
    m_table->setModel(m_rowSorter);
    m_rowSorter->connectHeader(*m_table->horizontalHeader());
    // Java: setPreferredWidth((int) (share * width)) of each column; the last one takes the
    // rest (stretchLastSection).
    int column = 0;
    for (const double share : columnShares)
    {
        m_table->setColumnWidth(column, static_cast<int>(std::floor(share * kViewportWidth)));
        ++column;
    }
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            guarded([this] { updateInsertButton(); }, selectorContext()));
    updateInsertButton();
}

std::optional<QString> ExpressionSelectorDialog::selectedText() const
{
    const QItemSelectionModel* const selection = m_table->selectionModel();
    if (selection == nullptr || m_rowSorter == nullptr)
    {
        return std::nullopt;
    }
    const QModelIndexList rows = selection->selectedRows(m_insertedColumn);
    if (rows.size() != 1)
    {
        return std::nullopt;
    }
    return rows.front().data(Qt::DisplayRole).toString();
}

bool ExpressionSelectorDialog::insertSelectedRow()
{
    // OpenRocket bug 155: nothing without a selected row (Java reads the row -1 and throws).
    std::optional<QString> text = selectedText();
    if (!text.has_value())
    {
        return false;
    }
    m_insertedText = std::move(text);
    accept();
    return true;
}

void ExpressionSelectorDialog::updateInsertButton()
{
    m_insertButton->setEnabled(selectedText().has_value());
}

}  // namespace QtRocket::Gui
