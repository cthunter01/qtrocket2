// The gl suite of CameraPointOfInterestPass (gui.opengl): the billboard program with its uniforms,
// the marker's mesh uploaded, and the uniforms and state of a pass that draws the rotation pivot
// marker (structural checks; its pixels are RealisticRendererOpenGlTests.cpp's).

#include <memory>
#include <utility>

#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/CameraPointOfInterestGenerator.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/CameraPointOfInterestPass.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using CameraPointOfInterestPassOpenGl = OpenGlTest;

/// The pass for frames of @p width x @p height, or null after a test failure.
[[nodiscard]] std::unique_ptr<CameraPointOfInterestPass> makePointOfInterestPass(
    const GlFunctions& gl, int width, int height)
{
    Result<std::unique_ptr<CameraPointOfInterestPass>> pass =
        Gui::CameraPointOfInterestPass::create(gl, width, height);
    if (!pass.has_value())
    {
        ADD_FAILURE() << pass.error().message;
        return nullptr;
    }
    return std::move(*pass);
}

TEST_F(CameraPointOfInterestPassOpenGl, UploadsTheMarkerAndFindsEveryBillboardUniform)
{
    const std::unique_ptr<CameraPointOfInterestPass> pass =
        makePointOfInterestPass(currentGlFunctions(), 80, 64);
    ASSERT_NE(pass, nullptr);
    EXPECT_EQ(pass->markerMesh(), CameraPointOfInterestGenerator::create());
    EXPECT_EQ(pass->gpuMesh().indexCount(),
              static_cast<GLsizei>(pass->markerMesh().indices().size()));
    // createCameraPointOfInterestPass(): resized to the frame's size at once.
    EXPECT_EQ(pass->viewportHeight(), 64);
    const CameraPointOfInterestPass::Uniforms& uniforms = pass->uniforms();
    EXPECT_GE(uniforms.projectionMatrix, 0);
    EXPECT_GE(uniforms.viewMatrix, 0);
    EXPECT_GE(uniforms.center, 0);
    EXPECT_GE(uniforms.color, 0);
    EXPECT_GE(uniforms.scaleWithView, 0);
    EXPECT_GE(uniforms.fixedScaleFactor, 0);
    EXPECT_GE(uniforms.viewportHeight, 0);
    expectNoError("after the pass was made");

    pass->release();
    EXPECT_EQ(pass->program().programId(), 0U);
    EXPECT_EQ(pass->gpuMesh().vertexArray(), 0U);
    pass->release();
    expectNoError("after the pass was released");
}

TEST_F(CameraPointOfInterestPassOpenGl, DrawsTheMarkerAtAFixedSizeWithoutTheDepthTest)
{
    const GlFunctions gl = currentGlFunctions();
    GlSceneState::configure(gl);
    const std::unique_ptr<CameraPointOfInterestPass> pass = makePointOfInterestPass(gl, 80, 64);
    ASSERT_NE(pass, nullptr);
    QOpenGLFramebufferObject target(80, 64);
    ASSERT_TRUE(target.bind());

    const Matrix4f                             camera;
    const Vector3f                             center(1.0F, -2.0F, 0.5F);
    const Vector3f                             color(0.25F, 0.5F, 1.0F);
    const CameraPointOfInterestPass::Uniforms& uniforms = pass->uniforms();
    pass->render(center, camera, camera, color);
    EXPECT_EQ(pass->framesRendered(), 1U);
    EXPECT_EQ(functions().glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
    EXPECT_EQ(integerState(GL_CURRENT_PROGRAM), static_cast<GLint>(pass->program().programId()));
    // Java's 0.0f and FIXED_SCREEN_SCALE, not multiplied by the display scale.
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.scaleWithView), 0.0F);
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.fixedScaleFactor), 25.0F);
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.viewportHeight), 64.0F);
    EXPECT_EQ(uniformFloats(gl, pass->program(), uniforms.center, 3), floatsOf(center));
    EXPECT_EQ(uniformFloats(gl, pass->program(), uniforms.color, 3), floatsOf(color));

    // resize(): the height, at least 1.
    pass->resize(120, 0);
    EXPECT_EQ(pass->viewportHeight(), 1);
    pass->render(center, camera, camera, color);
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.viewportHeight), 1.0F);
    expectNoError("after the marker was drawn");

    target.release();
    pass->release();
}

}  // namespace

}  // namespace QtRocket::Gui::Test
