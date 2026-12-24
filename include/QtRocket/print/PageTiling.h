#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintUnit.h"

/// The tiling of a printed part too large for a page (OpenRocket's Swing
/// gui/print/ITextHelper.renderImageAcrossPages()): the part's image cut into crops, left to right
/// and then down, each printed on a page of its own with its top left corner at (kMargin,
/// kMargin). The crops do not overlap and carry no alignment marks; the last of a row or a column
/// is what is left of the image, however narrow (a fin 571 points wide on Letter, 570 points
/// within the margins: a page with a strip 1 point wide).
///
/// Java draws a raster of the part (72 dots per inch, its createImage()); QtRocket keeps the
/// part's drawing as vectors, moved by (kMargin - crop.x, kMargin - crop.y) and clipped to the
/// crop's place on the page (the user's decision U-M8-4 of 2026-12-23; TemplatePrintPlan's
/// tiles). A namespace of functions: Java's is a static method of its helper class.
namespace QtRocket::PageTiling
{

/// The margin: (int) Math.min(document.topMargin(), POINTS_PER_INCH * 0.3f), the iText
/// document's default 36 points against 21.6: 21 points, the page-fit layout's margin.
inline constexpr int kMargin =
    static_cast<int>(std::min(36.0F, static_cast<float>(kPrintPointsPerInch) * 0.3F));

/// The crops of an image of @p imageWidth x @p imageHeight points on pages of @p pageSize, in the
/// order of their pages, each a rectangle of the image (x and y from its top left corner), exactly
/// as Java makes them: the page's float width and height less twice kMargin are the most a crop
/// takes, the first crop is (0, 0, (int) min(wPage, wImage), (int) min(hPage, hImage)), the next
/// one to the right while its x, the sum of the previous one's x and width, is less than the
/// image's float width ((int) min(wImage - x, wPage) wide), and else the first of the next row
/// below while its y is less than the image's float height; all in Java's float arithmetic.
///
/// None for an image whose width or height is 0 or negative (Java's raster cannot be made: its
/// createImage() throws). The page less its margins must be at least a point wide and high (a
/// BugError otherwise: every paper OpenRocket offers is). Call cropCount() first: the number of
/// crops is the image's area over the page's, and nothing bounds it here.
[[nodiscard]] std::vector<IntRectangle> crops(int imageWidth, int imageHeight,
                                              const PageSize& pageSize);

/// The number of crops crops() makes for an image of @p imageWidth x @p imageHeight points,
/// without making them: (columns) x (rows), each the image's side divided by the page's side less
/// twice kMargin (cut to an int), rounded up; 0 for a side that is 0 or negative. Exactly the
/// number crops() makes for sides up to 2^24 points, which floats hold exactly (beyond, Java's
/// float arithmetic can leave a last strip out). The sides are 64-bit integers, so that a size
/// Java's int arithmetic would wrap (createImage()'s width + 25) is counted as it is.
[[nodiscard]] std::int64_t cropCount(std::int64_t imageWidth, std::int64_t imageHeight,
                                     const PageSize& pageSize);

}  // namespace QtRocket::PageTiling
