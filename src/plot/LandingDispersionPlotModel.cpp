#include "QtRocket/plot/LandingDispersionPlotModel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/plot/MonteCarloChartText.h"
#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// JFreeChart's StandardXYToolTipGenerator: "{0}: ({1}, {2})" with
/// NumberFormat.getNumberInstance(), which formats a double as this pattern does (util/
/// DecimalFormat's exact path).
constexpr std::string_view kToolTipPattern = "#,##0.###";

/// The sigmas of the three ellipses.
constexpr std::array<double, 3> kSigmas{1.0, 2.0, 3.0};

/// Whether @p c is one of safeFileName()'s characters: an ASCII letter or digit, '.', '_' or '-'.
[[nodiscard]] bool isSafeFileNameCharacter(char c) noexcept
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' ||
           c == '_' || c == '-';
}

/// The order of JFreeChart's auto-sorted XYSeries (XYDataItem.compareTo(): x alone, -0.0 and
/// 0.0 equal), a NaN last so that the order is strict and weak.
[[nodiscard]] bool sortsBefore(const LandingDispersionPlotModel::Point& a,
                               const LandingDispersionPlotModel::Point& b) noexcept
{
    if (std::isnan(a.x))
    {
        return false;
    }
    return std::isnan(b.x) || a.x < b.x;
}

}  // namespace

LandingDispersionPlotModel::Input LandingDispersionPlotModel::inputOf(
    const MonteCarloResult& result, const LandingBody* body, std::string simulationName)
{
    Input input{.body           = std::nullopt,
                .points         = {},
                .nominal        = std::nullopt,
                .runCount       = result.getSettings().getRunCount(),
                .seed           = result.getSettings().getSeed(),
                .simulationName = std::move(simulationName)};
    if (body == nullptr)
    {
        return input;
    }
    input.body                         = *body;
    input.points                       = result.getLandingPoints(body->bodyId());
    const MonteCarloRunResult& nominal = result.getNominalResult();
    if (!nominal.getFailureMessage(body->bodyId()).has_value())
    {
        if (const LandingPoint* point = nominal.getLandingPoint(body->bodyId()); point != nullptr)
        {
            input.nominal = *point;
        }
    }
    return input;
}

std::vector<LandingDispersionPlotModel::Point> LandingDispersionPlotModel::ellipsePolyline(
    const DispersionStatistics& statistics, double sigma, const Unit& unit)
{
    const DispersionStatistics::DispersionEllipse ellipse = statistics.getEllipse(sigma);
    const double                                  cosine  = std::cos(ellipse.angle);
    const double                                  sine    = std::sin(ellipse.angle);
    std::vector<Point>                            points;
    points.reserve(kEllipsePoints);
    for (int i = 0; i <= kEllipseSegments; ++i)
    {
        // Java: 2 * Math.PI * i / 96, left to right.
        const double parameter =
            2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(kEllipseSegments);
        const double major = ellipse.semiMajor * std::cos(parameter);
        const double minor = ellipse.semiMinor * std::sin(parameter);
        const double east  = (ellipse.centerEast + (major * cosine)) - (minor * sine);
        const double north = (ellipse.centerNorth + (major * sine)) + (minor * cosine);
        points.push_back({.x = unit.toUnit(east), .y = unit.toUnit(north)});
    }
    return points;
}

int LandingDispersionPlotModel::exportScale(int width) noexcept
{
    if (width <= 0)
    {
        return kMaxExportScale;
    }
    const auto scale = static_cast<int>(
        std::ceil(static_cast<double>(kExportTargetWidth) / static_cast<double>(width)));
    return std::max(kMinExportScale, std::min(kMaxExportScale, scale));
}

std::string LandingDispersionPlotModel::safeFileName(std::string_view name)
{
    std::string safe;
    safe.reserve(name.size());
    bool inRun = false;
    for (const char c : name)
    {
        if (isSafeFileNameCharacter(c))
        {
            safe.push_back(c);
            inRun = false;
        }
        else if (!inRun)
        {
            safe.push_back('-');
            inRun = true;
        }
    }
    return safe;
}

LandingDispersionPlotModel::LandingDispersionPlotModel(Input input, const Unit& distanceUnit)
  : LandingDispersionPlotModel(std::move(input), distanceUnit, Texts{})
{
}

LandingDispersionPlotModel::LandingDispersionPlotModel(Input input, const Unit& distanceUnit,
                                                       Texts texts)
  : m_input(std::move(input)), m_texts(std::move(texts)), m_unitSymbol(distanceUnit.getUnit())
{
    if (!m_input.points.empty())
    {
        m_statistics = DispersionStatistics::from(m_input.points);
    }
    buildSeries(distanceUnit);
    computeFit(distanceUnit.toUnit(kMinimumSpan));
}

