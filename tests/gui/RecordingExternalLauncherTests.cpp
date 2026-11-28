#include "RecordingExternalLauncher.h"

#include <vector>

#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

// The tests' launcher of links and programs: it starts nothing and records what it is asked.

namespace QtRocket::Gui::Test
{

namespace
{

using RecordingExternalLauncherTest = GuiTest;
using Launch                        = RecordingExternalLauncher::Launch;

TEST_F(RecordingExternalLauncherTest, RecordsTheLinksAndProgramsInOrder)
{
    RecordingExternalLauncher launcher;
    EXPECT_TRUE(launcher.openUrl(QUrl(QStringLiteral("https://openrocket.info/"))));
    EXPECT_TRUE(
        launcher.startDetached(QStringLiteral("gimp"), {QStringLiteral("/tmp/OR_graphics1.png")}));
    EXPECT_TRUE(launcher.openUrl(QUrl::fromLocalFile(QStringLiteral("/tmp/OR_graphics2.png"))));

    ASSERT_EQ(launcher.launches().size(), 3U);
    EXPECT_EQ(launcher.launches().at(0).kind, Launch::Kind::URL);
    EXPECT_EQ(launcher.launches().at(1).kind, Launch::Kind::PROGRAM);
    EXPECT_EQ(launcher.launches().at(1).program, QStringLiteral("gimp"));
    EXPECT_EQ(launcher.launches().at(1).arguments,
              QStringList{QStringLiteral("/tmp/OR_graphics1.png")});
    EXPECT_EQ(launcher.openedUrls(),
              (std::vector<QUrl>{QUrl(QStringLiteral("https://openrocket.info/")),
                                 QUrl::fromLocalFile(QStringLiteral("/tmp/OR_graphics2.png"))}));
}

TEST_F(RecordingExternalLauncherTest, AnswersAsTheTestSays)
{
    RecordingExternalLauncher launcher;
    launcher.setSucceeds(false);
    EXPECT_FALSE(launcher.openUrl(QUrl(QStringLiteral("mailto:nobody@example.invalid"))));
    EXPECT_FALSE(launcher.startDetached(QStringLiteral("editor"), {}));
    launcher.setSucceeds(true);
    EXPECT_TRUE(launcher.startDetached(QStringLiteral("editor"), {}));
    EXPECT_EQ(launcher.launches().size(), 3U);
}

}  // namespace

}  // namespace QtRocket::Gui::Test
