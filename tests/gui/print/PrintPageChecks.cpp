#include "print/PrintPageChecks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <iterator>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QImage>
#include <QLatin1Char>
#include <QList>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QTransform>
#include <Qt>
#include <QtContainerFwd>
#include <QtTypes>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintItemPainter.h"
#include "QtRocket/gui/print/PrintPagePainter.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/ComponentIcons.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/MonteCarloReportColors.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "TestPaths.h"
#include "figure/RecordingPaintDevice.h"
#include "print/ChartPaintChecks.h"
#include "print/MonteCarloReportGoldens.h"
#include "print/PaintedItems.h"
#include "print/PrintReportGoldens.h"
#include "print/PrintTemplateDesigns.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::kPrintReportPositionTolerance;
using QtRocket::Test::MonteCarloReportChartRecord;
using QtRocket::Test::PrintReportBox;
using QtRocket::Test::PrintReportFigure;
using QtRocket::Test::PrintReportPage;

[[nodiscard]] QRectF rectOf(const Rectangle2D& rectangle)
{
    return {rectangle.x, rectangle.y, rectangle.width, rectangle.height};
}

/// Whether the sides of @p a and @p b are within @p tolerance of each other.
[[nodiscard]] bool sameRect(const QRectF& a, const QRectF& b, double tolerance)
{
    return std::abs(a.left() - b.left()) <= tolerance && std::abs(a.top() - b.top()) <= tolerance &&
           std::abs(a.right() - b.right()) <= tolerance &&
           std::abs(a.bottom() - b.bottom()) <= tolerance;
}

[[nodiscard]] std::string textOf(const QRectF& rect)
{
    return std::format("({}, {}, {} x {})", rect.x(), rect.y(), rect.width(), rect.height());
}

[[nodiscard]] std::string textOf(const QColor& color)
{
    return std::format("{},{},{},{}", color.red(), color.green(), color.blue(), color.alpha());
}

/// How the clip of @p record differs from @p clip, a rectangle of the page or none; empty when it
/// does not.
[[nodiscard]] std::string clipDifference(const RecordedPaint&               record,
                                         const std::optional<IntRectangle>& clip)
{
    if (record.clip.has_value() != clip.has_value())
    {
        return clip.has_value() ? "it is not clipped" : "it is clipped";
    }
    if (!clip.has_value())
    {
        return {};
    }
    const QRectF actual = record.clip->boundingRect();
    const QRectF wanted(clip->x, clip->y, clip->width, clip->height);
    // The crop as a path has nothing inside its bounds but itself.
    if (!sameRect(actual, wanted, kPaintedTolerance) || record.clip->elementCount() > 5)
    {
        return std::format("it is clipped to {}, the crop is {}", textOf(actual), textOf(wanted));
    }
    return {};
}

// ------------------------------------------------------------------------------------------------
// The design report's figure

/// A drawing call of the golden's figure (PrintReportFigure::drawing), its lengths in points.
struct FigureCall
{
    /// What it draws.
    enum class Part
    {
        /// A component's outline.
        COMPONENT,
        /// A motor's area or its outline, which are translucent.
        MOTOR,
        /// A caret's area.
        CARET,
    };

    Part   part{Part::COMPONENT};
    bool   isFill{false};
    double width{0.0};
    QColor color;
    /// The dashes and gaps; none for a solid line (Java's array without a gap).
    QList<double> dashes;
    FigurePath    path{FigurePath::Precision::DOUBLE};
};

/// The field @p name ("w=") of the call's @p fields, or an empty text.
[[nodiscard]] QString fieldOf(const QStringList& fields, const QString& name)
{
    for (const QString& field : fields)
    {
        if (field.startsWith(name))
        {
            return field.mid(name.size());
        }
    }
    return {};
}

/// The numbers of @p text, divided by commas.
[[nodiscard]] QList<double> numbersOf(const QString& text)
{
    QList<double> numbers;
    for (const QString& number : text.split(QLatin1Char(','), Qt::SkipEmptyParts))
    {
        numbers.append(number.toDouble());
    }
    return numbers;
}

