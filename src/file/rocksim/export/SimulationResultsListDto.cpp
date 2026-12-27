#include "QtRocket/file/rocksim/export/SimulationResultsListDto.h"

#include <memory>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/SimulationResultsDto.h"
#include "QtRocket/simulation/Simulation.h"

namespace QtRocket
{

SimulationResultsListDto::SimulationResultsListDto(const OpenRocketDocument& document,
                                                   RockSimExportContext&     context)
{
    m_simulationResults.reserve(document.getSimulationCount());
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        m_simulationResults.emplace_back(*simulation, context);
    }
}

void SimulationResultsListDto::write(RockSimXmlWriter& writer) const
{
    for (const SimulationResultsDto& results : m_simulationResults)
    {
        writer.startElement(RockSimCommonConstants::kSimulationResults);
        results.write(writer);
        writer.endElement();
    }
}

}  // namespace QtRocket
