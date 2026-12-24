#pragma once

#include <filesystem>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

/// Builds an SVG sheet of outlines and labels (OpenRocket's core file/svg/export/SVGBuilder, named
/// after the CsvExport precedent), the writer of the SVG parts export: the exporters
/// (TubeSvgExporter, FinSvgExporter, ProfileSvgExporter, RingSvgExporter, RailButtonSvgExporter)
/// add paths, circles, lines and texts in metres, the builder converts them to millimetres (x
/// 1000), keeps the extent of everything drawn and writes the document.
///
/// The document model is Java's DOM: an <svg> root with the attributes xmlns
/// "http://www.w3.org/2000/svg" and version "1.1", to which finalizeSvg() adds width, height and
/// viewBox, and one child element per call in the order of the calls (root(), elements()). Each
/// attribute value is the text Java gives it: numbers as String.format(Locale.ENGLISH, "%.3f"),
/// which is Strings::formatFixed(value, 3) (Java's rounding half up of the shortest digits, "1.588"
/// for 1.5875, "-0.000" for a negative value that rounds to zero, "NaN", "Infinity"), colours as
/// "rgb(r,g,b)" (the alpha dropped) and "none" for no colour (Java's null), a path's d as "M" and
/// the first point's x, a comma and its y, then "L" and the same for every further point, each
/// point followed by a space, and "Z" at the end when there are more than two points and the
/// first and the last agree within 1e-10 m in x and in y (before any offset). The attributes are
/// held sorted by name, as Xerces' attribute map holds them.
///
/// The text (text(), writeToFile()) is what the JDK 17 serializer (a Transformer with
/// OutputKeys.INDENT) writes for that DOM, byte for byte (SvgBuilderTests pins the output of the
/// probe svg-builder of tools/openrocket-probes):
/// - the declaration <?xml version="1.0" encoding="UTF-8" standalone="no"?> and a line feed;
/// - the root's start tag with the namespace declaration xmlns first and then the other attributes
///   in alphabetical order (height, version, viewBox, width), and a line feed; a root without
///   children is written as an empty element ("/>") instead, and nothing follows it;
/// - each child on a line of its own, indented by four spaces, with its attributes in alphabetical
///   order (path: d fill stroke stroke-linecap stroke-width; the annulus' path: d fill fill-rule
///   stroke stroke-width; circle: cx cy fill r stroke stroke-width; line: stroke stroke-linecap
///   stroke-width x1 x2 y1 y2; text: fill font-size text-anchor x y), as an empty element ("/>")
///   when it has no text, otherwise with its text between its start and its end tag;
/// - the root's end tag </svg> and a line feed.
/// An attribute value is written between double quotes with &, <, >, " as &amp; &lt; &gt; &quot;, a
/// tab, a line feed and a carriage return as &#9; &#10; &#13; and a character beyond U+FFFF as its
/// decimal reference (&#128512;). A text is written with &, <, > as &amp; &lt; &gt;, a carriage
/// return as &#13;, DEL and the C1 controls (U+007F to U+009F) and every character beyond U+FFFF as
/// decimal references, quotes, apostrophes, tabs and line feeds as they are.
///
/// Bounds (finalizeSvg()): every point drawn (a path's points, a circle's bounding square, a line's
/// ends, a text's estimated box) widens the extent, in mm; the viewBox is that extent widened on
/// every side by half the widest stroke drawn with a colour, and width and height are its size in
/// "mm". A text's box is estimated: from the anchor point up by the font size and down by 0.3 times
/// it, and as wide as Java's String.length() (UTF-16 code units, Strings::javaLength()) times the
/// font size times 0.6, to the right of the anchor point for the anchor "start", an empty anchor
/// and any anchor Java does not know, centred on it for "middle", to its left for "end". A
/// coordinate that is NaN widens nothing; a sheet that nothing widened in x or in y is the empty
/// extent at 0.
///
/// Deviations from OpenRocket (decision E3 of tier 10, "never write a file that neither program can
/// read", and QtRocket's file rules):
/// - Texts and attribute values are written as well-formed UTF-8 without the characters XML 1.0
///   does not allow in a document: a byte sequence that is not UTF-8 becomes U+FFFD, and the C0
///   controls but tab, line feed and carriage return, and the noncharacters U+FFFE and U+FFFF, are
///   dropped (OrkWriter::sanitizeText()). Java writes the controls as references ("&#1;", "&#0;")
///   and the noncharacters as they are, which no XML reader accepts: viewers refuse such a file.
///   Only the written characters change; the label's estimated width still counts every character
///   given, as Java's does. (A lone surrogate, which makes Java's export fail with "Invalid UTF-16
///   surrogate detected", cannot occur in UTF-8 text.)
/// - Every line ends with '\n' on every platform (U-M8-4): Java writes the platform's line
///   separator, "\r\n" on Windows, also for a line feed inside a label.
/// - The channels of "rgb(r,g,b)" are written with ASCII digits. Java formats them in the default
///   locale (String.format() without Locale.ENGLISH), which writes the locale's own digits where it
///   has them: 128 as U+0661 U+0662 U+0668 in ar_SA, a colour no SVG reader knows (OpenRocket bug
///   208). They are written as the Color holds them: Java's AWT colours cannot leave 0 to 255, the
///   callers' colours (the SVG preferences) are clamped there.
/// - text() gives the text in memory. writeToFile() writes it with FileIo::writeTextFile(), in
///   place as Java writes the file, and gives ErrorCode::IO with FileIo's message where Java
///   throws a TransformerException.
class SvgBuilder
{
public:
    /// The stroke's line cap (Java: SVGBuilder.LineCap).
    enum class LineCap
    {
        BUTT,    ///< the stroke ends at the end of the line ("butt")
        ROUND,   ///< the stroke ends in a half circle ("round")
        SQUARE,  ///< the stroke goes on by half its width ("square")
    };

