#pragma once

#include <array>
#include <string>

#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloChartText.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"

namespace QtRocket
{

/// The texts of the Monte Carlo report's charts (MonteCarloReportCharts), each with the English
/// text of OpenRocket's messages.properties as its default and its key beside it. The core is
/// Qt-free and translates nothing: the GUI gives the tr() of each.
///
/// The three titles are the report's own keys (with a hyphen, where the results dialog's titles
/// have a dash); the other texts are the keys the report borrows from the results dialog's
/// charts. A text with arguments has Qt's placeholders %1, %2, ... where Java's has %s or %d;
/// the models fill it with MonteCarloChartText::fill().
struct MonteCarloReportChartTexts
{
    /// monteCarloReport.landing.chartTitle; %1: the simulation's name
    std::string landingTitle{"Monte Carlo landing dispersion - %1"};
    /// monteCarloReport.metrics.chartTitle; %1: the metric's name
    std::string histogramTitle{"Monte Carlo histogram - %1"};
    /// monteCarloReport.metrics.boxPlotTitle; %1: the metric's name
    std::string boxPlotTitle{"Monte Carlo box plot - %1"};

    /// LandingDispersionResultsDlg.chart.subtitle; %1: the landing body, %2: the runs in which
    /// it landed, %3: the runs, %4: the seed
    std::string landingSubtitle{"%1 \xC2\xB7 %2 of %3 dispersed runs landed \xC2\xB7 seed %4"};
    /// LandingDispersionResultsDlg.chart.east; %1: the distance unit
    std::string eastAxis{"East displacement (%1)"};
    /// LandingDispersionResultsDlg.chart.north; %1: the distance unit
    std::string northAxis{"North displacement (%1)"};
    /// LandingDispersionResultsDlg.series.landings, .nominal, .mean, .pad, .oneSigma, .twoSigma
    /// and .threeSigma: the landing chart's legend, in this order
    std::array<std::string, LandingDispersionPlotModel::kSeriesCount> seriesNames{
        "Dispersed landings",
        "Nominal landing",
        "Mean landing",
        "Launch pad",
        "1\xCF\x83 covariance ellipse",
        "2\xCF\x83 covariance ellipse",
        "3\xCF\x83 covariance ellipse"};

    /// The metrics' names by ordinal() (MonteCarloChartText::metricLabelKey())
    std::array<std::string, kMonteCarloMetricCount> metricLabels{
        MonteCarloChartText::englishMetricLabels()};
    /// LandingDispersionResultsDlg.metrics.subtitle; %1: the flight branch, %2: the runs with a
    /// value, %3: the runs, %4: the seed
    std::string metricSubtitle{"%1 \xC2\xB7 %2 of %3 dispersed runs valid \xC2\xB7 seed %4"};
    /// LandingDispersionResultsDlg.metrics.frequency: the histogram's count axis
    std::string frequency{"Runs"};
    /// LandingDispersionResultsDlg.metrics.nominal and .mean: the legend of a metric's charts
    std::string nominal{"Nominal"};
    std::string mean{"Mean"};
    /// LandingDispersionResultsDlg.metrics.noMetric: the title of a chart that cannot be drawn,
    /// as its values overflow (MonteCarloMetricPlotModel::hasChart())
    std::string noMetric{"No flight metric available"};

    /// The landing chart's texts for its model.
    [[nodiscard]] LandingDispersionPlotModel::Texts landingTexts() const;
    /// A metric's charts' texts for their model (its tool tips' texts, which paper has none of,
    /// stay English).
    [[nodiscard]] MonteCarloMetricPlotModel::Texts metricTexts() const;
};

}  // namespace QtRocket
