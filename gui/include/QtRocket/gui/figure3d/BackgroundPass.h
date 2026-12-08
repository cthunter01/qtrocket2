#pragma once

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"

namespace QtRocket::Gui
{

/// The scene's background (the plan's CLEAR: OpenRocket's RealisticRenderer.clearRenderTarget(),
/// RealisticRenderer.java:273-289, with BackgroundPass.renderBackground()'s solid colour,
/// rendering/passes/BackgroundPass.java:178-196), drawn into the bound scene target before the
/// geometry: the design view's frame (FramePlan::Frame::renderBackground) clears the colour buffer,
/// then BackgroundPass clears colour and depth to the opaque background, (r, g, b, 1) in linear
/// light; a frame without its background (an export with a transparent background) clears colour
/// and depth to the colour premultiplied by its alpha, so that no invisible matte bleeds into the
/// anti-aliased edges. Both are FramePlan::clearColor(); the first clear of the design view's frame
/// is kept as Java does it.
///
/// Not ported (the user's decision U-M6-1, plan section 13: Photo Studio's backgrounds are out):
/// the gradient, image, skybox and HDRI backgrounds and their programs, and the checkerboard that
/// BackgroundPass draws behind a colour that is not opaque (QtRocket's 3D background colours are
/// opaque: the core's FramePlan clears to the colour's red, green and blue with an alpha of 1 for
/// the design view).
///
/// A value of its context's functions (it makes no OpenGL object); its context must be current
/// when it is used. For the GUI thread only.
class BackgroundPass
{
public:
    /// The background pass of @p gl's context.
    explicit BackgroundPass(GlFunctions gl);

    /// The background of @p plan's frame, into the bound framebuffer (the class comment): the clear
    /// colour becomes FramePlan::clearColor(), and colour and depth are cleared.
    void render(const FramePlan& plan) const;

private:
    GlFunctions m_gl;
};

}  // namespace QtRocket::Gui
