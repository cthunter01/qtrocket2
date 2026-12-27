#include "QtRocket/file/rocksim/export/BulkheadDto.h"

#include "QtRocket/file/rocksim/export/CenteringRingDto.h"
#include "QtRocket/rocket/Bulkhead.h"

namespace QtRocket
{

BulkheadDto::BulkheadDto(const Bulkhead& theORBulkhead, RockSimExportContext& context)
  : CenteringRingDto(theORBulkhead, context)
{
    setUsageCode(UsageCode::BULKHEAD);
}

}  // namespace QtRocket
