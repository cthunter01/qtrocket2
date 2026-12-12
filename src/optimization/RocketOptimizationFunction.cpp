#include "QtRocket/optimization/RocketOptimizationFunction.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <stop_token>
#include <utility>
#include <vector>

#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/OptimizationGoal.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/RocketOptimizationListener.h"
#include "QtRocket/optimization/SimulationBasedParameter.h"
#include "QtRocket/optimization/SimulationDomain.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/unit/Value.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

// ------------------------------------------------------------------------------ PreparedPoint

RocketOptimizationFunction::PreparedPoint::PreparedPoint(OptimizationPoint           point,
                                                         std::unique_ptr<Simulation> simulation,
                                                         SimulationDomain::Distance  domainDistance)
  : m_point(std::move(point)), m_simulation(std::move(simulation)), m_domainDistance(domainDistance)
{
}

RocketOptimizationFunction::PreparedPoint::PreparedPoint(PreparedPoint&&) noexcept = default;

RocketOptimizationFunction::PreparedPoint& RocketOptimizationFunction::PreparedPoint::operator=(
    PreparedPoint&&) noexcept = default;

RocketOptimizationFunction::PreparedPoint::~PreparedPoint() = default;

bool RocketOptimizationFunction::PreparedPoint::isInDomain() const noexcept
{
    // Java: !(distance > 0 || Double.isNaN(distance)), which is distance <= 0.
    return m_domainDistance.distance <= 0;
}

// ------------------------------------------------------------------------------ the function

RocketOptimizationFunction::RocketOptimizationFunction(
    const Simulation& baseSimulation, std::shared_ptr<const OptimizableParameter> parameter,
    std::shared_ptr<const OptimizationGoal> goal, std::shared_ptr<const SimulationDomain> domain,
    std::vector<std::shared_ptr<const SimulationModifier>> modifiers)
  : m_baseSimulation(&baseSimulation),
    m_parameter(std::move(parameter)),
    m_goal(std::move(goal)),
    m_domain(std::move(domain)),
    m_modifiers(std::move(modifiers))
{
    if (m_modifiers.empty())
    {
        bug("No SimulationModifiers specified");
    }
    if (m_parameter == nullptr || m_goal == nullptr || m_domain == nullptr ||
        std::ranges::any_of(m_modifiers, [](const auto& modifier) { return modifier == nullptr; }))
    {
        bug("A rocket optimization function needs a parameter, a goal, a domain and modifiers");
    }
    m_simulationBased = dynamic_cast<const SimulationBasedParameter*>(m_parameter.get());
}

RocketOptimizationFunction::~RocketOptimizationFunction() = default;

Result<double> RocketOptimizationFunction::evaluate(const OptimizationPoint& point,
                                                    const std::stop_token&   stopToken)
{
    const Result<PreparedPoint> prepared = prepare(point);
    if (!prepared.has_value())
    {
        return std::unexpected(prepared.error());
    }
    if (!prepared->needsFlight())
    {
        return finish(*prepared);
    }
    SimulationRun run(prepared->simulation());
    run.run(stopToken, flightListeners());
    return finish(*prepared, run);
}

Result<RocketOptimizationFunction::PreparedPoint> RocketOptimizationFunction::prepare(
    const OptimizationPoint& point) const
{
    if (point.dim() != m_modifiers.size())
    {
        bug(std::format("Point has length {} while function has {} simulation modifiers",
                        point.dim(), m_modifiers.size()));
    }

    // Create the new simulation based on the point
    std::unique_ptr<Simulation> simulation = newSimulationInstance(*m_baseSimulation);
    QTROCKET_ASSERT(simulation != nullptr);

    for (std::size_t i = 0; i < m_modifiers.size(); i++)
    {
        const Result<void> modified = m_modifiers[i]->modify(*simulation, point.get(i));
        if (!modified.has_value())
        {
            return std::unexpected(modified.error());
        }
    }

    // Check whether the point is within the simulation domain
    const SimulationDomain::Distance distance = m_domain->getDistanceToDomain(*simulation);
    PreparedPoint                    prepared(point, std::move(simulation), distance);
    if (!prepared.isInDomain())
    {
        return prepared;
    }

    if (m_simulationBased != nullptr)
    {
        prepared.m_needsFlight = true;
        return prepared;
    }

    // A parameter without a flight (the stability): its value at once.
    const Result<double> value = m_parameter->computeValue(prepared.simulation(), {});
    if (!value.has_value())
    {
        return std::unexpected(value.error());
    }
    prepared.m_parameterValue = *value;
    return prepared;
}

