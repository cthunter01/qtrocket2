#pragma once

#include <optional>
#include <utility>

#include "QtRocket/file/rocksim/export/RocketDesignDto.h"

namespace QtRocket
{

class RockSimXmlWriter;

/// High-level placeholder element of a RockSim file, <DesignInformation> (OpenRocket's
/// file/rocksim/export/RockSimDesignDTO): it holds the one <RocketDesign>.
///
/// write() writes the element <RocketDesign> with the design, and nothing without one (Java's
/// null field); the element around it is RockSimDocumentDto's.
///
/// Differences from Java: the design is held by value; Java's getter, which nothing uses, is not
/// ported.
class RockSimDesignDto final
{
public:
    /// A placeholder without a design.
    RockSimDesignDto() = default;

    /// Sets the design.
    void setDesign(RocketDesignDto theDesign) { m_design.emplace(std::move(theDesign)); }

    /// Writes <RocketDesign> with the design's elements into the element that is open; nothing
    /// without a design.
    void write(RockSimXmlWriter& writer) const;

private:
    std::optional<RocketDesignDto> m_design;
};

}  // namespace QtRocket
