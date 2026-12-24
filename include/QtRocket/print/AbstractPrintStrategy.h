#pragma once

#include <set>

#include "QtRocket/print/PageSize.h"

/// What the template strategies of OpenRocket's Swing gui/print/visitor share
/// (AbstractPrintStrategy, the base of TransitionStrategy, CenteringRingStrategy and
/// FinSetPrintStrategy): whether a part fits a page and whether a stage is printed. Java's class
/// holds the iText document, its writer, the stages and the page-fit strategy, and its render()
/// either hands a part to the page-fit layout or tiles its raster across pages at once; here the
/// strategies only choose the components, and TemplatePrintPlan decides the pages with these
/// functions (a namespace, as CenteringRingStrategy: the state is the caller's).
///
/// Java's visitor/Dimension, the page's float width and height these functions take, is the
/// PageSize itself.
namespace QtRocket::AbstractPrintStrategy
{

/// fitsOnOnePage(pageSize, wImage, hImage): whether a part of @p width x @p height points fits a
/// page of @p pageSize within the page-fit layout's margins (PageFitLayout::kMargin on each side):
/// (int) Math.ceil(wImage / wPage) <= 1 and the same for the height, with wPage the page's float
/// width minus twice the margin (float arithmetic) as a double. So a part as wide as the page
/// minus the margins fits, and a part whose size is 0 or negative fits too (the page-fit layout
/// places it and it draws nothing).
[[nodiscard]] bool fitsOnOnePage(const PageSize& pageSize, double width, double height) noexcept;

/// shouldPrintStage(stageNumber): whether @p stages, the stages chosen for a stage specific
/// item, holds @p stageNumber; false for an empty set (Java's null or empty set prints no
/// stage).
[[nodiscard]] bool shouldPrintStage(const std::set<int>& stages, int stageNumber);

}  // namespace QtRocket::AbstractPrintStrategy
