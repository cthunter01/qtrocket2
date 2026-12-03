#include "QtRocket/gui/main/DecalExport.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <system_error>
#include <vector>

#include <QAction>
#include <QChar>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QtContainerFwd>
#include <QtTypes>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/ExportDecalSelectionDialog.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// @p window, which must not be null.
[[nodiscard]] MainWindow& windowOf(MainWindow* window)
{
    QTROCKET_ASSERT(window != nullptr);
    return *window;
}

/// Whether @p window went, or was closed (MainWindow::isClosed(): hidden, to be deleted), while a
/// question was open: then nothing more is asked or written.
[[nodiscard]] bool windowGone(const QPointer<MainWindow>& window)
{
    const MainWindow* const open = window.data();
    return open == nullptr || open->isClosed();
}

/// The preferences' default directory, or an empty path for the dialog's own choice.
[[nodiscard]] std::filesystem::path defaultDirectory(const Preferences& preferences)
{
    return preferences.getDefaultDirectory().value_or(std::filesystem::path());
}

/// Whether @p file exists (Java: File.exists()); one that cannot be looked at does not.
[[nodiscard]] bool fileExists(const std::filesystem::path& file)
{
    std::error_code error;
    return std::filesystem::exists(file, error);
}

/// A message of ExportDecalAction: JOptionPane.showMessageDialog(parent, @p line), INFORMATION
/// with JOptionPane's own title "Message".
[[nodiscard]] UserPrompts::Message informationMessage(const QString& line)
{
    return {.severity = UserPrompts::Severity::INFORMATION,
            //: OptionPane.messageDialogTitle (Swing's own text, not messages.properties)
            .title = DecalExport::tr("Message"),
            .lines = QStringList{line}};
}

/// ExportDecalAction.export(parent, decal, file): writes @p decal's bytes to @p file, looking for a
/// missing source first (DecalNotFoundDialog) and writing from the file found (OpenRocket bug 65);
/// whether it was written. A failure is shown over @p window.
[[nodiscard]] bool writeDecal(const QPointer<MainWindow>& window, const GuiServices& services,
                              const std::shared_ptr<DecalImage>& decal,
                              const std::filesystem::path&       file)
{
    QTROCKET_ASSERT(decal != nullptr);
    UserPrompts& prompts     = services.prompts();
    Preferences& preferences = services.preferences();
    while (true)
    {
        const Result<void> exported = decal->exportImage(file);
        if (exported.has_value())
        {
            return true;
        }
        if (exported.error().code != ErrorCode::NOT_FOUND)
        {
            // The IOException: JOptionPane.showMessageDialog(parent, message, "", ERROR_MESSAGE).
            prompts.showMessage(
                window.data(), {.severity = UserPrompts::Severity::ERROR,
                                .title    = QString(),
                                //: ExportDecalDialog.exception
                                .lines = QStringList{
                                    DecalExport::tr("Unable to write decal to file '%1'")
                                        .arg(QtStrings::fromPath(FileNames::absoluteFile(file)))}});
            return false;
        }
        // The DecalNotFoundException: DecalNotFoundDialog.showDialog(), which sets the file found
        // as the image's decal file and its directory as the default directory.
        const std::optional<UserPrompts::OpenFileAnswer> found =
            prompts.askDecalFile(window.data(), QtStrings::fromUtf8(exported.error().message),
                                 defaultDirectory(preferences));
        if (windowGone(window) || !found.has_value() || found->files.empty())
        {
            return false;
        }
        decal->setDecalFile(found->files.front());
        preferences.setDefaultDirectory(found->directory);
        // OpenRocket bug 65: the decal is written now, from the file found. Java's export()
        // returns false after the dialog and writes nothing.
    }
}

