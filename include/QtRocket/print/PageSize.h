#pragma once

namespace QtRocket
{

/// The size of a printed page in PostScript points, as OpenRocket's PaperSize and PaperOrientation
/// give it (an iText Rectangle from (0, 0) to (width, height), its sides floats): the size the
/// templates are laid out on (PrintController.getSize(), Document.getPageSize()).
///
/// A landscape page is the portrait one turned (iText's Rectangle.rotate()): width and height
/// swapped and rotation 90, which iText writes as the portrait MediaBox with /Rotate 90 while
/// the layout works on the turned width and height. (Qt's QPdfWriter, which the GUI writes the
/// PDF with, writes a landscape page as the turned MediaBox without /Rotate instead: the same page
/// on screen and on paper.)
struct PageSize
{
    /// The width in points (iText's getWidth()).
    float width{0.0F};
    /// The height in points (iText's getHeight()).
    float height{0.0F};
    /// iText's getRotation(): 0 for a portrait page, 90 for a landscape one.
    int rotation{0};

    [[nodiscard]] constexpr bool operator==(const PageSize&) const noexcept = default;
};

}  // namespace QtRocket
