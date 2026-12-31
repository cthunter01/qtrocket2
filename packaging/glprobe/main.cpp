// QtRocket_glprobe: shows a QOpenGLWidget in a window, as QtRocket's 3D view does, with the format
// QtRocket asks for (DefaultSurfaceFormat: OpenGL 3.2, core profile), fills it with a colour, reads
// the colour back and waits until the window has shown the frame. Exit code 0 and one line that
// names the OpenGL and the platform; or 1 and the reason on the standard error. The proof of the
// packages runs it with the Qt inside a package (packaging/glprobe/CMakeLists.txt): a package
// without Qt's plugins for OpenGL starts like any other and shows no 3D view.

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <optional>

#include <QApplication>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QObject>
#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QOpenGLVersionFunctionsFactory>
#include <QOpenGLWidget>
#include <QString>
#include <QTimer>

#include "QtRocket/gui/util/DefaultSurfaceFormat.h"

namespace
{

using Pixel = std::array<GLubyte, 4>;

/// What fills the widget, red, green, blue and alpha: no value which an empty framebuffer has by
/// chance.
constexpr Pixel kColor{51, 102, 204, 255};

/// How long the window may take to show its frame. The proof ends the program after 120 seconds.
constexpr std::chrono::seconds kPatience{60};

/// The OpenGL text @p name, such as GL_RENDERER.
[[nodiscard]] QString openGlText(QOpenGLFunctions_3_2_Core& gl, GLenum name)
{
    const void* const text = gl.glGetString(name);
    return text != nullptr ? QString::fromUtf8(static_cast<const char*>(text))
                           : QStringLiteral("nothing");
}

/// Whether each channel of @p pixel is kColor's, give or take the rounding of the renderer.
[[nodiscard]] bool isTheColor(const Pixel& pixel)
{
    return std::ranges::equal(pixel, kColor, [](GLubyte read, GLubyte drawn) {
        return std::abs(int{read} - int{drawn}) <= 1;
    });
}

/// The window. What it finds is in problem() once painted() says that it has drawn.
class ProbeWidget final : public QOpenGLWidget
{
public:
    /// Whether paintGL() has run.
    [[nodiscard]] bool painted() const noexcept { return m_painted; }
    /// Why the widget is no good for a 3D view, or nothing.
    [[nodiscard]] const std::optional<QString>& problem() const noexcept { return m_problem; }
    /// The OpenGL of the widget's context: its version and its renderer.
    [[nodiscard]] const QString& description() const noexcept { return m_description; }

protected:
    void paintGL() override
    {
        m_painted = true;
        m_problem = drawAndRead();
    }

private:
    /// Fills the widget and reads its middle back: what is wrong, or nothing.
    [[nodiscard]] std::optional<QString> drawAndRead()
    {
        auto* const gl = QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_3_2_Core>(context());
        if (gl == nullptr || !gl->initializeOpenGLFunctions())
        {
            return QStringLiteral("the widget's context has no OpenGL 3.2 core functions");
        }
        m_description = QStringLiteral("OpenGL %1, %2")
                            .arg(openGlText(*gl, GL_VERSION), openGlText(*gl, GL_RENDERER));
        GLint profile = 0;
        gl->glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
        if ((profile & GL_CONTEXT_CORE_PROFILE_BIT) == 0)
        {
            return QStringLiteral("no core profile, but %1").arg(m_description);
        }

        constexpr float kFull = 255.0F;
        gl->glClearColor(
            static_cast<float>(kColor[0]) / kFull, static_cast<float>(kColor[1]) / kFull,
            static_cast<float>(kColor[2]) / kFull, static_cast<float>(kColor[3]) / kFull);
        gl->glClear(GL_COLOR_BUFFER_BIT);
        Pixel pixel{};
        gl->glReadPixels(width() / 2, height() / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        if (const GLenum error = gl->glGetError(); error != GL_NO_ERROR)
        {
            return QStringLiteral("the OpenGL error %1 of %2").arg(error).arg(m_description);
        }
        if (!isTheColor(pixel))
        {
            return QStringLiteral("drew the colour %1 %2 %3 %4 and read %5 %6 %7 %8, with %9")
                .arg(kColor[0])
                .arg(kColor[1])
                .arg(kColor[2])
                .arg(kColor[3])
                .arg(pixel[0])
                .arg(pixel[1])
                .arg(pixel[2])
                .arg(pixel[3])
                .arg(m_description);
        }
        return std::nullopt;
    }

    bool                   m_painted = false;
    std::optional<QString> m_problem;
    QString                m_description;
};

/// Writes @p line to @p stream.
void write(std::FILE* stream, const QString& line)
{
    static_cast<void>(std::fputs(QStringLiteral("%1\n").arg(line).toUtf8().constData(), stream));
}

/// Shows the window until it has shown a frame: what is wrong, or nothing with the OpenGL in @p
/// description.
[[nodiscard]] std::optional<QString> probe(QString& description)
{
    // First without a window: the reason is a plain one then.
    if (QOpenGLContext context; !context.create())
    {
        return QStringLiteral("Qt makes no OpenGL context here");
    }
    ProbeWidget widget;
    // The window is composed and shown: a widget can draw into its own framebuffer without that.
    QObject::connect(&widget, &QOpenGLWidget::frameSwapped, &widget, [&widget] {
        if (widget.painted())
        {
            QCoreApplication::exit(0);
        }
    });
    QTimer::singleShot(kPatience, &widget, [] { QCoreApplication::exit(1); });
    widget.resize(320, 240);
    widget.show();
    if (QApplication::exec() != 0)
    {
        return QStringLiteral("no frame was shown within %1 seconds%2")
            .arg(kPatience.count())
            .arg(widget.painted() ? QStringLiteral(", though one was drawn") : QString());
    }
    description = widget.description();
    return widget.problem();
}

}  // namespace

int main(int argc, char** argv)
{
    QtRocket::Gui::DefaultSurfaceFormat::apply();
    const QApplication application(argc, argv);
    QString            description;
    const QString      platform = QGuiApplication::platformName();
    if (const std::optional<QString> problem = probe(description); problem.has_value())
    {
        write(stderr,
              QStringLiteral("QtRocket_glprobe: on the platform %1: %2").arg(platform, *problem));
        return 1;
    }
    write(stdout, QStringLiteral("%1, drawn on the platform %2").arg(description, platform));
    return 0;
}
