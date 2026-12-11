#pragma once

// What the tests of the custom expressions share: the synthetic flight of the parity tables
// (CustomExpressionParityCases.h) as a flight data branch, the flight data types of a new
// document, and a simulation status whose conditions have a simulation (whose time step option
// a range samples at). Test-only.

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <span>
#include <vector>

#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "simulation/SimulationStatusSupport.h"
#include "simulation/customexpression/CustomExpressionParityCases.h"

namespace QtRocket::Test
{

/// The built-in types of the synthetic flight's columns, in the order of
/// kCustomExpressionSyntheticSymbols: time, altitude, mass, vertical and total velocity.
[[nodiscard]] inline std::array<const FlightDataType*, 5> syntheticFlightTypes()
{
    return {&FlightDataType::builtin(FlightDataTypeId::TYPE_TIME),
            &FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE),
            &FlightDataType::builtin(FlightDataTypeId::TYPE_MASS),
            &FlightDataType::builtin(FlightDataTypeId::TYPE_VELOCITY_Z),
            &FlightDataType::builtin(FlightDataTypeId::TYPE_VELOCITY_TOTAL)};
}

/// The synthetic flight (kCustomExpressionSyntheticFlight) as a flight data branch: a TIME
/// column, then each row added and its five values set in their order.
[[nodiscard]] inline std::shared_ptr<FlightDataBranch> syntheticFlightBranch()
{
    auto branch = std::make_shared<FlightDataBranch>(
        "synthetic", std::initializer_list<std::reference_wrapper<const FlightDataType>>{
                         FlightDataType::builtin(FlightDataTypeId::TYPE_TIME)});
    const std::array<const FlightDataType*, 5> types = syntheticFlightTypes();
    for (const std::array<std::uint64_t, 5>& row : kCustomExpressionSyntheticFlight)
    {
        branch->addPoint();
        for (std::size_t column = 0; column < types.size(); ++column)
        {
            branch->setValue(*types.at(column), std::bit_cast<double>(row.at(column)));
        }
    }
    return branch;
}

/// The flight data types of a new document (OpenRocketDocumentFactory::createNewRocket()): the
/// 71 built-in ones of FlightDataType::allTypes().
[[nodiscard]] inline std::vector<const FlightDataType*> newDocumentFlightDataTypes()
{
    const std::span<const FlightDataType* const> all = FlightDataType::allTypes();
    return {all.begin(), all.end()};
}

/// Whether @p actual is @p expected to the last bit, any NaN matching any NaN.
[[nodiscard]] inline bool sameDoubleBits(double expected, double actual) noexcept
{
    if (std::isnan(expected) || std::isnan(actual))
    {
        return std::isnan(expected) && std::isnan(actual);
    }
    return std::bit_cast<std::uint64_t>(expected) == std::bit_cast<std::uint64_t>(actual);
}

/// A simulation status (TestStatus: the Estes Alpha III on default conditions, with a branch of
/// its own) whose conditions' simulation has the time step option @p timeStep, as OpenRocket's
/// RangeExpressionTest sets one up.
struct CustomExpressionTestStatus
{
    TestStatus                  fixture;
    std::unique_ptr<Simulation> simulation;

    explicit CustomExpressionTestStatus(double timeStep)
      : simulation(std::make_unique<Simulation>(*fixture.alpha.rocket))
    {
        simulation->getOptions().setTimeStep(timeStep);
        fixture.conditions->setSimulation(simulation.get());
    }

    [[nodiscard]] SimulationStatus& status() noexcept { return fixture.status; }
};

}  // namespace QtRocket::Test
