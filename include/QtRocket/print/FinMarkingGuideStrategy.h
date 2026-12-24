#pragma once

#include "QtRocket/print/PageSize.h"

namespace QtRocket
{

class FinMarkingGuide;

/// How OpenRocket's Swing gui/print/visitor/FinMarkingGuideStrategy prints the fin marking guide:
/// on a page of its own at the page's top left corner when it fits the page (with no margins,
/// unlike the templates), else its raster (FinMarkingGuide::getImageWidth() x getImageHeight())
/// tiled across pages as an oversized template's (PageTiling). TemplatePrintPlan makes the pages.
/// A namespace of functions, as the other strategies.
namespace FinMarkingGuideStrategy
{

/// Where the guide goes.
enum class Layout
{
    /// No page: the guide draws nothing (OpenRocket bug 194, layoutOf()).
    NONE,
    /// printOnOnePage(): a page of its own, drawn at (0, 0).
    ONE_PAGE,
    /// renderImageAcrossPages() of its raster: one page per crop.
    TILED,
};

/// fitsOnOnePage(pageSize, wImage, hImage): (int) Math.ceil(wImage / wPage) <= 1 and the same for
/// the height, with the page's whole float width and height (no margins), as doubles.
[[nodiscard]] bool fitsOnOnePage(const PageSize& pageSize, double width, double height) noexcept;

/// render(rocket): where @p guide goes on pages of @p pageSize: ONE_PAGE when it fits the page
/// (fitsOnOnePage() of its size), else TILED.
///
/// Fix (the user's decision U-M8-3 of 2026-12-23): OpenRocket bug 194: a guide that draws nothing
/// (its height is 0 when no body tube carries fins, or its width or height is not positive)
/// fits the page and Java's printOnOnePage() (FinMarkingGuideStrategy.java:107-114) prints it,
/// which draws nothing, then starts a new page: the PDF gets a blank page. Here it gets NONE: no
/// page.
[[nodiscard]] Layout layoutOf(const FinMarkingGuide& guide, const PageSize& pageSize) noexcept;

}  // namespace FinMarkingGuideStrategy

}  // namespace QtRocket
