#pragma once

#include <optional>
#include <string_view>

#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <LaunchLug> element of RockSim (OpenRocket's file/rocksim/importt/LaunchLugHandler).
///
/// The constructor makes the launch lug and attaches it to its parent when the parent takes one
/// (BaseHandler::attach(): Java's warning "info.openrocket.core.rocketcomponent.LaunchLug can
/// not be attached to <parent>, ignoring component." otherwise, and the loader's bounds). A lug
/// that is not attached is the handler's, and dies with it.
///
/// closeElement() reads, after PositionDependentHandler's elements (<Xb>, <LocationMode>), in
/// RockSim's units (LaunchLugHandler.java:56-85):
/// - <OD> and <ID>, millimetres: the outer and inner radii (half the diameters), no less than 0,
///   in either order: the lug's outer radius is that of <OD> and its wall the difference, none for
///   an <ID> above the <OD>. With <OD> alone the lug keeps the wall of a new one, 1 mm, and so with
///   <ID> alone, whose outside is then that wall further out;
/// - <Len>, millimetres: the length, no less than 0;
/// - <Material>: the name of the material, which BaseHandler::endHandler() gives the lug;
/// - <RadialAngle>, radians: the angle offset, within half a turn (rockSimLaunchLugAngle());
/// - <FinishCode>: the finish (rockSimFinishCodeFromCode()).
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning. Every element is
/// plain text (a lug has no parts). endHandler() is PositionDependentHandler's: the lug is placed
/// along its parent.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 221 (fixed): Import: a RockSim launch lug's ID sets its outer radius. Java
///   gives the <ID> to LaunchLug.setInnerRadius(), which keeps the wall and moves the outside
///   (LaunchLugHandler.java:65-68, LaunchLug.java:71-79), so that a lug with an <ID> is as wide as
///   its inside and twice the wall of a new lug, whatever its <OD> says. Here the handler keeps
///   both radii and sets the outer radius and the wall from them.
/// - OpenRocket bug 264 (fixed): Import: a launch lug's angle beyond half a turn is clamped. The
///   lug's setter clamps the <RadialAngle> to [-pi, pi] (LaunchLugHandler.java:76-78,
///   LaunchLug.java:113), where a fin set reduces the same angle to that range: a lug at three
///   quarters of a turn (4.712) is read as one at half a turn. Here it is read at the same place,
///   -1.571 (rockSimLaunchLugAngle()).
/// - Every number is read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader). OpenRocket stores them.
/// - The depth (BaseHandler::getDepth()) and the loader's bounds of BaseHandler; Java's
///   IllegalArgumentException for a null parent cannot happen (it is a reference).
class LaunchLugHandler final : public PositionDependentHandler
{
public:
    /// The handler of a <LaunchLug> of the parent @p c, at the depth @p depth (that of a part of
    /// a stage unless given), of a file loaded with @p context, which must outlive the handler;
    /// a refusal of the parent goes to @p warnings.
    LaunchLugHandler(const DocumentLoadingContext& context, RocketComponent& c,
                     WarningSet& warnings, int depth = StageHandler::kPartDepth);

    /// Plain text, for every element.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the elements of the lug after PositionDependentHandler's (see the class comment);
    /// fails only as PositionDependentHandler does, for an <Xb> or a <LocationMode> that is no
    /// number.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// The launch lug this handler makes (Java: getComponent(), the field lug).
    [[nodiscard]] LaunchLug& getComponent() override;

    /// Material::Type::BULK.
    [[nodiscard]] Material::Type getMaterialType() const override;

private:
    /// Reads @p element, whose text is @p content, if it is one of the lug's; false when its
    /// number cannot be read (Java: the NumberFormatException).
    [[nodiscard]] bool closeLaunchLugElement(std::string_view element, std::string_view content);

    /// Gives the lug the radii read so far (see the class comment).
    void setRadii();

    /// The OpenRocket LaunchLug (in the tree, or kept by the handler).
    LaunchLug* m_lug{nullptr};
    /// The radius of the <OD> read, metres.
    std::optional<double> m_outerRadius;
    /// The radius of the <ID> read, metres.
    std::optional<double> m_innerRadius;
};

}  // namespace QtRocket
