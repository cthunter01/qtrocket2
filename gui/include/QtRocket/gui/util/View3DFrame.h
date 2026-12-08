#pragma once

#include <limits>
#include <span>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/util/Coordinate.h"

namespace QtRocket
{
class Camera;
class LightModel;
class OpenRocketDocument;
class Preferences;
class RenderingConfiguration;
class RocketRotation;
class SceneObject;
class SceneSelection;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// What one frame of a window's 3D view draws: the input its surface (util/View3DSurface) pulls
/// from its host (View3DSurfaceHost::frame(), the GUI area figure3d's View3D) at each paint, made
/// of the core's types only, so that a surface needs nothing of the host's but this (Milestone 6
/// run 3: the OpenGL surface of the application renders it with RealisticRenderer, the headless
/// surface of the tests records the FramePlan it makes of it).
///
/// The pointers are never null in a frame the host gives, and they and the span refer to the
/// host's own objects: valid during the paint that asked for the frame, until the host's next
/// change (a surface keeps none of them beyond its paint; it copies what it must keep).
///
/// What OpenRocket's renderer reads of its scene and its RocketFigure3d at each frame
/// (RealisticRenderer.render(), CaretsPass.render(), GLScenePanel.paintGL()):
/// - objects, selection, configuration, frame, preferences: FramePlan::create()'s inputs (the
///   scene's objects in their order, the view's selection, its RenderingConfiguration, the
///   frame's own state and the application's preferences, from which "3D Figure" reads the class
///   default colours at every bind: OpenRocket bug 117);
/// - camera: the projection and view matrices and the eye (Camera::getPosition(), the main
///   shader's viewPos), as the orchestrator's update() left them for this frame;
/// - rotation: the rocket's drag rotation, through which the carets' centres go
///   (RocketRotation::transformRocketPoint(), CaretsPass.java:191-199);
/// - lights: the view's light model (SceneLightingUniforms::compute());
/// - carets and drawCarets: the design's CG and CP as the design view computed them and whether
///   "Show CG/CP" shows them (CaretsPassState::setPositionsOfDesign(); drawCarets equals the
///   configuration's VisualEffectsSettings::areCaretsVisible(), which the host sets with it);
/// - displayScale: framebuffer pixels per window pixel (Scene3DOrchestrator::getDisplayScale():
///   the outline and the carets scale with it);
/// - document: the design whose decal images the textures show (the surface's texture cache).
struct View3DFrame
{
    /// The design's caret positions as the design view gives them (RocketPanel.updateExtras():
    /// DesignPhysics' CG and CP and the rocket's length; CaretsPassState::setPositionsOfDesign()'s
    /// arguments). NaN when the design view gave none yet: no caret.
    struct Carets
    {
        Coordinate cg{Coordinate::kNaN};
        Coordinate cp{Coordinate::kNaN};
        double     length{std::numeric_limits<double>::quiet_NaN()};
    };

    /// The scene's objects, in their order (Scene3DOrchestrator::getObjects()).
    std::span<const SceneObject> objects;
    /// The view's selection (what the outline draws).
    const SceneSelection* selection{nullptr};
    /// The view's settings (Scene3DOrchestrator::getRenderingConfiguration()).
    const RenderingConfiguration* configuration{nullptr};
    /// The frame's own state: the framebuffer's size, the background in linear light (always
    /// drawn in the design view) and whether the user is interacting.
    FramePlan::Frame frame;
    /// The application's preferences.
    const Preferences* preferences{nullptr};
    /// The view's camera, updated for this frame.
    const Camera* camera{nullptr};
    /// The rocket's drag rotation.
    const RocketRotation* rotation{nullptr};
    /// The view's lights.
    const LightModel* lights{nullptr};
    /// The design's caret positions.
    Carets carets;
    /// Whether the carets show ("Show CG/CP").
    bool drawCarets{true};
    /// Framebuffer pixels per window pixel.
    float displayScale{1.0F};
    /// The design shown.
    const OpenRocketDocument* document{nullptr};
};

}  // namespace QtRocket::Gui
