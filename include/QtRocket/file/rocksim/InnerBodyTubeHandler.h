#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <BodyTube> element of RockSim that is an inner tube (OpenRocket's
/// file/rocksim/importt/InnerBodyTubeHandler): RockSim makes no difference between the two, and
/// a <BodyTube> in the <AttachedParts> of anything but a pod set is an inner tube (a motor mount,
/// say).
///
/// The constructor makes the inner tube and attaches it to its parent when the parent takes one
/// (BaseHandler::attach(): Java's warning "info.openrocket.core.rocketcomponent.InnerTube can
/// not be attached to <parent>, ignoring component." otherwise, and the loader's bounds). An
/// inner tube that is not attached is the handler's, and dies with it, with everything its
/// <AttachedParts> attached to it.
///
/// closeElement() reads, after PositionDependentHandler's elements (<Xb>, <LocationMode>), in
/// RockSim's units (InnerBodyTubeHandler.java:177-214):
/// - <OD> and <ID>, millimetres: the outer and inner radii (half the diameters), as they are
///   (the inner tube's setters keep them no less than 0);
/// - <Len>, millimetres: the length;
/// - <IsMotorMount>: whether the tube is a motor mount, when the text is exactly "1";
/// - <EngineOverhang>, millimetres: the motor overhang;
/// - <Material>: the name of the material, which BaseHandler::endHandler() gives the tube;
/// - <RadialAngle>, radians: the radial direction;
/// - <RadialLoc>, millimetres: the radial position.
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning. An
/// <AttachedParts> is read by an AttachedPartsHandler of the inner tube; every other element is
/// plain text. endHandler() is PositionDependentHandler's: the tube is placed along its parent.
///
/// Deviations from OpenRocket:
/// - Every number is read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader). OpenRocket stores them.
/// - The depth (BaseHandler::getDepth()) and the loader's bounds of BaseHandler; Java's
///   IllegalArgumentException for a null parent cannot happen (it is a reference).
class InnerBodyTubeHandler final : public PositionDependentHandler
{
public:
    /// The handler of an inner tube's <BodyTube> of the parent @p c, at the depth @p depth (that
    /// of a part of a stage unless given), of a file loaded with @p context, which must outlive
    /// the handler; a refusal of the parent goes to @p warnings.
    InnerBodyTubeHandler(const DocumentLoadingContext& context, RocketComponent& c,
                         WarningSet& warnings, int depth = StageHandler::kPartDepth);

    /// An AttachedPartsHandler of the inner tube for <AttachedParts>, plain text otherwise.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the elements of the inner tube after PositionDependentHandler's (see the class
    /// comment); fails only as PositionDependentHandler does, for an <Xb> or a <LocationMode>
    /// that is no number.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// The inner tube this handler makes (Java: getComponent(), the field bodyTube).
    [[nodiscard]] InnerTube& getComponent() override;

    /// Material::Type::BULK.
    [[nodiscard]] Material::Type getMaterialType() const override;

private:
    /// Reads @p element, whose text is @p content, if it is one of the inner tube's; false when
    /// its number cannot be read (Java: the NumberFormatException).
    [[nodiscard]] bool closeInnerTubeElement(std::string_view element, std::string_view content);

    /// The OpenRocket InnerTube (in the tree, or kept by the handler).
    InnerTube* m_bodyTube{nullptr};
};

}  // namespace QtRocket
