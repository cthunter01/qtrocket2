#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QCoreApplication>
#include <QEvent>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QString>
#include <QTableView>
#include <QVariant>
#include <Qt>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionSelectorDialog.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/util/BugError.h"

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

std::unique_ptr<OpenRocketDocument> designWithExpressions(
    std::span<const CustomExpression> expressions)
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    for (const CustomExpression& expression : expressions)
    {
        document->addCustomExpression(expression);
    }
    return document;
}

CustomExpressionsWindow::CustomExpressionsWindow(std::unique_ptr<OpenRocketDocument> document)
  : m_document(std::move(document)),
    m_window(std::make_unique<MainWindow>(*m_document, m_services.services()))
{
    static_cast<void>(openDialog(m_services.services()));
    m_eventCount = m_document->documentChanged().connect(
        [this](const DocumentChangeEvent& /*event*/) { ++m_events; });
}

CustomExpressionsWindow::~CustomExpressionsWindow()
{
    m_window.reset();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

CustomExpressionPanel& CustomExpressionsWindow::panel() const
{
    const CustomExpressionDialog* const shown = dialog();
    if (shown == nullptr)
    {
        bug("The custom expressions dialog is gone");
    }
    return shown->panel();
}

CustomExpressionDialog& CustomExpressionsWindow::openDialog(const GuiServices& services)
{
    QTROCKET_ASSERT(m_window != nullptr);
    m_made   = makeChild<CustomExpressionDialog>(m_window.get(), *m_document, services);
    m_dialog = m_made;
    return *m_made;
}

void CustomExpressionsWindow::closeWindow()
{
    m_window.reset();
    m_made = nullptr;
}

}  // namespace QtRocket::Gui::Test