/// The dashes of the field @p text, "[a,b]@phase" in metres, @p scale points each; none for a line
/// whose gaps have no length.
[[nodiscard]] QList<double> dashesOf(const QString& text, double scale)
{
    const qsizetype end    = text.indexOf(QLatin1Char(']'));
    QList<double>   dashes = numbersOf(text.mid(1, end - 1));
    double          gaps   = 0.0;
    for (qsizetype index = 1; index < dashes.size(); index += 2)
    {
        gaps += dashes.at(index);
    }
    if (gaps == 0.0)
    {
        return {};
    }
    for (double& dash : dashes)
    {
        dash *= scale;
    }
    return dashes;
}

/// The path of @p text: "M x,y L x,y C x,y x,y x,y Q x,y x,y Z", in points.
[[nodiscard]] FigurePath pathOf(const QString& text)
{
    FigurePath        path(FigurePath::Precision::DOUBLE);
    const QStringList tokens = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    qsizetype         next   = 0;
    const auto        point  = [&] {
        const QList<double> numbers = numbersOf(tokens.value(next++));
        return QPointF(numbers.value(0), numbers.value(1));
    };
    while (next < tokens.size())
    {
        const QString& letter = tokens.at(next++);
        if (letter == QLatin1Char('Z'))
        {
            path.closePath();
            continue;
        }
        const QPointF first = point();
        if (letter == QLatin1Char('M'))
        {
            path.moveTo(first.x(), first.y());
        }
        else if (letter == QLatin1Char('L'))
        {
            path.lineTo(first.x(), first.y());
        }
        else if (letter == QLatin1Char('Q'))
        {
            const QPointF end = point();
            path.quadTo(first.x(), first.y(), end.x(), end.y());
        }
        else
        {
            const QPointF second = point();
            const QPointF end    = point();
            path.curveTo(first.x(), first.y(), second.x(), second.y(), end.x(), end.y());
        }
    }
    return path;
}

/// The call @p line of the golden, whose widths and dashes are in metres of @p scale points.
[[nodiscard]] FigureCall callOf(std::string_view line, double scale)
{
    const QString       text      = QtStrings::fromUtf8(line);
    const qsizetype     colon     = text.indexOf(QStringLiteral(" :"));
    const QStringList   fields    = text.left(colon).split(QLatin1Char(' '));
    const QList<double> color     = numbersOf(fieldOf(fields, QStringLiteral("color=")));
    const QString       dashField = fieldOf(fields, QStringLiteral("dash="));
    FigureCall          call;
    call.isFill = fields.value(0).startsWith(QStringLiteral("fill"));
    call.width  = fieldOf(fields, QStringLiteral("w=")).toDouble() * scale;
    call.color  = QColor(static_cast<int>(color.value(0)), static_cast<int>(color.value(1)),
                         static_cast<int>(color.value(2)), static_cast<int>(color.value(3, 255)));
    call.dashes = dashesOf(dashField, scale);
    call.path   = pathOf(text.mid(colon + 2));
    // The motors are translucent and drawn without a dash array, the carets opaque.
    if (call.isFill)
    {
        call.part = call.color.alpha() == Color::kOpaque ? FigureCall::Part::CARET
                                                         : FigureCall::Part::MOTOR;
    }
    else
    {
        call.part = dashField.isEmpty() ? FigureCall::Part::MOTOR : FigureCall::Part::COMPONENT;
    }
    return call;
}

/// The calls of @p figure that leave a mark on white paper: not the white ground, which is the
/// first, not a line of alpha 0, not a shape without a length.
[[nodiscard]] std::vector<FigureCall> visibleCallsOf(const PrintReportFigure& figure)
{
    std::vector<FigureCall> calls;
    for (const std::string_view line : std::span<const std::string>(figure.drawing).subspan(1))
    {
        FigureCall call = callOf(line, figure.transform[0]);
        if (call.color.alpha() != 0 && !PrintItemPainter::pathOf(call.path).isEmpty())
        {
            calls.push_back(std::move(call));
        }
    }
    return calls;
}

