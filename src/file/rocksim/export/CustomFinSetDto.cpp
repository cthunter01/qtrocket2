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

/// Java: convertFreeFormPoints().
[[nodiscard]] std::string convertFreeFormPoints(const std::vector<Coordinate>& points)
{
    std::string sb;

    // Reverse the order for RockSim.
    for (const Coordinate& point : std::views::reverse(points))
    {
        sb += Strings::javaDoubleToString(point.x *
                                          RockSimCommonConstants::kRockSimToOpenRocketLength);
        sb += ',';
        sb += Strings::javaDoubleToString(point.y *
                                          RockSimCommonConstants::kRockSimToOpenRocketLength);
        sb += '|';
    }
    return sb;
}

}  // namespace

CustomFinSetDto::CustomFinSetDto(const FreeformFinSet& ec, RockSimExportContext& context)
  : FinSetDto(ec, context), m_pointList(convertFreeFormPoints(ec.getFinPoints()))
{
}

std::string_view CustomFinSetDto::elementName() const noexcept
{
    return RockSimCommonConstants::kCustomFinSet;
}

void CustomFinSetDto::writeFields(RockSimXmlWriter& writer) const
{
    FinSetDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kPointList, std::string_view{m_pointList});
}

}  // namespace QtRocket
