// The gl suite of CameraPointOfInterestPass (gui.opengl): the billboard program with its uniforms,
// the marker's mesh uploaded, and the marker drawn alone through the design view's camera into a
// target whose depth buffer holds everything in front of it (cleared to 0), so that only a draw
// without the depth test shows: the frame not uniformly the background, the drawn box within 2
// pixels of the CPU's projection of the marker (U-M6-4), the same size at two distances.

#include <cstdlib>
#include <memory>
#include <utility>

#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions_3_2_Core>
#include <QRect>
#include <QRgb>
#include <QSize>

#include <gtest/gtest.h>

#include "FrameCoverage.h"
#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraPointOfInterestGenerator.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/CameraPointOfInterestPass.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "RendererTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The frame of the drawn markers.
constexpr QSize kMarkerFrame(80, 64);

/// The frame's background, opaque black.
constexpr QRgb kMarkerBackground = qRgba(0, 0, 0, 255);

/// The marker's colour (linear), not the background's.
constexpr Vector3f kMarkerColor(0.25F, 0.5F, 1.0F);

/// The pixels the drawn box may lie off the CPU's projection (FrameCoverage.h).
constexpr int kMarkerTolerance = 2;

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

/// The design view's camera (Scene3DOrchestrator.create(): a field of view of 10 degrees) for a
/// frame of @p size, its matrices computed: the builder's 45 degrees would make the marker's arms
/// (CameraPointOfInterestGenerator::kArmThickness wide) thinner than a pixel.
[[nodiscard]] Camera designViewCamera(QSize size)
{
    Camera camera =
        Camera::builder()
            .withFieldOfView(MathUtil::javaToRadians(10.0))
            .withAspectRatio(static_cast<float>(size.width()) / static_cast<float>(size.height()))
            .build();
    camera.update();
    return camera;
}

/// The fixture: the gl suites' own, with a marker drawn alone.
class CameraPointOfInterestPassOpenGl : public OpenGlTest
{
protected:
    /// The marker of @p pass at @p center, seen by @p camera, drawn into @p target (bound, of
    /// kMarkerFrame, with a depth buffer) after its colour was cleared to kMarkerBackground and its
    /// depth to 0, in front of everything (the depth test on would reject every fragment): what
    /// FrameCoverage says of it.
    [[nodiscard]] FrameCoverage drawnBehindEverything(CameraPointOfInterestPass&      pass,
                                                      const QOpenGLFramebufferObject& target,
                                                      const Camera&                   camera,
                                                      const Vector3f&                 center) const
    {
        functions().glViewport(0, 0, kMarkerFrame.width(), kMarkerFrame.height());
        functions().glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
        functions().glClearDepth(0.0);
        functions().glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        functions().glClearDepth(1.0);
        pass.render(center, camera.getViewMatrix(), camera.getProjectionMatrix(), kMarkerColor);
        return frameCoverage(readFramebuffer(target.handle(), kMarkerFrame), kMarkerBackground);
    }

    /// The marker at @p center (drawnBehindEverything()): drawn, within kMarkerTolerance of the
    /// CPU's projection of it, and the depth test on again after it; its drawn box.
    [[nodiscard]] QRect expectMarkerAt(CameraPointOfInterestPass&      pass,
                                       const QOpenGLFramebufferObject& target, const Camera& camera,
                                       const Vector3f& center) const
    {
        const FrameCoverage coverage = drawnBehindEverything(pass, target, camera, center);
        const QRect         expected = projectedPointOfInterestPixels(center, camera, kMarkerFrame);
        EXPECT_TRUE(coverage.valid);
        EXPECT_FALSE(coverage.uniform) << "the marker was hidden or not drawn";
        EXPECT_TRUE(boundsWithin(coverage.drawnBounds, expected, kMarkerTolerance));
        EXPECT_EQ(functions().glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
        expectNoError("after the marker was drawn");
        return coverage.drawnBounds;
    }
};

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
    // The 3D view's state: the depth test and back-face culling on.
    GlSceneState::configure(gl);
    const std::unique_ptr<CameraPointOfInterestPass> pass =
        makePointOfInterestPass(gl, kMarkerFrame.width(), kMarkerFrame.height());
    ASSERT_NE(pass, nullptr);
    QOpenGLFramebufferObject target(kMarkerFrame, QOpenGLFramebufferObject::CombinedDepthStencil);
    ASSERT_TRUE(target.isValid());
    ASSERT_TRUE(target.bind());
    const Camera camera = designViewCamera(kMarkerFrame);

    // At the camera's look-at point, and off it.
    const QRect atLookAt = expectMarkerAt(*pass, target, camera, Vector3f(0.0F, 0.0F, 0.0F));
    static_cast<void>(expectMarkerAt(*pass, target, camera, Vector3f(0.3F, -0.2F, 0.1F)));
    // On the same line of sight, nearer the eye: as many pixels as at the look-at point (a fixed
    // size: billboard_vertex.glsl scales the offsets by the centre's distance).
    Vector3f nearer = camera.getPosition();
    nearer.mul(0.4F);
    const QRect atNearer = expectMarkerAt(*pass, target, camera, nearer);
    EXPECT_LE(std::abs(atNearer.width() - atLookAt.width()), kMarkerTolerance);
    EXPECT_LE(std::abs(atNearer.height() - atLookAt.height()), kMarkerTolerance);

    // Java's 0.0f and FIXED_SCREEN_SCALE, not multiplied by the display scale.
    const CameraPointOfInterestPass::Uniforms& uniforms = pass->uniforms();
    EXPECT_EQ(pass->framesRendered(), 3U);
    EXPECT_EQ(integerState(GL_CURRENT_PROGRAM), static_cast<GLint>(pass->program().programId()));
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.scaleWithView), 0.0F);
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.fixedScaleFactor), 25.0F);
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.viewportHeight), 64.0F);
    EXPECT_EQ(uniformFloats(gl, pass->program(), uniforms.center, 3), floatsOf(nearer));
    EXPECT_EQ(uniformFloats(gl, pass->program(), uniforms.color, 3), floatsOf(kMarkerColor));

    // resize(): the height, at least 1.
    pass->resize(120, 0);
    EXPECT_EQ(pass->viewportHeight(), 1);
    pass->render(nearer, camera.getViewMatrix(), camera.getProjectionMatrix(), kMarkerColor);
    EXPECT_EQ(uniformFloat(gl, pass->program(), uniforms.viewportHeight), 1.0F);
    expectNoError("after the marker was drawn");

    target.release();
    pass->release();
}

}  // namespace

}  // namespace QtRocket::Gui::Test