    /// One attribute of an element: its name and its value, the text Java sets (not yet escaped).
    struct Attribute
    {
        std::string name;
        std::string value;
    };

    /// One element of the document: its name, its attributes sorted by name, and its text (empty
    /// for an element without text, which is every element but a <text> with a non-empty label).
    struct Element
    {
        std::string            name;
        std::vector<Attribute> attributes;
        std::string            text;

        /// The value of the attribute @p attributeName, or nullopt when the element has none.
        [[nodiscard]] std::optional<std::string_view> attribute(
            std::string_view attributeName) const noexcept;
    };

    /// OpenRocket's units are metres, the SVG's millimetres (Java: OR_UNIT_TO_SVG_UNIT).
    static constexpr double kOrUnitToSvgUnit = 1000;
    /// The namespace of the root (its xmlns attribute).
    static constexpr std::string_view kSvgNamespace = "http://www.w3.org/2000/svg";
    /// The anchor of addText() without one (Java's addText() of five arguments).
    static constexpr std::string_view kMiddleAnchor = "middle";

    /// LineCap.getValue(): "butt", "round" or "square".
    [[nodiscard]] static std::string_view lineCapValue(LineCap lineCap);

    /// An empty sheet: the <svg> root with xmlns and version "1.1" (Java's constructor).
    SvgBuilder();

    /// Adds a <path> through @p coordinates (their x and y, in m) moved by @p xPos and @p yPos and
    /// by the origin: d (see the class comment), fill and stroke (a colour or "none"), stroke-width
    /// (@p strokeWidth, in mm) and stroke-linecap. Every point widens the extent; the stroke width
    /// counts for the bounds when there is a stroke colour.
    void addPath(std::span<const Coordinate> coordinates, double xPos, double yPos,
                 const std::optional<Color>& fill, const std::optional<Color>& stroke,
                 double strokeWidth, LineCap lineCap = LineCap::SQUARE);

    /// addPath() without an offset.
    void addPath(std::span<const Coordinate> coordinates, const std::optional<Color>& fill,
                 const std::optional<Color>& stroke, double strokeWidth,
                 LineCap lineCap = LineCap::SQUARE);

    /// Adds a <circle> of @p radius around (@p centerX, @p centerY) moved by the origin (in m):
    /// cx, cy, r, fill, stroke and stroke-width (in mm). Its bounding square widens the extent.
    void addCircle(double centerX, double centerY, double radius, const std::optional<Color>& fill,
                   const std::optional<Color>& stroke, double strokeWidth);

