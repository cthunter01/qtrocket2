#include "QtRocket/file/rocksim/export/RockSimDesignDto.h"

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"

namespace QtRocket
{

void RockSimDesignDto::write(RockSimXmlWriter& writer) const
{
    // A null object is no element (JAXB).
    if (m_design.has_value())
    {
        writer.startElement(RockSimCommonConstants::kRocketDesign);
        m_design->write(writer);
        writer.endElement();
    }
}

}  // namespace QtRocket
