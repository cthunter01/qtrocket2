#pragma once

#include <optional>
#include <string>
#include <vector>

#include <QObject>
#include <QString>

#include "QtRocket/gui/dialogs/OptionDialog.h"
#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/widgets/CsvOptionPanel.h"

class QPushButton;
class QWidget;

namespace QtRocket::Gui
{

/// The CSV options of a file being saved, asked once the file is chosen: OpenRocket's
/// CsvOptionPanel as the accessory of a save file chooser (WidgetUserPrompts::askSaveFile() with
/// UserPrompts::SaveFileRequest::csvOptions; the user's decision U-M4-6): the simulation table's
/// CsvOptionPanel(SimulationTableCSVExport.class) of SimulationPanel.
/// setUpSimExportCSVFileChooser(), and from Milestone 7 the rocket optimizer's Save path,
/// CsvOptionPanel(GeneralOptimizationDialog.class, "Include header line", its tool tip) of
/// GeneralOptimizationDialog.savePath(). A question titled as the file question it follows (the
/// chooser that holds Java's panel: "Save as CSV file"; Save path's, which has no title of its
/// own, Qt's "Save As"), without an icon, whose message is the panel ("csvOptions"): "Format
/// settings" (the field separator, the decimal places, the exponential notation) and
/// "Comments", which shows a check box for each comment option the
/// question is given (CsvOptionPanel's includeComments, "options"), then the comment character:
/// the table export has none (Java's table export stores the comment character and never uses
/// it); then OK, the initial option, and Cancel. OK answers the values shown; Cancel and closing
/// the dialog (Esc, the close button) cancel the save.
///
/// The panel starts with the values asked (the caller's, from the preferences:
/// CsvOptionPreferences::load()); it neither reads nor stores the preferences itself (the caller
/// stores what is answered, as Java's exportSimulationsToCSV() and savePath() call
/// storePreferences()). Its base class name is the one given (CsvOptionPreferences::
/// kSimulationTableCsvExport by default, kGeneralOptimizationDialog for Save path). With comment
/// options, the values hold one tick for each, which their check boxes show and the answer reads
/// back; without, the values' comment options, which no check box shows, come back as they were
/// given.
///
/// Deviation: the options are not beside the files of the file dialog (a JFileChooser accessory,
/// which a platform's file dialog cannot hold) but this question after it, as the storage options
/// of a design's Save As (StorageOptionsDialog).
class CsvOptionsDialog final : public OptionDialog
{
    Q_OBJECT

public:
    /// The question titled @p title (the file question's) with the table export's panel
    /// (CsvOptionPreferences::kSimulationTableCsvExport, no comment options) showing @p values,
    /// not shown yet.
    CsvOptionsDialog(const QString& title, const CsvOptionValues& values,
                     QWidget* parent = nullptr);
    /// The question titled @p title with the panel of the class @p baseClassName and the comment
    /// options @p commentOptions showing @p values, not shown yet.
    /// @throws BugError when @p commentOptions is not empty and @p values does not have one
    ///         comment option for each
    CsvOptionsDialog(const QString& title, const CsvOptionValues& values, std::string baseClassName,
                     const std::vector<CsvOptionPanel::CommentOption>& commentOptions,
                     QWidget*                                          parent = nullptr);
    ~CsvOptionsDialog() override;
    CsvOptionsDialog(const CsvOptionsDialog&)            = delete;
    CsvOptionsDialog& operator=(const CsvOptionsDialog&) = delete;
    CsvOptionsDialog(CsvOptionsDialog&&)                 = delete;
    CsvOptionsDialog& operator=(CsvOptionsDialog&&)      = delete;

    /// Asks the question, modal, parented to @p parent (or none): the values chosen, or nullopt
    /// when it was cancelled, closed, or destroyed with its parent.
    [[nodiscard]] static std::optional<CsvOptionValues> ask(QWidget* parent, const QString& title,
                                                            const CsvOptionValues& values);
    /// ask() with the panel of the class @p baseClassName and the comment options
    /// @p commentOptions (see the second constructor).
    [[nodiscard]] static std::optional<CsvOptionValues> ask(
        QWidget* parent, const QString& title, const CsvOptionValues& values,
        const std::string&                                baseClassName,
        const std::vector<CsvOptionPanel::CommentOption>& commentOptions);

    /// The values the panel shows, its comment options' ticks included; without comment options,
    /// with the comment options of the values given to the constructor.
    [[nodiscard]] CsvOptionValues values() const;
    /// Whether OK closed the question.
    [[nodiscard]] bool isOk() const noexcept;

    /// The panel ("csvOptions").
    [[nodiscard]] CsvOptionPanel& optionPanel() const noexcept { return *m_panel; }
    [[nodiscard]] QPushButton*    okButton() const noexcept { return m_ok; }
    [[nodiscard]] QPushButton*    cancelButton() const noexcept { return m_cancel; }

private:
    /// The comment options of the values given when the panel shows none.
    std::vector<bool> m_commentOptions;
    CsvOptionPanel*   m_panel;
    QPushButton*      m_ok;
    QPushButton*      m_cancel;
};

}  // namespace QtRocket::Gui
