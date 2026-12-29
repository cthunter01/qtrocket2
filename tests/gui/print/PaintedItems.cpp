#include "print/PaintedItems.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <functional>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QBrush>
#include <QChar>
#include <QColor>
#include <QFont>
#include <QList>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QTransform>
#include <Qt>
#include <QtTypes>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/PathSegment.h"
#include "QtRocket/figure/WindingRule.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "figure/RecordingPaintDevice.h"

namespace QtRocket::Gui::Test
{

namespace
{

[[nodiscard]] QPointF pointOf(const Point2D& point)
{
    return {point.x, point.y};
}

/// Whether @p a and @p b are within @p tolerance of each other in both coordinates (false for a
/// NaN).
[[nodiscard]] bool isNear(QPointF a, QPointF b, double tolerance)
{
    return std::abs(a.x() - b.x()) <= tolerance && std::abs(a.y() - b.y()) <= tolerance;
}

[[nodiscard]] bool isNear(double a, double b)
{
    return std::abs(a - b) <= kPaintedTolerance;
}

[[nodiscard]] std::string textOf(QPointF point)
{
    return std::format("({}, {})", point.x(), point.y());
}

[[nodiscard]] std::string textOf(const QColor& color)
{
    return std::format("{},{},{},{}", color.red(), color.green(), color.blue(), color.alpha());
}

/// How many units of the device a unit under @p transform is long.
[[nodiscard]] double scaleOf(const QTransform& transform)
{
    return std::sqrt(std::abs(transform.determinant()));
}

/// The steps of a path in the form QPainterPath keeps one in: moves, lines and cubic curves, none
/// of which goes nowhere (every point within a tolerance of the current one).
class PathSteps
{
public:
    /// A step: its letter (M, L or C) and its points.
    struct Step
    {
        char                   letter{'M'};
        std::array<QPointF, 3> points{};
        std::size_t            pointCount{1};
    };

    explicit PathSteps(double tolerance) : m_tolerance(tolerance) { }

    void moveTo(QPointF point)
    {
        m_start    = point;
        m_current  = point;
        m_isMoving = true;
    }

    void lineTo(QPointF point)
    {
        if (!isNear(point, m_current, m_tolerance))
        {
            add({.letter = 'L', .points = {point}, .pointCount = 1}, point);
        }
    }

    void cubicTo(QPointF control1, QPointF control2, QPointF end)
    {
        if (!isNear(control1, m_current, m_tolerance) ||
            !isNear(control2, m_current, m_tolerance) || !isNear(end, m_current, m_tolerance))
        {
            add({.letter = 'C', .points = {control1, control2, end}, .pointCount = 3}, end);
        }
    }

    /// A quadratic curve as the cubic one of the same shape.
    void quadTo(QPointF control, QPointF end)
    {
        cubicTo((m_current + (2.0 * control)) / 3.0, (end + (2.0 * control)) / 3.0, end);
    }

    /// A line back to the subpath's start, where the next segment begins a new one.
    void close()
    {
        lineTo(m_start);
        moveTo(m_start);
    }

    [[nodiscard]] const std::vector<Step>& steps() const noexcept { return m_steps; }

private:
    /// Adds @p step, which ends at @p end, after the move that is still to be made.
    void add(const Step& step, QPointF end)
    {
        if (m_isMoving)
        {
            m_steps.push_back({.letter = 'M', .points = {m_current}, .pointCount = 1});
            m_isMoving = false;
        }
        m_steps.push_back(step);
        m_current = end;
    }

