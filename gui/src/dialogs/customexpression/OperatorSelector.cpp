#include "QtRocket/gui/dialogs/customexpression/OperatorSelector.h"

#include <array>
#include <optional>

#include <QObject>
#include <QPushButton>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/dialogs/customexpression/ExpressionSelectorDialog.h"
#include "QtRocket/gui/dialogs/customexpression/OperatorTableModel.h"
#include "QtRocket/gui/util/MakeChild.h"

namespace QtRocket::Gui
{

OperatorSelector::OperatorSelector(QWidget* parent)
  : ExpressionSelectorDialog(parent), m_tableModel(makeChild<OperatorTableModel>(this))
{
    setObjectName(QStringLiteral("operatorSelector"));
    //: CustomOperatorSelector.title
    setWindowTitle(tr("Operator Selector"));
    //: ExpressionBuilderDialog.InsertOperator
    insertButton().setText(tr("Insert Operator"));

    m_tableModel->setObjectName(QStringLiteral("tableModel"));
    static constexpr std::array<double, 1> kShares{kOperatorShare};
    setTableModel(*m_tableModel, OperatorTableModel::kOperatorColumn, kShares);
}

OperatorSelector::~OperatorSelector() = default;

std::optional<QString> OperatorSelector::choose(QWidget* parent)
{
    return chooseWith<OperatorSelector>(parent);
}

}  // namespace QtRocket::Gui
