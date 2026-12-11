#include "plot/PlotReadback.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include <QApplication>
#include <QChar>
#include <QColor>
#include <QEvent>
#include <QFile>
#include <QGradientStops>
#include <QIODevice>
#include <QIcon>
#include <QImage>
#include <QList>
#include <QMouseEvent>
#include <QObject>
#include <QPixmap>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QTransform>
#include <QXmlStreamAttributes>
#include <QXmlStreamReader>
#include <Qt>
#include <QtContainerFwd>
#include <QtTypes>

#include <gtest/gtest.h>
#include <rocketplot/Annotation.h>
#include <rocketplot/Axis.h>
#include <rocketplot/BarSeries.h>
#include <rocketplot/BoxSeries.h>
#include <rocketplot/BoxStatistics.h>
#include <rocketplot/ColorScale.h>
#include <rocketplot/EventMarker.h>
#include <rocketplot/HistogramSeries.h>
#include <rocketplot/IconAnnotation.h>
#include <rocketplot/Legend.h>
#include <rocketplot/LineSeries.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/RectAnnotation.h>
#include <rocketplot/ReferenceLine.h>
#include <rocketplot/ScatterSeries.h>
#include <rocketplot/Series.h>
#include <rocketplot/ShadedSpan.h>
#include <rocketplot/TextAnnotation.h>
#include <rocketplot/enums.h>

#include "QtRocket/gui/util/QtStrings.h"
#include "TestTempDir.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// How far (in pixels) a text may start outside a box and still count as in it, and how close two
/// texts' baselines are on one row: SVG coordinates are written with a few decimals.
constexpr double kTolerance = 0.5;

/// The size iconImage() draws an icon at: OpenRocket's icons are 16 pixels square.
constexpr QSize kIconSize(16, 16);

/// The index of @p series in @p plot's series(), nullopt for none.
[[nodiscard]] std::optional<std::size_t> seriesIndexOf(const rocketplot::PlotWidget& plot,
                                                       const rocketplot::Series*     series)
{
    const QList<rocketplot::Series*> all = plot.series();
    for (qsizetype i = 0; i < all.size(); ++i)
    {
        if (all.at(i) == series)
        {
            return static_cast<std::size_t>(i);
        }
    }
    return std::nullopt;
}

/// The index of @p annotation in @p plot's annotations(), nullopt for none.
[[nodiscard]] std::optional<std::size_t> annotationIndexOf(const rocketplot::PlotWidget& plot,
                                                           const rocketplot::Annotation* annotation)
{
    const QList<rocketplot::Annotation*> all = plot.annotations();
    for (qsizetype i = 0; i < all.size(); ++i)
    {
        if (all.at(i) == annotation)
        {
            return static_cast<std::size_t>(i);
        }
    }
    return std::nullopt;
}

/// "#aarrggbb" of @p color.
[[nodiscard]] std::string colorText(const QColor& color)
{
    return QtStrings::toUtf8(color.name(QColor::HexArgb));
}

/// @p values as "a b c" (each as written by std::format).
[[nodiscard]] std::string numbersText(const std::vector<double>& values)
{
    std::string text;
    for (const double value : values)
    {
        text += std::format("{}{}", text.empty() ? "" : " ", value);
    }
    return text;
}

/// @p colors as "#aarrggbb #aarrggbb ...".
[[nodiscard]] std::string colorsText(const std::vector<QColor>& colors)
{
    std::string text;
    for (const QColor& color : colors)
    {
        text += std::format("{}{}", text.empty() ? "" : " ", colorText(color));
    }
    return text;
}

/// @p range as "[min, max]" in hexadecimal floating point.
[[nodiscard]] std::string rangeText(const rocketplot::Range& range)
{
    return std::format("[{:a}, {:a}]", range.min, range.max);
}