Result<double> RocketOptimizationFunction::finish(const PreparedPoint& prepared) const
{
    if (prepared.needsFlight())
    {
        bug("The prepared point needs a flight");
    }
    if (!prepared.isInDomain())
    {
        return finishOutsideDomain(prepared);
    }
    QTROCKET_ASSERT(prepared.parameterValue().has_value());
    return finishInDomain(prepared, *prepared.parameterValue());
}

Result<double> RocketOptimizationFunction::finish(const PreparedPoint& prepared,
                                                  const SimulationRun& run) const
{
    if (!prepared.needsFlight())
    {
        bug("The prepared point needs no flight");
    }
    QTROCKET_ASSERT(m_simulationBased != nullptr);
    const Result<double> value = m_simulationBased->resultOf(run);
    if (!value.has_value())
    {
        return std::unexpected(value.error());
    }
    return finishInDomain(prepared, *value);
}

std::vector<std::shared_ptr<SimulationListener>> RocketOptimizationFunction::flightListeners() const
{
    if (m_simulationBased == nullptr)
    {
        bug("The optimization parameter needs no flight");
    }
    return m_simulationBased->simulationListeners();
}

Result<double> RocketOptimizationFunction::finishOutsideDomain(const PreparedPoint& prepared) const
{
    const double       distance  = prepared.domainDistance().distance;
    const double       goalValue = std::isnan(distance) ? std::numeric_limits<double>::max()
                                                        : (distance + 1) * kOutsideDomainScale;
    const Result<void> fired     = fireEvent(prepared, std::nullopt, goalValue);
    if (!fired.has_value())
    {
        return std::unexpected(fired.error());
    }
    return goalValue;
}

Result<double> RocketOptimizationFunction::finishInDomain(const PreparedPoint& prepared,
                                                          double               parameterValue) const
{
    // Compute the optimization value
    double goalValue = m_goal->getMinimizationParameter(parameterValue);
    if (std::isnan(goalValue))
    {
        goalValue = std::numeric_limits<double>::max();
    }

    const Value value(parameterValue, unitGroup(m_parameter->getUnitGroup()).getDefaultUnit());
    const Result<void> fired = fireEvent(prepared, value, goalValue);
    if (!fired.has_value())
    {
        return std::unexpected(fired.error());
    }
    return goalValue;
}

Result<void> RocketOptimizationFunction::fireEvent(const PreparedPoint&        prepared,
                                                   const std::optional<Value>& parameterValue,
                                                   double                      goalValue) const
{
    if (m_listeners.empty())
    {
        return {};
    }

    std::vector<Value> values;
    values.reserve(m_modifiers.size());
    for (const std::shared_ptr<const SimulationModifier>& modifier : m_modifiers)
    {
        const Result<double> value = modifier->getCurrentSIValue(prepared.simulation());
        if (!value.has_value())
        {
            return std::unexpected(value.error());
        }
        values.emplace_back(*value, unitGroup(modifier->getUnitGroup()).getDefaultUnit());
    }

    const FunctionEvaluationData data{.point           = prepared.point(),
                                      .state           = std::move(values),
                                      .domainReference = prepared.domainDistance().reference,
                                      .parameterValue  = parameterValue,
                                      .goalValue       = goalValue};
    // A copy: a listener may remove itself.
    const std::vector<RocketOptimizationListener*> listeners = m_listeners;
    for (RocketOptimizationListener* const listener : listeners)
    {
        listener->evaluated(data);
    }
    return {};
}

void RocketOptimizationFunction::addRocketOptimizationListener(RocketOptimizationListener& listener)
{
    m_listeners.push_back(&listener);
}

void RocketOptimizationFunction::removeRocketOptimizationListener(
    const RocketOptimizationListener& listener)
{
    const auto found = std::ranges::find(m_listeners, &listener);
    if (found != m_listeners.end())
    {
        m_listeners.erase(found);
    }
}

std::unique_ptr<Simulation> RocketOptimizationFunction::newSimulationInstance(
    const Simulation& simulation) const
{
    return simulation.duplicateForIndependentSimulation();
}

}  // namespace QtRocket