    double            m_tolerance;
    QPointF           m_start;
    QPointF           m_current;
    bool              m_isMoving{false};
    std::vector<Step> m_steps;
};

[[nodiscard]] std::vector<PathSteps::Step> stepsOf(const QPainterPath& path, double tolerance)
{
    PathSteps steps(tolerance);
    int       index = 0;
    while (index < path.elementCount())
    {
        const QPainterPath::Element element = path.elementAt(index);
        switch (element.type)
        {
            case QPainterPath::MoveToElement:
                steps.moveTo(element);
                break;
            case QPainterPath::LineToElement:
                steps.lineTo(element);
                break;
            case QPainterPath::CurveToElement:
                // Its other two points are the next elements.
                steps.cubicTo(element, path.elementAt(index + 1), path.elementAt(index + 2));
                index += 2;
                break;
            case QPainterPath::CurveToDataElement:
                break;
        }
        ++index;
    }
    return steps.steps();
}

[[nodiscard]] std::vector<PathSteps::Step> stepsOf(const FigurePath& path, double tolerance)
{
    PathSteps steps(tolerance);
    for (const PathSegment& segment : path.segments())
    {
        const std::array<Point2D, 3>& points = segment.points;
        switch (segment.type)
        {
            case PathSegment::Type::MOVE_TO:
                steps.moveTo(pointOf(points[0]));
                break;
            case PathSegment::Type::LINE_TO:
                steps.lineTo(pointOf(points[0]));
                break;
            case PathSegment::Type::QUAD_TO:
                steps.quadTo(pointOf(points[0]), pointOf(points[1]));
                break;
            case PathSegment::Type::CUBIC_TO:
                steps.cubicTo(pointOf(points[0]), pointOf(points[1]), pointOf(points[2]));
                break;
            case PathSegment::Type::CLOSE:
                steps.close();
                break;
        }
    }
    return steps.steps();
}

/// The difference of step @p index, @p painted, from the item's @p expected, empty for none.
[[nodiscard]] std::string stepDifference(std::size_t index, const PathSteps::Step& painted,
                                         const PathSteps::Step& expected, double tolerance)
{
    if (painted.letter != expected.letter)
    {
        return std::format("step {} is a {}, the item's a {}", index, painted.letter,
                           expected.letter);
    }
    for (std::size_t point = 0; point < painted.pointCount; ++point)
    {
        const QPointF actual = painted.points.at(point);
        const QPointF wanted = expected.points.at(point);
        if (!isNear(actual, wanted, tolerance))
        {
            return std::format("step {} ({}) has point {} at {}, the item's is at {}", index,
                               painted.letter, point, textOf(actual), textOf(wanted));
        }
    }
    return {};
}

[[nodiscard]] Qt::PenCapStyle expectedCap(PrintStroke::Cap cap)
{
    switch (cap)
    {
        case PrintStroke::Cap::BUTT:
            return Qt::FlatCap;
        case PrintStroke::Cap::ROUND:
            return Qt::RoundCap;
        case PrintStroke::Cap::SQUARE:
            break;
    }
    return Qt::SquareCap;
}

[[nodiscard]] Qt::PenJoinStyle expectedJoin(PrintStroke::Join join)
{
    switch (join)
    {
        case PrintStroke::Join::MITER:
            return Qt::SvgMiterJoin;
        case PrintStroke::Join::ROUND:
            return Qt::RoundJoin;
        case PrintStroke::Join::BEVEL:
            break;
    }
    return Qt::BevelJoin;
}

/// Whether the dashes of @p pen, in points when a unit of the pen is @p scale points, are those of
/// @p stroke: its array, or its array twice where its length is odd.
[[nodiscard]] bool hasTheDashesOf(const QPen& pen, const PrintStroke& stroke, double scale)
{
    if (!stroke.isDashed())
    {
        return pen.style() == Qt::SolidLine;
    }
    // Qt's unit is the width of the pen, and 1 for a pen of the width 0.
    const double              unit    = (pen.widthF() > 0 ? pen.widthF() : 1.0) * scale;
    const std::vector<float>& lengths = stroke.getDashArray();
    const QList<qreal>        pattern = pen.dashPattern();
    const std::size_t         count   = lengths.size() * (lengths.size() % 2 == 0 ? 1 : 2);
    bool        same = pen.style() == Qt::CustomDashLine && std::cmp_equal(pattern.size(), count) &&
                       isNear(pen.dashOffset() * unit, static_cast<double>(stroke.getDashPhase()));
    std::size_t index = 0;
    for (const qreal length : pattern)
    {
        same =
            same && isNear(length * unit, static_cast<double>(lengths.at(index % lengths.size())));
        ++index;
    }
    return same;
}

/// How the pen of @p record differs from @p stroke in @p color, empty when it does not.
[[nodiscard]] std::string penDifference(const RecordedPaint& record, const PrintStroke& stroke,
                                        const QColor& color)
{
    const QPen&  pen   = record.pen;
    const double scale = scaleOf(record.transform);
    if (record.brush.style() != Qt::NoBrush || pen.style() == Qt::NoPen)
    {
        return "no outline alone";
    }
    if (pen.color() != color)
    {
        return std::format("a line in {}, the item's is in {}", textOf(pen.color()), textOf(color));
    }
    if (!isNear(pen.widthF() * scale, static_cast<double>(stroke.getLineWidth())))
    {
        return std::format("a line {} wide, the item's is {}", pen.widthF() * scale,
                           stroke.getLineWidth());
    }
    if (pen.capStyle() != expectedCap(stroke.getEndCap()) ||
        pen.joinStyle() != expectedJoin(stroke.getLineJoin()) ||
        !isNear(pen.miterLimit(), static_cast<double>(stroke.getMiterLimit())))
    {
        return "a line with another cap, join or miter limit";
    }
    if (!hasTheDashesOf(pen, stroke, scale))
    {
        return "a line with other dashes";
    }
    return {};
}

/// How the brush of @p record differs from a fill of @p path in @p color, empty when it does not.
[[nodiscard]] std::string fillDifference(const RecordedPaint& record, const FigurePath& path,
                                         const QColor& color)
{
    if (record.pen.style() != Qt::NoPen || record.brush.style() != Qt::SolidPattern)
    {
        return "no fill alone";
    }
    if (record.brush.color() != color)
    {
        return std::format("a fill in {}, the item's is in {}", textOf(record.brush.color()),
                           textOf(color));
    }
    const Qt::FillRule rule =
        path.windingRule() == WindingRule::EVEN_ODD ? Qt::OddEvenFill : Qt::WindingFill;
    if (record.path.fillRule() != rule)
    {
        return "a fill by the other winding rule";
    }
    return {};
}

/// paintedMatches() for a STROKE or FILL.
[[nodiscard]] PaintedMatch shapeMatches(std::span<const RecordedPaint> records,
                                        const PrintItem&               item)
{
    if (stepsOf(item.path(), kPaintedTolerance).empty())
    {
        return {};
    }
    if (records.empty() || records.front().kind != RecordedPaint::Kind::PATH)
    {
        return {.difference = "no path", .taken = 0};
    }
    const RecordedPaint& record     = records.front();
    const QColor         color      = ColorConversion::toQColor(item.color());
    std::string          difference = item.kind() == PrintItem::Kind::STROKE
                                          ? penDifference(record, item.stroke(), color)
                                          : fillDifference(record, item.path(), color);
    if (difference.empty() && !record.antialiased)
    {
        difference = "a path that is not antialiased";
    }
    if (difference.empty())
    {
        difference = paintedPathDifference(record, item.path());
    }
    return {.difference = difference, .taken = 1};
}

/// Where the baseline of the TEXT @p item starts, in points, by the metrics of @p fonts.
[[nodiscard]] QPointF expectedStart(const PrintItem& item, const PdfFonts& fonts)
{
    const PdfFonts::Face face =
        item.font() == PrintItem::Font::REPORT_SERIF ? PdfFonts::Face::SERIF : PdfFonts::Face::SANS;
    const auto size = static_cast<double>(item.pointSize());
    // Java's: x - stringWidth() and y + getHeight() / 2, all ints.
    double right = 0.0;
    double down  = 0.0;
    if (item.horizontalAlignment() == PrintItem::HorizontalAlignment::RIGHT)
    {
        right = -std::round(
            static_cast<double>(fonts.textWidth(face, item.textString(), item.pointSize())));
    }
    if (item.verticalAlignment() == PrintItem::VerticalAlignment::HALF_LINE_BELOW)
    {
        down = std::floor(
            (std::ceil(fonts.ascent(face) * size) + std::ceil(fonts.descent(face) * size)) / 2.0);
    }
    const double cosine = std::cos(item.rotation());
    const double sine   = std::sin(item.rotation());
    return {item.origin().x + (cosine * right) - (sine * down),
            item.origin().y + (sine * right) + (cosine * down)};
}

/// The string of the TEXT @p item as it is drawn: without its control characters, a soft hyphen as
/// a hyphen.
[[nodiscard]] QString expectedString(const PrintItem& item)
{
    QString string;
    for (const QChar character : QtStrings::fromUtf8(item.textString()))
    {
        if (character.unicode() >= 0x20)
        {
            string.append(character == QChar(QChar::SoftHyphen) ? QChar(u'-') : character);
        }
    }
    return string;
}

/// How the place and the look of @p text differ from the TEXT @p item's, empty when they do not.
[[nodiscard]] std::string placeDifference(const PaintedText& text, const PrintItem& item,
                                          const PdfFonts& fonts)
{
    const QPointF start = expectedStart(item, fonts);
    if (!isNear(text.start, start, kPaintedTolerance))
    {
        return std::format("it starts at {}, the item at {}", textOf(text.start), textOf(start));
    }
    if (!isNear(text.size, static_cast<double>(item.pointSize())))
    {
        return std::format("it has {} points, the item {}", text.size, item.pointSize());
    }
    if (!isNear(std::remainder(text.rotation - item.rotation(), 2 * std::numbers::pi), 0.0))
    {
        return std::format("it is turned by {}, the item by {}", text.rotation, item.rotation());
    }
    return {};
}

/// How the font and the boldness of @p text differ from the TEXT @p item's, empty when they do
/// not.
[[nodiscard]] std::string styleDifference(const PaintedText& text, const PrintItem& item)
{
    const PdfFonts::Face face =
        item.font() == PrintItem::Font::REPORT_SERIF ? PdfFonts::Face::SERIF : PdfFonts::Face::SANS;
    if (text.face != face)
    {
        return "it is in another font";
    }
    if (text.bold != item.bold())
    {
        return text.bold ? "it is bold" : "it is not bold";
    }
    if (text.bold &&
        !isNear(text.boldStrokeWidth,
                static_cast<double>(PrintItem::reportBoldStrokeWidth(item.pointSize()))))
    {
        return std::format("its bold is a line {} wide", text.boldStrokeWidth);
    }
    return {};
}

/// paintedMatches() for a TEXT.
[[nodiscard]] PaintedMatch textMatches(std::span<const RecordedPaint> records,
                                       const PrintItem&               item)
{
    const QString string = expectedString(item);
    if (string.isEmpty())
    {
        return {};
    }
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        return {.difference = fonts.error().toString(), .taken = 0};
    }
    const std::optional<PaintedText> text = paintedTextOf(records);
    if (!text.has_value())
    {
        return {.difference = "no text", .taken = 0};
    }
    std::string  difference;
    const QColor color = ColorConversion::toQColor(item.color());
    if (text->string != string)
    {
        difference = "it is \"" + text->string.toStdString() + "\"";
    }
    else if (records.front().pen.color() != color)
    {
        difference = std::format("it is in {}, the item's in {}",
                                 textOf(records.front().pen.color()), textOf(color));
    }
    else
    {
        difference = placeDifference(*text, item, *fonts);
        if (difference.empty())
        {
            difference = styleDifference(*text, item);
        }
    }
    if (!difference.empty())
    {
        difference = "the text \"" + string.toStdString() + "\": " + difference;
    }
    return {.difference = difference, .taken = text->bold ? std::size_t{2} : std::size_t{1}};
}

/// How many of the first records of @p records are the runs of one text: TEXT records of one
/// transform, each right of the one before it (0 when the first is no TEXT).
[[nodiscard]] std::size_t runsOfTheFirstText(std::span<const RecordedPaint> records)
{
    std::size_t count = 0;
    while (count < records.size() && records[count].kind == RecordedPaint::Kind::TEXT &&
           (count == 0 || (records[count].transform == records[count - 1].transform &&
                           records[count].position.x() > records[count - 1].position.x())))
    {
        ++count;
    }
    return count;
}

/// The face @p font is the em font of, or nothing.
[[nodiscard]] std::optional<PdfFonts::Face> faceOf(const QFont& font)
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (fonts.has_value())
    {
        for (const PdfFonts::Face face : {PdfFonts::Face::SANS, PdfFonts::Face::SERIF})
        {
            if (font == fonts->font(face))
            {
                return face;
            }
        }
    }
    return std::nullopt;
}

}  // namespace

