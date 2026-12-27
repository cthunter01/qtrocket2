#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class MassObject;
class RockSimExportContext;
class RockSimXmlWriter;

// The defects of OpenRocket's RockSim export that MassObjectDto fixes, by their markers until
// they have numbers (each marker stays on one line):
// clang-format off
// OpenRocket bug (to be numbered): A mass object is exported without its LocationMode
// OpenRocket bug (to be numbered): A shock cord is exported as a plain mass object
// OpenRocket bug (to be numbered): The components inside a mass component are left out of the RockSim export without a word
// clang-format on

/// Class that models a RockSim MassObject (OpenRocket's file/rocksim/export/MassObjectDTO): the
/// RockSim XML element <MassObject> of a mass component or a shock cord. After the base part's
/// fields: TypeCode, 0 for a general mass object and 1 for a shock cord.
///
/// Of the base part's fields (MassObjectDTO.java:33-41): RadialAngle getRadialDirection(), in
/// radians, and RadialLoc getRadialPosition(), in mm; CalcMass 0.0 and CalcCG 0.0; KnownCG the
/// part's Xb and UseKnownCG 1 (RockSim's mass object is a point at its position; KnownMass is the
/// base part's, the component's mass).
///
/// The first defect named above this comment (fixed): Java leaves LocationMode at 0, the front
/// of the owning part, whatever the component's axial method, while its Xb follows that method
/// (BasePartDTO.java:134-151 sets the mode only for external, structural and recovery
/// components): a mass object placed from the bottom or absolutely, and every one inside a tube
/// coupler, comes back elsewhere. Here LocationMode is rockSimLocationModeToCode() of the axial
/// method, as for the other kinds.
///
/// The second (fixed): Java writes a shock cord as a general mass object, TypeCode 0, its Len the
/// packed length and no material, and it comes back a mass component. Here a ShockCord gets
/// TypeCode 1, Len its cord length (getCordLength(), in mm), Material the cord material's name
/// without RockSimCommonConstants::kMaterialPrefix, Density that material's density times
/// kRockSimToOpenRocketLineDensity and DensityType 2, a line's, which is what the import reads a
/// shock cord from.
///
/// The third (fixed by a warning): a mass component of the design admits every internal component
/// as a child (MassComponent::isCompatible()): a parachute, an inner tube with a motor, another
/// mass component. RockSim's mass object holds no parts, and Java writes the mass component alone
/// and never looks at its children (MassObjectDTO.java:33-41): neither they nor what they hold is
/// in the file. The file is Java's; the constructor gives the export's warnings
/// RockSimExportContext::componentLeftOut() for every component below the mass object, in
/// pre-order (by name: what the copies of a cluster or a pod set repeat is one warning). A motor
/// in there has the warning of its simulation too (SimulationResultsDto: its mount is not in the
/// file).
///
/// A parachute and a streamer are MassObjects of the design, with parts of their own
/// (ParachuteDto, StreamerDto): the chains test for them first.
///
/// Differences from Java: the constructor takes the export's context (BasePartDto), to which it
/// gives those warnings; Java's constructor without a component is not ported.
class MassObjectDto final : public BasePartDto
{
public:
    /// Typed copy constructor: the mass object of @p mo, without the components inside it, each
    /// of which gives a warning.
    MassObjectDto(const MassObject& mo, RockSimExportContext& context);

protected:
    /// "MassObject".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The base part's fields, then TypeCode.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    int m_typeCode{0};
};

}  // namespace QtRocket
