#pragma once

#include <QCoreApplication>
#include <QString>

#include "QtRocket/gui/util/GuiServices.h"

namespace QtRocket::Gui
{

class MainWindow;

/// File > Export as > RockSim (.rkt) of a design window (OpenRocket's
/// BasicFrame.exportRockSimAction(), swing gui/main/BasicFrame.java:1877-1893, with
/// openFileSaveAsDialog() at 1721-1752, saveAsRockSim() at 1902-1932 and saveRockSimFile() at
/// 1941-1956, and the ROCKSIM case of DesignFileSaveAsFileChooser.java:65-70): the design of the
/// window written as a RockSim file. The core writes it (file/rocksim/export/RockSimSaver through
/// file/GeneralRocketSaver); main/RockSimExportRequests connects the item for the application's
/// windows.
///
/// exportDesign() goes, every question over the window:
/// a. The edits still being typed in the configuration dialog are committed
///    (ComponentConfigDialog::commitPendingEdits()), as Save and Save as do first.
/// b. The file (UserPrompts::askSaveFile(): "Export as RockSim rkt file", "RockSim designs (*.rkt
///    *.rkt.gz)" the one filter, in the preferences' default directory, the design's file with the
///    extension "rkt" proposed when a save chooser takes it (DesignSaveFlow::proposeFile()), a name
///    with an illegal character refused). No storage option is offered: Java's chooser of this
///    type has none (DesignFileSaveAsFileChooser gives only the type OPENROCKET one), and a
///    RockSim file holds no simulated data. Cancel ends it.
/// c. The file dialog's directory becomes the default directory, before anything else is asked
///    (openFileSaveAsDialog(), BasicFrame.java:1740; the SVG export stores it after its overwrite
///    question, as its Java does).
/// d. The extension "rkt" is forced (FileNames::forceExtension(): "x" and "x.rkt.gz" become
///    "x.rkt" and "x.rkt.gz.rkt", as in Java), and an existing file is replaced only when the user
///    says so (DesignSaveFlow::confirmWrite()).
/// e. While the preference says so (Preferences::getShowRocksimFormatWarning(), the box "Show
///    warning when saving in RockSim format" of the preferences' General page), the warning that
///    the format does not support all features of QtRocket (UserPrompts::askRockSimExport()):
///    anything but OK ends the export (the first bug fixed, below), and "Do not show this dialog
///    again" turns the preference off with OK (the second bug fixed, below).
/// f. The design is saved under a wait cursor (GeneralRocketSaver::save()) with storage options of
///    the export's own, of the type ROCKSIM: the document keeps its file, its storage options, its
///    unsaved state and its undo history ("Do not update the save state of the document",
///    BasicFrame.java:1944), its window its title, and the recent files do not hear of it.
/// g. A failure is shown as a save's (DesignSaveFlow::showFailure()), and so is what the export
///    warned of (DesignSaveFlow::showWarnings(): the components, motors and overrides the format
///    has no place for, and what QtRocket itself would not read back; the third bug fixed, below).
/// The questions run the event loop, in which the window may close (or go) and the design change:
/// nothing more is asked, stored or written once the window was closed (MainWindow::isClosed()) or
/// went.
///
/// The three OpenRocket bugs fixed here, in the order of the steps:
/// OpenRocket bug 222: Cancel on the RockSim format warning does not cancel the export.
/// BasicFrame.java:1926 compares the answer of JOptionPane.showOptionDialog() with 1, but Cancel
/// answers 2 (JOptionPane.CANCEL_OPTION) and a closed dialog -1 (CLOSED_OPTION): the file was
/// written all the same. QtRocket writes only after OK (step e).
/// OpenRocket bug 223: 'Do not show this dialog again' is stored at the click, not with the answer.
/// Java's check box stores the preference in its own listener (BasicFrame.java:1906-1913), so that
/// a user who ticks it and then cancels never sees the warning again. QtRocket stores it with OK
/// only (step e).
/// OpenRocket bug 224: A failed RockSim export says nothing, and the saver's warnings are never
/// shown. saveRockSimFile() returns false for an IOException, which nobody reads
/// (BasicFrame.java:1941-1956 and 1877-1893), and never looks at the warnings the saver collected.
/// QtRocket shows both (step g).
///
/// Deviations from OpenRocket:
/// - saveRockSimFile()'s branch for a DecalNotFoundException, which asks for the missing decal
///   image and saves again (BasicFrame.java:1948-1955), is not ported: a RockSim file holds no
///   decal image, so that a RockSim save (of either program) reads none and never throws it.
/// - BasicFrame.restoreFocus() is not ported (main/DocumentFileOperations).
class RockSimExport final
{
    Q_DECLARE_TR_FUNCTIONS(RockSimExport)

public:
    RockSimExport() = delete;

    /// BasicFrame.exportRockSimAction() for the design of @p window with @p services (the
    /// window's), as the class comment says. Nothing for a window that was closed.
    static void exportDesign(MainWindow& window, const GuiServices& services);
};

}  // namespace QtRocket::Gui