/// Adds the read-back of @p annotation to @p read, by its kind.
void readAnnotation(const rocketplot::Annotation& annotation, AnnotationsReadback& read)
{
    if (const auto* const event = qobject_cast<const rocketplot::EventMarker*>(&annotation))
    {
        read.events.push_back({.x          = event->x(),
                               .label      = event->label(),
                               .color      = event->color(),
                               .icon       = iconImage(event->icon()),
                               .visible    = event->isVisible(),
                               .legendName = event->legendName()});
    }
    else if (const auto* const icon = qobject_cast<const rocketplot::IconAnnotation*>(&annotation))
    {
        read.icons.push_back({.position            = icon->position(),
                              .secondaryYAxis      = icon->isOnSecondaryYAxis(),
                              .icon                = iconImage(icon->icon()),
                              .toolTip             = icon->toolTip(),
                              .visible             = icon->isVisible(),
                              .includedInAutoscale = icon->isIncludedInAutoscale(),
                              .legendName          = icon->legendName()});
    }
    else if (const auto* const text = qobject_cast<const rocketplot::TextAnnotation*>(&annotation))
    {
        read.texts.push_back({.position     = text->position(),
                              .text         = text->text(),
                              .color        = text->color(),
                              .coordinates  = text->coordinates(),
                              .alignment    = text->alignment(),
                              .arrowVisible = text->isArrowVisible(),
                              .frameVisible = text->isFrameVisible(),
                              .frameColor   = text->frameColor(),
                              .visible      = text->isVisible(),
                              .legendName   = text->legendName(),
                              .offset       = text->offset()});
    }
    else if (const auto* const line = qobject_cast<const rocketplot::ReferenceLine*>(&annotation))
    {
        read.lines.push_back({.orientation    = line->orientation(),
                              .value          = line->value(),
                              .label          = line->label(),
                              .color          = line->color(),
                              .lineWidth      = line->lineWidth(),
                              .lineStyle      = line->lineStyle(),
                              .secondaryYAxis = line->isOnSecondaryYAxis(),
                              .visible        = line->isVisible(),
                              .legendName     = line->legendName()});
    }
    else
    {
        ++read.others;
    }
}

/// The transform an SVG "transform" attribute gives: QSvgGenerator writes
/// "matrix(a,b,c,d,e,f)"; none for an empty one; nullopt for another form.
[[nodiscard]] std::optional<QTransform> transformOf(QStringView attribute)
{
    if (attribute.isEmpty())
    {
        return QTransform();
    }
    const QStringView prefix = u"matrix(";
    if (!attribute.startsWith(prefix) || !attribute.endsWith(u')'))
    {
        return std::nullopt;
    }
    const QList<QStringView> values =
        attribute.sliced(prefix.size(), attribute.size() - prefix.size() - 1).split(u',');
    constexpr qsizetype kMatrixValues = 6;
    if (values.size() != kMatrixValues)
    {
        return std::nullopt;
    }
    std::vector<double> numbers;
    for (const QStringView value : values)
    {
        bool         ok     = false;
        const double number = value.trimmed().toDouble(&ok);
        if (!ok)
        {
            return std::nullopt;
        }
        numbers.push_back(number);
    }
    // SVG's matrix(a, b, c, d, e, f) maps (x, y) to (a x + c y + e, b x + d y + f), as
    // QTransform(m11 = a, m12 = b, m21 = c, m22 = d, dx = e, dy = f) does.
    return QTransform(numbers.at(0), numbers.at(1), numbers.at(2), numbers.at(3), numbers.at(4),
                      numbers.at(5));
}

/// The number an attribute holds, 0 for none.
[[nodiscard]] double numberOf(const QXmlStreamAttributes& attributes, QStringView name)
{
    return attributes.value(name).toDouble();
}

/// What readSvg() reads of an SVG document: its texts and paths, each in the document's order.
struct SvgContents
{
    std::vector<SvgText> texts;
    std::vector<SvgPath> paths;
};

/// A group of the SVG document around the element being read: its transform (with its parents')
/// and its fill (its own or the innermost parent's that has one).
struct SvgGroup
{
    QTransform transform;
    QString    fill;
};

/// The fill an element with @p attributes inside @p group paints with: its own, or the group's.
[[nodiscard]] QString fillOf(const QXmlStreamAttributes& attributes, const SvgGroup& group)
{
    return attributes.hasAttribute(u"fill") ? attributes.value(u"fill").toString() : group.fill;
}

/// The texts and paths of the SVG document @p file, in its order.
[[nodiscard]] SvgContents readSvg(const QString& file)
{
    QFile svg(file);
    if (!svg.open(QIODevice::ReadOnly))
    {
        ADD_FAILURE() << "cannot read the SVG export " << QtStrings::toUtf8(file);
        return {};
    }
    SvgContents           contents;
    std::vector<SvgGroup> groups{SvgGroup{}};
    QXmlStreamReader      reader(&svg);
    while (!reader.atEnd())
    {
        reader.readNext();
        if (reader.isStartElement() && reader.name() == u"g")
        {
            const QXmlStreamAttributes      attributes = reader.attributes();
            const QStringView               attribute  = attributes.value(u"transform");
            const std::optional<QTransform> local      = transformOf(attribute);
            if (!local.has_value())
            {
                ADD_FAILURE() << "a transform the read-back does not know: "
                              << QtStrings::toUtf8(attribute.toString());
            }
            // The group's own transform first, then its parents'.
            groups.push_back({.transform = local.value_or(QTransform()) * groups.back().transform,
                              .fill      = fillOf(attributes, groups.back())});
        }
        else if (reader.isEndElement() && reader.name() == u"g" && groups.size() > 1)
        {
            groups.pop_back();
        }
        else if (reader.isStartElement() && reader.name() == u"text")
        {
            const QXmlStreamAttributes attributes = reader.attributes();
            const QPointF     anchor(numberOf(attributes, u"x"), numberOf(attributes, u"y"));
            const QTransform& transform = groups.back().transform;
            contents.texts.push_back(
                {.text     = reader.readElementText(QXmlStreamReader::IncludeChildElements),
                 .position = transform.map(anchor),
                 .rotated  = transform.isRotating()});
        }
        else if (reader.isStartElement() && reader.name() == u"path")
        {
            const QXmlStreamAttributes attributes = reader.attributes();
            contents.paths.push_back({.data   = attributes.value(u"d").toString().trimmed(),
                                      .fill   = fillOf(attributes, groups.back()),
                                      .origin = groups.back().transform.map(QPointF(0.0, 0.0))});
        }
    }
    if (reader.hasError())
    {
        ADD_FAILURE() << "the SVG export does not read: "
                      << QtStrings::toUtf8(reader.errorString());
        return {};
    }
    return contents;
}