std::vector<RecordedPaint> paintedOn(QSizeF points, const std::function<void(QPainter&)>& paint)
{
    RecordingPaintDevice device(QSize(static_cast<int>(std::ceil(points.width())),
                                      static_cast<int>(std::ceil(points.height()))));
    QPainter             painter(&device);
    paint(painter);
    painter.end();

    std::vector<RecordedPaint>     joined;
    std::span<const RecordedPaint> rest = device.records();
    while (!rest.empty())
    {
        const std::size_t runs = runsOfTheFirstText(rest);
        if (runs == 0)
        {
            joined.push_back(rest.front());
            rest = rest.subspan(1);
            continue;
        }
        for (const RecordedPaint& text : joinTextRuns(rest.first(runs)))
        {
            joined.push_back(text);
        }
        rest = rest.subspan(runs);
    }
    return joined;
}

std::string paintedPathDifference(const RecordedPaint& record, const FigurePath& path,
                                  double tolerance)
{
    const std::vector<PathSteps::Step> painted  = stepsOf(record.devicePath(), tolerance);
    const std::vector<PathSteps::Step> expected = stepsOf(path, tolerance);
    for (std::size_t index = 0; index < painted.size() && index < expected.size(); ++index)
    {
        std::string difference = stepDifference(index, painted[index], expected[index], tolerance);
        if (!difference.empty())
        {
            return difference;
        }
    }
    if (painted.size() != expected.size())
    {
        return std::format("{} steps, the item has {}", painted.size(), expected.size());
    }
    return {};
}

