#include "QtRocket/file/rocksim/export/StreamerDto.h"

#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/Streamer.h"

namespace QtRocket
{

StreamerDto::StreamerDto(const Streamer& theORStreamer, RockSimExportContext& context)
  : BasePartDto(theORStreamer, context),
    m_width(theORStreamer.getStripWidth() * RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_dragCoefficient(theORStreamer.getCD())
{
    context.registerRecoveryDevice(theORStreamer.getId(), getSerialNumber());
    // clang-format off
    // OpenRocket bug (to be numbered): A streamer's Len is its packed length, not its strip's
    // clang-format on
    // Fixed: Len is the strip's length, as the import reads it (Java leaves the packed length).
    setLen(theORStreamer.getStripLength() * RockSimCommonConstants::kRockSimToOpenRocketLength);
}

std::string_view StreamerDto::elementName() const noexcept
{
    return RockSimCommonConstants::kStreamer;
}

void StreamerDto::writeFields(RockSimXmlWriter& writer) const
{
    BasePartDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kWidth, m_width);
    writer.element(RockSimCommonConstants::kDragCoefficient, m_dragCoefficient);
}

}  // namespace QtRocket