/// handleApproval() of one decal: the file asked for, then FileHelper.confirmWrite(), then
/// export().
void exportOne(const QPointer<MainWindow>& window, const GuiServices& services,
               const std::shared_ptr<DecalImage>& decal)
{
    UserPrompts& prompts     = services.prompts();
    Preferences& preferences = services.preferences();
    // SaveFileChooser.configureForTargets(): SINGLE_FILE, the decal's file name selected in the
    // default directory; the chooser's accept-all filter; its refusal of illegal names.
    UserPrompts::SaveFileRequest request;
    request.nameFilters        = QStringList{FileNames::allFilesFilter()};
    request.directory          = defaultDirectory(preferences);
    request.fileName           = ExportDecalSelectionDialog::fileNameOf(*decal);
    request.refuseIllegalNames = true;
    const std::optional<UserPrompts::SaveFileAnswer> answer =
        prompts.askSaveFile(window.data(), request);
    if (windowGone(window) || !answer.has_value())
    {
        return;
    }
    // The chooser's directory becomes the default directory before the overwrite question.
    preferences.setDefaultDirectory(answer->directory);
    if (fileExists(answer->file))
    {
        const bool overwrite =
            prompts.askOverwrite(window.data(), QtStrings::fromPath(answer->file.filename()));
        if (windowGone(window) || !overwrite)
        {
            return;
        }
    }
    static_cast<void>(writeDecal(window, services, decal, answer->file));
}

/// ExportDecalAction.ensureDirectory(): @p directory made when it does not exist; whether it is a
/// directory then, ExportDecalDialog.directory.required when it is not.
[[nodiscard]] bool ensureDirectory(const QPointer<MainWindow>& window, UserPrompts& prompts,
                                   const std::filesystem::path& directory)
{
    std::error_code error;
    if (!directory.empty() && !std::filesystem::exists(directory, error))
    {
        // Java: mkdirs(), the missing parents too.
        static_cast<void>(std::filesystem::create_directories(directory, error));
    }
    if (!directory.empty() && std::filesystem::is_directory(directory, error))
    {
        return true;
    }
    prompts.showMessage(window.data(),
                        //: ExportDecalDialog.directory.required
                        informationMessage(DecalExport::tr(
                            "Select or create a folder when exporting multiple decals.")));
    return false;
}

/// handleApproval() of several decals: the directory asked for, made when missing, then
/// exportMultiple() with an OverwritePrompter of this export.
void exportSeveral(const QPointer<MainWindow>& window, const GuiServices& services,
                   const std::vector<std::shared_ptr<DecalImage>>& decals)
{
    UserPrompts& prompts     = services.prompts();
    Preferences& preferences = services.preferences();
    // SaveFileChooser.configureForTargets(): DIRECTORY, in the default directory.
    UserPrompts::OpenFileRequest request;
    request.directory = defaultDirectory(preferences);
    request.selection = UserPrompts::OpenFileSelection::DIRECTORY;
    const std::optional<UserPrompts::OpenFileAnswer> answer =
        prompts.askOpenFiles(window.data(), request);
    if (windowGone(window) || !answer.has_value())
    {
        return;
    }
    // The directory chosen, else the one the chooser was in.
    const std::filesystem::path directory =
        answer->files.empty() ? answer->directory : answer->files.front();
    if (!ensureDirectory(window, prompts, directory) || windowGone(window))
    {
        return;
    }
    preferences.setDefaultDirectory(directory);

    QStringList fileNames;
    for (const std::shared_ptr<DecalImage>& decal : decals)
    {
        QTROCKET_ASSERT(decal != nullptr);
        fileNames.append(ExportDecalSelectionDialog::fileNameOf(*decal));
    }
    const QStringList targets      = DecalExport::targetFileNames(fileNames);
    bool              overwriteAll = false;
    for (qsizetype index = 0; index < targets.size(); ++index)
    {
        const std::filesystem::path file = directory / QtStrings::toPath(targets.at(index));
        // OverwritePrompter.canOverwrite().
        if (fileExists(file) && !overwriteAll)
        {
            const UserPrompts::OverwriteChoice choice =
                prompts.askOverwriteAll(window.data(), QtStrings::fromPath(file.filename()));
            if (windowGone(window) || choice == UserPrompts::OverwriteChoice::CANCEL)
            {
                return;
            }
            overwriteAll = choice == UserPrompts::OverwriteChoice::OVERWRITE_ALL;
        }
        if (!writeDecal(window, services, decals[static_cast<std::size_t>(index)], file))
        {
            return;
        }
    }
}

}  // namespace

