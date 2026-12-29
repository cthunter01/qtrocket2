#pragma once

#include <filesystem>

#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"

class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
struct Error;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// What File > Save as (main/DocumentFileOperations) and File > Export as > RockSim
/// (main/RockSimExport) share of writing a design to a file the user chose, so that the two say
/// and do the same:
/// - the file the save chooser proposes (proposeFile(): DesignFileSaveAsFileChooser's
///   defaultFilename, swing gui/main/DesignFileSaveAsFileChooser.java:59-119, and
///   SaveFileChooser.setSelectedFile());
/// - the question before an existing file is replaced (confirmWrite(): FileHelper.confirmWrite());
/// - the message of a save that failed (showFailure());
/// - what a save warned of, or its errors with its warnings (showWarnings()).
/// The questions and messages go through UserPrompts, over the parent given; none of them stores
/// or writes anything. A question or a message runs the event loop, in which its window may close:
/// the caller looks before it goes on.
class DesignSaveFlow final
{
    Q_DECLARE_TR_FUNCTIONS(DesignSaveFlow)

public:
    DesignSaveFlow() = delete;

    /// Proposes in @p request the file of @p document (OpenRocketDocument::getFileNoExtension())
    /// with the extension @p extension forced (FileNames::forceExtension()): SaveFileChooser.
    /// setSelectedFile() takes it only when its name relative to the chooser's directory (the
    /// request's, or the user's home directory without one: SaveFileNames::chooserDirectory()) is
    /// a legal name (SaveFileNames::isProposable()), so only a file of that directory; then the
    /// request gets the file's directory (when the file is absolute) and its name. A request for
    /// a design without a file, or for another file, stays as it is. The request's directory is
    /// set before the call.
    static void proposeFile(UserPrompts::SaveFileRequest& request,
                            const OpenRocketDocument& document, const QString& extension);

    /// FileHelper.confirmWrite(@p file, @p parent): whether @p file may be written: it does not
    /// exist, or the user agrees to replace it (UserPrompts::askOverwrite() with its name).
    [[nodiscard]] static bool confirmWrite(UserPrompts& prompts, QWidget* parent,
                                           const std::filesystem::path& file);

    /// ERROR "Saving failed": "An I/O error occurred while saving:" and the message of @p error
    /// (BasicFrame's hard-coded texts of a save's IOException).
    static void showFailure(UserPrompts& prompts, QWidget* parent, const Error& error);

    /// Shows what the save of @p file warned of (@p warnings), or its errors (@p errors) with its
    /// warnings; nothing when there are none (decision U4 of Milestone 2). The texts are those of
    /// BasicFrame.saveRASAeroFile() (BasicFrame.java:1842-1864), the one save of OpenRocket's that
    /// shows them: "Warnings while saving file", "The following problems were encountered while
    /// saving '<name>'." and "Some design features may not have exported correctly.", then each
    /// warning; with errors "Errors/Warnings while saving file" and "<html>Please <b>correct the
    /// errors</b>.</html>".
    static void showWarnings(UserPrompts& prompts, QWidget* parent,
                             const std::filesystem::path& file, const QStringList& errors,
                             const QStringList& warnings);

    /// The texts of the messages of @p messages (a WarningSet or an ErrorSet), in order (each
    /// toString()).
    template <class Messages>
    [[nodiscard]] static QStringList messageTexts(const Messages& messages)
    {
        QStringList texts;
        for (const auto& message : messages)
        {
            texts.append(QtStrings::fromUtf8(message.toString()));
        }
        return texts;
    }
};

}  // namespace QtRocket::Gui
