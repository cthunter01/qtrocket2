#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class RadiusRingComponent;
class RockSimExportContext;
class RockSimXmlWriter;
class ThicknessRingComponent;

/// Centering ring conversion from OR to RockSim (OpenRocket's
/// file/rocksim/export/CenteringRingDTO): the RockSim XML element <Ring>, which stands for a
/// centering ring and, with another usage code, for a bulkhead, an engine block and a tube
/// coupler (BulkheadDto, EngineBlockDto, TubeCouplerDto). After the base part's fields: OD and ID
/// (the outer and inner diameters, in mm), UsageCode and AutoSize (always 0).
///
/// Differences from Java: the constructors take the export's context (BasePartDto); Java's
/// constructor without a component and the getters are not ported (BasePartDto's rule).
class CenteringRingDto : public BasePartDto
{
public:
    /// What a RockSim ring is used as, the value of <UsageCode> (Java: the enum UsageCode and its
    /// field ordinal). RockSim's sleeve has no counterpart in a design.
    enum class UsageCode
    {
        CENTERING_RING = 0,
        BULKHEAD       = 1,
        ENGINE_BLOCK   = 2,
        SLEEVE         = 3,
        TUBE_COUPLER   = 4,
    };

    /// Copy constructor: the ring of the centering ring or bulkhead @p theORRadiusRing, with the
    /// usage code of a centering ring.
    CenteringRingDto(const RadiusRingComponent& theORRadiusRing, RockSimExportContext& context);

    /// Copy constructor: the ring of the engine block or tube coupler @p theORThicknessRing, with
    /// the usage code of a centering ring.
    CenteringRingDto(const ThicknessRingComponent& theORThicknessRing,
                     RockSimExportContext&         context);

protected:
    /// Sets the usage code.
    void setUsageCode(UsageCode theUsageCode) noexcept;

    /// "Ring".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The base part's fields, then OD, ID, UsageCode and AutoSize.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    double m_od{0.0};
    double m_id{0.0};
    int    m_usageCode{static_cast<int>(UsageCode::CENTERING_RING)};
    int    m_autoSize{0};
};

}  // namespace QtRocket
