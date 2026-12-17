#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include <QObject>
#include <QScrollArea>
#include <QSize>

class QEvent;
class QFrame;
class QLabel;
class QPushButton;
class QWidget;

namespace QtRocket
{
class Simulation;
class SimulationExtension;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class ExternalLauncher;
class StyledLabel;

/// The extensions of a simulation, as the simulation options tab lists them (OpenRocket's
/// SimulationOptionsPanel, swing gui/simulation/: its currentExtensions in a scroll pane, each
/// extension a SimulationExtensionPanel): for every extension of Simulation::
/// getSimulationExtensions(), in order, a panel with a line border in the dim text colour
/// (OR.colors.text.dim) holding the extension's name (SimulationExtension::getName()) and, on the
/// right below it, a "Configure" button (Icons::CONFIGURE) when a configurator configures the
/// extension (SimulationExtensionConfigurators::find(): Air-start, Roll Control, Stop
/// Simulation), a "Help" button (Icons::HELP) when the extension has a description and a "Delete"
/// button (Icons::EDIT_DELETE); without extensions the dim italic line "No simulation extensions
/// defined". The scroll area is 140 pixels high at first and at least 90 (Java's
/// EXTENSION_LIST_HEIGHT and minimum size).
///
/// - Configure (configureExtension()): the configurator's dialog of the extension, modal for the
///   application, over the list's window (SimulationExtensionConfigurator::configure(), whose
///   edits are live); when it is closed and the extension's configuration changed, the list tells
///   the simulation (Simulation::notifyExtensionsChanged()), then lists the extensions again
///   (the name may have changed: "Air-start (250 m, 50 m/s)") and emits extensionsChanged().
/// - Help (showHelp()): a dialog titled with the extension's name, modal for the application,
///   with the extension's description in a DescriptionArea of 10 rows (400 pixels wide) and
///   "Close", the default button, which Escape clicks too (Java: GUIUtil.
///   setDisposableDialogOptions()); a ModalDialog child of the list's window. A link of the
///   description opens through the list's launcher (setExternalLauncher()), if it has one.
/// - Delete (deleteExtension()): removes the extension from the simulation's list (by identity,
///   as Java), tells the simulation, lists the rest and emits extensionsChanged().
/// - Add (addExtension(): the "Add extension" menu's items, SimulationExtensionMenu, Java's
///   ActionListeners of its items): appends a new extension to the simulation's list, tells the
///   simulation, lists the extensions, then, when a configurator configures it, opens its dialog
///   as Configure does, and emits extensionsChanged().
/// Telling the simulation (Simulation::notifyExtensionsChanged(), which emits its changed()) makes
/// the change an edit of the settings dialog, which its Cancel discards through the undo, the
/// document modified, and the simulation's data OUTDATED. OpenRocket bug 136: Java tells nobody,
/// so there adding, configuring or deleting an extension is no change of the simulation. A row
/// listed before an undo or a redo holds an extension the simulation no longer has
/// (Simulation::loadFrom() clones them, OpenRocket bug 137): its Delete removes nothing and its
/// Configure opens nothing, and neither tells the simulation anything, but both list the
/// simulation's extensions again and emit extensionsChanged().
///
/// An extension QtRocket cannot run (the scripting and Java code extensions) is listed as Java
/// lists it, with its name, Help and Delete, but without Configure (see below).
///
/// The simulation is held by its std::shared_ptr: the list may outlive the simulation's place in
/// its document (the settings dialog closes before it undoes).
///
/// Deviations from OpenRocket:
/// - The names and descriptions are the core's English texts (SimulationExtension::getName(),
///   getDescription()), untranslated: an extension's name holds its configuration ("Air-start
///   (100 m, 50 m/s)"), which no translation key covers (Java formats translated texts).
/// - No Configure button for the scripting and Java code extensions, which QtRocket keeps and
///   saves but never runs (SimulationExtensionConfigurators has no configurator of them: the
///   user's decision U-M7-1, O-M7-9); Java's ScriptingConfigurator and JavaCodeConfigurator edit
///   their script and class name.
/// - A configuration that changed is a change of the simulation, and so are an addition and a
///   deletion (OpenRocket bug 136, above).
/// - Configure on a row an undo or a redo replaced opens nothing (above); Java's would configure
///   an extension the simulation no longer has.
class SimulationExtensionList final : public QScrollArea
{
    Q_OBJECT

public:
    /// Java's EXTENSION_LIST_HEIGHT: the height the list asks for.
    static constexpr int kPreferredHeight = 140;
    /// The list's minimum height (Java: setMinimumSize(0, 90)).
    static constexpr int kMinimumHeight = 90;
    /// The rows of the help dialog's description (Java: DescriptionArea(text, 10, 0)).
    static constexpr int kHelpRows = 10;
    /// The width of the help dialog's description (Java: "width 400lp").
    static constexpr int kHelpWidth = 400;

