#pragma once

#include <functional>

#include <QObject>
#include <QString>
#include <QTableView>

class QAbstractItemModel;
class QWidget;

namespace QtRocket::Gui
{

/// A table whose column headers show tool tips that a provider gives by model column
/// (OpenRocket's HeaderToolTipTable, swing gui/widgets/: the Monte Carlo results' run table and the
/// metrics table): a QTableView whose horizontal header, at a tool tip event, finds the section
/// under the pointer, takes its model column (the logical index: a moved column keeps its tool
/// tip, Java's getModelIndex()) and shows the provider's text for it; nothing where there is no
/// section, the provider gives an empty text (Java: null) or there is no provider. The model's own
/// header tool tips (Qt::ToolTipRole) are not shown: the provider's take their place, as Java's
/// JTableHeader shows only what getToolTipText() returns. As a JTable's default header, the
/// user drags the columns into another order (a JTableHeader's reorderingAllowed, which neither
/// Monte Carlo table turns off) and resizes them.
class HeaderToolTipTable : public QTableView
{
    Q_OBJECT

public:
    /// The tool tip of a model column; empty for none.
    using ToolTipProvider = std::function<QString(int modelColumn)>;

    /// A table of @p model (which may be null, then set with setModel(); it must outlive the
    /// table) whose header's tool tips @p provider gives (an empty provider gives none).
    HeaderToolTipTable(QAbstractItemModel* model, ToolTipProvider provider,
                       QWidget* parent = nullptr);
    ~HeaderToolTipTable() override;
    HeaderToolTipTable(const HeaderToolTipTable&)            = delete;
    HeaderToolTipTable& operator=(const HeaderToolTipTable&) = delete;
    HeaderToolTipTable(HeaderToolTipTable&&)                 = delete;
    HeaderToolTipTable& operator=(HeaderToolTipTable&&)      = delete;

    /// The tool tip the header shows at @p x, a position in its viewport (Java: the header's
    /// getToolTipText() of a mouse event at x): the provider's text for the model column of the
    /// section there; empty where there is no section or no provider.
    [[nodiscard]] QString headerToolTipAt(int x) const;

private:
    ToolTipProvider m_provider;
};

}  // namespace QtRocket::Gui
