#pragma once

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QtContainerFwd>

#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/util/Signal.h"

class QAction;

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class MainWindow;

/// File > Save decal images... of a design window (OpenRocket's ExportDecalAction, swing
/// gui/main/ExportDecalAction.java, with its OverwritePrompter and SaveFileChooser.
/// configureForTargets(), and BasicFrame's menu item, BasicFrame.java:616-635): install() makes
/// one for each window (the WindowManager), a child of the window.
///
/// The item is enabled while the window's design has decal images (OpenRocketDocument::
/// getDecalList(): the images registered in it, used or not), and follows every change of the
/// design (documentChanged()): the first decal a component gets enables it, the removal of the
/// last one (the Appearance tab's Delete) disables it. OpenRocket bug 64: BasicFrame sets the
/// state once, when the window is made, and the listener that would follow the design is
/// commented out ("TODO"), so a design that gets its first decal cannot save it until it is
/// opened again, and one that lost its last keeps the item enabled.
///
/// Chosen, the item runs exportDecals() one turn of the event loop later (once the menu has
/// closed), unless the window went or was closed (MainWindow::isClosed(): hidden by the
/// WindowManager, still to be deleted) meanwhile. exportDecals() is ExportDecalAction.export():
/// - a design without decals: selectionRequiredMessage() (INFORMATION "Message", "Select at least
///   one decal to export."), nothing more;
/// - the decals to save (UserPrompts::askExportDecals(): ExportDecalSelectionDialog, every decal
///   listed and ticked); Cancel, or no decal, ends it;
/// - one decal: the file (UserPrompts::askSaveFile(): the platform's title, All Files, in the
///   preferences' default directory with the decal's file name proposed, ExportDecalSelection
///   Dialog::fileNameOf(); a name with a character SaveFileNames refuses is asked for again, as
///   OpenRocket's SaveFileChooser refuses it); the dialog's directory becomes the default
///   directory; a file that exists is replaced only when the user says so (UserPrompts::
///   askOverwrite(), FileHelper.confirmWrite()); then the decal is written there (below). No
///   extension is forced, as in Java;
/// - several decals: the directory (UserPrompts::askOpenFiles() with OpenFileSelection::DIRECTORY,
///   starting in the default directory), made with its parents when it does not exist; one that
///   cannot be made, or a file that is no directory, shows INFORMATION "Message", "Select or create
///   a folder when exporting multiple decals." (ExportDecalDialog.directory.required) and ends it.
///   The directory becomes the default directory, and each decal is written there, in the order
///   of the answer, under its file name (targetFileNames()); for a file that exists the user is
///   asked (UserPrompts::askOverwriteAll(), OverwritePrompter: Overwrite, Overwrite all for every
///   later one of this export, or Cancel, which ends it). The first decal that cannot be written
///   ends it.
/// A decal is written as its own bytes (DecalImage::exportImage(), as Java's copies the image's
/// stream: no image is decoded or encoded). A decal whose source is missing (its decal file or its
/// attachment, ErrorCode::NOT_FOUND) asks for it (UserPrompts::askDecalFile(), DecalNotFoundDialog,
/// starting in the default directory); a file found becomes the image's decal file and its
/// directory the default directory, and the decal is written from it (OpenRocket bug 65: Java's
/// export() returns after the DecalNotFoundDialog and writes nothing, so the file found is saved
/// only by a second Save decal images); not looking for it ends the export. Any other failure shows
/// ERROR with an empty title, "Unable to write decal to file '<the file's absolute path>'"
/// (ExportDecalDialog.exception), and ends it.
///
/// The questions run the event loop, in which the window may close (or go): nothing more is asked
/// or written then (the decals themselves are shared and outlive their design).
///
/// Deviations from OpenRocket:
/// - The dialogs are Qt's (UserPrompts), with the platform's titles of a save and of a folder
///   dialog; Java's SaveFileChooser is titled "Save" or "Open" by Swing. Java's directory chooser
///   opens on the default directory's parent with the default directory selected; QtRocket's
///   opens in the default directory (accepted without a change, both give the default directory).
/// - Two decals of one file name never go to one file (targetFileNames(); OpenRocket bug 66).
class DecalExport final : public QObject
{
    Q_OBJECT

public:
    /// The export of @p window's decals (see the class comment), a child of @p window, which drives
    /// the enabled state of the window's File > Save decal images... (MainMenus::
    /// exportDecalAction()) from now on. install() makes it and connects the item to it.
    /// @throws BugError when @p window is null
    DecalExport(const GuiServices& services, MainWindow* window);
    ~DecalExport() override;
    DecalExport(const DecalExport&)            = delete;
    DecalExport& operator=(const DecalExport&) = delete;
    DecalExport(DecalExport&&)                 = delete;
    DecalExport& operator=(DecalExport&&)      = delete;

    /// Makes the DecalExport of @p window (a child of it) with @p services and connects the
    /// window's File > Save decal images... to it: chosen, the item runs exportDecals() of the
    /// window one turn of the event loop later. The WindowManager calls it for each window it
    /// opens.
    static DecalExport& install(MainWindow& window, const GuiServices& services);

    /// ExportDecalAction.export() for @p window's design, its questions through @p services'
    /// prompts with @p window as their parent and the default directory of @p services'
    /// preferences (see the class comment). Nothing is asked over a window that was closed
    /// (MainWindow::isClosed()).
    static void exportDecals(MainWindow& window, const GuiServices& services);

    /// The file names the decals of a multi-decal export are written under, for the decals' own
    /// file names @p fileNames (ExportDecalSelectionDialog::fileNameOf()) in the export's order:
    /// each its own name, except a name that an earlier decal of the export has (compared
    /// ignoring case, as the file systems of Windows and macOS do, so that the same export gives
    /// the same files everywhere), which is numbered as OpenRocket numbers a decal's name
    /// (DecalRegistry.makeUniqueName()): "<name> (<n>).<extension>" ("balsa (1).jpg"; for a name
    /// without an extension, or whose only dot is its first character, "<name> (<n>)") with the
    /// smallest n from 1 that is no other decal's name of the export, nor taken before. OpenRocket
    /// bug 66: Java writes every decal to "<directory>/<its file name>", so two decals of one file
    /// name (a design's "decals/balsa.jpg" beside the built-in "/datafiles/textures/balsa.jpg")
    /// go to one file: the later replaces the earlier, without a question after Overwrite all, and
    /// otherwise after asking to overwrite the file the export has just written.
    [[nodiscard]] static QStringList targetFileNames(const QStringList& fileNames);

private:
    /// The item's action: exportDecals() one turn of the event loop later.
    void exportLater();
    /// Enables the item while the design has decals.
    void updateEnabled() const;

    GuiServices                                          m_services;
    MainWindow*                                          m_window;
    OpenRocketDocument*                                  m_document;
    QPointer<QAction>                                    m_action;
    Signal<const DocumentChangeEvent&>::ScopedConnection m_documentChanged;
};

}  // namespace QtRocket::Gui
