#pragma once

#include <QSize>
#include <QWidget>

class QCloseEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;

namespace QtRocket::Gui
{

/// The window of the splash (StartupSplash): the program's icon, its name, the version and the
/// copyright line of the About dialog, drawn in code. OpenRocket's picture says "OpenRocket"
/// (swing/src/main/resources/pix/splashscreen.png) and is not used.
///
/// Its colours are its own, so that it can be read before the theme is known and on every desktop.
/// Everything is drawn at the screen's own resolution; only the icon, whose largest picture has
/// 256 pixels, is enlarged where the screen's scale is above 2.
///
/// A dialog without a frame, by its window type, and neither Qt::Window nor Qt::SplashScreen (Qt
/// 6.12.1). The first Qt::Window shown takes Qt's options -qwindowgeometry and -qwindowtitle, which
/// are for the first design's window (QWindowPrivate::setVisible()). A Qt::SplashScreen gets no
/// keys on macOS, where it also lies above the windows of every program (QNSWindow
/// canBecomeKeyWindow, QCocoaWindow::windowLevel()), and none from KWin on X11.
class SplashWindow final : public QWidget
{
    Q_OBJECT

public:
    /// The size, in device-independent pixels.
    static constexpr QSize kSize{480, 240};

    /// The window, not shown yet, in the middle of the primary screen. On Wayland no program places
    /// its windows; the desktop does.
    SplashWindow();

Q_SIGNALS:
    /// It was painted for the first time.
    void painted();
    /// The user clicked on it or pressed a key. Not for a key that is held down since before, nor
    /// for one that belongs to the desktop or begins a shortcut: Shift, Alt, Ctrl, ... alone, and
    /// a key together with Alt, Ctrl or the Windows or Command key.
    void dismissed();
    /// The user wants to end the program: the window was closed (Alt+F4, "Close" of the task bar),
    /// or the shortcut of File > Quit pressed (Ctrl+Q; Cmd+Q on macOS, unless the menu bar hears
    /// it first).
    void quitRequested();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    /// Whether painted() was emitted.
    bool m_painted{false};
};

}  // namespace QtRocket::Gui
