#include "QtRocket/gui/main/DocumentFileOperations.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <QAction>
#include <QChar>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/OpenRocketSaver.h"
#include "QtRocket/file/openrocket/OrkWriter.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/SaveFileNames.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/WaitCursor.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui
{

namespace
{

/// Whether @p first and @p second are the same file: the same file of the file system when
/// both exist, else the same absolute path.
[[nodiscard]] bool isSameFile(const std::filesystem::path& first,
                              const std::filesystem::path& second)
{
    std::error_code error;
    if (std::filesystem::equivalent(first, second, error))
    {
        return true;
    }
    return FileNames::absoluteFile(first).lexically_normal() ==
           FileNames::absoluteFile(second).lexically_normal();
}

/// Whether @p file exists (Java: File.exists()).
[[nodiscard]] bool fileExists(const std::filesystem::path& file)
{
    std::error_code error;
    return std::filesystem::exists(file, error);
}

/// The texts of the messages of @p messages, in order (each toString()).
template <class Messages>
[[nodiscard]] QStringList messageTexts(const Messages& messages)
{
    QStringList texts;
    for (const auto& message : messages)
    {
        texts.append(QtStrings::fromUtf8(message.toString()));
    }
    return texts;
}

/// Shows @p window (back from minimized) and makes it the active window.
void activate(MainWindow& window)
{
    if (window.isMinimized())
    {
        window.setWindowState(window.windowState() & ~Qt::WindowMinimized);
    }
    window.show();
    window.raise();
    window.activateWindow();
}

/// The extension of OpenRocket's design files.
[[nodiscard]] QString orkExtension()
{
    return QStringLiteral("ork");
}

/// Commits the edits still being typed in the configuration dialog (the application's one,
/// ComponentConfigDialog) before a save: a menu item or a key may leave them pending (a field
/// keeps its focus while the macOS menu bar is used), where Java's field commits on its focus
/// loss before the action.
void commitConfigDialog()
{
    static_cast<void>(ComponentConfigDialog::commitPendingEdits());
}

}  // namespace

DocumentFileOperations::DocumentFileOperations(WindowManager& windows, const GuiServices& services,
                                               QObject* parent)
  : QObject(parent), m_windows(&windows), m_services(services)
{
    // The Save of BasicFrame.closeAction()'s question.
    windows.setSaveHook([this](MainWindow& window) { return save(window); });
    connect(&windows, &WindowManager::menusCreated, this,
            guarded([this](MainMenus* menus, MainWindow* window) { connectMenus(*menus, window); },
                    QStringLiteral("File menus")));
    for (MainWindow* const window : windows.windows())
    {
        connectMenus(window->menus(), window);
    }
    if (MainMenus* const menus = windows.noWindowMenus(); menus != nullptr)
    {
        connectMenus(*menus, nullptr);
    }
}

DocumentFileOperations::~DocumentFileOperations()
{
    m_windows->setSaveHook({});
}

QString DocumentFileOperations::openRocketDesignFilter()
{
    // FileHelper.OPENROCKET_DESIGN_FILTER (".ork", ".ork.gz"), its patterns spelled out.
    //: FileHelper.OPENROCKET_DESIGN_FILTER
    return tr("OpenRocket designs") + QStringLiteral(" (*.ork *.ork.gz)");
}

QString DocumentFileOperations::allFilesFilter()
{
    // Swing's accept-all filter (FileChooser.acceptAllFileFilterText).
    return FileNames::allFilesFilter();
}

QStringList DocumentFileOperations::openFilters()
{
    // BasicFrame.openAction(parent, OPENROCKET_DESIGN_FILTER) (BasicFrame.java:1465-1500):
    // JFileChooser lists its accept-all filter first, then the filters added, ALL_DESIGNS_FILTER
    // and the action's own, which is chosen (openAction()).
    return {allFilesFilter(), FileNames::allDesignsFilter(), openRocketDesignFilter()};
}

QStringList DocumentFileOperations::rockSimImportFilters()
{
    // BasicFrame.importRockSimAction(): openAction(parent, ROCKSIM_DESIGN_FILTER)
    // (BasicFrame.java:1507-1510), the same chooser with the RockSim designs in the place of
    // OpenRocket's.
    return {allFilesFilter(), FileNames::allDesignsFilter(), FileNames::rockSimDesignFilter()};
}

bool DocumentFileOperations::hasSimulatedData(const OpenRocketDocument& document)
{
    // StorageOptionChooser.verifyStorageOptions(); getStatus() works the status out, as in Java.
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        const Simulation::Status status = simulation->getStatus();
        if (status == Simulation::Status::NOT_SIMULATED || status == Simulation::Status::EXTERNAL)
        {
            continue;
        }
        const std::shared_ptr<FlightData>& data = simulation->getSimulatedData();
        if (data == nullptr)
        {
            continue;
        }
        for (std::size_t branch = 0; branch < data->getBranchCount(); ++branch)
        {
            if (data->getBranch(branch).getLength() > 0)
            {
                return true;
            }
        }
    }
    return false;
}

