#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/export/AbstractTransitionDto.h"

namespace QtRocket
{

class NoseCone;
class RockSimExportContext;
class RockSimXmlWriter;

/// The RockSim XML element of a nose cone, <NoseCone> (OpenRocket's
/// file/rocksim/export/NoseConeDTO): after the transition's fields, BaseDia (the aft diameter),
/// ShoulderLen and ShoulderOD (the aft shoulder's length and diameter), in mm.
///
/// A flipped nose cone (a tail cone) is not written as one: StageDto makes a TransitionDto of it.
///
/// Differences from Java: every constructor takes the export's context, which gives the serial
/// number (BasePartDto), so Java's constructors without one are not ported; of the bean
/// accessors only setBaseDia() is, which the port of RockSimDocumentDTOTest calls.
class NoseConeDto final : public AbstractTransitionDto
{
public:
    /// A nose cone with Java's defaults: no base diameter, no shoulder.
    explicit NoseConeDto(RockSimExportContext& context);

    /// Full copy constructor: fully populates this instance with values taken from the nose cone
    /// @p nc.
    NoseConeDto(NoseCone& nc, RockSimExportContext& context);

    /// Sets BaseDia, in RockSim's millimetres.
    void setBaseDia(double theBaseDia) noexcept { m_baseDia = theBaseDia; }

protected:
    /// "NoseCone".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The transition's fields, then BaseDia, ShoulderLen and ShoulderOD.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    double m_baseDia{0.0};
    double m_shoulderLen{0.0};
    double m_shoulderOD{0.0};
};

}  // namespace QtRocket
