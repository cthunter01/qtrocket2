#pragma once

#include <string>
#include <string_view>

#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class Parachute;
class RockSimExportContext;
class RockSimXmlWriter;

/// The RockSim XML element of a parachute, <Parachute> (OpenRocket's
/// file/rocksim/export/ParachuteDTO). After the base part's fields: Dia (getDiameter(), in mm),
/// ShroudLineCount (getLineCount()), Thickness (always 0.0), ShroudLineLen (getLineLength(), in
/// mm), ChuteCount (always 1), ShroudLineMassPerMM (the line material's density times
/// kRockSimToOpenRocketLineDensity), ShroudLineMaterial (the line material's name without
/// RockSimCommonConstants::kMaterialPrefix) and DragCoefficient (getCD()).
///
/// The parachute registers its serial number with the export's context
/// (RockSimExportContext::registerRecoveryDevice()), from which a simulation's deployment events
/// name it.
///
/// Differences from Java: the constructor takes the export's context, which is never null here
/// (BasePartDto); Java's constructors without one and the bean accessors are not ported, but
/// for getShroudLineCount(), which RockSimSaver reads for the bound QtRocket's loader has on it.
class ParachuteDto final : public BasePartDto
{
public:
    /// Copy constructor. Fully populates this instance with values taken from the corresponding
    /// OR Parachute.
    ParachuteDto(const Parachute& theORParachute, RockSimExportContext& context);

    /// ShroudLineCount, the parachute's line count.
    [[nodiscard]] int getShroudLineCount() const noexcept { return m_shroudLineCount; }

protected:
    /// "Parachute".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The base part's fields, then Dia, ShroudLineCount, Thickness, ShroudLineLen, ChuteCount,
    /// ShroudLineMassPerMM, ShroudLineMaterial and DragCoefficient.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    // Java's fields, in their order (JAXB's order of the elements).
    double      m_dia;
    int         m_shroudLineCount;
    double      m_thickness{0.0};
    double      m_shroudLineLen;
    int         m_chuteCount{1};
    double      m_shroudLineMassPerMM;
    std::string m_shroudLineMaterial;
    double      m_dragCoefficient;
};

}  // namespace QtRocket
