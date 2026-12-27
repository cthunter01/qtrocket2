#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class LaunchLug;
class RockSimExportContext;
class RockSimXmlWriter;

// The defect of OpenRocket's RockSim export that LaunchLugDto answers with a save warning, by its
// marker until it has a number (the marker stays on one line):
// clang-format off
// OpenRocket bug (to be numbered): A launch lug of several instances is exported as one
// clang-format on

/// This class models an XML element for a RockSim LaunchLug, <LaunchLug> (OpenRocket's
/// file/rocksim/export/LaunchLugDTO). After the base part's fields: OD and ID (the outer and
/// inner diameters, in mm). The base part's RadialAngle is the lug's getAngleOffset(), in
/// radians.
///
/// The defect named above this comment: a launch lug of the design can be several lugs in a row
/// (getInstanceCount(), getInstanceSeparation()), and Java writes one, the first, without a word.
/// RockSim's lug has no instances; the file holds the one lug Java writes, and the export gives
/// the warning RockSimExportContext::launchLugInstances() for a lug of more than one instance.
///
/// Differences from Java: the constructor takes the export's context (BasePartDto), to which it
/// gives that warning; Java's constructor without a component and the bean accessors are not
/// ported.
class LaunchLugDto final : public BasePartDto
{
public:
    /// Copy constructor. Fully populates this instance with values taken from the OR LaunchLug.
    LaunchLugDto(const LaunchLug& theORLaunchLug, RockSimExportContext& context);

protected:
    /// "LaunchLug".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The base part's fields, then OD and ID.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    double m_od;
    double m_id;
};

}  // namespace QtRocket
