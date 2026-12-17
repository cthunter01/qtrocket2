#include "QtRocket/gui/dialogs/customexpression/VariableSelector.h"

#include <array>
#include <optional>

#include <QObject>
#include <QPushButton>
#include <QString>
#include <QWidget>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionSelectorDialog.h"
#include "QtRocket/gui/dialogs/customexpression/VariableTableModel.h"
#include "QtRocket/gui/util/MakeChild.h"

namespace QtRocket::Gui
{

VariableSelector::VariableSelector(const OpenRocketDocument& document, QWidget* parent)
  : ExpressionSelectorDialog(parent), m_tableModel(makeChild<VariableTableModel>(this, document))
{
    setObjectName(QStringLiteral("variableSelector"));
    //: CustomVariableSelector.title
    setWindowTitle(tr("Variable Selector"));
    //: ExpressionBuilderDialog.InsertVariable
    insertButton().setText(tr("Insert Variable"));

    m_tableModel->setObjectName(QStringLiteral("tableModel"));
    static constexpr std::array<double, 2> kShares{kNameShare, kSymbolShare};
    setTableModel(*m_tableModel, VariableTableModel::kSymbolColumn, kShares);
}

VariableSelector::~VariableSelector() = default;

std::optional<QString> VariableSelector::choose(QWidget* parent, const OpenRocketDocument& document)
{
    return chooseWith<VariableSelector>(parent, document);
}

}  // namespace QtRocket::Gui
