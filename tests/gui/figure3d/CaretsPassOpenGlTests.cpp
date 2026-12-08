// The gl suite of CaretsPass (gui.opengl): the billboard program with its uniforms, the caret
// meshes uploaded, and the uniforms and state of a pass that draws the carets that have positions
// (structural checks; the carets' pixels are RealisticRendererOpenGlTests.cpp's).

#include <limits>
#include <memory>
#include <utility>

#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/CaretsPassState.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/figure3d/CaretsPass.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using CaretsPassOpenGl = OpenGlTest;

/// A design's CG (1 kg) and CP (CNa 2), on the axis.
constexpr Coordinate kCg(0.1, 0.0, 0.0, 1.0);
constexpr Coordinate kCp(0.15, 0.0, 0.0, 2.0);

/// The pass of @p state, or null after a test failure.
[[nodiscard]] std::unique_ptr<CaretsPass> makePass(const GlFunctions&     gl,
                                                   const CaretsPassState& state)
{
    Result<std::unique_ptr<CaretsPass>> pass = Gui::CaretsPass::create(gl, state);
    if (!pass.has_value())
    {
        ADD_FAILURE() << pass.error().message;
        return nullptr;
    }
    return std::move(*pass);
}

TEST_F(CaretsPassOpenGl, UploadsTheCaretMeshesAndFindsEveryBillboardUniform)
{
    const CaretsPassState             state(RenderQuality::LOW);
    const std::unique_ptr<CaretsPass> pass = makePass(currentGlFunctions(), state);
    ASSERT_NE(pass, nullptr);
    EXPECT_EQ(pass->cgMesh().indexCount(), static_cast<GLsizei>(state.cgMesh().indices().size()));
    EXPECT_EQ(pass->cpMesh().indexCount(), static_cast<GLsizei>(state.cpMesh().indices().size()));
    const CaretsPass::Uniforms& uniforms = pass->uniforms();
    EXPECT_GE(uniforms.projectionMatrix, 0);
    EXPECT_GE(uniforms.viewMatrix, 0);
    EXPECT_GE(uniforms.scaleWithView, 0);
    EXPECT_GE(uniforms.fixedScaleFactor, 0);
    EXPECT_GE(uniforms.viewportHeight, 0);
    EXPECT_GE(uniforms.center, 0);
    EXPECT_GE(uniforms.color, 0);
    expectNoError("after the pass was made");

    pass->release();
    EXPECT_EQ(pass->program().programId(), 0U);
    EXPECT_EQ(pass->cgMesh().vertexArray(), 0U);
    EXPECT_EQ(pass->cpMesh().vertexArray(), 0U);
    pass->release();
    expectNoError("after the pass was released");
}

TEST_F(CaretsPassOpenGl, DrawsTheCaretsThatHavePositionsWithoutTheDepthTest)
{
    const GlFunctions gl = currentGlFunctions();
    GlSceneState::configure(gl);
    CaretsPassState state(RenderQuality::LOW);
    state.resize(80, 64);
    state.setDisplayScale(2.0F);
    const std::unique_ptr<CaretsPass> pass = makePass(gl, state);
    ASSERT_NE(pass, nullptr);
    QOpenGLFramebufferObject target(80, 64);
    ASSERT_TRUE(target.bind());

    VisualEffectsSettings      effects;
    RocketRotation             rotation;
    const Matrix4f             camera;
    const CaretsPass::Colors   colors{.cg = Vector3f(0.0F, 0.5F, 1.0F),
                                      .cp = Vector3f(1.0F, 0.25F, 0.0F)};
    const CaretsPass::Uniforms uniforms = pass->uniforms();

    // No positions (no host yet): nothing drawn.
    pass->render(state, effects, rotation, camera, camera, colors);
    EXPECT_EQ(pass->lastDrawCount(), 0U);
    EXPECT_EQ(functions().glIsEnabled(GL_DEPTH_TEST), GL_TRUE);

    // The design's: the CG, then the CP, each around its centre turned with the rocket.
    state.setPositionsOfDesign(kCg, kCp, 0.3);
    ASSERT_TRUE(rotation.orbitRocket(0.5F, 0.25F, 1.0F));
    pass->render(state, effects, rotation, camera, camera, colors);
    EXPECT_EQ(pass->lastDrawCount(), 2U);
    EXPECT_EQ(functions().glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
    EXPECT_EQ(integerState(GL_CURRENT_PROGRAM), static_cast<GLint>(pass->program().programId()));
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.fixedScaleFactor), 42.0F);
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.viewportHeight), 64.0F);
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.scaleWithView), 0.0F);
    Vector3f center;
    rotation.transformRocketPoint(state.cpPosition().value_or(Vector3f()), center);
    EXPECT_EQ(uniformFloats(gl, pass->program(), uniforms.center, 3), floatsOf(center));
    EXPECT_EQ(uniformFloats(gl, pass->program(), uniforms.color, 3), floatsOf(colors.cp));

    // "Scale carets with view" (View settings' Advanced tab).
    effects.setCaretScaleWithView(true);
    pass->render(state, effects, rotation, camera, camera, colors);
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.scaleWithView), 1.0F);

    // A design without a length: none again.
    state.setPositionsOfDesign(kCg, kCp, std::numeric_limits<double>::quiet_NaN());
    pass->render(state, effects, rotation, camera, camera, colors);
    EXPECT_EQ(pass->lastDrawCount(), 0U);
    expectNoError("after the carets were drawn");

    target.release();
    pass->release();
}

}  // namespace

}  // namespace QtRocket::Gui::Test
