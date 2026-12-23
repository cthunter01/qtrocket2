#include "QtRocket/file/svg/SvgBuilder.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "QtRocket/file/openrocket/OrkWriter.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// The XML declaration the JDK's serializer writes for a document that is not standalone.
constexpr std::string_view kXmlDeclaration =
    R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>)";
/// The indentation of the root's children (the serializer's indent amount with INDENT=yes).
constexpr std::string_view kIndent = "    ";
/// The version attribute of the root.
constexpr std::string_view kSvgVersion = "1.1";
/// How close the first and the last point of a path must be for it to be closed with "Z", in m.
constexpr double kClosingTolerance = 1e-10;
/// The share of the font size Java takes as a character's width.
constexpr double kCharacterWidthFactor = 0.6;
/// The share of the font size Java takes as the depth of the descenders below the baseline.
constexpr double kDescentFactor = 0.3;
/// The largest code point of the Basic Multilingual Plane: what lies beyond is a surrogate pair in
/// Java and a decimal reference in the serializer's output.
constexpr char32_t kLastBmpCodePoint = 0xFFFF;
/// DEL and the C1 controls, which the serializer writes as references in a text.
constexpr char32_t kFirstControlAfterAscii = 0x7F;
constexpr char32_t kLastC1Control          = 0x9F;

/// Java's String.format(Locale.ENGLISH, "%.3f", value).
[[nodiscard]] std::string formatDouble(double value)
{
    return Strings::formatFixed(value, 3);
}

/// Java's colorToString(): "none" for no colour, else "rgb(r,g,b)" (the alpha dropped).
[[nodiscard]] std::string colorToString(const std::optional<Color>& color)
{
    if (!color.has_value())
    {
        return "none";
    }
    return std::format("rgb({},{},{})", color->red(), color->green(), color->blue());
}

[[nodiscard]] double toSvgUnits(double meters) noexcept
{
    return meters * SvgBuilder::kOrUnitToSvgUnit;
}

/// Sets @p name to @p value on @p element, replacing an attribute of that name, and keeps the
/// attributes sorted by name (Element.setAttribute() on Xerces' attribute map). Every name here is
/// ASCII, for which std::string's order is Java's String.compareTo().
void setAttribute(SvgBuilder::Element& element, std::string_view name, std::string value)
{
    const auto position =
        std::ranges::lower_bound(element.attributes, name, {}, &SvgBuilder::Attribute::name);
    if (position != element.attributes.end() && position->name == name)
    {
        position->value = std::move(value);
        return;
    }
    element.attributes.insert(
        position, SvgBuilder::Attribute{.name = std::string(name), .value = std::move(value)});
}

/// "&#<code point>;".
void appendReference(std::string& out, char32_t codePoint)
{
    std::format_to(std::back_inserter(out), "&#{};", static_cast<std::uint32_t>(codePoint));
}

/// @p text as the serializer writes a text node, after the characters XML 1.0 does not allow were
/// dropped (see the class comment).
void appendEscapedText(std::string& out, std::string_view text)
{
    std::size_t            dropped = 0;
    const std::string      safe    = OrkWriter::sanitizeText(text, dropped);
    const std::string_view view(safe);
    std::size_t            position = 0;
    while (position < view.size())
    {
        const std::size_t start     = position;
        const char32_t    codePoint = Strings::nextCodePoint(view, position);
        switch (codePoint)
        {
            case U'&':
                out += "&amp;";
                break;
            case U'<':
                out += "&lt;";
                break;
            case U'>':
                out += "&gt;";
                break;
            case U'\r':
                out += "&#13;";
                break;
            default:
                if ((codePoint >= kFirstControlAfterAscii && codePoint <= kLastC1Control) ||
                    codePoint > kLastBmpCodePoint)
                {
                    appendReference(out, codePoint);
                }
                else
                {
                    out.append(view.substr(start, position - start));
                }
                break;
        }
    }
}

/// @p value as the serializer writes an attribute value (without its quotes), after the characters
/// XML 1.0 does not allow were dropped.
void appendEscapedAttribute(std::string& out, std::string_view value)
{
    std::size_t            dropped = 0;
    const std::string      safe    = OrkWriter::sanitizeText(value, dropped);
    const std::string_view view(safe);
    std::size_t            position = 0;
    while (position < view.size())
    {
        const std::size_t start     = position;
        const char32_t    codePoint = Strings::nextCodePoint(view, position);
        switch (codePoint)
        {
            case U'&':
                out += "&amp;";
                break;
            case U'<':
                out += "&lt;";
                break;
            case U'>':
                out += "&gt;";
                break;
            case U'"':
                out += "&quot;";
                break;
            case U'\t':
                out += "&#9;";
                break;
            case U'\n':
                out += "&#10;";
                break;
            case U'\r':
                out += "&#13;";
                break;
            default:
                if (codePoint > kLastBmpCodePoint)
                {
                    appendReference(out, codePoint);
                }
                else
                {
                    out.append(view.substr(start, position - start));
                }
                break;
        }
    }
}