std::optional<std::vector<std::byte>> DocumentFileOperations::previewImage(MainWindow& window)
{
    // BasicFrame.generatePreviewImage(): none without a rocket panel; the view the preference
    // names and the size are createFilePreviewPng()'s.
    RocketPanel* const panel = window.componentRocketPanel();
    if (panel == nullptr)
    {
        return std::nullopt;
    }
    // OpenRocket bug 94: a decal image saved under the preview's name made OpenRocket write two
    // entries "preview.png", and its save failed ("duplicate entry: preview.png"; ZipWriter
    // refuses the second too). Such a design is saved without a preview.
    if (isPreviewNameTaken(window.document()))
    {
        return std::nullopt;
    }
    return panel->createFilePreviewPng();
}

bool DocumentFileOperations::isPreviewNameTaken(const OpenRocketDocument& document)
{
    // The names GeneralRocketSaver gives the decal images' entries.
    return std::ranges::any_of(
        OpenRocketSaver::decalImageNames(document.getRocket()), [](const std::string& name) {
            std::size_t dropped = 0;
            return OrkWriter::decalImageName(name, dropped) == kPreviewEntryName;
        });
}

void DocumentFileOperations::connectMenus(MainMenus& menus, MainWindow* window)
{
    connect(menus.openAction(), &QAction::triggered, this,
            guarded([this, window] { openAction(window); }, QStringLiteral("Open")));
    menus.openAction()->setEnabled(true);
    // BasicFrame.addFileCreateAndOpenMenuItems(): Import > RockSim, in the menus of no window too.
    connect(
        menus.importRockSimAction(), &QAction::triggered, this,
        guarded([this, window] { importRockSimAction(window); }, QStringLiteral("Import RockSim")));
    menus.importRockSimAction()->setEnabled(true);
    if (window == nullptr)
    {
        return;
    }
    connect(menus.saveAction(), &QAction::triggered, this,
            guarded([this, window] { static_cast<void>(save(*window)); }, QStringLiteral("Save")));
    menus.saveAction()->setEnabled(true);
    connect(
        menus.saveAsAction(), &QAction::triggered, this,
        guarded([this, window] { static_cast<void>(saveAs(*window)); }, QStringLiteral("Save as")));
    menus.saveAsAction()->setEnabled(true);
    // BasicFrame: ComponentConfigDialog.showDialog(BasicFrame.this, document, rocket).
    connect(menus.propertiesAction(), &QAction::triggered, window,
            guarded([window] { window->requestConfigDialog(window->document().getRocket()); },
                    QStringLiteral("Properties")));
    menus.propertiesAction()->setEnabled(true);
}

void DocumentFileOperations::openAction(MainWindow* origin)
{
    askAndOpen(origin, openFilters(), openRocketDesignFilter());
}

void DocumentFileOperations::importRockSimAction(MainWindow* origin)
{
    askAndOpen(origin, rockSimImportFilters(), FileNames::rockSimDesignFilter());
}

