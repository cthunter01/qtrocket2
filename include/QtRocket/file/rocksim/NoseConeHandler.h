#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <NoseCone> element of RockSim (OpenRocket's file/rocksim/importt/NoseConeHandler):
/// a nose cone of a stage, or of the part whose <AttachedParts> or <SubAssembly> holds it.
///
/// The constructor makes the nose cone and attaches it to its parent when the parent takes one
/// (BaseHandler::attach(): Java's warning "info.openrocket.core.rocketcomponent.NoseCone can not
/// be attached to <parent>, ignoring component." otherwise, and the loader's bounds), and then
/// fixes its aft radius (not automatic). A nose cone that is not attached is the handler's, and
/// dies with it, with everything its <AttachedParts> attached to it.
///
/// closeElement() reads, after BaseHandler's elements, in RockSim's units
/// (NoseConeHandler.java:67-127):
/// - <ShapeCode>: the shape (rockSimNoseConeCodeFromCode(): an unknown code is an ellipsoid);
/// - <Len>, millimetres: the length, no less than 0;
/// - <BaseDia>, millimetres: the aft radius (half the diameter), no less than 0;
/// - <WallThickness>, millimetres, no less than 0: kept for endHandler();
/// - <ShoulderOD> and <ShoulderLen>, millimetres: the aft shoulder's radius and length, no less
///   than 0;
/// - <ShapeParameter>: the shape parameter, only when the shape read before it is a power series,
///   a Haack series or a parabolic series (TransitionHandler::takesShapeParameter()); RockSim
///   writes one for every shape, and it is not read for the others, a number or not;
/// - <ConstructionType>: 0 solid (filled), 1 hollow, any other number nothing;
/// - <FinishCode>: the finish (rockSimFinishCodeFromCode());
/// - <Material>: the name of the material, which BaseHandler::endHandler() gives the nose cone.
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning. An
/// <AttachedParts> (the mass objects in a nose cone) is read by an AttachedPartsHandler of the
/// nose cone; every other element is plain text. Its <Xb> and <LocationMode> are not read: the
/// nose cone follows the component before it.
///
/// endHandler(), after BaseHandler's: a solid nose cone's aft shoulder is as thick as its radius;
/// a hollow one's wall and aft shoulder take the wall thickness read.
///
/// Deviations from OpenRocket:
/// - Every number is read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader). OpenRocket stores them: a length of
///   NaN makes a nose cone of NaN length.
/// - The depth (BaseHandler::getDepth()) and the loader's bounds of BaseHandler; Java's
///   IllegalArgumentException for a null parent cannot happen (it is a reference).
class NoseConeHandler final : public BaseHandler
{
public:
    /// The handler of a <NoseCone> of the parent @p c, at the depth @p depth (that of a part of
    /// a stage unless given), of a file loaded with @p context, which must outlive the handler;
    /// a refusal of the parent goes to @p warnings.
    NoseConeHandler(const DocumentLoadingContext& context, RocketComponent& c, WarningSet& warnings,
                    int depth = StageHandler::kPartDepth);

    /// An AttachedPartsHandler of the nose cone for <AttachedParts>, plain text otherwise.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the elements of the nose cone after BaseHandler's (see the class comment). Never
    /// fails.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// BaseHandler's, then the thickness (see the class comment). Never fails.
    [[nodiscard]] Result<void> endHandler(std::string_view element, const Attributes& attributes,
                                          std::string_view content, WarningSet& warnings) override;

    /// The nose cone this handler makes (Java: getComponent(), the field noseCone).
    [[nodiscard]] NoseCone& getComponent() override;

    /// Material::Type::BULK.
    [[nodiscard]] Material::Type getMaterialType() const override;

private:
    /// Reads @p element, whose text is @p content, if it is one of the nose cone's; false when
    /// its number cannot be read (Java: the NumberFormatException).
    [[nodiscard]] bool closeNoseConeElement(std::string_view element, std::string_view content);

    /// The OpenRocket NoseCone (in the tree, or kept by the handler).
    NoseCone* m_noseCone{nullptr};
    /// The wall thickness, metres. Used for hollow nose cones.
    double m_thickness{0.0};
};

}  // namespace QtRocket