/// How the outline @p record differs from the call @p call, empty when it does not.
[[nodiscard]] std::string outlineDifference(const RecordedPaint& record, const FigureCall& call)
{
    const QPen& pen = record.pen;
    if (pen.style() == Qt::NoPen || record.brush.style() != Qt::NoBrush)
    {
        return "no outline alone";
    }
    if (pen.color() != call.color)
    {
        return std::format("a line in {}, OpenRocket's is in {}", textOf(pen.color()),
                           textOf(call.color));
    }
    // A cosmetic pen's width is the device's, of which one is a point (paintedOn()).
    if (!pen.isCosmetic() || std::abs(pen.widthF() - call.width) > kPaintedFigureTolerance)
    {
        return std::format("a line {} wide, OpenRocket's is {}", pen.widthF(), call.width);
    }
    if (pen.capStyle() != Qt::FlatCap || pen.joinStyle() != Qt::BevelJoin)
    {
        return "a line with another cap or join";
    }
    const QList<qreal> pattern = pen.style() == Qt::SolidLine ? QList<qreal>{} : pen.dashPattern();
    bool               sameDashes = pattern.size() == call.dashes.size();
    for (qsizetype index = 0; sameDashes && index < pattern.size(); ++index)
    {
        sameDashes = std::abs((pattern.at(index) * pen.widthF()) - call.dashes.at(index)) <=
                     kPaintedFigureTolerance;
    }
    if (!sameDashes)
    {
        return "a line with other dashes";
    }
    return paintedPathDifference(record, call.path, kPaintedFigureTolerance);
}

/// How the area @p painted differs from the caret @p expected, empty when it does not: Java's is
/// the outline of an Area, QtRocket's the same set of points drawn as other shapes, so the bounds
/// are compared and what is inside at points around the caret's centre.
[[nodiscard]] std::string caretDifference(const QPainterPath& painted, const QPainterPath& expected)
{
    constexpr double kCaretTolerance = 1e-3;
    constexpr int    kAngles         = 24;
    const QRectF     bounds          = expected.boundingRect();
    if (!sameRect(painted.boundingRect(), bounds, kCaretTolerance))
    {
        return std::format("a caret in {}, OpenRocket's is in {}", textOf(painted.boundingRect()),
                           textOf(bounds));
    }
    for (const double share : {0.2, 0.5, 0.8, 0.95})
    {
        const double radius = share * bounds.width() / 2.0;
        for (int index = 0; index < kAngles; ++index)
        {
            const double  angle = (index + 0.5) * 2.0 * std::numbers::pi / kAngles;
            const QPointF point =
                bounds.center() + QPointF(radius * std::cos(angle), radius * std::sin(angle));
            if (painted.contains(point) != expected.contains(point))
            {
                return std::format("a caret of another shape at {} of its radius", share);
            }
        }
    }
    return {};
}

/// How the area @p record differs from the call @p call, empty when it does not.
[[nodiscard]] std::string areaDifference(const RecordedPaint& record, const FigureCall& call)
{
    if (record.pen.style() != Qt::NoPen || record.brush.style() != Qt::SolidPattern)
    {
        return "no area alone";
    }
    if (record.brush.color() != call.color)
    {
        return std::format("an area in {}, OpenRocket's is in {}", textOf(record.brush.color()),
                           textOf(call.color));
    }
    if (record.path.fillRule() != Qt::WindingFill)
    {
        return "an area by the other winding rule";
    }
    if (call.part == FigureCall::Part::CARET)
    {
        return caretDifference(record.devicePath(), PrintItemPainter::pathOf(call.path));
    }
    return paintedPathDifference(record, call.path, kPaintedFigureTolerance);
}

/// How @p record differs from the call @p call, empty when it does not.
[[nodiscard]] std::string callDifference(const RecordedPaint& record, const FigureCall& call)
{
    return call.isFill ? areaDifference(record, call) : outlineDifference(record, call);
}

/// How many of the first calls of @p calls may come next: all of the components' outlines that are
/// left, or all of the motors' calls (Java draws the outlines of one display order as a heap over
/// a hash map gives them, and the motors as a hash map does, in another order in every run), of
/// the carets the first alone.
[[nodiscard]] std::size_t nextCallsOf(std::span<const FigureCall> calls)
{
    if (calls.empty() || calls.front().part == FigureCall::Part::CARET)
    {
        return std::min<std::size_t>(calls.size(), 1);
    }
    std::size_t count = 1;
    while (count < calls.size() && calls[count].part == calls.front().part)
    {
        ++count;
    }
    return count;
}

