#pragma once

// The tables of DesignTabChecklistGolden (exit/DesignTabChecklist.h): what of OpenRocket's Design
// tab QtRocket leaves to a later milestone or out for good (kAbsent), shows otherwise by a decision
// or a fixed bug (kChanged), lacks though Milestone 5 should have it (kMilestoneFiveGaps, for the
// orchestrator's decision), where an entry's counterpart is found by its object name (kLocators),
// and whose text is not compared (kTextNotCompared). Each row names entries by the pattern of their
// ids (goldens/DesignTabPins.h; '*' any run of characters), and must match an entry of the
// inventory (unmatchedChecklistRows(), which
// DesignTabChecklistGolden.ChecksEverySurfaceOfTheInventoryOnce asks).

#include "exit/DesignTabChecklist.h"

namespace QtRocket::Gui::Test
{

/// The tables, over the static rows of DesignTabChecklistTables.cpp.
[[nodiscard]] ChecklistTables designTabChecklistTables();

}  // namespace QtRocket::Gui::Test
