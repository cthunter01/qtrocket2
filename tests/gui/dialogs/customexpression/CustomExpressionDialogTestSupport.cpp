#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QAbstractItemModel>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QString>
#include <QTableView>
#include <QVariant>
#include <Qt>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionSelectorDialog.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"

namespace QtRocket::Gui::Test
{

std::unique_ptr<OpenRocketDocument> builderProbeDocument()
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    document->addCustomExpression(
        CustomExpression("Builder probe energy", "qtrProbeEk", "J", ".5*m*Vt^2"));
    document->addCustomExpression(
        CustomExpression("Builder probe odd", "qtrProbeOdd", "furlongs", "h"));
    return document;
}

std::vector<std::string> selectorColumnTexts(const QAbstractItemModel& model, int column)
{
    std::vector<std::string> texts;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        texts.push_back(
            QtStrings::toUtf8(model.index(row, column).data(Qt::DisplayRole).toString()));
    }
    return texts;
}

std::vector<std::string> selectorTexts(std::span<const std::string_view> texts)
{
    return {texts.begin(), texts.end()};
}

bool selectSelectorRow(const ExpressionSelectorDialog& selector, const QString& text)
{
    const QTableView&         table = selector.table();
    const QAbstractItemModel& model = *table.model();
    for (int row = 0; row < model.rowCount(); ++row)
    {
        const QModelIndex index = model.index(row, selector.insertedColumn());
        if (index.data(Qt::DisplayRole).toString() == text)
        {
            table.selectionModel()->select(
                index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            table.selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
            return true;
        }
    }
    return false;
}

}  // namespace QtRocket::Gui::Test
