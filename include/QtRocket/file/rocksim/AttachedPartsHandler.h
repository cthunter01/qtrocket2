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

/// Reads an <AttachedParts> element of RockSim, the parts of a component (OpenRocket's
/// file/rocksim/importt/AttachedPartsHandler): each part's element is handed to the handler
/// that makes its component as a child of that component.
///
/// The parts, in Java's order (AttachedPartsHandler.java:49-100): <FinSet> and <CustomFinSet>
/// (FinSetHandler), <LaunchLug>, <Parachute>, <Streamer>, <MassObject>, <Ring>, <BodyTube> (a
/// BodyTubeHandler below a pod set, which takes body tubes, and an InnerBodyTubeHandler
/// below anything else), <Transition>, <NoseCone>, <SubAssembly> (a SubAssemblyHandler on the
/// same component), <TubeFinSet> and <ExternalPod> (PodHandler). A <RingTail> is passed over
/// with "Ring tails are not currently supported. Ignoring.", and any other element without a
/// word.
///
/// Deviations from OpenRocket:
/// - The depth (getDepth()): a part stands one level deeper than the component whose parts
///   this handler reads, and a part beyond ComponentHandler::kMaxDepth levels is ignored, with
///   everything in it, with LoaderWarnings::rockSimElementNestedTooDeeply()
///   (isNestedTooDeeply()). OpenRocket has no bound, and a file of parts within parts (an
///   inner tube in an inner tube, or a part that cannot be attached and so starts a tree of its
///   own, or a <SubAssembly> in a <SubAssembly>) would otherwise make handlers without end.
///   The depth counts the levels as the file nests them: a <SubAssembly> counts as a level,
///   though its parts go to the component the <SubAssembly> stands in.
/// - The handler owns the handler of the part it is reading, until the next part replaces it.
/// - Java's IllegalArgumentException for a null component cannot happen: it is a reference.
class AttachedPartsHandler : public AbstractElementHandler
{
public:
    /// The handler of the parts of @p c, which stands at the depth @p depth (see
    /// BaseHandler::getDepth()), of a file loaded with @p context. @p c and @p context must
    /// outlive the handler.
    AttachedPartsHandler(const DocumentLoadingContext& context, RocketComponent& c, int depth);

    /// The context of the load (Java: getContext()).
    [[nodiscard]] const DocumentLoadingContext& getContext() const noexcept { return *m_context; }

    /// The component whose parts are read (Java: getComponent()).
    [[nodiscard]] RocketComponent& getComponent() const noexcept { return *m_component; }

    /// The depth of the component whose parts are read; its parts stand one deeper.
    [[nodiscard]] int getDepth() const noexcept { return m_depth; }

    /// The handler of the part @p element (see the class comment), or null.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Whether a part of the element @p element at the depth @p depth would stand deeper than
    /// ComponentHandler::kMaxDepth (the deepest the .ork loader takes a component); when it
    /// would, the warning LoaderWarnings::rockSimElementNestedTooDeeply(). Not OpenRocket's:
    /// see the class comment. A handler that makes the handler of a part asks this first, and
    /// ignores the element when it is true (PodHandler for its <BodyTube> too).
    [[nodiscard]] static bool isNestedTooDeeply(int depth, std::string_view element,
                                                WarningSet& warnings);

    /// Whether @p element is a part this handler (or a SubAssemblyHandler) makes a handler for:
    /// one of the thirteen elements of the class comment, <RingTail> not among them.
    [[nodiscard]] static bool isPartElement(std::string_view element) noexcept;

protected:
    /// Makes @p handler the handler of the part being read, kept until the next part replaces
    /// it, and returns it (the result of openElement()).
    ElementHandler* keepChildHandler(std::unique_ptr<ElementHandler> handler);

private:
    const DocumentLoadingContext* m_context;
    /// The parent component.
    RocketComponent* m_component;
    int              m_depth;
    /// The handler of the part being read.
    std::unique_ptr<ElementHandler> m_childHandler;
};

}  // namespace QtRocket
