#include "QtRocket/file/rocksim/export/RockSimDocumentDto.h"

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"

namespace QtRocket
{

void RockSimDocumentDto::write(RockSimXmlWriter& writer) const
{
    writer.startElement(RockSimCommonConstants::kRockSimDocument);
    writer.element(RockSimCommonConstants::kFileVersion, kVersion);
    // A null object is no element (JAXB).
    if (m_design.has_value())
    {
        writer.startElement(RockSimCommonConstants::kDesignInformation);
        m_design->write(writer);
        writer.endElement();
    }
    if (m_simulationResultsList.has_value())
    {
        writer.startElement(RockSimCommonConstants::kSimulationResultsList);
        m_simulationResultsList->write(writer);
        writer.endElement();
    }
    writer.endElement();
}

}  // namespace QtRocket
