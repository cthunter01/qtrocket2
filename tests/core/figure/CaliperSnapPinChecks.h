#pragma once

// Comparisons of QtRocket's caliper snap targets and searches with the calipers' pins
// (CaliperSnapPins.h): the core's CaliperSnapGolden over CaliperSnapRegistry::figureSnapTargets(),
// and the GUI's caliper tests over the targets of their caliper manager. Each returns the
// mismatches as lines (none when everything matches: compare with noGoldenMismatches()).
// Test-only, Qt-free: QtRocket_test_support.

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "figure/CaliperSnapPins.h"

namespace QtRocket::Test
{

/// The tolerance of a target's coordinates, relative to max(1, |pinned|) (figureValueNear()): the
/// table rounds them to 15 significant digits, which alone takes up to half of it (5e-15
/// relatively, half a unit in the 15th digit), and the coordinates that went through sin, cos or
/// atan2 differ between Java and the C libraries in the last bits.
inline constexpr double kCaliperSnapCoordinateTolerance = 1e-14;

/// How far apart (in metres) two distances may be and still tie for a search (or one tie with
/// the search's tolerance): a search's answer may be another target than OpenRocket's when their
/// distances from the point differ by no more than the last bits of their coordinates. Two
/// distances that are exactly equal are no such tie: the first target in tree order must win
/// (U-M5-7 (10), Java's strict '<'), so a later answer is a mismatch.
inline constexpr double kCaliperSnapTieTolerance = 1e-12;

/// What of @p targets differs from the targets of @p block: their number, and for each target its
/// component (the tree index of its id in @p order; the rocket for the CG and CP), type,
/// orientation, description and coordinates (within kCaliperSnapCoordinateTolerance). Each line
/// begins with @p where.
[[nodiscard]] std::vector<std::string> caliperSnapTargetMismatches(
    std::span<const CaliperSnapTarget> targets, const CaliperSnapBlockPin& block,
    std::span<const RocketComponent* const> order, const std::string& where);

/// How an answer of a search compares with OpenRocket's (compareCaliperSnapAnswers()).
enum class CaliperSnapAnswer
{
    SAME,
    TIE,
    MISMATCH,
};

/// QtRocket's answer @p ours against OpenRocket's @p theirs (indices of @p targets, nullopt for
/// none found) of a search of @p targets at @p point (figure coordinates: CaliperSnapSearch::
/// viewPointCoordinate() of the model point) in @p view for calipers of @p mode: the snap mode's
/// search (2D) or, with @p oneDimensional, the drag's (the distance in the moved direction),
/// within @p tolerance metres. SAME when they are the same; TIE when both found a target and
/// their distances from the point differ by no more than kCaliperSnapTieTolerance but not
/// exactly 0 with ours the later one (an exact tie must go to the lower index), or when one found
/// none and the other's target is at the tolerance's edge; MISMATCH otherwise (also when
/// @p theirs is out of range). The rule of checkCaliperSnapSearches(), for answers found another
/// way (the GUI's caliper manager under the mouse).
[[nodiscard]] CaliperSnapAnswer compareCaliperSnapAnswers(
    std::span<const CaliperSnapTarget> targets, const Coordinate& point, FigureView view,
    CaliperMode mode, bool oneDimensional, double tolerance, std::optional<std::size_t> ours,
    std::optional<std::size_t> theirs);

/// What QtRocket's searches found at each target of @p block, in @p scenario, for the mode at
/// @p modeIndex of the block.
struct CaliperSnapSearchCheck
{
    /// The answers that differ from OpenRocket's beyond a tie, one line each.
    std::vector<std::string> mismatches;
    /// The answers that differ from OpenRocket's only by a tie (kCaliperSnapTieTolerance):
    /// another of two targets equally far from the point, or one at the search's tolerance.
    std::size_t ties{};
    /// The answers compared (two per target).
    std::size_t compared{};
};

/// CaliperSnapSearch::findNearestSnapTarget() at the model point under each target's anchor
/// pixel (CaliperSnapScenarioPin::modelPoint()) within kSnapPixelTolerance / the scenario's scale,
/// and findNearestSnapTargetForCaliper() for a caliper of the mode dragged to that point within
/// kShiftDragSnapPixelTolerance / the scale, over @p targets (QtRocket's list, which
/// caliperSnapTargetMismatches() compares with the block), against the pinned answers of
/// OpenRocket's CaliperManager over the same list. An answer that differs is a tie when both
/// targets are equally far from the point within kCaliperSnapTieTolerance (measured on
/// QtRocket's targets) but not exactly (an exact tie must go to the lower index, OpenRocket's:
/// QtRocket's answer of a later target exactly as far away is a mismatch), or when one search
/// found none and the other found a target at its tolerance; anything else is a mismatch, whose
/// line begins with @p where.
[[nodiscard]] CaliperSnapSearchCheck checkCaliperSnapSearches(
    std::span<const CaliperSnapTarget> targets, const CaliperSnapScenarioPin& scenario,
    const CaliperSnapBlockPin& block, std::size_t modeIndex, const std::string& where);

}  // namespace QtRocket::Test