/// Whether @p name declares a namespace, which the serializer writes before the other attributes.
[[nodiscard]] bool isNamespaceDeclaration(std::string_view name) noexcept
{
    return name == "xmlns" || name.starts_with("xmlns:");
}

void appendAttribute(std::string& out, const SvgBuilder::Attribute& attribute)
{
    out += ' ';
    out += attribute.name;
    out += "=\"";
    appendEscapedAttribute(out, attribute.value);
    out += '"';
}

/// "<name" and the attributes of @p element: the namespace declarations, then the others, each in
/// the order of the element's attributes (by name).
void appendStartTag(std::string& out, const SvgBuilder::Element& element)
{
    out += '<';
    out += element.name;
    for (const SvgBuilder::Attribute& attribute : element.attributes)
    {
        if (isNamespaceDeclaration(attribute.name))
        {
            appendAttribute(out, attribute);
        }
    }
    for (const SvgBuilder::Attribute& attribute : element.attributes)
    {
        if (!isNamespaceDeclaration(attribute.name))
        {
            appendAttribute(out, attribute);
        }
    }
}

/// Java's createCirclePath(): two half circles from (cx + r, cy) through (cx - r, cy) and back, in
/// mm, the sweep flag 0 when @p reverse.
[[nodiscard]] std::string createCirclePath(double cx, double cy, double radius, bool reverse)
{
    const double      startX = cx + radius;
    const double      startY = cy;
    const double      endX   = cx - radius;
    const double      endY   = cy;
    const int         sweep  = reverse ? 0 : 1;
    const std::string r      = formatDouble(radius);
    return std::format("M{},{} A{},{} 0 1,{} {},{} A{},{} 0 1,{} {},{} ", formatDouble(startX),
                       formatDouble(startY), r, r, sweep, formatDouble(endX), formatDouble(endY), r,
                       r, sweep, formatDouble(startX), formatDouble(startY));
}

}  // namespace

std::optional<std::string_view> SvgBuilder::Element::attribute(
    std::string_view attributeName) const noexcept
{
    const auto found = std::ranges::find(attributes, attributeName, &Attribute::name);
    if (found == attributes.end())
    {
        return std::nullopt;
    }
    return std::string_view(found->value);
}

std::string_view SvgBuilder::lineCapValue(LineCap lineCap)
{
    switch (lineCap)
    {
        case LineCap::BUTT:
            return "butt";
        case LineCap::ROUND:
            return "round";
        case LineCap::SQUARE:
            return "square";
    }
    QTROCKET_UNREACHABLE();
}

SvgBuilder::SvgBuilder() : m_root{.name = "svg", .attributes = {}, .text = {}}
{
    setAttribute(m_root, "xmlns", std::string(kSvgNamespace));
    setAttribute(m_root, "version", std::string(kSvgVersion));
}

void SvgBuilder::addPath(std::span<const Coordinate> coordinates, double xPos, double yPos,
                         const std::optional<Color>& fill, const std::optional<Color>& stroke,
                         double strokeWidth, LineCap lineCap)
{
    Element     path{.name = "path", .attributes = {}, .text = {}};
    std::string dAttribute;

    trackStrokeWidth(stroke, strokeWidth);

    bool first = true;
    for (const Coordinate& coordinate : coordinates)
    {
        const double x = toSvgUnits(coordinate.x + xPos + m_originX);
        const double y = toSvgUnits(coordinate.y + yPos + m_originY);
        updateCanvasSize(x, y);
        dAttribute += first ? 'M' : 'L';
        dAttribute += formatDouble(x);
        dAttribute += ',';
        dAttribute += formatDouble(y);
        dAttribute += ' ';
        first = false;
    }

    // Close the path if it's the same start and end point
    if (coordinates.size() > 2 &&
        std::abs(coordinates.front().x - coordinates.back().x) < kClosingTolerance &&
        std::abs(coordinates.front().y - coordinates.back().y) < kClosingTolerance)
    {
        dAttribute += 'Z';
    }

    setAttribute(path, "d", std::move(dAttribute));
    setAttribute(path, "fill", colorToString(fill));
    setAttribute(path, "stroke", colorToString(stroke));
    setAttribute(path, "stroke-width", formatDouble(strokeWidth));
    setAttribute(path, "stroke-linecap", std::string(lineCapValue(lineCap)));
    m_elements.push_back(std::move(path));
}

