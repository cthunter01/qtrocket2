#include "QtRocket/gui/util/BugReportText.h"

#include <optional>
#include <vector>

#include <QSize>
#include <QString>
#include <QStringList>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/PersonalPaths.h"
#include "QtRocket/gui/util/SystemInformation.h"
#include "util/MarkingTranslator.h"

// The text of a bug report, word for word in each case.

namespace QtRocket::Gui
{

namespace
{

using BugReportTextTest = Test::GuiTest;

[[nodiscard]] PersonalPaths annsPaths()
{
    return PersonalPaths({.home = QStringLiteral("/home/ann"), .temporary = QStringLiteral("/tmp")},
                         Qt::CaseSensitive);
}

/// Facts of a few lines, one of which holds a path of the driver's.
[[nodiscard]] SystemInformation shortInformation()
{
    SystemInformation information;
    information.version          = QStringLiteral("0.9.0");
    information.build            = QStringLiteral("own build (GCC 16.2.1, Release)");
    information.operatingSystem  = QStringLiteral("Fedora Linux 44");
    information.qtVersion        = QStringLiteral("6.12.1");
    information.qtBuildVersion   = QStringLiteral("6.12.1");
    information.platform         = QStringLiteral("xcb");
    information.style            = QStringLiteral("fusion");
    information.locale           = QStringLiteral("en_US");
    information.decimalPoint     = QStringLiteral(".");
    information.processorThreads = 8;
    information.graphics = QStringLiteral("not available: cannot load /home/ann/lib/libGL.so");
    return information;
}

/// A broken invariant in Ann's own build.
[[nodiscard]] Guard::Failure frozenRocket()
{
    Guard::Failure failure;
    failure.kind     = Guard::Failure::Kind::BUG;
    failure.message  = QStringLiteral("BUG: the rocket is frozen (Rocket.cpp:412)");
    failure.file     = QStringLiteral("/home/ann/qtrocket/src/rocket/Rocket.cpp");
    failure.line     = 412;
    failure.function = QStringLiteral("void QtRocket::Rocket::freeze()");
    failure.context  = QStringLiteral("Delete");
    return failure;
}

/// An error condition without an exception.
[[nodiscard]] Guard::Failure imageNotFound()
{
    Guard::Failure failure;
    failure.kind    = Guard::Failure::Kind::ERROR_CONDITION;
    failure.message = QStringLiteral("Image not found");
    return failure;
}

/// An error of the file system, whose message names a file.
[[nodiscard]] Guard::Failure cannotRename()
{
    Guard::Failure failure;
    failure.kind    = Guard::Failure::Kind::EXCEPTION;
    failure.message = QStringLiteral("cannot rename [/home/ann/Rockets/a.ork] [/tmp/a.ork]");
    return failure;
}

[[nodiscard]] QString joined(const QStringList& lines)
{
    return lines.join(QStringLiteral("\n"));
}

/// The end of every report below.
[[nodiscard]] QStringList informationLines()
{
    return {
        QStringLiteral("---------- System information ----------"),
        QStringLiteral("QtRocket version: 0.9.0"),
        QStringLiteral("QtRocket build: own build (GCC 16.2.1, Release)"),
        QStringLiteral("Operating system: Fedora Linux 44"),
        QStringLiteral("Qt: 6.12.1 (built with 6.12.1)"),
        QStringLiteral("Platform: xcb; style: fusion; theme: light"),
        QStringLiteral("Locale: en_US, decimal point '.'"),
        QStringLiteral("Processor threads: 8"),
        QStringLiteral("3D graphics: not available: cannot load ~/lib/libGL.so"),
        QString(),
        QStringLiteral("---------- End of bug report ----------"),
        QString(),
    };
}

TEST_F(BugReportTextTest, AsksWhatHappenedWhenTheUserReportsABug)
{
    const BugReportText::Report report =
        BugReportText::compose(shortInformation(), std::nullopt, {}, annsPaths());
    EXPECT_EQ(report.text,
              joined(QStringList({
                         QStringLiteral("---------- Bug report ----------"),
                         QString(),
                         QStringLiteral("Please describe what you did and what happened:"),
                         QStringLiteral("(You can edit text directly in this window)"),
                         QString(),
                         QStringLiteral("1. "),
                         QStringLiteral("2. "),
                         QStringLiteral("3. "),
                         QString(),
                         QStringLiteral("If possible, please attach the .ork file that caused the "
                                        "bug, as a .zip file."),
                         QString(),
                     }) +
                     informationLines()));
    // The user starts to write behind the first number.
    EXPECT_TRUE(report.text.first(report.descriptionPosition).endsWith(QStringLiteral("\n1. ")));
    EXPECT_TRUE(report.text.sliced(report.descriptionPosition).startsWith(QStringLiteral("\n2. ")));
}

TEST_F(BugReportTextTest, TellsTheInternalErrorAndTheEarlierOnes)
{
    // As Guard keeps them, the latest last: the failure itself is among them.
    const std::vector<Guard::RecentFailure> recent{
        {.failure = cannotRename(), .count = 1},
        {.failure = imageNotFound(), .count = 3},
        {.failure = frozenRocket(), .count = 2},
    };
    const BugReportText::Report report =
        BugReportText::compose(shortInformation(), frozenRocket(), recent, annsPaths());
    EXPECT_EQ(
        report.text,
        joined(QStringList({
                   QStringLiteral("---------- Bug report ----------"),
                   QString(),
                   QStringLiteral("Please include a description about what actions you were "
                                  "performing when the error occurred:"),
                   QStringLiteral("(You can edit text directly in this window)"),
                   QString(),
                   QStringLiteral("1. "),
                   QStringLiteral("2. "),
                   QStringLiteral("3. "),
                   QString(),
                   QStringLiteral("If possible, please attach the .ork file that caused the bug, "
                                  "as a .zip file."),
                   QString(),
                   QStringLiteral("---------- Internal error ----------"),
                   QStringLiteral("Kind: BugError (a broken invariant)"),
                   QStringLiteral("Message: BUG: the rocket is frozen (Rocket.cpp:412)"),
                   QStringLiteral("Source: Rocket.cpp, line 412"),
                   QStringLiteral("Function: void QtRocket::Rocket::freeze()"),
                   QStringLiteral("In: Delete"),
                   QStringLiteral("Occurred: 2 times"),
                   QString(),
                   QStringLiteral("---------- Earlier internal errors ----------"),
                   QStringLiteral("Kind: exception"),
                   QStringLiteral(
                       "Message: cannot rename [~/Rockets/a.ork] [<temporary directory>/a.ork]"),
                   QStringLiteral("Occurred: once"),
                   QString(),
                   QStringLiteral("Kind: error condition (no exception)"),
                   QStringLiteral("Message: Image not found"),
                   QStringLiteral("Occurred: 3 times"),
                   QString(),
               }) +
               informationLines()));
}

TEST_F(BugReportTextTest, AFailureThatOccurredOnceHasNoCountAndNoEarlierOnes)
{
    // Whether Guard kept it or not.
    const std::vector<Guard::RecentFailure> recent{{.failure = frozenRocket(), .count = 1}};
    const QString                           with =
        BugReportText::compose(shortInformation(), frozenRocket(), recent, annsPaths()).text;
    EXPECT_FALSE(with.contains(QStringLiteral("Occurred"))) << with.toStdString();
    EXPECT_FALSE(with.contains(QStringLiteral("Earlier"))) << with.toStdString();
    EXPECT_EQ(BugReportText::compose(shortInformation(), frozenRocket(), {}, annsPaths()).text,
              with);
}

TEST_F(BugReportTextTest, AReportWithoutAFailureListsThoseOfTheSession)
{
    const std::vector<Guard::RecentFailure> recent{{.failure = cannotRename(), .count = 4}};
    const QString                           text =
        BugReportText::compose(shortInformation(), std::nullopt, recent, annsPaths()).text;
    EXPECT_TRUE(text.contains(QStringLiteral("Please describe what you did and what happened:")));
    EXPECT_TRUE(text.contains(
        QStringLiteral("\n\n---------- Internal errors since QtRocket started ----------\n"
                       "Kind: exception\nMessage: cannot rename [~/Rockets/a.ork] "
                       "[<temporary directory>/a.ork]\nOccurred: 4 times\n\n"
                       "---------- System information")))
        << text.toStdString();
}

TEST_F(BugReportTextTest, ListsTheTenLatestEarlierFailures)
{
    std::vector<Guard::RecentFailure> recent;
    for (int index = 0; index < 12; ++index)
    {
        Guard::Failure failure;
        failure.message = QStringLiteral("number %1.").arg(index);
        recent.push_back({.failure = failure, .count = 1});
    }
    const QString text =
        BugReportText::compose(shortInformation(), std::nullopt, recent, annsPaths()).text;
    EXPECT_EQ(text.count(QStringLiteral("Message: number ")), 10);
    EXPECT_FALSE(text.contains(QStringLiteral("number 1."))) << text.toStdString();
    EXPECT_TRUE(text.contains(QStringLiteral("number 2."))) << text.toStdString();
    EXPECT_LT(text.indexOf(QStringLiteral("number 2.")),
              text.indexOf(QStringLiteral("number 11.")));
}

TEST_F(BugReportTextTest, HasNothingOfOpenRocketsThatDoesNotFit)
{
    const std::vector<Guard::RecentFailure> recent{{.failure = cannotRename(), .count = 1}};
    const QString                           text =
        BugReportText::compose(shortInformation(), frozenRocket(), recent, annsPaths()).text;
    EXPECT_FALSE(text.contains(QStringLiteral("Do not modify"), Qt::CaseInsensitive));
    EXPECT_FALSE(text.contains(QStringLiteral("mail"), Qt::CaseInsensitive));
    EXPECT_FALSE(text.contains(QStringLiteral("OpenRocket")));
    EXPECT_FALSE(text.contains(QStringLiteral("/ann"))) << text.toStdString();
}

TEST_F(BugReportTextTest, OnlyWhatIsAskedOfTheUserIsTranslated)
{
    const Gui::Test::InstalledMarkingTranslator translator;
    const QString                               text =
        BugReportText::compose(shortInformation(), frozenRocket(), {}, annsPaths()).text;
    QStringList translated;
    for (const QString& line : text.split(QStringLiteral("\n")))
    {
        if (line.startsWith(QStringLiteral("[")))
        {
            translated.append(line);
        }
    }
    EXPECT_EQ(
        translated,
        QStringList({
            QStringLiteral("[Please include a description about what actions you were "
                           "performing when the error occurred:]"),
            QStringLiteral("[(You can edit text directly in this window)]"),
            QStringLiteral(
                "[If possible, please attach the .ork file that caused the bug, as a .zip file.]"),
        }));
}

TEST_F(BugReportTextTest, ReducesTheSourceFileToItsNameWhereverItStands)
{
    // Clang names a lambda by its file, and a build from outside the home directory shows where the
    // sources are.
    Guard::Failure failure = frozenRocket();
    failure.file           = QStringLiteral("D:\\work\\ann\\src\\rocket\\Rocket.cpp");
    failure.function       = QStringLiteral(
        "void run() [Callable = (lambda at D:\\work\\ann\\src\\rocket\\Rocket.cpp:9:1)]");
    EXPECT_EQ(BugReportText::failureLines(failure, annsPaths()),
              QStringList({
                  QStringLiteral("Kind: BugError (a broken invariant)"),
                  QStringLiteral("Message: BUG: the rocket is frozen (Rocket.cpp:412)"),
                  QStringLiteral("Source: Rocket.cpp, line 412"),
                  QStringLiteral("Function: void run() [Callable = (lambda at Rocket.cpp:9:1)]"),
                  QStringLiteral("In: Delete"),
              }));
    // A lambda of another file than the failure's, a path with brackets, and two in one name.
    failure.function = QStringLiteral(
        "void inHeader(F, G) [F = (lambda at ../../tests/ann/Try.cpp:174:20), G = (unnamed struct "
        "at C:\\Of Ann (old)\\src\\Other.h:3:14)]");
    EXPECT_EQ(BugReportText::failureLines(failure, annsPaths()).at(3),
              QStringLiteral("Function: void inHeader(F, G) [F = (lambda at Try.cpp:174:20), G = "
                             "(unnamed struct at Other.h:3:14)]"));
    EXPECT_EQ(BugReportText::sourceFileName(QStringLiteral("/a/b/Rocket.cpp")),
              QStringLiteral("Rocket.cpp"));
    EXPECT_EQ(BugReportText::sourceFileName(QStringLiteral("C:\\a/b\\Rocket.cpp")),
              QStringLiteral("Rocket.cpp"));
    EXPECT_EQ(BugReportText::sourceFileName(QStringLiteral("Rocket.cpp")),
              QStringLiteral("Rocket.cpp"));
    EXPECT_EQ(BugReportText::failureLines(Guard::Failure{}, annsPaths()).front(),
              QStringLiteral("Kind: unknown exception (no std::exception)"));
}

}  // namespace

}  // namespace QtRocket::Gui