/// The first difference of @p records, the painted figure, from the drawing calls of @p figure:
/// the components' outlines, then the motors, then the carets, each call once.
[[nodiscard]] std::string figureDifference(std::span<const RecordedPaint> records,
                                           const PrintReportFigure&       figure)
{
    std::vector<FigureCall> calls = visibleCallsOf(figure);
    if (records.size() != calls.size())
    {
        return std::format("the figure has {} calls, OpenRocket's {}", records.size(),
                           calls.size());
    }
    std::size_t index = 0;
    for (const RecordedPaint& record : records)
    {
        const auto end  = std::next(calls.begin(), static_cast<std::ptrdiff_t>(nextCallsOf(calls)));
        const auto same = std::find_if(calls.begin(), end, [&](const FigureCall& call) {
            return callDifference(record, call).empty();
        });
        if (same == end || !record.antialiased)
        {
            return std::format("the figure's call {} is not OpenRocket's: {}", index,
                               callDifference(record, calls.front()));
        }
        calls.erase(same);
        ++index;
    }
    return {};
}

/// Whether the figure whose outlines take @p extent is the one of the box @p bounds: it starts at
/// the box's left side and ends at the others within a fiftieth of its length. The box is the
/// extent OpenRocket scales the figure by, and what it does not count may stand out of it a little
/// (the marker of a booster or pod set, tube fins).
[[nodiscard]] bool isOfTheBox(const QRectF& extent, const QRectF& bounds)
{
    const double spare = 0.02 * bounds.width();
    return std::abs(extent.left() - bounds.left()) <= kPrintReportPositionTolerance &&
           std::abs(extent.right() - bounds.right()) <= spare &&
           extent.top() >= bounds.top() - spare && extent.bottom() <= bounds.bottom() + spare;
}

/// Whether @p record is of the figure: its outlines have cosmetic pens, its motors and carets are
/// areas; the report's own lines are neither.
[[nodiscard]] bool isOfTheFigure(const RecordedPaint& record)
{
    return record.kind == RecordedPaint::Kind::PATH &&
           (record.brush.style() != Qt::NoBrush || record.pen.isCosmetic());
}

// ------------------------------------------------------------------------------------------------
// A report's page

/// The large icon file of @p component (a Java class' simple name) in the light theme, null for a
/// name of none.
[[nodiscard]] QImage lightIconOf(std::string_view component)
{
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (className(kind) == component)
        {
            return QImage(ComponentIcons::resourcePath(
                ComponentIcons::iconName(kind, ThemeColors::Theme::LIGHT), true));
        }
    }
    return {};
}

/// The painted page, read back into the drawing calls of a page.
struct ReadBackPage
{
    std::vector<PrintItem> items;
    /// The first thing that is no report's.
    std::string difference;
};

/// Reads a report's page back from its records, in order.
class ReportReader
{
public:
    ReportReader(const PrintReportPage& expected, const PrintReportFigure* figure,
                 const PdfFonts& fonts)
      : m_expected(&expected), m_figure(figure), m_fonts(&fonts)
    {
    }
    ReportReader(const PrintReportPage&                         expected,
                 std::span<const MonteCarloReportCharts::Chart> charts,
                 std::span<const MonteCarloReportChartRecord> chartRecords, const PdfFonts& fonts)
      : m_expected(&expected), m_charts(charts), m_chartRecords(chartRecords), m_fonts(&fonts)
    {
    }

    /// Takes the first records of @p records, those of one drawing call; how many it took, 0 with
    /// the reason in page().difference when they are none of a report's.
    [[nodiscard]] std::size_t take(std::span<const RecordedPaint> records)
    {
        const RecordedPaint& record = records.front();
        if (record.clip.has_value())
        {
            // The charts alone are drawn under a clip.
            return takeChart(records);
        }
        if (record.kind == RecordedPaint::Kind::TEXT)
        {
            return takeText(records);
        }
        if (record.kind == RecordedPaint::Kind::IMAGE)
        {
            return takeIcon(record);
        }
        if (isOfTheFigure(record))
        {
            return takeFigure(records);
        }
        if (record.kind == RecordedPaint::Kind::PATH && record.pen.style() == Qt::SolidLine)
        {
            return takeLine(record);
        }
        return refuse("a call of no report");
    }

