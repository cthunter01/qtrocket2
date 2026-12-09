#pragma once

#include <QObject>
#include <QPointer>

#include "QtRocket/gui/figure/ZoomModel.h"

namespace QtRocket::Gui
{

class ScaleScrollArea;
class ScrollAreaZoomModel;
class View3D;

/// The zoom of the design view (RocketPanel's ScaleSelector.ZoomModel, RocketPanel.java:857-895),
/// which its ribbon's zoom controls drive: while the design view shows a 2D view, the 2D figure's
/// scale relative to the fit (a ScrollAreaZoomModel of the kind RELATIVE_TO_FIT: Java's
/// scrollPane.getRelativeScale(), setRelativeScaling(), isFitting(), setFitting(true)); while it
/// shows a 3D view (setShows3D(), Java's is3d), the 3D view's (View3D::zoomScale(),
/// setZoomScale(), isZoomFitting(), zoomToFit(): Java's figure3d.getZoomScale() ...). It emits
/// changed() for a change of either, whichever shows (Java adds its listeners to both figures), and
/// when it switches between them (Java's go3D() and go2D() call scaleSelector.update()).
///
/// The 3D view is set once it exists (setView3D(): RocketPanel::makeView3D()); until then, and
/// once it is gone, the 3D zoom is 1, fitting, and its requests do nothing. The scroll area must
/// outlive its use (it may go first: then the 2D zoom is ScrollAreaZoomModel's without an area).
class DesignViewZoomModel final : public ZoomModel
{
    Q_OBJECT

public:
    /// The zoom of the design view over the 2D figure's @p area, showing the 2D zoom.
    DesignViewZoomModel(ScaleScrollArea* area, QObject* parent);

    /// The 3D view whose zoom shows in 3D, its zoomChanged() a change of the model (once; a second
    /// call is a BugError, as is a null @p view).
    void setView3D(View3D* view);
    /// The 3D view set, null before setView3D() and once it is gone.
    [[nodiscard]] View3D* view3D() const noexcept { return m_view3D.data(); }

    /// Whether the 3D zoom shows (Java's is3d), false at first; changed() when it changes.
    void               setShows3D(bool shows3D);
    [[nodiscard]] bool shows3D() const noexcept { return m_shows3D; }
    /// The 2D figure's zoom model (the scroll area's scale relative to the fit).
    [[nodiscard]] ScrollAreaZoomModel& twoDimensionalModel() const noexcept { return *m_twoD; }

    /// getScale(): the 3D view's zoomScale() in 3D, else the scroll area's relative scale.
    [[nodiscard]] double scale() override;
    /// isFit(): the 3D view's isZoomFitting() in 3D, else the scroll area's fitting.
    [[nodiscard]] bool isFit() const override;
    /// setScale(): View3D::setZoomScale() in 3D, else ScaleScrollArea::setRelativeScaling().
    void setScale(double scale) override;
    /// setFit(): View3D::zoomToFit() in 3D, else ScaleScrollArea::setFitting(true).
    void setFit() override;

private:
    ScrollAreaZoomModel* m_twoD;
    QPointer<View3D>     m_view3D;
    bool                 m_shows3D{false};
};

}  // namespace QtRocket::Gui
