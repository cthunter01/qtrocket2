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
#include "QtRocket/gui/tree/ComponentLimits.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/preferences/Preferences.h"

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
    // OpenRocket bug found while porting (see the class comment): Java shows the name alone.
    //: DecalModel.msg.deleteConfirm (MessageFormat: '' is one quote, \n a line break)
    return tr("Delete texture '%1'?\nThis removes it from all components.").arg(imageName);
}

}  // namespace QtRocket::Gui
