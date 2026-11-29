#pragma once

#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/FigureElement.h"

class QPainter;
class QRect;

namespace QtRocket::Gui
{

/// The highlight of a geometry feature the calipers can snap to (OpenRocket's
/// SnapTargetHighlight): a relative top extra of RocketFigure, drawn over the target a snap-mode
/// hover or a drag snapped to. It maps the target's figure coordinates in the view's plane
/// (projectToView(): (x, y) in the side and top views, (z, y) in the back view) with the
/// painter's world transform (the figure's projection) and draws in the widget's pixels, the
/// world transform reset, in the snap highlight colour (CaliperColors::Key::SNAP_HIGHLIGHT, read
/// at paint time):
///
/// - a POINT target: a disc of kPointRadius pixels about the point, filled, and stroked
///   kLineWidth pixels wide (round caps and joins) in the colour made opaque;
/// - a LINE target: a line from its start to its end, kLineWidth pixels wide with round caps
///   and joins.
///
/// The sizes are Java's, which do not follow the screen's dots per inch (unlike CaliperLine's).
///
/// Deviations from OpenRocket: the target is a value (Java's may be null, then nothing is
/// drawn); nothing is drawn when a mapped coordinate is not finite or lands beyond
/// RocketFigurePainter::kMaxDeviceCoordinate pixels (Java checks a line's x coordinates only, and
/// draws any finite one).
class SnapTargetHighlight final : public FigureElement
{
public:
    /// LINE_WIDTH: the width of a highlighted line and of a point's border, in pixels.
    static constexpr double kLineWidth = 6.0;
    /// POINT_RADIUS: the radius of a highlighted point's disc, in pixels.
    static constexpr double kPointRadius = 6.0;

    /// The highlight of @p target in the figure's @p view.
    SnapTargetHighlight(CaliperSnapTarget target, FigureView view);

    /// The highlighted target.
    [[nodiscard]] const CaliperSnapTarget& target() const noexcept { return m_target; }
    /// The view whose plane the target is mapped in.
    [[nodiscard]] FigureView view() const noexcept { return m_view; }

    /// Draws the highlight; @p scale and @p visible are not used. The painter's state is
    /// restored.
    void paint(QPainter& painter, double scale, const QRect& visible) override;

private:
    CaliperSnapTarget m_target;
    FigureView        m_view;
};

}  // namespace QtRocket::Gui
