#pragma once

#include <optional>
#include <string_view>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <Transition> element of RockSim (OpenRocket's file/rocksim/importt/TransitionHandler):
/// a transition of a stage, or of the part whose <AttachedParts> or <SubAssembly> holds it.
///
/// The constructor makes the transition and attaches it to its parent when the parent takes one
/// (BaseHandler::attach(): Java's warning "info.openrocket.core.rocketcomponent.Transition can
/// not be attached to <parent>, ignoring component." otherwise, and the loader's bounds). A
/// transition that is not attached is the handler's, and dies with it, with everything its
/// <AttachedParts> attached to it.
///
/// closeElement() reads, after BaseHandler's elements, in RockSim's units
/// (TransitionHandler.java:62-128):
/// - <ShapeCode>: the shape (rockSimNoseConeCodeFromCode(): an unknown code is an ellipsoid);
/// - <Len>, millimetres: the length, no less than 0;
/// - <FrontDia> and <RearDia>, millimetres: the fore and aft radii (half the diameters), no less
///   than 0;
/// - <WallThickness>, millimetres, no less than 0: kept for endHandler();
/// - <FrontShoulderDia>, <RearShoulderDia>, <FrontShoulderLen> and <RearShoulderLen>,
///   millimetres: the shoulders' radii and lengths, no less than 0; a shoulder wider than its end
///   of the transition is clamped to that end, whichever of the two diameters comes first;
/// - <ShapeParameter>: the shape parameter, only when the shape read before it takes one
///   (takesShapeParameter()); RockSim writes one for every shape, and it is not read for the
///   others, a number or not;
/// - <ConstructionType>: 0 solid (filled), 1 hollow, any other number nothing
///   (setConstructionType());
/// - <FinishCode>: the finish (rockSimFinishCodeFromCode());
/// - <Material>: the name of the material, which BaseHandler::endHandler() gives the transition.
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning. An
/// <AttachedParts> is read by an AttachedPartsHandler of the transition; every other element is
/// plain text. Its <Xb> and <LocationMode> are not read: the transition follows the component
/// before it.
///
/// endHandler(), after BaseHandler's: a solid transition's shoulders are as thick as their radii;
/// a hollow one's wall and shoulders take the wall thickness read.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 262 (fixed): Import: a transition's shoulder read before its end's diameter is
///   clamped to the default radius. The transition clamps a shoulder's radius to the radius its end
///   has at that moment (Transition.java:447 and 559). RockSim's own files hold <FrontDia> and
///   <RearDia> before the shoulders' diameters; the export, OpenRocket's as QtRocket's, writes the
///   shoulders first, and the ends still have their automatic radii then, 25 mm or a neighbour's:
///   a wider shoulder stays that narrow in Java (TransitionHandler.java:74-93). Here the handler
///   keeps the shoulders' radii and sets one again when its end's radius is read. Not one of 0
///   (MathUtil::equals()), unless the end's automatic radius was -1 (behind a transition without a
///   <RearDia>) and clamped it below 0: a transition gives a shoulder of 0 a radius of its own with
///   its length (Transition::setForeShoulderLength()), and keeps it, as in Java.
/// - Every number is read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader). OpenRocket stores them.
/// - The depth (BaseHandler::getDepth()) and the loader's bounds of BaseHandler; Java's
///   IllegalArgumentException for a null parent cannot happen (it is a reference).
class TransitionHandler final : public BaseHandler
{
public:
    /// The handler of a <Transition> of the parent @p c, at the depth @p depth (that of a part of
    /// a stage unless given), of a file loaded with @p context, which must outlive the handler;
    /// a refusal of the parent goes to @p warnings.
    TransitionHandler(const DocumentLoadingContext& context, RocketComponent& c,
                      WarningSet& warnings, int depth = StageHandler::kPartDepth);

    /// An AttachedPartsHandler of the transition for <AttachedParts>, plain text otherwise.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the elements of the transition after BaseHandler's (see the class comment). Never
    /// fails.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// BaseHandler's, then the thickness (see the class comment). Never fails.
    [[nodiscard]] Result<void> endHandler(std::string_view element, const Attributes& attributes,
                                          std::string_view content, WarningSet& warnings) override;

    /// The transition this handler makes (Java: getComponent(), the field transition).
    [[nodiscard]] Transition& getComponent() override;

    /// Material::Type::BULK.
    [[nodiscard]] Material::Type getMaterialType() const override;

    /// Whether RockSim's <ShapeParameter> applies to a transition or a nose cone of the shape
    /// @p shape: a power series, a Haack series or a parabolic series (TransitionHandler.java and
    /// NoseConeHandler.java each test these three).
    [[nodiscard]] static bool takesShapeParameter(TransitionShape shape) noexcept;

    /// What RockSim's <ConstructionType> @p typeCode makes of @p transition, a transition or a
    /// nose cone: 0 solid (filled), 1 hollow, nothing for any other code (Java's branch of the
    /// element in each of the two handlers).
    static void setConstructionType(Transition& transition, int typeCode);

private:
    /// Reads @p element, whose text is @p content, if it is one of the transition's; false when
    /// its number cannot be read (Java: the NumberFormatException).
    [[nodiscard]] bool closeTransitionElement(std::string_view element, std::string_view content);

    /// Sets the fore radius @p radius, then the fore shoulder's again if it has been read (see the
    /// class comment).
    void setForeRadius(double radius);

    /// setForeRadius() of the aft end and its shoulder.
    void setAftRadius(double radius);

    /// The OpenRocket Transition (in the tree, or kept by the handler).
    Transition* m_transition{nullptr};
    /// The radius of the <FrontShoulderDia> read, metres.
    std::optional<double> m_foreShoulderRadius;
    /// The radius of the <RearShoulderDia> read, metres.
    std::optional<double> m_aftShoulderRadius;
    /// The wall thickness, metres. Used for hollow transitions.
    double m_thickness{0.0};
};

}  // namespace QtRocket
