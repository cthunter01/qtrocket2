#pragma once

#include <vector>

#include "QtRocket/file/rocksim/export/SimulationResultsDto.h"

namespace QtRocket
{

class OpenRocketDocument;
class RockSimExportContext;
class RockSimXmlWriter;

/// The simulations of a RockSim file, the content of <SimulationResultsList> (OpenRocket's
/// file/rocksim/export/SimulationResultsListDTO): one <SimulationResults> for each simulation of
/// the document, in the document's order (SimulationResultsListDTO.java:35-39). A document
/// without a simulation gives an empty list, which the file holds as an empty element.
///
/// The records are made from the document itself, after the design's parts, with the context
/// those parts filled (RockSimSaver.java:110): see SimulationResultsDto.
///
/// write() writes the records alone: the element around them is its owner's (RockSimDocumentDto).
///
/// Differences from Java: the records are held by value, and the list is read only (Java's
/// getSimulations() hands out the list itself).
class SimulationResultsListDto final
{
public:
    /// A list without a record (Java: the constructor required by JAXB).
    SimulationResultsListDto() = default;

    /// The records of the simulations of @p document, in their order; @p context gives the
    /// serial numbers of the design's parts and takes the warnings.
    SimulationResultsListDto(const OpenRocketDocument& document, RockSimExportContext& context);

    [[nodiscard]] const std::vector<SimulationResultsDto>& getSimulationResults() const noexcept
    {
        return m_simulationResults;
    }

    /// Writes one <SimulationResults> for each record, in their order, into the element that is
    /// open.
    void write(RockSimXmlWriter& writer) const;

private:
    std::vector<SimulationResultsDto> m_simulationResults;
};

}  // namespace QtRocket
