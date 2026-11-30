#include "QtRocket/gui/util/EditorCommandLine.h"

#include <filesystem>
#include <optional>
#include <system_error>

#include <QChar>
#include <QDir>
#include <QLatin1Char>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>
#include <QtEnvironmentVariables>
#include <QtTypes>

#include "QtRocket/gui/util/QtStrings.h"

namespace QtRocket::Gui
{

namespace
{

/// The placeholder of the image's file.
[[nodiscard]] QString placeholder()
{
    return QStringLiteral("%%");
}

/// Java's Character.isWhitespace(char): a space, line or paragraph separator that is not a
/// non-breaking space (U+00A0, U+2007, U+202F), or one of U+0009 to U+000D and U+001C to U+001F.
[[nodiscard]] bool isJavaWhitespace(QChar c) noexcept
{
    const char16_t unicode = c.unicode();
    if ((unicode >= 0x0009 && unicode <= 0x000D) || (unicode >= 0x001C && unicode <= 0x001F))
    {
        return true;
    }
    if (unicode == 0x00A0 || unicode == 0x2007 || unicode == 0x202F)
    {
        return false;
    }
    const QChar::Category category = c.category();
    return category == QChar::Separator_Space || category == QChar::Separator_Line ||
           category == QChar::Separator_Paragraph;
}

/// Java's String.trim(): @p text without the characters up to U+0020 at its ends.
[[nodiscard]] QString javaTrimmed(const QString& text)
{
    qsizetype begin = 0;
    qsizetype end   = text.size();
    while (begin < end && text.at(begin).unicode() <= 0x0020)
    {
        ++begin;
    }
    while (end > begin && text.at(end - 1).unicode() <= 0x0020)
    {
        --end;
    }
    return text.mid(begin, end - begin);
}

/// GraphicsEditorChooser.isUsableDirectory().
[[nodiscard]] bool isUsableDirectory(const std::filesystem::path& directory)
{
    std::error_code error;
    return !directory.empty() && std::filesystem::is_directory(directory, error);
}

/// GraphicsEditorChooser.getPlatformDefaultDirectory().
[[nodiscard]] std::filesystem::path platformDirectory(EditorCommandLine::Platform platform)
{
    switch (platform)
    {
        case EditorCommandLine::Platform::MAC_OS:
            return QtStrings::toPath(QStringLiteral("/Applications"));
        case EditorCommandLine::Platform::WINDOWS:
        {
            const QString programFiles = qEnvironmentVariable("ProgramFiles");
            return QtStrings::toPath(programFiles.trimmed().isEmpty()
                                         ? QStringLiteral("C:\\Program Files")
                                         : programFiles);
        }
        case EditorCommandLine::Platform::UNIX:
        {
            const std::filesystem::path usrBin = QtStrings::toPath(QStringLiteral("/usr/bin"));
            std::error_code             error;
            return std::filesystem::exists(usrBin, error)
                       ? usrBin
                       : QtStrings::toPath(QStringLiteral("/usr/local/bin"));
        }
    }
    return {};
}

}  // namespace

EditorCommandLine::Platform EditorCommandLine::currentPlatform() noexcept
{
    // A branch for each platform, each an #ifdef of its own (not #elif, for the compilers that do
    // not have C++23's #elifdef), as src/cli/DataDirectory.cpp.
#ifdef _WIN32
    return Platform::WINDOWS;
#endif
#ifdef __APPLE__
    return Platform::MAC_OS;
#endif
#if !defined(_WIN32) && !defined(__APPLE__)
    return Platform::UNIX;
#endif
}

QStringList EditorCommandLine::split(const QString& command)
{
    QStringList tokens;
    QString     current;
    bool        inDouble = false;
    bool        inSingle = false;
    bool        escaping = false;
    for (const QChar c : command)
    {
        if (escaping)
        {
            current.append(c);
            escaping = false;
            continue;
        }
        if (c == QLatin1Char('\\') && !inSingle)
        {
            escaping = true;
            continue;
        }
        if (c == QLatin1Char('"') && !inSingle)
        {
            inDouble = !inDouble;
            continue;
        }
        if (c == QLatin1Char('\'') && !inDouble)
        {
            inSingle = !inSingle;
            continue;
        }
        if (isJavaWhitespace(c) && !inDouble && !inSingle)
        {
            if (!current.isEmpty())
            {
                tokens.append(current);
                current.clear();
            }
            continue;
        }
        current.append(c);
    }
    if (!current.isEmpty())
    {
        tokens.append(current);
    }
    return tokens;
}

QStringList EditorCommandLine::build(const QString& command, const QString& file, Platform platform)
{
    const QString trimmed = javaTrimmed(command);
    QStringList   parsed  = split(trimmed);
    if (parsed.isEmpty() && !trimmed.contains(placeholder()) && !trimmed.isEmpty())
    {
        parsed.append(trimmed);
    }

    QStringList resolved;
    bool        placeholderReplaced = false;
    for (const QString& token : parsed)
    {
        if (token.contains(placeholder()))
        {
            QString replaced = token;
            resolved.append(replaced.replace(placeholder(), file));
            placeholderReplaced = true;
        }
        else
        {
            resolved.append(token);
        }
    }
    if (!placeholderReplaced && !file.isEmpty())
    {
        resolved.append(file);
    }

    const bool startsWithOpenApplication = resolved.size() >= 2 &&
                                           resolved.at(0) == QStringLiteral("open") &&
                                           resolved.at(1) == QStringLiteral("-a");
    if (platform == Platform::MAC_OS && !startsWithOpenApplication)
    {
        resolved.prepend(QStringLiteral("-a"));
        resolved.prepend(QStringLiteral("open"));
    }
    return resolved;
}

QString EditorCommandLine::quoted(const QString& path)
{
    // OpenRocket bug 103: a backslash quotes the path too, which split() would otherwise read as
    // the escape of the next character (Java's quoteIfNeeded() quotes for a space or a tab only).
    if (path.isEmpty() || (!path.contains(QLatin1Char(' ')) && !path.contains(QLatin1Char('\t')) &&
                           !path.contains(QLatin1Char('\\'))))
    {
        return path;
    }
    QString escaped = path;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

std::filesystem::path EditorCommandLine::chooserDirectory(
    const std::optional<std::filesystem::path>& defaultDirectory, Platform platform)
{
    if (defaultDirectory.has_value() && isUsableDirectory(*defaultDirectory))
    {
        return *defaultDirectory;
    }
    if (const std::filesystem::path programs = platformDirectory(platform);
        isUsableDirectory(programs))
    {
        return programs;
    }
    if (const std::filesystem::path home = QtStrings::toPath(QDir::homePath());
        isUsableDirectory(home))
    {
        return home;
    }
    return {};
}

}  // namespace QtRocket::Gui
