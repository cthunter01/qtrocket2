#include "QtRocket/file/rocksim/export/CustomFinSetDto.h"

#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/FinSetDto.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// The numbers of Java's convertFreeFormPoints(): x and y of each of @p points in mm, in the
/// reverse order, RockSim's.
[[nodiscard]] std::vector<double> pointNumbersOf(const std::vector<Coordinate>& points)
{
    std::vector<double> numbers;
    numbers.reserve(points.size() * 2);
    for (const Coordinate& point : std::views::reverse(points))
    {
        numbers.push_back(point.x * RockSimCommonConstants::kRockSimToOpenRocketLength);
        numbers.push_back(point.y * RockSimCommonConstants::kRockSimToOpenRocketLength);
    }
    return numbers;
}

/// The text of Java's convertFreeFormPoints() for @p numbers: "x,y|" for each point.
[[nodiscard]] std::string pointListOf(const std::vector<double>& numbers)
{
    std::string sb;
    bool        isX = true;
    for (const double number : numbers)
    {
        sb += Strings::javaDoubleToString(number);
        sb += isX ? ',' : '|';
        isX = !isX;
    }
    return sb;
}

}  // namespace

CustomFinSetDto::CustomFinSetDto(const FreeformFinSet& ec, RockSimExportContext& context)
  : FinSetDto(ec, context), m_points(pointNumbersOf(ec.getFinPoints()))
{
}

std::string_view CustomFinSetDto::elementName() const noexcept
{
    return RockSimCommonConstants::kCustomFinSet;
}

void CustomFinSetDto::writeFields(RockSimXmlWriter& writer) const
{
    FinSetDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kPointList, std::string_view{pointListOf(m_points)});
    writer.noteNumbers(m_points);
}

}  // namespace QtRocket