std::optional<PaintedText> paintedTextOf(std::span<const RecordedPaint> records)
{
    if (records.empty() || records.front().kind != RecordedPaint::Kind::TEXT)
    {
        return std::nullopt;
    }
    const RecordedPaint& record = records.front();
    const QTransform&    turn   = record.transform;
    const double         scale  = scaleOf(turn);
    PaintedText          text;
    text.string   = record.text;
    text.start    = turn.map(record.position);
    text.size     = scale * PdfFonts::kEmPixels;
    text.rotation = std::atan2(turn.m12(), turn.m11());
    text.face     = faceOf(record.font);
    if (records.size() > 1)
    {
        const RecordedPaint& next = records[1];
        text.bold            = next.kind == RecordedPaint::Kind::PATH && next.transform == turn &&
                               next.brush.style() == Qt::NoBrush && next.pen.style() != Qt::NoPen;
        text.boldStrokeWidth = text.bold ? next.pen.widthF() * scale : 0.0;
    }
    return text;
}

PaintedMatch paintedMatches(std::span<const RecordedPaint> records, const PrintItem& item)
{
    switch (item.kind())
    {
        case PrintItem::Kind::STROKE:
        case PrintItem::Kind::FILL:
            return shapeMatches(records, item);
        case PrintItem::Kind::TEXT:
            return textMatches(records, item);
        case PrintItem::Kind::FIGURE:
        case PrintItem::Kind::CHART:
        case PrintItem::Kind::ICON:
            break;
    }
    return {.difference = "the item is a picture's box", .taken = 0};
}

std::string paintedItemsDifference(std::span<const RecordedPaint> records,
                                   std::span<const PrintItem>     items)
{
    std::size_t index = 0;
    for (const PrintItem& item : items)
    {
        const PaintedMatch match = paintedMatches(records, item);
        if (!match.difference.empty())
        {
            return std::format("item {}: {}", index, match.difference);
        }
        records = records.subspan(match.taken);
        ++index;
    }
    return records.empty() ? std::string{}
                           : std::format("{} records after the last item", records.size());
}

}  // namespace QtRocket::Gui::Test