/// @p plot's SVG export read (readSvg()); nothing, with a test failure, when it cannot be written.
[[nodiscard]] SvgContents exportedSvg(const rocketplot::PlotWidget& plot)
{
    const QtRocket::Test::TempDir directory;
    const QString                 file = QtStrings::fromPath(directory.resolve("plot.svg"));
    if (!plot.exportSvg(file))
    {
        ADD_FAILURE() << "cannot write the SVG export " << QtStrings::toUtf8(file);
        return {};
    }
    return readSvg(file);
}

/// The point of the path command @p command, @p letter and "x,y" ("M1.5,-2"); nullopt for
/// another command.
[[nodiscard]] std::optional<QPointF> commandPoint(QStringView command, QChar letter)
{
    if (command.size() < 2 || command.front() != letter)
    {
        return std::nullopt;
    }
    const QList<QStringView> coordinates = command.sliced(1).split(u',');
    if (coordinates.size() != 2)
    {
        return std::nullopt;
    }
    bool         xOk = false;
    bool         yOk = false;
    const double x   = coordinates.front().toDouble(&xOk);
    const double y   = coordinates.back().toDouble(&yOk);
    if (!xOk || !yOk)
    {
        return std::nullopt;
    }
    return QPointF(x, y);
}

/// The points of the path outline @p data if it is a move and straight lines only ("Mx,y Lx,y
/// ...", closed by a "Z" or not), as QSvgGenerator writes one; nullopt otherwise.
[[nodiscard]] std::optional<std::vector<QPointF>> straightOutline(QStringView data)
{
    QList<QStringView> commands = data.split(u' ', Qt::SkipEmptyParts);
    if (!commands.isEmpty() && commands.back() == u"Z")
    {
        commands.removeLast();
    }
    std::vector<QPointF> points;
    for (const QStringView command : std::as_const(commands))
    {
        const std::optional<QPointF> point = commandPoint(command, points.empty() ? u'M' : u'L');
        if (!point.has_value())
        {
            return std::nullopt;
        }
        points.push_back(*point);
    }
    return points;
}

/// Whether @p point is in @p box, or within kTolerance of it.
[[nodiscard]] bool isIn(const QRectF& box, QPointF point)
{
    return !box.isEmpty() &&
           box.adjusted(-kTolerance, -kTolerance, kTolerance, kTolerance).contains(point);
}

/// The y of the x tick labels' row among @p texts (see readPlotTexts()), nullopt for none.
[[nodiscard]] std::optional<double> xTickRow(const std::vector<SvgText>& texts,
                                             const QRectF& plotArea, const QRectF& legendArea)
{
    std::optional<double> row;
    for (const SvgText& text : texts)
    {
        const QPointF at = text.position;
        if (!text.rotated && !isIn(legendArea, at) && at.y() > plotArea.bottom() &&
            at.x() >= plotArea.left())
        {
            row = row.has_value() ? std::min(*row, at.y()) : at.y();
        }
    }
    return row;
}

/// Whether @p text is a y tick label of a plot whose area is @p plotArea, whose legend is in
/// @p legendArea and whose x tick labels are on @p row.
[[nodiscard]] bool isYTickLabel(const SvgText& text, const QRectF& plotArea,
                                const QRectF& legendArea, std::optional<double> row)
{
    const QPointF at = text.position;
    return !text.rotated && !isIn(legendArea, at) && at.x() < plotArea.left() &&
           at.y() > plotArea.top() && (!row.has_value() || at.y() < *row - kTolerance);
}

}  // namespace

