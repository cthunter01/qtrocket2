#include "QtRocket/gui/configdialog/DecalFileActions.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>

#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>

#include "QtRocket/document/Attachment.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/FileSystemAttachmentFactory.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/tree/ComponentLimits.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/TemporaryFiles.h"
#include "QtRocket/gui/util/TextureCreationService.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

/// The title of Delete's question and messages (DecalModel.msg.deleteTitle).
[[nodiscard]] QString deleteTitle()
{
    //: DecalModel.msg.deleteTitle
    return DecalFileActions::tr("Delete texture");
}

/// The title of Create texture's dialog and messages (AppearanceCfg.createTexture.dialog.title).
[[nodiscard]] QString createTextureTitle()
{
    //: AppearanceCfg.createTexture.dialog.title
    return DecalFileActions::tr("Create texture");
}

/// AppearanceCfg.createTexture.msg.generateFailed with @p reason, the texture's refusal
/// (OpenRocket bug 102: Java's Translator.get(base, text) gives the reason alone).
[[nodiscard]] QString generateFailedText(const QString& reason)
{
    //: AppearanceCfg.createTexture.msg.generateFailed
    return DecalFileActions::tr("Unable to create texture: %1").arg(reason);
}

/// AppearanceCfg.createTexture.msg.writeFailed with @p reason, the refusal of the texture's file
/// (OpenRocket bug 102, as generateFailedText()).
[[nodiscard]] QString writeFailedText(const QString& reason)
{
    //: AppearanceCfg.createTexture.msg.writeFailed
    return DecalFileActions::tr("Failed to write texture data: %1").arg(reason);
}

/// AppearancePanel.showCreateTextureError(): an ERROR of @p line titled "Create texture".
void showCreateTextureError(UserPrompts& prompts, QWidget* parent, const QString& line)
{
    prompts.showMessage(
        parent,
        {.severity = UserPrompts::Severity::ERROR, .title = createTextureTitle(), .lines = {line}});
}

/// TextureCreationDialog as AppearancePanel.promptForTextureParameters() makes it for
/// @p component: the stored preferences of @p preferences and the component's file name.
[[nodiscard]] UserPrompts::TextureCreationRequest textureCreationRequest(
    const Preferences& preferences, const RocketComponent& component)
{
    return {.initial = {.dpi             = preferences.getTextureGenerationDpi(),
                        .fileName        = TextureCreationService::defaultFileName(component),
                        .resetTransforms = preferences.isTextureGenerationResetTransforms(),
                        .drawOutline     = preferences.isTextureGenerationDrawOutline(),
                        .outlineWidth    = preferences.getTextureGenerationOutlinePx(),
                        .outlineColor    = ColorConversion::toQColor(
                            preferences.getTextureGenerationOutlineColor())},
            .finSet  = isFinSet(component.kind())};
}

/// TextureCreationDialog.showDialog() after OK: the answer @p settings of a component that is a
/// fin set when @p finSet stored as the preferences (the outline's only for a fin set).
void storeTextureCreationSettings(Preferences&                                preferences,
                                  const UserPrompts::TextureCreationSettings& settings, bool finSet)
{
    preferences.setTextureGenerationDpi(settings.dpi);
    if (finSet)
    {
        preferences.setTextureGenerationDrawOutline(settings.drawOutline);
        preferences.setTextureGenerationOutlinePx(settings.outlineWidth);
        preferences.setTextureGenerationOutlineColor(
            ColorConversion::fromQColor(settings.outlineColor));
    }
    preferences.setTextureGenerationResetTransforms(settings.resetTransforms);
}

}  // namespace

