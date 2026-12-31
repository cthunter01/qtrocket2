#include "QtRocket/gui/util/PersonalPaths.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <system_error>
#include <vector>

#include <QChar>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#include <QRegularExpressionMatchIterator>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <Qt>
#include <QtContainerFwd>
#include <QtTypes>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// One separator of a path: either one, on every system, or its percent-encoding.
constexpr QStringView kSeparator = uR"((?:[/\\]|(?i:%2F|%5C)))";
/// How many of them may stand between two parts of a path: a backslash escaped twice is four. The
/// bound keeps a text of nothing but slashes cheap.
constexpr QStringView kRepeated = u"{1,4}+";
/// Not behind a name, as "/tmp" is in "/var/tmp".
constexpr QStringView kBeginsHere = uR"((?<![\p{L}\p{M}\p{N}_.\-]))";
/// What the name of a directory may go on with, so that it is another directory: a letter, an
/// accent, a digit and the marks that names use, also percent-encoded (a blank only so), and a full
/// stop with something behind it. Not a quote, a bracket, a comma, a colon or the end of a
/// sentence.
constexpr QStringView kEndsHere =
    uR"((?![\p{L}\p{M}\p{N}_\-+@~$#]|\.[\p{L}\p{M}\p{N}_]|%(?i:20|2B|2D|40|5F|[89A-F][0-9A-F])))";

/// @p directory with '/' between its parts and none at its end, "" for a root.
[[nodiscard]] QString normalized(const QString& directory)
{
    QString path = directory;
    path.replace(QChar(u'\\'), QChar(u'/'));
    while (path.endsWith(QChar(u'/')))
    {
        path.chop(1);
    }
    return path;
}

/// Whether the normalized() path @p path is an absolute one below a root.
[[nodiscard]] bool isBelowARoot(const QString& path)
{
    return path.startsWith(QChar(u'/')) ||
           QStringView(path).sliced(path.isEmpty() ? 0 : 1).startsWith(QStringLiteral(":/"));
}

/// The parts of the normalized() path @p path: "", "home", "ann"; "C:", "Users", "ann".
[[nodiscard]] QStringList partsOf(const QString& path)
{
    return path.split(QChar(u'/'));
}

/// The pattern of the percent-encoded UTF-8 of @p text.
[[nodiscard]] QString percentEncoded(const QString& text)
{
    return QStringLiteral("(?i:%") + QString::fromLatin1(text.toUtf8().toHex('%')) +
           QStringLiteral(")");
}

/// The pattern of the name @p part of a directory: itself, each character that is no ASCII letter
/// or digit also percent-encoded, with @p fileNames insensitive in both cases (the encoding of a
/// letter says which one it is).
[[nodiscard]] QString patternOfPart(const QString& part, Qt::CaseSensitivity fileNames)
{
    QString pattern;
    for (const char32_t character : part.toUcs4())
    {
        const QString text = QString::fromUcs4(&character, 1);
        if (character < 0x80 && text.front().isLetterOrNumber())
        {
            pattern += text;
            continue;
        }
        QStringList spellings{QRegularExpression::escape(text), percentEncoded(text)};
        if (fileNames == Qt::CaseInsensitive && character >= 0x80)
        {
            spellings << percentEncoded(text.toLower()) << percentEncoded(text.toUpper());
        }
        pattern += QStringLiteral("(?:") + spellings.join(QChar(u'|')) + QStringLiteral(")");
    }
    return pattern;
}

/// The pattern of the normalized() path @p path. Only one separator begins it, so that the others
/// of a URL stay: "file:///home/ann" becomes "file://~".
[[nodiscard]] QString patternOfPath(const QString& path, Qt::CaseSensitivity fileNames)
{
    const QStringList parts   = partsOf(path);
    QString           pattern = patternOfPart(parts.front(), fileNames);
    for (qsizetype index = 1; index < parts.size(); ++index)
    {
        const bool begins = pattern.isEmpty();
        pattern += kSeparator;
        if (!begins)
        {
            pattern += kRepeated;
        }
        pattern += patternOfPart(parts.at(index), fileNames);
    }
    return pattern;
}