void PrintTo(const SeriesReadback& series, std::ostream* out)
{
    *out << std::format(
        "{{name \"{}\", group \"{}\", visible {}, color {}, marker {}, size {}, ring {}, width {}, "
        "markers always {}, {} points}}",
        QtStrings::toUtf8(series.name), QtStrings::toUtf8(series.legendGroup), series.visible,
        QtStrings::toUtf8(series.color.name(QColor::HexArgb)), static_cast<int>(series.marker),
        series.markerSize, series.markerRingWidth, series.lineWidth, series.markersAlwaysVisible,
        series.x.size());
}

void PrintTo(const AxisReadback& axis, std::ostream* out)
{
    *out << std::format(
        "{{label \"{}\", [{:a}, {:a}], autoscale {}, margin {}, zero {}, grid {}, "
        "tick labels {}}}",
        QtStrings::toUtf8(axis.label), axis.min, axis.max, axis.autoscale, axis.autoscaleMargin,
        axis.autoscaleIncludesZero, axis.gridVisible, axis.tickLabelsVisible);
}

void PrintTo(const SeriesLineReadback& line, std::ostream* out)
{
    std::string dashes;
    for (const qreal length : line.dashPattern)
    {
        dashes += std::format("{}{}", dashes.empty() ? "" : " ", length);
    }
    *out << std::format("{{secondary {}, dashes [{}], cap {}}}", line.secondaryYAxis, dashes,
                        static_cast<int>(line.capStyle));
}

void PrintTo(const EventMarkerReadback& marker, std::ostream* out)
{
    *out << std::format(R"({{x {:a}, label "{}", color {}, icon {}, visible {}, legend "{}"}})",
                        marker.x, QtStrings::toUtf8(marker.label), colorText(marker.color),
                        !marker.icon.isNull(), marker.visible,
                        QtStrings::toUtf8(marker.legendName));
}

void PrintTo(const IconReadback& icon, std::ostream* out)
{
    *out << std::format(
        "{{({:a}, {:a}), secondary {}, icon {}, tool tip \"{}\", visible {}, autoscale {}, "
        "legend \"{}\"}}",
        icon.position.x(), icon.position.y(), icon.secondaryYAxis, !icon.icon.isNull(),
        QtStrings::toUtf8(icon.toolTip), icon.visible, icon.includedInAutoscale,
        QtStrings::toUtf8(icon.legendName));
}

void PrintTo(const TextReadback& text, std::ostream* out)
{
    *out << std::format(
        "{{({:a}, {:a}), \"{}\", color {}, coordinates {}, alignment {}, arrow {}, frame {} in {}, "
        "visible {}, legend \"{}\", offset ({}, {})}}",
        text.position.x(), text.position.y(), QtStrings::toUtf8(text.text), colorText(text.color),
        static_cast<int>(text.coordinates), static_cast<int>(text.alignment.toInt()),
        text.arrowVisible, text.frameVisible, colorText(text.frameColor), text.visible,
        QtStrings::toUtf8(text.legendName), text.offset.x(), text.offset.y());
}

void PrintTo(const ReferenceLineReadback& line, std::ostream* out)
{
    *out << std::format(
        "{{orientation {}, value {:a}, label \"{}\", color {}, width {}, style {}, secondary "
        "{}, visible {}, legend \"{}\"}}",
        static_cast<int>(line.orientation), line.value, QtStrings::toUtf8(line.label),
        colorText(line.color), line.lineWidth, static_cast<int>(line.lineStyle),
        line.secondaryYAxis, line.visible, QtStrings::toUtf8(line.legendName));
}

void PrintTo(const LegendEntryReadback& entry, std::ostream* out)
{
    std::string indices;
    for (const std::size_t index : entry.series)
    {
        indices += std::format("{}{}", indices.empty() ? "" : " ", index);
    }
    *out << std::format(
        R"({{"{}", group "{}", series [{}], visible {}, annotation {}}})",
        QtStrings::toUtf8(entry.name), QtStrings::toUtf8(entry.group), indices, entry.visible,
        entry.annotation.has_value() ? std::format("{}", *entry.annotation) : std::string("none"));
}

void PrintTo(const CrosshairReadback& crosshair, std::ostream* out)
{
    *out << std::format(
        "{{series {}, point {}}}",
        crosshair.series.has_value() ? std::format("{}", *crosshair.series) : std::string("none"),
        crosshair.point.has_value() ? std::format("{}", *crosshair.point) : std::string("none"));
}

void PrintTo(const ShadedSpanReadback& span, std::ostream* out)
{
    *out << std::format(
        "{{orientation {}, [{:a}, {:a}], label \"{}\", color {}, opacity {}, layer {}, secondary "
        "{}, visible {}, legend \"{}\"}}",
        static_cast<int>(span.orientation), span.min, span.max, QtStrings::toUtf8(span.label),
        colorText(span.color), span.opacity, static_cast<int>(span.layer), span.secondaryYAxis,
        span.visible, QtStrings::toUtf8(span.legendName));
}

