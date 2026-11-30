#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include <QCoreApplication>
#include <QString>

#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/Uuid.h"

class QWidget;

namespace QtRocket
{
class Attachment;
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class DecalListModel;
class GuiServices;

/// The file actions of a texture section of the Appearance tab, which its buttons call with the
/// section's texture combo box's model (TextureComboBox::decalModel()):
/// - selectFile(): "Select file" (DecalModel.lbl.choose; Java:
/// DecalModel.promptForFileSelection());
/// - createTexture(): Create texture (AppearanceCfg.but.createTexture; Java: AppearancePanel.
///   handleCreateTexture() up to its decal editor, which the tab then runs);
/// - deleteTexture(): the Delete button (DecalModel.but.delete; Java: AppearancePanel.
///   handleDeleteTexture() with DecalModel.deleteDecal()).
/// They live here rather than with the model in widgets/ because the bound of the decal images is
/// tree/ComponentLimits' (O-M5-21).
///
/// Select file asks for one file (UserPrompts::askOpenFiles(): the decal image filter
/// FileNames::decalImageFilter(), chosen, and All Files, in the preferences' default directory;
/// Java: a JFileChooser with FileHelper.getImageFileFilter() and its accept-all filter, in
/// getDefaultDirectory(), of OPEN's default title); the directory the dialog was in becomes the
/// default directory (Java: setDefaultDirectory(fc.getCurrentDirectory()), before anything else).
/// The image of the file (FileSystemAttachmentFactory::getFileAttachment(): named after the file;
/// OpenRocketDocument::getDecalImage(), which registers a new file as "decals/<file name>",
/// numbered when that name is taken: "decals/small (1).png", and gives the image a file has
/// already) becomes the section's image on every selected component (DecalListModel::choose() of
/// its item; Java: setSelectedItem()). A file that is not an image Qt reads is taken all the same,
/// as Java takes one ImageIO cannot read: its preview says "Preview not available".
///
/// Two refusals of QtRocket's own (the orchestrator's decision O-M5-21; OpenRocket has neither),
/// each a WARNING titled "Select file" that changes nothing (refusal()):
/// - a file of more than Attachment::kMaxAttachmentBytes bytes (32 MiB), the most a decal image's
///   file is read of (FileSystemAttachment): such an image could neither be shown nor saved;
/// - an image that would be one more than DocumentConfig::kMaxDecalImages (1000) of the design, the
///   most QtRocket's loader opens: ComponentLimits::refusal()'s text, as for a paste.
///
/// Delete removes the section's selected image (DecalListModel::activeDecal()):
/// - with none ("<none>", which Java's Delete may be enabled for: kept), the INFORMATION message
///   DecalModel.msg.noSelection "Select a texture before deleting." titled
///   DecalModel.msg.deleteTitle "Delete texture";
/// - else the WARNING question (UserPrompts::askOkCancel()) titled "Delete texture" whose text is
///   DecalModel.msg.deleteConfirm, "Delete texture '<the image's name>'?" and on a line of its own
///   "This removes it from all components." (deleteQuestionText(); see below); OK removes the
///   image from the document, which takes it off every component,
///   and chooses "<none>" (DecalListModel::deleteDecal()); when the document had no such image to
///   remove (another window removed it meanwhile), the ERROR message DecalModel.msg.deleteFailed
///   "Unable to delete the selected texture.", titled "Delete texture".
/// The appearances Delete clears are changes of the configuration dialog's undo session, which its
/// Cancel undoes; the image stays out of the document's list (as in Java).
///
/// Create texture, for the section's main component (the one the tab is of, looked up by its id
/// before and after each question) and the section's side (DecalListModel::side()):
/// - asks for the texture (UserPrompts::askTextureCreation(): TextureCreationDialog, its fields
///   from the stored preferences Preferences::getTextureGenerationDpi(), ...ResetTransforms,
///   ...DrawOutline, ...OutlinePx and ...OutlineColor, the file name TextureCreationService::
///   defaultFileName() of the component, the outline for a fin set); Cancel ends it;
/// - the file name's slug (TextureCreationService::slugifyFileName()); an empty one is refused
///   with AppearanceCfg.createTexture.msg.invalidFilename "Enter a file name containing letters or
///   digits.", and nothing is stored (Java: TextureCreationDialog.showDialog());
/// - the answer becomes the stored preferences: the resolution, for a fin set the outline, its
///   width and colour (stored without its alpha, as Java's), and "Reset texture transforms";
/// - the texture (TextureCreationService::generateTextureImage() of the component's side, the
///   inside's radius for a symmetric component, mirrored for a fin set's right side), refused
///   with AppearanceCfg.createTexture.msg.generateFailed, "Unable to create texture: " and the
///   reason the service gives (see below);
/// - written as <slug>.png into a new directory "OR_texture_" and six characters of QtRocket's
///   temporary directory (GuiServices::temporaryFiles(); Java: Files.createTempDirectory()), or
///   refused with AppearanceCfg.createTexture.msg.writeFailed, "Failed to write texture data: "
///   and the reason it could not be (QtRocket's "The temporary directory could not be made." or
///   the writer's);
/// - refused as Select file's images are (refusal(), titled "Create texture");
/// - registered (OpenRocketDocument::getDecalImage() of its FileSystemAttachment: "decals/<slug>
///   .png", numbered when the name is taken) and chosen on the section (DecalListModel::
///   chooseImage(), which reaches every selected component; Java: decalModel.setSelectedItem()).
/// Its other refusals are ERROR messages titled AppearanceCfg.createTexture.dialog.title "Create
/// texture" (Java: AppearancePanel.showCreateTextureError()). The caller then resets the section's
/// texture transforms when the answer says so and runs the decal editor on the image (Java:
/// resetTextureTransforms(builder) and editButtonAction()).
///
/// The questions run the event loop, in which the dialog may close (a change of the tree from
/// another window): the model is then gone or invalid, and nothing is done after the question (a
/// directory chosen is stored all the same). The model's document must outlive the call.
///
/// OpenRocket bugs 101 and 102 (the user's decision of 2026-11-29: QtRocket shows the texts
/// OpenRocket means): OpenRocket's question of Delete is the image's name alone (bug 101), and
/// Create texture's refusals of the texture and of its file their reason alone (bug 102).
/// AppearancePanel calls Translator.get(base, text) with the name or the reason, which looks up
/// the key "<base>.<text>" ("DecalModel.msg.deleteConfirm.<name>",
/// "AppearanceCfg.createTexture.msg.generateFailed.<reason>", ".writeFailed.<reason>"), finds none
/// and gives the text back (tools/openrocket-probes/decal-model, "== texts", and
/// texture-creation, "== texts"); so OpenRocket never shows the texts of messages.properties
/// "Delete texture ''{0}''?\nThis removes it from all components.", "Unable to create texture:
/// {0}" and "Failed to write texture data: {0}", which QtRocket shows.
///
/// Deviations from OpenRocket:
/// - Create texture refuses, as Select file does, an image beyond the design's 1000 or of more than
///   32 MiB (O-M5-21; OpenRocket refuses neither), and a texture of more than
///   TextureCreationService::kMaxPixels pixels (TextureCreationService's deviation).
/// - Create texture's files go with QtRocket's temporary directory when QtRocket ends (the user's
///   decision U-M5-1); Java marks them deleteOnExit() and leaves their directories.
class DecalFileActions
{
    Q_DECLARE_TR_FUNCTIONS(DecalFileActions)

public:
    DecalFileActions() = delete;

