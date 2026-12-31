#include "QtRocket/gui/dialogs/componentanalysis/CAExportPanel.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtContainerFwd>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/file/CsvExport.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChoice.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChooser.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExportPanel.h"
#include "QtRocket/gui/settings/CsvOptionPreferences.h"
#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/WaitCursor.h"
#include "QtRocket/gui/widgets/CsvExportPanel.h"
#include "QtRocket/gui/widgets/CsvOptionPanel.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

/// The rows of @p types: each type's name as Java's getDisplayName() gives it (toString(): the
/// name with its HTML), its unit group, and its tick (kept, else the preferences').
[[nodiscard]] std::vector<CsvExportPanel::Row> exportRows(
    const std::vector<const CADataType*>&         types,
    const std::optional<CAExportPanel::Settings>& initialSettings, const Preferences& preferences)
{
    QTROCKET_ASSERT(!types.empty());
    std::vector<CsvExportPanel::Row> rows;
    rows.reserve(types.size());
    for (const CADataType* const type : types)
    {
        QTROCKET_ASSERT(type != nullptr);
        // CAExportPanel.create(): the kept tick, else the preferences'.
        const CAExportPanel::Settings::Variable* const kept =
            initialSettings.has_value() ? initialSettings->find(*type) : nullptr;
        rows.push_back(
            {.name       = caDataTypeText(*type),
             .unitGroup  = &type->getUnitGroup(),
             .selected   = kept != nullptr
                               ? kept->selected
                               : CsvOptionPreferences::isComponentAnalysisDataTypeExportSelected(
                                     preferences, *type),
             .nameIsHtml = true});
    }
    return rows;
}

/// The CSV options of the export (Java: new CsvOptionPanel(CAExportPanel.class, true, ...)), a
/// child of @p parent until the panel takes them over.
[[nodiscard]] CsvOptionPanel* exportOptions(QWidget* parent)
{
    QTROCKET_ASSERT(parent != nullptr);
    return makeChild<CsvOptionPanel>(parent, std::string(CsvOptionPreferences::kCAExportPanel),
                                     CAExportPanel::commentOptions(),
                                     CsvOptionPanel::Arrangement::ON_NEW_ROWS);
}

}  // namespace

const CAExportPanel::Settings::Variable* CAExportPanel::Settings::find(
    const CADataType& type) const noexcept
{
    for (const Variable& variable : variables)
    {
        if (variable.type == &type)
        {
            return &variable;
        }
    }
    return nullptr;
}

CAExportPanel::CAExportPanel(ComponentAnalysisPlotExportPanel& owner,
                             std::vector<const CADataType*>    types,
                             const std::optional<Settings>& initialSettings, QWidget* parent)
  : CsvExportPanel(DeferredBuild{},
                   exportRows(types, initialSettings, owner.services().preferences()),
                   exportOptions(parent), OptionsPlacement::RIGHT_COLUMN, {}, parent),
    m_owner(&owner),
    m_types(std::move(types))
{
    setObjectName(QStringLiteral("exportTab"));
    csvOptions().loadPreferences(owner.services().preferences());

    // Initialize selected components map: the kept components (none: the rocket), retained.
    m_initialComponents.reserve(m_types.size());
    for (const CADataType* const type : m_types)
    {
        const Settings::Variable* const kept =
            initialSettings.has_value() ? initialSettings->find(*type) : nullptr;
        m_initialComponents.push_back(owner.chooser().retainValid(
            *type,
            kept != nullptr ? std::span<const Uuid>(kept->components) : std::span<const Uuid>()));
    }
    build();
    m_initialComponents.clear();
    // The check boxes' accessible names (CsvExportPanel's: the row's name) without the HTML.
    for (std::size_t row = 0; row < m_types.size(); ++row)
    {
        exportCheckBox(row)->setAccessibleName(QtStrings::fromUtf8(
            Strings::removeHtmlTags(QtStrings::toUtf8(caDataTypeText(*m_types[row])))));
    }

    // The kept units (setSelectedUnit()).
    if (initialSettings.has_value())
    {
        for (std::size_t row = 0; row < m_types.size(); ++row)
        {
            const Settings::Variable* const kept = initialSettings->find(*m_types[row]);
            if (kept != nullptr && kept->unit != nullptr &&
                m_types[row]->getUnitGroup().contains(*kept->unit))
            {
                setSelectedUnit(row, *kept->unit);
            }
        }
    }
}