void LandingDispersionPlotModel::buildSeries(const Unit& distanceUnit)
{
    const bool hasNominal    = m_input.nominal.has_value();
    const bool hasStatistics = m_statistics.has_value();
    m_series.resize(kSeriesCount);
    for (std::size_t index = 0; index < kSeriesCount; ++index)
    {
        Series& series = m_series[index];
        series.kind    = static_cast<SeriesKind>(index);
        series.name    = m_texts.seriesNames.at(index);
    }

    std::vector<Point>& landings = m_series[0].points;
    for (const LandingPoint& point : m_input.points)
    {
        landings.push_back(
            {.x = distanceUnit.toUnit(point.east()), .y = distanceUnit.toUnit(point.north())});
    }
    std::ranges::stable_sort(landings, sortsBefore);
    m_series[0].visibleInLegend = true;

    if (hasNominal)
    {
        m_series[1].points.push_back({.x = distanceUnit.toUnit(m_input.nominal->east()),
                                      .y = distanceUnit.toUnit(m_input.nominal->north())});
    }
    m_series[1].visibleInLegend = hasNominal;

    if (hasStatistics)
    {
        m_series[2].points.push_back({.x = distanceUnit.toUnit(m_statistics->getMeanEast()),
                                      .y = distanceUnit.toUnit(m_statistics->getMeanNorth())});
    }
    m_series[2].visibleInLegend = hasStatistics;

    m_series[3].points.push_back({.x = 0.0, .y = 0.0});
    m_series[3].visibleInLegend = true;

    for (std::size_t sigma = 0; sigma < kSigmas.size(); ++sigma)
    {
        Series& ellipse = m_series[4 + sigma];
        if (hasStatistics)
        {
            ellipse.points = ellipsePolyline(*m_statistics, kSigmas.at(sigma), distanceUnit);
        }
        ellipse.visibleInLegend = hasStatistics;
    }
}

void LandingDispersionPlotModel::computeFit(double minimumSpan)
{
    // fitAxisRanges(): the extremes of every point of every series, from 0.
    double minimumEast  = 0.0;
    double maximumEast  = 0.0;
    double minimumNorth = 0.0;
    double maximumNorth = 0.0;
    for (const Series& series : m_series)
    {
        for (const Point& point : series.points)
        {
            minimumEast  = MathUtil::javaMin(minimumEast, point.x);
            maximumEast  = MathUtil::javaMax(maximumEast, point.x);
            minimumNorth = MathUtil::javaMin(minimumNorth, point.y);
            maximumNorth = MathUtil::javaMax(maximumNorth, point.y);
        }
    }
    m_eastSpan    = MathUtil::javaMax(minimumSpan, (maximumEast - minimumEast) * kFitSpanFactor);
    m_northSpan   = MathUtil::javaMax(minimumSpan, (maximumNorth - minimumNorth) * kFitSpanFactor);
    m_eastCenter  = (minimumEast + maximumEast) / 2.0;
    m_northCenter = (minimumNorth + maximumNorth) / 2.0;
    m_homeRanges  = {.x = {.lower = m_eastCenter - (m_eastSpan / 2.0),
                           .upper = m_eastCenter + (m_eastSpan / 2.0)},
                     .y = {.lower = m_northCenter - (m_northSpan / 2.0),
                           .upper = m_northCenter + (m_northSpan / 2.0)}};
}

LandingDispersionPlotModel::Ranges LandingDispersionPlotModel::fittedRanges(
    double displayAspectRatio) const noexcept
{
    double eastSpan  = m_eastSpan;
    double northSpan = m_northSpan;
    if (eastSpan / northSpan > displayAspectRatio)
    {
        northSpan = eastSpan / displayAspectRatio;
    }
    else
    {
        eastSpan = northSpan * displayAspectRatio;
    }
    return {
        .x = {.lower = m_eastCenter - (eastSpan / 2.0), .upper = m_eastCenter + (eastSpan / 2.0)},
        .y = {.lower = m_northCenter - (northSpan / 2.0),
              .upper = m_northCenter + (northSpan / 2.0)}};
}

const LandingDispersionPlotModel::Series& LandingDispersionPlotModel::series(SeriesKind kind) const
{
    return m_series.at(static_cast<std::size_t>(kind));
}

std::string LandingDispersionPlotModel::title() const
{
    const std::array<std::string_view, 1> arguments{m_input.simulationName};
    return MonteCarloChartText::fill(m_texts.title, arguments);
}

std::string LandingDispersionPlotModel::subtitle() const
{
    if (!m_input.body.has_value())
    {
        return {};
    }
    const std::string                     landed = std::to_string(m_input.points.size());
    const std::string                     runs   = std::to_string(m_input.runCount);
    const std::string                     seed   = std::to_string(m_input.seed);
    const std::array<std::string_view, 4> arguments{m_input.body->branchName(), landed, runs, seed};
    return MonteCarloChartText::fill(m_texts.subtitle, arguments);
}

std::string LandingDispersionPlotModel::eastAxisLabel() const
{
    const std::array<std::string_view, 1> arguments{m_unitSymbol};
    return MonteCarloChartText::fill(m_texts.eastAxis, arguments);
}

std::string LandingDispersionPlotModel::northAxisLabel() const
{
    const std::array<std::string_view, 1> arguments{m_unitSymbol};
    return MonteCarloChartText::fill(m_texts.northAxis, arguments);
}

std::string LandingDispersionPlotModel::toolTip(SeriesKind kind, std::size_t index) const
{
    const Series& shown = series(kind);
    QTROCKET_ASSERT(index < shown.points.size());
    const DecimalFormat format(kToolTipPattern);
    const Point&        point = shown.points[index];
    return shown.name + ": (" + format.format(point.x) + ", " + format.format(point.y) + ")";
}

std::string LandingDispersionPlotModel::exportName() const
{
    if (!m_input.body.has_value())
    {
        return m_input.simulationName + "-landing-dispersion";
    }
    return m_input.simulationName + "-" + m_input.body->branchName() + "-landing-dispersion";
}

}  // namespace QtRocket