void SvgBuilder::addPath(std::span<const Coordinate> coordinates, const std::optional<Color>& fill,
                         const std::optional<Color>& stroke, double strokeWidth, LineCap lineCap)
{
    addPath(coordinates, 0, 0, fill, stroke, strokeWidth, lineCap);
}

void SvgBuilder::addCircle(double centerX, double centerY, double radius,
                           const std::optional<Color>& fill, const std::optional<Color>& stroke,
                           double strokeWidth)
{
    Element circle{.name = "circle", .attributes = {}, .text = {}};

    const double cx = toSvgUnits(centerX + m_originX);
    const double cy = toSvgUnits(centerY + m_originY);
    const double r  = toSvgUnits(radius);

    trackStrokeWidth(stroke, strokeWidth);
    updateCanvasSize(cx - r, cy - r);
    updateCanvasSize(cx + r, cy + r);

    setAttribute(circle, "cx", formatDouble(cx));
    setAttribute(circle, "cy", formatDouble(cy));
    setAttribute(circle, "r", formatDouble(r));
    setAttribute(circle, "fill", colorToString(fill));
    setAttribute(circle, "stroke", colorToString(stroke));
    setAttribute(circle, "stroke-width", formatDouble(strokeWidth));
    m_elements.push_back(std::move(circle));
}

void SvgBuilder::addAnnulus(double centerX, double centerY, double outerRadius, double innerRadius,
                            const std::optional<Color>& fill, const std::optional<Color>& stroke,
                            double strokeWidth)
{
    if (innerRadius <= 0)
    {
        addCircle(centerX, centerY, outerRadius, fill, stroke, strokeWidth);
        return;
    }

    Element      path{.name = "path", .attributes = {}, .text = {}};
    const double cx    = toSvgUnits(centerX + m_originX);
    const double cy    = toSvgUnits(centerY + m_originY);
    const double outer = toSvgUnits(outerRadius);
    const double inner = toSvgUnits(innerRadius);

    std::string builder;
    builder += createCirclePath(cx, cy, outer, false);
    builder += createCirclePath(cx, cy, inner, true);
    builder += 'Z';

    trackStrokeWidth(stroke, strokeWidth);
    updateCanvasSize(cx - outer, cy - outer);
    updateCanvasSize(cx + outer, cy + outer);

    setAttribute(path, "d", std::move(builder));
    setAttribute(path, "fill-rule", "evenodd");
    setAttribute(path, "fill", colorToString(fill));
    setAttribute(path, "stroke", colorToString(stroke));
    setAttribute(path, "stroke-width", formatDouble(strokeWidth));
    m_elements.push_back(std::move(path));
}

void SvgBuilder::addLine(double startX, double startY, double endX, double endY,
                         const std::optional<Color>& stroke, double strokeWidth, LineCap lineCap)
{
    Element line{.name = "line", .attributes = {}, .text = {}};

    const double x1 = toSvgUnits(startX + m_originX);
    const double y1 = toSvgUnits(startY + m_originY);
    const double x2 = toSvgUnits(endX + m_originX);
    const double y2 = toSvgUnits(endY + m_originY);

    trackStrokeWidth(stroke, strokeWidth);
    updateCanvasSize(x1, y1);
    updateCanvasSize(x2, y2);

    setAttribute(line, "x1", formatDouble(x1));
    setAttribute(line, "y1", formatDouble(y1));
    setAttribute(line, "x2", formatDouble(x2));
    setAttribute(line, "y2", formatDouble(y2));
    setAttribute(line, "stroke", colorToString(stroke));
    setAttribute(line, "stroke-width", formatDouble(strokeWidth));
    setAttribute(line, "stroke-linecap", std::string(lineCapValue(lineCap)));
    m_elements.push_back(std::move(line));
}

void SvgBuilder::addCrosshair(double centerX, double centerY, double armHalfWidth,
                              double armHalfHeight, const std::optional<Color>& stroke,
                              double strokeWidth)
{
    addLine(centerX - armHalfWidth, centerY, centerX + armHalfWidth, centerY, stroke, strokeWidth,
            LineCap::SQUARE);
    addLine(centerX, centerY - armHalfHeight, centerX, centerY + armHalfHeight, stroke, strokeWidth,
            LineCap::SQUARE);
}

