// The gl suites' own environment (Milestone 6, the ctest gui.opengl alone): the context their
// fixture makes (OpenGlTest: OpenGL 3.2 or newer, the core profile but on the offscreen platform),
// what GuiTestMain.cpp sets up for their process, a framebuffer object cleared and one drawn into
// through a minimal shader program, read back for the two checks of a frame U-M6-4 allows (the
// frame is not uniformly the background colour; the drawn bounding box within +-2 pixels of where
// the CPU puts it). No colour of a drawn pixel is compared.

#include <array>
#include <initializer_list>
#include <utility>

#include <QByteArray>
#include <QGuiApplication>
#include <QImage>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions_3_2_Core>
#include <QOpenGLShader>
#include <QOpenGLShaderProgram>
#include <QPoint>
#include <QRect>
#include <QRgb>
#include <QSize>
#include <QString>
#include <QSurfaceFormat>
#include <QtEnvironmentVariables>

#include <gtest/gtest.h>

#include "FrameCoverage.h"
#include "OpenGlTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

using OpenGlEnvironmentTest = OpenGlTest;

/// The size of the frames: not square, so that a swapped axis shows.
constexpr QSize kFrameSize(256, 128);
/// The colour the frames are cleared with: channels of 0 and 1, exact in every format.
constexpr QRgb kClearColour = qRgb(0, 0, 255);

/// GLSL 1.40, as OpenRocket's shaders: a position in clip space.
[[nodiscard]] QByteArray vertexShader()
{
    return QByteArrayLiteral(
        "#version 140\n"
        "in vec2 position;\n"
        "void main()\n"
        "{\n"
        "    gl_Position = vec4(position, 0.0, 1.0);\n"
        "}\n");
}

/// GLSL 1.40, with OpenRocket's output name FragColor.
[[nodiscard]] QByteArray fragmentShader()
{
    return QByteArrayLiteral(
        "#version 140\n"
        "out vec4 FragColor;\n"
        "void main()\n"
        "{\n"
        "    FragColor = vec4(1.0, 1.0, 0.0, 1.0);\n"
        "}\n");
}

/// Expects each of the variables @p names unset.
void expectUnset(std::initializer_list<const char*> names)
{
    for (const char* name : names)
    {
        EXPECT_FALSE(qEnvironmentVariableIsSet(name)) << name;
    }
}

/// A quad in clip space, x from -0.5 to 0.25, y from -0.25 to 0.5, in a vertex array and buffer of
/// its own (released with it, the context current), drawn as a triangle strip through attribute 0.
class Quad
{
public:
    explicit Quad(QOpenGLFunctions_3_2_Core& functions) : m_functions(&functions)
    {
        static constexpr std::array<float, 8> kCorners{-0.5F, -0.25F, 0.25F, -0.25F,
                                                       -0.5F, 0.5F,   0.25F, 0.5F};
        m_functions->glGenVertexArrays(1, &m_vertexArray);
        m_functions->glBindVertexArray(m_vertexArray);
        m_functions->glGenBuffers(1, &m_buffer);
        m_functions->glBindBuffer(GL_ARRAY_BUFFER, m_buffer);
        m_functions->glBufferData(GL_ARRAY_BUFFER,
                                  static_cast<GLsizeiptr>(kCorners.size() * sizeof(float)),
                                  kCorners.data(), GL_STATIC_DRAW);
        m_functions->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        m_functions->glEnableVertexAttribArray(0);
        m_functions->glBindVertexArray(0);
    }
    ~Quad()
    {
        m_functions->glDeleteBuffers(1, &m_buffer);
        m_functions->glDeleteVertexArrays(1, &m_vertexArray);
    }
    Quad(const Quad&)            = delete;
    Quad& operator=(const Quad&) = delete;
    Quad(Quad&&)                 = delete;
    Quad& operator=(Quad&&)      = delete;

    /// Draws it with the program bound.
    void draw()
    {
        m_functions->glBindVertexArray(m_vertexArray);
        m_functions->glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        m_functions->glBindVertexArray(0);
    }

    /// The pixels the CPU puts the quad on in a frame of kFrameSize (origin top left): x from
    /// (-0.5 + 1) / 2 * 256 = 64 to (0.25 + 1) / 2 * 256 = 160, y from (1 - 0.5) / 2 * 128 = 32 to
    /// (1 + 0.25) / 2 * 128 = 80, the pixels whose centres lie inside.
    [[nodiscard]] static QRect expectedPixels() { return {QPoint(64, 32), QPoint(159, 79)}; }

private:
    QOpenGLFunctions_3_2_Core* m_functions;
    GLuint                     m_vertexArray = 0;
    GLuint                     m_buffer      = 0;
};

