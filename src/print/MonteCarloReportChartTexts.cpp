#include "QtRocket/print/MonteCarloReportChartTexts.h"

#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"

namespace QtRocket
{

LandingDispersionPlotModel::Texts MonteCarloReportChartTexts::landingTexts() const
{
    return {.title       = landingTitle,
            .subtitle    = landingSubtitle,
            .eastAxis    = eastAxis,
            .northAxis   = northAxis,
            .seriesNames = seriesNames};
}

MonteCarloMetricPlotModel::Texts MonteCarloReportChartTexts::metricTexts() const
{
    MonteCarloMetricPlotModel::Texts texts;
    texts.metricLabels   = metricLabels;
    texts.histogramTitle = histogramTitle;
    texts.boxPlotTitle   = boxPlotTitle;
    texts.noMetric       = noMetric;
    texts.frequency      = frequency;
    texts.subtitle       = metricSubtitle;
    texts.nominal        = nominal;
    texts.mean           = mean;
    return texts;
}

}  // namespace QtRocket
