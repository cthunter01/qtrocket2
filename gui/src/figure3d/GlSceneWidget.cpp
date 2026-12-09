#include "QtRocket/gui/figure3d/GlSceneWidget.h"

#include <expected>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QDebug>
#include <QEvent>
#include <QImage>
#include <QMessageLogContext>
#include <QObject>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QOpenGLFunctions_3_2_Core>
#include <QOpenGLWidget>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/gui/figure3d/QtMessageHold.h"
#include "QtRocket/gui/figure3d/RealisticRenderer.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/View3DFrame.h"
#include "QtRocket/gui/util/View3DSurfaceHost.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the widget's reports (Guard).
[[nodiscard]] QString callbackContext()
{
    return QStringLiteral("3D view's OpenGL surface");
}

/// The renderer's input of the host's @p frame (the same pointers, valid during the paint).
[[nodiscard]] RealisticRenderer::FrameInput inputOf(const View3DFrame& frame)
{
    return RealisticRenderer::FrameInput{
        .objects       = frame.objects,
        .selection     = frame.selection,
        .configuration = frame.configuration,
        .frame         = frame.frame,
        .preferences   = frame.preferences,
        .camera        = frame.camera,
        .rotation      = frame.rotation,
        .lights        = frame.lights,
        .carets =
            RealisticRenderer::DesignCarets{
                .cg = frame.carets.cg, .cp = frame.carets.cp, .length = frame.carets.length},
        .displayScale = frame.displayScale};
}

/// @p reason with Qt's @p messages, held back while it came about: "<reason> (Qt: <messages>)",
/// as GlSupport::availability() gives a context's failure.
[[nodiscard]] QString withQtMessages(const QString& reason, const std::vector<QString>& messages)
{
    if (messages.empty())
    {
        return reason;
    }
    const QStringList list(messages.begin(), messages.end());
    return QStringLiteral("%1 (Qt: %2)").arg(reason, list.join(QStringLiteral("; ")));
}

/// The format of a capture's framebuffer object: one 8-bit RGBA colour texture (GL_RGBA8: the
/// gamma present writes sRGB values into it as they are), no depth, no multisampling.
[[nodiscard]] QOpenGLFramebufferObjectFormat captureFormat()
{
    QOpenGLFramebufferObjectFormat format;
    format.setAttachment(QOpenGLFramebufferObject::NoAttachment);
    format.setSamples(0);
    format.setTextureTarget(GL_TEXTURE_2D);
    format.setInternalTextureFormat(GL_RGBA8);
    return format;
}

/// The widget's context made current for a capture (makeCurrent()) and released when it goes
/// (doneCurrent()), also when the capture throws.
class CurrentContext
{
public:
    explicit CurrentContext(QOpenGLWidget& widget) : m_widget(&widget) { m_widget->makeCurrent(); }
    ~CurrentContext() { m_widget->doneCurrent(); }
    CurrentContext(const CurrentContext&)            = delete;
    CurrentContext& operator=(const CurrentContext&) = delete;
    CurrentContext(CurrentContext&&)                 = delete;
    CurrentContext& operator=(CurrentContext&&)      = delete;

private:
    QOpenGLWidget* m_widget;
};

/// The framebuffer bindings of the current context when it is made (GL_DRAW_FRAMEBUFFER_BINDING
/// and GL_READ_FRAMEBUFFER_BINDING: after the widget's makeCurrent(), its own framebuffer object,
/// which Qt records as bound) bound again when it goes, also when the capture throws, as
/// captureResolvedFramebuffer() binds its previousFramebuffer again (OpenRocket restores the
/// binding it found there, where it binds 0 elsewhere).
class FramebufferBindings
{
public:
    explicit FramebufferBindings(const GlFunctions& gl) : m_gl(&gl)
    {
        gl->glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &m_draw);
        gl->glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &m_read);
    }
    ~FramebufferBindings()
    {
        (*m_gl)->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(m_draw));
        (*m_gl)->glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(m_read));
    }
    FramebufferBindings(const FramebufferBindings&)            = delete;
    FramebufferBindings& operator=(const FramebufferBindings&) = delete;
    FramebufferBindings(FramebufferBindings&&)                 = delete;
    FramebufferBindings& operator=(FramebufferBindings&&)      = delete;

private:
    const GlFunctions* m_gl;
    GLint              m_draw{0};
    GLint              m_read{0};
};

