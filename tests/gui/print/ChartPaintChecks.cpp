#include "print/ChartPaintChecks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QLatin1Char>
#include <QPainterPath>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QTransform>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/gui/print/MonteCarloReportChartPainter.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/MonteCarloReportColors.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/LineStyle.h"
#include "figure/RecordingPaintDevice.h"
#include "print/MonteCarloReportGoldens.h"
#include "print/PaintedItems.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::MonteCarloReportChartAxis;
using QtRocket::Test::MonteCarloReportChartBin;
using QtRocket::Test::MonteCarloReportChartBox;
using QtRocket::Test::MonteCarloReportChartMarker;
using QtRocket::Test::MonteCarloReportChartRecord;
using QtRocket::Test::MonteCarloReportChartSeries;

using Charts      = MonteCarloReportCharts;
using Colors      = MonteCarloReportColors;
using Kind        = MonteCarloReportChart::Kind;
using Label       = MonteCarloReportChartPainter::Label;
using Layout      = MonteCarloReportChartPainter::Layout;
using SeriesStyle = MonteCarloReportSeriesStyle;

/// A mark on the page: what a call draws, and its look.
struct Mark
{
    QPainterPath path;
    /// Its area's colour, transparent for a line alone.
    QColor fill{Qt::transparent};
    /// Its line's colour and width in points, transparent and 0 for an area alone.
    QColor line{Qt::transparent};
    double lineWidth{0.0};
    /// Its line's dashes and gaps in points, none for a solid one.
    // NOLINTNEXTLINE(readability-redundant-member-init): designated initializers omit it
    std::vector<double> dashes{};
    /// Where in its dashes the line begins, in points.
    double dashOffset{0.0};
    /// Its line's ends and corners: a plain BasicStroke's.
    Qt::PenCapStyle  cap{Qt::SquareCap};
    Qt::PenJoinStyle join{Qt::SvgMiterJoin};

    [[nodiscard]] QRectF extent() const { return path.boundingRect(); }
};

/// Marks that follow each other in any order.
using MarkGroup = std::vector<Mark>;

[[nodiscard]] Mark markOf(const RecordedPaint& record)
{
    Mark mark{.path = record.devicePath()};
    // A line has no area, whatever the brush: the one of the shape before it in the legend, say.
    if (record.brush.style() != Qt::NoBrush && record.kind != RecordedPaint::Kind::LINE)
    {
        mark.fill = record.brush.color();
    }
    if (record.pen.style() != Qt::NoPen)
    {
        mark.line      = record.pen.color();
        mark.lineWidth = record.pen.widthF() * record.transform.m11();
        mark.cap       = record.pen.capStyle();
        mark.join      = record.pen.joinStyle();
        if (record.pen.style() != Qt::SolidLine)
        {
            // Qt counts dashes in widths of the line, and where they begin too.
            mark.dashOffset = record.pen.dashOffset() * mark.lineWidth;
            for (const double length : record.pen.dashPattern())
            {
                mark.dashes.push_back(length * mark.lineWidth);
            }
        }
    }
    return mark;
}

[[nodiscard]] bool isNear(double a, double b)
{
    return std::abs(a - b) <= kPaintedChartTolerance;
}

[[nodiscard]] bool sameExtent(const QRectF& a, const QRectF& b)
{
    return isNear(a.left(), b.left()) && isNear(a.top(), b.top()) && isNear(a.right(), b.right()) &&
           isNear(a.bottom(), b.bottom());
}

