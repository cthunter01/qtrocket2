#pragma once

// Comparisons for the calipers' snap targets (figure/CaliperSnapTarget.h): a target's type,
// orientation, description and coordinates, exactly or within a tolerance (for coordinates that
// went through sin, cos or atan2, whose last bits differ between Java and the C libraries).
// Test-only.

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Uuid.h"
#include "figure/FigureTestSupport.h"

namespace QtRocket::Test
{

/// Whether every coordinate of @p actual is within @p tolerance of @p expected's
/// (figureValueNear(): relative to max(1, |expected|); 0 asks for equality).
[[nodiscard]] inline bool coordinateNear(const Coordinate& actual, const Coordinate& expected,
                                         double tolerance)
{
    return figureValueNear(actual.x, expected.x, tolerance) &&
           figureValueNear(actual.y, expected.y, tolerance) &&
           figureValueNear(actual.z, expected.z, tolerance);
}

/// Success when @p target is a POINT target of @p orientation described as @p description at
/// @p position (within @p tolerance), else a failure that prints the target.
[[nodiscard]] inline ::testing::AssertionResult isSnapPoint(const CaliperSnapTarget& target,
                                                            CaliperMode              orientation,
                                                            std::string_view         description,
                                                            const Coordinate&        position,
                                                            double                   tolerance = 0)
{
    if (target.getType() == CaliperSnapTarget::SnapType::POINT &&
        target.getOrientation() == orientation && target.getDescription() == description &&
        coordinateNear(target.getPosition(), position, tolerance))
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << target.toString() << ", expected POINT " << caliperModeName(orientation) << " ["
           << description << "] " << position;
}

/// Success when @p target is a LINE target of @p orientation described as @p description from
/// @p start to @p end (within @p tolerance), else a failure that prints the target.
[[nodiscard]] inline ::testing::AssertionResult isSnapLine(
    const CaliperSnapTarget& target, CaliperMode orientation, std::string_view description,
    const Coordinate& start, const Coordinate& end, double tolerance = 0)
{
    const auto& lineStart = target.getLineStart();
    const auto& lineEnd   = target.getLineEnd();
    if (target.getType() == CaliperSnapTarget::SnapType::LINE &&
        target.getOrientation() == orientation && target.getDescription() == description &&
        lineStart.has_value() && lineEnd.has_value() &&
        coordinateNear(*lineStart, start, tolerance) && coordinateNear(*lineEnd, end, tolerance))
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << target.toString() << ", expected LINE " << caliperModeName(orientation) << " ["
           << description << "] " << start << "-" << end;
}

/// Each of @p targets as its component's id and its toString() (its coordinates exactly), in
/// order: two lists are equal when the targets are the same.
[[nodiscard]] inline std::vector<std::string> snapTargetLines(
    std::span<const CaliperSnapTarget> targets)
{
    std::vector<std::string> lines;
    lines.reserve(targets.size());
    for (const CaliperSnapTarget& target : targets)
    {
        lines.push_back(target.getComponentId().toString() + " " + target.toString());
    }
    return lines;
}

/// The descriptions of @p targets, in order.
[[nodiscard]] inline std::vector<std::string> snapDescriptions(
    std::span<const CaliperSnapTarget> targets)
{
    std::vector<std::string> descriptions;
    descriptions.reserve(targets.size());
    for (const CaliperSnapTarget& target : targets)
    {
        descriptions.push_back(target.getDescription());
    }
    return descriptions;
}

}  // namespace QtRocket::Test
