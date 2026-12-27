#pragma once

#include "QtRocket/file/rocksim/export/CenteringRingDto.h"

namespace QtRocket
{

class EngineBlock;
class RockSimExportContext;

/// Models a RockSim XML element for an EngineBlock (OpenRocket's
/// file/rocksim/export/EngineBlockDTO). EngineBlocks in RockSim are treated as rings with a
/// special usage code: CenteringRingDto's element <Ring> with the usage code 2.
///
/// Differences from Java: CenteringRingDto's alone (the constructor takes the export's context,
/// which gives the serial number).
class EngineBlockDto final : public CenteringRingDto
{
public:
    /// Copy constructor: the ring of the engine block @p theOREngineBlock.
    EngineBlockDto(const EngineBlock& theOREngineBlock, RockSimExportContext& context);
};

}  // namespace QtRocket