void SvgBuilder::addText(double x, double y, std::string_view text, double fontSize,
                         const std::optional<Color>& fill, std::string_view anchor)
{
    Element textElement{.name = "text", .attributes = {}, .text = {}};

    const double svgX = toSvgUnits(x + m_originX);
    const double svgY = toSvgUnits(y + m_originY);

    // Estimate text width: average character width is about 0.6 * font size for most fonts
    const double estimatedTextWidth =
        static_cast<double>(Strings::javaLength(text)) * fontSize * kCharacterWidthFactor;

    // Update canvas size to account for text bounds
    // Text extends above baseline (y - fontSize) and below baseline (y + fontSize * 0.3 for
    // descenders). For horizontal extent, account for anchor position
    if (anchor == kMiddleAnchor)
    {
        // Text is centered at x, extends left and right
        const double halfWidth = estimatedTextWidth / 2.0;
        updateCanvasSize(svgX - halfWidth, svgY - fontSize);
        updateCanvasSize(svgX + halfWidth, svgY + (fontSize * kDescentFactor));
    }
    else if (anchor == "end")
    {
        // Text ends at x, extends left
        updateCanvasSize(svgX - estimatedTextWidth, svgY - fontSize);
        updateCanvasSize(svgX, svgY + (fontSize * kDescentFactor));
    }
    else
    {
        // "start", no anchor and any other: text starts at x and extends right
        updateCanvasSize(svgX, svgY - fontSize);
        updateCanvasSize(svgX + estimatedTextWidth, svgY + (fontSize * kDescentFactor));
    }

    setAttribute(textElement, "x", formatDouble(svgX));
    setAttribute(textElement, "y", formatDouble(svgY));
    setAttribute(textElement, "font-size", formatDouble(fontSize));
    setAttribute(textElement, "fill", colorToString(fill.value_or(Color::black())));
    if (!anchor.empty())
    {
        setAttribute(textElement, "text-anchor", std::string(anchor));
    }
    textElement.text = std::string(text);
    m_elements.push_back(std::move(textElement));
}

void SvgBuilder::setOrigin(double originX, double originY) noexcept
{
    m_originX = originX;
    m_originY = originY;
}

void SvgBuilder::translate(double deltaX, double deltaY) noexcept
{
    m_originX += deltaX;
    m_originY += deltaY;
}

void SvgBuilder::updateCanvasSize(double x, double y) noexcept
{
    // Java's comparisons as they are written: a NaN coordinate and a zero of the other sign leave
    // a bound as it is.
    // NOLINTNEXTLINE(readability-use-std-min-max): Java's if, kept for its NaN and signed zeros
    if (x < m_minX)
    {
        m_minX = x;
    }
    // NOLINTNEXTLINE(readability-use-std-min-max): see above
    if (y < m_minY)
    {
        m_minY = y;
    }
    // NOLINTNEXTLINE(readability-use-std-min-max): see above
    if (x > m_maxX)
    {
        m_maxX = x;
    }
    // NOLINTNEXTLINE(readability-use-std-min-max): see above
    if (y > m_maxY)
    {
        m_maxY = y;
    }
}

void SvgBuilder::trackStrokeWidth(const std::optional<Color>& stroke, double strokeWidth) noexcept
{
    if (stroke.has_value() && strokeWidth > m_maxStrokeWidth)
    {
        m_maxStrokeWidth = strokeWidth;
    }
}

void SvgBuilder::finalizeSvg()
{
    constexpr double kUnset = std::numeric_limits<double>::max();
    if (m_minX == kUnset || m_minY == kUnset)
    {
        m_minX = 0;
        m_minY = 0;
        m_maxX = 0;
        m_maxY = 0;
    }
    // Expand bounds by half the maximum stroke width to account for stroke rendering
    const double strokeOffset = m_maxStrokeWidth / 2.0;

    const double finalMinX   = m_minX - strokeOffset;
    const double finalMinY   = m_minY - strokeOffset;
    const double finalWidth  = (m_maxX - m_minX) + (2 * strokeOffset);
    const double finalHeight = (m_maxY - m_minY) + (2 * strokeOffset);

    setAttribute(m_root, "width", formatDouble(finalWidth) + "mm");
    setAttribute(m_root, "height", formatDouble(finalHeight) + "mm");
    setAttribute(m_root, "viewBox",
                 std::format("{} {} {} {}", formatDouble(finalMinX), formatDouble(finalMinY),
                             formatDouble(finalWidth), formatDouble(finalHeight)));
}

std::string SvgBuilder::text()
{
    finalizeSvg();
    return serialize();
}

Result<void> SvgBuilder::writeToFile(const std::filesystem::path& file)
{
    return writeTextFile(file, text());
}

std::string SvgBuilder::serialize() const
{
    std::string out(kXmlDeclaration);
    out += '\n';
    appendStartTag(out, m_root);
    if (m_elements.empty())
    {
        out += "/>\n";
        return out;
    }
    out += ">\n";
    for (const Element& element : m_elements)
    {
        out += kIndent;
        appendStartTag(out, element);
        if (element.text.empty())
        {
            out += "/>\n";
            continue;
        }
        out += '>';
        appendEscapedText(out, element.text);
        out += "</";
        out += element.name;
        out += ">\n";
    }
    out += "</";
    out += m_root.name;
    out += ">\n";
    return out;
}

}  // namespace QtRocket