    /// Select file for the section of @p model, asked with @p parent as the questions' parent
    /// (see the class comment): the name of the image the section was given, or nullopt when the
    /// dialog was cancelled, the file refused or the model gone meanwhile.
    static std::optional<std::string> selectFile(QWidget* parent, const GuiServices& services,
                                                 DecalListModel& model);

    /// What Create texture made: the image chosen on the section, and whether its texture
    /// transforms are to be reset ("Reset texture transforms").
    struct CreatedTexture
    {
        std::string imageName;
        bool        resetTransforms = false;
    };

    /// Create texture for the section of @p model of the component @p componentId, asked with
    /// @p parent as the questions' parent (see the class comment): the texture made and chosen,
    /// or nullopt when the dialog was cancelled, a refusal shown, or the model or the component
    /// gone meanwhile.
    static std::optional<CreatedTexture> createTexture(QWidget* parent, const GuiServices& services,
                                                       DecalListModel& model, Uuid componentId);

    /// Delete for the section of @p model (see the class comment): whether the image was removed.
    static bool deleteTexture(QWidget* parent, UserPrompts& prompts, DecalListModel& model);

    /// Why the image of @p file, an image's file about to be added to @p document as
    /// @p attachment, is refused (see the class comment): a WARNING titled @p title with a line for
    /// each bound it would exceed, or nullopt. The size is that of the file now; a file whose size
    /// cannot be read is not refused for it (its reader reports it, as in Java). An image the
    /// document has already (OpenRocketDocument::hasDecalImage()) adds nothing to the count. For
    /// Select file, and for the other images the tab adds (Create texture, the decal editor's copy
    /// of "just this one").
    [[nodiscard]] static std::optional<UserPrompts::Message> refusal(
        const OpenRocketDocument& document, const std::shared_ptr<const Attachment>& attachment,
        const std::filesystem::path& file, const QString& title);

    /// The text of the question of Delete for the image named @p imageName: DecalModel.msg.
    /// deleteConfirm, "Delete texture '<imageName>'?", a line break ('\n', Java's "\n") and "This
    /// removes it from all components." (OpenRocket bug 101: Java's Translator.get(
    /// "DecalModel.msg.deleteConfirm", name) gives the name alone; see the class comment).
    [[nodiscard]] static QString deleteQuestionText(const QString& imageName);
};

}  // namespace QtRocket::Gui
