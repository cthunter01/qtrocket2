#include "QtRocket/gui/widgets/HeaderToolTipTable.h"

#include <functional>
#include <utility>

#include <QAbstractItemModel>
#include <QEvent>
#include <QHeaderView>
#include <QHelpEvent>
#include <QObject>
#include <QString>
#include <QTableView>
#include <QToolTip>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"

namespace QtRocket::Gui
{

namespace
{

/// The table's horizontal header: its tool tips are the table's (Java: the JTableHeader that
/// createDefaultTableHeader() makes, whose getToolTipText() asks the provider).
class ToolTipHeader final : public QHeaderView
{
public:
    /// The tool tip at a position of the header's viewport.
    using ToolTipAt = std::function<QString(int x)>;

    /// A horizontal header whose tool tips @p toolTipAt gives.
    ToolTipHeader(ToolTipAt toolTipAt, QWidget* parent)
      : QHeaderView(Qt::Horizontal, parent), m_toolTipAt(std::move(toolTipAt))
    {
    }

protected:
    bool viewportEvent(QEvent* event) override
    {
        const auto* const help = dynamic_cast<const QHelpEvent*>(event);
        if (event->type() != QEvent::ToolTip || help == nullptr)
        {
            return QHeaderView::viewportEvent(event);
        }
        QString text;
        Guard::run([this, help, &text] { text = m_toolTipAt(help->pos().x()); },
                   QStringLiteral("HeaderToolTipTable"));
        if (text.isEmpty())
        {
            QToolTip::hideText();
            event->ignore();
            return true;
        }
        QToolTip::showText(help->globalPos(), text, this);
        return true;
    }

private:
    ToolTipAt m_toolTipAt;
};

}  // namespace

HeaderToolTipTable::HeaderToolTipTable(QAbstractItemModel* model, ToolTipProvider provider,
                                       QWidget* parent)
  : QTableView(parent), m_provider(std::move(provider))
{
    // Java's header keeps the look of JTable's default one: Qt's header with QTableView's
    // settings (clickable sections, highlighted ones), whose columns the user drags into another
    // order (a JTableHeader's reorderingAllowed, true unless turned off, which neither Monte Carlo
    // table does) and resizes (resizingAllowed: Qt's interactive sections).
    auto* const header = makeChild<ToolTipHeader>(
        this, ToolTipHeader::ToolTipAt([this](int x) { return headerToolTipAt(x); }));
    header->setSectionsClickable(true);
    header->setHighlightSections(true);
    header->setSectionsMovable(true);
    setHorizontalHeader(header);
    if (model != nullptr)
    {
        setModel(model);
    }
}

HeaderToolTipTable::~HeaderToolTipTable() = default;

QString HeaderToolTipTable::headerToolTipAt(int x) const
{
    // Java: columnModel.getColumnIndexAtX(x), then that column's getModelIndex().
    const int modelColumn = horizontalHeader()->logicalIndexAt(x);
    if (modelColumn < 0 || !m_provider)
    {
        return {};
    }
    return m_provider(modelColumn);
}

}  // namespace QtRocket::Gui
