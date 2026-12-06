#include "OpenGlTestSupport.h"

#include <cstddef>
#include <cstring>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QGuiApplication>
#include <QImage>
#include <QMessageLogContext>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QOpenGLVersionFunctionsFactory>
#include <QSize>
#include <QString>
#include <QtEnvironmentVariables>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// How many errors takeErrors() reads at most.
constexpr int kMaximumErrors = 64;

/// Qt's messages of warning level and above while a MessageHold lives, and the handler they are
/// held back from (the tests' one, ExpectedQtMessage's). Qt may log from any thread.
struct HeldMessages
{
    std::mutex               mutex;
    std::vector<std::string> messages;
    QtMessageHandler         previous = nullptr;
};

[[nodiscard]] HeldMessages& heldMessages()
{
    static HeldMessages s_held;
    return s_held;
}

/// The message handler while a MessageHold lives: a warning, critical or fatal message is held,
/// a debug or info message goes on to the handler before.
void holdMessage(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    HeldMessages&    held     = heldMessages();
    QtMessageHandler previous = nullptr;
    {
        const std::scoped_lock lock(held.mutex);
        if (type != QtDebugMsg && type != QtInfoMsg)
        {
            held.messages.push_back(message.toStdString());
            return;
        }
        previous = held.previous;
    }
    if (previous != nullptr)
    {
        previous(type, context, message);
    }
}

/// Holds Qt's warnings back while it lives (one at a time), for the reason of a context that
/// cannot be made: without OpenGL a platform may warn (Windows' "Unable to create a GL Context"),
/// which would fail a test that is to be skipped.
class MessageHold
{
public:
    MessageHold()
    {
        HeldMessages&          held = heldMessages();
        const std::scoped_lock lock(held.mutex);
        held.messages.clear();
        held.previous = qInstallMessageHandler(&holdMessage);
    }
    ~MessageHold() { static_cast<void>(release()); }
    MessageHold(const MessageHold&)            = delete;
    MessageHold& operator=(const MessageHold&) = delete;
    MessageHold(MessageHold&&)                 = delete;
    MessageHold& operator=(MessageHold&&)      = delete;

    /// Gives the messages back to the handler before (once), and the messages held until now.
    [[nodiscard]] std::vector<std::string> release()
    {
        HeldMessages&          held = heldMessages();
        const std::scoped_lock lock(held.mutex);
        if (m_holding)
        {
            static_cast<void>(qInstallMessageHandler(held.previous));
            held.previous = nullptr;
            m_holding     = false;
        }
        return std::exchange(held.messages, {});
    }

private:
    bool m_holding = true;
};

/// The string OpenGL gives for @p name (GL_RENDERER, ...), empty for none.
[[nodiscard]] std::string openGlString(QOpenGLFunctions_3_2_Core& functions, GLenum name)
{
    const void* const text = functions.glGetString(name);
    return text != nullptr ? std::string(static_cast<const char*>(text)) : std::string();
}

/// The profile of the profile mask @p mask, in words.
[[nodiscard]] std::string_view profileName(int mask)
{
    if ((mask & GL_CONTEXT_CORE_PROFILE_BIT) != 0)
    {
        return "core";
    }
    if ((mask & GL_CONTEXT_COMPATIBILITY_PROFILE_BIT) != 0)
    {
        return "compatibility";
    }
    return "no";
}

/// @p errors as "0x0500, 0x0502".
[[nodiscard]] std::string describeErrors(const std::vector<GLenum>& errors)
{
    std::string text;
    for (const GLenum error : errors)
    {
        text += std::format("{}0x{:04X}", text.empty() ? "" : ", ", error);
    }
    return text;
}

/// @p messages joined by "; ".
[[nodiscard]] std::string joinMessages(const std::vector<std::string>& messages)
{
    std::string text;
    for (const std::string& message : messages)
    {
        text += (text.empty() ? "" : "; ") + message;
    }
    return text;
}

/// The name of the platform Qt runs on ("offscreen", "xcb", "cocoa", "windows").
[[nodiscard]] std::string platformName()
{
    return QGuiApplication::platformName().toStdString();
}

}  // namespace

void OpenGlTest::SetUp()
{
    GuiTest::SetUp();
    if (const std::optional<std::string> problem = makeContextCurrent(); problem.has_value())
    {
        releaseContext();
        if (qEnvironmentVariableIsSet("QTROCKET_REQUIRE_OPENGL"))
        {
            GTEST_FAIL() << "no OpenGL 3.2 context with the core profile, which "
                            "QTROCKET_REQUIRE_OPENGL requires: "
                         << *problem;
        }
        GTEST_SKIP() << "no OpenGL 3.2 context with the core profile: " << *problem;
    }
    recordContext();
}

void OpenGlTest::TearDown()
{
    releaseContext();
    GuiTest::TearDown();
}

QOpenGLContext& OpenGlTest::context() const
{
    QTROCKET_ASSERT(m_context != nullptr);
    return *m_context;
}

QOpenGLFunctions_3_2_Core& OpenGlTest::functions() const
{
    QTROCKET_ASSERT(m_functions != nullptr);
    return *m_functions;
}

GlFunctions OpenGlTest::currentGlFunctions() const
{
    QTROCKET_ASSERT(QOpenGLContext::currentContext() == m_context.get());
    const Result<GlFunctions> found = GlFunctions::current();
    QTROCKET_ASSERT(found.has_value());
    return *found;
}

std::vector<GLenum> OpenGlTest::takeErrors() const
{
    std::vector<GLenum> errors;
    for (int count = 0; count < kMaximumErrors; ++count)
    {
        const GLenum error = functions().glGetError();
        if (error == GL_NO_ERROR)
        {
            break;
        }
        errors.push_back(error);
    }
    return errors;
}

