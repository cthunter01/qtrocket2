#include "print/ChartPaintChecks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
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

using Charts = MonteCarloReportCharts;
using Colors = MonteCarloReportColors;
using Kind   = MonteCarloReportChart::Kind;
using Label  = MonteCarloReportChartPainter::Label;
using Layout = MonteCarloReportChartPainter::Layout;

/// A mark on the page: the extent of what a call draws, without its line's width, and its look.
struct Mark
{
    QRectF extent;
    /// Its area's colour, transparent for a line alone.
    QColor fill{Qt::transparent};
    /// Its line's colour and width in points, transparent and 0 for an area alone.
    QColor line{Qt::transparent};
    double lineWidth{0.0};
};

/// Marks that follow each other in any order.
using MarkGroup = std::vector<Mark>;

[[nodiscard]] Mark markOf(const RecordedPaint& record)
{
    Mark mark{.extent = record.devicePath().boundingRect()};
    if (record.brush.style() != Qt::NoBrush)
    {
        mark.fill = record.brush.color();
    }
    if (record.pen.style() != Qt::NoPen)
    {
        mark.line      = record.pen.color();
        mark.lineWidth = record.pen.widthF() * record.transform.m11();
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

[[nodiscard]] bool sameMark(const Mark& a, const Mark& b)
{
    return sameExtent(a.extent, b.extent) && a.fill.rgba() == b.fill.rgba() &&
           a.line.rgba() == b.line.rgba() && isNear(a.lineWidth, b.lineWidth);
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
    [[nodiscard]] QRectF        map(const QRectF& pixels) const { return m_toPage.mapRect(pixels); }

    [[nodiscard]] double across(double value) const
    {
        return m_layout->horizontal.positionOf(value);
    }
    [[nodiscard]] double up(double value) const { return m_layout->vertical.positionOf(value); }

    /// The rectangle with two corners at (@p left, @p top) and (@p right, @p bottom), pixels.
    [[nodiscard]] QRectF rect(double left, double top, double right, double bottom) const
    {
        return map(QRectF(QPointF(left, top), QPointF(right, bottom)).normalized());
    }

    [[nodiscard]] static Mark area(const QRectF& extent, const QColor& color)
    {
        return {.extent = extent, .fill = color};
    }
    [[nodiscard]] Mark outline(const QRectF& extent, const Color& color, double pixels) const
    {
        return {.extent    = extent,
                .line      = ColorConversion::toQColor(color),
                .lineWidth = pixels * m_scale};
    }

private:
    const Layout* m_layout;
    double        m_scale;
    QTransform    m_toPage;
};

/// The marks of a landing chart's series: the ellipses, then the points of the others.
[[nodiscard]] std::vector<MarkGroup> landingMarks(const ChartPage&                   page,
                                                  const MonteCarloReportChartRecord& expected)
{
    std::vector<MarkGroup> groups;
    std::size_t            index = 0;
    std::vector<MarkGroup> points;
    for (const MonteCarloReportChartSeries& series : expected.series)
    {
        const MonteCarloReportSeriesStyle& style = Charts::kLandingSeriesStyles.at(index);
        ++index;
        const bool isLine = style.shape == MonteCarloReportSeriesStyle::PointShape::NONE;
        MarkGroup  shapes;
        QPolygonF  line;
        for (const Point2D& point : series.points)
        {
            const QPointF place(page.across(point.x), page.up(point.y));
            if (isLine)
            {
                line.append(place);
                continue;
            }
            const double radius = style.size / 2.0;
            Mark         shape  = page.outline(page.rect(place.x() - radius, place.y() - radius,
                                                         place.x() + radius, place.y() + radius),
                                               style.color, 1.0);
            shape.fill          = shape.line;
            shapes.push_back(shape);
        }
        if (isLine && !series.points.empty())
        {
            groups.push_back(
                {page.outline(page.map(line.boundingRect()), style.color, style.lineWidth)});
        }
        if (!isLine)
        {
            points.push_back(std::move(shapes));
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
            bars.push_back(ChartPage::area(page.rect(page.across(bin.start), page.up(bin.count),
                                                     page.across(bin.end), page.up(0.0)),
                                           ColorConversion::toQColor(Colors::kHistogram)));
        }
    }
    return bars;
}

/// The marks of a box plot's box: its area, the whiskers with their caps, the outline, the median.
[[nodiscard]] std::vector<MarkGroup> boxMarks(const ChartPage&                page,
                                              const MonteCarloReportChartBox& box)
{
    const double middle  = page.plot().center().y();
    const double half    = page.plot().height() * Charts::kBoxMaximumBarWidth / 2.0;
    const double cap     = half * Charts::kBoxWhiskerWidth;
    const double q1      = page.across(box.q1);
    const double q3      = page.across(box.q3);
    const double least   = page.across(box.minimumRegular);
    const double most    = page.across(box.maximumRegular);
    const double median  = page.across(box.median);
    const QRectF rect    = page.rect(q1, middle - half, q3, middle + half);
    const auto   whisker = [&](double left, double top, double right, double bottom) {
        return page.outline(page.rect(left, top, right, bottom), Colors::kHistogram,
                            Charts::kBoxWhiskerLineWidth);
    };
    return {{ChartPage::area(rect, ColorConversion::toQColor(Colors::kBoxFill))},
            {whisker(q3, middle, most, middle), whisker(most, middle - cap, most, middle + cap),
             whisker(q1, middle, least, middle), whisker(least, middle - cap, least, middle + cap)},
            {page.outline(rect, Colors::kHistogram, Charts::kBoxOutlineWidth)},
            {page.outline(page.rect(median, middle - half, median, middle + half), Colors::kMedian,
                          Charts::kBoxOutlineWidth)}};
}

/// The mark of @p marker over the plot's whole height; the second of the value lines is the
/// mean's, and so is an only one.
[[nodiscard]] Mark markerMark(const ChartPage& page, const MonteCarloReportChartMarker& marker,
                              bool isLast)
{
    const QRectF extent = page.rect(page.across(marker.start), page.plot().top(),
                                    page.across(marker.end), page.plot().bottom());
    if (marker.interval)
    {
        QColor color = ColorConversion::toQColor(Colors::kInterval);
        color.setAlphaF(color.alphaF() * static_cast<float>(Charts::kIntervalOpacity));
        return ChartPage::area(extent, color);
    }
    return page.outline(extent, isLast ? Colors::kMean : Colors::kNominal,
                        Charts::kMarkerLineWidth);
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
    for (std::size_t index = 0; index < expected.markers.size(); ++index)
    {
        groups.push_back(
            {markerMark(page, expected.markers.at(index), index + 1 == expected.markers.size())});
    }
    return groups;
}

/// The first difference of @p marks from @p groups.
[[nodiscard]] std::string marksDifference(std::span<const Mark>         marks,
                                          const std::vector<MarkGroup>& groups)
{
    std::size_t done = 0;
    for (const MarkGroup& group : groups)
    {
        MarkGroup left = group;
        while (!left.empty())
        {
            if (done == marks.size())
            {
                return std::format("{} calls show the data, and one is missing in {}", done,
                                   textOf(left.front().extent));
            }
            const Mark& mark = marks[done];
            const auto  same = std::ranges::find_if(
                left, [&](const Mark& expected) { return sameMark(mark, expected); });
            if (same == left.end())
            {
                return std::format(
                    "the call {} of the data, in {}, is none of OpenRocket's, the "
                    "first of them in {}",
                    done, textOf(mark.extent), textOf(left.front().extent));
            }
            left.erase(same);
            ++done;
        }
    }
    return done == marks.size()
               ? std::string{}
               : std::format("{} calls more than the data's {}", marks.size() - done, done);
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
        if (text->face != PdfFonts::Face::SANS || text->bold != label.font.bold ||
            !isNear(text->size, label.font.size * page.scale()) ||
            !isNear(text->start.x(), place.x()) || !isNear(text->start.y(), place.y()) ||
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
    const ChartPage page(layout, bounds);
    if (records.empty() ||
        !sameMark(markOf(records.front()),
                  {.extent = bounds, .fill = ColorConversion::toQColor(Colors::kBackground)}))
    {
        return "the chart does not begin with its ground";
    }
    std::vector<Mark> data;
    for (const RecordedPaint& record : records)
    {
        const QRectF clip =
            record.clip.has_value() ? record.clip->boundingRect() : QRectF(0.0, 0.0, 1e9, 1e9);
        if (!isInside(clip, bounds))
        {
            return "a call that is not clipped to the chart's box";
        }
        if (!record.antialiased && record.kind != RecordedPaint::Kind::TEXT)
        {
            return "a call without antialiasing";
        }
        if (sameExtent(clip, page.plotOnPage()))
        {
            data.push_back(markOf(record));
        }
    }
    std::string difference = axesDifference(layout, expected);
    if (difference.empty())
    {
        difference = textsDifference(records, layout, page, expected);
    }
    return difference.empty() ? marksDifference(data, dataMarks(page, expected)) : difference;
}

}  // namespace QtRocket::Gui::Test