    [[nodiscard]] const ReadBackPage& page() const noexcept { return m_page; }

private:
    std::size_t refuse(std::string difference)
    {
        m_page.difference = std::move(difference);
        return 0;
    }

    std::size_t takeText(std::span<const RecordedPaint> records)
    {
        const std::optional<PaintedText> text = paintedTextOf(records);
        if (!text.has_value() || text->face != PdfFonts::Face::SERIF)
        {
            return refuse("a text in another font than the reports'");
        }
        const std::string string = text->string.toStdString();
        const auto        size   = static_cast<float>(text->size);
        if (text->bold && std::abs(text->boldStrokeWidth -
                                   static_cast<double>(PrintItem::reportBoldStrokeWidth(size))) >
                              kPaintedTolerance)
        {
            return refuse(std::format("the bold text \"{}\" has a line {} wide", string,
                                      text->boldStrokeWidth));
        }
        m_page.items.push_back(
            PrintItem::reportText(string, {text->start.x(), text->start.y()}, size, text->bold,
                                  ColorConversion::fromQColor(records.front().pen.color()),
                                  m_fonts->textWidth(PdfFonts::Face::SERIF, string, size)));
        return text->bold ? 2 : 1;
    }

    std::size_t takeLine(const RecordedPaint& record)
    {
        const QPainterPath line = record.devicePath();
        FigurePath         path(FigurePath::Precision::DOUBLE);
        for (int index = 0; index < line.elementCount(); ++index)
        {
            const QPainterPath::Element element = line.elementAt(index);
            if (element.isCurveTo())
            {
                return refuse("a curve");
            }
            if (element.isMoveTo())
            {
                path.moveTo(element.x, element.y);
            }
            else
            {
                path.lineTo(element.x, element.y);
            }
        }
        m_page.items.push_back(
            PrintItem::stroke(path, PrintStroke(static_cast<float>(record.pen.widthF())),
                              ColorConversion::fromQColor(record.pen.color())));
        return 1;
    }

    std::size_t takeIcon(const RecordedPaint& record)
    {
        const QRectF rect = record.devicePath().boundingRect();
        if (!record.losslessImages)
        {
            return refuse("a picture that a PDF holds as a JPEG");
        }
        for (const PrintReportBox& box : m_expected->boxes)
        {
            if (box.kind == "icon" &&
                sameRect(rect, rectOf(box.bounds), kPrintReportPositionTolerance))
            {
                const QImage icon = lightIconOf(box.component);
                if (icon.isNull() || record.image != icon)
                {
                    return refuse(
                        std::format("another picture than the light icon of a {}", box.component));
                }
                for (const ComponentKind kind : kAllComponentKinds)
                {
                    if (className(kind) == box.component)
                    {
                        m_page.items.push_back(PrintItem::icon({.x      = rect.x(),
                                                                .y      = rect.y(),
                                                                .width  = rect.width(),
                                                                .height = rect.height()},
                                                               kind));
                    }
                }
                return 1;
            }
        }
        return refuse("a picture at " + textOf(rect) + ", where OpenRocket has none");
    }

    std::size_t takeFigure(std::span<const RecordedPaint> records)
    {
        std::size_t count = 0;
        QRectF      extent;
        while (count < records.size() && isOfTheFigure(records[count]))
        {
            // The carets, which are opaque areas, may stand outside the rocket.
            if (records[count].brush.style() == Qt::NoBrush)
            {
                extent = extent.united(records[count].devicePath().boundingRect());
            }
            ++count;
        }
        if (m_figure != nullptr && !m_figure->drawing.empty())
        {
            std::string difference = figureDifference(records.first(count), *m_figure);
            if (!difference.empty())
            {
                return refuse(std::move(difference));
            }
        }
        for (const PrintReportBox& box : m_expected->boxes)
        {
            const QRectF bounds = rectOf(box.bounds);
            if (box.kind == "figure" && isOfTheBox(extent, bounds))
            {
                m_page.items.push_back(PrintItem::box(PrintItem::Kind::FIGURE, box.bounds, 0));
                return count;
            }
        }
        return refuse("a figure in " + textOf(extent) + ", where OpenRocket has none");
    }

