#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/RecoveryDeviceHandler.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <Parachute> element of RockSim (OpenRocket's file/rocksim/importt/ParachuteHandler).
///
/// The constructor makes the parachute and attaches it to its parent when the parent takes one
/// (BaseHandler::attach(): Java's warning "info.openrocket.core.rocketcomponent.Parachute can
/// not be attached to <parent>, ignoring component." otherwise, and the loader's bounds). A
/// parachute that is not attached is the handler's, and dies with it.
///
/// closeElement() reads, after RecoveryDeviceHandler's elements (<Thickness>, <CalcMass>;
/// PositionDependentHandler's <Xb>, <LocationMode>), in RockSim's units
/// (ParachuteHandler.java:66-116):
/// - <Dia>, millimetres: the diameter, no less than 0. RockSim has no packed radius, so the
///   parachute's packed radius and length are approximated: 0.9 times the outer radius of a body
///   tube parent, 0.9 times the inner radius of an inner tube parent, and a fortieth of the
///   diameter otherwise (also when the parachute is in no tree);
/// - <ShroudLineCount>: the number of shroud lines, no less than 0;
/// - <ShroudLineLen>, millimetres: the length of the shroud lines, no less than 0;
/// - <SpillHoleDia>, millimetres: not supported; one above 0 gives "Parachute spill holes are not
///   supported. Ignoring.";
/// - <ShroudLineMassPerMM>: the density of the shroud lines' material, no less than 0, which
///   <ShroudLineMaterial>, the name of that material, must come after: it sets the line material
///   of that name and density (BaseHandler::createCustomMaterial(), a line material);
/// - <DragCoefficient>: the drag coefficient;
/// - <Material>: the name of the canopy's material, which BaseHandler::endHandler() gives it.
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning. Every element is
/// plain text (a parachute has no parts). endHandler() is RecoveryDeviceHandler's.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 207 (fixed): Import: a negative parachute diameter or shroud line mass is kept.
///   Java reads <Dia> and <ShroudLineMassPerMM> as they are (ParachuteHandler.java:71 and
///   101-102), most other dimensions of the import no less than 0 (a fin set's are read as they
///   are): the parachute has a negative diameter, or shroud lines of a negative mass. Here both are
///   read as 0, and the packed size of a parachute in no tube follows from that diameter.
/// - A <ShroudLineCount> above the .ork loader's bound DocumentConfig::kMaxCount is refused with
///   LoaderWarnings::countAboveBound() (the bound of the .ork loader's Parachute:linecount), and
///   the parachute keeps the count it had. OpenRocket has no bound.
/// - Every number is read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader). OpenRocket stores them.
/// - The depth (BaseHandler::getDepth()) and the loader's bounds of BaseHandler; Java's
///   IllegalArgumentException for a null parent cannot happen (it is a reference).
class ParachuteHandler final : public RecoveryDeviceHandler
{
public:
    /// The handler of a <Parachute> of the parent @p c, at the depth @p depth (that of a part of
    /// a stage unless given), of a file loaded with @p context, which must outlive the handler;
    /// a refusal of the parent goes to @p warnings.
    ParachuteHandler(const DocumentLoadingContext& context, RocketComponent& c,
                     WarningSet& warnings, int depth = StageHandler::kPartDepth);

    /// Plain text, for every element.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the elements of the parachute after RecoveryDeviceHandler's (see the class
    /// comment); fails only as PositionDependentHandler does, for an <Xb> or a <LocationMode>
    /// that is no number.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// The parachute this handler makes (Java: getComponent(), the field chute).
    [[nodiscard]] Parachute& getComponent() override;

private:
    /// Reads @p element, whose text is @p content, if it is one of the parachute's; false when
    /// its number cannot be read (Java: the NumberFormatException).
    [[nodiscard]] bool closeParachuteElement(std::string_view element, std::string_view content,
                                             WarningSet& warnings);

    /// Sets the diameter @p diameter and the packed radius and length that approximate it (see
    /// the class comment).
    void setDiameter(double diameter);

    /// The OpenRocket Parachute instance (in the tree, or kept by the handler).
    Parachute* m_chute{nullptr};
    /// The shroud line density.
    double m_shroudLineDensity{0.0};
};

}  // namespace QtRocket