/// The home directory @p home as @p temporaryAsNamed spells it, when @p temporary is that directory
/// in Qt's spelling and lies in @p home: "C:/Users/ANNSMI~1". Empty otherwise. Paths as
/// normalized() gives them.
[[nodiscard]] QString homeAsNamed(const QString& home, const QString& temporary,
                                  const QString& temporaryAsNamed)
{
    const QStringList named = partsOf(temporaryAsNamed);
    if (home.isEmpty() || !temporary.startsWith(home + QChar(u'/'), Qt::CaseInsensitive) ||
        partsOf(temporary).size() != named.size())
    {
        return {};
    }
    return named.first(partsOf(home).size()).join(QChar(u'/'));
}

}  // namespace

PersonalPaths::PersonalPaths(const Directories& directories, Qt::CaseSensitivity fileNames)
{
    QStringList patterns;
    for (const Place& place : placesOf(directories))
    {
        // The temporary directory names nobody by itself, so a longer path that ends like it is
        // another directory. The home directory and the media do.
        patterns.append((place.name == kTemporary ? kBeginsHere.toString() : QString()) +
                        QChar(u'(') + patternOfPath(place.directory, fileNames) + QChar(u')'));
        m_names.push_back(place.name);
    }
    m_expression.setPattern(QStringLiteral("(?:") + patterns.join(QChar(u'|')) +
                            QStringLiteral(")") + kEndsHere);
    if (fileNames == Qt::CaseInsensitive)
    {
        m_expression.setPatternOptions(QRegularExpression::CaseInsensitiveOption);
    }
    QTROCKET_ASSERT(m_expression.isValid());
}

PersonalPaths PersonalPaths::ofThisComputer()
{
    std::error_code             error;
    const std::filesystem::path named = std::filesystem::temp_directory_path(error);
    return PersonalPaths({.home             = QDir::homePath(),
                          .temporary        = QDir::tempPath(),
                          .temporaryAsNamed = error ? QString() : QtStrings::fromPath(named)});
}

QString PersonalPaths::replaceIn(const QString& text) const
{
    if (m_names.empty())
    {
        return text;
    }
    // A regular expression finds nothing in a text that is no valid UTF-16.
    const QString subject = text.isValidUtf16() ? text : QString::fromUtf8(text.toUtf8());
    QString       replaced;
    qsizetype     end = 0;
    for (QRegularExpressionMatchIterator matches = m_expression.globalMatch(subject);
         matches.hasNext();)
    {
        const QRegularExpressionMatch match = matches.next();
        replaced += QStringView(subject).sliced(end, match.capturedStart() - end);
        // The groups are numbered from 1; the last one that took part is the place found.
        replaced += m_names.at(static_cast<std::size_t>(match.lastCapturedIndex()) - 1);
        end = match.capturedEnd();
    }
    replaced += QStringView(subject).sliced(end);
    return replaced;
}

std::vector<PersonalPaths::Place> PersonalPaths::placesOf(const Directories& directories)
{
    std::vector<Place> places;
    const auto         add = [&places](const QString& path, QStringView name) {
        // Both forms of an accent: macOS keeps a name as it was given, and Qt composes it.
        for (const QString::NormalizationForm form :
             {QString::NormalizationForm_C, QString::NormalizationForm_D})
        {
            const QString directory = normalized(path).normalized(form);
            if (isBelowARoot(directory) &&
                std::ranges::find(places, directory, &Place::directory) == places.end())
            {
                places.push_back({.directory = directory, .name = name});
            }
        }
    };
    const auto addWithCanonical = [&add](const QString& path, QStringView name) {
        add(path, name);
        // An empty path would be the current directory.
        if (!path.isEmpty())
        {
            add(QFileInfo(path).canonicalFilePath(), name);
        }
    };
    addWithCanonical(directories.home, kHome);
    addWithCanonical(directories.temporary, kTemporary);
    add(directories.temporaryAsNamed, kTemporary);
    const QString home = normalized(directories.home);
    add(homeAsNamed(home, normalized(directories.temporary),
                    normalized(directories.temporaryAsNamed)),
        kHome);
    if (home.startsWith(QChar(u'/')))
    {
        const QString name = partsOf(home).back();
        add(QStringLiteral("/run/media/") + name, kRemovableMedia);
        add(QStringLiteral("/media/") + name, kRemovableMedia);
    }
    std::ranges::stable_sort(places, std::ranges::greater{},
                             [](const Place& place) { return place.directory.size(); });
    return places;
}

}  // namespace QtRocket::Gui
