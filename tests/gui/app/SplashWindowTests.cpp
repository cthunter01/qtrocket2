#include "QtRocket/gui/app/SplashWindow.h"

#include <algorithm>
#include <vector>

#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QPalette>
#include <QPoint>
#include <QRect>
#include <QRectF>
#include <QRegion>
#include <QScreen>
#include <QSignalSpy>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "GuiTestSupport.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/ThemePalettes.h"
#include "ScopedApplicationPalette.h"
#include "figure/RecordingPaintDevice.h"

namespace QtRocket::Gui
{

namespace
{

using SplashWindowTest = Test::GuiTest;
using Gui::Test::RecordedPaint;
using Gui::Test::RecordingPaintDevice;

/// What @p window draws.
[[nodiscard]] std::vector<RecordedPaint> paintsOf(SplashWindow& window)
{
    RecordingPaintDevice device(window.size());
    window.render(&device, QPoint(), QRegion(), {});
    return Gui::Test::joinTextRuns(device.records());
}

/// The texts of @p paints, in order.
[[nodiscard]] QStringList textsOf(const std::vector<RecordedPaint>& paints)
{
    QStringList texts;
    for (const RecordedPaint& paint : paints)
    {
        if (paint.kind == RecordedPaint::Kind::TEXT)
        {
            texts.append(paint.text);
        }
    }
    return texts;
}

/// The picture of @p paints, null without one.
[[nodiscard]] QRectF pictureOf(const std::vector<RecordedPaint>& paints)
{
    const auto picture =
        std::ranges::find(paints, RecordedPaint::Kind::IMAGE, &RecordedPaint::kind);
    return picture == paints.end() ? QRectF() : picture->devicePath().boundingRect();
}

/// The colours of @p paints: the pens and the brushes.
[[nodiscard]] QStringList colorsOf(const std::vector<RecordedPaint>& paints)
{
    QStringList colors;
    for (const RecordedPaint& paint : paints)
    {
        colors.append(paint.pen.color().name() + paint.brush.color().name());
    }
    return colors;
}

/// Sends @p window the press of @p key with @p modifiers.
void press(SplashWindow& window, Qt::Key key, Qt::KeyboardModifiers modifiers = Qt::NoModifier,
           bool autoRepeat = false)
{
    QKeyEvent event(QEvent::KeyPress, key, modifiers, QString(), autoRepeat);
    QCoreApplication::sendEvent(&window, &event);
}

TEST_F(SplashWindowTest, IsAWindowWithoutAFrameInTheMiddleOfTheScreen)
{
    const SplashWindow window;
    EXPECT_TRUE(window.isWindow());
    EXPECT_EQ(window.windowType(), Qt::Dialog);
    EXPECT_TRUE(window.windowFlags().testFlag(Qt::FramelessWindowHint));
    EXPECT_FALSE(window.windowFlags().testFlag(Qt::WindowStaysOnTopHint));
    EXPECT_EQ(window.size(), QSize(480, 240));
    EXPECT_EQ(window.geometry().center(),
              QGuiApplication::primaryScreen()->availableGeometry().center());
    EXPECT_EQ(window.windowTitle(), BuildInfo::applicationName());
}

TEST_F(SplashWindowTest, ShowsTheIconTheNameTheVersionAndTheCopyright)
{
    SplashWindow                     window;
    const std::vector<RecordedPaint> paints = paintsOf(window);
    EXPECT_EQ(textsOf(paints),
              (QStringList{BuildInfo::applicationName(),
                           QStringLiteral("Version ") + BuildInfo::applicationVersion(),
                           BuildInfo::copyrightText()}));
    EXPECT_EQ(pictureOf(paints), QRectF(36, 56, 128, 128));
    // A reader of the screen hears the name and the version.
    EXPECT_EQ(window.accessibleName(), BuildInfo::versionText());
    EXPECT_TRUE(window.accessibleDescription().contains(BuildInfo::applicationName()));
}

TEST_F(SplashWindowTest, LooksTheSameInALightAndInADarkTheme)
{
    QStringList light;
    {
        const Gui::Test::ScopedApplicationPalette palette(ThemePalettes::light());
        SplashWindow                              window;
        light = colorsOf(paintsOf(window));
    }
    ASSERT_FALSE(light.isEmpty());
    const Gui::Test::ScopedApplicationPalette palette(ThemePalettes::dark());
    SplashWindow                              window;
    EXPECT_EQ(colorsOf(paintsOf(window)), light);
}

TEST_F(SplashWindowTest, KeepsThePictureInTheMiddleOfAnotherSize)
{
    // A desktop that tiles its windows, or a shortcut of Windows that maximizes the first one.
    SplashWindow window;
    window.setFixedSize(1480, 740);
    const std::vector<RecordedPaint> paints = paintsOf(window);
    EXPECT_EQ(pictureOf(paints), QRectF(536, 306, 128, 128));
}

TEST_F(SplashWindowTest, TellsWhenItIsPaintedForTheFirstTime)
{
    SplashWindow     window;
    const QSignalSpy painted(&window, &SplashWindow::painted);
    const int        warnings = Gui::Test::ExpectedQtMessage::droppedOffscreenWarnings();
    window.show();
    ASSERT_TRUE(QTest::qWaitFor([&] { return painted.count() > 0; }));
    window.repaint();
    EXPECT_EQ(painted.count(), 1);
    // The program's start writes no warning (the test gui.start-splash).
    EXPECT_EQ(Gui::Test::ExpectedQtMessage::droppedOffscreenWarnings(), warnings);
}

TEST_F(SplashWindowTest, AClickOrAKeyEndsIt)
{
    SplashWindow     window;
    const QSignalSpy dismissed(&window, &SplashWindow::dismissed);
    const QSignalSpy quits(&window, &SplashWindow::quitRequested);
    window.show();
    int expected = 0;
    for (const Qt::MouseButton button : {Qt::LeftButton, Qt::MiddleButton, Qt::RightButton})
    {
        QTest::mouseClick(&window, button);
        EXPECT_EQ(dismissed.count(), ++expected) << button;
    }
    for (const Qt::Key key :
         {Qt::Key_Space, Qt::Key_Return, Qt::Key_Escape, Qt::Key_Tab, Qt::Key_A, Qt::Key_F5})
    {
        QTest::keyClick(&window, key);
        EXPECT_EQ(dismissed.count(), ++expected) << key;
    }
    press(window, Qt::Key_A, Qt::ShiftModifier);
    EXPECT_EQ(dismissed.count(), ++expected);
    EXPECT_EQ(quits.count(), 0);
}

TEST_F(SplashWindowTest, AKeyForSomethingElseDoesNotEndIt)
{
    SplashWindow     window;
    const QSignalSpy dismissed(&window, &SplashWindow::dismissed);
    const QSignalSpy quits(&window, &SplashWindow::quitRequested);
    for (const Qt::Key key :
         {Qt::Key_Shift, Qt::Key_Control, Qt::Key_Alt, Qt::Key_AltGr, Qt::Key_Meta, Qt::Key_Super_L,
          Qt::Key_Super_R, Qt::Key_CapsLock, Qt::Key_NumLock})
    {
        press(window, key);
    }
    // Alt+Tab, a screenshot, the start's Return that is still held down.
    press(window, Qt::Key_Tab, Qt::AltModifier);
    press(window, Qt::Key_S, Qt::MetaModifier | Qt::ShiftModifier);
    press(window, Qt::Key_C, Qt::ControlModifier);
    press(window, Qt::Key_Return, Qt::NoModifier, true);
    EXPECT_EQ(dismissed.count(), 0);
    EXPECT_EQ(quits.count(), 0);
}

TEST_F(SplashWindowTest, TheShortcutOfQuitAndAClosedWindowQuit)
{
    SplashWindow     window;
    const QSignalSpy dismissed(&window, &SplashWindow::dismissed);
    const QSignalSpy quits(&window, &SplashWindow::quitRequested);
    window.show();
    press(window, Qt::Key_Q, Qt::ControlModifier);
    EXPECT_EQ(quits.count(), 1);
    window.close();
    EXPECT_EQ(quits.count(), 2);
    EXPECT_EQ(dismissed.count(), 0);
}

}  // namespace

}  // namespace QtRocket::Gui
