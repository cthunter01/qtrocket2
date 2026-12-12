#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/CsvExportPanel.h"
#include "QtRocket/gui/widgets/CsvOptionPanel.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{
class CADataBranch;
class CADataType;
class Preferences;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class CAComponentChoice;
class ComponentAnalysisPlotExportPanel;

/// The Export tab of the component analysis' Plot / Export tab (OpenRocket's CAExportPanel, swing
/// gui/dialogs/componentanalysis/): the variables of a CSV file of the component analysis' sweep
/// (a CsvExportPanel of the data types the Plot / Export tab offers, each a row with its name as
/// OpenRocket shows it, HTML included (a label draws it as rich text, as Java's JLabel does), a
/// unit, and in the extra column "Components" the components chosen for it: CAComponentChoice,
/// the names above "Select components"), with the CSV options (CsvOptionPanel of the class
/// "CAExportPanel" with "Include component analysis description" and "Include field
/// descriptions", on new rows) on the right.
///
/// What it starts from: each row's tick, unit and components those kept from the last dialog of
/// the design (Settings), else the tick stored in the preferences (the node
/// "exportsComponentAnalysis": CsvOptionPreferences), the group's default unit and the rocket; the
/// CSV options those of the preferences.
///
/// The export (doExport(), the Plot / Export tab's OK button "Export"): the Plot / Export tab's
/// sweep (ComponentAnalysisPlotExportPanel::runParameterSweep(), at the General tab's conditions
/// now: OpenRocket bug 128; an Error ends it), every row's components retained (bug 132: a
/// component removed or made inactive since it was chosen is dropped, a row left with none gets
/// the rocket), the question "No components selected" for the ticked rows left without
/// components, the file (UserPrompts::askSaveFile() of SimulationExportPanel::exportRequest(): a
/// SaveFileChooser over the CSV filter in the default directory), its extension forced to "csv"
/// and the overwrite question; then the CSV options and every row's tick are stored, the default
/// directory too, and the ticked rows with components are written (CsvExport's component analysis
/// overload, with the parameters of the General tab, synchronously under the wait cursor).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 127, fixed: Java's check of the rows without components is inverted
///   (CAExportPanel.java:205: `if (!selectedComponents.isEmpty())`), so that every export with a
///   ticked row asked "No components selected" and listed every ticked row. Here only the ticked
///   rows left without components are listed, and nothing is asked without one (which the
///   retained components make the rule: every row has at least the rocket).
/// - OpenRocket bug 53 (as the simulation data's export): a file that cannot be written shows
///   "Error writing file" with the reason; Java's SaveCSVWorker shows its bug report dialog.
/// - The file is written at once, under the wait cursor (Java: a SwingWorker with a progress
///   dialog, SaveCSVWorker.exportCAData()).
class CAExportPanel final : public CsvExportPanel
{
    Q_OBJECT

public:
    /// What the tab keeps for the next dialog of the same design (Java's CAExportPanel.Settings):
    /// each row's tick, unit and components, by type.
    struct Settings
    {
        /// One row's.
        struct Variable
        {
            const CADataType* type{nullptr};
            bool              selected{false};
            const Unit*       unit{nullptr};
            std::vector<Uuid> components;

            [[nodiscard]] bool operator==(const Variable& other) const = default;
        };

        /// The rows', in the rows' order.
        std::vector<Variable> variables;

        /// The row of @p type, or null.
        [[nodiscard]] const Variable* find(const CADataType& type) const noexcept;

        [[nodiscard]] bool operator==(const Settings& other) const = default;
    };

    /// The tab of the Plot / Export tab @p owner (its sweep, parameters, domain parameter,
    /// component choices and services), of the data types @p types, started from
    /// @p initialSettings (nullopt: the preferences and the defaults), a child of @p parent (not
    /// null).
    /// @throws BugError when @p parent is null or @p types is empty
    CAExportPanel(ComponentAnalysisPlotExportPanel& owner, std::vector<const CADataType*> types,
                  const std::optional<Settings>& initialSettings, QWidget* parent);
    ~CAExportPanel() override;
    CAExportPanel(const CAExportPanel&)            = delete;
    CAExportPanel& operator=(const CAExportPanel&) = delete;
    CAExportPanel(CAExportPanel&&)                 = delete;
    CAExportPanel& operator=(CAExportPanel&&)      = delete;

    /// The two comment options of the CSV options (OPTION_COMPONENT_ANALYSIS_COMMENTS,
    /// OPTION_FIELD_DESCRIPTIONS), with their tooltips.
    [[nodiscard]] static std::vector<CsvOptionPanel::CommentOption> commentOptions();

    /// The data type of each row, in the rows' order.
    [[nodiscard]] const std::vector<const CADataType*>& types() const noexcept { return m_types; }
    /// The components chosen for the row @p row.
    /// @throws BugError when there is no such row
    [[nodiscard]] CAComponentChoice& componentChoice(std::size_t row) const;

    /// The export (see the class comment): true when the file was written; false when the sweep
    /// failed (after its message), a question was cancelled or answered No (nothing is stored),
    /// the tab went during a question, or the file could not be written (after the message).
    bool doExport();

    /// Every row's components retained for its type now (OpenRocket bug 132; see the class
    /// comment).
    void retainValidComponents();

    /// The settings now (Java: getSettings() without its storing).
    [[nodiscard]] Settings settings() const;

    /// What Java's getSettings() stores when the dialog closes: the CSV options and every row's
    /// tick, in @p preferences.
    void storePreferences(Preferences& preferences) const;

    /// The ticked types of @p types (@p selected, in their order) whose components (@p components,
    /// in their order) are none, in their order (the rows the question lists).
    /// @throws BugError when the three do not have the same size
    [[nodiscard]] static std::vector<const CADataType*> typesWithNoComponents(
        std::span<const CADataType* const> types, const std::vector<bool>& selected,
        std::span<const std::vector<Uuid>> components);

    /// The question about @p types (CAExportPanel.dlg.MissingComponents.*): "No components
    /// selected", "The following data type(s) have no selected components and will be ignored
    /// during exporting:", a line "- <name>" per type (its name without HTML tags), "Do you want
    /// to continue with the export?", a warning.
    [[nodiscard]] static UserPrompts::Question missingComponentsQuestion(
        std::span<const CADataType* const> types);

protected:
    [[nodiscard]] bool     hasExtraColumn() const override;
    [[nodiscard]] QString  extraColumnLabel() const override;
    [[nodiscard]] QWidget* createExtraColumnWidget(std::size_t row, QWidget* parent) override;

private:
    /// Writes the ticked rows with components into @p file with @p options.
    [[nodiscard]] bool writeFile(const std::filesystem::path& file, const CADataBranch& branch,
                                 const CsvOptionValues& options);
    /// The components chosen for each row, in the rows' order.
    [[nodiscard]] std::vector<std::vector<Uuid>> chosenComponents() const;

    ComponentAnalysisPlotExportPanel* m_owner;
    std::vector<const CADataType*>    m_types;
    /// The components each row starts with (retained), until build() made the rows' choices.
    std::vector<std::vector<Uuid>>  m_initialComponents;
    std::vector<CAComponentChoice*> m_choices;
};

}  // namespace QtRocket::Gui