/// captureResolvedFramebuffer() and bufferToImage(): the colour attachment 0 of @p framebuffer,
/// @p width x @p height pixels, read as 8-bit RGBA (glReadPixels(), with a pack alignment of 4
/// for the read and the previous one restored) and turned top down (OpenGL's rows go bottom up);
/// Format_RGBA8888_Premultiplied, as the frame's colours are premultiplied by its alpha. Leaves
/// @p framebuffer bound for reading. A null image when Qt cannot make one that large.
[[nodiscard]] QImage readBack(const GlFunctions& gl, GLuint framebuffer, int width, int height)
{
    QImage image(width, height, QImage::Format_RGBA8888_Premultiplied);
    if (image.isNull())
    {
        return image;
    }
    gl->glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
    gl->glReadBuffer(GL_COLOR_ATTACHMENT0);
    GLint packAlignment = 4;
    gl->glGetIntegerv(GL_PACK_ALIGNMENT, &packAlignment);
    gl->glPixelStorei(GL_PACK_ALIGNMENT, 4);
    // A row of 4-byte pixels is QImage's whole line (32-bit aligned): the image's bits take the
    // rows as they come.
    gl->glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, image.bits());
    gl->glPixelStorei(GL_PACK_ALIGNMENT, packAlignment);
    // QImage::mirrored() is Qt 6.8's (flipped() comes with 6.9): vertically.
    return std::move(image).mirrored(false, true);
}

/// A capture's failure for @p reason.
[[nodiscard]] std::unexpected<Error> captureFailure(const QString& reason)
{
    return QtRocket::fail(ErrorCode::UNKNOWN, QtStrings::toUtf8(reason));
}

}  // namespace

GlSceneWidget::GlSceneWidget(View3DSurfaceHost& host, int maxTextureSize,
                             RendererFactory rendererFactory, QWidget* parent)
  : QOpenGLWidget(parent),
    m_host(&host),
    m_textureLookup(maxTextureSize, DecalTextureLookup::imagesOf(host.document())),
    m_textureLoadCheck(m_textureLookup.loadCheck()),
    m_rendererFactory(std::move(rendererFactory))
{
    QTROCKET_ASSERT(m_rendererFactory != nullptr);
    setObjectName(QStringLiteral("glSceneWidget"));
    // The view's keys need the focus (a QOpenGLWidget takes none by default).
    setFocusPolicy(Qt::StrongFocus);
}

GlSceneWidget::GlSceneWidget(View3DSurfaceHost& host, int maxTextureSize, QWidget* parent)
  : GlSceneWidget(host, maxTextureSize, applicationRenderers(), parent)
{
}

GlSceneWidget::~GlSceneWidget()
{
    // The renderer released with its context current, before QOpenGLWidget's destructor deletes the
    // context (whose aboutToBeDestroyed() must not reach this half-destroyed widget any more).
    QObject::disconnect(m_contextConnection);
    static_cast<void>(Guard::run([this] { releaseRenderer(); }, callbackContext()));
}

GlSceneWidget::RendererFactory GlSceneWidget::applicationRenderers()
{
    return [](const GlFunctions& gl, DecalTextureLookup& textureLookup,
              const RenderingConfiguration& configuration, int framebufferWidth,
              int framebufferHeight) {
        return RealisticRenderer::create(gl, textureLookup, configuration, framebufferWidth,
                                         framebufferHeight);
    };
}

void GlSceneWidget::requestFrame()
{
    if (!hasFailed())
    {
        update();
    }
}

QString GlSceneWidget::noContextReason()
{
    return QStringLiteral("the 3D view's OpenGL widget got no OpenGL context");
}

QString GlSceneWidget::internalErrorReason()
{
    return QStringLiteral("the 3D view failed while initializing or rendering (an internal error)");
}

QString GlSceneWidget::noContextYetReason()
{
    return QStringLiteral("the 3D view's OpenGL widget has no OpenGL context yet");
}

QString GlSceneWidget::noFrameReason()
{
    return QStringLiteral("the 3D view draws no frame now");
}

// ------------------------------------------------------------------------------ the capture

Result<QImage> GlSceneWidget::captureFrame()
{
    // RocketFigure3d.captureImage(): nothing of a canvas that failed or was never initialized.
    if (hasFailed())
    {
        return captureFailure(failureReason());
    }
    if (!isValid())
    {
        return captureFailure(noContextYetReason());
    }
    std::optional<Result<QImage>> captured;
    if (!Guard::run([this, &captured] { captured.emplace(captureInContext()); }, callbackContext()))
    {
        // As an exception out of a paint: reported, and the widget fails.
        fail(internalErrorReason());
        return captureFailure(internalErrorReason());
    }
    QTROCKET_ASSERT(captured.has_value());
    return std::move(*captured);
}

