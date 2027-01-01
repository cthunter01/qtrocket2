#include "QtRocket/gui/util/BugReportText.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include <QChar>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>
#include <QtTypes>

#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/PersonalPaths.h"
#include "QtRocket/gui/util/SystemInformation.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// OpenRocket's headings (BugReportDialog.addBugReportHeader(), addSystemInformation(), ...).
[[nodiscard]] QString heading(const QString& title)
{
    return QStringLiteral("---------- %1 ----------").arg(title);
}

[[nodiscard]] QString kindText(Guard::Failure::Kind kind)
{
    switch (kind)
    {
        case Guard::Failure::Kind::BUG:
            return QStringLiteral("BugError (a broken invariant)");
        case Guard::Failure::Kind::EXCEPTION:
            return QStringLiteral("exception");
        case Guard::Failure::Kind::UNKNOWN:
            return QStringLiteral("unknown exception (no std::exception)");
        case Guard::Failure::Kind::ERROR_CONDITION:
            return QStringLiteral("error condition (no exception)");
    }
    QTROCKET_UNREACHABLE();
}

/// The path before the file's name in Clang's "(lambda at ../src/Rocket.cpp:9:1)" and "(unnamed
/// struct at ...)", with what stands before it in the first group. The path may hold brackets and
/// colons: it ends before the line and the column.
[[nodiscard]] QRegularExpression pathInAName()
{
    return QRegularExpression(QStringLiteral(
        R"((\((?:lambda|(?:unnamed|anonymous) \w+) at )(?:(?!:\d+:\d+\)).)*[/\\](?=[^/\\]*:\d+:\d+\)))"));
}

[[nodiscard]] QString countLine(std::size_t count)
{
    return count == 1 ? QStringLiteral("Occurred: once")
                      : QStringLiteral("Occurred: %1 times").arg(count);
}

}  // namespace

BugReportText::Report BugReportText::compose(const SystemInformation&              information,
                                             const std::optional<Guard::Failure>&  failure,
                                             std::span<const Guard::RecentFailure> recentFailures,
                                             const PersonalPaths&                  paths)
{
    std::size_t                       count = 1;
    std::vector<Guard::RecentFailure> earlier;
    for (const Guard::RecentFailure& recent : recentFailures)
    {
        if (failure.has_value() && recent.failure.isSameAs(*failure))
        {
            count = recent.count;
        }
        else
        {
            earlier.push_back(recent);
        }
    }

    // The questions of BugReportDialog.java, which are no keys of messages.properties there.
    const QStringList questions{
        heading(QStringLiteral("Bug report")),
        QString(),
        failure.has_value()
            // OpenRocket's, "exception" there.
            ? tr("Please include a description about what actions you were performing when the "
                 "error occurred:")
            // QtRocket's own.
            : tr("Please describe what you did and what happened:"),
        tr("(You can edit text directly in this window)"),
        QString(),
        QStringLiteral("1. "),
    };
    Report report;
    report.text                = questions.join(QChar(u'\n'));
    report.descriptionPosition = report.text.size();

    QStringList lines{
        QString(),
        QStringLiteral("2. "),
        QStringLiteral("3. "),
        QString(),
        // OpenRocket's "If possible, please send us the .ork file that caused the bug.": QtRocket
        // has no address to send it to, and GitHub's issues take a .zip file but no .ork file.
        tr("If possible, please attach the .ork file that caused the bug, as a .zip file."),
        QString(),
    };
    if (failure.has_value())
    {
        lines << heading(QStringLiteral("Internal error")) << failureLines(*failure, paths);
        if (count > 1)
        {
            lines << countLine(count);
        }
        lines << QString();
    }
    if (!earlier.empty())
    {
        lines << heading(failure.has_value()
                             ? QStringLiteral("Earlier internal errors")
                             : QStringLiteral("Internal errors since QtRocket started"));
        for (const Guard::RecentFailure& recent :
             std::span(earlier).last(std::min(earlier.size(), kMostEarlierFailures)))
        {
            lines << failureLines(recent.failure, paths) << countLine(recent.count) << QString();
        }
    }
    lines << heading(QStringLiteral("System information"));
    const QStringList facts = information.lines();
    for (const QString& fact : facts)
    {
        lines << paths.replaceIn(fact);
    }
    lines << QString() << heading(QStringLiteral("End of bug report")) << QString();
    report.text += lines.join(QChar(u'\n'));
    return report;
}

QStringList BugReportText::failureLines(const Guard::Failure& failure, const PersonalPaths& paths)
{
    QStringList lines{QStringLiteral("Kind: ") + kindText(failure.kind),
                      QStringLiteral("Message: ") + failure.message};
    if (!failure.file.isEmpty())
    {
        lines.append(QStringLiteral("Source: %1, line %2")
                         .arg(sourceFileName(failure.file))
                         .arg(failure.line));
    }
    if (!failure.function.isEmpty())
    {
        lines.append(QStringLiteral("Function: ") + failure.function);
    }
    if (!failure.context.isEmpty())
    {
        lines.append(QStringLiteral("In: ") + failure.context);
    }
    const QRegularExpression path = pathInAName();
    for (QString& line : lines)
    {
        if (!failure.file.isEmpty())
        {
            line.replace(failure.file, sourceFileName(failure.file));
        }
        line.replace(path, QStringLiteral("\\1"));
        line = paths.replaceIn(line);
    }
    return lines;
}

QString BugReportText::sourceFileName(const QString& file)
{
    return file.sliced(std::max(file.lastIndexOf(QChar(u'/')), file.lastIndexOf(QChar(u'\\'))) + 1);
}

}  // namespace QtRocket::Gui
