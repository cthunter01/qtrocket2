#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;

/// The base of the handlers of the RockSim parts that RockSim places along their owner
/// (OpenRocket's file/rocksim/importt/PositionDependentHandler<C>): inner tubes, launch lugs, tube
/// fins, rings, mass objects, parachutes, streamers and pods. A nose cone, a transition and a body
/// tube of a stage stand one behind the other and are no such parts: their <Xb> is not read.
///
/// closeElement() reads, after BaseHandler's elements:
/// - <Xb>, millimetres, the distance of the part from where <LocationMode> measures it;
/// - <LocationMode> (rockSimLocationModeFromCode()): 0 from the front of the owner
///   (AxialMethod::TOP, also for any other code), 1 from the tip of the nose (ABSOLUTE), 2 from
///   the back of the owner (BOTTOM).
/// Java reads both outside the try of the others: a number of either that cannot be read fails
/// the load with the message of Java's NumberFormatException (ErrorCode::INVALID_ARGUMENT,
/// "Exception loading stream: For input string: \"abc\"" once GeneralRocketLoader has put its
/// words in front of it).
///
/// endHandler(), after BaseHandler's, places the component (setLocation()): its axial method,
/// and its axial offset the distance read, negated for BOTTOM (so a distance of 0 gives -0.0, as
/// Java's -1.0 * 0.0 does), and nothing for an assembly that is in no tree. The component may
/// be in no tree (a ring, a mass object or a fin set is placed before it is attached): it then
/// takes the offset as its position, as Java's setAxialOffset() does.
///
/// Deviation from OpenRocket: the distance is read by BaseHandler::parseDouble(), which refuses a
/// NaN and an infinity as a text that is no number, failing the load (decision L3 of the .ork
/// loader). OpenRocket reads them, and an <Xb> of NaN then dies of the BugException
/// "setAxialOffset is broken -- attempted to update as NaN" (RocketComponent.java:1528-1529),
/// which keeps the design from opening (OpenRocket bug 204); an infinity it stores.
class PositionDependentHandler : public BaseHandler
{
public:
    /// Reads <Xb> and <LocationMode> after BaseHandler's elements (see the class comment); fails
    /// for a number of either that cannot be read.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// BaseHandler's, then setLocation(). Never fails.
    [[nodiscard]] Result<void> endHandler(std::string_view element, const Attributes& attributes,
                                          std::string_view content, WarningSet& warnings) override;

protected:
    /// A handler of a component at the depth @p depth of a file loaded with @p context (see
    /// BaseHandler).
    PositionDependentHandler(const DocumentLoadingContext& context, int depth);

    /// Places the component (Java: setLocation(); see the class comment).
    void setLocation();

private:
    /// Temporary axialMethod value, metres.
    double m_positionValue{0.0};
    /// Temporary axialMethod.
    AxialMethod m_axialMethod{AxialMethod::TOP};
};

}  // namespace QtRocket
