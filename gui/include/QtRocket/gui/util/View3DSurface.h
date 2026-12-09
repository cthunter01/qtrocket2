#pragma once

#include <QImage>

#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/util/Error.h"

class QWidget;

namespace QtRocket::Gui
{

/// The widget that shows a window's 3D scene, as the services' 3D backend makes it for the
/// window's 3D view (View3DBackend::makeSurface(), Milestone 6 run 3): in the application an
/// OpenGL widget (the GUI area figure3d's GlSceneWidget, a QOpenGLWidget that renders with
/// RealisticRenderer: OpenRocket's GLScenePanel, its OpenGL half), in the tests a headless one (a
/// plain QWidget whose renderer records the frame plans it is given:
/// tests/gui/HeadlessView3DSurface.h), so that no GUI test makes an OpenGL widget or context.
///
/// A plain abstract class, no QObject and no signals (the OpenGL surface is a QOpenGLWidget too,
/// and a class has one QObject base at most): the surface talks to its host through the host's
/// interface (util/View3DSurfaceHost), which the factory is given, and the host talks to it
/// through this one. The contract, which every surface keeps:
/// - Ownership: the surface is a QWidget child of the parent the factory is given (made with
///   makeChild()); Qt owns it, the factory returns an observer (never a unique_ptr to a parented
///   widget), and the host gives it up with deleteLater(). widget() is that QWidget (the surface
///   itself).
/// - Focus, cursor, events: the widget takes the focus (Qt::StrongFocus, which the surface sets
///   when it is made: a QOpenGLWidget's default is Qt::NoFocus, and the view's keys, F among them,
///   need it); the host sets its cursor (the pan mode's) and installs its own event filter on it
///   (the view's mouse, wheel and keys); the surface handles no input of its own.
/// - Frames: requestFrame() asks for a frame at the next turn of the event loop (several requests
///   before it make one frame), drawn only while the host renders (View3DSurfaceHost::frame()
///   gives one). Each frame pulls its input from the host at that moment (View3DFrame: the
///   scene's objects, the selection, the configuration, the frame's state, the preferences, the
///   camera, the rocket's rotation, the lights, the carets, the display scale, the document);
///   the surface keeps none of it beyond the frame.
/// - Sizes: the surface tells the host its widget's size (logical pixels, QWidget::size()) and its
///   framebuffer's size (device pixels: size() * devicePixelRatio(), the size Qt gives a
///   QOpenGLWidget's framebuffer) whenever either changes (View3DSurfaceHost::surfaceResized(); the
///   host ignores a report of the sizes it has). Two traps of a QOpenGLWidget: its resizeGL(w, h)
///   is given the LOGICAL size (QOpenGLWidget::resizeEvent() passes width() and height()), so the
///   surface reports size() and size() * devicePixelRatio(), never resizeGL's arguments as the
///   framebuffer; and a change of the device pixel ratio alone (a window moved to a screen of
///   another scale) resizes no widget and calls no resizeGL() (QOpenGLWidget only makes its
///   framebuffer again), so the surface reports then too: on QEvent::DevicePixelRatioChange (in
///   its event(), after QOpenGLWidget's), or by comparing both sizes with the last reported at the
///   start of each paint, as GLScenePanel.handlePendingResize() does at every render.
/// - Failure: a surface that cannot draw (an OpenGL context, shader or framebuffer that fails
///   while it initializes or renders) tells the host once, with the reason, from a zero-time
///   QTimer (never inside a paint), and draws nothing more (View3DSurfaceHost::surfaceFailed()).
/// - Textures: textureLoadCheck() is the surface's memoized lookup of whether a texture's image
///   can be drawn (Material3DFactory::TextureLoadCheck; its texture cache's: the application's
///   decodes each image once per source and version, OpenRocket's DecalTextureCache; the tests'
///   reads a design image's bytes once per image). It exists from the surface's construction,
///   before any OpenGL context, and lives as long as the surface: the host passes it to the
///   scene's objects as they are made (RocketMeshBuilder::prepareSnapshot()) and to the
///   appearance updates (SceneAppearanceUpdate::applyTo()), and keeps no copy of it beyond the
///   surface's life.
/// - Capture (Milestone 6 run 4, part V3; OpenRocket's GLScenePanel.requestImageCapture() and
///   handleExport(), which RocketFigure3d.captureImage() asks for): captureFrame() draws the frame
///   the host gives now (View3DSurfaceHost::frame(): what the next paint would draw, the
///   background, the camera, the selection's outline and the carets as they are) into an image of
///   its own, at once, outside any paint, and leaves the surface as it was (an OpenGL surface:
///   the frame rendered and presented through the gamma pass into a framebuffer object of its own,
///   read back, the framebuffer bindings it found bound again and no OpenGL error left, so that
///   the next paint is not blamed for one). The image is the frame's framebuffer size (device
///   pixels: the widget's size times its devicePixelRatio()), in the colours the view shows (sRGB),
///   Format_ARGB32 at a device pixel ratio of 1; the overlay over the view (the design view's
///   numbers, a widget of its own) is not in it: its caller composites it (figure/View3DImage).
///   It fails, with the reason, when the surface draws no frame now (its host does not render or
///   has no scene, the surface failed, or it has no OpenGL context yet: never shown), and when the
///   capture cannot be made (its framebuffer object, an OpenGL error of its own); a frame that
///   fails as a paint's would (an OpenGL error left before it included) fails the surface as
///   well, as a paint's failure does (surfaceFailed() from a zero-time QTimer).
///
/// For the GUI thread only.
class View3DSurface
{
public:
    View3DSurface(const View3DSurface&)            = delete;
    View3DSurface& operator=(const View3DSurface&) = delete;
    View3DSurface(View3DSurface&&)                 = delete;
    View3DSurface& operator=(View3DSurface&&)      = delete;

    /// The surface's widget (the surface itself): the host lays it out, sets its cursor and filters
    /// its events.
    [[nodiscard]] virtual QWidget& widget() noexcept = 0;

    /// Asks for a frame at the next turn of the event loop (above); never draws at once.
    virtual void requestFrame() = 0;

    /// The surface's memoized lookup of whether a texture's image can be drawn (above).
    [[nodiscard]] virtual const Material3DFactory::TextureLoadCheck& textureLoadCheck()
        const noexcept = 0;

    /// The frame the host gives now, drawn into an image (above: "Capture"); the error, with its
    /// reason, when the surface draws no frame now or the capture cannot be made. Never from inside
    /// a paint.
    [[nodiscard]] virtual Result<QImage> captureFrame() = 0;

protected:
    View3DSurface()  = default;
    ~View3DSurface() = default;
};

}  // namespace QtRocket::Gui
