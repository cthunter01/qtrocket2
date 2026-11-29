#include "figure/CaliperSnapPinChecks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapSearch.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/Uuid.h"
#include "figure/CaliperSnapPins.h"
#include "figure/FigureTestSupport.h"

namespace QtRocket::Test
{

namespace
{

/// "(x,y,z)", the shortest round-trip text of each coordinate.
[[nodiscard]] std::string coordinateText(const Coordinate& c)
{
    return std::format("({},{},{})", c.x, c.y, c.z);
}

/// A pinned target as CaliperSnapTarget::toString() writes a target, with its component's index.
[[nodiscard]] std::string pinText(const CaliperSnapTargetPin& pin)
{
    std::string text =
        std::format("component {} {} {} [{}] {}", pin.treeIndex, pin.isLine() ? "LINE" : "POINT",
                    caliperModeName(pin.orientation), pin.description, coordinateText(pin.start));
    if (pin.end.has_value())
    {
        text += "-" + coordinateText(*pin.end);
    }
    return text;
}

/// The index of the component of id @p id in @p order, or nullopt.
[[nodiscard]] std::optional<std::size_t> treeIndexOf(const Uuid&                             id,
                                                     std::span<const RocketComponent* const> order)
{
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        if (order[i]->getId() == id)
        {
            return i;
        }
    }
    return std::nullopt;
}

[[nodiscard]] bool coordinatesNear(const Coordinate& actual, const Coordinate& pinned)
{
    return figureValueNear(actual.x, pinned.x, kCaliperSnapCoordinateTolerance) &&
           figureValueNear(actual.y, pinned.y, kCaliperSnapCoordinateTolerance) &&
           figureValueNear(actual.z, pinned.z, kCaliperSnapCoordinateTolerance);
}

/// Whether @p target is @p pin: the same component, type, orientation, description and
/// coordinates (within the tolerance).
[[nodiscard]] bool sameTarget(const CaliperSnapTarget& target, const CaliperSnapTargetPin& pin,
                              std::span<const RocketComponent* const> order)
{
    const bool isLine = target.getType() == CaliperSnapTarget::SnapType::LINE;
    if (treeIndexOf(target.getComponentId(), order) != pin.treeIndex || isLine != pin.isLine() ||
        target.getOrientation() != pin.orientation || target.getDescription() != pin.description)
    {
        return false;
    }
    if (!isLine)
    {
        return coordinatesNear(target.getPosition(), pin.start);
    }
    const std::optional<Coordinate>& start = target.getLineStart();
    const std::optional<Coordinate>& end   = target.getLineEnd();
    return start.has_value() && end.has_value() && pin.end.has_value() &&
           coordinatesNear(*start, pin.start) && coordinatesNear(*end, *pin.end);
}

using Answer = CaliperSnapAnswer;

/// A search over targets: the distance of target i from the point, and the search's tolerance.
class SearchDistances
{
public:
    SearchDistances(std::span<const CaliperSnapTarget> targets, const Coordinate& point,
                    FigureView view, CaliperMode mode, bool oneDimensional, double tolerance)
      : m_targets(targets),
        m_point(point),
        m_view(view),
        m_mode(mode),
        m_oneDimensional(oneDimensional),
        m_tolerance(tolerance)
    {
    }

    /// The search's distance of target @p i from the point.
    [[nodiscard]] double distance(std::size_t i) const
    {
        const CaliperSnapTarget& target = m_targets[i];
        return m_oneDimensional
                   ? CaliperSnapSearch::oneDimensionalDistance(target, m_point, m_mode, m_view)
                   : target.getDistanceToPoint(m_point, m_view);
    }

