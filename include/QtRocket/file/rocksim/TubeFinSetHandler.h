#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <TubeFinSet> element of RockSim (OpenRocket's
/// file/rocksim/importt/TubeFinSetHandler).
///
/// The constructor makes the tube fin set and attaches it to its parent when the parent takes one
/// (BaseHandler::attach(): Java's warning "info.openrocket.core.rocketcomponent.TubeFinSet can
/// not be attached to <parent>, ignoring component." otherwise, and the loader's bounds). A tube
/// fin set that is not attached is the handler's, and dies with it.
///
/// closeElement() reads, after PositionDependentHandler's elements (<Xb>, <LocationMode>), in
/// RockSim's units (TubeFinSetHandler.java:79-112):
/// - <OD> and <ID>, millimetres: the outer and inner radii (half the diameters), no less than 0;
/// - <Len>, millimetres: the length, no less than 0;
/// - <Material>: the name of the material, which BaseHandler::endHandler() gives the fins;
/// - <RadialAngle>, radians: the base rotation;
/// - <TubeCount>: the number of tubes (which the tube fin set keeps within 1 to 8);
/// - <FinishCode>: the finish (rockSimFinishCodeFromCode()).
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning. Every element is
/// plain text. endHandler() is PositionDependentHandler's: the fins are placed along their
/// parent.
///
/// Deviations from OpenRocket:
/// - Every number is read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader). OpenRocket stores them.
/// - A <TubeCount> that would take the rocket beyond the .ork loader's bound on its instances
///   (BaseHandler::instanceCountFits(), asked for the count the fin set keeps, as the .ork
///   loader's fincount asks it) is not set, with LoaderWarnings::kCountBeyondInstances; nothing
///   else bounds it, as the .ork loader's fincount has no other bound either (the fin set keeps
///   8 of a larger count, as OpenRocket's does).
/// - The depth (BaseHandler::getDepth()) and the loader's bounds of BaseHandler; Java's
///   IllegalArgumentException for a null parent cannot happen (it is a reference).
class TubeFinSetHandler final : public PositionDependentHandler
{
public:
    /// The handler of a <TubeFinSet> of the parent @p c, at the depth @p depth (that of a part
    /// of a stage unless given), of a file loaded with @p context, which must outlive the
    /// handler; a refusal of the parent goes to @p warnings.
    TubeFinSetHandler(const DocumentLoadingContext& context, RocketComponent& c,
                      WarningSet& warnings, int depth = StageHandler::kPartDepth);

    /// Plain text, for every element.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the elements of the tube fin set after PositionDependentHandler's (see the class
    /// comment); fails only as PositionDependentHandler does, for an <Xb> or a <LocationMode>
    /// that is no number.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// The tube fin set this handler makes (Java: getComponent(), the field tubeFin).
    [[nodiscard]] TubeFinSet& getComponent() override;

    /// Material::Type::BULK.
    [[nodiscard]] Material::Type getMaterialType() const override;

private:
    /// Reads @p element, whose text is @p content, if it is one of the tube fin set's; false
    /// when its number cannot be read (Java: the NumberFormatException). A count beyond the
    /// loader's bound adds its own warning to @p warnings.
    [[nodiscard]] bool closeTubeFinSetElement(std::string_view element, std::string_view content,
                                              WarningSet& warnings);

    /// Sets the number of tubes to @p count when the rocket's instances stay within the loader's
    /// bound (see the class comment), with the warning of the bound otherwise.
    void setTubeCount(int count, WarningSet& warnings);

    /// The OpenRocket TubeFinSet (in the tree, or kept by the handler).
    TubeFinSet* m_tubeFin{nullptr};
};

}  // namespace QtRocket