Result<QImage> GlSceneWidget::captureInContext()
{
    const CurrentContext current(*this);
    // handlePendingResize(), as at a paint: the host knows the sizes before it gives the frame.
    reportSize(false);
    const std::optional<View3DFrame> frame = m_host->frame(*this);
    if (!frame.has_value())
    {
        return captureFailure(noFrameReason());
    }
    if (m_renderer == nullptr && !makeRenderer(*frame))
    {
        return captureFailure(failureReason());
    }
    const Result<GlFunctions> gl = GlFunctions::current();
    if (!gl.has_value())
    {
        fail(QtStrings::fromUtf8(gl.error().message));
        return captureFailure(failureReason());
    }
    // What Qt or the last frame left is not the capture's (a lone transient
    // GL_INVALID_FRAMEBUFFER_OPERATION goes, as before a frame); any other error fails the widget,
    // as it would fail the next paint ("before 3D view frame": RealisticRenderer::render()), which
    // finds none once this check drained it.
    if (const Result<void> begun = GlErrors::beginResourceCreation(*gl, "3D view capture");
        !begun.has_value())
    {
        fail(QtStrings::fromUtf8(begun.error().message));
        return captureFailure(failureReason());
    }

    QImage image;
    {
        // The bindings found (the widget's framebuffer object) bound again when the capture ends,
        // after its framebuffer object is deleted.
        const FramebufferBindings bindings(*gl);
        // The capture's own framebuffer object, made and deleted with the context current.
        std::vector<QString>                    messages;
        std::optional<QOpenGLFramebufferObject> target;
        {
            QtMessageHold hold;
            target.emplace(frame->frame.framebufferWidth, frame->frame.framebufferHeight,
                           captureFormat());
            messages = hold.release();
        }
        if (!target->isValid())
        {
            static_cast<void>(GlErrors::drainErrors(*gl));
            return captureFailure(withQtMessages(
                QStringLiteral("the 3D view's capture framebuffer could not be made"), messages));
        }
        for (const QString& message : messages)
        {
            qWarning().noquote() << message;
        }
        if (Result<void> made = GlErrors::check(*gl, "3D view capture framebuffer");
            !made.has_value())
        {
            return std::unexpected(made.error());
        }

        // handleExport(): renderer.render(sceneView, true), the frame presented into the
        // capture's framebuffer object (the gamma pass), then read back.
        const Result<void> drawn = m_renderer->render(inputOf(*frame), target->handle());
        if (!drawn.has_value())
        {
            // A frame that fails as a paint's: the widget fails.
            fail(QtStrings::fromUtf8(drawn.error().message));
            return captureFailure(failureReason());
        }
        image = readBack(*gl, target->handle(), frame->frame.framebufferWidth,
                         frame->frame.framebufferHeight);
    }
    // No error left for the next frame ("before 3D view frame"): the readback's own, and the
    // bindings' restore, fail the capture.
    if (Result<void> checked = GlErrors::check(*gl, "3D view capture"); !checked.has_value())
    {
        return std::unexpected(checked.error());
    }
    if (image.isNull())
    {
        return captureFailure(QStringLiteral("the 3D view's capture could not be read back"));
    }
    // Straight alpha (bufferToImage(): TYPE_INT_ARGB; Qt divides by the alpha as the bytes are).
    image = std::move(image).convertToFormat(QImage::Format_ARGB32);
    image.setDevicePixelRatio(1.0);
    ++m_framesCaptured;
    return image;
}

// ------------------------------------------------------------------- the OpenGL callbacks

template <class Body>
void GlSceneWidget::guardedCallback(Body&& body)
{
    if (hasFailed())
    {
        return;
    }
    if (!Guard::run(std::forward<Body>(body), callbackContext()))
    {
        fail(internalErrorReason());
    }
}

void GlSceneWidget::initializeGL()
{
    guardedCallback([this] { initializeContext(); });
}

void GlSceneWidget::resizeGL(int /*width*/, int /*height*/)
{
    // Qt gives the logical size; the framebuffer is the size times the device pixel ratio.
    guardedCallback([this] { reportSize(true); });
}

void GlSceneWidget::paintGL()
{
    guardedCallback([this] { paintFrame(); });
}

bool GlSceneWidget::event(QEvent* event)
{
    const bool handled = QOpenGLWidget::event(event);
    switch (event->type())
    {
        case QEvent::Show:
        case QEvent::Resize:
            scheduleContextCheck();
            break;
        case QEvent::DevicePixelRatioChange:
            // Qt made the framebuffer object again at the new ratio, without resizeGL().
            if (isValid())
            {
                guardedCallback([this] { reportSize(false); });
            }
            break;
        default:
            break;
    }
    return handled;
}

void GlSceneWidget::initializeContext()
{
    // A renderer of a context that went without telling (its names went with it): forgotten.
    m_renderer.reset();
    QObject::disconnect(m_contextConnection);
    m_contextConnection = connect(context(), &QOpenGLContext::aboutToBeDestroyed, this,
                                  guarded([this] { releaseRenderer(); }, callbackContext()));
    const Result<GlFunctions> gl = GlFunctions::current();
    if (!gl.has_value())
    {
        fail(QtStrings::fromUtf8(gl.error().message));
        return;
    }
    // GLScenePanel.configureGlState(): before anything is made or drawn.
    GlSceneState::configure(*gl);
    // handlePendingResize(): Qt makes a context at a grab without resizeGL(), at the widget's size
    // of the moment, which the host may not know yet (a widget resized while it was hidden).
    reportSize(false);
    // GLScenePanel.createScene(): the renderer, when the host has a frame now (it made its scene
    // before the widget was shown); else at the first paint that has one.
    if (const std::optional<View3DFrame> frame = m_host->frame(*this); frame.has_value())
    {
        static_cast<void>(makeRenderer(*frame));
    }
}