CAExportPanel::~CAExportPanel() = default;

std::vector<CsvOptionPanel::CommentOption> CAExportPanel::commentOptions()
{
    //: CAExportPanel.checkbox.Includecadesc
    QString analysisText = tr("Include component analysis description");
    //: CAExportPanel.checkbox.ttip.Includecadesc
    QString analysisTip =
        tr("Include information at the beginning of the file describing the component analysis.");
    //: SimExpPan.checkbox.Includefielddesc
    QString fieldText = tr("Include field descriptions");
    //: SimExpPan.checkbox.ttip.Includefielddesc
    QString fieldTip =
        tr("Include a comment line with the descriptions of the exported variables.");
    return {{.text = std::move(analysisText), .toolTip = std::move(analysisTip)},
            {.text = std::move(fieldText), .toolTip = std::move(fieldTip)}};
}

bool CAExportPanel::hasExtraColumn() const
{
    return true;
}

QString CAExportPanel::extraColumnLabel() const
{
    //: CAExportPanel.Col.Components
    return tr("Components");
}

QWidget* CAExportPanel::createExtraColumnWidget(std::size_t row, QWidget* parent)
{
    QTROCKET_ASSERT(row < m_types.size() && row < m_initialComponents.size());
    auto* choice =
        makeChild<CAComponentChoice>(parent, CAComponentChoice::Kind::EXPORT_VARIABLE,
                                     m_owner->chooser(), *m_types[row], m_initialComponents[row]);
    if (m_choices.size() <= row)
    {
        m_choices.resize(row + 1, nullptr);
    }
    m_choices[row] = choice;
    return choice;
}

CAComponentChoice& CAExportPanel::componentChoice(std::size_t row) const
{
    QTROCKET_ASSERT(row < m_choices.size() && m_choices[row] != nullptr);
    return *m_choices[row];
}

std::vector<std::vector<Uuid>> CAExportPanel::chosenComponents() const
{
    std::vector<std::vector<Uuid>> components;
    components.reserve(m_types.size());
    for (std::size_t row = 0; row < m_types.size(); ++row)
    {
        components.push_back(componentChoice(row).components());
    }
    return components;
}

void CAExportPanel::retainValidComponents()
{
    for (std::size_t row = 0; row < m_types.size(); ++row)
    {
        CAComponentChoice& choice = componentChoice(row);
        choice.setChoice(*m_types[row],
                         m_owner->chooser().retainValid(*m_types[row], choice.components()));
    }
}

std::vector<const CADataType*> CAExportPanel::typesWithNoComponents(
    std::span<const CADataType* const> types, const std::vector<bool>& selected,
    std::span<const std::vector<Uuid>> components)
{
    QTROCKET_ASSERT(types.size() == selected.size() && types.size() == components.size());
    std::vector<const CADataType*> missing;
    for (std::size_t i = 0; i < types.size(); ++i)
    {
        // OpenRocket bug 127: Java's test is `!selectedComponents.isEmpty()`
        // (CAExportPanel.java:205), which lists every ticked type that HAS components.
        if (selected[i] && components[i].empty())
        {
            missing.push_back(types[i]);
        }
    }
    return missing;
}

UserPrompts::Question CAExportPanel::missingComponentsQuestion(
    std::span<const CADataType* const> types)
{
    //: CAExportPanel.dlg.MissingComponents.txt1
    QString message =
        tr("The following data type(s) have no selected components and will be "
           "ignored during exporting:");
    message += QStringLiteral("\n\n");
    for (const CADataType* const type : types)
    {
        message +=
            QStringLiteral("- ") +
            QtStrings::fromUtf8(Strings::removeHtmlTags(QtStrings::toUtf8(caDataTypeText(*type)))) +
            QStringLiteral("\n");
    }
    //: CAExportPanel.dlg.MissingComponents.txt2
    message += QStringLiteral("\n") + tr("Do you want to continue with the export?");
    return {.severity = UserPrompts::Severity::WARNING,
            //: CAExportPanel.dlg.MissingComponents.title
            .title = tr("No components selected"),
            .text  = message};
}