void PrintTo(const RectReadback& rect, std::ostream* out)
{
    *out << std::format(
        "{{x [{:a}, {:a}], y [{:a}, {:a}], label \"{}\", color {}, width {}, style {}, fill {}, "
        "layer {}, secondary {}, visible {}, legend \"{}\"}}",
        rect.rect.left(), rect.rect.right(), rect.rect.top(), rect.rect.bottom(),
        QtStrings::toUtf8(rect.label), colorText(rect.color), rect.lineWidth,
        static_cast<int>(rect.lineStyle), rect.fillOpacity, static_cast<int>(rect.layer),
        rect.secondaryYAxis, rect.visible, QtStrings::toUtf8(rect.legendName));
}

void PrintTo(const SeriesStyleReadback& style, std::ostream* out)
{
    *out << std::format("{{kind {}, filled {}, z {}}}", static_cast<int>(style.kind),
                        style.markerFilled, style.zValue);
}

void PrintTo(const BarsReadback& bars, std::ostream* out)
{
    *out << std::format("{{edges [{}], heights [{}], fill {}, outline {}, gap {}, histogram {}}}",
                        numbersText(bars.edges), numbersText(bars.heights), bars.fillOpacity,
                        bars.outlineVisible, bars.barGap, bars.histogram);
}

void PrintTo(const BoxReadback& box, std::ostream* out)
{
    const rocketplot::BoxStatistics& statistics = box.statistics;
    std::string                      parts;
    for (const rocketplot::BoxPart part : box.parts)
    {
        parts += std::format("{}{}", parts.empty() ? "" : " ", static_cast<int>(part));
    }
    *out << std::format(
        "{{[{} {} {} {} {}], mean {}, outliers [{}], far-outs [{}], at {} {}, width {}, fill {}, "
        "line {}, median {} {}, mean shown {}, cap {}, far-out marker {}, parts [{}]}}",
        statistics.lowerWhisker, statistics.q1, statistics.median, statistics.q3,
        statistics.upperWhisker,
        statistics.mean.has_value() ? std::format("{}", *statistics.mean) : std::string("none"),
        numbersText(statistics.outliers), numbersText(statistics.farOuts), box.position,
        box.orientation == Qt::Horizontal ? "lying" : "upright", box.width, box.fillOpacity,
        box.lineWidth, box.medianVisible, colorText(box.medianColor), box.meanVisible,
        box.whiskerCapRatio, static_cast<int>(box.farOutMarker), parts);
}

void PrintTo(const ScatterReadback& scatter, std::ostream* out)
{
    *out << std::format("{{sizes [{}], colors [{}], color values [{}], drawn in [{}]}}",
                        numbersText(scatter.sizes), colorsText(scatter.colors),
                        numbersText(scatter.colorValues), colorsText(scatter.pointColors));
}

void PrintTo(const ColorScaleReadback& scale, std::ostream* out)
{
    std::string stops;
    for (const QGradientStop& stop : scale.gradient)
    {
        stops +=
            std::format("{}{} {}", stops.empty() ? "" : ", ", stop.first, colorText(stop.second));
    }
    *out << std::format(
        "{{visible {}, {}, autoscale {}, map {}, gradient [{}], NaN {}, label \"{}\", format "
        "{}}}",
        scale.visible, rangeText(scale.range), scale.autoscale, static_cast<int>(scale.colorMap),
        stops, colorText(scale.nanColor), QtStrings::toUtf8(scale.label),
        static_cast<int>(scale.numberFormat));
}

void PrintTo(const AxisScaleReadback& axis, std::ostream* out)
{
    *out << std::format(
        "{{scale {}, categories [{}], home {}, format {}, visible {}}}",
        static_cast<int>(axis.scaleType),
        QtStrings::toUtf8(axis.categories.join(QStringLiteral(" | "))),
        axis.homeRange.has_value() ? rangeText(*axis.homeRange) : std::string("none"),
        static_cast<int>(axis.numberFormat), axis.visible);
}

void PrintTo(const PlotSetupReadback& setup, std::ostream* out)
{
    *out << std::format(
        "{{aspect {}, draw order {}, legend {} at {} interactive {} values {}, crosshair {} mode "
        "{}, context menu {}}}",
        setup.aspectRatio, static_cast<int>(setup.seriesDrawOrder), setup.legendVisible,
        static_cast<int>(setup.legendAnchor), setup.legendInteractive, setup.legendValuesVisible,
        setup.crosshairEnabled, static_cast<int>(setup.crosshairMode),
        static_cast<int>(setup.contextMenuPolicy));
}