TEST_F(OpenGlEnvironmentTest, MakesADesktopContextOfVersionThreePointTwoOrNewer)
{
    EXPECT_TRUE(context().isValid());
    EXPECT_FALSE(context().isOpenGLES());
    EXPECT_GE(std::pair(contextInfo().majorVersion, contextInfo().minorVersion), std::pair(3, 2));
    EXPECT_FALSE(contextInfo().renderer.empty());
    EXPECT_FALSE(contextInfo().version.empty());
    // The core profile, but on the offscreen platform, whose GLX gives the compatibility one.
    EXPECT_TRUE((contextInfo().profileMask & GL_CONTEXT_CORE_PROFILE_BIT) != 0 ||
                QGuiApplication::platformName() == QStringLiteral("offscreen"))
        << contextInfo().version;
    // What the context says it is: the default format's core profile. On the offscreen platform
    // Qt 6.11 reports the format asked for, whatever GLX gave, and Qt 6.12 the compatibility
    // profile GLX gave.
    const QSurfaceFormat::OpenGLContextProfile profile = context().format().profile();
    EXPECT_TRUE(profile == QSurfaceFormat::CoreProfile ||
                (profile == QSurfaceFormat::CompatibilityProfile &&
                 QGuiApplication::platformName() == QStringLiteral("offscreen")))
        << "profile " << profile << " on " << QGuiApplication::platformName().toStdString();
    expectNoError("after the context was made");
}

TEST_F(OpenGlEnvironmentTest, RunsWithoutTheDesktopSession)
{
    // GuiTestMain.cpp for the gl suites: the display stays (Xvfb's, on Linux), the desktop
    // session's variables go, and Mesa writes no shader cache into the user's ~/.cache.
    EXPECT_TRUE(qEnvironmentVariableIsSet("QTROCKET_TEST_OPENGL"));
    EXPECT_EQ(qEnvironmentVariable("MESA_SHADER_CACHE_DISABLE"), QStringLiteral("true"));
    expectUnset({"WAYLAND_DISPLAY", "XDG_CURRENT_DESKTOP", "DESKTOP_SESSION", "KDE_FULL_SESSION",
                 "GNOME_DESKTOP_SESSION_ID", "XDG_SESSION_TYPE", "DBUS_SESSION_BUS_ADDRESS"});
}

TEST_F(OpenGlEnvironmentTest, AClearedFramebufferIsUniformlyItsColour)
{
    QOpenGLFramebufferObject framebuffer(kFrameSize);
    ASSERT_TRUE(framebuffer.isValid());
    ASSERT_TRUE(framebuffer.bind());
    functions().glViewport(0, 0, kFrameSize.width(), kFrameSize.height());
    functions().glClearColor(0.0F, 0.0F, 1.0F, 1.0F);
    functions().glClear(GL_COLOR_BUFFER_BIT);
    const FrameCoverage coverage =
        frameCoverage(readFramebuffer(framebuffer.handle(), kFrameSize), kClearColour);
    EXPECT_TRUE(coverage.valid);
    EXPECT_EQ(coverage.size, kFrameSize);
    EXPECT_TRUE(coverage.uniform);
    EXPECT_TRUE(framebuffer.release());
    expectNoError("after the framebuffer was cleared and read");
}

TEST_F(OpenGlEnvironmentTest, AQuadDrawnThroughAShaderProgramCoversItsPixels)
{
    QOpenGLFramebufferObject framebuffer(kFrameSize);
    ASSERT_TRUE(framebuffer.isValid());
    ASSERT_TRUE(framebuffer.bind());
    functions().glViewport(0, 0, kFrameSize.width(), kFrameSize.height());
    functions().glClearColor(0.0F, 0.0F, 1.0F, 1.0F);
    functions().glClear(GL_COLOR_BUFFER_BIT);

    QOpenGLShaderProgram program;
    ASSERT_TRUE(program.addShaderFromSourceCode(QOpenGLShader::Vertex, vertexShader()))
        << program.log().toStdString();
    ASSERT_TRUE(program.addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentShader()))
        << program.log().toStdString();
    // The attribute and the output bound before linking, as OpenRocket's GLShader binds them
    // (GLShader.java:131-142): GLSL 1.40 has no layout locations.
    program.bindAttributeLocation("position", 0);
    functions().glBindFragDataLocation(program.programId(), 0, "FragColor");
    ASSERT_TRUE(program.link()) << program.log().toStdString();
    ASSERT_TRUE(program.bind());
    Quad quad(functions());
    quad.draw();
    program.release();

    const FrameCoverage coverage =
        frameCoverage(readFramebuffer(framebuffer.handle(), kFrameSize), kClearColour);
    EXPECT_TRUE(coverage.valid);
    EXPECT_FALSE(coverage.uniform);
    EXPECT_TRUE(boundsWithin(coverage.drawnBounds, Quad::expectedPixels(), 2));
    EXPECT_TRUE(framebuffer.release());
    expectNoError("after the quad was drawn and read");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