    std::size_t takeChart(std::span<const RecordedPaint> records)
    {
        const QRectF ground = records.front().devicePath().boundingRect();
        std::size_t  count  = 1;
        // Until the next chart, which begins with its ground.
        while (count < records.size() && records[count].clip.has_value() &&
               !isGround(records[count]))
        {
            ++count;
        }
        for (const PrintReportBox& box : m_expected->boxes)
        {
            const auto index = static_cast<std::size_t>(std::max(box.chart, 0));
            if (box.kind != "chart" || index >= m_charts.size() || index >= m_chartRecords.size() ||
                !sameRect(ground, rectOf(box.bounds), kPrintReportPositionTolerance))
            {
                continue;
            }
            std::string difference = chartPaintDifference(records.first(count), m_charts[index],
                                                          ground, m_chartRecords[index]);
            if (!difference.empty())
            {
                return refuse(std::format("the chart {}: {}", box.chart, difference));
            }
            m_page.items.push_back(PrintItem::box(PrintItem::Kind::CHART, box.bounds, box.chart));
            return count;
        }
        return refuse("a clipped call in " + textOf(ground) + ", where OpenRocket has no chart");
    }

    /// Whether @p record is a chart's ground: the area that fills its clip.
    [[nodiscard]] static bool isGround(const RecordedPaint& record)
    {
        return record.kind == RecordedPaint::Kind::RECT && record.pen.style() == Qt::NoPen &&
               record.brush.color() ==
                   ColorConversion::toQColor(MonteCarloReportColors::kBackground);
    }

    const PrintReportPage*                         m_expected;
    const PrintReportFigure*                       m_figure{nullptr};
    std::span<const MonteCarloReportCharts::Chart> m_charts;
    std::span<const MonteCarloReportChartRecord>   m_chartRecords;
    const PdfFonts*                                m_fonts;
    ReadBackPage                                   m_page;
};

/// The first difference of @p records from @p expected, read back by @p reader.
[[nodiscard]] std::string pageDifference(std::span<const RecordedPaint> records,
                                         const PrintReportPage& expected, ReportReader reader)
{
    while (!records.empty())
    {
        const std::size_t taken = reader.take(records);
        if (taken == 0)
        {
            return reader.page().difference;
        }
        records = records.subspan(taken);
    }
    const std::vector<std::string> differences =
        QtRocket::Test::printReportPageDifferences(expected, reader.page().items);
    return differences.empty() ? std::string{} : differences.front();
}

/// How far a moved call may be from its place, in points.
constexpr double kMovedTolerance = 1e-6;

/// How many times longer @p transform, which keeps shapes, makes a line.
[[nodiscard]] double scaleOf(const QTransform& transform)
{
    return std::sqrt(std::abs(transform.determinant()));
}

/// Where @p record lands: its shape's extent, or the point where a text starts.
[[nodiscard]] QRectF placeOf(const RecordedPaint& record)
{
    return record.kind == RecordedPaint::Kind::TEXT
               ? QRectF(record.transform.map(record.position), QSizeF(0.0, 0.0))
               : record.devicePath().boundingRect();
}

/// How wide the line of @p record is where it lands, 0 without one.
[[nodiscard]] double lineWidthOf(const RecordedPaint& record)
{
    return record.kind == RecordedPaint::Kind::TEXT || record.pen.style() == Qt::NoPen
               ? 0.0
               : record.pen.widthF() * scaleOf(record.transform);
}

[[nodiscard]] bool isMovedTo(const QRectF& actual, const QRectF& expected)
{
    return (actual.topLeft() - expected.topLeft()).manhattanLength() <= kMovedTolerance &&
           (actual.bottomRight() - expected.bottomRight()).manhattanLength() <= kMovedTolerance;
}

}  // namespace

const PdfFonts* printedFonts()
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        ADD_FAILURE() << fonts.error().toString();
        return nullptr;
    }
    return &*fonts;
}

