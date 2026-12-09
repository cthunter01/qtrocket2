#pragma once

// The design view's 3D view as the tests look at it (Milestone 6 run 4, part V2): where a click on
// the 3D view picks a component or nothing, what the last recorded frame outlines, what the 3D
// view's overlay paints. Over the tests' headless 3D backend (HeadlessView3DSurface): no OpenGL.

#include <optional>
#include <vector>

#include <QPoint>
#include <QString>

#include "HeadlessView3DSurface.h"
#include "QtRocket/util/Uuid.h"
#include "figure/RecordingPaintDevice.h"

namespace QtRocket::Gui
{
class View3D;
class View3DOverlay;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// A window point of @p view's surface where a click picks the component @p componentId (what
/// the view's interaction picks there: Scene3DOrchestrator::pick() with the camera of the view's
/// last frame), searched every few pixels across the rows from the middle one outwards; nullopt
/// when there is none (no scene, or the component is hidden behind others everywhere).
[[nodiscard]] std::optional<QPoint> scenePointOf(const View3D& view, const Uuid& componentId);

/// A window point of @p view's surface where a click picks nothing (a corner, a few pixels in);
/// nullopt when every corner picks something or there is no scene.
[[nodiscard]] std::optional<QPoint> emptyScenePointOf(const View3D& view);

/// The components whose objects @p frame outlines (FramePlan::Object::selected of the objects that
/// have a component), each once, in the order of their first object in the scene.
[[nodiscard]] std::vector<Uuid> outlinedComponentsOf(
    const HeadlessView3DSurface::RecordedFrame& frame);

/// What @p overlay paints (View3DOverlay::paintContents() of its rectangle, with its font) on a
/// RecordingPaintDevice of its size, the text runs joined (joinTextRuns()).
[[nodiscard]] std::vector<RecordedPaint> overlayPaintOf(View3DOverlay& overlay);

/// The texts of the TEXT records of @p records, in their order.
[[nodiscard]] std::vector<QString> paintedTextsOf(const std::vector<RecordedPaint>& records);

}  // namespace QtRocket::Gui::Test
