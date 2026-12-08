#pragma once

#include <cstddef>
#include <memory>

#include <QColor>
#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/CaretsPassState.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class RocketRotation;
class VisualEffectsSettings;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The 3D view's CG and CP carets drawn (the GL half of OpenRocket's CaretsPass,
/// rendering/passes/CaretsPass.java; its CPU half, the meshes, the positions and the per-frame
/// uniforms, is the core's CaretsPassState, which the renderer owns): two billboards, which face
/// the camera whatever the view, drawn with the program of billboard_vertex.glsl and
/// billboard_fragment.glsl after the transparent geometry, into the scene target's resolved
/// framebuffer, with the depth test off so that they show through the rocket
/// (CaretsPass.render(), :177-205):
/// - the uniforms projectionMatrix and viewMatrix (the camera's), scaleWithView, fixedScaleFactor
///   (21 logical pixels times the display scale) and viewportHeight (CaretsPassState::
///   frameUniforms());
/// - for each of CaretsPassState::draws() (the CG, then the CP, each only with a position): center,
///   the caret's position moved by the rocket's drag rotation (RocketRotation::
///   transformRocketPoint(), Java's scene.transformRocketPoint()), and color, the caret's colour in
///   linear light; then the caret's mesh;
/// - the depth test on again.
///
/// The colours are the theme's (ThemeColors' CG and CP, "OR.colors.cg" and "OR.colors.cp"), sRGB
/// to linear (linearColorOf(): CaretsPass.updateColorsFromTheme()); themeColors() reads them from
/// the application's palette now, as the renderer does at every frame, where Java keeps them and
/// listens to the theme (UITheme's listener): the next frame after a theme change has its colours.
///
/// The meshes (CaretsPassState::cgMesh(), cpMesh(), made at the quality the state was made with)
/// are uploaded once, by create(), as Java's constructor makes its GLRenderableMeshes.
///
/// Not ported: the pass's fallback positions (updatePositions(): decision O-M6-16), its rocket and
/// theme listeners and its AtomicReference (no render thread); see CaretsPassState.
///
/// Made with its context current and released with it current (GlFunctions). Neither copied nor
/// moved. For the GUI thread only.
class CaretsPass
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// The carets' colours in linear light.
    struct Colors
    {
        /// The CG caret's (Java's default before a theme: (0, 0, 1)).
        Vector3f cg{0.0F, 0.0F, 1.0F};
        /// The CP caret's (Java's default: (1, 0, 0)).
        Vector3f cp{1.0F, 0.0F, 0.0F};
    };

    /// The locations of the billboard program's uniforms, which it must all have
    /// (GLShader.requireUniformLocation()).
    struct Uniforms
    {
        GLint projectionMatrix{-1};
        GLint viewMatrix{-1};
        GLint scaleWithView{-1};
        GLint fixedScaleFactor{-1};
        GLint viewportHeight{-1};
        GLint center{-1};
        GLint color{-1};
    };

    /// The pass in @p gl's context, which is current, drawing @p state's meshes: the errors of
    /// ShaderProgram::create() for the billboard program, of its required uniforms and of the
    /// meshes' uploads; nothing is left in OpenGL then.
    [[nodiscard]] static Result<std::unique_ptr<CaretsPass>> create(const GlFunctions&     gl,
                                                                    const CaretsPassState& state);

    /// Only for create().
    CaretsPass(Token /*token*/, GlFunctions gl, std::unique_ptr<ShaderProgram> program,
               const Uniforms& uniforms, std::unique_ptr<GlMesh> cgMesh,
               std::unique_ptr<GlMesh> cpMesh);
    ~CaretsPass();

    CaretsPass(const CaretsPass&)            = delete;
    CaretsPass& operator=(const CaretsPass&) = delete;
    CaretsPass(CaretsPass&&)                 = delete;
    CaretsPass& operator=(CaretsPass&&)      = delete;

    /// CaretsPass.render(): the carets of @p state (its draws(), the uniforms of @p effects, the
    /// view's VisualEffectsSettings) seen through @p viewMatrix and @p projectionMatrix (the
    /// camera's), their centres moved by @p rotation (the rocket's drag rotation), in @p colors,
    /// into the bound framebuffer (the class comment). @p state must be the one the pass was made
    /// with (its meshes are the uploaded ones).
    void render(const CaretsPassState& state, const VisualEffectsSettings& effects,
                const RocketRotation& rotation, const Matrix4f& viewMatrix,
                const Matrix4f& projectionMatrix, const Colors& colors);

    /// The carets the last render() drew (0, 1 or 2; 0 before any).
    [[nodiscard]] std::size_t lastDrawCount() const noexcept { return m_lastDrawCount; }

    /// @p color, an sRGB colour of the theme, in linear light (CaretsPass.updateColorsFromTheme():
    /// each 8-bit channel divided by 255f, then ColorUtils.srgbToLinear()).
    [[nodiscard]] static Vector3f linearColorOf(const QColor& color);

    /// The carets' colours of the application's palette now (ThemeColors' CG and CP through
    /// linearColorOf()).
    [[nodiscard]] static Colors themeColors();

    /// The billboard program and its uniforms' locations.
    [[nodiscard]] const ShaderProgram& program() const noexcept { return *m_program; }
    [[nodiscard]] const Uniforms&      uniforms() const noexcept { return m_uniforms; }
    /// The uploaded meshes of the CG and the CP caret.
    [[nodiscard]] const GlMesh& cgMesh() const noexcept { return *m_cgMesh; }
    [[nodiscard]] const GlMesh& cpMesh() const noexcept { return *m_cpMesh; }

    /// CaretsPass.cleanup(): deletes the program and the meshes now; the context must be current
    /// when they are not deleted yet (a second call does nothing).
    void release();

private:
    GlFunctions                    m_gl;
    std::unique_ptr<ShaderProgram> m_program;
    Uniforms                       m_uniforms;
    std::unique_ptr<GlMesh>        m_cgMesh;
    std::unique_ptr<GlMesh>        m_cpMesh;
    std::size_t                    m_lastDrawCount{0};
};

}  // namespace QtRocket::Gui
