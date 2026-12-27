#pragma once

#include <memory>
#include <string_view>

#include "QtRocket/print/ReportFontMetrics.h"
#include "QtRocket/print/ReportTextStyle.h"

namespace QtRocket
{

/// How wide the texts of the printed reports are: the one question the reports' layout
/// (ReportParagraph's line breaking, ReportTable, ReportFlow) asks of the font. forFont() answers
/// from the bundled font's metrics, as iText answers OpenRocket; a test may answer with a rule of
/// its own.
///
/// The width of a text is the sum of its characters' widths, each a whole number of thousandths
/// of the font size, as a float times 0.001F times the size (BaseFont.getWidthPoint()); the bold
/// style changes no width (ReportTextStyle).
///
/// A character the font has no glyph for:
/// OpenRocket bug (to be numbered): Characters DejaVu Serif lacks vanish from the reports
/// iText gives such a character the width 0 and leaves it out of the PDF, so a name in a script
/// DejaVu Serif lacks (Chinese, Japanese, Korean, ...) is printed as nothing at all, or as the
/// Latin letters and digits it happens to hold. QtRocket keeps a character from U+0020 up in the
/// text, and forFont() measures it as wide as the font's glyph 0, the box a font shows for a
/// missing character (ReportFontMetrics::missingGlyphWidth()), which is what the GUI then draws.
/// A control character below U+0020 (a tab) keeps the width 0, and the layout leaves it out
/// (ReportParagraph), as iText does.
class ReportTextMeasurer
{
public:
    virtual ~ReportTextMeasurer() = default;

    ReportTextMeasurer(const ReportTextMeasurer&)            = delete;
    ReportTextMeasurer& operator=(const ReportTextMeasurer&) = delete;
    ReportTextMeasurer(ReportTextMeasurer&&)                 = delete;
    ReportTextMeasurer& operator=(ReportTextMeasurer&&)      = delete;

    /// The width of the UTF-8 @p text in @p style, in points. The layout also asks for one
    /// character at a time.
    [[nodiscard]] virtual float textWidth(std::string_view       text,
                                          const ReportTextStyle& style) const = 0;

    /// The reports' measurer: over @p metrics, the bundled font's (ReportFontMetrics::
    /// kBundledFontPath), which it keeps a copy of.
    [[nodiscard]] static std::unique_ptr<ReportTextMeasurer> forFont(ReportFontMetrics metrics);

protected:
    ReportTextMeasurer() = default;
};

}  // namespace QtRocket
