#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "QtRocket/figure/FigureView.h"
#include "QtRocket/figure3d/RenderMode.h"

namespace QtRocket::Gui
{

/// The views of the design view's view combo box (OpenRocket's RocketPanel.VIEW_TYPE without its
/// SEPARATOR, which is the combo box's separator item here, RocketPanel.java:171-236): the three
/// 2D views of the rocket figure (the core's FigureView, which stays 2D: the figure draws only
/// those) and the three 3D views of the window's 3D view (Milestone 6), each a RenderMode of the
/// same scene ("3D Figure" XRAY, "3D Unfinished" UNFINISHED, "3D Finished" FINISHED: Java's
/// RocketFigure3d.TYPE_FIGURE, TYPE_UNFINISHED, TYPE_FINISHED). The combo box shows them in this
/// order (VIEW_TYPE.values()), the 3D ones after a separator and only in a window that offers the
/// 3D views (RocketPanel::views3DOffered(), VIEW_TYPE.getAvailableViewTypes(enable3d)).
enum class DesignViewType
{
    TOP_VIEW,
    SIDE_VIEW,
    BACK_VIEW,
    FIGURE_3D,
    UNFINISHED,
    FINISHED,
};

/// Every view, in the combo box's order (VIEW_TYPE.values() without SEPARATOR).
inline constexpr std::array<DesignViewType, 6> kAllDesignViewTypes{
    DesignViewType::TOP_VIEW,  DesignViewType::SIDE_VIEW,  DesignViewType::BACK_VIEW,
    DesignViewType::FIGURE_3D, DesignViewType::UNFINISHED, DesignViewType::FINISHED};

/// The view a design view shows at first (VIEW_TYPE.getDefaultViewType(): SideView; its debug
/// system property openrocket.debug.defaultViewType is not ported).
inline constexpr DesignViewType kDefaultDesignViewType = DesignViewType::SIDE_VIEW;

/// Whether @p type is a view of the 3D view (VIEW_TYPE.is3d).
[[nodiscard]] constexpr bool is3DViewType(DesignViewType type) noexcept
{
    return type == DesignViewType::FIGURE_3D || type == DesignViewType::UNFINISHED ||
           type == DesignViewType::FINISHED;
}

/// The rocket figure's view of a 2D @p type (VIEW_TYPE.type for the 2D views: RocketFigure's
/// VIEW_TOP, VIEW_SIDE, VIEW_BACK); nullopt for a 3D one.
[[nodiscard]] constexpr std::optional<FigureView> figureViewOf(DesignViewType type) noexcept
{
    switch (type)
    {
        case DesignViewType::TOP_VIEW:
            return FigureView::TOP;
        case DesignViewType::SIDE_VIEW:
            return FigureView::SIDE;
        case DesignViewType::BACK_VIEW:
            return FigureView::BACK;
        case DesignViewType::FIGURE_3D:
        case DesignViewType::UNFINISHED:
        case DesignViewType::FINISHED:
            break;
    }
    return std::nullopt;
}

/// The design view type of the rocket figure's @p view.
[[nodiscard]] constexpr DesignViewType designViewTypeOf(FigureView view) noexcept
{
    switch (view)
    {
        case FigureView::TOP:
            return DesignViewType::TOP_VIEW;
        case FigureView::BACK:
            return DesignViewType::BACK_VIEW;
        case FigureView::SIDE:
            break;
    }
    return DesignViewType::SIDE_VIEW;
}

/// The 3D view's display mode of a 3D @p type (VIEW_TYPE.type for the 3D views, which
/// RocketFigure3d.setType() maps: TYPE_FIGURE XRAY, TYPE_UNFINISHED UNFINISHED, TYPE_FINISHED
/// FINISHED, RocketFigure3d.java:583-607); nullopt for a 2D one.
[[nodiscard]] constexpr std::optional<RenderMode> renderModeOf(DesignViewType type) noexcept
{
    switch (type)
    {
        case DesignViewType::FIGURE_3D:
            return RenderMode::XRAY;
        case DesignViewType::UNFINISHED:
            return RenderMode::UNFINISHED;
        case DesignViewType::FINISHED:
            return RenderMode::FINISHED;
        case DesignViewType::TOP_VIEW:
        case DesignViewType::SIDE_VIEW:
        case DesignViewType::BACK_VIEW:
            break;
    }
    return std::nullopt;
}

/// The name of @p type's Java enum constant (VIEW_TYPE.name(): "TopView", "SideView", "BackView",
/// "Figure3D", "Unfinished", "Finished"), as the preference FilePreviewViewType names the view of
/// a save's preview (VIEW_TYPE.fromName()).
[[nodiscard]] constexpr std::string_view designViewTypeName(DesignViewType type) noexcept
{
    switch (type)
    {
        case DesignViewType::TOP_VIEW:
            return "TopView";
        case DesignViewType::SIDE_VIEW:
            return "SideView";
        case DesignViewType::BACK_VIEW:
            return "BackView";
        case DesignViewType::FIGURE_3D:
            return "Figure3D";
        case DesignViewType::UNFINISHED:
            return "Unfinished";
        case DesignViewType::FINISHED:
            break;
    }
    return "Finished";
}

/// The translation key of @p type's name in the combo box (VIEW_TYPE.toString():
/// "RocketPanel.FigTypeAct." followed by designViewTypeName()), e.g.
/// "RocketPanel.FigTypeAct.Figure3D".
[[nodiscard]] constexpr std::string_view designViewTypeKey(DesignViewType type) noexcept
{
    switch (type)
    {
        case DesignViewType::TOP_VIEW:
            return "RocketPanel.FigTypeAct.TopView";
        case DesignViewType::SIDE_VIEW:
            return "RocketPanel.FigTypeAct.SideView";
        case DesignViewType::BACK_VIEW:
            return "RocketPanel.FigTypeAct.BackView";
        case DesignViewType::FIGURE_3D:
            return "RocketPanel.FigTypeAct.Figure3D";
        case DesignViewType::UNFINISHED:
            return "RocketPanel.FigTypeAct.Unfinished";
        case DesignViewType::FINISHED:
            break;
    }
    return "RocketPanel.FigTypeAct.Finished";
}

}  // namespace QtRocket::Gui