bool CAExportPanel::doExport()
{
    UserPrompts& prompts = m_owner->services().prompts();
    // A question runs an event loop, in which the tab may go with its dialog (with the design
    // window): nothing of the tab is used once it has gone.
    const QPointer<CAExportPanel> alive(this);

    std::optional<CADataBranch> branch = m_owner->runParameterSweep();
    if (!branch.has_value())
    {
        return false;
    }

    // OpenRocket bug 132: the components removed or made inactive since they were chosen go.
    retainValidComponents();

    // Check for data types with no selected components
    const std::vector<std::vector<Uuid>> components = chosenComponents();
    const std::vector<const CADataType*> missing =
        typesWithNoComponents(m_types, selected(), components);
    if (!missing.empty())
    {
        const bool proceed = prompts.askYesNo(this, missingComponentsQuestion(missing));
        if (alive.isNull() || !proceed)
        {
            return false;
        }
    }

    Preferences& preferences = m_owner->services().preferences();
    const std::optional<UserPrompts::SaveFileAnswer> answer =
        prompts.askSaveFile(this, SimulationExportPanel::exportRequest(preferences));
    if (alive.isNull() || !answer.has_value())
    {
        return false;
    }
    const std::filesystem::path file =
        FileNames::forceExtension(answer->file, QStringLiteral("csv"));
    // FileHelper.confirmWrite().
    std::error_code error;
    if (std::filesystem::exists(file, error))
    {
        const bool overwrite = prompts.askOverwrite(this, QtStrings::fromPath(file.filename()));
        if (alive.isNull() || !overwrite)
        {
            return false;
        }
    }

    const CsvOptionValues options = csvOptions().values();
    csvOptions().storePreferences(preferences);

    // Store preferences and export
    preferences.setDefaultDirectory(answer->directory);
    const std::vector<bool> ticks = selected();
    for (std::size_t row = 0; row < m_types.size(); ++row)
    {
        CsvOptionPreferences::setComponentAnalysisExportSelected(preferences, *m_types[row],
                                                                 ticks[row]);
    }
    return writeFile(file, *branch, options);
}

bool CAExportPanel::writeFile(const std::filesystem::path& file, const CADataBranch& branch,
                              const CsvOptionValues& options)
{
    // Iterate through the table to get selected items: the ticked rows with components.
    const std::vector<bool>              ticks      = selected();
    const std::vector<const Unit*>       rowUnits   = units();
    const std::vector<std::vector<Uuid>> components = chosenComponents();
    std::vector<const CADataType*>       fields;
    std::vector<const Unit*>             fieldUnits;
    std::vector<std::vector<Uuid>>       fieldComponents;
    for (std::size_t row = 0; row < m_types.size(); ++row)
    {
        if (ticks[row] && !components[row].empty())
        {
            fields.push_back(m_types[row]);
            fieldUnits.push_back(rowUnits[row]);
            fieldComponents.push_back(components[row]);
        }
    }

    const GuiServices& services = m_owner->services();
    Result<void>       written;
    {
        const WaitCursor wait;
        written =
            CsvExport::exportCsv(file, m_owner->parameters(), branch, m_owner->selectedParameter(),
                                 fields, fieldComponents, fieldUnits, services.preferences(),
                                 CsvOptionPreferences::toComponentAnalysisOptions(options));
    }
    if (!written.has_value())
    {
        // OpenRocket bug 53, as the simulation data's export: Java's SaveCSVWorker shows its bug
        // report dialog when the file cannot be written.
        services.prompts().showMessage(
            this, {.severity = UserPrompts::Severity::ERROR,
                   //: error.writing.title
                   .title = tr("Error writing file"),
                   //: error.writing.desc
                   .lines = {tr("An error occurred while writing to the file:"),
                             QtStrings::fromUtf8(written.error().message)}});
        return false;
    }
    return true;
}

CAExportPanel::Settings CAExportPanel::settings() const
{
    Settings                       kept;
    const std::vector<bool>        ticks    = selected();
    const std::vector<const Unit*> rowUnits = units();
    for (std::size_t row = 0; row < m_types.size(); ++row)
    {
        kept.variables.push_back({.type       = m_types[row],
                                  .selected   = ticks[row],
                                  .unit       = rowUnits[row],
                                  .components = componentChoice(row).components()});
    }
    return kept;
}

void CAExportPanel::storePreferences(Preferences& preferences) const
{
    // getSettings(): csvOptions.storePreferences(), and every row's tick.
    csvOptions().storePreferences(preferences);
    const std::vector<bool> ticks = selected();
    for (std::size_t row = 0; row < m_types.size(); ++row)
    {
        CsvOptionPreferences::setComponentAnalysisExportSelected(preferences, *m_types[row],
                                                                 ticks[row]);
    }
}

}  // namespace QtRocket::Gui
