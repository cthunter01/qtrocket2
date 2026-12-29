#include "QtRocket/gui/main/RockSimExport.h"

#include <filesystem>
#include <optional>

#include <QPointer>
#include <QString>
#include <QStringList>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/main/DesignSaveFlow.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/WaitCursor.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The extension of RockSim's design files.
[[nodiscard]] QString rktExtension()
{
    return QStringLiteral("rkt");
}

/// Whether @p window went, or was closed (MainWindow::isClosed(): hidden, to be deleted), while a
/// question was open: then nothing more is asked, stored or written.
[[nodiscard]] bool windowGone(const QPointer<MainWindow>& window)
{
    const MainWindow* const open = window.data();
    return open == nullptr || open->isClosed();
}

/// Steps b to d of RockSimExport::exportDesign(): the file asked for with @p request over
/// @p window, the dialog's directory made the default directory, the extension forced and the
/// replacement of an existing file confirmed; nullopt when the user gave no file, or the window
/// went.
[[nodiscard]] std::optional<std::filesystem::path> askFile(
    const QPointer<MainWindow>& window, const GuiServices& services,
    const UserPrompts::SaveFileRequest& request)
{
    UserPrompts&                                     prompts = services.prompts();
    const std::optional<UserPrompts::SaveFileAnswer> answer =
        prompts.askSaveFile(window.data(), request);
    if (windowGone(window) || !answer.has_value())
    {
        return std::nullopt;
    }
    // openFileSaveAsDialog(): Application.getPreferences().setDefaultDirectory(
    // chooser.getCurrentDirectory()) (BasicFrame.java:1740), before the overwrite question.
    services.preferences().setDefaultDirectory(answer->directory);
    // FileHelper.forceExtension(file, "rkt"), then FileHelper.confirmWrite().
    std::filesystem::path file = FileNames::forceExtension(answer->file, rktExtension());
    if (!DesignSaveFlow::confirmWrite(prompts, window.data(), file) || windowGone(window))
    {
        return std::nullopt;
    }
    return file;
}

/// Step e of RockSimExport::exportDesign(): whether the design is exported although the format
/// does not support all features (saveAsRockSim(), BasicFrame.java:1902-1928).
[[nodiscard]] bool acceptsFormat(const QPointer<MainWindow>& window, const GuiServices& services)
{
    Preferences& preferences = services.preferences();
    if (!preferences.getShowRocksimFormatWarning())
    {
        return true;
    }
    const UserPrompts::RockSimExportAnswer answer =
        services.prompts().askRockSimExport(window.data());
    // OpenRocket bug 222: Cancel on the RockSim format warning does not cancel the export
    // (BasicFrame.java:1926 compares with 1; Cancel is 2 and a closed dialog -1).
    if (windowGone(window) || !answer.exportDesign)
    {
        return false;
    }
    // OpenRocket bug 223: 'Do not show this dialog again' is stored at the click, not with the
    // answer (BasicFrame.java:1906-1913).
    if (answer.doNotAskAgain)
    {
        preferences.setShowRocksimFormatWarning(false);
    }
    return true;
}

}  // namespace

void RockSimExport::exportDesign(MainWindow& window, const GuiServices& services)
{
    // A window the WindowManager closed (hidden, still to be deleted) asks nothing, as
    // SvgExport::exportParts().
    if (window.isClosed())
    {
        return;
    }
    UserPrompts&               prompts     = services.prompts();
    const Preferences&         preferences = services.preferences();
    const QPointer<MainWindow> alive(&window);

    // a. As a Save: a field may keep its focus, and its edit, while a menu is used.
    static_cast<void>(ComponentConfigDialog::commitPendingEdits());
    if (windowGone(alive))
    {
        return;
    }

    // b to d. DesignFileSaveAsFileChooser.build(document, ROCKSIM): a SaveFileChooser, whose
    // accept-all filter is off, with the one filter and no accessory.
    OpenRocketDocument&          document = window.document();
    UserPrompts::SaveFileRequest request;
    //: saveAs.rocksim.title
    request.title       = tr("Export as RockSim rkt file");
    request.nameFilters = QStringList{FileNames::rockSimDesignFilter()};
    request.directory   = preferences.getDefaultDirectory().value_or(std::filesystem::path());
    request.refuseIllegalNames = true;
    DesignSaveFlow::proposeFile(request, document, rktExtension());
    const std::optional<std::filesystem::path> file = askFile(alive, services, request);

    // e. saveAsRockSim(): the warning of the format, then the save.
    if (!file.has_value() || !acceptsFormat(alive, services))
    {
        return;
    }

    // f. saveRockSimFile() with new StorageOptions() of the type ROCKSIM: the document's own
    // options say what its next Save writes and stay as they are, and so do its file and its
    // saved flag ("Do not update the save state of the document.").
    StorageOptions options;
    options.setFileType(StorageOptions::FileType::ROCKSIM);
    GeneralRocketSaver saver(preferences);
    const Result<void> saved = [&saver, &file, &document, &options] {
        const WaitCursor wait;
        return saver.save(*file, document, options);
    }();

    // g. OpenRocket bug 224: A failed RockSim export says nothing, and the saver's warnings are
    // never shown (saveRockSimFile() returns false for an IOException, BasicFrame.java:1941-1956,
    // and reads neither the saver's warnings nor its errors).
    if (!saved.has_value())
    {
        DesignSaveFlow::showFailure(prompts, &window, saved.error());
        return;
    }
    DesignSaveFlow::showWarnings(prompts, &window, *file,
                                 DesignSaveFlow::messageTexts(saver.getErrors()),
                                 DesignSaveFlow::messageTexts(saver.getWarnings()));
}

}  // namespace QtRocket::Gui
