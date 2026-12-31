#pragma once

#include <vector>

#include <QRegularExpression>
#include <QString>
#include <QStringView>
#include <Qt>
#include <QtSystemDetection>

namespace QtRocket::Gui
{

/// A text without the directories of a computer that name its user: "filesystem error: cannot
/// rename [/home/ann/Rockets/a.ork]" becomes "... [~/Rockets/a.ork]". For the bug report
/// (util/BugReportText), which is likely to be made public and whose error messages are free text.
/// QtRocket's own: OpenRocket's report gives the user's directories as they are.
///
/// Replaced, wherever they stand in the text:
/// - the home directory by "~", also inside a longer path (a backup of it holds the user's name as
///   well), and the temporary directory by "<temporary directory>", each as it is given and in its
///   canonical spelling (without symbolic links; on Windows with its short names and with the long
///   ones), the longest first: on Windows the temporary directory lies in the home directory;
/// - by "~" too, the home directory under another root, a path that ends like it with two names:
///   /home/ann for /var/home/ann, to which it can be a link, and D:\Users\ann, \Users\ann and
///   \\pc\C$\Users\ann for C:\Users\ann;
/// - by "~" too, the user's directory that the home directory lies in, /home/ann for the home
///   directory /home/ann/Apps/QtRocket.AppImage.home of a portable AppImage: up to the name behind
///   the first folder "home" or "Users". Where home directories lie one folder deeper than that
///   (/home/staff/ann), the folder is taken for it, and another user's becomes "~/bob";
/// - where paths begin with '/', the user's removable media, /run/media/<name> and /media/<name>,
///   by "<removable media>", <name> being the last one of those directories: Linux mounts a memory
///   stick there;
/// - on Windows the home directory's short name (C:\Users\ANNSMI~1), as far as the temporary
///   directory has it: the environment gives that one so when the user's name is long or has a
///   blank, and std::filesystem hands it on (Qt gives the long name).
///
/// Each in these spellings: with either separator, up to four of them at a time; percent-encoded
/// ("file:///C:/Users/Ann%20Smith"), the separators too; its accents composed or decomposed (macOS
/// gives both); in quotes or brackets; and in capitals or not on Windows and macOS, whose file
/// systems do not tell them apart.
///
/// A directory whose name only begins like the user's stays whole (/home/anna for /home/ann). A
/// blank ends a name, as in "cannot open /home/ann now", so that "/home/ann smith" becomes
/// "~ smith"; a letter does not, so that a text which goes on without a blank, as Chinese does,
/// keeps the directory. An empty directory, a root ("/", "C:/") and a relative one replace nothing.
/// Nor does anything when a directory has more than about 500 letters beyond ASCII, too many to
/// search for: no error is raised, as the internal error dialog needs this class.
///
/// NOT replaced, so that the user has to look at the report, among others:
/// - a file's own name; the name alone ("user ann"); a relative path ("ann/Rockets/a.ork");
/// - a directory outside those above, even when the user's name is in it: /data/ann, another
///   server's or another program's mount (/run/user/1000/gvfs/smb-share:server=nas,user=ann);
/// - another user's home directory, C:\Users\ann.CORP for C:\Users\ann too;
/// - a path that is not in its shortest form (/home/./ann, /home/bob/../ann), and a short name that
///   the temporary directory does not have;
/// - other notations: a letter escaped as \xC3\xB6, a blank as "\ " or "+", a text
///   percent-encoded twice (%252F).
///
/// A value; replaceIn() is a pure function of it and the text.
class PersonalPaths
{
public:
    /// The directories to replace, each with '/' or '\' between its parts.
    struct Directories
    {
        /// The user's home directory (QDir::homePath()).
        QString home;
        /// The temporary directory (QDir::tempPath()).
        QString temporary;
        /// The temporary directory as the C++ library names it (std::filesystem::
        /// temp_directory_path()): on Windows perhaps with the home directory's short name in it.
        /// Empty: as temporary.
        QString temporaryAsNamed{};
    };

    /// What stands in the place of the directories.
    static constexpr QStringView kHome           = u"~";
    static constexpr QStringView kTemporary      = u"<temporary directory>";
    static constexpr QStringView kRemovableMedia = u"<removable media>";

    /// Whether two file names may differ by capitals alone: not on Windows and macOS.
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    static constexpr Qt::CaseSensitivity kFileNames = Qt::CaseInsensitive;
#else
    static constexpr Qt::CaseSensitivity kFileNames = Qt::CaseSensitive;
#endif

    /// The replacement of @p directories, whose canonical spellings are looked up now (a directory
    /// that does not exist has none), with capitals told apart or not as @p fileNames says.
    explicit PersonalPaths(const Directories&  directories,
                           Qt::CaseSensitivity fileNames = kFileNames);

    /// The replacement of this computer's directories, as Qt and the C++ library name them now.
    [[nodiscard]] static PersonalPaths ofThisComputer();

    /// @p text with every one of the directories replaced (see the class comment). A lone surrogate
    /// in it is lost, or U+FFFD, as QString::toUtf8() has it.
    [[nodiscard]] QString replaceIn(const QString& text) const;

private:
    /// One spelling of a directory and what takes its place.
    struct Place
    {
        QString     directory;
        QStringView name;
    };

    /// Every spelling of @p directories, the longest first, each once.
    [[nodiscard]] static std::vector<Place> placesOf(const Directories& directories);

    /// Finds the directories: a group for each of m_names, in their order.
    QRegularExpression       m_expression;
    std::vector<QStringView> m_names;
};

}  // namespace QtRocket::Gui