std::optional<std::string> DecalFileActions::selectFile(QWidget*           parent,
                                                        const GuiServices& services,
                                                        DecalListModel&    model)
{
    Preferences&                 preferences = services.preferences();
    UserPrompts::OpenFileRequest request;
    // FileHelper.getImageFileFilter(), chosen, and the accept-all filter of Swing's file chooser
    // (FileChooser.acceptAllFileFilterText).
    request.nameFilters = QStringList{FileNames::decalImageFilter(), FileNames::allFilesFilter()};
    if (const std::optional<std::filesystem::path> directory = preferences.getDefaultDirectory())
    {
        request.directory = *directory;
    }
    // A modal dialog runs the event loop, in which the configuration dialog may go (a change of the
    // tree in another window): nothing of the section is used once it has gone.
    const QPointer<QWidget>                          parentAlive(parent);
    const QPointer<DecalListModel>                   alive(&model);
    const std::optional<UserPrompts::OpenFileAnswer> answer =
        services.prompts().askOpenFiles(parent, request);
    if (!answer.has_value() || answer->files.empty())
    {
        return std::nullopt;
    }
    // Java: the directory is stored first, whatever happens to the file.
    preferences.setDefaultDirectory(answer->directory);
    if (alive.isNull() || !model.isValid())
    {
        return std::nullopt;
    }

    const std::filesystem::path&            file = answer->files.front();
    const std::shared_ptr<const Attachment> attachment =
        FileSystemAttachmentFactory::getFileAttachment(file);
    OpenRocketDocument& document = model.document();
    if (const std::optional<UserPrompts::Message> refused = refusal(document, attachment, file,
                                                                    //: DecalModel.lbl.choose
                                                                    tr("Select file")))
    {
        services.prompts().showMessage(parentAlive.data(), *refused);
        return std::nullopt;
    }
    // Java: setSelectedItem(document.getDecalImage(a)).
    const std::shared_ptr<DecalImage> image = document.getDecalImage(attachment);
    if (!model.chooseImage(image->getName()))
    {
        return std::nullopt;
    }
    return image->getName();
}

std::optional<DecalFileActions::CreatedTexture> DecalFileActions::createTexture(
    QWidget* parent, const GuiServices& services, DecalListModel& model, Uuid componentId)
{
    OpenRocketDocument&    document  = model.document();
    const RocketComponent* component = document.getRocket().findComponent(componentId);
    if (component == nullptr || !model.isValid())
    {
        return std::nullopt;
    }
    Preferences&                              preferences = services.preferences();
    UserPrompts&                              prompts     = services.prompts();
    const UserPrompts::TextureCreationRequest request =
        textureCreationRequest(preferences, *component);
    // The question runs the event loop, in which the configuration dialog may go (a change of the
    // tree in another window): nothing of the section is used once it has gone.
    const QPointer<QWidget>                                   parentAlive(parent);
    const QPointer<DecalListModel>                            alive(&model);
    const std::optional<UserPrompts::TextureCreationSettings> answer =
        prompts.askTextureCreation(parent, request);
    if (!answer.has_value() || alive.isNull() || !model.isValid())
    {
        return std::nullopt;
    }
    component = document.getRocket().findComponent(componentId);
    if (component == nullptr)
    {
        return std::nullopt;
    }

    // TextureCreationDialog.showDialog(): the file name's slug, refused when empty, then the
    // preferences.
    const QString fileName = TextureCreationService::slugifyFileName(answer->fileName);
    if (fileName.isEmpty())
    {
        //: AppearanceCfg.createTexture.msg.invalidFilename
        showCreateTextureError(prompts, parentAlive.data(),
                               tr("Enter a file name containing letters or digits."));
        return std::nullopt;
    }
    storeTextureCreationSettings(preferences, *answer, request.finSet);

    // The texture (the right side of a fin set mirrored: mirrorFinOutline).
    const bool inside = model.side() == AppearanceEditing::Side::INSIDE;
    const Result<TextureCreationService::TextureGenerationResult> texture =
        TextureCreationService::generateTextureImage(
            *component, inside, answer->dpi,
            {.drawFinOutline = answer->drawOutline,
             .outlineWidthPx = static_cast<float>(answer->outlineWidth),
             .mirror         = inside && request.finSet,
             .outlineColor   = answer->outlineColor});
    // OpenRocket bug 102: the refusals show the texts Java means (see the class comment).
    if (!texture.has_value())
    {
        showCreateTextureError(prompts, parentAlive.data(),
                               generateFailedText(QtStrings::fromUtf8(texture.error().message)));
        return std::nullopt;
    }

    // Files.createTempDirectory("OR_texture_"), then <slug>.png in it.
    TemporaryFiles* const                      temporary = services.temporaryFiles();
    const std::optional<std::filesystem::path> directory =
        temporary != nullptr ? temporary->createDirectory(QStringLiteral("OR_texture_"))
                             : std::nullopt;
    if (!directory.has_value())
    {
        showCreateTextureError(
            prompts, parentAlive.data(),
            //: QtRocket's own text: why Create texture failed when the temporary directory of the
            //: texture could not be made (Java shows its IOException's message)
            writeFailedText(tr("The temporary directory could not be made.")));
        return std::nullopt;
    }
    const std::filesystem::path file =
        *directory / QtStrings::toPath(fileName + QStringLiteral(".png")).filename();
    if (const Result<void> written = TextureCreationService::writeTexture(file, *texture);
        !written.has_value())
    {
        showCreateTextureError(prompts, parentAlive.data(),
                               writeFailedText(QtStrings::fromUtf8(written.error().message)));
        return std::nullopt;
    }

    // Registered and chosen (Java: decalModel.setSelectedItem(document.getDecalImage(a))).
    const std::shared_ptr<const Attachment> attachment =
        FileSystemAttachmentFactory::getFileAttachment(file);
    if (const std::optional<UserPrompts::Message> refused =
            refusal(document, attachment, file, createTextureTitle()))
    {
        prompts.showMessage(parentAlive.data(), *refused);
        return std::nullopt;
    }
    const std::shared_ptr<DecalImage> image = document.getDecalImage(attachment);
    if (!model.chooseImage(image->getName()))
    {
        return std::nullopt;
    }
    return CreatedTexture{.imageName       = image->getName(),
                          .resetTransforms = answer->resetTransforms};
}

