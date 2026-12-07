#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

class Coordinate;
class VisualEffectsSettings;

/// The CPU part of OpenRocket's figure3d/rendering/passes/CaretsPass: what the 3D view's CG and
/// CP carets draw, which run 3's GUI pass (the area figure3d's CaretsPass) uploads and draws with
/// the billboard shader. A plain value of the GUI thread, Qt-free: the two caret meshes, the
/// carets' positions and the per-frame values of the shader's uniforms. The caret colours are
/// the GUI's (ThemeColors' CG and CP, sRGB to linear; Java's defaults (0, 0, 1) and (1, 0, 0)),
/// not this class's.
///
/// - The meshes are made once, at construction, at the quality the view has then
///   (CaretsPass's constructor: CGCaretGenerator::create(), CPCaretGenerator::create() of
///   config.getQuality().getQuality()). Java keeps them when the quality changes later:
///   RealisticRenderer makes its CaretsPass once (RealisticRenderer.java:141) and its
///   onScenePropertiesChanged() does not remake it (:494-505). A renderer that wants the new
///   quality's carets makes a new state.
/// - The positions come from the host, the design view: setPositions() is
///   CaretsPass.setPositions() (CaretsPass.java:129-137), which RocketPanel.updateExtras() calls
///   with DesignPhysics' CG and CP, the numbers the 2D figure and the overlay show
///   (RocketPanel.java:1535-1540; setPositionsOfDesign() is that call). Until a host gives them,
///   there are none and nothing is drawn (Java's CaretPositions(null, null, false)).
/// - The host gives them twice: on every update (updateExtras()), and to every new state. It
///   keeps the latest CG, CP and length it was given, and each time it makes a CaretsPassState
///   (the renderer made, its GL context made again, a new quality) it calls setPositionsOfDesign()
///   with them right after resize() and setDisplayScale(), before the first frame, as Java's
///   RocketFigure3d does: setCaretPositions() caches latestCG and latestCP and pushes them only
///   while a scene exists (pushCaretPositions(), RocketFigure3d.java:726-757), and the panel's
///   initialization hook replays them into each new renderer (orchestrator.setCaretPositions(
///   latestCG, latestCP), :184-187). A host that gives them only on updates shows no carets in a
///   new state until the design or the settings change.
/// - A position is in the rocket's frame, in world units: the coordinate's x, y and z each
///   narrowed to float (VectorUtils::coordinateToVector3f()) and multiplied by
///   RenderingConstants::kWorldScale in float (JOML's mul()). It is not flipped in z, as Java does
///   not flip it (the mesh builder's model matrices negate z: an off-axis CG or CP is drawn
///   mirrored in z from the components; the meshes scout's note, no OpenRocket bug number, kept
///   as Java). The renderer moves each centre by the rocket's rotation (Java's
///   scene.transformRocketPoint(), group S's RocketRotation) before it sets the shader's centre.
/// - The pass is drawn only while VisualEffectsSettings::areCaretsVisible() (the design view's
///   "Show CG/CP" box: RocketPanel's showCGCP through RocketFigure3d.setDrawCarets();
///   RealisticRenderer.java:266), with depth testing off, after the transparent geometry and
///   before the rotation pivot marker; draws() gives the CG first, then the CP
///   (CaretsPass.render(), :177-205).
///
/// Not ported (decision O-M6-16): CaretsPass.updatePositions(), its own fallback that computes
/// the CG (MassCalculator::calculateLaunch()) and the worst CP (a BarrowmanCalculator at default
/// FlightConditions) of the rocket's selected configuration on every change of the rocket, used
/// in Java only while no host has given positions. The design view always gives them, and they
/// follow the CP overrides of the component analysis (Mach, angle of attack, roll), which the
/// fallback ignored; CaretsPassTest (tests/core/aero/carets_pass_tests.cpp) pins the premise.
/// The pass's rocket listener, theme listener and its AtomicReference (the render thread) are not
/// ported either: QtRocket has no render thread.
class CaretsPassState
{
public:
    /// FIXED_SCREEN_SCALE: the carets' size in logical pixels, multiplied by the display scale
    /// (fixedScaleFactor()).
    static constexpr float kFixedScreenScale = 21.0F;

    /// A caret: the centre of gravity's or the centre of pressure's.
    enum class Caret : std::uint8_t
    {
        CG,
        CP,
    };

    /// One caret to draw: which (its mesh: mesh()) and its centre in the rocket's frame, in world
    /// units (the shader's "center" after the rocket's rotation; see the class comment).
    struct Draw
    {
        Caret    caret{Caret::CG};
        Vector3f center;
    };

