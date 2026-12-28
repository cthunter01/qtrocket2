#pragma once

#include <iosfwd>
#include <string>
#include <string_view>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

/// One drawing call of a printed template, in PDF points with y down from the page's top left
/// corner (Java2D's frame, which OpenRocket's PdfGraphics2D maps onto the page), as the template
/// makes it on a java.awt.Graphics2D: the core decides every coordinate, the GUI paints the
/// items in order onto a page (Java has no class for it; the plan names it). Three kinds:
/// - STROKE: Graphics2D.draw(Shape) (or drawLine()) of path() with stroke() in color();
/// - FILL: Graphics2D.fill(Shape) (or fillPolygon()) of path() in color(), by the path's winding
///   rule (a java.awt.Polygon's is EVEN_ODD);
/// - TEXT: Graphics2D.drawString() of a text at origin() in color(), in the sans-serif font of
///   pointSize() points (Java's Graphics default, plain: Helvetica in OpenRocket's PDF, the
///   bundled DejaVu Sans in QtRocket's, Font::SANS_SERIF), turned by rotation() radians about the
///   origin (Graphics2D.rotate(theta, x, y) before drawing: a positive angle turns +x towards
///   +y, clockwise on the page), aligned by horizontalAlignment() and verticalAlignment().
///
/// A text is either one of the templates' fixed texts (text() other than VERBATIM: the GUI shows
/// the tr() of textKey(), or of the English text for one OpenRocket writes without a key), or
/// VERBATIM, a component's name, shown as it is. Where Java places a text by its font's metrics
/// (the fin marking guide's "Front": drawString(text, x - stringWidth - 3, y + height / 2 - 3)
/// with the metrics' int values), the item gives the anchor and the rule, and the GUI measures
/// the text with its own font: the origin is then (x - 3, y - 3), the alignment RIGHT and
/// HALF_LINE_BELOW.
///
/// The printed reports (the design report, the parts detail and the Monte Carlo report, which
/// OpenRocket hands to iText as paragraphs, tables and images) add what a template does not
/// draw; ReportFlow lays them out into these items, in the same frame:
/// - a report's text, reportText(): a TEXT whose font() is REPORT_SERIF, the DejaVu Serif that
///   OpenRocket and QtRocket bundle (ReportFontMetrics), plain or bold(), with the width() the
///   layout measured it with. The text is final (VERBATIM: the reports' models hold the
///   translated texts) and starts at origin() on its baseline. The font file has no bold face:
///   iText draws a bold text filled and stroked with a line of kReportBoldStrokeFactor times the
///   font size, and so does the GUI;
/// - FIGURE, CHART and ICON, box(): a picture the GUI paints into bounds(), the design report's
///   rocket figure, a chart of the Monte Carlo report or a component's icon of the parts detail.
///   reference() says which one: the report's model numbers its figures and charts, and an
///   ICON's is the component's kind, iconKind().
class PrintItem
{
public:
    /// What the item draws.
    enum class Kind
    {
        /// The outline of path() drawn with stroke().
        STROKE,
        /// The inside of path() filled.
        FILL,
        /// A text.
        TEXT,
        /// A report's figure: the GUI paints it into bounds().
        FIGURE,
        /// A report's chart: the GUI paints it into bounds().
        CHART,
        /// A component's icon in a report: the GUI paints it into bounds().
        ICON,
    };

    /// The font of a TEXT.
    enum class Font
    {
        /// The sans-serif font of the templates' texts (Java's Graphics default): Helvetica in
        /// OpenRocket's PDF; printed in the bundled DejaVu Sans, which QtRocket's PDF embeds (the
        /// user's decision for Milestone 8: a page looks the same on every machine).
        SANS_SERIF,
        /// The reports' font, the bundled DejaVu Serif.
        REPORT_SERIF,
    };

    /// Which text a TEXT item shows.
    enum class Text
    {
        /// The item's own text (a component's name), as it is; also the text() of the items
        /// that are no TEXT.
        VERBATIM,
        /// "Front", FinMarkingGuide.lbl.Front: the fin marking guide's tab at the fore end.
        FIN_MARKING_GUIDE_FRONT,
        /// "in  cm" (two spaces; no key: Rule writes it itself): the rule's corner label.
        RULE_IN_CM,
        /// "cm" (no key): the label of the rule's centimetre scale.
        RULE_CM,
        /// "in" (no key): the label of the rule's inch scale.
        RULE_IN,
    };

