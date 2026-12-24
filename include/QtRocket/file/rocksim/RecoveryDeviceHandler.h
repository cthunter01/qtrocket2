#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/RockSimDensityType.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;

/// The base of the handlers of RockSim's recovery devices, parachutes and streamers (OpenRocket's
/// file/rocksim/importt/RecoveryDeviceHandler<C>). RockSim takes any material for a recovery
/// device, a bulk one too, and sometimes gives a density of 0, so the density of the device's
/// surface material is computed here its own way (computeDensity()).
///
/// closeElement() reads, after PositionDependentHandler's elements, in RockSim's units
/// (RecoveryDeviceHandler.java:47-62):
/// - <Thickness>, millimetres: the thickness, used for a bulk density only;
/// - <CalcMass>, grams: the mass RockSim computed, no less than 0, used when the density is 0.
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning.
///
/// computeDensity() (RecoveryDeviceHandler.java:74-105), for a density @c raw of RockSim:
/// - above 0: a surface or a line density is taken as a surface one (raw / 0.1: RockSim ignores
///   the thickness of a line density and treats it as a surface one); a bulk density times the
///   thickness, so that the area times it gives RockSim's mass;
/// - 0 or less (RockSim sometimes gives 0 where it should not): the computed mass over the
///   device's area (RecoveryDevice::getArea()), times the thickness for a bulk density.
/// The material type of a recovery device is Material::Type::SURFACE.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 179: a device of no area (a streamer whose width or length is 0) with a
///   density of 0 has the density 0 / 0, a NaN, and so has the mass of the device and of the
///   rocket. Here a density that is not a finite number (that NaN; also a quotient or product
///   beyond the range of a double, which decision L3 of the .ork loader keeps out of a
///   simulation) is 0, and endHandler() warns with LoaderWarnings::rockSimDensityNotComputable().
/// - The numbers are read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader). OpenRocket stores them.
class RecoveryDeviceHandler : public PositionDependentHandler
{
public:
    /// Reads <Thickness> and <CalcMass> after PositionDependentHandler's elements (see the class
    /// comment); fails only as PositionDependentHandler does.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// PositionDependentHandler's, then the warning of a density that could not be computed
    /// (OpenRocket bug 179; see the class comment). Never fails.
    [[nodiscard]] Result<void> endHandler(std::string_view element, const Attributes& attributes,
                                          std::string_view content, WarningSet& warnings) override;

    /// The density of the device's surface material for the RockSim density @p rawDensity of the
    /// type @p type (see the class comment).
    [[nodiscard]] double computeDensity(RockSimDensityType type, double rawDensity) override;

    /// The recovery device this handler makes (Java: getComponent()).
    [[nodiscard]] RecoveryDevice& getComponent() override = 0;

    /// Material::Type::SURFACE.
    [[nodiscard]] Material::Type getMaterialType() const override;

protected:
    /// A handler of a recovery device at the depth @p depth of a file loaded with @p context (see
    /// BaseHandler).
    RecoveryDeviceHandler(const DocumentLoadingContext& context, int depth);

private:
    /// Reads @p element, whose text is @p content, if it is one of this class's; false when its
    /// number cannot be read (Java: the NumberFormatException).
    [[nodiscard]] bool closeRecoveryDeviceElement(std::string_view element,
                                                  std::string_view content);

    /// The thickness, metres. Not used by every component, and some component handlers may parse
    /// it for their own purposes.
    double m_thickness{0.0};
    /// The mass RockSim computed, kilograms. Used only when not overridden and when RockSim says
    /// density == 0 (a RockSim bug).
    double m_calcMass{0.0};
    /// Whether the last computeDensity() found no finite density (OpenRocket bug 179), for
    /// endHandler()'s warning.
    bool m_densityNotComputable{false};
};

}  // namespace QtRocket