void GlSceneWidget::paintFrame()
{
    // paintGL()'s handlePendingResize(): the sizes compared at every paint, as Qt makes the
    // widget's framebuffer object again without resizeGL() (a grab of a widget resized while it
    // was hidden, a new device pixel ratio).
    reportSize(false);
    const std::optional<View3DFrame> frame = m_host->frame(*this);
    if (!frame.has_value())
    {
        return;
    }
    if (m_renderer == nullptr && !makeRenderer(*frame))
    {
        return;
    }
    // renderer.render(sceneView, true), then presentResolvedToCurrentFramebuffer(): into the
    // widget's framebuffer object, which Qt bound for the paint.
    const Result<void> drawn = m_renderer->render(inputOf(*frame), defaultFramebufferObject());
    if (!drawn.has_value())
    {
        fail(QtStrings::fromUtf8(drawn.error().message));
        return;
    }
    ++m_framesRendered;
}

bool GlSceneWidget::makeRenderer(const View3DFrame& frame)
{
    const Result<GlFunctions> gl = GlFunctions::current();
    if (!gl.has_value())
    {
        fail(QtStrings::fromUtf8(gl.error().message));
        return false;
    }
    // The flags Qt's own setup may have left (a transient GL_INVALID_FRAMEBUFFER_OPERATION of the
    // native window's) cleared, so that the renderer's check sees its own errors alone.
    if (const Result<void> begun = GlErrors::beginResourceCreation(*gl, "3D view initialization");
        !begun.has_value())
    {
        fail(QtStrings::fromUtf8(begun.error().message));
        return false;
    }
    std::vector<QString>                       messages;
    Result<std::unique_ptr<RealisticRenderer>> made = [&] {
        QtMessageHold                              hold;
        Result<std::unique_ptr<RealisticRenderer>> renderer =
            m_rendererFactory(*gl, m_textureLookup, *frame.configuration,
                              frame.frame.framebufferWidth, frame.frame.framebufferHeight);
        messages = hold.release();
        return renderer;
    }();
    if (!made.has_value())
    {
        fail(withQtMessages(QtStrings::fromUtf8(made.error().message), messages));
        return false;
    }
    // Nothing failed: what Qt said meanwhile is given back to the log.
    for (const QString& message : messages)
    {
        qWarning().noquote() << message;
    }
    m_renderer = std::move(*made);
    ++m_renderersMade;
    return true;
}

void GlSceneWidget::releaseRenderer()
{
    if (m_renderer == nullptr)
    {
        return;
    }
    // cleanupGLResources(): with the context current (Qt lets a slot of aboutToBeDestroyed() make
    // it current, as the destructor does).
    makeCurrent();
    m_renderer->release();
    m_renderer.reset();
    doneCurrent();
}

void GlSceneWidget::reportSize(bool always)
{
    const QSize                   windowSize      = size();
    const QSize                   framebufferSize = size() * devicePixelRatio();
    const std::pair<QSize, QSize> sizes{windowSize, framebufferSize};
    if (!always && m_reportedSizes == sizes)
    {
        return;
    }
    m_reportedSizes = sizes;
    m_host->surfaceResized(*this, windowSize, framebufferSize);
}

void GlSceneWidget::scheduleContextCheck()
{
    if (m_contextCheckPending || hasFailed())
    {
        return;
    }
    m_contextCheckPending = true;
    // At the next turn: Qt makes the context at the widget's first resize or show, and may make it
    // again at the show (after a grab before it), so a widget is judged after both.
    const QObject* const receiver = this;
    QTimer::singleShot(0, receiver,
                       guarded(
                           [this] {
                               m_contextCheckPending = false;
                               if (!hasFailed() && isVisible() && !size().isEmpty() && !isValid())
                               {
                                   fail(noContextReason());
                               }
                           },
                           callbackContext()));
}

void GlSceneWidget::fail(const QString& reason)
{
    if (hasFailed())
    {
        return;
    }
    m_failure = reason;
    // Never from inside initializeGL() or paintGL(): the host replaces the widget at once.
    const QObject* const receiver = this;
    QTimer::singleShot(
        0, receiver,
        guarded([this] { m_host->surfaceFailed(*this, failureReason()); }, callbackContext()));
}

}  // namespace QtRocket::Gui
