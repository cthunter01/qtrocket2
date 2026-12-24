#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/AttachedPartsHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <SubAssembly> element of RockSim (OpenRocket's
/// file/rocksim/importt/SubAssemblyHandler): a group of parts that QtRocket, as OpenRocket, has
/// no component for, so its parts go to the component the <SubAssembly> stands in, the stage or
/// the part whose <AttachedParts> holds it.
///
/// An <AttachedParts> inside it is read by this same handler; a <BodyTube>, <Transition> or
/// <NoseCone> makes the external component (BodyTubeHandler, TransitionHandler,
/// NoseConeHandler, which attach to a stage), where AttachedPartsHandler would make an inner
/// tube of a <BodyTube>; every other element is AttachedPartsHandler's. RockSim's subassemblies
/// hold such external parts, and OpenRocket's inner tubes take no fins. What the <SubAssembly>
/// says of itself (its <Name>, <Xb>, <LocationMode>) is not read: its parts are placed against
/// the component it stands in.
///
/// Deviation from OpenRocket: the depth (AttachedPartsHandler::isNestedTooDeeply()); a
/// <SubAssembly> counts as a level of its own.
class SubAssemblyHandler final : public AttachedPartsHandler
{
public:
    /// The handler of a <SubAssembly> that stands in @p c at the depth @p depth (the depth a
    /// part of @p c has) of a file loaded with @p context. @p c and @p context must outlive the
    /// handler.
    SubAssemblyHandler(const DocumentLoadingContext& context, RocketComponent& c, int depth);

    /// The handler of the element @p element (see the class comment), or null.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

private:
    /// The handler of the external part @p element (<BodyTube>, <Transition> or <NoseCone>) on
    /// the component the <SubAssembly> stands in, at the depth @p depth, kept as the handler of
    /// the part being read.
    ElementHandler* externalPartHandler(std::string_view element, int depth, WarningSet& warnings);
};

}  // namespace QtRocket
