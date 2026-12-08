#pragma once

// What the gl suites of the 3D view's renderer share (GeometryPass's, RealisticRenderer's, the
// example renders): a small rocket without sharp tips, and where the CPU puts what a frame draws,
// for FrameCoverage's two checks (U-M6-4: in gui.opengl only).

#include <span>

#include <QMatrix4x4>
#include <QRect>
#include <QSize>

#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "rocket/TestRockets.h"

namespace QtRocket
{
class Camera;
class CaretsPassState;
class RocketRotation;
class VisualEffectsSettings;
}  // namespace QtRocket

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

/// @p matrix as Qt's (the same values, column by column).
[[nodiscard]] QMatrix4x4 qtMatrixOf(const Matrix4f& matrix);

/// The pixels of a frame of @p frameSize the CPU projects every drawn vertex of @p objects onto:
/// each object's mesh (every index) through its model matrix, then @p camera's view and projection
/// (projectedPixelBounds()); null for no vertex.
[[nodiscard]] QRect projectedObjectPixels(std::span<const SceneObject> objects,
                                          const Camera& camera, QSize frameSize);

/// The pixels of a frame of @p frameSize the CPU projects the carets of @p state onto, as the
/// billboard program (billboard_vertex.glsl) places them: each caret's centre (moved by
/// @p rotation) in @p camera's view space, each vertex of its mesh added there as an offset scaled,
/// unless @p effects scale the carets with the view, by the centre's distance times the state's
/// fixed scale factor over its viewport height, then the projection; null for no caret.
[[nodiscard]] QRect projectedCaretPixels(const CaretsPassState&       state,
                                         const VisualEffectsSettings& effects,
                                         const RocketRotation& rotation, const Camera& camera,
                                         QSize frameSize);

/// @p rect grown by @p margin pixels on every side (the outline's width around a selection).
[[nodiscard]] QRect grownBy(const QRect& rect, int margin);

}  // namespace QtRocket::Gui::Test
