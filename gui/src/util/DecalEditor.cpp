#include "QtRocket/gui/util/DecalEditor.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#include <QLatin1Char>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWidget>
#include <QtContainerFwd>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/util/DecalFileWatcher.h"
#include "QtRocket/gui/util/EditorCommandLine.h"
#include "QtRocket/gui/util/ExternalLauncher.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/TemporaryFiles.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/AppearanceBuilder.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// @p appearance with the image named @p imageName (Java: new AppearanceBuilder(appearance),
/// setImage(), getAppearance()).
[[nodiscard]] Appearance withImage(const std::optional<Appearance>& appearance,
                                   const std::string&               imageName)
{
    AppearanceBuilder builder(appearance);
    builder.setImage(imageName);
    return builder.getAppearance();
}

/// EditDecalHelper.makeDecalUnique() and makeDecalUniqueInside(): the image @p component edits
/// alone, set on its appearance of the side.
[[nodiscard]] std::shared_ptr<DecalImage> makeDecalUnique(OpenRocketDocument& document,
                                                          RocketComponent&    component,
                                                          const std::shared_ptr<DecalImage>& decal,
                                                          bool                               inside)
{
    std::shared_ptr<DecalImage> newImage = document.makeUniqueDecal(decal);
    if (!inside)
    {
        component.setAppearance(withImage(component.getAppearance(), newImage->getName()));
    }
    else if (auto* const colored = dynamic_cast<InsideColorComponent*>(&component);
             colored != nullptr)
    {
        InsideColorComponentHandler& handler = colored->getInsideColorComponentHandler();
        handler.setInsideAppearance(withImage(handler.getInsideAppearance(), newImage->getName()));
    }
    return newImage;
}

/// The editor of an edit that asked "Edit decal" (Java: "Do we use the System Preference Editor or
/// from the dialog?"): the stored one, else the dialog's, stored when "Always use these settings"
/// is ticked.
[[nodiscard]] DecalEditor::Editor editorOf(const DecalEditor::Request&         request,
                                           const UserPrompts::EditDecalAnswer& answer)
{
    if (request.preference.has_value())
    {
        return *request.preference;
    }
    DecalEditor::Editor editor{
        .useSystemEditor = answer.useSystemEditor,
        .commandLine     = answer.useSystemEditor ? QString() : answer.commandLine};
    // Do we need to save the preferences?
    if (answer.rememberEditor && request.rememberEditor)
    {
        request.rememberEditor(editor);
    }
    return editor;
}

/// "just this one": the image @p request's component is to edit alone (makeDecalUnique()), or null
/// when the component is gone or the copy is refused (its message shown over @p parent).
[[nodiscard]] std::shared_ptr<DecalImage> uniqueDecalOf(QWidget* parent, UserPrompts& prompts,
                                                        OpenRocketDocument&         document,
                                                        const DecalEditor::Request& request)
{
    RocketComponent* const component = document.getRocket().findComponent(request.componentId);
    if (component == nullptr)
    {
        return nullptr;
    }
    if (document.countDecalUsage(*request.image) > 1 && request.copyRefusal)
    {
        if (const std::optional<UserPrompts::Message> refused = request.copyRefusal())
        {
            prompts.showMessage(parent, *refused);
            return nullptr;
        }
    }
    return makeDecalUnique(document, *component, request.image, request.inside);
}

}  // namespace

std::shared_ptr<DecalImage> DecalEditor::edit(QWidget* parent, const GuiServices& services,
                                              OpenRocketDocument& document, const Request& request)
{
    if (request.image == nullptr)
    {
        bug("The decal editor needs the image to edit");
    }
    const QPointer<QWidget>     asker(parent);
    std::shared_ptr<DecalImage> decal      = request.image;
    const int                   usageCount = document.countDecalUsage(*decal);

    // First check preferences (Java: the stored editor of an image used once starts at once).
    if (usageCount == 1 && request.preference.has_value())
    {
        return launchEditor(parent, services, *request.preference, decal) ? decal : nullptr;
    }

    UserPrompts&                                      prompts = services.prompts();
    const std::optional<UserPrompts::EditDecalAnswer> answer  = prompts.askEditDecal(
        parent, {.askForEditor    = !request.preference.has_value(),
                 .usageCount      = static_cast<std::size_t>(usageCount < 0 ? 0 : usageCount),
                 .editorDirectory = EditorCommandLine::chooserDirectory(
                     services.preferences().getDefaultDirectory())});
    if (!answer.has_value())
    {
        return decal;
    }
    if (parent != nullptr && asker.isNull())
    {
        // The parent went during the question (its dialog closed): what the edit writes would
        // fall outside that dialog's undo session.
        return nullptr;
    }

    const Editor editor = editorOf(request, *answer);
    if (answer->editOne)
    {
        decal = uniqueDecalOf(asker.data(), prompts, document, request);
        if (decal == nullptr)
        {
            return nullptr;
        }
    }

    return launchEditor(asker.data(), services, editor, decal) ? decal : nullptr;
}