SeriesReadback readSeries(const rocketplot::Series& series)
{
    SeriesReadback result{.name                 = series.name(),
                          .legendGroup          = series.legendGroup(),
                          .visible              = series.isVisible(),
                          .color                = series.color(),
                          .marker               = series.marker(),
                          .markerSize           = series.markerSize(),
                          .markerRingWidth      = series.markerRingWidth(),
                          .lineWidth            = 0.0,
                          .markersAlwaysVisible = false,
                          .x                    = {},
                          .y                    = {}};
    if (const auto* const line = qobject_cast<const rocketplot::LineSeries*>(&series))
    {
        result.lineWidth            = line->lineWidth();
        result.markersAlwaysVisible = line->areMarkersAlwaysVisible();
    }
    result.x.reserve(series.size());
    result.y.reserve(series.size());
    for (std::size_t index = 0; index < series.size(); ++index)
    {
        result.x.push_back(series.x(index));
        result.y.push_back(series.y(index));
    }
    return result;
}

SeriesStyleReadback readSeriesStyle(const rocketplot::Series& series)
{
    return {
        .kind = series.kind(), .markerFilled = series.isMarkerFilled(), .zValue = series.zValue()};
}

std::optional<BarsReadback> readBars(const rocketplot::Series& series)
{
    const auto* const bars = qobject_cast<const rocketplot::BarSeries*>(&series);
    if (bars == nullptr)
    {
        return std::nullopt;
    }
    BarsReadback result{
        .edges          = {bars->edges().begin(), bars->edges().end()},
        .heights        = {},
        .fillOpacity    = bars->fillOpacity(),
        .outlineVisible = bars->isOutlineVisible(),
        .barGap         = bars->barGap(),
        .histogram      = qobject_cast<const rocketplot::HistogramSeries*>(bars) != nullptr};
    for (std::size_t index = 0; index < bars->size(); ++index)
    {
        result.heights.push_back(bars->y(index));
    }
    return result;
}

std::optional<BoxReadback> readBox(const rocketplot::Series& series)
{
    const auto* const box = qobject_cast<const rocketplot::BoxSeries*>(&series);
    if (box == nullptr)
    {
        return std::nullopt;
    }
    BoxReadback result{.statistics      = box->statistics(),
                       .position        = box->position(),
                       .orientation     = box->orientation(),
                       .width           = box->width(),
                       .fillOpacity     = box->fillOpacity(),
                       .lineWidth       = box->lineWidth(),
                       .medianVisible   = box->isMedianVisible(),
                       .medianColor     = box->medianColor(),
                       .meanVisible     = box->isMeanVisible(),
                       .whiskerCapRatio = box->whiskerCapRatio(),
                       .farOutMarker    = box->farOutMarker(),
                       .parts           = {}};
    for (std::size_t index = 0; index < box->size(); ++index)
    {
        result.parts.push_back(box->partAt(index));
    }
    return result;
}

std::optional<ScatterReadback> readScatter(const rocketplot::Series& series)
{
    const auto* const scatter = qobject_cast<const rocketplot::ScatterSeries*>(&series);
    if (scatter == nullptr)
    {
        return std::nullopt;
    }
    ScatterReadback result;
    for (std::size_t index = 0; index < scatter->size(); ++index)
    {
        if (scatter->hasSizes())
        {
            result.sizes.push_back(scatter->pointSize(index));
        }
        if (scatter->hasColors())
        {
            result.colors.push_back(scatter->pointColor(index));
        }
        if (scatter->hasColorValues())
        {
            result.colorValues.push_back(scatter->colorValue(index));
        }
        result.pointColors.push_back(scatter->pointColor(index));
    }
    return result;
}

ColorScaleReadback readColorScale(const rocketplot::PlotWidget& plot)
{
    const rocketplot::ColorScale& scale = *plot.colorScale();
    return {.visible      = scale.isVisible(),
            .range        = scale.range(),
            .autoscale    = scale.autoscale(),
            .colorMap     = scale.colorMap(),
            .gradient     = scale.gradient(),
            .nanColor     = scale.nanColor(),
            .label        = scale.label(),
            .numberFormat = scale.numberFormat()};
}

AxisScaleReadback readAxisScale(const rocketplot::Axis& axis)
{
    return {.scaleType    = axis.scaleType(),
            .categories   = axis.categories(),
            .homeRange    = axis.homeRange(),
            .numberFormat = axis.numberFormat(),
            .visible      = axis.isVisible()};
}

