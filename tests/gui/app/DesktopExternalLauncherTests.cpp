#include "QtRocket/gui/app/DesktopExternalLauncher.h"

#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtContainerFwd>

#include <gtest/gtest-spi.h>
#include <gtest/gtest.h>

#include "GuiTestSupport.h"

// The application's launcher of links and programs, which starts nothing in a test: its links
// reach QDesktopServices, where the tests' backstop catches them (UrlHandlerBackstop), and the
// only program it is asked to start does not exist.

namespace QtRocket::Gui
{

namespace
{

using DesktopExternalLauncherTest = Test::GuiTest;

TEST_F(DesktopExternalLauncherTest, OpensALinkThroughTheDesktopsServices)
{
    DesktopExternalLauncher launcher;
    bool                    opened = false;
    EXPECT_NONFATAL_FAILURE(
        opened = launcher.openUrl(QUrl(QStringLiteral("https://example.invalid/qtrocket"))),
        "the test opened https://example.invalid/qtrocket through QDesktopServices::openUrl()");
    // The backstop handled it (QDesktopServices answers that a handler took it).
    EXPECT_TRUE(opened);
}

TEST_F(DesktopExternalLauncherTest, AProgramThatDoesNotExistIsNotStarted)
{
    DesktopExternalLauncher launcher;
    EXPECT_FALSE(launcher.startDetached(QStringLiteral("/qtrocket-test/no-such-program"),
                                        {QStringLiteral("decal.png")}));
}

}  // namespace

}  // namespace QtRocket::Gui
