#pragma once

#include <iosfwd>
#include <string>
#include <string_view>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/print/PrintStroke.h"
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
///   pointSize() points (Java's Graphics default, Helvetica in OpenRocket's PDF; plain), turned
///   by rotation() radians about the origin (Graphics2D.rotate(theta, x, y) before drawing: a
///   positive angle turns +x towards +y, clockwise on the page), aligned by
///   horizontalAlignment() and verticalAlignment().
///
/// A text is either one of the templates' fixed texts (text() other than VERBATIM: the GUI shows
/// the tr() of textKey(), or of the English text for one OpenRocket writes without a key), or
/// VERBATIM, a component's name, shown as it is. Where Java places a text by its font's metrics
/// (the fin marking guide's "Front": drawString(text, x - stringWidth - 3, y + height / 2 - 3)
/// with the metrics' int values), the item gives the anchor and the rule, and the GUI measures
/// the text with its own font: the origin is then (x - 3, y - 3), the alignment RIGHT and
/// HALF_LINE_BELOW.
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

    /// This TEXT turned by @p rotation radians about its origin (BugError for another kind).
    [[nodiscard]] PrintItem rotated(double rotation) const;

    /// This TEXT with the alignments @p horizontal and @p vertical (BugError for another kind).
    [[nodiscard]] PrintItem aligned(HorizontalAlignment horizontal,
                                    VerticalAlignment   vertical) const;

    /// This item moved by (@p dx, @p dy), as a Graphics2D translated by them draws it: every point
    /// of a STROKE's or FILL's path (a new Path2D.Double of the moved points, which keeps the
    /// winding rule: a Path2D.Float's floats move in double arithmetic, as Java's device
    /// coordinates do), or a TEXT's origin. A move by (0, 0) changes nothing (Java's identity
    /// transform leaves the coordinates as they are).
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
};

/// Writes the item for a test's failure message: its kind, colour and path segments, or its text,
/// origin, size, rotation and alignments.
std::ostream& operator<<(std::ostream& os, const PrintItem& item);

}  // namespace QtRocket
