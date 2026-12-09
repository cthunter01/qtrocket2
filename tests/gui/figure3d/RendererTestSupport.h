#pragma once

// What the gl suites of the 3D view's renderer share (GeometryPass's, RealisticRenderer's, the
// example renders, GlSceneWidget's): a small rocket without sharp tips, and where the CPU puts what
// a frame draws, for FrameCoverage's two checks (U-M6-4: in gui.opengl only).

#include <array>
#include <span>
#include <vector>

#include <QImage>
#include <QMatrix4x4>
#include <QOpenGLFunctions_3_2_Core>
#include <QPointF>
#include <QRect>
#include <QSize>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "rocket/TestRockets.h"

namespace QtRocket
{
class Camera;
class CaretsPassState;
class RocketRotation;
class VisualEffectsSettings;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class DecalTextureCache;
class RealisticRenderer;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// OpenRocket's TestRockets.makeEstesAlphaIII() without its nose cone and fins, the first test
/// configuration selected (its A8 is drawn): a body tube, a launch lug, a motor mount with its
/// engine block and motor, a parachute and the centering rings. A sharp tip covers no pixel centre
/// near its very end, so its drawn edge falls short of its projection by an amount that depends on
/// the rasteriser (llvmpipe: a pixel for the whole rocket in a frame of 160 x 120); the edges of
/// tubes do not.
struct BluntAlphaIII
{
    QtRocket::Test::TestEstesAlphaIII alpha;

    BluntAlphaIII();
};

/// A pixel's centre, its only sample without multisampling (projectedCoveredPixels()).
inline constexpr std::array<QPointF, 1> kPixelCentre{QPointF(0.5, 0.5)};

/// @p matrix as Qt's (the same values, column by column).
[[nodiscard]] QMatrix4x4 qtMatrixOf(const Matrix4f& matrix);

/// The pixels of a frame of @p frameSize the CPU projects every drawn vertex of @p objects onto:
/// each object's mesh (every index) through its model matrix, then @p camera's view and projection
/// (projectedPixelBounds()); null for no vertex.
[[nodiscard]] QRect projectedObjectPixels(std::span<const SceneObject> objects,
                                          const Camera& camera, QSize frameSize);

/// The pixels of a frame of @p frameSize that the CPU projects a triangle of @p objects over, as
/// OpenGL rasterises a triangle: a pixel is drawn when one of its samples lies in it, at
/// @p samples (the offsets of the samples within a pixel, from its top left corner, y down: the
/// centre (0.5, 0.5) alone without multisampling, sampleOffsetsOf() a multisampled target's). Each
/// object's mesh, triangle by triangle (its indices in threes), goes through its model matrix and
/// @p camera's view and projection onto the frame as projectedPixelBounds() maps a point; the
/// bounding box of those pixels within the frame, null for none. Every vertex must lie in front of
/// the camera. Still the CPU's projection of the meshes (U-M6-4), but of what a rasteriser can
/// cover: a sharp tip (a nose cone's, a fin's) covers no pixel centre near its very end, so that
/// its drawn edge falls short of its vertices' box (projectedObjectPixels()) by about
/// 0.5 / tan(its half-angle) pixels whatever the rasteriser and the frame's size (llvmpipe: up to
/// 2 pixels in the examples), and of this box only by the rasteriser's rounding of a sample on an
/// edge and FXAA's spreading, a pixel each.
[[nodiscard]] QRect projectedCoveredPixels(std::span<const SceneObject> objects,
                                           const Camera& camera, QSize frameSize,
                                           std::span<const QPointF> samples = kPixelCentre);

/// projectedCoveredPixels() through @p viewProjection (a projection times a view) instead of a
/// camera's: the shadow map's light-space matrix (ShadowPassState::lightSpaceMatrix()), over the
/// map's pixels (its texels).
[[nodiscard]] QRect projectedCoveredPixels(std::span<const SceneObject> objects,
                                           const Matrix4f& viewProjection, QSize frameSize,
                                           std::span<const QPointF> samples = kPixelCentre);

/// The depth texture @p depthTexture of @p size x @p size texels (a shadow map) as an image for
/// FrameCoverage (U-M6-4, gui.opengl only): opaque white where the depth is the cleared 1, opaque
/// black where something was drawn, with OpenGL's bottom row last (origin top left, as
/// OpenGlTest::readFramebuffer() gives a frame). Read with glGetTexImage(); the active unit's
/// binding is restored.
[[nodiscard]] QImage depthCoverageImage(const GlFunctions& gl, GLuint depthTexture, int size);

/// The offsets of the samples within a pixel (from its top left corner, y down) of the
/// multisampled framebuffer @p framebuffer, which asked for @p samples samples: every sample it
/// has (GL_SAMPLES, which may be more than were asked for) at its GL_SAMPLE_POSITION (of OpenGL's
/// window coordinates, y up), for projectedCoveredPixels(); the pixel's centre alone for fewer than
/// 2 asked for (no multisampling). The draw framebuffer's binding is given back.
[[nodiscard]] std::vector<QPointF> sampleOffsetsOf(const GlFunctions& gl, GLuint framebuffer,
                                                   int samples);

/// The pixels of a frame of @p frameSize the CPU projects the carets of @p state onto, as the
/// billboard program (billboard_vertex.glsl) places them: each caret's centre (moved by
/// @p rotation) in @p camera's view space, each vertex of its mesh added there as an offset scaled,
/// unless @p effects scale the carets with the view, by the centre's distance times the state's
/// fixed scale factor over its viewport height, then the projection; null for no caret.
[[nodiscard]] QRect projectedCaretPixels(const CaretsPassState&       state,
                                         const VisualEffectsSettings& effects,
                                         const RocketRotation& rotation, const Camera& camera,
                                         QSize frameSize);

/// The pixels of a frame of @p frameSize the CPU projects the rotation pivot marker at @p center
/// onto, as the billboard program places it for CameraPointOfInterestPass: its mesh
/// (CameraPointOfInterestGenerator::create()) added in @p camera's view space at the centre,
/// scaled by the centre's distance times CameraPointOfInterestPass::kFixedScreenScale over the
/// frame's height, then the projection.
[[nodiscard]] QRect projectedPointOfInterestPixels(const Vector3f& center, const Camera& camera,
                                                   QSize frameSize);

/// Whether @p textures (a renderer's decal texture cache, after a frame of @p plan) holds the
/// texture of every object of @p plan that binds one (outside "3D Figure"'s x-ray) and that a
/// geometry pass of the plan draws (DecalTextureCache::cachedTextureFor()), and no upload of the
/// cache failed (a texture that fails is drawn as its paint, which the frame's pixels cannot tell).
[[nodiscard]] ::testing::AssertionResult texturesUploaded(const FramePlan&         plan,
                                                          const DecalTextureCache& textures);

/// Whether @p renderer's last frame chained its post-processing as its plan says
/// (RealisticRenderer::lastPostProcessingChain()): the chain started from the scene target's
/// colour texture, each pass the plan ran (AMBIENT_OCCLUSION, OUTLINE, FXAA, in that order) took
/// the previous one's output (the ambient occlusion's output feeding the outline, or FXAA, or the
/// final copy, while it runs), a pass the plan did not run took nothing, and the chain's output is
/// the last pass's (the scene's colour when none ran).
[[nodiscard]] ::testing::AssertionResult chainedItsPostProcessing(
    const RealisticRenderer& renderer);

/// @p rect grown by @p margin pixels on every side (the outline's width around a selection).
[[nodiscard]] QRect grownBy(const QRect& rect, int margin);

}  // namespace QtRocket::Gui::Test
