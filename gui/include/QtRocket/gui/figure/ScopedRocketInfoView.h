#pragma once

#include "QtRocket/gui/figure/RocketInfo.h"

namespace QtRocket::Gui
{

/// The design view's overlay (RocketInfo) painted as over one view for a scope (Milestone 6 run 4):
/// RocketInfo::set3DView() of the view asked for while it lives, the overlay's own view again
/// when it goes, also when the paint throws.
///
/// The 2D figure and the 3D view's overlay (View3DOverlay) paint the same RocketInfo,
/// DesignPhysics' (OpenRocket bug 118's fix, O-M6-9), whose texts take the custom text colour of
/// the view it says it is painted over (is3DView(): RocketPanel::updateTextColors() sets whether
/// the design view shows 3D). A paint over the other view takes the scope: the 3D view's overlay
/// paints with is3DView() true whatever the design view shows (a capture of the 3D view composites
/// it), and a 2D image made while a 3D view shows (a preview or a capture of a 2D view:
/// DesignViewImage) paints with it false, in the 2D colours, as Java's create2DPreviewFigure()
/// does (extraText.set3DView(false) before the paint, RocketPanel.java:2244-2247). Java leaves
/// extraText so; the scope's end gives the shared RocketInfo its view back, which nothing shows
/// (Java's HUD paints a RocketInfo of its own).
class ScopedRocketInfoView
{
public:
    /// @p info painted as over the 3D view (@p is3DView) or the 2D figure until the scope ends;
    /// @p info must outlive the scope.
    ScopedRocketInfoView(RocketInfo& info, bool is3DView) noexcept
      : m_info(&info), m_was3DView(info.is3DView())
    {
        info.set3DView(is3DView);
    }
    /// The overlay's own view again.
    ~ScopedRocketInfoView() { m_info->set3DView(m_was3DView); }

    ScopedRocketInfoView(const ScopedRocketInfoView&)            = delete;
    ScopedRocketInfoView& operator=(const ScopedRocketInfoView&) = delete;
    ScopedRocketInfoView(ScopedRocketInfoView&&)                 = delete;
    ScopedRocketInfoView& operator=(ScopedRocketInfoView&&)      = delete;

private:
    RocketInfo* m_info;
    bool        m_was3DView;
};

}  // namespace QtRocket::Gui
