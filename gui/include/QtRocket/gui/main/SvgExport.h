#pragma once

#include <filesystem>
#include <vector>

#include <QCoreApplication>
#include <QString>

#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{
class Preferences;
class Rocket;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class MainWindow;

/// The SVG parts export of a design window as a user reaches it (OpenRocket's
/// BasicFrame.exportSvgProfilesAction(components), swing gui/main/BasicFrame.java:2022-2141): the
/// options dialog, the file question and the sheet, which the core draws and writes
/// (file/svg/SvgRocketPartsExporter). Its three entries are File > Export as > SVG (.svg)
/// (BasicFrame.java:603-608 and 2146-2148: exportSvgProfilesAction(), Java's components == null)
/// and "Export as SVG (.svg)" of the component tree's popup and of the configuration dialog's
/// kebab menu (RocketActions' ExportSVGAction, BasicFrame.exportSVGAction() at 2153-2159: the
/// selected components); main/SvgExportRequests connects them for the application's windows.
///
/// exportParts() goes, every question over the window:
/// a. The options and the components (UserPrompts::askSvgExportOptions(): SvgOptionsDialog over
///    the components the export offers, SvgRocketPartsExporter::collectExportableComponents(),
///    with the caller's selection selected at first and the eight SVG preferences in its fields,
///    storedOptions()). Cancel ends it.
/// b. The eight SVG preferences are stored from the answer (storeOptions()), here and nowhere
///    else (the first bug fixed, below).
/// c. When the components chosen draw no part (SvgRocketPartsExporter::collectParts() of them is
///    empty: only an empty stage chosen), nothingToExportMessage() is shown and it ends, without
///    a file question (the second bug fixed, below).
/// d. The file (UserPrompts::askSaveFile(): a plain JFileChooser, so no title of its own and no
///    refusal of illegal names; "SVG files (*.svg)" chosen, then All Files; in the preferences'
///    default directory; proposedFileName() followed by "-profile.svg" proposed, the third bug
///    fixed, below). Cancel ends it.
/// e. The extension "svg" is forced (FileNames::forceExtension()); a file that exists is replaced
///    only when the user says so (UserPrompts::askOverwrite(), FileHelper.confirmWrite()); then
///    the file dialog's directory becomes the default directory (after the confirmation, before
///    the sheet is written: BasicFrame.java:2092-2097).
/// f. The sheet of the components chosen, with the options chosen, is written
///    (SvgRocketPartsExporter::exportTo()). No part to draw (ErrorCode::NOT_FOUND: only when the
///    design changed since step c) shows nothingToExportMessage(), any other failure
///    exportFailedMessage() with the error's message.
/// The questions run the event loop, in which the window may close (or go) and the design
/// change: nothing more is asked, stored or written once the window was closed
/// (MainWindow::isClosed()) or went, as DecalExport::exportDecals(); the components are ids
/// throughout, and the window's rocket is read again after each question.
///
/// The name proposed (proposedFileName(), BasicFrame.java:2057-2086) is that of the entry's own
/// components, Java's parameter, never of the components chosen in the dialog (which Java reads
/// only to export, BasicFrame.java:2111): from the popup or the kebab menu with one component its
/// name, with several "components"; from the File menu the rocket's name.
///
/// The three OpenRocket bugs fixed here, in the order of the steps:
/// OpenRocket bug (to be numbered): The SVG options are stored in two halves. Java's dialog
/// stores the part spacing and the crosshair size itself when OK is pressed
/// (SVGOptionPanel.storePreferences(), SVGOptionPanel.java:271-277), and BasicFrame stores the
/// other six only after the file question and the overwrite question (BasicFrame.java:2100-2106),
/// so that a cancelled file question keeps two of the options chosen and loses six. QtRocket
/// stores all eight once the options dialog is accepted (step b); a cancelled dialog stores none.
/// OpenRocket bug (to be numbered): An SVG export of nothing is refused only after the file was
/// chosen and its overwrite confirmed. Java learns that the components chosen draw no part from
/// the exporter's IllegalStateException (BasicFrame.java:2108-2130), after the user chose a file
/// and agreed to replace it. QtRocket looks before it asks for the file (step c).
/// OpenRocket bug (to be numbered): The proposed SVG file name is the component's or rocket's
/// name as it is. Java proposes new File(directory, name + "-profile.svg") whatever the name
/// holds (BasicFrame.java:2057-2086): a name with a path separator ("Fins 1/4") proposes a file
/// of a directory that does not exist, which the chooser answers by going up to one that does
/// and proposing the rest of the name. QtRocket proposes a name only when a save chooser would
/// (SaveFileNames::isProposable(): none of / \ : * ? " < > | in it), and otherwise the fallback
/// Java has for a blank name: the component's kind ("Trapezoidal Fin Set") or "rocket".
///
/// Deviations from OpenRocket:
/// - The dialogs are Qt's (UserPrompts): the file dialog, given no title of its own, shows Qt's
///   for a save, where Swing's JFileChooser shows its own ("Save").
/// - Java's branch for an empty selection of the dialog, the export of the whole document
///   (BasicFrame.java:2114-2116, SVGRocketPartsExporter.export(document, ...)), is not ported:
///   the dialog's OK refuses an empty selection, so nothing reaches it. Nor are the fin guides
///   branch (BasicFrame.java:2079-2086 and 2120-2125: a second tab the dialog does not have,
///   "-finguides.svg" and SVGOptionPanel.finGuides.notImplemented) and the two classes nothing
///   in OpenRocket uses, swing gui/export/ComponentSvgExportService.java and
///   SvgExportHelper.java.
/// - A failure's message is QtRocket's (the Error of SvgBuilder::writeToFile(): the file and the
///   system's reason), in OpenRocket's sentence; Java shows the exception's message there.
/// - BasicFrame.restoreFocus() (the window brought to the front once the action ends, for macOS)
///   is not ported: Qt gives the focus back when a modal dialog closes.
/// - The component's kind is its translated name (EnumText: Java's getComponentName()); the
///   literals "components" and "rocket" are Java's, English in every language.
class SvgExport final
{
    Q_DECLARE_TR_FUNCTIONS(SvgExport)

public:
    SvgExport() = delete;