    /// Adds a ring between @p innerRadius and @p outerRadius around (@p centerX, @p centerY) as a
    /// <path> of four arcs with fill-rule "evenodd", or, for an inner radius that is not above 0, a
    /// circle of the outer radius (addCircle()). Its outer bounding square widens the extent. No
    /// exporter of OpenRocket draws one.
    void addAnnulus(double centerX, double centerY, double outerRadius, double innerRadius,
                    const std::optional<Color>& fill, const std::optional<Color>& stroke,
                    double strokeWidth);

    /// Adds a <line> from (@p startX, @p startY) to (@p endX, @p endY) moved by the origin (in m):
    /// stroke, stroke-linecap, stroke-width (in mm), x1, x2, y1 and y2. Both ends widen the extent.
    void addLine(double startX, double startY, double endX, double endY,
                 const std::optional<Color>& stroke, double strokeWidth,
                 LineCap lineCap = LineCap::BUTT);

    /// Adds a crosshair centred on (@p centerX, @p centerY): a horizontal line @p armHalfWidth to
    /// either side and then a vertical one @p armHalfHeight up and down, both with square caps.
    void addCrosshair(double centerX, double centerY, double armHalfWidth, double armHalfHeight,
                      const std::optional<Color>& stroke, double strokeWidth);

    /// Adds a <text> of @p text at (@p x, @p y) moved by the origin (in m), @p fontSize in mm: fill
    /// (@p fill, black for none), font-size, x, y, and text-anchor when @p anchor is not empty (an
    /// empty anchor is Java's null or empty one). Its estimated box widens the extent (see the
    /// class comment).
    void addText(double x, double y, std::string_view text, double fontSize,
                 const std::optional<Color>& fill, std::string_view anchor = kMiddleAnchor);

    /// Makes (@p originX, @p originY) the origin, which every later element is moved by (in m).
    void setOrigin(double originX, double originY) noexcept;

    /// Moves the origin by (@p deltaX, @p deltaY).
    void translate(double deltaX, double deltaY) noexcept;

    [[nodiscard]] double getOriginX() const noexcept { return m_originX; }
    [[nodiscard]] double getOriginY() const noexcept { return m_originY; }

    /// Sets the root's width, height (each "<size>mm") and viewBox ("<x> <y> <width> <height>")
    /// from the extent and the widest stroke (Java: finalizeSVG()). As in Java, a sheet that
    /// nothing has widened yet gets the extent 0 to 0 for good: an element added afterwards widens
    /// it from the origin of the sheet.
    void finalizeSvg();

    /// The document's text: finalizeSvg(), then the text the JDK 17 serializer writes (Java's
    /// writeToFile() without the file). The same builder gives the same text again.
    [[nodiscard]] std::string text();

    /// Writes text() to @p file, replacing it (Java: writeToFile()). ErrorCode::IO with FileIo's
    /// message when it cannot be written.
    [[nodiscard]] Result<void> writeToFile(const std::filesystem::path& file);

    /// The <svg> root: its name and attributes (after finalizeSvg(): height, version, viewBox,
    /// width and xmlns); its children are elements().
    [[nodiscard]] const Element& root() const noexcept { return m_root; }

    /// The root's children, in the order they were added.
    [[nodiscard]] std::span<const Element> elements() const noexcept { return m_elements; }

private:
    void updateCanvasSize(double x, double y) noexcept;
    void trackStrokeWidth(const std::optional<Color>& stroke, double strokeWidth) noexcept;
    [[nodiscard]] std::string serialize() const;

    Element              m_root;
    std::vector<Element> m_elements;

    double m_minX{std::numeric_limits<double>::max()};
    double m_minY{std::numeric_limits<double>::max()};
    double m_maxX{-std::numeric_limits<double>::max()};
    double m_maxY{-std::numeric_limits<double>::max()};
    double m_maxStrokeWidth{0.0};
    double m_originX{0.0};
    double m_originY{0.0};
};

}  // namespace QtRocket