    /// Where the text runs from the origin's x.
    enum class HorizontalAlignment
    {
        /// The text starts at the origin (drawString(text, x, y)).
        LEFT,
        /// The text ends at the origin: it starts its advance width (FontMetrics.stringWidth())
        /// left of it.
        RIGHT,
    };

    /// Where the baseline is from the origin's y.
    enum class VerticalAlignment
    {
        /// The baseline is at the origin.
        BASELINE,
        /// The baseline is half the font's line height (FontMetrics.getHeight() / 2, an int
        /// division in Java) below the origin.
        HALF_LINE_BELOW,
    };

    /// The default text size, Java2D's default font's 12 points.
    static constexpr float kDefaultPointSize = 12.0F;

    /// The width of the line a bold report text is stroked with, as a part of its font size
    /// (iText's simulated bold for a font without a bold face: text render mode 2 with a line
    /// of size / 30: 0.3 points at 9, 0.4 at 12, as the probe report-layout reads them back).
    static constexpr float kReportBoldStrokeFactor = 1.0F / 30.0F;

    /// The width of the line a bold report text of @p pointSize points is stroked with: the size
    /// divided by 30, in float as iText computes it (kReportBoldStrokeFactor times the size but
    /// for the last bit).
    [[nodiscard]] static constexpr float reportBoldStrokeWidth(float pointSize) noexcept
    {
        return pointSize / 30.0F;
    }

    /// A STROKE of @p path with @p pen in @p color.
    [[nodiscard]] static PrintItem stroke(FigurePath path, PrintStroke pen, const Color& color);

    /// A FILL of @p path in @p color.
    [[nodiscard]] static PrintItem fill(FigurePath path, const Color& color);

    /// A TEXT of the fixed text @p fixedText (not VERBATIM: BugError) at @p origin, LEFT and on
    /// the BASELINE, unrotated.
    [[nodiscard]] static PrintItem text(Text fixedText, Point2D origin, float pointSize,
                                        const Color& color);

    /// A VERBATIM TEXT of @p content at @p origin, LEFT and on the BASELINE, unrotated.
    [[nodiscard]] static PrintItem verbatimText(std::string content, Point2D origin,
                                                float pointSize, const Color& color);

    /// A report's text: a VERBATIM TEXT of @p content in the reports' font (REPORT_SERIF) of
    /// @p pointSize points, plain or @p bold, whose baseline starts at @p baselineStart (LEFT,
    /// BASELINE, unrotated) and which the layout measured @p width points wide.
    [[nodiscard]] static PrintItem reportText(std::string content, Point2D baselineStart,
                                              float pointSize, bool bold, const Color& color,
                                              float width);

    /// A FIGURE, CHART or ICON (@p kind; BugError for another kind): the picture @p reference
    /// in @p bounds. An ICON's reference is its ComponentKind (icon()).
    [[nodiscard]] static PrintItem box(Kind kind, const Rectangle2D& bounds, int reference);

    /// The ICON of a component of @p component's kind in @p bounds.
    [[nodiscard]] static PrintItem icon(const Rectangle2D& bounds, ComponentKind component);

    /// This TEXT turned by @p rotation radians about its origin (BugError for another kind).
    [[nodiscard]] PrintItem rotated(double rotation) const;

    /// This TEXT with the alignments @p horizontal and @p vertical (BugError for another kind).
    [[nodiscard]] PrintItem aligned(HorizontalAlignment horizontal,
                                    VerticalAlignment   vertical) const;

    /// This item moved by (@p dx, @p dy), as a Graphics2D translated by them draws it: every point
    /// of a STROKE's or FILL's path (a new Path2D.Double of the moved points, which keeps the
    /// winding rule: a Path2D.Float's floats move in double arithmetic, as Java's device
    /// coordinates do), a TEXT's origin, or the bounds of a FIGURE, CHART or ICON. A move by
    /// (0, 0) changes nothing (Java's identity transform leaves the coordinates as they are).
    [[nodiscard]] PrintItem translated(double dx, double dy) const;

