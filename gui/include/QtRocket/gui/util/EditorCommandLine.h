#pragma once

#include <filesystem>
#include <optional>

#include <QString>
#include <QStringList>
#include <QtContainerFwd>

namespace QtRocket::Gui
{

/// The command line of the user's graphics editor (the decal editor preference "Command Line",
/// util/DecalEditor): how OpenRocket's EditDecalHelper makes the program and its arguments of the
/// command and the file (buildCustomEditorCommand(), splitCommand(), EditDecalHelper.java:274-354)
/// and how its GraphicsEditorChooser ("Select Graphics Editor Program", GraphicsEditorChooser.java)
/// writes a chosen program and where its file dialog starts.
///
/// The command is split into tokens (split()) at white space (Java's Character.isWhitespace())
/// outside quotes: a double or a single quote opens a quoted run that the same quote closes (the
/// other quote is an ordinary character in it), a backslash outside single quotes takes the next
/// character as it is (also a quote, a space or a backslash), and the quotes and escaping
/// backslashes themselves are dropped. "%%" in a token stands for the image's file: every "%%" of
/// every token is replaced by it, and when no token has one the file is added as the last
/// argument (build()). On macOS the program is started through "open -a" unless the command
/// begins with "open -a" itself (Java: SystemInfo.Platform.MAC_OS).
///
/// OpenRocket bug 103 (the user's decision of 2026-11-29): the chooser quotes a program's path
/// that holds a backslash (quoted()), so that a Windows path without a blank ("C:\GIMP\gimp.exe")
/// keeps its backslashes when split() reads the command back. Java's GraphicsEditorChooser writes
/// such a path unquoted, and as a backslash outside quotes escapes the next character, the command
/// gives the program "C:GIMPgimp.exe", which cannot be started.
///
/// Kept as Java (OpenRocket bugs found while porting, which CLAUDE.md lets stand, as they neither
/// crash nor lose a change): a backslash outside quotes escapes the next character, so that a
/// Windows path typed into the command without quotes loses its backslashes; an empty command
/// gives the file alone, which the editor then tries to start as the program; on macOS a command
/// of the file alone becomes "open -a <file>".
///
/// Platform-neutral: the platform is a parameter (currentPlatform() by default), so that every
/// platform's rule is tested on each.
class EditorCommandLine final
{
public:
    /// Java's SystemInfo.Platform.
    enum class Platform
    {
        WINDOWS,
        MAC_OS,
        UNIX,
    };

    EditorCommandLine() = delete;

    /// The platform QtRocket runs on.
    [[nodiscard]] static Platform currentPlatform() noexcept;

    /// EditDecalHelper.splitCommand(): the tokens of @p command (see the class comment); none for
    /// an empty one.
    [[nodiscard]] static QStringList split(const QString& command);

    /// EditDecalHelper.buildCustomEditorCommand(): the program and its arguments that start the
    /// editor of @p command on @p file (see the class comment). @p command is trimmed first (Java's
    /// String.trim(): the characters up to U+0020 at both ends); a command that is not empty but
    /// gives no token ("\"\"") is one token as it is. Empty only for an empty command and an empty
    /// file.
    [[nodiscard]] static QStringList build(const QString& command, const QString& file,
                                           Platform platform = currentPlatform());

    /// GraphicsEditorChooser.quoteIfNeeded(): @p path as it is when it has no space, no tab and
    /// no backslash, else in double quotes with each backslash and double quote escaped by a
    /// backslash, so that split() gives the path back. A backslash alone quotes the path too
    /// (OpenRocket bug 103: Java quotes a path for a space or a tab only).
    [[nodiscard]] static QString quoted(const QString& path);

    /// GraphicsEditorChooser.determineInitialDirectory(): where "Select Graphics Editor Program"
    /// starts: @p defaultDirectory (the preferences' default directory) when it is a directory,
    /// else the platform's programs ("/Applications" on macOS, the environment's ProgramFiles or
    /// "C:\Program Files" on Windows, "/usr/bin", or "/usr/local/bin" when there is no "/usr/bin",
    /// elsewhere) when that is a directory, else the user's home when it is one; else an empty
    /// path (the file dialog's own choice).
    [[nodiscard]] static std::filesystem::path chooserDirectory(
        const std::optional<std::filesystem::path>& defaultDirectory,
        Platform                                    platform = currentPlatform());
};

}  // namespace QtRocket::Gui