bool DecalFileActions::deleteTexture(QWidget* parent, UserPrompts& prompts, DecalListModel& model)
{
    const QPointer<QWidget>           parentAlive(parent);
    const QPointer<DecalListModel>    alive(&model);
    const std::shared_ptr<DecalImage> selected = model.activeDecal();
    if (selected == nullptr)
    {
        prompts.showMessage(parent, {.severity = UserPrompts::Severity::INFORMATION,
                                     .title    = deleteTitle(),
                                     //: DecalModel.msg.noSelection
                                     .lines = {tr("Select a texture before deleting.")}});
        return false;
    }
    const bool ok = prompts.askOkCancel(
        parent, {.severity = UserPrompts::Severity::WARNING,
                 .title    = deleteTitle(),
                 .text     = deleteQuestionText(QtStrings::fromUtf8(selected->getName()))});
    if (!ok || alive.isNull() || !model.isValid())
    {
        return false;
    }
    const bool removed = model.deleteDecal(*selected);
    if (!removed)
    {
        prompts.showMessage(parentAlive.data(),
                            {.severity = UserPrompts::Severity::ERROR,
                             .title    = deleteTitle(),
                             //: DecalModel.msg.deleteFailed
                             .lines = {tr("Unable to delete the selected texture.")}});
    }
    return removed;
}

std::optional<UserPrompts::Message> DecalFileActions::refusal(
    const OpenRocketDocument& document, const std::shared_ptr<const Attachment>& attachment,
    const std::filesystem::path& file, const QString& title)
{
    QStringList          lines;
    std::error_code      error;
    const std::uintmax_t bytes = std::filesystem::file_size(file, error);
    if (!error && bytes > Attachment::kMaxAttachmentBytes)
    {
        //: QtRocket's own text (decision O-M5-21): a decal image's file that is too large refused
        lines.append(tr("The image %1 is %2 bytes long. QtRocket reads decal images of at most %3 "
                        "bytes: it could neither show this one nor save the design with it.")
                         .arg(QtStrings::fromPath(file.filename()))
                         .arg(QString::number(bytes))
                         .arg(QString::number(Attachment::kMaxAttachmentBytes)));
    }
    if (!document.hasDecalImage(attachment))
    {
        if (const std::optional<UserPrompts::Message> tooMany =
                ComponentLimits::refusal(document, {.decalImages = 1}, title))
        {
            lines.append(tooMany->lines);
        }
    }
    if (lines.isEmpty())
    {
        return std::nullopt;
    }
    return UserPrompts::Message{
        .severity = UserPrompts::Severity::WARNING, .title = title, .lines = lines};
}

QString DecalFileActions::deleteQuestionText(const QString& imageName)
{
    // OpenRocket bug 101: DecalModel.msg.deleteConfirm, which Java means and never shows (see the
    // class comment); the name is put in as it is, never read as a placeholder.
    //: DecalModel.msg.deleteConfirm
    return tr("Delete texture '%1'?\nThis removes it from all components.").arg(imageName);
}

}  // namespace QtRocket::Gui