void DocumentFileOperations::askAndOpen(MainWindow* origin, const QStringList& filters,
                                        const QString& chosenFilter)
{
    // BasicFrame.openAction(parent, filter).
    const QPointer<MainWindow>   alive(origin);
    Preferences&                 preferences = m_services.preferences();
    UserPrompts::OpenFileRequest request;
    request.nameFilters        = filters;
    request.selectedNameFilter = chosenFilter;
    request.directory     = preferences.getDefaultDirectory().value_or(std::filesystem::path());
    request.multipleFiles = true;
    const std::optional<UserPrompts::OpenFileAnswer> answer =
        m_services.prompts().askOpenFiles(origin, request);
    if (!answer.has_value())
    {
        return;
    }
    preferences.setDefaultDirectory(answer->directory);
    for (const std::filesystem::path& file : answer->files)
    {
        static_cast<void>(open(file, alive.data()));
    }
}

MainWindow* DocumentFileOperations::open(const std::filesystem::path& file, MainWindow* origin)
{
    const QPointer<MainWindow>  alive(origin);
    const std::filesystem::path absolute = FileNames::absoluteFile(file);
    // Decision U4: a file open in a window already is shown there (OpenRocket opens it again).
    if (MainWindow* const window = findWindowOfFile(absolute); window != nullptr)
    {
        activate(*window);
        Q_EMIT designFileOpened(QtStrings::fromPath(absolute));
        return window;
    }
    std::unique_ptr<OpenRocketDocument> document =
        load(absolute, QtStrings::fromPath(file.filename()), origin, false);
    if (document == nullptr)
    {
        return nullptr;
    }
    // OpenFileWorker.
    document->setFile(absolute);
    document->setSaved(true);
    MainWindow& window = m_windows->addDocument(std::move(document), alive.data());
    Q_EMIT designFileOpened(QtStrings::fromPath(absolute));
    return &window;
}

bool DocumentFileOperations::openFiles(const std::vector<std::filesystem::path>& files,
                                       MainWindow*                               origin)
{
    const QPointer<MainWindow> alive(origin);
    bool                       opened = false;
    for (const std::filesystem::path& file : files)
    {
        if (open(file, alive.data()) != nullptr)
        {
            opened = true;
        }
    }
    return opened;
}

MainWindow* DocumentFileOperations::openExample(const std::filesystem::path& file,
                                                MainWindow*                  origin)
{
    const QPointer<MainWindow>          alive(origin);
    std::unique_ptr<OpenRocketDocument> document =
        load(file, QtStrings::fromPath(file.filename()), origin, true);
    if (document == nullptr)
    {
        return nullptr;
    }
    // OpenFileWorker(URL): no file, saved.
    document->setFile(std::nullopt);
    document->setSaved(true);
    MainWindow& window = m_windows->addDocument(std::move(document), alive.data());
    // SwingUtilities.invokeLater(() -> ComponentConfigDialog.showDialog(frame, doc,
    // doc.getRocket())); dropped when the window is closed first.
    QTimer::singleShot(
        std::chrono::milliseconds(0), &window,
        guarded([&window] { window.requestConfigDialog(window.document().getRocket()); },
                QStringLiteral("Example design")));
    return &window;
}

bool DocumentFileOperations::save(MainWindow& window)
{
    const QPointer<MainWindow> alive(&window);
    commitConfigDialog();
    OpenRocketDocument& document = window.document();
    document.fireDocumentSavingEvent(DocumentChangeEvent{});
    if (alive.isNull())
    {
        return false;
    }
    const std::optional<std::filesystem::path> file = document.getFile();
    const StorageOptions::FileType type = document.getDefaultStorageOptions().getFileType();
    if (!file.has_value() || type == StorageOptions::FileType::ROCKSIM ||
        type == StorageOptions::FileType::RASAERO)
    {
        return saveAs(window);
    }
    return saveAsOpenRocket(window, *file);
}

