#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class RockSimExportContext;
class RockSimXmlWriter;
class Streamer;

// The defect of OpenRocket's RockSim export that StreamerDto fixes, by its marker until it has a
// number (the marker stays on one line):
// clang-format off
// OpenRocket bug (to be numbered): A streamer's Len is its packed length, not its strip's
// clang-format on

/// This class models a RockSim XML element for a streamer, <Streamer> (OpenRocket's
/// file/rocksim/export/StreamerDTO). After the base part's fields: Width (getStripWidth(), in mm)
/// and DragCoefficient (getCD()).
///
/// The streamer registers its serial number with the export's context
/// (RockSimExportContext::registerRecoveryDevice()), from which a simulation's deployment events
/// name it.
///
/// The defect named above this comment (fixed): Java leaves Len as the base part has it, the
/// packed length of the streamer in the rocket (RocketComponent.getLength()), which the import,
/// OpenRocket's and QtRocket's, reads as the length of the strip: the strip, and with it the
/// streamer's area, mass and drag, are lost. Here Len is getStripLength(), in mm. Xb is still
/// that of the packed streamer (BasePartDto's rule for one placed by its middle uses
/// getLength()).
///
/// Differences from Java: the constructor takes the export's context, which is never null here
/// (BasePartDto); Java's constructors without one and the bean accessors are not ported.
class StreamerDto final : public BasePartDto
{
public:
    /// Copy constructor. This constructor fully populates this instance with values taken from
    /// the OR component.
    StreamerDto(const Streamer& theORStreamer, RockSimExportContext& context);

protected:
    /// "Streamer".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The base part's fields, then Width and DragCoefficient.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    double m_width;
    double m_dragCoefficient;
};

}  // namespace QtRocket
