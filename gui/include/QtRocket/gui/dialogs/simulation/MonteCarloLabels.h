#pragma once

#include <QCoreApplication>
#include <QString>

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

namespace QtRocket::Gui
{

/// The shown names that OpenRocket's Monte Carlo screens share (swing
/// gui/simulation/MonteCarloLabels.java): the names of the metrics, of the uncertain parameters
/// and of the distributions, each tr() of the English text of its messages.properties key. The
/// setup dialog (LandingDispersionDialog) names its parameter rows and distributions with them,
/// the metrics panel and its chart their metrics (MonteCarloMetricPlot::metricLabel(), whose
/// tr() texts metric() hands on), and the printed Monte Carlo report all three (its texts,
/// dialogs/print/PrintedReportTexts::monteCarloReport()).
///
/// Java's metricKey() is the core's MonteCarloChartText::metricLabelKey(); its private
/// parameterKey() is the key each parameter() text is translated under (the //: comments).
class MonteCarloLabels final
{
    Q_DECLARE_TR_FUNCTIONS(MonteCarloLabels)

public:
    MonteCarloLabels() = delete;

    /// MonteCarloLabels.metric(): "Apogee", "Maximum velocity", "Maximum Mach number", "Maximum
    /// acceleration", "Time to apogee", "Flight time", "Landing velocity" (the texts of
    /// MonteCarloMetricPlot::metricLabel()).
    [[nodiscard]] static QString metric(MonteCarloMetric metric);

    /// MonteCarloLabels.parameter(): the name of @p parameter, LandingDispersionDlg.parameter.<key>
    /// ("Wind speed", "Wind direction", "Air density", "Guide tilt", "Guide azimuth", "Total mass",
    /// "Axial CG", "Axial drag", "Normal force and moments", "Motor thrust", "Ignition timing",
    /// "Recovery drag area", "Deployment timing").
    [[nodiscard]] static QString parameter(MonteCarloParameter parameter);

    /// MonteCarloLabels.distribution(): LandingDispersionDlg.distribution.<key>, "Normal (1
    /// sigma)", "Uniform (plus-minus)" and "Log-normal (1 sigma of log)" with Java's sigma and
    /// plus-minus signs.
    [[nodiscard]] static QString distribution(MonteCarloDistribution distribution);
};

}  // namespace QtRocket::Gui
