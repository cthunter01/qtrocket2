#include "QtRocket/plot/MonteCarloChartText.h"

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"

namespace QtRocket
{

std::string_view MonteCarloChartText::metricLabelKey(MonteCarloMetric metric) noexcept
{
    switch (metric)
    {
        case MonteCarloMetric::APOGEE_ALTITUDE:
            return "simpanel.col.Apogee";
        case MonteCarloMetric::MAXIMUM_VELOCITY:
            return "MaximumVelocityParameter.name";
        case MonteCarloMetric::MAXIMUM_MACH:
            return "LandingDispersionResultsDlg.metric.maximum_mach";
        case MonteCarloMetric::MAXIMUM_ACCELERATION:
            return "MaximumAccelerationParameter.name";
        case MonteCarloMetric::TIME_TO_APOGEE:
            return "simpanel.col.Timetoapogee";
        case MonteCarloMetric::FLIGHT_TIME:
            return "simpanel.col.Flighttime";
        case MonteCarloMetric::LANDING_VELOCITY:
            return "LandingDispersionResultsDlg.metric.landing_velocity";
    }
    return {};
}

std::string_view MonteCarloChartText::englishMetricLabel(MonteCarloMetric metric) noexcept
{
    switch (metric)
    {
        case MonteCarloMetric::APOGEE_ALTITUDE:
            return "Apogee";
        case MonteCarloMetric::MAXIMUM_VELOCITY:
            return "Maximum velocity";
        case MonteCarloMetric::MAXIMUM_MACH:
            return "Maximum Mach number";
        case MonteCarloMetric::MAXIMUM_ACCELERATION:
            return "Maximum acceleration";
        case MonteCarloMetric::TIME_TO_APOGEE:
            return "Time to apogee";
        case MonteCarloMetric::FLIGHT_TIME:
            return "Flight time";
        case MonteCarloMetric::LANDING_VELOCITY:
            return "Landing velocity";
    }
    return {};
}

std::array<std::string, kMonteCarloMetricCount> MonteCarloChartText::englishMetricLabels()
{
    std::array<std::string, kMonteCarloMetricCount> labels;
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        labels.at(ordinal(metric)) = std::string(englishMetricLabel(metric));
    }
    return labels;
}

std::string MonteCarloChartText::fill(std::string_view                  textTemplate,
                                      std::span<const std::string_view> arguments)
{
    const auto  isDigit = [](char c) { return c >= '0' && c <= '9'; };
    std::string text;
    text.reserve(textTemplate.size());
    std::size_t index = 0;
    while (index < textTemplate.size())
    {
        const char c = textTemplate[index];
        if (c != '%' || index + 1 >= textTemplate.size() || !isDigit(textTemplate[index + 1]))
        {
            text.push_back(c);
            ++index;
            continue;
        }
        // Qt reads one or two digits after the '%'.
        std::size_t digits = 1;
        int         number = textTemplate[index + 1] - '0';
        if (index + 2 < textTemplate.size() && isDigit(textTemplate[index + 2]))
        {
            digits = 2;
            number = (number * 10) + (textTemplate[index + 2] - '0');
        }
        if (number >= 1 && static_cast<std::size_t>(number) <= arguments.size())
        {
            text.append(arguments[static_cast<std::size_t>(number) - 1]);
        }
        else
        {
            text.append(textTemplate.substr(index, digits + 1));
        }
        index += digits + 1;
    }
    return text;
}

}  // namespace QtRocket
