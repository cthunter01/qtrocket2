#pragma once

#include "QtRocket/gui/figure3d/GlFunctions.h"

namespace QtRocket::Gui
{

/// The OpenGL state the 3D view's renderer assumes of its context, set once when the context is
/// set up, before anything is made or drawn (the GL half of OpenRocket's
/// GLScenePanel.configureGlState(), GLScenePanel.java:877-891, which initGL() calls): the depth
/// test, back-face culling and GL_FRAMEBUFFER_SRGB on. GL_FRAMEBUFFER_SRGB matters most: the passes
/// write linear colours into sRGB targets (RenderTarget, PostProcessTarget), which encode them only
/// while it is on, from the first frame and the first copy on (FullscreenQuad::present() turns it
/// off for its own draw alone and on again).
///
/// Who calls it: the 3D view's widget in its initializeGL() (GlSceneWidget, Milestone 6 run 3, R4),
/// and every gl suite that draws with the renderer or its passes (RealisticRenderer's, the example
/// renders), right after it made its context current. RealisticRenderer::render() sets the depth
/// test and the culling again at each frame's start (prepareFrameGLState()), but not
/// GL_FRAMEBUFFER_SRGB.
///
/// Not ported: the rest of configureGlState(), which reads LWJGL's capabilities (Qt's context has
/// them), checks the robust context (not ported, O-M6-18) and turns OpenRocket's GL debug output on
/// (GLDebug, not ported).
class GlSceneState
{
public:
    GlSceneState() = delete;

    /// Sets the state (the class comment) in @p gl's context, which is current.
    static void configure(const GlFunctions& gl);
};

}  // namespace QtRocket::Gui
