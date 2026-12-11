#include "QtRocket/componentanalysis/CADomainDataType.h"

#include <array>
#include <span>
#include <string>
#include <utility>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADataTypeGroup.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{

CADomainDataType::CADomainDataType(Passkey passkey, CADataTypeId id, std::string name,
                                   std::string typeDisplayKey, std::string symbol,
                                   UnitGroupId units, double min, double max, double delta,
                                   double minDelta, int typePriority)
  : CADataType(passkey, id, std::move(name), std::move(typeDisplayKey), std::move(symbol), units,
               CADataTypeGroup::DOMAIN_PARAMETER, typePriority),
    m_min(min),
    m_max(max),
    m_delta(delta),
    m_minDelta(minDelta)
{
}

const CADomainDataType& CADomainDataType::get(CADataTypeId id)
{
    const CADomainDataType* const type = CADataType::get(id).asDomainType();
    if (type == nullptr)
    {
        bug("Not a component analysis domain type: " + CADataType::get(id).getName());
    }
    return *type;
}

std::span<const CADomainDataType* const> CADomainDataType::allDomainTypes()
{
    static const std::array<const CADomainDataType*, 4> kAllDomainTypes{
        &get(CADataTypeId::WIND_DIRECTION),
        &get(CADataTypeId::MACH),
        &get(CADataTypeId::AOA),
        &get(CADataTypeId::ROLL_RATE),
    };
    return kAllDomainTypes;
}

}  // namespace QtRocket
