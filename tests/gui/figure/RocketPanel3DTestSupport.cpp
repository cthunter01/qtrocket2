#include "RocketPanel3DTestSupport.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include <QPainter>
#include <QPoint>
#include <QString>

#include "HeadlessView3DSurface.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/ScenePicker.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/gui/figure/View3DOverlay.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/util/Uuid.h"
#include "figure/RecordingPaintDevice.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The pixels between two points of the search (scenePointOf()).
constexpr int kSearchStep = 3;
/// The corners' distance from the edges (emptyScenePointOf()).
constexpr int kCornerInset = 3;

/// What a click at (@p x, @p y) of @p scene picks: the component, or nullopt (nothing or an object
/// of no component).
[[nodiscard]] std::optional<Uuid> pickedComponentAt(const ScenePicker&         picker,
                                                    const Scene3DOrchestrator& scene, int x, int y)
{
    const std::optional<ScenePicker::Pick> pick =
        picker.pickAt(x, y, scene.getViewport(), scene.getCamera());
    return pick.has_value() ? pick->componentId : std::nullopt;
}

/// The point of the row @p y where @p picker picks @p componentId, or nullopt.
[[nodiscard]] std::optional<QPoint> pointInRow(const ScenePicker&         picker,
                                               const Scene3DOrchestrator& scene,
                                               const Uuid& componentId, int y)
{
    const int width = scene.getViewport().getWindowWidth();
    for (int x = kSearchStep; x < width; x += kSearchStep)
    {
        if (pickedComponentAt(picker, scene, x, y) == componentId)
        {
            return QPoint(x, y);
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<QPoint> scenePointOf(const View3D& view, const Uuid& componentId)
{
    const Scene3DOrchestrator* const scene = view.orchestrator();
    if (scene == nullptr)
    {
        return std::nullopt;
    }
    // One picker for the whole search (the scene does not change meanwhile).
    const ScenePicker picker(scene->getObjects());
    const int         height = scene->getViewport().getWindowHeight();
    const int         middle = height / 2;
    for (int offset = 0; offset <= middle; offset += kSearchStep)
    {
        for (const int y : {middle - offset, middle + offset})
        {
            if (y < 0 || y >= height)
            {
                continue;
            }
            if (const std::optional<QPoint> point = pointInRow(picker, *scene, componentId, y);
                point.has_value())
            {
                return point;
            }
        }
    }
    return std::nullopt;
}

std::optional<QPoint> emptyScenePointOf(const View3D& view)
{
    const Scene3DOrchestrator* const scene = view.orchestrator();
    if (scene == nullptr)
    {
        return std::nullopt;
    }
    const int  right  = scene->getViewport().getWindowWidth() - 1 - kCornerInset;
    const int  bottom = scene->getViewport().getWindowHeight() - 1 - kCornerInset;
    const auto corners =
        std::to_array<QPoint>({QPoint(kCornerInset, kCornerInset), QPoint(right, kCornerInset),
                               QPoint(kCornerInset, bottom), QPoint(right, bottom)});
    for (const QPoint& corner : corners)
    {
        if (!scene->pick(corner.x(), corner.y()).has_value())
        {
            return corner;
        }
    }
    return std::nullopt;
}

std::vector<Uuid> outlinedComponentsOf(const HeadlessView3DSurface::RecordedFrame& frame)
{
    std::vector<Uuid>                        outlined;
    const std::span<const FramePlan::Object> objects = frame.plan.objects();
    for (std::size_t index = 0; index < objects.size() && index < frame.objects.size(); ++index)
    {
        const std::optional<Uuid>& component = frame.objects.at(index).getComponentId();
        if (objects[index].selected && component.has_value() &&
            std::ranges::find(outlined, *component) == outlined.end())
        {
            outlined.push_back(*component);
        }
    }
    return outlined;
}

std::vector<RecordedPaint> overlayPaintOf(View3DOverlay& overlay)
{
    RecordingPaintDevice device(overlay.size());
    {
        QPainter painter(&device);
        painter.setFont(overlay.font());
        overlay.paintContents(painter, overlay.rect());
    }
    return joinTextRuns(device.records());
}

std::vector<QString> paintedTextsOf(const std::vector<RecordedPaint>& records)
{
    std::vector<QString> texts;
    for (const RecordedPaint& record : records)
    {
        if (record.kind == RecordedPaint::Kind::TEXT)
        {
            texts.push_back(record.text);
        }
    }
    return texts;
}

}  // namespace QtRocket::Gui::Test