    /// The list of @p simulation's extensions.
    /// @throws BugError when @p simulation is null
    SimulationExtensionList(std::shared_ptr<Simulation> simulation, QWidget* parent);
    ~SimulationExtensionList() override;
    SimulationExtensionList(const SimulationExtensionList&)            = delete;
    SimulationExtensionList& operator=(const SimulationExtensionList&) = delete;
    SimulationExtensionList(SimulationExtensionList&&)                 = delete;
    SimulationExtensionList& operator=(SimulationExtensionList&&)      = delete;

    /// The simulation whose extensions are listed.
    [[nodiscard]] const std::shared_ptr<Simulation>& simulation() const noexcept
    {
        return m_simulation;
    }

    /// The number of extensions listed (the panels).
    [[nodiscard]] std::size_t extensionCount() const noexcept { return m_rows.size(); }
    /// The panel of the extension at @p index (objectName extensionPanel).
    /// @throws BugError for an index out of range (for all of these)
    [[nodiscard]] QFrame& extensionPanel(std::size_t index) const;
    /// Its name (objectName extensionName).
    [[nodiscard]] QLabel& nameLabel(std::size_t index) const;
    /// Its "Configure" button (objectName configureButton), null for an extension that no
    /// configurator configures.
    [[nodiscard]] QPushButton* configureButton(std::size_t index) const;
    /// Its "Help" button (objectName helpButton), null for an extension without a description.
    [[nodiscard]] QPushButton* helpButton(std::size_t index) const;
    /// Its "Delete" button (objectName deleteButton).
    [[nodiscard]] QPushButton& deleteButton(std::size_t index) const;
    /// "No simulation extensions defined" (objectName noExtensionsLabel), null while there are
    /// extensions.
    [[nodiscard]] StyledLabel* noExtensionsLabel() const noexcept { return m_noExtensions; }

    /// Lists the simulation's extensions again (Java: updateCurrentExtensions()).
    void refresh();

    /// The launcher of the links of the help dialog's description (GuiServices::
    /// externalLauncher(), borrowed: it must outlive the list), or null (the default) for links
    /// that open nothing.
    void setExternalLauncher(ExternalLauncher* launcher) noexcept { m_launcher = launcher; }

    /// The help dialog of the extension at @p index (see the class comment); returns when it is
    /// closed. Nothing for an extension without a description.
    void showHelp(std::size_t index);

    /// Deletes the extension at @p index (see the class comment).
    void deleteExtension(std::size_t index);

    /// Configures the extension at @p index in its configurator's dialog (see the class comment);
    /// returns when the dialog is closed. Nothing but a new list for an extension that no
    /// configurator configures.
    void configureExtension(std::size_t index);

    /// Adds @p extension, a new one, to the simulation's extensions, then configures it (see the
    /// class comment); returns when its configurator's dialog, if it has one, is closed.
    /// @throws BugError when @p extension is null
    void addExtension(const std::shared_ptr<SimulationExtension>& extension);

    /// The list's preferred size: its content's width, kPreferredHeight high.
    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    /// The list changed: an extension was added, configured or deleted (QtRocket's; Java tells
    /// nobody, and updates its "Copy extension" menu itself). Emitted after the simulation's
    /// changed() and the new list.
    void extensionsChanged();

protected:
    void changeEvent(QEvent* event) override;

private:
    /// The widgets of an extension's panel, with the extension it shows.
    struct Row
    {
        std::shared_ptr<SimulationExtension> extension;
        QFrame*                              panel     = nullptr;
        QLabel*                              name      = nullptr;
        QPushButton*                         configure = nullptr;
        QPushButton*                         help      = nullptr;
        QPushButton*                         remove    = nullptr;
    };

    void addRow(const std::shared_ptr<SimulationExtension>& extension);
    /// The help dialog of @p extension (showHelp()).
    void showHelpOf(const SimulationExtension& extension);
    /// Deletes @p extension, found by identity (deleteExtension()).
    void deleteExtensionObject(const SimulationExtension& extension);
    /// Configures @p extension, found by identity (configureExtension()), then lists the
    /// extensions again and emits extensionsChanged().
    void configureExtensionObject(const std::shared_ptr<SimulationExtension>& extension);
    /// Opens the dialog of @p extension's configurator, if it has one, and tells the simulation
    /// when its configuration changed; whether the list is still there afterwards.
    [[nodiscard]] bool configureListed(const std::shared_ptr<SimulationExtension>& extension);
    /// The panels' border and the empty line in the dim text colour of the palette.
    void                     updateColors();
    [[nodiscard]] const Row& rowAt(std::size_t index) const;

    std::shared_ptr<Simulation> m_simulation;
    QWidget*                    m_content{nullptr};
    std::vector<Row>            m_rows;
    StyledLabel*                m_noExtensions{nullptr};
    ExternalLauncher*           m_launcher{nullptr};
};

}  // namespace QtRocket::Gui