DecalExport::DecalExport(const GuiServices& services, MainWindow* window)
  : QObject(window),
    m_services(services),
    m_window(&windowOf(window)),
    m_document(&m_window->document()),
    m_action(m_window->menus().exportDecalAction())
{
    QTROCKET_ASSERT(!m_action.isNull());
    // OpenRocket bug 64: the item follows every change of the design (class comment).
    m_documentChanged = m_document->documentChanged().connect(
        guarded([this] { updateEnabled(); }, QStringLiteral("Save decal images")));
    updateEnabled();
}

DecalExport::~DecalExport() = default;

DecalExport& DecalExport::install(MainWindow& window, const GuiServices& services)
{
    auto* exporter = makeChild<DecalExport>(&window, services);
    // BasicFrame: item.addActionListener(e -> exportDecalAction()).
    connect(window.menus().exportDecalAction(), &QAction::triggered, exporter,
            &DecalExport::exportLater);
    return *exporter;
}

void DecalExport::exportDecals(MainWindow& window, const GuiServices& services)
{
    // A window the WindowManager closed (hidden, still to be deleted) asks nothing, as its Help
    // items (WindowManager::showHelpDialog()).
    if (window.isClosed())
    {
        return;
    }
    UserPrompts&                                   prompts = services.prompts();
    const QPointer<MainWindow>                     alive(&window);
    const std::vector<std::shared_ptr<DecalImage>> exportable = window.document().getDecalList();
    if (exportable.empty())
    {
        prompts.showMessage(&window, ExportDecalSelectionDialog::selectionRequiredMessage());
        return;
    }
    const std::optional<std::vector<std::shared_ptr<DecalImage>>> selected =
        prompts.askExportDecals(&window, {.decals = exportable});
    if (windowGone(alive) || !selected.has_value() || selected->empty())
    {
        return;
    }
    if (selected->size() == 1)
    {
        exportOne(alive, services, selected->front());
        return;
    }
    exportSeveral(alive, services, *selected);
}

QStringList DecalExport::targetFileNames(const QStringList& fileNames)
{
    // Each name that no earlier decal of the export has keeps it; the names are compared case
    // folded (the class comment).
    std::set<QString> taken;
    QStringList       targets;
    std::vector<bool> numbered;
    targets.reserve(fileNames.size());
    numbered.reserve(static_cast<std::size_t>(fileNames.size()));
    for (const QString& name : fileNames)
    {
        const bool own = taken.insert(name.toCaseFolded()).second;
        targets.append(own ? name : QString());
        numbered.push_back(!own);
    }
    // Then each other one numbered: "<name> (<n>).<extension>", the smallest n that is free.
    for (qsizetype index = 0; index < fileNames.size(); ++index)
    {
        if (!numbered[static_cast<std::size_t>(index)])
        {
            continue;
        }
        const QString&  name      = fileNames.at(index);
        const qsizetype dot       = name.lastIndexOf(QChar(u'.'));
        const QString   stem      = dot > 0 ? name.left(dot) : name;
        const QString   extension = dot > 0 ? name.mid(dot) : QString();
        for (int number = 1;; ++number)
        {
            const QString candidate =
                stem + QStringLiteral(" (") + QString::number(number) + QChar(u')') + extension;
            if (taken.insert(candidate.toCaseFolded()).second)
            {
                targets[index] = candidate;
                break;
            }
        }
    }
    return targets;
}

void DecalExport::exportLater()
{
    // The modal questions run after the menu that triggered the item has closed; this object is
    // the timer's context, so that nothing runs once the window went (and exportDecals() asks
    // nothing over a window closed meanwhile, hidden and still to be deleted). The call is given
    // copies: the window may close, and this object go, while its questions are open.
    QTimer::singleShot(
        0, this,
        guarded([window = m_window, services = m_services] { exportDecals(*window, services); },
                QStringLiteral("Save decal images")));
}

void DecalExport::updateEnabled() const
{
    if (QAction* const action = m_action.data(); action != nullptr)
    {
        action->setEnabled(m_document->getDecalImageCount() > 0);
    }
}

}  // namespace QtRocket::Gui