PlotSetupReadback readPlotSetup(const rocketplot::PlotWidget& plot)
{
    const rocketplot::Legend& legend = *plot.legend();
    return {.aspectRatio         = plot.aspectRatio(),
            .seriesDrawOrder     = plot.seriesDrawOrder(),
            .legendVisible       = legend.isVisible(),
            .legendAnchor        = legend.anchor(),
            .legendInteractive   = legend.isInteractive(),
            .legendValuesVisible = legend.areValuesVisible(),
            .crosshairEnabled    = plot.isCrosshairEnabled(),
            .crosshairMode       = plot.crosshairMode(),
            .contextMenuPolicy   = plot.contextMenuPolicy()};
}

std::vector<ShadedSpanReadback> readShadedSpans(const rocketplot::PlotWidget& plot)
{
    std::vector<ShadedSpanReadback>      spans;
    const QList<rocketplot::Annotation*> all = plot.annotations();
    for (const rocketplot::Annotation* const annotation : all)
    {
        if (const auto* const span = qobject_cast<const rocketplot::ShadedSpan*>(annotation))
        {
            spans.push_back({.orientation    = span->orientation(),
                             .min            = span->min(),
                             .max            = span->max(),
                             .label          = span->label(),
                             .color          = span->color(),
                             .opacity        = span->opacity(),
                             .layer          = span->layer(),
                             .secondaryYAxis = span->isOnSecondaryYAxis(),
                             .visible        = span->isVisible(),
                             .legendName     = span->legendName()});
        }
    }
    return spans;
}

std::vector<RectReadback> readRects(const rocketplot::PlotWidget& plot)
{
    std::vector<RectReadback>            rects;
    const QList<rocketplot::Annotation*> all = plot.annotations();
    for (const rocketplot::Annotation* const annotation : all)
    {
        if (const auto* const rect = qobject_cast<const rocketplot::RectAnnotation*>(annotation))
        {
            rects.push_back({.rect           = rect->rect(),
                             .label          = rect->label(),
                             .color          = rect->color(),
                             .lineWidth      = rect->lineWidth(),
                             .lineStyle      = rect->lineStyle(),
                             .fillOpacity    = rect->fillOpacity(),
                             .layer          = rect->layer(),
                             .secondaryYAxis = rect->isOnSecondaryYAxis(),
                             .visible        = rect->isVisible(),
                             .legendName     = rect->legendName()});
        }
    }
    return rects;
}

std::vector<SeriesReadback> readAllSeries(const rocketplot::PlotWidget& plot)
{
    std::vector<SeriesReadback>      result;
    const QList<rocketplot::Series*> all = plot.series();
    for (const rocketplot::Series* const series : all)
    {
        result.push_back(readSeries(*series));
    }
    return result;
}

QStringList seriesNames(const rocketplot::PlotWidget& plot)
{
    QStringList                      names;
    const QList<rocketplot::Series*> all = plot.series();
    for (const rocketplot::Series* const series : all)
    {
        names.append(series->name());
    }
    return names;
}

AxisReadback readAxis(const rocketplot::Axis& axis)
{
    return {.label                 = axis.label(),
            .min                   = axis.min(),
            .max                   = axis.max(),
            .autoscale             = axis.autoscale(),
            .autoscaleMargin       = axis.autoscaleMargin(),
            .autoscaleIncludesZero = axis.autoscaleIncludesZero(),
            .gridVisible           = axis.isGridVisible(),
            .tickLabelsVisible     = axis.areTickLabelsVisible()};
}

PlotReadback readPlot(const rocketplot::PlotWidget& plot)
{
    const QList<rocketplot::Series*> all         = plot.series();
    const bool                       onSecondary = std::ranges::any_of(
        all, [](const rocketplot::Series* series) { return series->isOnSecondaryYAxis(); });
    return {.title       = plot.title(),
            .xAxis       = readAxis(*plot.xAxis()),
            .yAxis       = readAxis(*plot.yAxis()),
            .series      = readAllSeries(plot),
            .subtitle    = plot.subtitle(),
            .yAxis2      = readAxis(*plot.yAxis2()),
            .yAxis2Shown = plot.yAxis2()->isShown(onSecondary)};
}

SeriesLineReadback readSeriesLine(const rocketplot::Series& series)
{
    SeriesLineReadback result{
        .secondaryYAxis = series.isOnSecondaryYAxis(), .dashPattern = {}, .capStyle = Qt::RoundCap};
    if (const auto* const line = qobject_cast<const rocketplot::LineSeries*>(&series))
    {
        result.dashPattern = line->dashPattern();
        result.capStyle    = line->capStyle();
    }
    return result;
}

