#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string_view>

#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/Uuid.h"

class QWidget;

namespace QtRocket
{
class DecalImage;
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class GuiServices;

/// OpenRocket's EditDecalHelper (swing gui/util/EditDecalHelper.java): the Appearance tab's Edit
/// (AppearancePanel.editButtonAction(), and Create texture after it has made its image) opens a
/// decal's image in the user's graphics editor and keeps the design reading what the editor saves.
///
/// edit() goes as EditDecalHelper.editDecal():
/// - The editor preference (settings/DecalEditorPreferences: "Use Default Editor", a command line,
///   or none for "Show Prompt") and how many components use the image
///   (OpenRocketDocument::countDecalUsage()) decide whether to ask: an image used once with an
///   editor stored starts that editor at once. Otherwise "Edit decal" asks
///   (UserPrompts::askEditDecal(): for the editor when none is stored, starting its chooser where
///   EditorCommandLine::chooserDirectory() says; "just this one" or "all" when more than one
///   component uses the image); Cancel ends the edit, whose image is then the one given. With OK
///   the stored editor is used, or else the dialog's, which "Always use these settings" stores
///   (the request's rememberEditor()).
/// - "just this one" (also the choice of a dialog that offers none) gives the component its own
///   image: OpenRocketDocument::makeUniqueDecal() (the image itself when at most one use is
///   counted, else a copy under a new name), set on the component's outside appearance, or on
///   its inside appearance for an inside edit (EditDecalHelper.makeDecalUnique() and
///   makeDecalUniqueInside(): an AppearanceBuilder of the appearance with the image, written
///   back). "all" edits the image every component shows.
/// - The image goes to a temporary file (GuiServices::temporaryFiles(): "OR_graphics", six
///   characters and the image name's extension, the text from its last dot when that is not its
///   first character, else "tmp" without a dot, as File.createTempFile("OR_graphics", ext);
///   temporaryFileSuffix()), which becomes its decal file (DecalImage::setDecalFile(): the image
///   reads its bytes from it from now on, so the next save writes what the editor saved) and is
///   watched (GuiServices::decalFileWatcher(): every change saved there fires the image's change
///   event, and the document then fires TEXTURE_CHANGE on the components that show it). A source
///   that is missing (ErrorCode::NOT_FOUND of the export) is asked for (UserPrompts::
///   askDecalFile(), in the preferences' default directory: DecalNotFoundDialog), set as the
///   image's decal file, the directory stored as the default directory, and the export tried
///   again; when the user does not look for it, the edit ends without an editor.
/// - The editor starts detached through the services' ExternalLauncher: the default editor as
///   the file's URL opened with the desktop's program for it (Java: Desktop.edit(), else open()),
///   a command line as EditorCommandLine::build() makes it of the file's absolute path. Without a
///   launcher nothing starts.
/// - A failure is shown (UserPrompts::showMessage(): ERROR with an empty title, the parent's
///   message as AppearancePanel.editButtonAction() shows EditDecalHelperException's): the file
///   that could not be made or written (EditDecalHelper.createFileException, alone), the default
///   editor that did not start (.launchSystemEditorException) or the command that did not
///   (.launchCustomEditorException), each of the last two with the line
///   EditDecalHelper.editPreferencesHelp. The edit then gives no image, and the component keeps
///   the copy "just this one" gave it (as Java: editDecal() throws after makeDecalUnique(), and
///   editButtonAction() then sets no image).
/// The caller sets the image edit() gives on the section's builders (AppearanceEditing::
/// setImage(), Java's builder.setImage(newImage)), which reaches every selected component.
///
/// The questions run the event loop, in which the window may change the design: the component is
/// looked up by its id after "Edit decal" (a component gone ends the edit without an image), a
/// parent destroyed meanwhile (the configuration dialog closed) ends it without an image too (what
/// it would write then would fall outside that dialog's undo session), and the questions after the
/// first are asked over the parent only while it lives. The document must outlive the call.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 63, fixed: Java waits for a command-line editor's program on the event thread
///   for two seconds, reports a program that ends in that time with an exit code other than 0, and
///   then kills it (Process.destroy()), so that the editor is gone after two seconds and the window
///   is frozen meanwhile. Here the program starts detached and is never waited for: only a program
///   that cannot be started is reported.
/// - "Use Default Editor" is offered on every platform (the user's decision U-M5-1) and opens the
///   image with the desktop's program for its type; Java offers it only where java.awt.Desktop
///   supports EDIT, which is not on Linux, and there edits through Desktop.edit().
/// - The temporary files are in QtRocket's own temporary directory, which goes when QtRocket ends
///   (util/TemporaryFiles); Java leaves them in the system's. A temporary file whose export failed
///   is removed before the source is asked for (Java leaves an empty one).
/// - The image of "just this one" is refused, with the request's copyRefusal() message, when the
///   copy would be one image too many for the design (the orchestrator's decision O-M5-21:
///   ComponentLimits); the edit then ends without an image. OpenRocket refuses nothing.
/// - Java's confined snap (SystemInfo.isConfined(): "xdg-open %%" in place of the preference) is
///   not ported: QtRocket is no snap.
/// - The edit names its component by id and its image by object, and asks through UserPrompts.
///
/// GUI thread only.
class DecalEditor final
{
    Q_DECLARE_TR_FUNCTIONS(DecalEditor)

public:
    /// The graphics editor (the decal editor preference, or the choice of "Edit decal").
    struct Editor
    {
        /// "Use Default Editor": the image opens with the desktop's program for it; false for a
        /// command line.
        bool useSystemEditor = true;
        /// The command line, in which "%%" stands for the image's file (EditorCommandLine);
        /// empty for the default editor.
        QString commandLine;

