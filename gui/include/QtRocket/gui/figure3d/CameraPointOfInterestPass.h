#pragma once

#include <cstddef>
#include <memory>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class Camera;
class RocketRotation;
class VisualEffectsSettings;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The 3D view's rotation pivot marker (OpenRocket's CameraPointOfInterestPass,
/// rendering/passes/CameraPointOfInterestPass.java; Milestone 6 run 4, O2): a cross of two bars
/// (the core's CameraPointOfInterestGenerator::create()) as a billboard that faces the camera, of a
/// size fixed in framebuffer pixels whatever the zoom and the window's height (below), at the point
/// the active drag mode turns about (markerPosition(): the rocket's rotation pivot when "Rotate
/// rocket when dragging" is on, else the camera's look-at point), while "Show rotation pivot" is on
/// (View settings' Advanced tab: the frame plan's POINT_OF_INTEREST). Drawn with the program of
/// billboard_vertex.glsl and billboard_fragment.glsl after the carets, into the scene target's
/// resolved framebuffer, with the depth test off so that it shows through the rocket (render(),
/// :56-78):
/// - the uniforms projectionMatrix and viewMatrix (the camera's), center (the marker's position),
///   color (the theme's, below), scaleWithView 0, fixedScaleFactor kFixedScreenScale and
///   viewportHeight (the framebuffer's height, at least 1: resize());
/// - the marker's mesh;
/// - the depth test on again.
///
/// The size: billboard_vertex.glsl scales the mesh's offsets by the centre's distance times
/// kFixedScreenScale over the viewport's height, so that an offset o lands o * kFixedScreenScale *
/// cot(fov / 2) / 2 framebuffer pixels from the centre (fov the projection's vertical field of
/// view): the marker, whose arms reach CameraPointOfInterestGenerator::kArmLength (0.11) either
/// way, is kArmLength * kFixedScreenScale * cot(fov / 2) pixels across, about 31 in the design
/// view (a field of view of 10 degrees), whatever the zoom and the window. The fixed scale is not
/// multiplied by the display scale, as Java's (the carets' is: CaretsPass), so the marker has the
/// same size in framebuffer pixels on a HiDPI display, as in OpenRocket.
///
/// The colour is the theme's "info" colour (ThemeColors' INFO, OpenRocket's UITheme.Keys.INFO),
/// sRGB to linear (themeColor(): updateColorFromTheme()); Java keeps it and listens to the theme,
/// here the renderer reads it from the application's palette at every frame, so the next frame
/// after a theme change has it. Java's default before a theme, (0.2, 0.8, 1), is kDefaultColor.
///
/// The marker's mesh is uploaded once, by create(), as Java's constructor makes its
/// GLRenderableMesh. Not ported: the theme listener (the colour is read at every frame) and the
/// camera's null check (a frame always has a camera).
///
/// Made with its context current and released with it current (GlFunctions). Neither copied nor
/// moved. For the GUI thread only.
class CameraPointOfInterestPass
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// FIXED_SCREEN_SCALE: billboard_vertex.glsl's fixedScaleFactor, by which the mesh's offsets
    /// are scaled times the centre's distance over the viewport's height (the class comment: an
    /// offset o is o * kFixedScreenScale * cot(fov / 2) / 2 framebuffer pixels).
    static constexpr float kFixedScreenScale = 25.0F;
    /// The marker's colour before a theme gives one (Java's markerColor field), linear.
    static constexpr Vector3f kDefaultColor{0.2F, 0.8F, 1.0F};

    /// The locations of the billboard program's uniforms, which it must all have
    /// (GLShader.requireUniformLocation()), in Java's order.
    struct Uniforms
    {
        GLint projectionMatrix{-1};
        GLint viewMatrix{-1};
        GLint center{-1};
        GLint color{-1};
        GLint scaleWithView{-1};
        GLint fixedScaleFactor{-1};
        GLint viewportHeight{-1};
    };

    /// The pass in @p gl's context, which is current, for frames @p height framebuffer pixels high
    /// (createCameraPointOfInterestPass(): the pass, then its resize()): the errors of
    /// ShaderProgram::create() for the billboard program, of its required uniforms and of the
    /// marker's upload; nothing is left in OpenGL then.
    [[nodiscard]] static Result<std::unique_ptr<CameraPointOfInterestPass>> create(
        const GlFunctions& gl, int width, int height);

    /// Only for create().
    CameraPointOfInterestPass(Token /*token*/, GlFunctions gl,
                              std::unique_ptr<ShaderProgram> program, const Uniforms& uniforms,
                              Mesh markerMesh, std::unique_ptr<GlMesh> gpuMesh);
    ~CameraPointOfInterestPass();

    CameraPointOfInterestPass(const CameraPointOfInterestPass&)            = delete;
    CameraPointOfInterestPass& operator=(const CameraPointOfInterestPass&) = delete;
    CameraPointOfInterestPass(CameraPointOfInterestPass&&)                 = delete;
    CameraPointOfInterestPass& operator=(CameraPointOfInterestPass&&)      = delete;

    /// getMarkerPosition(scene, rotateRocketOnDrag): where the marker goes, the pivot the active
    /// drag mode turns about (SceneInput::markerPosition()): @p rotation's pivot when @p effects
    /// turn the rocket on a drag, else @p camera's effective look-at point.
    [[nodiscard]] static Vector3f markerPosition(const VisualEffectsSettings& effects,
                                                 const RocketRotation&        rotation,
                                                 const Camera&                camera) noexcept;

    /// render(scene, viewMatrix, projectionMatrix) once its plan runs POINT_OF_INTEREST: the
    /// marker at @p center (markerPosition()), seen through @p viewMatrix and @p projectionMatrix
    /// (the camera's), in @p color (linear), into the bound framebuffer (the class comment).
    void render(const Vector3f& center, const Matrix4f& viewMatrix,
                const Matrix4f& projectionMatrix, const Vector3f& color);

    /// resize(width, height): the viewport's height, max(1, @p height).
    void resize(int width, int height) noexcept;

    /// The viewport's height the marker is scaled by.
    [[nodiscard]] int viewportHeight() const noexcept { return m_viewportHeight; }
    /// How many markers render() drew.
    [[nodiscard]] std::size_t framesRendered() const noexcept { return m_framesRendered; }

    /// The marker's colour of the application's palette now (updateColorFromTheme(): ThemeColors'
    /// INFO, each 8-bit channel / 255f, ColorSpace::srgbToLinear()).
    [[nodiscard]] static Vector3f themeColor();

    /// The billboard program and its uniforms' locations.
    [[nodiscard]] const ShaderProgram& program() const noexcept { return *m_program; }
    [[nodiscard]] const Uniforms&      uniforms() const noexcept { return m_uniforms; }
    /// The marker's mesh (CameraPointOfInterestGenerator::create()), and as uploaded.
    [[nodiscard]] const Mesh&   markerMesh() const noexcept { return m_markerMesh; }
    [[nodiscard]] const GlMesh& gpuMesh() const noexcept { return *m_gpuMesh; }

    /// cleanup(): deletes the program and the mesh now; the context must be current when they are
    /// not deleted yet (a second call does nothing).
    void release();

private:
    GlFunctions                    m_gl;
    std::unique_ptr<ShaderProgram> m_program;
    Uniforms                       m_uniforms;
    Mesh                           m_markerMesh;
    std::unique_ptr<GlMesh>        m_gpuMesh;
    int                            m_viewportHeight{1};
    std::size_t                    m_framesRendered{0};
};

}  // namespace QtRocket::Gui
