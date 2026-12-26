#include "QtRocket/file/rocksim/export/EngineBlockDto.h"

#include "QtRocket/file/rocksim/export/CenteringRingDto.h"
#include "QtRocket/rocket/EngineBlock.h"

namespace QtRocket
{

EngineBlockDto::EngineBlockDto(const EngineBlock& theOREngineBlock, RockSimExportContext& context)
  : CenteringRingDto(theOREngineBlock, context)
{
    setUsageCode(UsageCode::ENGINE_BLOCK);
}

}  // namespace QtRocket
