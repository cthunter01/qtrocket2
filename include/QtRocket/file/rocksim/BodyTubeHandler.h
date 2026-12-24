#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <BodyTube> element of RockSim that is a body tube (OpenRocket's
/// file/rocksim/importt/BodyTubeHandler): a body tube of a stage, of a <SubAssembly> or of a pod
/// set. A <BodyTube> in the <AttachedParts> of anything else is an inner tube
/// (InnerBodyTubeHandler).
///
/// The constructor makes the body tube and attaches it to its parent when the parent takes one
/// (BaseHandler::attach(): Java's warning "info.openrocket.core.rocketcomponent.BodyTube can not
/// be attached to <parent>, ignoring component." otherwise, and the loader's bounds). A body tube
/// that is not attached is the handler's, and dies with it, with everything its <AttachedParts>
/// attached to it.
///
/// closeElement() reads, after BaseHandler's elements, in RockSim's units
/// (BodyTubeHandler.java:57-93):
/// - <OD> and <ID>, millimetres: the outer and inner radii (half the diameters), as they are
///   (the body tube's setters keep them no less than 0 and the inner one within the outer);
/// - <Len>, millimetres: the length;
/// - <FinishCode>: the finish (rockSimFinishCodeFromCode());
/// - <IsMotorMount>: whether the tube is a motor mount, when the text is exactly "1";
/// - <EngineOverhang>, millimetres: the motor overhang;
/// - <Material>: the name of the material, which BaseHandler::endHandler() gives the tube;
/// - <IsInsideTube>: kept, and read by nothing but isInsideTube().
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning. An
/// <AttachedParts> is read by an AttachedPartsHandler of the body tube; every other element is
/// plain text. Its <Xb> and <LocationMode> are not read: the tube follows the component before
/// it.
///
/// Deviations from OpenRocket:
/// - Every number is read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader). OpenRocket stores them.
/// - The depth (BaseHandler::getDepth()) and the loader's bounds of BaseHandler; Java's
///   IllegalArgumentException for a null parent cannot happen (it is a reference).
class BodyTubeHandler final : public BaseHandler
{
public:
    /// The handler of a <BodyTube> of the parent @p c, at the depth @p depth (that of a part of
    /// a stage unless given), of a file loaded with @p context, which must outlive the handler;
    /// a refusal of the parent goes to @p warnings.
    BodyTubeHandler(const DocumentLoadingContext& context, RocketComponent& c, WarningSet& warnings,
                    int depth = StageHandler::kPartDepth);

    /// An AttachedPartsHandler of the body tube for <AttachedParts>, plain text otherwise.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the elements of the body tube after BaseHandler's (see the class comment). Never
    /// fails.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// The body tube this handler makes (Java: getComponent(), the field bodyTube).
    [[nodiscard]] BodyTube& getComponent() override;

    /// Material::Type::BULK.
    [[nodiscard]] Material::Type getMaterialType() const override;

    /// RockSim's <IsInsideTube>, as read: 0 for a body tube, 1 for an inside tube (Java:
    /// isInsideTube()); 0 when the element was not read.
    [[nodiscard]] int isInsideTube() const noexcept { return m_isInsideTube; }

private:
    /// Reads @p element, whose text is @p content, if it is one of the body tube's; false when
    /// its number cannot be read (Java: the NumberFormatException).
    [[nodiscard]] bool closeBodyTubeElement(std::string_view element, std::string_view content);

    /// The OpenRocket BodyTube (in the tree, or kept by the handler).
    BodyTube* m_bodyTube{nullptr};
    /// RockSim's <IsInsideTube>.
    int m_isInsideTube{0};
};

}  // namespace QtRocket
