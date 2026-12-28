#include "QtRocket/gui/main/DesignSaveFlow.h"

#include <filesystem>
#include <optional>
#include <system_error>

#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/main/SaveFileNames.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

void DesignSaveFlow::proposeFile(UserPrompts::SaveFileRequest& request,
                                 const OpenRocketDocument& document, const QString& extension)
{
    const std::optional<std::filesystem::path> name = document.getFileNoExtension();
    if (!name.has_value())
    {
        return;
    }
    // SaveFileChooser.setSelectedFile(): the file is proposed only when its name relative to
    // the chooser's directory (the default directory, or the user's home directory) is a
    // legal name, so only a file of that directory; then JFileChooser.setSelectedFile() takes
    // the chooser to the file's directory.
    const std::filesystem::path proposed = FileNames::forceExtension(*name, extension);
    if (!SaveFileNames::isProposable(proposed, SaveFileNames::chooserDirectory(request.directory)))
    {
        return;
    }
    if (proposed.is_absolute())
    {
        request.directory = proposed.parent_path();
    }
    request.fileName = QtStrings::fromPath(proposed.filename());
}

bool DesignSaveFlow::confirmWrite(UserPrompts& prompts, QWidget* parent,
                                  const std::filesystem::path& file)
{
    // Java: File.exists(); a file that cannot be looked at does not exist.
    std::error_code error;
    return !std::filesystem::exists(file, error) ||
           prompts.askOverwrite(parent, QtStrings::fromPath(file.filename()));
}

void DesignSaveFlow::showFailure(UserPrompts& prompts, QWidget* parent, const Error& error)
{
    // BasicFrame's hard-coded texts of an IOException.
    prompts.showMessage(parent, {.severity = UserPrompts::Severity::ERROR,
                                 //: BasicFrame's text (not in messages.properties)
                                 .title = tr("Saving failed"),
                                 //: BasicFrame's text (not in messages.properties)
                                 .lines = {tr("An I/O error occurred while saving:"),
                                           QtStrings::fromUtf8(error.message)}});
}

void DesignSaveFlow::showWarnings(UserPrompts& prompts, QWidget* parent,
                                  const std::filesystem::path& file, const QStringList& errors,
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
    if (errors.isEmpty())
    {
        prompts.showWarnings(
            parent, {//: BasicFrame.WarningDialog.saving.title
                     .title    = tr("Warnings while saving file"),
                     .lines    = {first,
                                  //: BasicFrame.WarningDialog.saving.txt2
                                  tr("Some design features may not have exported correctly.")},
                     .warnings = warnings});
        return;
    }
    prompts.showErrorsAndWarnings(parent,
                                  {//: BasicFrame.ErrorWarningDialog.saving.title
                                   .title  = tr("Errors/Warnings while saving file"),
                                   .lines  = {first,
                                              //: BasicFrame.ErrorWarningDialog.txt1
                                              tr("<html>Please <b>correct the errors</b>.</html>")},
                                   .errors = errors,
                                   .warnings = warnings});
}

}  // namespace QtRocket::Gui