    /// @p ours against OpenRocket's @p theirs (nullopt: none found).
    [[nodiscard]] Answer compare(std::optional<std::size_t> ours,
                                 std::optional<std::size_t> theirs) const
    {
        if (ours == theirs)
        {
            return Answer::SAME;
        }
        if (theirs.has_value() && *theirs >= m_targets.size())
        {
            return Answer::MISMATCH;
        }
        if (ours.has_value() && theirs.has_value())
        {
            // An exact tie goes to the first target in tree order (U-M5-7 (10); Java's strict '<'
            // over the list the probe sorted into that order): a later one is a broken tie rule,
            // never a difference of the last bits. Measured on QtRocket's own targets, as the
            // search measures them, so a correct search never meets this.
            if (distance(*ours) == distance(*theirs) && *ours > *theirs)
            {
                return Answer::MISMATCH;
            }
            return std::abs(distance(*ours) - distance(*theirs)) <= kCaliperSnapTieTolerance
                       ? Answer::TIE
                       : Answer::MISMATCH;
        }
        // One of them found a target the other did not: a tie only at the tolerance's edge.
        const std::size_t found = ours.value_or(theirs.value_or(0));
        return std::abs(distance(found) - m_tolerance) <= kCaliperSnapTieTolerance
                   ? Answer::TIE
                   : Answer::MISMATCH;
    }

private:
    std::span<const CaliperSnapTarget> m_targets;
    Coordinate                         m_point;
    FigureView                         m_view;
    CaliperMode                        m_mode;
    bool                               m_oneDimensional;
    double                             m_tolerance;
};

[[nodiscard]] std::string answerText(std::optional<std::size_t> answer)
{
    return answer.has_value() ? std::to_string(*answer) : std::string{"none"};
}

/// Counts @p answer into @p check, with a line naming @p search when it is a mismatch.
void record(CaliperSnapSearchCheck& check, Answer answer, std::string_view where, std::size_t index,
            std::string_view search, std::optional<std::size_t> ours,
            std::optional<std::size_t> theirs)
{
    ++check.compared;
    if (answer == Answer::TIE)
    {
        ++check.ties;
    }
    else if (answer == Answer::MISMATCH)
    {
        check.mismatches.push_back(
            std::format("{}: at target {}, the {} search found {}, OpenRocket's {}", where, index,
                        search, answerText(ours), answerText(theirs)));
    }
}

}  // namespace

CaliperSnapAnswer compareCaliperSnapAnswers(std::span<const CaliperSnapTarget> targets,
                                            const Coordinate& point, FigureView view,
                                            CaliperMode mode, bool oneDimensional, double tolerance,
                                            std::optional<std::size_t> ours,
                                            std::optional<std::size_t> theirs)
{
    return SearchDistances(targets, point, view, mode, oneDimensional, tolerance)
        .compare(ours, theirs);
}

std::vector<std::string> caliperSnapTargetMismatches(std::span<const CaliperSnapTarget> targets,
                                                     const CaliperSnapBlockPin&         block,
                                                     std::span<const RocketComponent* const> order,
                                                     const std::string&                      where)
{
    std::vector<std::string> lines;
    if (targets.size() != block.targets.size())
    {
        lines.push_back(std::format("{}: {} targets, OpenRocket's {}", where, targets.size(),
                                    block.targets.size()));
    }
    const std::size_t count = std::min(targets.size(), block.targets.size());
    for (std::size_t i = 0; i < count; ++i)
    {
        const CaliperSnapTarget&    target = targets[i];
        const CaliperSnapTargetPin& pin    = block.targets[i];
        if (!sameTarget(target, pin, order))
        {
            const std::optional<std::size_t> component =
                treeIndexOf(target.getComponentId(), order);
            lines.push_back(std::format("{}: target {} is component {} {}, OpenRocket's {}", where,
                                        i, answerText(component), target.toString(), pinText(pin)));
        }
    }
    return lines;
}

CaliperSnapSearchCheck checkCaliperSnapSearches(std::span<const CaliperSnapTarget> targets,
                                                const CaliperSnapScenarioPin&      scenario,
                                                const CaliperSnapBlockPin&         block,
                                                std::size_t modeIndex, const std::string& where)
{
    CaliperSnapSearchCheck check;
    if (modeIndex >= block.modes.size())
    {
        check.mismatches.push_back(std::format("{}: the block has no mode {}", where, modeIndex));
        return check;
    }
    const CaliperMode mode          = block.modes[modeIndex];
    const double      snapTolerance = CaliperSnapSearch::kSnapPixelTolerance / scenario.scale;
    const double dragTolerance = CaliperSnapSearch::kShiftDragSnapPixelTolerance / scenario.scale;
    for (std::size_t i = 0; i < block.targets.size(); ++i)
    {
        const CaliperSnapTargetPin& pin   = block.targets[i];
        const Point2D               model = scenario.modelPoint(pin.pixel);
        const Coordinate point = CaliperSnapSearch::viewPointCoordinate(scenario.view, model);
        const CaliperSnapSearchPin& pinned = pin.searches.at(modeIndex);

        const std::optional<std::size_t> nearest = CaliperSnapSearch::findNearestSnapTarget(
            targets, model, scenario.view, mode, snapTolerance);
        const SearchDistances snap(targets, point, scenario.view, mode, false, snapTolerance);
        record(check, snap.compare(nearest, pinned.nearest), where, i, "snap mode's", nearest,
               pinned.nearest);

        const std::optional<std::size_t> drag = CaliperSnapSearch::findNearestSnapTargetForCaliper(
            targets, mode, model.x, model.y, scenario.view, dragTolerance);
        const SearchDistances dragged(targets, point, scenario.view, mode, true, dragTolerance);
        record(check, dragged.compare(drag, pinned.drag), where, i, "drag's", drag, pinned.drag);
    }
    return check;
}

}  // namespace QtRocket::Test