/// Whether two paths have the same elements at the same places.
[[nodiscard]] bool samePath(const QPainterPath& a, const QPainterPath& b)
{
    if (a.elementCount() != b.elementCount())
    {
        return false;
    }
    for (int index = 0; index < a.elementCount(); ++index)
    {
        const QPainterPath::Element one   = a.elementAt(index);
        const QPainterPath::Element other = b.elementAt(index);
        if (one.type != other.type || !isNear(one.x, other.x) || !isNear(one.y, other.y))
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool sameMark(const Mark& a, const Mark& b)
{
    return samePath(a.path, b.path) && a.fill.rgba() == b.fill.rgba() &&
           a.line.rgba() == b.line.rgba() && isNear(a.lineWidth, b.lineWidth) && a.cap == b.cap &&
           a.join == b.join && isNear(a.dashOffset, b.dashOffset) &&
           std::ranges::equal(a.dashes, b.dashes, isNear);
}

/// Whether @p inner is inside @p outer but for rounding.
[[nodiscard]] bool isInside(const QRectF& inner, const QRectF& outer)
{
    return outer
        .adjusted(-kPaintedChartTolerance, -kPaintedChartTolerance, kPaintedChartTolerance,
                  kPaintedChartTolerance)
        .contains(inner);
}

[[nodiscard]] std::string textOf(const QRectF& rect)
{
    return std::format("({}, {}, {} x {})", rect.x(), rect.y(), rect.width(), rect.height());
}

/// Where a chart's layout puts the values of its record on the page.
class ChartPage
{
public:
    ChartPage(const Layout& layout, const QRectF& bounds)
      : m_layout(&layout),
        m_scale(Charts::pointsPerPixel(bounds.width())),
        m_toPage(m_scale, 0.0, 0.0, m_scale, bounds.x(), bounds.y())
    {
    }

    [[nodiscard]] double        scale() const noexcept { return m_scale; }
    [[nodiscard]] const QRectF& plot() const noexcept { return m_layout->plot; }
    [[nodiscard]] QRectF        plotOnPage() const { return m_toPage.mapRect(m_layout->plot); }
    [[nodiscard]] QPointF       map(QPointF pixel) const { return m_toPage.map(pixel); }

    [[nodiscard]] double across(double value) const
    {
        return m_layout->horizontal.positionOf(value);
    }
    [[nodiscard]] double up(double value) const { return m_layout->vertical.positionOf(value); }

    /// The area of the rectangle with two corners at (@p left, @p top) and (@p right, @p bottom),
    /// pixels.
    [[nodiscard]] Mark area(double left, double top, double right, double bottom,
                            const QColor& color) const
    {
        return {.path = rectPath(QRectF(QPointF(left, top), QPointF(right, bottom))),
                .fill = color};
    }
    /// The outline of @p rect, pixels, with a line @p width pixels wide.
    [[nodiscard]] Mark outline(const QRectF& rect, const Color& color, double width) const
    {
        return drawn(rectPath(rect), color, width);
    }
    /// The line from @p start to @p end, pixels, @p width pixels wide.
    [[nodiscard]] Mark line(QPointF start, QPointF end, const Color& color, double width) const
    {
        return polyline({start, end}, color, width);
    }
    /// The line through @p points, pixels, @p width pixels wide.
    [[nodiscard]] Mark polyline(const QPolygonF& points, const Color& color, double width) const
    {
        // Point by point: a path drops a point that is where the one before it is, as the
        // recording does (the ellipses of landings that are all on one place have but those).
        QPainterPath path(points.value(0));
        for (const QPointF& point : points)
        {
            path.lineTo(point);
        }
        return drawn(m_toPage.map(path), color, width);
    }
    /// @p mark with the dashes @p lengths, pixels, and the ends and corners of OpenRocket's and
    /// JFreeChart's dashed strokes (and of the solid one among the ellipses').
    [[nodiscard]] Mark dashed(Mark mark, std::span<const double> lengths) const
    {
        for (const double length : lengths)
        {
            mark.dashes.push_back(length * m_scale);
        }
        mark.cap  = Qt::FlatCap;
        mark.join = Qt::BevelJoin;
        return mark;
    }
    /// The line of an ellipse of @p style through @p points, pixels.
    [[nodiscard]] Mark ellipse(const QPolygonF& points, const SeriesStyle& style) const
    {
        const Mark mark = polyline(points, style.color, style.lineWidth);
        return dashed(mark, style.lineStyle == LineStyle::SOLID ? std::span<const double>{}
                                                                : dashes(style.lineStyle));
    }
    /// The shape of @p style about @p centre, pixels: filled, and its outline 1 pixel wide.
    [[nodiscard]] Mark shape(QPointF centre, const SeriesStyle& style) const
    {
        const double radius = style.size / 2.0;
        const QRectF square(centre - QPointF(radius, radius), QSizeF(style.size, style.size));
        QPainterPath path;
        switch (style.shape)
        {
            case SeriesStyle::PointShape::NONE:
                break;
            case SeriesStyle::PointShape::CIRCLE:
                path.addEllipse(square);
                break;
            case SeriesStyle::PointShape::SQUARE:
                path.addRect(square);
                break;
            case SeriesStyle::PointShape::DIAMOND:
                path.moveTo(centre - QPointF(0.0, radius));
                path.lineTo(centre + QPointF(radius, 0.0));
                path.lineTo(centre + QPointF(0.0, radius));
                path.lineTo(centre - QPointF(radius, 0.0));
                path.closeSubpath();
                break;
        }
        Mark mark = drawn(m_toPage.map(path), style.color, 1.0);
        mark.fill = mark.line;
        return mark;
    }

private:
    /// The path of @p rect, pixels, on the page.
    [[nodiscard]] QPainterPath rectPath(const QRectF& rect) const
    {
        QPainterPath path;
        path.addRect(m_toPage.mapRect(rect.normalized()));
        return path;
    }
    /// A solid line along @p path, which is on the page, @p width pixels wide.
    [[nodiscard]] Mark drawn(QPainterPath path, const Color& color, double width) const
    {
        return {.path      = std::move(path),
                .line      = ColorConversion::toQColor(color),
                .lineWidth = width * m_scale};
    }

    const Layout* m_layout;
    double        m_scale;
    QTransform    m_toPage;
};

/// The marks of a landing chart's series: the ellipses, then the points of the others.
[[nodiscard]] std::vector<MarkGroup> landingMarks(const ChartPage&                   page,
                                                  const MonteCarloReportChartRecord& expected)
{
    std::vector<MarkGroup> groups;
    std::vector<MarkGroup> points;
    std::size_t            index = 0;
    for (const MonteCarloReportChartSeries& series : expected.series)
    {
        const SeriesStyle& style = Charts::kLandingSeriesStyles.at(index);
        ++index;
        QPolygonF places;
        for (const Point2D& point : series.points)
        {
            places.append(QPointF(page.across(point.x), page.up(point.y)));
        }
        if (style.shape != SeriesStyle::PointShape::NONE)
        {
            MarkGroup shapes;
            for (const QPointF& place : places)
            {
                shapes.push_back(page.shape(place, style));
            }
            points.push_back(std::move(shapes));
        }
        else if (!places.isEmpty())
        {
            groups.push_back({page.ellipse(places, style)});
        }
    }
    groups.insert(groups.end(), points.begin(), points.end());
    return groups;
}

/// The marks of a histogram's bars. An empty bin has none.
[[nodiscard]] MarkGroup barMarks(const ChartPage& page, const MonteCarloReportChartRecord& expected)
{
    MarkGroup bars;
    for (const MonteCarloReportChartBin& bin : expected.bins)
    {
        if (bin.count > 0)
        {
            bars.push_back(page.area(page.across(bin.start), page.up(bin.count),
                                     page.across(bin.end), page.up(0.0),
                                     ColorConversion::toQColor(Colors::kHistogram)));
        }
    }
    return bars;
}

/// The marks of a box plot's box: its area, the whiskers with their caps, the outline, the median.
[[nodiscard]] std::vector<MarkGroup> boxMarks(const ChartPage&                page,
                                              const MonteCarloReportChartBox& box)
{
    const double middle = page.plot().center().y();
    const double half   = page.plot().height() * Charts::kBoxMaximumBarWidth / 2.0;
    const double cap    = half * Charts::kBoxWhiskerWidth;
    const double q1     = page.across(box.q1);
    const double q3     = page.across(box.q3);
    const double least  = page.across(box.minimumRegular);
    const double most   = page.across(box.maximumRegular);
    const double median = page.across(box.median);
    const QRectF rect(QPointF(q1, middle - half), QPointF(q3, middle + half));
    const auto   whisker = [&page](QPointF start, QPointF end) {
        return page.line(start, end, Colors::kHistogram, Charts::kBoxWhiskerLineWidth);
    };
    return {
        {page.area(q1, middle - half, q3, middle + half,
                   ColorConversion::toQColor(Colors::kBoxFill))},
        {whisker({q3, middle}, {most, middle}), whisker({most, middle - cap}, {most, middle + cap}),
         whisker({q1, middle}, {least, middle}),
         whisker({least, middle - cap}, {least, middle + cap})},
        {page.outline(rect, Colors::kHistogram, Charts::kBoxOutlineWidth)},
        {page.line({median, middle - half}, {median, middle + half}, Colors::kMedian,
                   Charts::kBoxOutlineWidth)}};
}

/// The mark of @p marker over the plot's whole height, in the colour the record has for it.
[[nodiscard]] Mark markerMark(const ChartPage& page, const MonteCarloReportChartMarker& marker)
{
    const double start = page.across(marker.start);
    const double end   = page.across(marker.end);
    if (marker.interval)
    {
        QColor color = ColorConversion::toQColor(marker.color);
        color.setAlphaF(color.alphaF() * static_cast<float>(Charts::kIntervalOpacity));
        return page.area(start, page.plot().top(), end, page.plot().bottom(), color);
    }
    return page.line({start, page.plot().top()}, {end, page.plot().bottom()}, marker.color,
                     marker.strokeWidth);
}

/// The marks of what @p expected holds of data, in the order they are painted.
[[nodiscard]] std::vector<MarkGroup> dataMarks(const ChartPage&                   page,
                                               const MonteCarloReportChartRecord& expected)
{
    if (expected.chart.kind == Kind::LANDING)
    {
        return landingMarks(page, expected);
    }
    std::vector<MarkGroup> groups;
    if (expected.box.has_value())
    {
        groups = boxMarks(page, *expected.box);
    }
    else
    {
        groups.push_back(barMarks(page, expected));
    }
    for (const MonteCarloReportChartMarker& marker : expected.markers)
    {
        groups.push_back({markerMark(page, marker)});
    }
    return groups;
}

/// The marks of the grid, first of the horizontal axis' lines, then, but for a box plot's axis with
/// a category, of the vertical one's: a line at each tick. A histogram has a black line at the
/// value 0 of each axis that shows it, after the axis' other lines (XYPlot's zero baselines, which
/// ChartFactory.createHistogram() turns on), and on the vertical axis in place of the grid's.
[[nodiscard]] std::vector<MarkGroup> gridMarks(const ChartPage& page, const Layout& layout,
                                               const MonteCarloReportChartRecord& expected)
{
    constexpr std::array<double, 2> kDashes{Charts::kGridDash, Charts::kGridDash};
    constexpr double                kZeroLineWidth = 0.5;

    const QRectF& plot        = page.plot();
    const bool    isHistogram = expected.chart.kind == Kind::HISTOGRAM;
    const auto    upright     = [&](double value, const Color& color, double width) {
        const double x = page.across(value);
        return page.line({x, plot.top()}, {x, plot.bottom()}, color, width);
    };
    const auto level = [&](double value, const Color& color, double width) {
        const double y = page.up(value);
        return page.line({plot.left(), y}, {plot.right(), y}, color, width);
    };
    const auto showsZero = [](const MonteCarloReportChartAxis& axis) {
        return axis.lower.value_or(1.0) <= 0.0 && axis.upper.value_or(-1.0) >= 0.0;
    };

    std::vector<MarkGroup> groups(1);
    for (const double tick : layout.horizontal.ticks)
    {
        groups.back().push_back(
            page.dashed(upright(tick, Colors::kGrid, Charts::kGridLineWidth), kDashes));
    }
    if (isHistogram && showsZero(expected.domainAxis))
    {
        groups.push_back({upright(0.0, Color::black(), kZeroLineWidth)});
    }
    if (expected.horizontal)
    {
        return groups;
    }
    groups.emplace_back();
    for (const double tick : layout.vertical.ticks)
    {
        if (!isHistogram || tick != 0.0)
        {
            groups.back().push_back(
                page.dashed(level(tick, Colors::kGrid, Charts::kGridLineWidth), kDashes));
        }
    }
    if (isHistogram && showsZero(expected.rangeAxis))
    {
        groups.push_back({level(0.0, Color::black(), kZeroLineWidth)});
    }
    return groups;
}

/// The marks of the axes: their lines beside the plot, and a tick mark outwards at each tick.
[[nodiscard]] MarkGroup axisMarks(const ChartPage& page, const Layout& layout)
{
    const QRectF& plot   = page.plot();
    const double  bottom = plot.bottom() + Charts::kAxisOffset;
    const double  left   = plot.left() - Charts::kAxisOffset;
    const auto    line   = [&page](QPointF start, QPointF end) {
        return page.line(start, end, Colors::kText, Charts::kAxisLineWidth);
    };
    MarkGroup axes{line({plot.left(), bottom}, {plot.right(), bottom}),
                   line({left, plot.top()}, {left, plot.bottom()})};
    for (const double tick : layout.horizontal.ticks)
    {
        const double x = page.across(tick);
        axes.push_back(line({x, bottom}, {x, bottom + Charts::kTickMarkLength}));
    }
    for (const double tick : layout.vertical.ticks)
    {
        const double y = page.up(tick);
        axes.push_back(line({left, y}, {left - Charts::kTickMarkLength, y}));
    }
    return axes;
}

/// The mark of the legend's entry @p name of @p expected about @p centre: in a landing chart the
/// shape or the line of the series of that name, in another chart the line of the marker of that
/// name. A mark without a path when there is none.
[[nodiscard]] Mark legendMark(const ChartPage& page, const MonteCarloReportChartRecord& expected,
                              const std::string& name, QPointF centre)
{
    const auto stroke = [centre](double length) {
        const QPointF half(length / 2.0, 0.0);
        return QPolygonF{centre - half, centre + half};
    };
    if (expected.chart.kind == Kind::LANDING)
    {
        const auto found =
            std::ranges::find(expected.series, name, &MonteCarloReportChartSeries::name);
        if (found == expected.series.end())
        {
            return {.path = {}};
        }
        const SeriesStyle& style = Charts::kLandingSeriesStyles.at(
            static_cast<std::size_t>(found - expected.series.begin()));
        return style.shape == SeriesStyle::PointShape::NONE
                   ? page.ellipse(stroke(Charts::kLandingLegendLineLength), style)
                   : page.shape(centre, style);
    }
    const auto found =
        std::ranges::find(expected.markers, name, &MonteCarloReportChartMarker::name);
    return found == expected.markers.end() ? Mark{.path = {}}
                                           : page.polyline(stroke(Charts::kMarkerLegendLineLength),
                                                           found->color, found->strokeWidth);
}

/// The marks of what is painted around the data, in the order of the painter's class comment: the
/// grid, the plot's outline, the axes, the legend's shapes and lines.
[[nodiscard]] std::vector<MarkGroup> frameMarks(const ChartPage& page, const Layout& layout,
                                                const MonteCarloReportChartRecord& expected)
{
    std::vector<MarkGroup> groups = gridMarks(page, layout, expected);
    groups.push_back({page.outline(page.plot(), Colors::kGrid, Charts::kPlotOutlineWidth)});
    groups.push_back(axisMarks(page, layout));
    for (std::size_t index = 0; index < expected.legend.size(); ++index)
    {
        groups.push_back({legendMark(page, expected, expected.legend.at(index),
                                     layout.legend.at(index).centre)});
    }
    return groups;
}

/// The first difference of @p marks from @p groups, in what they show: @p what.
[[nodiscard]] std::string marksDifference(std::span<const Mark>         marks,
                                          const std::vector<MarkGroup>& groups,
                                          std::string_view              what)
{
    std::size_t done = 0;
    for (const MarkGroup& group : groups)
    {
        MarkGroup left = group;
        while (!left.empty())
        {
            if (done == marks.size())
            {
                return std::format("{} calls show {}, and one is missing in {}", done, what,
                                   textOf(left.front().extent()));
            }
            const Mark& mark = marks[done];
            const auto  same = std::ranges::find_if(
                left, [&](const Mark& expected) { return sameMark(mark, expected); });
            if (same == left.end())
            {
                return std::format(
                    "the call {} of {}, in {}, is none of OpenRocket's, the first "
                    "of them in {}",
                    done, what, textOf(mark.extent()), textOf(left.front().extent()));
            }
            left.erase(same);
            ++done;
        }
    }
    return done == marks.size()
               ? std::string{}
               : std::format("{} calls more than the {} of {}", marks.size() - done, done, what);
}

/// Why the axis from @p lower to @p upper is not @p expected's, empty when it is.
[[nodiscard]] std::string rangeDifference(double lower, double upper,
                                          const MonteCarloReportChartAxis& expected)
{
    const double span = expected.upper.value_or(1.0) - expected.lower.value_or(0.0);
    if (std::abs(lower - expected.lower.value_or(0.0)) > 1e-9 * span ||
        std::abs(upper - expected.upper.value_or(1.0)) > 1e-9 * span)
    {
        return std::format("the axis \"{}\" shows {} to {}", expected.label, lower, upper);
    }
    return {};
}

/// The first difference of the axes of @p layout from @p expected: a landing chart's hold the
/// recorded ranges and have one scale, another chart's are the recorded ones.
[[nodiscard]] std::string axesDifference(const Layout&                      layout,
                                         const MonteCarloReportChartRecord& expected)
{
    const auto& across = layout.horizontal;
    const auto& up     = layout.vertical;
    if (expected.chart.kind != Kind::LANDING)
    {
        const std::string first =
            rangeDifference(across.range.lower, across.range.upper,
                            expected.horizontal ? expected.rangeAxis : expected.domainAxis);
        return first.empty()
                   ? rangeDifference(up.range.lower, up.range.upper,
                                     expected.horizontal ? expected.domainAxis : expected.rangeAxis)
                   : first;
    }
    const double east  = (across.end - across.start) / (across.range.upper - across.range.lower);
    const double north = (up.start - up.end) / (up.range.upper - up.range.lower);
    if (std::abs(east - north) > 1e-9 * east)
    {
        return std::format("a unit is {} pixels to the east and {} to the north", east, north);
    }
    const double spare = 1e-9 * (across.range.upper - across.range.lower);
    if (across.range.lower > expected.domainAxis.lower.value_or(0.0) + spare ||
        across.range.upper < expected.domainAxis.upper.value_or(0.0) - spare ||
        up.range.lower > expected.rangeAxis.lower.value_or(0.0) + spare ||
        up.range.upper < expected.rangeAxis.upper.value_or(0.0) - spare)
    {
        return "the axes do not show what OpenRocket's do";
    }
    return {};
}

/// The texts of a chart of @p expected in the order they are painted, @p layout's ticks among them,
/// one after the other with a blank between two (so a title may be broken anywhere at a blank).
[[nodiscard]] QString expectedTexts(const Layout&                      layout,
                                    const MonteCarloReportChartRecord& expected)
{
    QStringList texts{QtStrings::fromUtf8(expected.title)};
    for (const std::string& subtitle : expected.subtitles)
    {
        texts.append(QtStrings::fromUtf8(subtitle));
    }
    const std::string& across =
        expected.horizontal ? expected.rangeAxis.label : expected.domainAxis.label;
    const std::string& up =
        expected.horizontal ? expected.domainAxis.label : expected.rangeAxis.label;
    texts.append(QtStrings::fromUtf8(across));
    texts.append(QtStrings::fromUtf8(up));
    for (const Label& label : layout.tickLabels)
    {
        texts.append(label.text);
    }
    if (expected.horizontal)
    {
        // The last tick's label is the category's.
        texts.back() = QtStrings::fromUtf8(expected.category);
    }
    for (const std::string& name : expected.legend)
    {
        texts.append(QtStrings::fromUtf8(name));
    }
    return texts.join(QLatin1Char(' ')).simplified();
}

/// What digits take of the line @p rect: they are 0.73 of the size high (DejaVu Sans), the line
/// 1.164, of which 0.928 is above the baseline.
[[nodiscard]] QRectF digitsOf(const QRectF& rect)
{
    const double size = rect.height() / 1.164;
    return rect.adjusted(0.0, (0.928 - 0.73) * size, 0.0, -(1.164 - 0.928) * size);
}

/// Every text of @p layout in the order they are painted.
[[nodiscard]] std::vector<const Label*> labelsOf(const Layout& layout)
{
    std::vector<const Label*> labels;
    for (const std::vector<Label>* const some :
         {&layout.titles, &layout.axisLabels, &layout.tickLabels})
    {
        for (const Label& label : *some)
        {
            labels.push_back(&label);
        }
    }
    for (const MonteCarloReportChartPainter::LegendEntry& entry : layout.legend)
    {
        labels.push_back(&entry.label);
    }
    return labels;
}

/// The first difference of the texts among @p records, their places from @p layout's and their
/// strings from @p expected's.
[[nodiscard]] std::string textsDifference(std::span<const RecordedPaint> records,
                                          const Layout& layout, const ChartPage& page,
                                          const MonteCarloReportChartRecord& expected)
{
    const std::vector<const Label*> labels = labelsOf(layout);
    std::size_t                     index  = 0;
    QStringList                     strings;
    for (std::size_t at = 0; at < records.size(); ++at)
    {
        if (records[at].kind != RecordedPaint::Kind::TEXT)
        {
            continue;
        }
        const std::optional<PaintedText> text = paintedTextOf(records.subspan(at));
        if (!text.has_value() || index == labels.size())
        {
            return "a text that is none of the chart's";
        }
        const Label&  label = *labels.at(index);
        const QPointF place = page.map(label.start);
        // The vertical axis' label reads up the page.
        const double turn = label.upwards ? -std::numbers::pi / 2.0 : 0.0;
        if (text->face != PdfFonts::Face::SANS || text->bold != label.font.bold ||
            !isNear(text->size, label.font.size * page.scale()) ||
            !isNear(text->start.x(), place.x()) || !isNear(text->start.y(), place.y()) ||
            !isNear(std::remainder(text->rotation - turn, 2.0 * std::numbers::pi), 0.0) ||
            records[at].pen.color().rgba() != ColorConversion::toQColor(Colors::kText).rgba())
        {
            return std::format("the text \"{}\" is not as it is laid out",
                               text->string.toStdString());
        }
        strings.append(text->string);
        ++index;
    }
    const QString painted = strings.join(QLatin1Char(' ')).simplified();
    const QString wanted  = expectedTexts(layout, expected);
    return painted == wanted ? std::string{}
                             : std::format(R"(the texts "{}", OpenRocket's are "{}")",
                                           painted.toStdString(), wanted.toStdString());
}

/// Why the label @p label of a tick at the value @p value is not that value's, empty when it is. A
/// label rounds its value to seven digits at the least (NumberAxisTicks: "#.######E0").
[[nodiscard]] std::string valueDifference(const Label& label, double value)
{
    bool         isNumber = false;
    QString      digits   = label.text;
    const double shown    = digits.remove(QLatin1Char(',')).toDouble(&isNumber);
    return isNumber && std::abs(shown - value) <= 1e-6 * std::abs(value)
               ? std::string{}
               : std::format("the tick at {} has the label \"{}\"", value,
                             label.text.toStdString());
}

/// The first difference of the labels of @p layout's ticks from the ticks: a label for each, with
/// its value (a box plot's category has a name), those of the horizontal axis each in the middle
/// below its tick, the vertical axis' each beside its tick, at its height.
[[nodiscard]] std::string tickLabelsDifference(const Layout& layout, const PdfFonts& fonts,
                                               const MonteCarloReportChartRecord& expected)
{
    const std::vector<double>& across = layout.horizontal.ticks;
    const std::vector<double>& up     = layout.vertical.ticks;
    if (across.empty() || up.empty() || layout.tickLabels.size() != across.size() + up.size())
    {
        return std::format("{} and {} ticks have {} labels", across.size(), up.size(),
                           layout.tickLabels.size());
    }
    for (std::size_t index = 0; index < layout.tickLabels.size(); ++index)
    {
        const Label& label        = layout.tickLabels.at(index);
        const QRectF rect         = chartLabelRect(label, fonts);
        const bool   isHorizontal = index < across.size();
        const double value        = isHorizontal ? across.at(index) : up.at(index - across.size());
        const bool   isInPlace =
            isHorizontal ? isNear(rect.center().x(), layout.horizontal.positionOf(value)) &&
                               rect.top() >= layout.plot.bottom() + Charts::kAxisOffset
                         : isNear(rect.center().y(), layout.vertical.positionOf(value)) &&
                               rect.right() <= layout.plot.left() - Charts::kAxisOffset;
        if (!isInPlace)
        {
            return std::format("the label \"{}\" is not beside its tick", label.text.toStdString());
        }
        if (isHorizontal || !expected.horizontal)
        {
            if (std::string difference = valueDifference(label, value); !difference.empty())
            {
                return difference;
            }
        }
    }
    return {};
}

/// The clip of @p record, a rectangle; one without end for none.
[[nodiscard]] QRectF clipOf(const RecordedPaint& record)
{
    return record.clip.has_value() ? record.clip->boundingRect() : QRectF(0.0, 0.0, 1e9, 1e9);
}

/// What is wrong with the painter's state of @p record in a chart's box @p bounds, empty for
/// nothing.
[[nodiscard]] std::string_view stateProblem(const RecordedPaint& record, const QRectF& bounds)
{
    if (!isInside(clipOf(record), bounds))
    {
        return "a call that is not clipped to the chart's box";
    }
    if (!record.antialiased && record.kind != RecordedPaint::Kind::TEXT)
    {
        return "a call without antialiasing";
    }
    if (record.opacity != 1.0)
    {
        return "a call that is not opaque";
    }
    if (record.brush.style() != Qt::NoBrush && record.brush.style() != Qt::SolidPattern)
    {
        return "an area with a pattern";
    }
    return {};
}

/// Whether the record at @p at of @p records is a text, or the outlines of the bold text before it
/// (paintedTextOf() reads them).
[[nodiscard]] bool isOfAText(std::span<const RecordedPaint> records, std::size_t at)
{
    const RecordedPaint& record = records[at];
    return record.kind == RecordedPaint::Kind::TEXT ||
           (at > 0 && record.kind == RecordedPaint::Kind::PATH &&
            record.brush.style() == Qt::NoBrush &&
            records[at - 1].kind == RecordedPaint::Kind::TEXT);
}

}  // namespace

QRectF chartLabelRect(const Label& label, const PdfFonts& fonts)
{
    const double ascent  = fonts.ascent(PdfFonts::Face::SANS) * label.font.size;
    const double descent = fonts.descent(PdfFonts::Face::SANS) * label.font.size;
    if (label.upwards)
    {
        return {label.start.x() - ascent, label.start.y() - label.width, ascent + descent,
                label.width};
    }
    return {label.start.x(), label.start.y() - ascent, label.width, ascent + descent};
}

std::string chartLayoutProblem(const Layout& layout, QSizeF size, const PdfFonts& fonts)
{
    const QRectF        box(QPointF(0.0, 0.0), size);
    std::vector<QRectF> taken;
    if (!layout.plot.isNull())
    {
        taken.push_back(layout.plot);
    }
    for (const MonteCarloReportChartPainter::LegendEntry& entry : layout.legend)
    {
        taken.emplace_back(entry.centre - QPointF(1.0, 1.0), QSizeF(2.0, 2.0));
    }
    const std::size_t firstTick = layout.titles.size() + layout.axisLabels.size();
    std::size_t       index     = 0;
    for (const Label* const label : labelsOf(layout))
    {
        QRectF rect = chartLabelRect(*label, fonts);
        // The first ticks' labels are the horizontal axis'.
        if (index >= firstTick && index < firstTick + layout.horizontal.ticks.size())
        {
            rect.setRight(std::min(rect.right(), box.right()));
        }
        if (index >= firstTick && index < firstTick + layout.tickLabels.size())
        {
            rect = digitsOf(rect);
        }
        ++index;
        if (!isInside(rect, box))
        {
            return std::format(R"("{}" in {} runs over the chart)", label->text.toStdString(),
                               textOf(rect));
        }
        for (const QRectF& other : taken)
        {
            const QRectF common = rect.intersected(other);
            if (common.width() > kPaintedChartTolerance && common.height() > kPaintedChartTolerance)
            {
                return std::format(R"("{}" in {} lies on {})", label->text.toStdString(),
                                   textOf(rect), textOf(other));
            }
        }
        taken.push_back(rect);
    }
    return {};
}

std::string chartPaintDifference(std::span<const RecordedPaint>             records,
                                 const MonteCarloReportChartPainter::Chart& chart,
                                 const QRectF& bounds, const MonteCarloReportChartRecord& expected)
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        return fonts.error().toString();
    }
    const QSizeF size   = bounds.size() / Charts::pointsPerPixel(bounds.width());
    const Layout layout = MonteCarloReportChartPainter(*fonts).layoutOf(chart, size);
    if (std::string problem = chartLayoutProblem(layout, size, *fonts); !problem.empty())
    {
        return problem;
    }
    if (layout.plot.isNull() || layout.legend.size() != expected.legend.size())
    {
        return std::format("the chart has {} plot and {} entries in its legend",
                           layout.plot.isNull() ? "no" : "a", layout.legend.size());
    }
    const ChartPage page(layout, bounds);
    if (records.empty() || !sameMark(markOf(records.front()),
                                     page.area(0.0, 0.0, size.width(), size.height(),
                                               ColorConversion::toQColor(Colors::kBackground))))
    {
        return "the chart does not begin with its ground";
    }
    std::vector<Mark> frame;
    std::vector<Mark> data;
    for (std::size_t at = 0; at < records.size(); ++at)
    {
        const RecordedPaint& record = records[at];
        if (const std::string_view problem = stateProblem(record, bounds); !problem.empty())
        {
            return std::string(problem);
        }
        // The ground is compared above, the texts below.
        if (at == 0 || isOfAText(records, at))
        {
            continue;
        }
        (sameExtent(clipOf(record), page.plotOnPage()) ? data : frame).push_back(markOf(record));
    }
    std::string difference = axesDifference(layout, expected);
    if (difference.empty())
    {
        difference = textsDifference(records, layout, page, expected);
    }
    if (difference.empty())
    {
        difference = tickLabelsDifference(layout, *fonts, expected);
    }
    if (difference.empty())
    {
        difference = marksDifference(frame, frameMarks(page, layout, expected), "the frame");
    }
    return difference.empty() ? marksDifference(data, dataMarks(page, expected), "the data")
                              : difference;
}

}  // namespace QtRocket::Gui::Test