bool DocumentFileOperations::saveAs(MainWindow& window)
{
    const QPointer<MainWindow> alive(&window);
    commitConfigDialog();
    if (alive.isNull())
    {
        return false;
    }
    showSaveDesignInfoDialog(window);
    if (alive.isNull())
    {
        return false;
    }
    std::optional<std::filesystem::path> file = askSaveAsFile(window);
    if (!file.has_value() || alive.isNull())
    {
        return false;
    }
    *file = FileNames::forceExtension(*file, orkExtension());
    // FileHelper.confirmWrite().
    if (fileExists(*file) &&
        (!m_services.prompts().askOverwrite(&window, QtStrings::fromPath(file->filename())) ||
         alive.isNull()))
    {
        return false;
    }
    if (!saveAsOpenRocket(window, *file))
    {
        return false;
    }
    Q_EMIT designFileSavedAs(QtStrings::fromPath(FileNames::absoluteFile(*file)));
    return true;
}

MainWindow* DocumentFileOperations::findWindowOfFile(const std::filesystem::path& file) const
{
    for (MainWindow* const window : m_windows->windows())
    {
        const std::optional<std::filesystem::path>& windowFile = window->document().getFile();
        if (windowFile.has_value() && isSameFile(*windowFile, file))
        {
            return window;
        }
    }
    return nullptr;
}

std::unique_ptr<OpenRocketDocument> DocumentFileOperations::load(const std::filesystem::path& file,
                                                                 const QString& displayName,
                                                                 MainWindow* parent, bool asBytes)
{
    UserPrompts& prompts = m_services.prompts();
    // BasicFrame.open(): the hard-coded texts of its errors.
    if (!FileNames::canOpenForReading(file))
    {
        prompts.showMessage(parent, {.severity = UserPrompts::Severity::ERROR,
                                     //: BasicFrame's text (not in messages.properties)
                                     .title = tr("Error opening file"),
                                     //: BasicFrame's text (not in messages.properties)
                                     .lines = {tr("File not found: %1").arg(displayName)}});
        return nullptr;
    }
    Result<LoadedDocument> loaded = [this, &file, asBytes] -> Result<LoadedDocument> {
        const WaitCursor          wait;
        const GeneralRocketLoader loader(m_services.loadingContext());
        if (!asBytes)
        {
            return loader.load(file);
        }
        // GeneralRocketLoader(URL): the bytes, without a directory of the design.
        Result<std::vector<std::byte>> bytes = readFile(file, GeneralRocketLoader::kMaxFileBytes);
        if (!bytes.has_value())
        {
            return std::unexpected(bytes.error());
        }
        return loader.load(std::move(*bytes));
    }();
    if (!loaded.has_value())
    {
        prompts.showMessage(
            parent,
            {.severity = UserPrompts::Severity::ERROR,
             //: BasicFrame's text (not in messages.properties)
             .title = tr("Error opening file"),
             //: BasicFrame's text (not in messages.properties)
             .lines = {tr("Unable to open file '%1': %2")
                           .arg(displayName, QtStrings::fromUtf8(loaded.error().message))}});
        return nullptr;
    }
    if (!loaded->warnings.empty())
    {
        prompts.showWarnings(parent,
                             {//: BasicFrame.WarningDialog.title
                              .title = tr("Warnings while opening file"),
                              .lines =
                                  {//: BasicFrame.WarningDialog.txt1
                                   tr("The following problems were encountered while opening") +
                                       QChar(u' ') + displayName + QChar(u'.'),
                                   //: BasicFrame.WarningDialog.txt2
                                   tr("Some design features may not have been loaded correctly.")},
                              .warnings = messageTexts(loaded->warnings)});
    }
    return std::move(loaded->document);
}

