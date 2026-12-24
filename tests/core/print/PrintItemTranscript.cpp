#include "print/PrintItemTranscript.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/PathSegment.h"
#include "QtRocket/figure/WindingRule.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Test
{

namespace
{

/// One call of the transcript, parsed.
struct TranscriptCall
{
    PrintItem::Kind          kind{PrintItem::Kind::STROKE};
    double                   width{1.0};
    int                      cap{2};
    int                      join{0};
    std::vector<double>      dash;
    double                   phase{0.0};
    Color                    color{0, 0, 0};
    std::vector<PathSegment> segments;
    std::string              text;
    Point2D                  origin;
    double                   pointSize{0.0};
    double                   rotationDegrees{0.0};
    /// The text's AWT metrics where the line has them: its advance width and line height.
    int awtWidth{0};
    int awtHeight{0};
    /// The golden notation's fields (the print-templates family, full precision): the miter
    /// limit and winding rule of a shape, a text's rotation in radians and alignments (its "at"
    /// is then the anchor the item's origin is).
    std::optional<double>                         miterLimit;
    std::optional<WindingRule>                    windingRule;
    std::optional<double>                         rotationRadians;
    std::optional<PrintItem::HorizontalAlignment> horizontalAlignment;
    std::optional<PrintItem::VerticalAlignment>   verticalAlignment;
};

/// The parts of @p text separated by @p separator (empty parts kept).
[[nodiscard]] std::vector<std::string_view> splitTranscriptText(std::string_view text,
                                                                char             separator)
{
    std::vector<std::string_view> parts;
    std::size_t                   start = 0;
    while (true)
    {
        const std::size_t end = text.find(separator, start);
        if (end == std::string_view::npos)
        {
            parts.push_back(text.substr(start));
            return parts;
        }
        parts.push_back(text.substr(start, end - start));
        start = end + 1;
    }
}

/// The numbers of "a,b,..." (nullopt when one does not parse).
[[nodiscard]] std::optional<std::vector<double>> transcriptNumbers(std::string_view text)
{
    std::vector<double> numbers;
    for (const std::string_view part : splitTranscriptText(text, ','))
    {
        const std::optional<double> value = Strings::javaParseDouble(part);
        if (!value)
        {
            return std::nullopt;
        }
        numbers.push_back(*value);
    }
    return numbers;
}

/// The point "x,y".
[[nodiscard]] std::optional<Point2D> transcriptPoint(std::string_view text)
{
    const std::optional<std::vector<double>> numbers = transcriptNumbers(text);
    if (!numbers || numbers->size() != 2)
    {
        return std::nullopt;
    }
    return Point2D{(*numbers)[0], (*numbers)[1]};
}

/// The colour "r,g,b" or "r,g,b,a".
[[nodiscard]] std::optional<Color> transcriptColor(std::string_view text)
{
    const std::optional<std::vector<double>> numbers = transcriptNumbers(text);
    if (!numbers || (numbers->size() != 3 && numbers->size() != 4))
    {
        return std::nullopt;
    }
    const auto channel = [&](std::size_t i) { return static_cast<int>((*numbers)[i]); };
    return Color{channel(0), channel(1), channel(2),
                 numbers->size() == 4 ? channel(3) : Color::kOpaque};
}

/// The segment type of a letter of the notation.
[[nodiscard]] std::optional<PathSegment::Type> transcriptSegmentType(std::string_view letter)
{
    if (letter == "M")
    {
        return PathSegment::Type::MOVE_TO;
    }
    if (letter == "L")
    {
        return PathSegment::Type::LINE_TO;
    }
    if (letter == "Q")
    {
        return PathSegment::Type::QUAD_TO;
    }
    if (letter == "C")
    {
        return PathSegment::Type::CUBIC_TO;
    }
    if (letter == "Z")
    {
        return PathSegment::Type::CLOSE;
    }
    return std::nullopt;
}

/// The segments of " M x,y L x,y ... Z" (nullopt when the text is not of the notation).
[[nodiscard]] std::optional<std::vector<PathSegment>> transcriptSegments(std::string_view text)
{
    std::vector<PathSegment>            segments;
    const std::vector<std::string_view> tokens = splitTranscriptText(text, ' ');
    std::size_t                         i      = 0;
    while (i < tokens.size())
    {
        if (tokens[i].empty())
        {
            ++i;
            continue;
        }
        const std::optional<PathSegment::Type> type = transcriptSegmentType(tokens[i]);
        if (!type)
        {
            return std::nullopt;
        }
        PathSegment segment{.type = *type, .points = {}};
        ++i;
        for (int p = 0; p < PathSegment::pointCount(*type); ++p, ++i)
        {
            const std::optional<Point2D> point =
                i < tokens.size() ? transcriptPoint(tokens[i]) : std::nullopt;
            if (!point)
            {
                return std::nullopt;
            }
            segment.points.at(static_cast<std::size_t>(p)) = *point;
        }
        segments.push_back(segment);
    }
    return segments;
}

/// The value of "name=value" among @p tokens, empty when there is none.
[[nodiscard]] std::string_view transcriptField(std::span<const std::string_view> tokens,
                                               std::string_view                  name)
{
    for (const std::string_view token : tokens)
    {
        if (token.size() > name.size() && token.starts_with(name) && token[name.size()] == '=')
        {
            return token.substr(name.size() + 1);
        }
    }
    return {};
}

/// The dash "[a,b,...]@phase" into @p call.
[[nodiscard]] bool parseTranscriptDash(std::string_view text, TranscriptCall& call)
{
    const std::size_t at = text.find("]@");
    if (!text.starts_with('[') || at == std::string_view::npos)
    {
        return false;
    }
    const std::optional<std::vector<double>> dash  = transcriptNumbers(text.substr(1, at - 1));
    const std::optional<double>              phase = Strings::javaParseDouble(text.substr(at + 2));
    if (!dash || !phase)
    {
        return false;
    }
    call.dash  = *dash;
    call.phase = *phase;
    return true;
}

/// The alignments of "align=<LEFT|RIGHT>/<BASELINE|HALF_LINE_BELOW>" into @p call (false when
/// the text is not that).
[[nodiscard]] bool parseTranscriptAlignment(std::string_view text, TranscriptCall& call)
{
    const std::vector<std::string_view> parts = splitTranscriptText(text, '/');
    if (parts.size() != 2)
    {
        return false;
    }
    if (parts[0] == "LEFT" || parts[0] == "RIGHT")
    {
        call.horizontalAlignment = parts[0] == "LEFT" ? PrintItem::HorizontalAlignment::LEFT
                                                      : PrintItem::HorizontalAlignment::RIGHT;
    }
    if (parts[1] == "BASELINE" || parts[1] == "HALF_LINE_BELOW")
    {
        call.verticalAlignment = parts[1] == "BASELINE"
                                     ? PrintItem::VerticalAlignment::BASELINE
                                     : PrintItem::VerticalAlignment::HALF_LINE_BELOW;
    }
    return call.horizontalAlignment.has_value() && call.verticalAlignment.has_value();
}

/// The rotation of a text call: "rad=<radians>" (the golden notation) or "rot=<degrees>" into
/// @p call (false when it has neither).
[[nodiscard]] bool parseTranscriptRotation(std::span<const std::string_view> tokens,
                                           TranscriptCall&                   call)
{
    if (const std::string_view radians = transcriptField(tokens, "rad"); !radians.empty())
    {
        call.rotationRadians = Strings::javaParseDouble(radians);
        return call.rotationRadians.has_value();
    }
    const std::optional<double> degrees = Strings::javaParseDouble(transcriptField(tokens, "rot"));
    call.rotationDegrees                = degrees.value_or(0.0);
    return degrees.has_value();
}

/// A text call: text "<string>" at x,y [align=<h>/<v>] rot=<degrees> (or rad=<radians>)
/// font=<name>/<style>/<size> ... color=...
[[nodiscard]] std::optional<TranscriptCall> parseTranscriptText(std::string_view rest)
{
    // rest: "\"<string>\" at x,y rot=..."
    const std::size_t close = rest.find("\" at ");
    if (!rest.starts_with('"') || close == std::string_view::npos)
    {
        return std::nullopt;
    }
    TranscriptCall call;
    call.kind                                  = PrintItem::Kind::TEXT;
    call.text                                  = std::string(rest.substr(1, close - 1));
    const std::vector<std::string_view> tokens = splitTranscriptText(rest.substr(close + 5), ' ');
    const std::optional<Point2D>        origin = transcriptPoint(tokens.front());
    const std::optional<Color>          color  = transcriptColor(transcriptField(tokens, "color"));
    const std::vector<std::string_view> font =
        splitTranscriptText(transcriptField(tokens, "font"), '/');
    const std::optional<double> size =
        font.size() == 3 ? Strings::javaParseDouble(font[2]) : std::nullopt;
    const std::string_view align = transcriptField(tokens, "align");
    if (!origin || !parseTranscriptRotation(tokens, call) || !color || !size ||
        (!align.empty() && !parseTranscriptAlignment(align, call)))
    {
        return std::nullopt;
    }
    const std::optional<int> awtWidth  = Strings::parseInt(transcriptField(tokens, "awtWidth"));
    const std::optional<int> awtHeight = Strings::parseInt(transcriptField(tokens, "awtHeight"));
    call.awtWidth                      = awtWidth.value_or(0);
    call.awtHeight                     = awtHeight.value_or(0);
    call.origin                        = *origin;
    call.color                         = *color;
    call.pointSize                     = *size;
    return call;
}

/// The winding rule of "wind=EVEN_ODD" or "wind=NON_ZERO" into @p call (false for another text).
[[nodiscard]] bool parseTranscriptWindingRule(std::string_view text, TranscriptCall& call)
{
    if (text == "EVEN_ODD" || text == "NON_ZERO")
    {
        call.windingRule = text == "EVEN_ODD" ? WindingRule::EVEN_ODD : WindingRule::NON_ZERO;
        return true;
    }
    return false;
}

/// A call that draws or fills a shape: "<kind> w=.. cap=.. join=.. [miter=..] [dash=..] color=..
/// [wind=..] : <path>".
[[nodiscard]] std::optional<TranscriptCall> parseTranscriptShape(std::string_view kind,
                                                                 std::string_view rest)
{
    const std::size_t colon = rest.find(" :");
    if (colon == std::string_view::npos)
    {
        return std::nullopt;
    }
    TranscriptCall call;
    call.kind = (kind == "fill" || kind == "fillPolygon" || kind == "fillRect")
                    ? PrintItem::Kind::FILL
                    : PrintItem::Kind::STROKE;
    const std::vector<std::string_view> tokens = splitTranscriptText(rest.substr(0, colon), ' ');
    const std::optional<double> width = Strings::javaParseDouble(transcriptField(tokens, "w"));
    const std::optional<int>    cap   = Strings::parseInt(transcriptField(tokens, "cap"));
    const std::optional<int>    join  = Strings::parseInt(transcriptField(tokens, "join"));
    const std::optional<Color>  color = transcriptColor(transcriptField(tokens, "color"));
    const std::optional<std::vector<PathSegment>> segments =
        transcriptSegments(rest.substr(colon + 2));
    const std::string_view dash  = transcriptField(tokens, "dash");
    const std::string_view miter = transcriptField(tokens, "miter");
    const std::string_view wind  = transcriptField(tokens, "wind");
    if (!miter.empty())
    {
        call.miterLimit = Strings::javaParseDouble(miter);
    }
    if (!width || !cap || !join || !color || !segments ||
        (!dash.empty() && !parseTranscriptDash(dash, call)) ||
        (!miter.empty() && !call.miterLimit) ||
        (!wind.empty() && !parseTranscriptWindingRule(wind, call)))
    {
        return std::nullopt;
    }
    call.width    = *width;
    call.cap      = *cap;
    call.join     = *join;
    call.color    = *color;
    call.segments = *segments;
    return call;
}

/// One line of the transcript (leading spaces allowed), or nullopt when it is not one.
[[nodiscard]] std::optional<TranscriptCall> parseTranscriptCall(std::string_view line)
{
    while (line.starts_with(' '))
    {
        line.remove_prefix(1);
    }
    const std::size_t space = line.find(' ');
    if (space == std::string_view::npos)
    {
        return std::nullopt;
    }
    const std::string_view kind = line.substr(0, space);
    const std::string_view rest = line.substr(space + 1);
    if (kind == "text")
    {
        return parseTranscriptText(rest);
    }
    if (kind == "draw" || kind == "line" || kind == "drawPolygon" || kind == "fill" ||
        kind == "fillPolygon" || kind == "fillRect")
    {
        return parseTranscriptShape(kind, rest);
    }
    return std::nullopt;
}

/// Whether @p actual is within @p tolerance of @p expected in both coordinates (false for a NaN).
[[nodiscard]] bool transcriptPointNear(Point2D actual, Point2D expected, double tolerance)
{
    return std::abs(actual.x - expected.x) <= tolerance &&
           std::abs(actual.y - expected.y) <= tolerance;
}

/// The first difference between @p actual and @p expected, empty when there is none.
[[nodiscard]] std::string segmentDifference(const std::vector<PathSegment>& actual,
                                            const std::vector<PathSegment>& expected,
                                            double                          tolerance)
{
    if (actual.size() != expected.size())
    {
        return std::format("{} segments where the transcript has {}", actual.size(),
                           expected.size());
    }
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        if (actual[i].type != expected[i].type)
        {
            return std::format("segment {} has another type", i);
        }
        for (int p = 0; p < actual[i].pointCount(); ++p)
        {
            const Point2D a = actual[i].points.at(static_cast<std::size_t>(p));
            const Point2D e = expected[i].points.at(static_cast<std::size_t>(p));
            if (!transcriptPointNear(a, e, tolerance))
            {
                return std::format("segment {} point {} is ({}, {}), the transcript's ({}, {})", i,
                                   p, a.x, a.y, e.x, e.y);
            }
        }
    }
    return {};
}

/// The first difference of a STROKE's pen, empty when there is none.
[[nodiscard]] std::string_view strokeDifference(const PrintStroke&    stroke,
                                                const TranscriptCall& call, double tolerance)
{
    if (!(std::abs(static_cast<double>(stroke.getLineWidth()) - call.width) <= tolerance) ||
        static_cast<int>(stroke.getEndCap()) != call.cap ||
        static_cast<int>(stroke.getLineJoin()) != call.join)
    {
        return "another width, cap or join";
    }
    if (call.miterLimit &&
        !(std::abs(static_cast<double>(stroke.getMiterLimit()) - *call.miterLimit) <= tolerance))
    {
        return "another miter limit";
    }
    std::vector<double> dash;
    for (const float length : stroke.getDashArray())
    {
        dash.push_back(static_cast<double>(length));
    }
    if (dash != call.dash ||
        (!dash.empty() && static_cast<double>(stroke.getDashPhase()) != call.phase))
    {
        return "another dash";
    }
    return {};
}

/// Where @p item's origin is when it draws the text of @p call: the transcript's own position for
/// a text on its origin or a line with its alignments (the golden notation writes the anchor),
/// else the anchor Java measured the text from with its AWT metrics (Java draws a RIGHT text its
/// width left of the anchor, and a HALF_LINE_BELOW one with its baseline half its line height, an
/// int division, below it).
[[nodiscard]] Point2D transcriptAnchor(const PrintItem& item, const TranscriptCall& call) noexcept
{
    Point2D anchor = call.origin;
    if (call.horizontalAlignment.has_value())
    {
        return anchor;
    }
    if (item.horizontalAlignment() == PrintItem::HorizontalAlignment::RIGHT)
    {
        anchor.x += call.awtWidth;
    }
    if (item.verticalAlignment() == PrintItem::VerticalAlignment::HALF_LINE_BELOW)
    {
        const int halfLine = call.awtHeight / 2;
        anchor.y -= halfLine;
    }
    return anchor;
}

/// The first difference of a TEXT, empty when there is none.
[[nodiscard]] std::string textDifference(const PrintItem& item, const TranscriptCall& call,
                                         double tolerance)
{
    if (item.textString() != call.text)
    {
        return std::format("the text \"{}\"", item.textString());
    }
    if (!transcriptPointNear(item.origin(), transcriptAnchor(item, call), tolerance))
    {
        return std::format("the origin ({}, {})", item.origin().x, item.origin().y);
    }
    if (static_cast<double>(item.pointSize()) != call.pointSize)
    {
        return std::format("the size {}", item.pointSize());
    }
    const bool rotationNear =
        call.rotationRadians
            ? std::abs(item.rotation() - *call.rotationRadians) <= tolerance
            : std::abs(MathUtil::rad2deg(item.rotation()) - call.rotationDegrees) <= tolerance;
    if (!rotationNear)
    {
        return std::format("the rotation {} rad", item.rotation());
    }
    if ((call.horizontalAlignment && item.horizontalAlignment() != *call.horizontalAlignment) ||
        (call.verticalAlignment && item.verticalAlignment() != *call.verticalAlignment))
    {
        return "another alignment";
    }
    return {};
}

/// The first difference between @p item and @p call, empty when there is none.
[[nodiscard]] std::string itemDifference(const PrintItem& item, const TranscriptCall& call,
                                         double tolerance)
{
    if (item.kind() != call.kind)
    {
        return "another kind";
    }
    if (item.color() != call.color)
    {
        return std::format("the colour {}", item.color().toString());
    }
    if (item.kind() == PrintItem::Kind::TEXT)
    {
        return textDifference(item, call, tolerance);
    }
    if (item.kind() == PrintItem::Kind::STROKE)
    {
        const std::string_view difference = strokeDifference(item.stroke(), call, tolerance);
        if (!difference.empty())
        {
            return std::string(difference);
        }
    }
    else if (call.windingRule && item.path().windingRule() != *call.windingRule)
    {
        // A FILL's winding rule decides what it covers; a STROKE's does not matter.
        return "another winding rule";
    }
    return segmentDifference(item.path().segments(), call.segments, tolerance);
}

/// The first difference between @p actual and @p expected beyond the coordinates' rounding,
/// empty when there is none.
[[nodiscard]] std::string nearItemDifference(const PrintItem& actual, const PrintItem& expected,
                                             double tolerance)
{
    if (actual.kind() != expected.kind() || actual.color() != expected.color() ||
        actual.stroke() != expected.stroke() || actual.textString() != expected.textString() ||
        actual.pointSize() != expected.pointSize() || actual.rotation() != expected.rotation() ||
        actual.horizontalAlignment() != expected.horizontalAlignment() ||
        actual.verticalAlignment() != expected.verticalAlignment() ||
        actual.path().windingRule() != expected.path().windingRule())
    {
        return "another kind, pen, colour, winding rule or text";
    }
    if (!transcriptPointNear(actual.origin(), expected.origin(), tolerance))
    {
        return "another origin";
    }
    return segmentDifference(actual.path().segments(), expected.path().segments(), tolerance);
}

}  // namespace

