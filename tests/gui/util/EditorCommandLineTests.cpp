// The command line of the decal editor's "Command Line" editor (util/EditorCommandLine), against
// what OpenRocket's EditDecalHelper.buildCustomEditorCommand() and splitCommand() and its
// GraphicsEditorChooser.quoteIfNeeded() give: the probe tools/openrocket-probes/decal-editor
// ("== command lines", "== chooser quoting"), whose lines the table below holds.

#include "QtRocket/gui/util/EditorCommandLine.h"

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <QDir>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>
#include <QtEnvironmentVariables>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "TestTempDir.h"

namespace QtRocket::Gui
{

namespace
{

using EditorCommandLineTest = Gui::Test::GuiTest;
using Platform              = EditorCommandLine::Platform;

/// One command of the probe: the command and the file, then what splitCommand() and
/// buildCustomEditorCommand() gave on Linux and on macOS (Windows gives Linux's), each token in
/// <>, as the probe prints them.
struct CommandRow
{
    std::u16string_view command;
    std::u16string_view file;
    std::u16string_view split;
    std::u16string_view onUnix;
    std::u16string_view onMacos;
};

// The probe's "== command lines", row by row (its escapes \uXXXX written as C++ escapes, a control
// character's as \xHH). Among them, kept as Java: a backslash outside quotes escapes the next
// character ("C:\GIMP\gimp.exe" gives "C:GIMPgimp.exe"), and Java's white space is the tab, the
// line feed, U+000B, U+001C and the em space, not the three non-breaking spaces.
constexpr std::array<CommandRow, 27> kCommandRows{{
    {.command = u"gimp %%",
     .file    = u"/tmp/OR_graphics1.png",
     .split   = u"[<gimp>, <%%>]",
     .onUnix  = u"[<gimp>, </tmp/OR_graphics1.png>]",
     .onMacos = u"[<open>, <-a>, <gimp>, </tmp/OR_graphics1.png>]"},
    {.command = u"gimp",
     .file    = u"/tmp/OR_graphics1.png",
     .split   = u"[<gimp>]",
     .onUnix  = u"[<gimp>, </tmp/OR_graphics1.png>]",
     .onMacos = u"[<open>, <-a>, <gimp>, </tmp/OR_graphics1.png>]"},
    {.command = u"  gimp  ",
     .file    = u"/tmp/OR_graphics1.png",
     .split   = u"[<gimp>]",
     .onUnix  = u"[<gimp>, </tmp/OR_graphics1.png>]",
     .onMacos = u"[<open>, <-a>, <gimp>, </tmp/OR_graphics1.png>]"},
    {.command = u"",
     .file    = u"/tmp/OR_graphics1.png",
     .split   = u"[]",
     .onUnix  = u"[</tmp/OR_graphics1.png>]",
     .onMacos = u"[<open>, <-a>, </tmp/OR_graphics1.png>]"},
    {.command = u"   ",
     .file    = u"/tmp/OR_graphics1.png",
     .split   = u"[]",
     .onUnix  = u"[</tmp/OR_graphics1.png>]",
     .onMacos = u"[<open>, <-a>, </tmp/OR_graphics1.png>]"},
    {.command = u"\"\"",
     .file    = u"/tmp/OR_graphics1.png",
     .split   = u"[]",
     .onUnix  = u"[<\"\">, </tmp/OR_graphics1.png>]",
     .onMacos = u"[<open>, <-a>, <\"\">, </tmp/OR_graphics1.png>]"},
    {.command = u"''",
     .file    = u"/tmp/OR_graphics1.png",
     .split   = u"[]",
     .onUnix  = u"[<''>, </tmp/OR_graphics1.png>]",
     .onMacos = u"[<open>, <-a>, <''>, </tmp/OR_graphics1.png>]"},
    {.command = u"%%",
     .file    = u"/tmp/OR_graphics1.png",
     .split   = u"[<%%>]",
     .onUnix  = u"[</tmp/OR_graphics1.png>]",
     .onMacos = u"[<open>, <-a>, </tmp/OR_graphics1.png>]"},
    {.command = u"\"%%\"",
     .file    = u"/tmp/a b.png",
     .split   = u"[<%%>]",
     .onUnix  = u"[</tmp/a b.png>]",
     .onMacos = u"[<open>, <-a>, </tmp/a b.png>]"},
    {.command = u"gimp --new %% --x=%%",
     .file    = u"/tmp/f.png",
     .split   = u"[<gimp>, <--new>, <%%>, <--x=%%>]",
     .onUnix  = u"[<gimp>, <--new>, </tmp/f.png>, <--x=/tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <gimp>, <--new>, </tmp/f.png>, <--x=/tmp/f.png>]"},
    {.command = u"gimp a%%b",
     .file    = u"/tmp/f.png",
     .split   = u"[<gimp>, <a%%b>]",
     .onUnix  = u"[<gimp>, <a/tmp/f.pngb>]",
     .onMacos = u"[<open>, <-a>, <gimp>, <a/tmp/f.pngb>]"},
    {.command = u"gimp %%%",
     .file    = u"/tmp/f.png",
     .split   = u"[<gimp>, <%%%>]",
     .onUnix  = u"[<gimp>, </tmp/f.png%>]",
     .onMacos = u"[<open>, <-a>, <gimp>, </tmp/f.png%>]"},
    {.command = u"\"C:\\\\Program Files\\\\X\\\\x.exe\" \"%%\"",
     .file    = u"/tmp/a b.png",
     .split   = u"[<C:\\Program Files\\X\\x.exe>, <%%>]",
     .onUnix  = u"[<C:\\Program Files\\X\\x.exe>, </tmp/a b.png>]",
     .onMacos = u"[<open>, <-a>, <C:\\Program Files\\X\\x.exe>, </tmp/a b.png>]"},
    {.command = u"C:\\GIMP\\gimp.exe %%",
     .file    = u"C:\\t\\f.png",
     .split   = u"[<C:GIMPgimp.exe>, <%%>]",
     .onUnix  = u"[<C:GIMPgimp.exe>, <C:\\t\\f.png>]",
     .onMacos = u"[<open>, <-a>, <C:GIMPgimp.exe>, <C:\\t\\f.png>]"},
    {.command = u"'it''s' %%",
     .file    = u"/tmp/f.png",
     .split   = u"[<its>, <%%>]",
     .onUnix  = u"[<its>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <its>, </tmp/f.png>]"},
    {.command = u"\"a 'b' c\" 'd \"e\" f'",
     .file    = u"/tmp/f.png",
     .split   = u"[<a 'b' c>, <d \"e\" f>]",
     .onUnix  = u"[<a 'b' c>, <d \"e\" f>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <a 'b' c>, <d \"e\" f>, </tmp/f.png>]"},
    {.command = u"a\\ b %%",
     .file    = u"/tmp/f.png",
     .split   = u"[<a b>, <%%>]",
     .onUnix  = u"[<a b>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <a b>, </tmp/f.png>]"},
    {.command = u"'a\\ b' %%",
     .file    = u"/tmp/f.png",
     .split   = u"[<a\\ b>, <%%>]",
     .onUnix  = u"[<a\\ b>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <a\\ b>, </tmp/f.png>]"},
    {.command = u"\"a\\\" b\" %%",
     .file    = u"/tmp/f.png",
     .split   = u"[<a\" b>, <%%>]",
     .onUnix  = u"[<a\" b>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <a\" b>, </tmp/f.png>]"},
    {.command = u"x\\",
     .file    = u"/tmp/f.png",
     .split   = u"[<x>]",
     .onUnix  = u"[<x>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <x>, </tmp/f.png>]"},
    {.command = u"a\x09"
                u"b\x0A"
                u"c\x0B"
                u"d\x1C"
                u"e\u2003f\u00A0g\u2007h\u202Fi",
     .file    = u"/tmp/f.png",
     .split   = u"[<a>, <b>, <c>, <d>, <e>, <f\u00A0g\u2007h\u202Fi>]",
     .onUnix  = u"[<a>, <b>, <c>, <d>, <e>, <f\u00A0g\u2007h\u202Fi>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <a>, <b>, <c>, <d>, <e>, <f\u00A0g\u2007h\u202Fi>, </tmp/f.png>]"},
    {.command = u"gimp",
     .file    = u"",
     .split   = u"[<gimp>]",
     .onUnix  = u"[<gimp>]",
     .onMacos = u"[<open>, <-a>, <gimp>]"},
    {.command = u"", .file = u"", .split = u"[]", .onUnix = u"[]", .onMacos = u"[<open>, <-a>]"},
    {.command = u"open -a Preview %%",
     .file    = u"/tmp/f.png",
     .split   = u"[<open>, <-a>, <Preview>, <%%>]",
     .onUnix  = u"[<open>, <-a>, <Preview>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <Preview>, </tmp/f.png>]"},
    {.command = u"open -a",
     .file    = u"/tmp/f.png",
     .split   = u"[<open>, <-a>]",
     .onUnix  = u"[<open>, <-a>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, </tmp/f.png>]"},
    {.command = u"open",
     .file    = u"/tmp/f.png",
     .split   = u"[<open>]",
     .onUnix  = u"[<open>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <open>, </tmp/f.png>]"},
    {.command = u"\"open\" -a gimp",
     .file    = u"/tmp/f.png",
     .split   = u"[<open>, <-a>, <gimp>]",
     .onUnix  = u"[<open>, <-a>, <gimp>, </tmp/f.png>]",
     .onMacos = u"[<open>, <-a>, <gimp>, </tmp/f.png>]"},
}};

/// @p text as a QString.
[[nodiscard]] QString text(std::u16string_view text)
{
    return QString::fromUtf16(text.data(), static_cast<qsizetype>(text.size()));
}

/// @p tokens as the probe prints them: "[<a>, <b>]".
[[nodiscard]] QString tokensText(const QStringList& tokens)
{
    QString line = QStringLiteral("[");
    for (qsizetype i = 0; i < tokens.size(); ++i)
    {
        if (i > 0)
        {
            line += QStringLiteral(", ");
        }
        line += QStringLiteral("<") + tokens.at(i) + QStringLiteral(">");
    }
    return line + QStringLiteral("]");
}

/// What split() and build() give for each row of the table that differs from Java's: a line for
/// each, empty when every row is Java's.
[[nodiscard]] std::string commandDifferences()
{
    std::string differences;
    for (const CommandRow& row : kCommandRows)
    {
        const QString                                                command = text(row.command);
        const QString                                                file    = text(row.file);
        const std::array<std::pair<QString, std::u16string_view>, 4> results{{
            {tokensText(EditorCommandLine::split(command)), row.split},
            {tokensText(EditorCommandLine::build(command, file, Platform::UNIX)), row.onUnix},
            {tokensText(EditorCommandLine::build(command, file, Platform::WINDOWS)), row.onUnix},
            {tokensText(EditorCommandLine::build(command, file, Platform::MAC_OS)), row.onMacos},
        }};
        for (const auto& [actual, expected] : results)
        {
            if (actual != text(expected))
            {
                differences += "<" + QtStrings::toUtf8(command) + "> gives " +
                               QtStrings::toUtf8(actual) + ", Java " +
                               QtStrings::toUtf8(text(expected)) + "\n";
            }
        }
    }
    return differences;
}

TEST_F(EditorCommandLineTest, TheCommandLinesAreJavas)
{
    EXPECT_EQ(commandDifferences(), "");
}

TEST_F(EditorCommandLineTest, TheChoosersQuotingIsJavasButForABackslash)
{
    // The probe's "== chooser quoting", but for a path with a backslash and no blank, which Java
    // leaves as it is and QtRocket quotes (OpenRocket bug 103).
    EXPECT_EQ(EditorCommandLine::quoted(QString()), QString());
    EXPECT_EQ(EditorCommandLine::quoted(QStringLiteral("/usr/bin/gimp")),
              QStringLiteral("/usr/bin/gimp"));
    EXPECT_EQ(EditorCommandLine::quoted(QStringLiteral("/Applications/GIMP 2.app")),
              QStringLiteral("\"/Applications/GIMP 2.app\""));
    EXPECT_EQ(EditorCommandLine::quoted(QStringLiteral("C:\\GIMP\\gimp.exe")),
              QStringLiteral("\"C:\\\\GIMP\\\\gimp.exe\""));
    EXPECT_EQ(EditorCommandLine::quoted(QStringLiteral("C:\\Program Files\\GIMP 2\\bin\\gimp.exe")),
              QStringLiteral("\"C:\\\\Program Files\\\\GIMP 2\\\\bin\\\\gimp.exe\""));
    EXPECT_EQ(EditorCommandLine::quoted(QStringLiteral("/a\tb")), QStringLiteral("\"/a\tb\""));
    EXPECT_EQ(EditorCommandLine::quoted(QStringLiteral("/a\"b c")),
              QStringLiteral("\"/a\\\"b c\""));
    EXPECT_EQ(EditorCommandLine::quoted(QStringLiteral("/a\"b")), QStringLiteral("/a\"b"));
    // A quoted path splits back into itself.
    EXPECT_EQ(EditorCommandLine::split(
                  EditorCommandLine::quoted(QStringLiteral("C:\\Program Files\\GIMP 2\\gimp.exe"))),
              QStringList{QStringLiteral("C:\\Program Files\\GIMP 2\\gimp.exe")});
}

TEST_F(EditorCommandLineTest, AChosenWindowsPathWithoutABlankKeepsItsBackslashes)
{
    // OpenRocket bug 103: the chooser's quoted path reads back as the program, where Java's
    // unquoted one gives "C:GIMPgimp.exe" (kCommandRows, kept for a command typed without quotes).
    const QString program = QStringLiteral("C:\\GIMP\\gimp.exe");
    const QString command = EditorCommandLine::quoted(program) + QStringLiteral(" %%");
    EXPECT_EQ(EditorCommandLine::split(EditorCommandLine::quoted(program)), QStringList{program});
    EXPECT_EQ(EditorCommandLine::build(command, QStringLiteral("C:\\t\\f.png"), Platform::WINDOWS),
              (QStringList{program, QStringLiteral("C:\\t\\f.png")}));
    EXPECT_EQ(EditorCommandLine::build(program + QStringLiteral(" %%"),
                                       QStringLiteral("C:\\t\\f.png"), Platform::WINDOWS),
              (QStringList{QStringLiteral("C:GIMPgimp.exe"), QStringLiteral("C:\\t\\f.png")}));
}

TEST_F(EditorCommandLineTest, ThePlatformIsTheOneQtRocketRunsOn)
{
#ifdef _WIN32
    EXPECT_EQ(EditorCommandLine::currentPlatform(), Platform::WINDOWS);
#endif
#ifdef __APPLE__
    EXPECT_EQ(EditorCommandLine::currentPlatform(), Platform::MAC_OS);
#endif
#if !defined(_WIN32) && !defined(__APPLE__)
    EXPECT_EQ(EditorCommandLine::currentPlatform(), Platform::UNIX);
#endif
    EXPECT_EQ(EditorCommandLine::build(QStringLiteral("gimp"), QStringLiteral("f.png")),
              EditorCommandLine::build(QStringLiteral("gimp"), QStringLiteral("f.png"),
                                       EditorCommandLine::currentPlatform()));
}

/// The directory GraphicsEditorChooser's fallbacks give @p platform without a default
/// directory: its programs' directory when it is one, else the home directory.
[[nodiscard]] std::filesystem::path fallbackOf(Platform platform)
{
    std::filesystem::path programs;
    switch (platform)
    {
        case Platform::MAC_OS:
            programs = QtStrings::toPath(QStringLiteral("/Applications"));
            break;
        case Platform::WINDOWS:
            programs = QtStrings::toPath(qEnvironmentVariable("ProgramFiles").isEmpty()
                                             ? QStringLiteral("C:\\Program Files")
                                             : qEnvironmentVariable("ProgramFiles"));
            break;
        case Platform::UNIX:
        {
            std::error_code missing;
            programs = QtStrings::toPath(std::filesystem::exists("/usr/bin", missing)
                                             ? QStringLiteral("/usr/bin")
                                             : QStringLiteral("/usr/local/bin"));
        }
        break;
    }
    std::error_code error;
    return std::filesystem::is_directory(programs, error) ? programs
                                                          : QtStrings::toPath(QDir::homePath());
}

TEST_F(EditorCommandLineTest, TheChooserStartsInTheDefaultDirectoryElseThePrograms)
{
    // GraphicsEditorChooser.determineInitialDirectory().
    const QtRocket::Test::TempDir directory;
    EXPECT_EQ(EditorCommandLine::chooserDirectory(directory.path(), Platform::UNIX),
              directory.path());
    EXPECT_EQ(EditorCommandLine::chooserDirectory(directory.path(), Platform::MAC_OS),
              directory.path());
    // A default directory that is no directory, and none.
    const std::filesystem::path gone = directory.resolve("gone");
    EXPECT_EQ(EditorCommandLine::chooserDirectory(gone, Platform::UNIX),
              fallbackOf(Platform::UNIX));
    EXPECT_EQ(EditorCommandLine::chooserDirectory(std::nullopt, Platform::MAC_OS),
              fallbackOf(Platform::MAC_OS));
    EXPECT_EQ(EditorCommandLine::chooserDirectory(std::nullopt, Platform::WINDOWS),
              fallbackOf(Platform::WINDOWS));
}

}  // namespace

}  // namespace QtRocket::Gui
