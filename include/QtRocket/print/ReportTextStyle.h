#pragma once

#include "QtRocket/util/Color.h"

namespace QtRocket
{

/// The style of a text of the printed reports: the size of the reports' font (the bundled DejaVu
/// Serif, ReportFontMetrics) in points, plain or bold, and the colour. OpenRocket's reports use
/// four (PrintUtilities.java:34-42, iText Fonts on ITextHelper.getBaseFont(), all black):
/// NORMAL, SMALL, BOLD and BIG_BOLD.
///
/// The font has no bold face: a bold text is as wide as a plain one and is drawn with a stroked
/// outline (PrintItem::kReportBoldStrokeFactor).
struct ReportTextStyle
{
    /// PrintUtilities.NORMAL_FONT_SIZE.
    static constexpr float kNormalSize = 9.0F;
    /// PrintUtilities.SMALL_FONT_SIZE.
    static constexpr float kSmallSize = 6.0F;
    /// The size of PrintUtilities.BIG_BOLD (NORMAL_FONT_SIZE + 3).
    static constexpr float kBigSize = 12.0F;

    /// The font size in points.
    float size{kNormalSize};
    bool  bold{false};
    Color color{Color::black()};

    /// PrintUtilities.NORMAL: 9 points, plain.
    [[nodiscard]] static constexpr ReportTextStyle normalStyle() noexcept
    {
        return {.size = kNormalSize, .bold = false, .color = Color::black()};
    }

    /// PrintUtilities.SMALL: 6 points, plain.
    [[nodiscard]] static constexpr ReportTextStyle smallStyle() noexcept
    {
        return {.size = kSmallSize, .bold = false, .color = Color::black()};
    }

    /// PrintUtilities.BOLD: 9 points, bold.
    [[nodiscard]] static constexpr ReportTextStyle boldStyle() noexcept
    {
        return {.size = kNormalSize, .bold = true, .color = Color::black()};
    }

    /// PrintUtilities.BIG_BOLD: 12 points, bold.
    [[nodiscard]] static constexpr ReportTextStyle bigBoldStyle() noexcept
    {
        return {.size = kBigSize, .bold = true, .color = Color::black()};
    }

    [[nodiscard]] constexpr bool operator==(const ReportTextStyle&) const noexcept = default;
};

}  // namespace QtRocket
