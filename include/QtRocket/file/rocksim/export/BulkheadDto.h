#pragma once

#include "QtRocket/file/rocksim/export/CenteringRingDto.h"

namespace QtRocket
{

class Bulkhead;
class RockSimExportContext;

/// Conversion of an OR Bulkhead to a RockSim Bulkhead (OpenRocket's
/// file/rocksim/export/BulkheadDTO). Bulkheads are represented as Rings in RockSim:
/// CenteringRingDto's element <Ring> with the usage code of a bulkhead, 1.
class BulkheadDto final : public CenteringRingDto
{
public:
    /// Constructor: the ring of the bulkhead @p theORBulkhead.
    BulkheadDto(const Bulkhead& theORBulkhead, RockSimExportContext& context);
};

}  // namespace QtRocket