::testing::AssertionResult itemsNear(std::span<const PrintItem> actual,
                                     std::span<const PrintItem> expected, double tolerance)
{
    if (actual.size() != expected.size())
    {
        return ::testing::AssertionFailure()
               << actual.size() << " items where " << expected.size() << " are expected";
    }
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        const std::string difference = nearItemDifference(actual[i], expected[i], tolerance);
        if (!difference.empty())
        {
            std::ostringstream os;
            os << "item " << i << ": " << difference << "\n  actual:   " << actual[i]
               << "\n  expected: " << expected[i];
            return ::testing::AssertionFailure() << os.str();
        }
    }
    return ::testing::AssertionSuccess();
}

::testing::AssertionResult itemMatchesTranscript(const PrintItem& item, std::string_view line,
                                                 double tolerance)
{
    const std::optional<TranscriptCall> call = parseTranscriptCall(line);
    if (!call)
    {
        return ::testing::AssertionFailure() << "not a line of the transcript: " << line;
    }
    const std::string difference = itemDifference(item, *call, tolerance);
    if (difference.empty())
    {
        return ::testing::AssertionSuccess();
    }
    std::ostringstream os;
    os << item;
    return ::testing::AssertionFailure()
           << difference << "\n  item:       " << os.str() << "\n  transcript: " << line;
}

::testing::AssertionResult itemsMatchTranscript(std::span<const PrintItem>        items,
                                                std::span<const std::string_view> lines,
                                                double                            tolerance)
{
    if (items.size() != lines.size())
    {
        return ::testing::AssertionFailure()
               << items.size() << " items where the transcript has " << lines.size();
    }
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        const ::testing::AssertionResult result =
            itemMatchesTranscript(items[i], lines[i], tolerance);
        if (!result)
        {
            return ::testing::AssertionFailure() << "item " << i << ": " << result.message();
        }
    }
    return ::testing::AssertionSuccess();
}

}  // namespace QtRocket::Test
