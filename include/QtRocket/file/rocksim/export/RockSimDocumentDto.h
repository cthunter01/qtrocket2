#pragma once

#include <optional>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/export/RockSimDesignDto.h"
#include "QtRocket/file/rocksim/export/SimulationResultsListDto.h"

namespace QtRocket
{

class RockSimXmlWriter;

/// The top level RockSim document, <RockSimDocument> (OpenRocket's
/// file/rocksim/export/RockSimDocumentDTO): the file version "4", the design
/// (<DesignInformation>) and the simulations with their motor configurations
/// (<SimulationResultsList>).
///
/// A document made by hand has neither design nor list, and writes neither element (Java's null
/// fields; RockSimDocumentDTOTest.testDTO sets the design alone).
///
/// A list without a simulation is the empty element, <SimulationResultsList/>, which OpenRocket
/// writes for a design without a simulation.
///
/// Differences from Java: the design and the list are held by value; Java's getters, which
/// nothing uses, are not ported.
class RockSimDocumentDto final
{
public:
    /// The file version every export has (Java: the final field version).
    static constexpr std::string_view kVersion = "4";

    /// A document without a design and without a simulation list.
    RockSimDocumentDto() = default;

    /// Sets the subordinate design.
    void setDesign(RockSimDesignDto theDesign) { m_design.emplace(std::move(theDesign)); }

    /// Sets the document's simulations.
    void setSimulationResultsList(SimulationResultsListDto theSimulationResultsList)
    {
        m_simulationResultsList.emplace(std::move(theSimulationResultsList));
    }

    /// Writes the document as the element <RockSimDocument>.
    void write(RockSimXmlWriter& writer) const;

private:
    std::optional<RockSimDesignDto>         m_design;
    std::optional<SimulationResultsListDto> m_simulationResultsList;
};

}  // namespace QtRocket
