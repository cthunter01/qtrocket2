#include "QtRocket/file/rocksim/export/LaunchLugDto.h"

#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/LaunchLug.h"

namespace QtRocket
{

LaunchLugDto::LaunchLugDto(const LaunchLug& theORLaunchLug, RockSimExportContext& context)
  : BasePartDto(theORLaunchLug, context),
    m_od(theORLaunchLug.getOuterRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_id(theORLaunchLug.getInnerRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius)
{
    setRadialAngle(theORLaunchLug.getAngleOffset());

    // clang-format off
    // OpenRocket bug (to be numbered): A launch lug of several instances is exported as one
    // clang-format on
    // Fixed by the warning: the file holds one lug, as Java writes it.
    if (theORLaunchLug.getInstanceCount() > 1)
    {
        context.warnings().add(RockSimExportContext::launchLugInstances(
            theORLaunchLug.getName(), theORLaunchLug.getInstanceCount()));
    }
}

std::string_view LaunchLugDto::elementName() const noexcept
{
    return RockSimCommonConstants::kLaunchLug;
}

void LaunchLugDto::writeFields(RockSimXmlWriter& writer) const
{
    BasePartDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kOd, m_od);
    writer.element(RockSimCommonConstants::kId, m_id);
}

}  // namespace QtRocket