bool DocumentFileOperations::saveAsOpenRocket(MainWindow&                  window,
                                              const std::filesystem::path& target)
{
    const QPointer<MainWindow>  alive(&window);
    const std::filesystem::path file = FileNames::forceExtension(target, orkExtension());
    if (!verifyStorageOptions(window) || alive.isNull())
    {
        return false;
    }
    OpenRocketDocument& document = window.document();
    // Generate file preview image: the design view's image of the view FilePreviewViewType names
    // (the 2D figure, or the 3D view's frame with its overlay while that view shows), or none.
    std::optional<std::vector<std::byte>> preview = previewImage(window);
    // OpenRocket bug (to be numbered): Save as sets the file type to OPENROCKET before a save
    // that can fail. BasicFrame.java:2234 sets the type OPENROCKET on the document's own options
    // before the save: after a failed Save as of a design opened from a RockSim file (the type
    // ROCKSIM) the type stayed OPENROCKET, and the next Save wrote "<name>.rkt.ork" beside the
    // RockSim file without a file question (save() asks only for a design without a file or of
    // the types ROCKSIM and RASAERO). The save takes a copy of the document's options instead,
    // made once the storage options are settled, with the preview and the type OPENROCKET, the
    // same copy at every retry; the document's own options get the type only after the save
    // succeeded, and no preview (GeneralRocketSaver clears only the options it was given).
    // The copy is made before the document's own preview is removed: GCC's -O3
    // -Wmaybe-uninitialized (ci-gcc) takes the copy of an optional that was reset just before it
    // for a read of the vector the reset destroyed.
    StorageOptions& ownOptions = document.getDefaultStorageOptions();
    StorageOptions  options    = ownOptions;
    ownOptions.clearPreviewImage();
    options.setPreviewImage(std::move(preview));
    options.setFileType(StorageOptions::FileType::OPENROCKET);

    UserPrompts&       prompts = m_services.prompts();
    GeneralRocketSaver saver(m_services.preferences());
    while (true)
    {
        const Result<void> saved = [&saver, &file, &document, &options] {
            const WaitCursor wait;
            return saver.save(file, document, options);
        }();
        if (saved.has_value())
        {
            ownOptions.setFileType(StorageOptions::FileType::OPENROCKET);
            document.setFile(file);
            document.setSaved(true);
            window.refreshTitle();
            showSaveWarnings(window, file, messageTexts(saver.getErrors()),
                             messageTexts(saver.getWarnings()));
            return true;
        }
        const std::shared_ptr<DecalImage> decal = saver.getMissingDecal();
        if (saved.error().code != ErrorCode::NOT_FOUND || decal == nullptr)
        {
            // BasicFrame's hard-coded texts of an IOException.
            prompts.showMessage(&window, {.severity = UserPrompts::Severity::ERROR,
                                          //: BasicFrame's text (not in messages.properties)
                                          .title = tr("Saving failed"),
                                          //: BasicFrame's text (not in messages.properties)
                                          .lines = {tr("An I/O error occurred while saving:"),
                                                    QtStrings::fromUtf8(saved.error().message)}});
            return false;
        }
        // The DecalNotFoundException: the user looks for the image's source file, or the image
        // is left out of the next save; then the save is tried again.
        Preferences&                                     preferences = m_services.preferences();
        const std::optional<UserPrompts::OpenFileAnswer> found       = prompts.askDecalFile(
            &window, QtStrings::fromUtf8(saved.error().message),
            preferences.getDefaultDirectory().value_or(std::filesystem::path()));
        if (alive.isNull())
        {
            return false;
        }
        if (found.has_value())
        {
            decal->setDecalFile(found->files.front());
            preferences.setDefaultDirectory(found->directory);
        }
        else
        {
            decal->setIgnored(true);
        }
    }
}

bool DocumentFileOperations::verifyStorageOptions(MainWindow& window)
{
    StorageOptions& options = window.document().getDefaultStorageOptions();
    if (options.isExplicitlySet() || !hasSimulatedData(window.document()))
    {
        // Set by the user, or no simulated data to store.
        return true;
    }
    const QPointer<MainWindow> alive(&window);
    const std::optional<bool>  saveSimulationData =
        m_services.prompts().askStorageOptions(&window, options.getSaveSimulationData());
    if (!saveSimulationData.has_value() || alive.isNull())
    {
        return false;
    }
    // StorageOptionChooser.storeOptions().
    options.setSaveSimulationData(*saveSimulationData);
    options.setExplicitlySet(true);
    return true;
}

void DocumentFileOperations::showSaveDesignInfoDialog(MainWindow& window)
{
    if (!m_services.preferences().isShowSaveRocketInfo())
    {
        return;
    }
    // "Select the rocket in the component tree to indicate to users that they can edit the
    // rocket info by editing the rocket".
    if (DesignPanel* const panel = window.componentDesignPanel(); panel != nullptr)
    {
        panel->selection().setSelectedComponent(window.document().getRocket());
        // An open configuration dialog follows the selection: Java's listener shows the rocket's
        // at once, before the modal dialog, which then stands above it. The change came from no
        // event of the rocket, so the reopen the panel queued is done now.
        panel->reopenPendingConfigDialog();
    }
    // BasicFrame.saveAsAction() goes on to the file chooser however the dialog closes (the
    // user's decision R3-3).
    m_services.prompts().editDesignInformation(&window, m_services, window.document());
}