std::unique_ptr<OpenRocketDocument> settledExample(const std::string& file)
{
    Result<LoadedDocument> loaded =
        QtRocket::Test::loadSettledPrintDesign(QtRocket::Test::dataDir() / "examples" / file);
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return nullptr;
    }
    return std::move(loaded->document);
}

std::vector<std::vector<RecordedPaint>> paintedPages(const TemplatePrintPlan& plan,
                                                     const PrintPagePainter&  painter)
{
    const PageSize& page = plan.getPageSize();
    const QSizeF    size(static_cast<double>(page.width), static_cast<double>(page.height));
    std::vector<std::vector<RecordedPaint>> pages;
    for (const TemplatePrintPlan::Page* const shown : plan.getPages())
    {
        pages.push_back(
            paintedOn(size, [&](QPainter& device) { painter.paintPage(device, plan, *shown); }));
    }
    return pages;
}

std::string firstRecordDifference(std::span<const RecordedPaint> records,
                                  std::span<const RecordedPaint> expected)
{
    if (records.size() != expected.size())
    {
        return std::format("{} calls, not {}", records.size(), expected.size());
    }
    for (std::size_t index = 0; index < records.size(); ++index)
    {
        const RecordedPaint& a = records[index];
        const RecordedPaint& b = expected[index];
        const bool sameShape = a.kind == b.kind && a.path == b.path && a.transform == b.transform &&
                               a.clip == b.clip && a.position == b.position;
        const bool sameLook  = a.pen == b.pen && a.brush == b.brush && a.text == b.text &&
                               a.font == b.font && a.image == b.image &&
                               a.antialiased == b.antialiased &&
                               a.losslessImages == b.losslessImages;
        if (!sameShape || !sameLook)
        {
            return std::format("call {} is another one", index);
        }
    }
    return {};
}

std::string movedRecordDifference(std::span<const RecordedPaint> records,
                                  std::span<const RecordedPaint> plain, const QTransform& move)
{
    if (records.size() != plain.size())
    {
        return std::format("{} calls, not {}", records.size(), plain.size());
    }
    for (std::size_t index = 0; index < records.size(); ++index)
    {
        const RecordedPaint& a = records[index];
        const RecordedPaint& b = plain[index];
        if (a.kind != b.kind || a.text != b.text)
        {
            return std::format("call {} is another one", index);
        }
        if (!isMovedTo(placeOf(a), move.mapRect(placeOf(b))) ||
            std::abs(lineWidthOf(a) - (lineWidthOf(b) * scaleOf(move))) > kMovedTolerance)
        {
            return std::format("call {} is not where it belongs", index);
        }
    }
    return {};
}

std::string templatePageDifference(std::span<const RecordedPaint> records,
                                   const TemplatePrintPlan&       plan,
                                   const TemplatePrintPlan::Page& page)
{
    for (const TemplatePrintPlan::Placement& placement : page.placements)
    {
        const std::optional<IntRectangle> clip  = TemplatePrintPlan::clipOf(placement);
        std::size_t                       index = 0;
        for (const PrintItem& item : plan.drawingOf(placement))
        {
            const PaintedMatch match      = paintedMatches(records, item);
            std::string        difference = match.difference;
            for (const RecordedPaint& record : records.first(match.taken))
            {
                difference = difference.empty() ? clipDifference(record, clip) : difference;
            }
            if (!difference.empty())
            {
                return std::format("part {}, item {}: {}", placement.part, index, difference);
            }
            records = records.subspan(match.taken);
            ++index;
        }
    }
    return records.empty() ? std::string{}
                           : std::format("{} records after the last part", records.size());
}

std::string reportPageDifference(std::span<const RecordedPaint> records,
                                 const PrintReportPage& expected, const PrintReportFigure* figure)
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    return fonts.has_value() ? pageDifference(records, expected, {expected, figure, *fonts})
                             : fonts.error().toString();
}

std::string monteCarloReportPageDifference(
    std::span<const RecordedPaint> records, const PrintReportPage& expected,
    std::span<const MonteCarloReportCharts::Chart> charts,
    std::span<const MonteCarloReportChartRecord>   chartRecords)
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        return fonts.error().toString();
    }
    return pageDifference(records, expected, {expected, charts, chartRecords, *fonts});
}

}  // namespace QtRocket::Gui::Test
