#pragma once

#include <cstddef>
#include <optional>
#include <span>

#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QtTypes>

#include "QtRocket/gui/util/Guard.h"

namespace QtRocket::Gui
{

class PersonalPaths;
struct SystemInformation;

/// The text of a bug report, which the user completes in the Bug report window and gives to the
/// developers himself (OpenRocket's BugReportDialog: showBugReportDialog(), showExceptionDialog()):
///
///     ---------- Bug report ----------
///     (what the user is asked, three numbered lines to fill in)
///     ---------- Internal error ----------             after an internal error
///     (kind, message, place)
///     ---------- Earlier internal errors ----------    where there were others
///     (each of them, and how often it occurred)
///     ---------- System information ----------
///     (SystemInformation::lines())
///     ---------- End of bug report ----------
///
/// What is asked of the user is translated; all the rest is English, for the developers.
///
/// A report is likely to be made public. Nothing in it is asked of the computer but what
/// SystemInformation holds, and every fact and every failure passes through PersonalPaths. What
/// remains, and the user has to look for himself, as the text stays editable and the window's
/// notice says: an error message is free text and may name a file, or a directory outside the home
/// directory.
///
/// Deviations from OpenRocket's text: none of its facts gives the login name or the path of the
/// program or of the user's files, and there is no "(Do not modify anything below this line.)" over
/// them (OpenRocket bug 266); only after an error does it ask what the user did "when the error
/// occurred" (bug 267); it asks for no e-mail address; and it has no stack trace and no log, as
/// QtRocket has neither (the earlier failures stand in for the log).
///
/// Pure functions of what they are given.
class BugReportText
{
    Q_DECLARE_TR_FUNCTIONS(BugReportText)

public:
    /// The most earlier failures listed, the latest ones.
    static constexpr std::size_t kMostEarlierFailures = Guard::kMostRecentFailures;

    /// A report, and where in it the user starts to write.
    struct Report
    {
        QString text;
        /// The position behind the first "1. ".
        qsizetype descriptionPosition = 0;
    };

    BugReportText() = delete;

    /// The report with the facts @p information, after the internal error @p failure (nullopt: the
    /// user asked for it, Help > Bug report). @p recentFailures are Guard::recentFailures(), the
    /// latest last: @p failure, when it is one of them, gives its count to the section "Internal
    /// error" and is left out of the earlier ones. @p paths takes the user's directories out.
    [[nodiscard]] static Report compose(const SystemInformation&              information,
                                        const std::optional<Guard::Failure>&  failure,
                                        std::span<const Guard::RecentFailure> recentFailures,
                                        const PersonalPaths&                  paths);

    /// The lines of one failure: "Kind: ...", "Message: ...", and "Source: <file>, line <n>",
    /// "Function: ..." and "In: <context>" where it has them. The source file is reduced to its
    /// name, also inside the other lines, as is any file in Clang's name of a lambda or of a type
    /// without a name ("(lambda at <file>:<line>:<column>)"), and @p paths takes the user's
    /// directories out.
    [[nodiscard]] static QStringList failureLines(const Guard::Failure& failure,
                                                  const PersonalPaths&  paths);

    /// The name of the source file @p file (__FILE__, std::source_location::file_name()), what
    /// follows its last '/' or '\'.
    [[nodiscard]] static QString sourceFileName(const QString& file);
};

}  // namespace QtRocket::Gui
