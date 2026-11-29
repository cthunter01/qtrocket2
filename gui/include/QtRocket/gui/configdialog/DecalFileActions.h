#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include <QCoreApplication>
#include <QString>

#include "QtRocket/gui/util/UserPrompts.h"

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
/// - else the WARNING question (UserPrompts::askOkCancel()) titled "Delete texture" with
///   DecalModel.msg.deleteConfirm, "Delete texture '<name>'?" and the line "This removes it from
///   all components."; OK removes the image from the document, which takes it off every component,
///   and chooses "<none>" (DecalListModel::deleteDecal()); when the document had no such image to
///   remove (another window removed it meanwhile), the ERROR message DecalModel.msg.deleteFailed
///   "Unable to delete the selected texture.", titled "Delete texture".
/// The appearances Delete clears are changes of the configuration dialog's undo session, which its
/// Cancel undoes; the image stays out of the document's list (as in Java).
///
/// Both questions run the event loop, in which the dialog may close (a change of the tree from
/// another window): the model is then gone or invalid, and nothing is done after the question (a
/// directory chosen is stored all the same). The model's document must outlive the call.
///
/// Deviation from OpenRocket: the question reads "Delete texture '<name>'?" and "This removes it
/// from all components.", the text of messages.properties. Java shows the image's name alone:
/// AppearancePanel calls Translator.get(base, text) with the name, which looks up the key
/// "DecalModel.msg.deleteConfirm.<name>", finds none and gives the name back
/// (tools/openrocket-probes/decal-model, "== texts"). An OpenRocket bug found while porting.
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

    /// The text of the question of Delete for the image named @p imageName (DecalModel.msg.
    /// deleteConfirm).
    [[nodiscard]] static QString deleteQuestionText(const QString& imageName);
};

}  // namespace QtRocket::Gui
