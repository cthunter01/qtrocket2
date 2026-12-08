#pragma once

#include <optional>

#include <QSize>
#include <QString>

#include "QtRocket/gui/util/View3DFrame.h"

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class View3DSurface;

/// The host's side of the 3D view's surface seam (util/View3DSurface): what a surface calls of
/// the window's 3D view that made it (the GUI area figure3d's View3D, OpenRocket's RocketFigure3d
/// with GLScenePanel's GL-free half). A plain interface, no QObject: the OpenGL surface of the
/// application (a QOpenGLWidget) and the headless one of the tests (a plain QWidget) call it the
/// same way.
///
/// Each call names the surface that makes it: the host answers only its current surface, so that
/// a surface it has given up (after a failure, deleted later) changes nothing (frame() answers it
/// nullopt, the notifications are ignored).
///
/// Rules for a surface:
/// - frame() at each paint, never kept beyond it (View3DFrame's pointers are the host's);
/// - surfaceResized() whenever its widget's size or its framebuffer's size changes, also when the
///   device pixel ratio alone changes (View3DSurface's "Sizes": never resizeGL()'s logical
///   arguments as the framebuffer size) (Java's resize listener and GLScenePanel's
///   handlePendingResize(): the host resizes its viewport and camera, Scene3DOrchestrator::
///   resize(), unless the sizes are those it has);
/// - surfaceFailed() once, when it cannot draw (an OpenGL context, shader or framebuffer that
///   fails while it initializes or renders), with the reason: delivered from a zero-time QTimer
///   with the surface's widget as its context, never from inside a paint (the host replaces the
///   surface with its failure panel and gives the surface's widget to deleteLater());
/// - never from its destructor: the surface's widget is the host's child, which Qt deletes after
///   the host's members are gone.
///
/// For the GUI thread only.
class View3DSurfaceHost
{
public:
    View3DSurfaceHost(const View3DSurfaceHost&)            = delete;
    View3DSurfaceHost& operator=(const View3DSurfaceHost&) = delete;
    View3DSurfaceHost(View3DSurfaceHost&&)                 = delete;
    View3DSurfaceHost& operator=(View3DSurfaceHost&&)      = delete;

    /// The frame @p surface draws now (View3DFrame), its camera updated for the frame (the
    /// orchestrator's update(): GLScenePanel.paintGL()); nullopt when @p surface draws nothing:
    /// the host does not render (it was never started, is stopped, its view is in 2D, or it gave
    /// the surface up) or has no scene yet.
    [[nodiscard]] virtual std::optional<View3DFrame> frame(const View3DSurface& surface) = 0;

    /// The design the host shows: the surface's texture cache finds the design's decal images
    /// there (OpenRocketDocument::findDecalImage()). The same document for the host's whole life.
    [[nodiscard]] virtual const OpenRocketDocument& document() const noexcept = 0;

    /// @p surface's widget is now @p windowSize (logical pixels, QWidget::size()) and its
    /// framebuffer @p framebufferSize (device pixels: the widget's size times its
    /// devicePixelRatio(); for a QOpenGLWidget not resizeGL()'s arguments, which are logical).
    /// The host resizes its scene when either differs from what it has (a resize fits a fitting
    /// camera again), and ignores a report of the same sizes.
    virtual void surfaceResized(const View3DSurface& surface, QSize windowSize,
                                QSize framebufferSize) = 0;

    /// @p surface cannot draw, for @p reason (an English diagnostic, never translated: the failure
    /// panel shows it after OpenRocket's translated detail).
    virtual void surfaceFailed(const View3DSurface& surface, const QString& reason) = 0;

protected:
    View3DSurfaceHost()  = default;
    ~View3DSurfaceHost() = default;
};

}  // namespace QtRocket::Gui