    [[nodiscard]] Kind kind() const noexcept { return m_kind; }
    /// The outline of a STROKE or FILL (empty for a TEXT).
    [[nodiscard]] const FigurePath& path() const noexcept { return m_path; }
    /// The pen of a STROKE (the thin stroke for the others).
    [[nodiscard]] const PrintStroke& stroke() const noexcept { return m_stroke; }
    [[nodiscard]] const Color&       color() const noexcept { return m_color; }
    /// Which text a TEXT shows (VERBATIM for the others).
    [[nodiscard]] Text text() const noexcept { return m_text; }
    /// What a TEXT shows in English: englishText(text()), or a VERBATIM's own text (empty for the
    /// other kinds).
    [[nodiscard]] std::string_view textString() const noexcept;
    /// The origin of a TEXT ((0, 0) for the others).
    [[nodiscard]] Point2D origin() const noexcept { return m_origin; }
    /// The rotation of a TEXT about its origin, in radians.
    [[nodiscard]] double rotation() const noexcept { return m_rotation; }
    /// The font size of a TEXT in points.
    [[nodiscard]] float               pointSize() const noexcept { return m_pointSize; }
    [[nodiscard]] HorizontalAlignment horizontalAlignment() const noexcept
    {
        return m_horizontalAlignment;
    }
    [[nodiscard]] VerticalAlignment verticalAlignment() const noexcept
    {
        return m_verticalAlignment;
    }
    /// The font of a TEXT: REPORT_SERIF for a report's text, SANS_SERIF for every other item.
    [[nodiscard]] Font font() const noexcept { return m_font; }
    /// True for a report's text in the bold style.
    [[nodiscard]] bool bold() const noexcept { return m_bold; }
    /// The width the layout measured a report's text with, in points (0 for every other item,
    /// whose text the GUI measures).
    [[nodiscard]] float width() const noexcept { return m_width; }
    /// True for a FIGURE, CHART or ICON.
    [[nodiscard]] bool isBox() const noexcept
    {
        return m_kind == Kind::FIGURE || m_kind == Kind::CHART || m_kind == Kind::ICON;
    }
    /// Where a FIGURE, CHART or ICON is painted (an empty rectangle at (0, 0) for the others).
    [[nodiscard]] const Rectangle2D& bounds() const noexcept { return m_bounds; }
    /// Which picture a FIGURE, CHART or ICON shows (0 for the others).
    [[nodiscard]] int reference() const noexcept { return m_reference; }
    /// The kind of the component whose icon an ICON shows (BugError for another kind).
    [[nodiscard]] ComponentKind iconKind() const;

    /// The translation key of a fixed text ("FinMarkingGuide.lbl.Front"); empty for a text
    /// OpenRocket writes without a key and for VERBATIM.
    [[nodiscard]] static std::string_view textKey(Text text) noexcept;

    /// The English text of a fixed text ("Front", "in  cm", "cm", "in"); empty for VERBATIM.
    [[nodiscard]] static std::string_view englishText(Text text) noexcept;

    /// Equal kinds and equal fields (paths segment by segment).
    [[nodiscard]] bool operator==(const PrintItem&) const = default;

private:
    PrintItem() = default;

    Kind                m_kind{Kind::STROKE};
    FigurePath          m_path;
    PrintStroke         m_stroke;
    Color               m_color{Color::black()};
    Text                m_text{Text::VERBATIM};
    std::string         m_verbatimText;
    Point2D             m_origin;
    double              m_rotation{0.0};
    float               m_pointSize{kDefaultPointSize};
    HorizontalAlignment m_horizontalAlignment{HorizontalAlignment::LEFT};
    VerticalAlignment   m_verticalAlignment{VerticalAlignment::BASELINE};
    Font                m_font{Font::SANS_SERIF};
    bool                m_bold{false};
    float               m_width{0.0F};
    Rectangle2D         m_bounds;
    int                 m_reference{0};
};

/// Writes the item for a test's failure message: its kind, colour and path segments, or its text,
/// origin, size, rotation and alignments (a report's text: also its style and width), or a box's
/// bounds and reference. A template's item prints as it did before the reports' items existed.
std::ostream& operator<<(std::ostream& os, const PrintItem& item);

}  // namespace QtRocket
