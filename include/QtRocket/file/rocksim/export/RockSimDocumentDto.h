#pragma once

#include <optional>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/export/RockSimDesignDto.h"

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
/// The simulations are not ported yet: until they are, the list is either absent or the empty
/// element OpenRocket writes for a design without a simulation, which
/// setEmptySimulationResultsList() asks for. RockSimSaver refuses a document that has
/// simulations (RockSimExportContext::reportUnported("Simulation")).
class RockSimDocumentDto final
{
public:
    /// The file version every export has (Java: the final field version).
    static constexpr std::string_view kVersion = "4";

    /// A document without a design and without a simulation list.
    RockSimDocumentDto() = default;

    /// Sets the subordinate design.
    void setDesign(RockSimDesignDto theDesign) { m_design.emplace(std::move(theDesign)); }

    /// Gives the document a simulation list without a simulation: <SimulationResultsList/>
    /// (Java: setSimulationResultsList() of the list of a design without simulations).
    void setEmptySimulationResultsList() noexcept { m_hasSimulationResultsList = true; }

    /// Writes the document as the element <RockSimDocument>.
    void write(RockSimXmlWriter& writer) const;

private:
    std::optional<RockSimDesignDto> m_design;
    bool                            m_hasSimulationResultsList{false};
};

}  // namespace QtRocket