bool DecalEditor::launchEditor(QWidget* parent, const GuiServices& services, const Editor& editor,
                               const std::shared_ptr<DecalImage>& image)
{
    const QPointer<QWidget> asker(parent);
    UserPrompts&            prompts = services.prompts();
    while (true)
    {
        // Create Temp File.
        const QString                              suffix = temporaryFileSuffix(image->getName());
        TemporaryFiles* const                      files  = services.temporaryFiles();
        const std::optional<std::filesystem::path> file =
            files != nullptr ? files->createFile(temporaryFilePrefix(), suffix) : std::nullopt;
        if (!file.has_value())
        {
            showError(asker.data(), prompts, {createFileError(temporaryFilePrefix() + suffix)});
            return false;
        }

        const Result<void> exported = image->exportImage(*file);
        if (!exported.has_value())
        {
            const QString absolute = QtStrings::fromPath(FileNames::absoluteFile(*file));
            if (exported.error().code != ErrorCode::NOT_FOUND)
            {
                showError(asker.data(), prompts, {createFileError(absolute)});
                return false;
            }
            // The source is missing (DecalNotFoundDialog): looked for, then exported again.
            std::error_code ignored;
            std::filesystem::remove(*file, ignored);
            Preferences&                                     preferences = services.preferences();
            const std::optional<UserPrompts::OpenFileAnswer> found       = prompts.askDecalFile(
                asker.data(), QtStrings::fromUtf8(exported.error().message),
                preferences.getDefaultDirectory().value_or(std::filesystem::path()));
            if (!found.has_value() || found->files.empty())
            {
                return true;
            }
            image->setDecalFile(found->files.front());
            preferences.setDefaultDirectory(found->directory);
            continue;
        }

        image->setDecalFile(file);
        if (DecalFileWatcher* const watcher = services.decalFileWatcher(); watcher != nullptr)
        {
            watcher->watch(image, *file);
        }
        return startEditor(asker.data(), services, editor,
                           QtStrings::fromPath(FileNames::absoluteFile(*file)));
    }
}

bool DecalEditor::startEditor(QWidget* parent, const GuiServices& services, const Editor& editor,
                              const QString& file)
{
    ExternalLauncher* const launcher = services.externalLauncher();
    if (launcher == nullptr)
    {
        return true;
    }
    if (editor.useSystemEditor)
    {
        // Java: Desktop.edit(), else Desktop.open().
        if (!launcher->openUrl(QUrl::fromLocalFile(file)))
        {
            showError(parent, services.prompts(), {systemEditorError(), preferencesHelp()});
            return false;
        }
        return true;
    }
    // OpenRocket bug 63, fixed: started detached and never waited for (see the class comment).
    const QStringList tokens = EditorCommandLine::build(editor.commandLine, file);
    QTROCKET_ASSERT(!tokens.isEmpty());
    if (!launcher->startDetached(tokens.first(), tokens.mid(1)))
    {
        showError(parent, services.prompts(),
                  {commandError(tokens.join(QLatin1Char(' '))), preferencesHelp()});
        return false;
    }
    return true;
}

void DecalEditor::showError(QWidget* parent, UserPrompts& prompts, const QStringList& lines)
{
    // AppearancePanel.editButtonAction(): JOptionPane.showMessageDialog(parent, message, "",
    // ERROR_MESSAGE).
    prompts.showMessage(
        parent, {.severity = UserPrompts::Severity::ERROR, .title = QString(), .lines = lines});
}

QString DecalEditor::temporaryFileSuffix(std::string_view imageName)
{
    const std::size_t dot = imageName.rfind('.');
    if (dot == std::string_view::npos || dot == 0)
    {
        return QStringLiteral("tmp");
    }
    return QtStrings::fromUtf8(imageName.substr(dot));
}

QString DecalEditor::temporaryFilePrefix()
{
    return QStringLiteral("OR_graphics");
}

QString DecalEditor::createFileError(const QString& file)
{
    //: EditDecalHelper.createFileException
    return tr("Cannot create temporary file %1").arg(file);
}

QString DecalEditor::systemEditorError()
{
    //: EditDecalHelper.launchSystemEditorException
    return tr("Cannot launch system graphics editor");
}

QString DecalEditor::commandError(const QString& command)
{
    //: EditDecalHelper.launchCustomEditorException (MessageFormat: '' is one quote)
    return tr("Cannot launch graphics editor with command '%1'").arg(command);
}

QString DecalEditor::preferencesHelp()
{
    //: EditDecalHelper.editPreferencesHelp
    return tr("The editor used can be modified in the Preferences dialog.");
}

QString DecalEditor::title()
{
    //: EditDecalDialog.title
    return tr("Edit decal");
}

}  // namespace QtRocket::Gui
