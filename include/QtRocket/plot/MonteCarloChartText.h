#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>

#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"

namespace QtRocket
{

/// What OpenRocket's Monte Carlo charts (Swing gui/simulation/MonteCarloMetricsPanel and
/// LandingDispersionResultsDialog) and the models of their data (MonteCarloMetricPlotModel,
/// LandingDispersionPlotModel) share of their texts, Qt-free:
/// - the names of the metrics: OpenRocket's MonteCarloLabels.metricKey(), the key of
///   messages.properties a metric is shown with (several are the simulation table's or the
///   optimizer's own names: "simpanel.col.Apogee", "MaximumVelocityParameter.name"), and its
///   English text (MonteCarloLabels.metric() in English), which the models take unless the GUI
///   gives them its own (their Texts' metricLabels, from the GUI's tr() of each key);
/// - fill(), which puts the arguments of a text into it as Qt's QString::arg() does, so that the
///   models build their titles and tool tips from the tr() texts the GUI gives them, written with
///   Qt's placeholders %1, %2, ... where messages.properties writes Java's %s, %1$s or %d.
///
/// The texts of the models are English (messages.properties' as OpenRocket 5f164fd0e has them)
/// unless the GUI gives others: the models take them as a struct of texts, as run 2's
/// CAPlotModel takes a translator, so that the GUI's texts stay tr() literals with their keys.
class MonteCarloChartText
{
public:
    /// MonteCarloLabels.metricKey(): the key of messages.properties @p metric is shown with
    /// ("simpanel.col.Apogee" for APOGEE_ALTITUDE, "LandingDispersionResultsDlg.metric." and the
    /// lower-case name for MAXIMUM_MACH and LANDING_VELOCITY).
    [[nodiscard]] static std::string_view metricLabelKey(MonteCarloMetric metric) noexcept;

    /// The English text of metricLabelKey(): "Apogee", "Maximum velocity", "Maximum Mach number",
    /// "Maximum acceleration", "Time to apogee", "Flight time", "Landing velocity".
    [[nodiscard]] static std::string_view englishMetricLabel(MonteCarloMetric metric) noexcept;

    /// The English texts of every metric, by ordinal().
    [[nodiscard]] static std::array<std::string, kMonteCarloMetricCount> englishMetricLabels();

    /// @p textTemplate with each placeholder %n (n from 1 to 99, one or two digits, as Qt reads
    /// them) replaced by arguments[n - 1], in one pass (an argument that holds "%2" stays as it
    /// is). A placeholder without an argument, and a '%' that starts none, are kept. For a text
    /// whose placeholders are %1 to %k without gaps, as every text of the models' is, this is
    /// QString::arg() of the k arguments.
    [[nodiscard]] static std::string fill(std::string_view                  textTemplate,
                                          std::span<const std::string_view> arguments);
};

}  // namespace QtRocket
