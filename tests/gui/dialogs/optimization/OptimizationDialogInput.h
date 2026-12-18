#pragma once

// What a user does in the Rocket optimization dialog (GeneralOptimizationDialog) to set a case of
// the optimizer goldens up and start it (GoldenOptimizer.h), as the exits and the dialog's flight
// tests do it: each modifier's row of the tree brought into view by clicks on the expand indicators
// (from the top down: QTreeView::scrollTo() would expand the collapsed parents by itself), clicked
// and added with "<- Add"; the table's rows then show the golden's ranges and current values (its
// ranges are the dialog's defaults, which a user leaves as they are, and which a typed decimal
// would not give to the last bit: 2.54 cm typed is not 0.0254 m); the simulation, the parameter and
// the goal chosen in their combo boxes (each only when it shows another item); the sought value
// typed in a unit where Java's text of it reads back exactly; each stability limit ticked or
// unticked, its unit chosen (the caliber for a relative limit, a length unit for an absolute one)
// and its value typed when the field does not show it already; then "Start optimization" clicked
// and the run's worker heard (OptimizationTestSupport.h). Every input goes through
// exit/ScenarioInput.h, as a user's.

#include <string>

#include <gtest/gtest.h>

#include "dialogs/optimization/OptimizationTestSupport.h"
#include "goldens/GoldenOptimizer.h"

namespace QtRocket
{
class Simulation;
class SimulationModifier;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class GeneralOptimizationDialog;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// Adds @p wanted (a modifier of a golden case) to @p dialog's table as a user does: its row in
/// the tree brought into view, clicked, and "<- Add" clicked; what went wrong, or "".
[[nodiscard]] std::string addGoldenModifierAsAUser(
    const GeneralOptimizationDialog& dialog, const QtRocket::Test::GoldenOptimizerModifier& wanted);

/// Whether @p dialog's table holds the modifiers of @p golden in its order, each row with its
/// parameter text, unit group, range and current value (exactly: the golden's range is the
/// dialog's default and its current value the selected simulation's), the cells showing them in
/// the row's unit.
[[nodiscard]] testing::AssertionResult holdsTheGoldensModifiers(
    const GeneralOptimizationDialog& dialog, const QtRocket::Test::GoldenOptimizerCase& golden);

/// Sets @p golden up in @p dialog as a user does (see the top of the file): its modifiers added in
/// its order, the table then holding them (holdsTheGoldensModifiers()), its simulation, parameter
/// and goal chosen, its sought value typed and its stability required.
[[nodiscard]] testing::AssertionResult setUpTheGoldenCaseAsAUser(
    const GeneralOptimizationDialog& dialog, const QtRocket::Test::GoldenOptimizerCase& golden);

/// Clicks "Start optimization" of @p dialog as a user does and hears the run's worker into
/// @p record (hearOptimizationRun(), before the event loop turns); a failure when the click is
/// refused or makes no worker.
[[nodiscard]] testing::AssertionResult startTheRunAsAUser(const GeneralOptimizationDialog& dialog,
                                                          OptimizationRunRecord&           record);

/// The SI value of @p modifier in @p simulation (NaN, and a test failure, when it cannot be read).
[[nodiscard]] double modifierSIValueIn(const SimulationModifier& modifier,
                                       const Simulation&         simulation);

}  // namespace QtRocket::Gui::Test
