#include "QtRocket/gui/dialogs/simulation/CsvOptionsDialog.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QDialogButtonBox>
#include <QPushButton>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/dialogs/OptionDialog.h"
#include "QtRocket/gui/settings/CsvOptionPreferences.h"
#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/CsvOptionPanel.h"

namespace QtRocket::Gui
{

CsvOptionsDialog::CsvOptionsDialog(const QString& title, const CsvOptionValues& values,
                                   QWidget* parent)
  // CsvOptionPanel(SimulationTableCSVExport.class): no comment options.
  : CsvOptionsDialog(title, values, std::string(CsvOptionPreferences::kSimulationTableCsvExport),
                     {}, parent)
{
}

CsvOptionsDialog::CsvOptionsDialog(const QString& title, const CsvOptionValues& values,
                                   std::string                                       baseClassName,
                                   const std::vector<CsvOptionPanel::CommentOption>& commentOptions,
                                   QWidget*                                          parent)
  : OptionDialog(MessageType::PLAIN, title, parent),
    m_panel(makeChild<CsvOptionPanel>(messageArea(), std::move(baseClassName), commentOptions,
                                      CsvOptionPanel::Arrangement::ON_NEW_ROWS)),
    m_ok(addOption(QDialogButtonBox::Ok)),
    m_cancel(addOption(QDialogButtonBox::Cancel))
{
    setObjectName(QStringLiteral("csvOptionsDialog"));
    m_panel->setObjectName(QStringLiteral("csvOptions"));
    CsvOptionValues shown = values;
    if (commentOptions.empty())
    {
        // No check box shows the values' comment options: they come back as they were given.
        m_commentOptions = values.commentOptions;
        shown.commentOptions.clear();
    }
    // A BugError when the values do not have one comment option for each check box.
    m_panel->setValues(shown);
    addMessageWidget(m_panel);
    setInitialOption(m_ok);
}

CsvOptionsDialog::~CsvOptionsDialog() = default;

std::optional<CsvOptionValues> CsvOptionsDialog::ask(QWidget* parent, const QString& title,
                                                     const CsvOptionValues& values)
{
    return ask(parent, title, values, std::string(CsvOptionPreferences::kSimulationTableCsvExport),
               {});
}

std::optional<CsvOptionValues> CsvOptionsDialog::ask(
    QWidget* parent, const QString& title, const CsvOptionValues& values,
    const std::string&                                baseClassName,
    const std::vector<CsvOptionPanel::CommentOption>& commentOptions)
{
    ModalDialog<CsvOptionsDialog> dialog(parent, title, values, baseClassName, commentOptions);
    dialog.exec();
    const CsvOptionsDialog* const question = dialog.get();
    if (question == nullptr || !question->isOk())
    {
        return std::nullopt;
    }
    return question->values();
}

CsvOptionValues CsvOptionsDialog::values() const
{
    CsvOptionValues values = m_panel->values();
    if (m_panel->optionCount() == 0)
    {
        values.commentOptions = m_commentOptions;
    }
    return values;
}

bool CsvOptionsDialog::isOk() const noexcept
{
    return chosenOption() == m_ok;
}

}  // namespace QtRocket::Gui
