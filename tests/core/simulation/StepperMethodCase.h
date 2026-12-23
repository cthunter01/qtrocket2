#pragma once

// The parameter of the tests parameterised over the stepper methods (Java: @EnumSource(
// SimulationStepperMethod)). Test-only.
//
// ctest names a parameterised test by what GoogleTest prints for its parameter, and GoogleTest
// prints an enum of the core as its bytes ("4-byte object <00-00 00-00>"). A PrintTo() for the
// core's enum belongs beside the enum, in the core: one in the tests, seen by some of the files
// that print the enum and not by the others, would give GoogleTest's printer of the enum two
// definitions (the one-definition rule). So the tests take the method in a type of their own,
// which prints the method's name.

#include <array>
#include <ostream>
#include <tuple>

#include "QtRocket/simulation/SimulationStepperMethod.h"

namespace QtRocket::Test
{

/// A stepper method as the parameter of a test.
struct StepperMethodCase
{
    SimulationStepperMethod method;
};

/// What GoogleTest prints for a case, and so the end of the test's name in ctest: the method's
/// name, "RK4" or "RK6".
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
inline void PrintTo(const StepperMethodCase& stepperCase, std::ostream* out)
{
    *out << simulationStepperMethodName(stepperCase.method);
}

/// Every method (kAllSimulationStepperMethods, Java's values()) as a case, in declaration order.
inline constexpr std::array<StepperMethodCase, kAllSimulationStepperMethods.size()>
    kStepperMethodCases =
        std::apply([](auto... methods) { return std::array{StepperMethodCase{methods}...}; },
                   kAllSimulationStepperMethods);

}  // namespace QtRocket::Test
