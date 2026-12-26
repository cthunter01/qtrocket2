#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class RockSimExportContext;
class RockSimXmlWriter;
class TubeFinSet;

/// This class models an XML element for a RockSim TubeFinSet, <TubeFinSet> (OpenRocket's
/// file/rocksim/export/TubeFinSetDTO). After the base part's fields: OD and ID (the outer and
/// inner diameters of a tube, in mm), TubeCount (getFinCount()) and MaxTubesAllowed, which is
/// the tube count too: OpenRocket has no such limit, and Java's setTubeCount() sets both
/// (TubeFinSetDTO.java:98-101). The base part's RadialAngle is the set's getBaseRotation(), in
/// radians.
///
/// Differences from Java: the constructor takes the export's context (BasePartDto); Java's
/// constructor without a component and the bean accessors are not ported.
class TubeFinSetDto final : public BasePartDto
{
public:
    /// Copy constructor. Fully populates this instance with values taken from the OR
    /// TubeFinSet.
    TubeFinSetDto(const TubeFinSet& theORTubeFinSet, RockSimExportContext& context);

protected:
    /// "TubeFinSet".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The base part's fields, then OD, ID, TubeCount and MaxTubesAllowed.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    double m_od;
    double m_id;
    int    m_tubeCount;
    int    m_maxTubeCount;
};

}  // namespace QtRocket
