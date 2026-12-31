#pragma once

#include <array>
#include <string_view>

#include <QOperatingSystemVersion>
#include <QString>

#include "QtRocket/gui/figure3d/GlProbeReport.h"
#include "QtRocket/gui/util/View3DAvailability.h"

namespace QtRocket::Gui
{

/// Whether this machine's OpenGL can show OpenRocket's 3D view, found out silently, before any
/// 3D widget is made (Milestone 6, O-M6-6). OpenRocket learns that only when its canvas fails to
/// initialize (and then shows its failure panel, RocketFigure3d.showGLInitFailureUI()); QtRocket's
/// DesktopView3DBackend asks probe() once, at a window's first switch to a 3D view, so that a
/// machine without it gets the failure panel's reason instead of a broken view.
///
/// probe() makes an offscreen surface and a context of the default format
/// (util/DefaultSurfaceFormat: OpenGL 3.2, core profile), makes it current, reads what it is
/// (GL_VENDOR, GL_RENDERER, GL_VERSION, GL_MAJOR_VERSION, GL_MINOR_VERSION,
/// GL_CONTEXT_PROFILE_MASK, GL_MAX_TEXTURE_SIZE and the memory GL_NVX_gpu_memory_info or
/// GL_ATI_meminfo report: GpuMemoryProfile::detect()) through its OpenGL 3.2 core functions, and
/// builds OpenRocket's main shader program (vertex.glsl and fragment.glsl, with every uniform of
/// MainShaderUniforms), as a driver may refuse it (G10: Apple's GLSL compiler meets
/// fragment.glsl's `mediump` and `flat int` under `#version 140`). It releases everything and
/// makes the context that was current before it current again. Silent on every platform: Qt's
/// warnings while it runs (a platform without OpenGL may warn as its context fails) are held back
/// (QtMessageHold) into the report, whose reason they join. availability() decides from the
/// report.
///
/// The platform first (mayProbeOn()): on the offscreen and the minimal platform nothing may probe,
/// as there a QOpenGLWidget warns when it is made, without a display (or on macOS and Windows,
/// where the offscreen platform has no OpenGL) a context fails or warns, and under X11 an
/// offscreen context is a compatibility profile whatever is asked. probe() itself does not ask
/// (the gl suites probe on the offscreen platform under Xvfb): its callers do.
///
/// For the GUI thread only.
class GlSupport
{
public:
    GlSupport() = delete;

    /// The Qt platforms on which nothing probes OpenGL.
    static constexpr std::array<std::string_view, 2> kPlatformsWithoutProbe{"offscreen", "minimal"};

    /// Whether OpenGL may be probed on the Qt platform @p platformName (not one of
    /// kPlatformsWithoutProbe).
    [[nodiscard]] static bool mayProbeOn(const QString& platformName);

    /// Probes the OpenGL a 3D view would get (see the class comment). Makes an OpenGL context:
    /// never on the offscreen or the minimal platform but in a gl suite.
    [[nodiscard]] static GlProbeReport probe();

    /// Whether Qt refuses to draw OpenGL in a window with the renderer @p renderer (GL_RENDERER) on
    /// @p system, in a program for Apple silicon when @p appleSilicon: Apple's software renderer on
    /// macOS 26 and newer, where it crashes in common operations (Qt 6.12.1,
    /// QCocoaIntegration::hasCapability(OpenGL)). A Mac without a graphics processor for macOS has
    /// it, as a virtual machine. A QOpenGLWidget then warns and shows nothing, although its context
    /// works, and Qt has no public function that says so before. A pure function.
    [[nodiscard]] static bool qtRefusesWidgets(const QString&                 renderer,
                                               const QOperatingSystemVersion& system,
                                               bool                           appleSilicon);
    /// qtRefusesWidgets() on this machine.
    [[nodiscard]] static bool qtRefusesWidgetsHere(const QString& renderer);

    /// Whether @p report allows a 3D view: a context was made, it is desktop OpenGL with OpenGL
    /// 3.2 core functions, its version is 3.2 or newer, its profile is the core profile
    /// (GL_CONTEXT_PROFILE_MASK), Qt draws it in a window (qtRefusesWidgets()) and the main program
    /// was built; else the reason (in English,
    /// with the driver's version and log where they say why, and for a context that could not be
    /// made Qt's warnings, "<failure> (Qt: <warnings>)"). The renderer and version are the
    /// context's whenever one was made. A pure function.
    [[nodiscard]] static View3DAvailability availability(const GlProbeReport& report);

    /// availability() of probe(): the probe of the application's 3D backend.
    [[nodiscard]] static View3DAvailability probeAvailability();
};

}  // namespace QtRocket::Gui