    /// The billboard shader's uniforms that CaretsPass.render() sets for every frame
    /// (CaretsPass.java:182-185): "scaleWithView", "fixedScaleFactor" and "viewportHeight".
    struct FrameUniforms
    {
        /// 1 when the carets scale with the view (VisualEffectsSettings::isCaretScaleWithView(),
        /// View settings' Advanced "Scale carets with view"), else 0.
        float scaleWithView{0.0F};
        /// kFixedScreenScale times the display scale, in float.
        float fixedScaleFactor{kFixedScreenScale};
        /// The viewport's height in framebuffer pixels, at least 1, as a float.
        float viewportHeight{1.0F};
    };

    /// The caret meshes at @p quality, no positions, the viewport height 1 and the display
    /// scale 1 (the CaretsPass constructor; RealisticRenderer then calls resize() with the
    /// framebuffer's size and setDisplayScale()).
    explicit CaretsPassState(RenderQuality quality);

    /// The quality the meshes were made at.
    [[nodiscard]] RenderQuality quality() const noexcept { return m_quality; }

    /// The CG caret's mesh (cgMesh: CGCaretGenerator::create()).
    [[nodiscard]] const Mesh& cgMesh() const noexcept { return m_cgMesh; }

    /// The CP caret's mesh (cpMesh: CPCaretGenerator::create()).
    [[nodiscard]] const Mesh& cpMesh() const noexcept { return m_cpMesh; }

    /// The mesh @p caret is drawn with: cgMesh() for CG, cpMesh() for CP.
    [[nodiscard]] const Mesh& mesh(Caret caret) const noexcept;

    /// setPositions(CoordinateIF, CoordinateIF): the CG caret at @p cg when no component of it is
    /// NaN (Coordinate::isNaN(), the weight too) and its weight (the mass) exceeds
    /// MassCalculator::kMinMass, else none; the CP caret at @p cp when no component of it is NaN
    /// and its weight (CNa) exceeds MathUtil::kEpsilon, else none (getWorstCP()'s sentinel of a
    /// design without lift has the weight 0). Each as the class comment says, replacing what was
    /// there. Java's null (no position) has no counterpart: a caller without one passes a NaN
    /// coordinate (Coordinate(NaN, NaN)), which removes that caret as null does.
    void setPositions(const Coordinate& cg, const Coordinate& cp);

    /// RocketPanel.updateExtras()'s call of setCaretPositions() (RocketPanel.java:1535-1540): for
    /// a design whose @p length is above 0, setPositions(@p cg, @p cp); otherwise (0, a NaN)
    /// setPositions() of new Coordinate(NaN, NaN) for both, which removes both carets. The host
    /// calls it on every update and again, with the latest values it kept, on every new state
    /// (the class comment: RocketFigure3d's initialization hook).
    void setPositionsOfDesign(const Coordinate& cg, const Coordinate& cp, double length);

    /// The CG caret's position (the rocket's frame, world units), or none.
    [[nodiscard]] const std::optional<Vector3f>& cgPosition() const noexcept
    {
        return m_cgPosition;
    }

    /// The CP caret's position (the rocket's frame, world units), or none.
    [[nodiscard]] const std::optional<Vector3f>& cpPosition() const noexcept
    {
        return m_cpPosition;
    }

    /// The carets to draw, in CaretsPass.render()'s order: the CG when it has a position, then
    /// the CP when it has one.
    [[nodiscard]] std::vector<Draw> draws() const;

    /// resize(int, int): keeps the viewport's height in framebuffer pixels, Math.max(1, @p height)
    /// (the width is not used).
    void resize(int width, int height) noexcept;

    /// The viewport's height that resize() kept (1 before any resize()).
    [[nodiscard]] int viewportHeight() const noexcept { return m_viewportHeight; }

    /// setDisplayScale(float): framebuffer pixels per logical pixel (1 on a display that is not
    /// scaled), so that the carets keep their apparent size whatever the screen's scaling. A
    /// scale that is not above 0 (0, a negative, NaN) counts as 1.
    void setDisplayScale(float displayScale) noexcept;

    /// The display scale that setDisplayScale() kept (1 before any).
    [[nodiscard]] float displayScale() const noexcept { return m_displayScale; }

    /// kFixedScreenScale * displayScale(), in float ("fixedScaleFactor").
    [[nodiscard]] float fixedScaleFactor() const noexcept;

    /// The uniforms of a frame drawn with @p effects (the view's
    /// RenderingConfiguration::getVisualEffects()), as CaretsPass.render() sets them.
    [[nodiscard]] FrameUniforms frameUniforms(const VisualEffectsSettings& effects) const noexcept;

private:
    RenderQuality           m_quality;
    Mesh                    m_cgMesh;
    Mesh                    m_cpMesh;
    std::optional<Vector3f> m_cgPosition;
    std::optional<Vector3f> m_cpPosition;
    int                     m_viewportHeight{1};
    float                   m_displayScale{1.0F};
};

}  // namespace QtRocket