void OpenGlTest::expectNoError(std::string_view where) const
{
    const std::vector<GLenum> errors = takeErrors();
    EXPECT_TRUE(errors.empty()) << "OpenGL errors " << where << ": " << describeErrors(errors);
}

GLint OpenGlTest::integerState(GLenum name) const
{
    GLint value = 0;
    functions().glGetIntegerv(name, &value);
    return value;
}

GLint OpenGlTest::textureInternalFormat(GLuint texture) const
{
    QOpenGLFunctions_3_2_Core& gl       = functions();
    const GLint                previous = integerState(GL_TEXTURE_BINDING_2D);
    GLint                      format   = 0;
    gl.glBindTexture(GL_TEXTURE_2D, texture);
    gl.glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &format);
    gl.glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous));
    return format;
}

QImage OpenGlTest::readFramebuffer(GLuint framebuffer, QSize size) const
{
    QOpenGLFunctions_3_2_Core& gl       = functions();
    GLint                      previous = 0;
    gl.glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previous);
    gl.glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
    gl.glReadBuffer(GL_COLOR_ATTACHMENT0);
    const auto                 rowBytes = static_cast<std::size_t>(size.width()) * 4U;
    std::vector<unsigned char> pixels(rowBytes * static_cast<std::size_t>(size.height()));
    gl.glReadPixels(0, 0, size.width(), size.height(), GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    gl.glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previous));
    // OpenGL's rows go bottom up, QImage's top down.
    QImage image(size, QImage::Format_RGBA8888);
    for (int row = 0; row < size.height(); ++row)
    {
        const std::size_t first = static_cast<std::size_t>(size.height() - 1 - row) * rowBytes;
        std::memcpy(image.scanLine(row), &pixels[first], rowBytes);
    }
    return image;
}

std::optional<std::string> OpenGlTest::makeContextCurrent()
{
    std::optional<std::string> problem;
    std::vector<std::string>   warnings;
    {
        MessageHold hold;
        m_surface = std::make_unique<QOffscreenSurface>();
        m_surface->create();
        m_context = std::make_unique<QOpenGLContext>();
        if (!m_surface->isValid())
        {
            problem = std::format("no offscreen surface on the platform {}", platformName());
        }
        else if (!m_context->create())
        {
            problem = std::format("no context on the platform {}", platformName());
        }
        else if (!m_context->makeCurrent(m_surface.get()))
        {
            problem = std::format("the context cannot be made current on the platform {}",
                                  platformName());
        }
        warnings = hold.release();
    }
    if (problem.has_value())
    {
        return warnings.empty() ? *problem
                                : std::format("{} (Qt: {})", *problem, joinMessages(warnings));
    }
    for (const std::string& warning : warnings)
    {
        ADD_FAILURE() << "Qt warned while the OpenGL context was made: " << warning;
    }
    return checkContext();
}

std::optional<std::string> OpenGlTest::checkContext()
{
    if (m_context->isOpenGLES())
    {
        return std::string("an OpenGL ES context");
    }
    m_functions = QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_3_2_Core>(m_context.get());
    if (m_functions == nullptr)
    {
        return std::format("no OpenGL 3.2 core functions for a context of version {}.{}",
                           m_context->format().majorVersion(), m_context->format().minorVersion());
    }
    QOpenGLFunctions_3_2_Core& gl = *m_functions;
    m_info.vendor                 = openGlString(gl, GL_VENDOR);
    m_info.renderer               = openGlString(gl, GL_RENDERER);
    m_info.version                = openGlString(gl, GL_VERSION);
    gl.glGetIntegerv(GL_MAJOR_VERSION, &m_info.majorVersion);
    gl.glGetIntegerv(GL_MINOR_VERSION, &m_info.minorVersion);
    gl.glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &m_info.profileMask);
    if (const std::vector<GLenum> errors = takeErrors(); !errors.empty())
    {
        return std::format("OpenGL errors while the context was asked what it is: {}",
                           describeErrors(errors));
    }
    if (std::pair(m_info.majorVersion, m_info.minorVersion) < std::pair(3, 2))
    {
        return std::format("OpenGL {}.{} ({})", m_info.majorVersion, m_info.minorVersion,
                           m_info.version);
    }
    // The offscreen platform's GLX gives a compatibility profile whatever is asked.
    if ((m_info.profileMask & GL_CONTEXT_CORE_PROFILE_BIT) == 0 && platformName() != "offscreen")
    {
        return std::format("a {} profile on the platform {} ({})", profileName(m_info.profileMask),
                           platformName(), m_info.version);
    }
    return std::nullopt;
}

void OpenGlTest::recordContext() const
{
    RecordProperty("gl_vendor", m_info.vendor);
    RecordProperty("gl_renderer", m_info.renderer);
    RecordProperty("gl_version", m_info.version);
    RecordProperty("gl_profile", std::string(profileName(m_info.profileMask)));
    static std::once_flag s_printed;
    std::call_once(s_printed, [this] {
        std::println(
            "The gl suites' OpenGL: GL_VENDOR {}, GL_RENDERER {}, GL_VERSION {}, the {} "
            "profile (GL_CONTEXT_PROFILE_MASK {}), on the platform {}",
            m_info.vendor, m_info.renderer, m_info.version, profileName(m_info.profileMask),
            m_info.profileMask, platformName());
    });
}

void OpenGlTest::releaseContext()
{
    if (m_context != nullptr)
    {
        m_context->doneCurrent();
    }
    m_functions = nullptr;
    m_context.reset();
    m_surface.reset();
}

}  // namespace QtRocket::Gui::Test