QImage iconImage(const QIcon& icon)
{
    if (icon.isNull())
    {
        return {};
    }
    return icon.pixmap(kIconSize).toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

AnnotationsReadback readAnnotations(const rocketplot::PlotWidget& plot)
{
    AnnotationsReadback                  read;
    const QList<rocketplot::Annotation*> all = plot.annotations();
    for (const rocketplot::Annotation* const annotation : all)
    {
        readAnnotation(*annotation, read);
    }
    return read;
}

std::vector<LegendEntryReadback> readLegend(const rocketplot::PlotWidget& plot)
{
    std::vector<LegendEntryReadback>       entries;
    const QList<rocketplot::Legend::Entry> all = plot.legend()->entries();
    for (const rocketplot::Legend::Entry& entry : all)
    {
        LegendEntryReadback read{.name       = entry.name,
                                 .group      = entry.group,
                                 .series     = {},
                                 .visible    = entry.visible,
                                 .annotation = entry.annotation != nullptr
                                                   ? annotationIndexOf(plot, entry.annotation)
                                                   : std::nullopt};
        for (const rocketplot::Series* const series : entry.series)
        {
            if (const std::optional<std::size_t> index = seriesIndexOf(plot, series))
            {
                read.series.push_back(*index);
            }
        }
        entries.push_back(std::move(read));
    }
    return entries;
}

CrosshairReadback moveCrosshairTo(rocketplot::PlotWidget& plot, QPointF position)
{
    // Laid out and drawn at its size, so that the crosshair finds the points where they are drawn.
    static_cast<void>(plot.grab());
    QMouseEvent move(QEvent::MouseMove, position, plot.mapToGlobal(position), Qt::NoButton,
                     Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&plot, &move);
    const std::optional<std::size_t> point = plot.crosshairIndex();
    return {.series = seriesIndexOf(plot, plot.crosshairSeries()),
            .point  = plot.crosshairSeries() != nullptr ? point : std::nullopt};
}

CrosshairReadback moveCrosshairToPoint(rocketplot::PlotWidget& plot, std::size_t series,
                                       std::size_t point, QPointF offset)
{
    const QList<rocketplot::Series*> all    = plot.series();
    const rocketplot::Series* const  target = all.at(static_cast<qsizetype>(series));
    static_cast<void>(plot.grab());
    const QPointF at =
        plot.mapFromData(QPointF(target->x(point), target->y(point)), target->yAxis());
    return moveCrosshairTo(plot, at + offset);
}

std::vector<SvgText> svgTexts(const rocketplot::PlotWidget& plot)
{
    return exportedSvg(plot).texts;
}

std::vector<SvgPath> svgPaths(const rocketplot::PlotWidget& plot)
{
    return exportedSvg(plot).paths;
}

std::optional<double> centredSquareSide(const SvgPath& path)
{
    std::optional<std::vector<QPointF>> outline = straightOutline(path.data);
    if (!outline.has_value())
    {
        return std::nullopt;
    }
    std::vector<QPointF>& points = *outline;
    // A closed outline may end where it started.
    constexpr std::size_t kCorners = 4;
    if (points.size() == kCorners + 1 && points.back() == points.front())
    {
        points.pop_back();
    }
    if (points.size() != kCorners)
    {
        return std::nullopt;
    }
    const double half = std::abs(points.front().x());
    if (!(half > 0.0))
    {
        return std::nullopt;
    }
    const std::vector<QPointF> corners{{-half, -half}, {half, -half}, {half, half}, {-half, half}};
    for (const QPointF& corner : corners)
    {
        if (std::ranges::count(points, corner) != 1)
        {
            return std::nullopt;
        }
    }
    return 2.0 * half;
}

PlotTexts readPlotTexts(rocketplot::PlotWidget& plot)
{
    // Painted, so that the legend's area is where the legend is drawn at the plot's size.
    static_cast<void>(plot.grab());
    const std::vector<SvgText>  texts      = svgTexts(plot);
    const QRectF                plotArea   = plot.plotArea();
    const QRectF                legendArea = plot.legendArea();
    const std::optional<double> row =
        plot.xAxis()->areTickLabelsVisible() ? xTickRow(texts, plotArea, legendArea) : std::nullopt;
    const bool yLabeled = plot.yAxis()->areTickLabelsVisible();
    PlotTexts  sorted;
    for (const SvgText& text : texts)
    {
        sorted.all.append(text.text);
        if (!text.rotated && isIn(legendArea, text.position))
        {
            sorted.legendEntries.append(text.text);
        }
        else if (row.has_value() && !text.rotated && text.position.y() > plotArea.bottom() &&
                 std::abs(text.position.y() - *row) < kTolerance)
        {
            sorted.xTickLabels.append(text.text);
        }
        else if (yLabeled && isYTickLabel(text, plotArea, legendArea, row))
        {
            sorted.yTickLabels.append(text.text);
        }
    }
    return sorted;
}

}  // namespace QtRocket::Gui::Test