std::optional<std::filesystem::path> DocumentFileOperations::askSaveAsFile(MainWindow& window)
{
    // DesignFileSaveAsFileChooser.build(document, OPENROCKET).
    OpenRocketDocument&          document    = window.document();
    Preferences&                 preferences = m_services.preferences();
    UserPrompts::SaveFileRequest request;
    //: saveAs.openrocket.title
    request.title       = tr("Save as OpenRocket ork file");
    request.nameFilters = {openRocketDesignFilter()};
    request.directory   = preferences.getDefaultDirectory().value_or(std::filesystem::path());
    // SaveFileChooser.approveSelection(): a name with an illegal character is refused.
    request.refuseIllegalNames = true;
    if (const std::optional<std::filesystem::path> name = document.getFileNoExtension();
        name.has_value())
    {
        // SaveFileChooser.setSelectedFile(): the file is proposed only when its name relative to
        // the chooser's directory (the default directory, or the user's home directory) is a
        // legal name, so only a file of that directory; then JFileChooser.setSelectedFile() takes
        // the chooser to the file's directory.
        const std::filesystem::path proposed = FileNames::forceExtension(*name, orkExtension());
        if (SaveFileNames::isProposable(proposed,
                                        SaveFileNames::chooserDirectory(request.directory)))
        {
            if (proposed.is_absolute())
            {
                request.directory = proposed.parent_path();
            }
            request.fileName = QtStrings::fromPath(proposed.filename());
        }
    }
    StorageOptions& options = document.getDefaultStorageOptions();
    if (hasSimulatedData(document))
    {
        request.saveSimulationData = options.getSaveSimulationData();
    }
    const QPointer<MainWindow>                       alive(&window);
    const std::optional<UserPrompts::SaveFileAnswer> answer =
        m_services.prompts().askSaveFile(&window, request);
    if (!answer.has_value() || alive.isNull())
    {
        return std::nullopt;
    }
    // StorageOptionChooser.storeOptions(), then the chooser's directory.
    if (answer->saveSimulationData.has_value())
    {
        options.setSaveSimulationData(*answer->saveSimulationData);
    }
    options.setExplicitlySet(true);
    preferences.setDefaultDirectory(answer->directory);
    return answer->file;
}

void DocumentFileOperations::showSaveWarnings(MainWindow& window, const std::filesystem::path& file,
                                              const QStringList& errors,
                                              const QStringList& warnings)
{
    if (errors.isEmpty() && warnings.isEmpty())
    {
        return;
    }
    // BasicFrame.saveRASAeroFile()'s messages (decision U4).
    const QString first =
        //: BasicFrame.WarningDialog.saving.txt1
        tr("The following problems were encountered while saving") + QStringLiteral(" '") +
        QtStrings::fromPath(file.filename()) + QStringLiteral("'.");
    UserPrompts& prompts = m_services.prompts();
    if (errors.isEmpty())
    {
        prompts.showWarnings(
            &window,
            {//: BasicFrame.WarningDialog.saving.title
             .title    = tr("Warnings while saving file"),
             .lines    = {first,
                          //: BasicFrame.WarningDialog.saving.txt2
                          tr("Some design features may not have exported correctly.")},
             .warnings = warnings});
        return;
    }
    prompts.showErrorsAndWarnings(&window,
                                  {//: BasicFrame.ErrorWarningDialog.saving.title
                                   .title  = tr("Errors/Warnings while saving file"),
                                   .lines  = {first,
                                              //: BasicFrame.ErrorWarningDialog.txt1
                                              tr("<html>Please <b>correct the errors</b>.</html>")},
                                   .errors = errors,
                                   .warnings = warnings});
}

}  // namespace QtRocket::Gui
