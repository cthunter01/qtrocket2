#pragma once

#include <memory>
#include <string_view>

#include "QtRocket/file/simplesax/AbstractElementHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads the parts of one stage of a RockSim design, a <Stage3Parts>, <Stage2Parts> or
/// <Stage1Parts> element (OpenRocket's StageHandler, one of the four classes of
/// file/rocksim/importt/RockSimHandler.java, :333-370): a <NoseCone>, <BodyTube> or
/// <Transition> is a component of the stage (NoseConeHandler, BodyTubeHandler,
/// TransitionHandler), and a <SubAssembly> a SubAssemblyHandler on the stage; anything else is
/// ignored without a word. A component's own text gets AbstractElementHandler's warning.
///
/// The parts of a stage stand at the depth kPartDepth (see BaseHandler::getDepth()).
///
/// Deviations from OpenRocket: the handler owns the handler of the part it is reading, until the
/// next part replaces it; Java's IllegalArgumentException for a null stage cannot happen.
class StageHandler final : public AbstractElementHandler
{
public:
    /// The depth of a part of a stage (the stage is at depth 1 below the rocket).
    static constexpr int kPartDepth = 2;

    /// The handler of the parts of the stage @p c of a file loaded with @p context; both must
    /// outlive the handler.
    StageHandler(const DocumentLoadingContext& context, RocketComponent& c);

    /// The handler of the part @p element (see the class comment), or null.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

private:
    const DocumentLoadingContext* m_context;
    /// The parent OpenRocket component.
    RocketComponent* m_component;
    /// The handler of the part being read.
    std::unique_ptr<ElementHandler> m_childHandler;
};

}  // namespace QtRocket