        [[nodiscard]] bool operator==(const Editor& other) const = default;
    };

    /// What edit() edits and how it reads and stores the editor.
    struct Request
    {
        /// The component whose section's image is edited (Java: the panel's main component).
        Uuid componentId;
        /// The image (the section's builder's: AppearanceEditing::builder().getImage(), found with
        /// OpenRocketDocument::findDecalImage()); not null.
        std::shared_ptr<DecalImage> image;
        /// The inside appearance's section (Java's insideApp), else the outside's.
        bool inside = false;
        /// The stored editor (DecalEditorPreferences::editor()); nullopt for "Show Prompt".
        std::optional<Editor> preference;
        /// Stores the editor of "Always use these settings" (DecalEditorPreferences::setEditor());
        /// may be empty.
        std::function<void(const Editor&)> rememberEditor;
        /// Why the copy of "just this one" is refused (ComponentLimits::refusal() of one more
        /// image), or nullopt; asked only before a copy is made. May be empty (never refused).
        std::function<std::optional<UserPrompts::Message>()> copyRefusal;
    };

    DecalEditor() = delete;

    /// Edits the image of @p request in @p document (see the class comment), asking over
    /// @p parent: the image the section is to name from now on (the request's, or its copy for
    /// "just this one"), also when "Edit decal" was cancelled and when the user did not look for a
    /// missing source; null when the edit failed (its message shown), the copy was refused, or the
    /// component or the parent (when one was given) is gone after "Edit decal".
    /// @throws BugError when the request has no image
    [[nodiscard]] static std::shared_ptr<DecalImage> edit(QWidget*            parent,
                                                          const GuiServices&  services,
                                                          OpenRocketDocument& document,
                                                          const Request&      request);

    /// The suffix of the temporary file for the image named @p imageName (EditDecalHelper.
    /// launchEditor()): the text from the name's last dot (".png" of "decals/a (1).png") when that
    /// dot is not the name's first character, else "tmp" (without a dot, as Java's).
    [[nodiscard]] static QString temporaryFileSuffix(std::string_view imageName);

    /// The prefix of the temporary files, "OR_graphics".
    [[nodiscard]] static QString temporaryFilePrefix();

    /// EditDecalHelper.createFileException: "Cannot create temporary file <file>".
    [[nodiscard]] static QString createFileError(const QString& file);
    /// EditDecalHelper.launchSystemEditorException: "Cannot launch system graphics editor".
    [[nodiscard]] static QString systemEditorError();
    /// EditDecalHelper.launchCustomEditorException: "Cannot launch graphics editor with command
    /// '<command>'".
    [[nodiscard]] static QString commandError(const QString& command);
    /// EditDecalHelper.editPreferencesHelp: "The editor used can be modified in the Preferences
    /// dialog.".
    [[nodiscard]] static QString preferencesHelp();
    /// EditDecalDialog.title, "Edit decal": the title of the copy's refusal.
    [[nodiscard]] static QString title();

private:
    /// EditDecalHelper.launchEditor(): exports @p image, watches its file and starts @p editor on
    /// it, asking over @p parent; false when it failed (its message shown).
    [[nodiscard]] static bool launchEditor(QWidget* parent, const GuiServices& services,
                                           const Editor&                      editor,
                                           const std::shared_ptr<DecalImage>& image);
    /// Starts @p editor on @p file through the services' launcher; false when it failed (its
    /// message shown).
    [[nodiscard]] static bool startEditor(QWidget* parent, const GuiServices& services,
                                          const Editor& editor, const QString& file);
    /// Shows the failure @p lines (ERROR, an empty title).
    static void showError(QWidget* parent, UserPrompts& prompts, const QStringList& lines);
};

}  // namespace QtRocket::Gui