    /// Whose name the file dialog proposes (Java's parameter components of
    /// exportSvgProfilesAction(), BasicFrame.java:2057-2075).
    enum class NameSource
    {
        /// The rocket's: File > Export as > SVG (Java's components == null).
        ROCKET,
        /// The entry's components': the popup's and the kebab menu's Export as SVG.
        COMPONENTS,
    };

    /// What follows the proposed name, "-profile.svg": Java's fileSuffix of the Components tab
    /// (BasicFrame.java:2077).
    [[nodiscard]] static QString fileSuffix();

    /// The name the file dialog proposes before fileSuffix() (BasicFrame.java:2057-2075), for the
    /// entry's components @p componentIds of @p rocket (those that are no longer in it are left
    /// out) in a chooser in @p directory:
    /// - COMPONENTS with one component: its name (getName()), or its kind (getComponentName(),
    ///   translated) when the name is blank (Java's String.isBlank(): Strings::javaIsBlank());
    /// - COMPONENTS with several: "components";
    /// - ROCKET, or COMPONENTS with none left: @p rocket's name, or "rocket" when it is blank.
    /// A name whose file a save chooser in @p directory would not propose
    /// (SaveFileNames::isProposable() of @p directory / <name>-profile.svg, and the name itself
    /// asked for SaveFileNames::illegalCharacter(): a separator at its start would be lost in the
    /// path) gives way to the fallback of its case as a blank one does (the third bug fixed of
    /// the class comment).
    [[nodiscard]] static QString proposedFileName(const Rocket&                rocket,
                                                  const std::vector<Uuid>&     componentIds,
                                                  NameSource                   source,
                                                  const std::filesystem::path& directory);

    /// BasicFrame.exportSvgProfilesAction() for @p window's design (see the class comment): its
    /// questions through @p services' prompts with @p window as their parent, the SVG options and
    /// the default directory of @p services' preferences. @p selection is the entry's components,
    /// by id: selected when the options dialog opens (those it does not offer are left out), and
    /// with @p source what names the file proposed. Nothing is asked over a window that was
    /// closed (MainWindow::isClosed()).
    static void exportParts(MainWindow& window, const GuiServices& services,
                            const std::vector<Uuid>& selection, NameSource source);

    /// The eight SVG preferences of @p preferences as the options the dialog starts with
    /// (Preferences::getSvgStrokeColor() to getSvgPartSpacing(), as they are: the dialog's fields
    /// bring them into their ranges, as Java's).
    [[nodiscard]] static SvgExportOptions storedOptions(const Preferences& preferences);

    /// Stores @p options as the eight SVG preferences of @p preferences.
    static void storeOptions(Preferences& preferences, const SvgExportOptions& options);

    /// INFORMATION "SVG Profiles": "This design does not contain components to export."
    /// (main.menu.file.exportAs.SVGProfiles.title and .empty).
    [[nodiscard]] static UserPrompts::Message nothingToExportMessage();

    /// ERROR "SVG Profiles": "Could not export SVG profiles: <reason>."
    /// (main.menu.file.exportAs.SVGProfiles.error, whose %s is @p reason).
    [[nodiscard]] static UserPrompts::Message exportFailedMessage(const QString& reason);
};

}  // namespace QtRocket::Gui
