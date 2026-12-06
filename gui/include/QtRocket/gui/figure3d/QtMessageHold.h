#pragma once

#include <vector>

#include <QString>

namespace QtRocket::Gui
{

/// Holds Qt's warnings back while it lives: the messages of warning and critical level that Qt or
/// anything else logs (qWarning(), qCritical(), from any thread) are kept for release() instead of
/// reaching the message handler; debug, info and fatal messages go on to it. GlSupport::probe()
/// holds them while it makes its surface and context, so that a platform whose OpenGL fails says
/// why in the probe's reason, silently (Windows' "Unable to create a GL Context", xcb without GLX
/// "Cannot create platform OpenGL context, neither GLX nor EGL are enabled", "This plugin does not
/// support createPlatformOpenGLContext!" of linuxfb, vnc and the like); the gl suites' fixture
/// holds them while it makes its context, for the reason of a skip.
///
/// It installs a message handler (qInstallMessageHandler()), process-wide state, and gives the
/// handler before back in release() or its destructor: never left behind. One at a time (a second
/// while one lives is a BugError), made and released on one thread (the GUI thread). Neither copied
/// nor moved.
class QtMessageHold
{
public:
    /// Starts holding.
    QtMessageHold();
    /// release(), when that was not done.
    ~QtMessageHold();
    QtMessageHold(const QtMessageHold&)            = delete;
    QtMessageHold& operator=(const QtMessageHold&) = delete;
    QtMessageHold(QtMessageHold&&)                 = delete;
    QtMessageHold& operator=(QtMessageHold&&)      = delete;

    /// Gives the messages back to the handler before (once) and returns the messages held until
    /// now, in the order they came, each as "<category>: <message>" (the message alone for the
    /// default category); nothing after the first call.
    [[nodiscard]] std::vector<QString> release();

private:
    bool m_holding = true;
};

}  // namespace QtRocket::Gui
