#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads an <ExternalPod> element of RockSim (OpenRocket's file/rocksim/importt/PodHandler). A
/// RockSim pod is a pod set of QtRocket, or a parallel stage (a booster set) when RockSim says
/// that it detaches.
///
/// The constructor makes both, a pod set and a parallel stage, each of one instance whose radial
/// position is measured from the centre of the parent (RadiusMethod::FREE), and attaches each to
/// the parent when the parent takes it (BaseHandler::attach(): two warnings for a parent that
/// takes neither, "info.openrocket.core.rocketcomponent.PodSet can not be attached to Nose Cone,
/// ignoring component." and the same of ParallelStage, kept from OpenRocket by decision U-M8-3).
/// The pod's parts go to the pod set: its <BodyTube> (a body tube, which a pod takes, not an
/// inner tube) and its <AttachedParts>.
///
/// In OpenRocket the parallel stage listens to the pod set's configuration
/// (podSet.addConfigListener(parallelStage)): every setter of the pod set that has a listener
/// loop calls the stage's setter first. QtRocket has no configuration listeners, so this handler
/// calls the stage's setter itself wherever Java's handler calls such a setter of the pod set, in
/// Java's order: the instance count and the radius method of the constructor (with the radius
/// PodSet.setRadiusMethod() hands on through setRadius()), the name and colour of BaseHandler
/// (<Name>, <Color>), the override of <UseKnownCG> (all six setters of
/// BaseHandler::setOverride()), the angle and radius offsets (<RadialAngle>, radians; <RadialLoc>,
/// millimetres) and the axial method that endHandler() places the pod set by. The axial offset
/// has no loop in Java, nor has anything a child handler does to the pod set.
///
/// closeElement() reads, after PositionDependentHandler's elements (PodHandler.java:59-76),
/// outside Java's try, so that a number of any of them that cannot be read fails the load:
/// <RadialAngle>, <RadialLoc>, and <Detachable> and <Removed>, "1" for true.
///
/// endHandler() (PodHandler.java:78-118), after PositionDependentHandler's (the pod set placed
/// along its parent, when it is in the tree): RockSim gives the angle offsets of the pod's parts
/// around the rocket, so the pod set's angle offset is subtracted from every component below it
/// that has one (not below an assembly). Then, for a pod that detaches or is removed, every child
/// of the pod set moves to the parallel stage (a child the stage does not take gives "The child
/// component <name> of the podset <name> is not compatible with a parallel stage.", Java's text),
/// the stage takes the pod set's axial and radius offsets, and the pod set leaves the parent; a
/// removed pod's stage is made inactive in the rocket's selected flight configuration, its
/// sub-stages too. Any other pod keeps the pod set, and the parallel stage leaves the parent.
///
/// Deviations from OpenRocket:
/// - The mirroring of the configuration listener above (decision O-M8-6).
/// - The loader's bounds of BaseHandler::attach(), on top of Java's check of the parent, may take
///   the pod set and refuse the stage; the stage then gets none of the setters that need a
///   parent (Java's ParallelStage.setAxialMethod() throws a NullPointerException without one,
///   which with Java's checks alone cannot happen: a parent takes both or neither), and a
///   removed pod makes no stage inactive then: its own is not in the rocket.
/// - OpenRocket bug 205 (fixed): a removed pod below a component that is in no rocket (a pod in a
///   pod that could not be attached) keeps the design from opening: Java's getRocket() throws an
///   IllegalStateException (PodHandler.java:112). Here it makes no stage inactive.
/// - OpenRocket bug 206 (fixed): Import: a removed pod that its parent cannot hold makes the
///   rocket's first stage inactive. Java asks the parallel stage for its number, which is 0 for a
///   stage in no rocket, and makes the stage of that number inactive (PodHandler.java:111-113).
///   Here only a stage that is in the rocket is made inactive.
/// - OpenRocket bug 261 (fixed): Import: a launch lug on a pod can come back at half a turn. A
///   launch lug clamps the angle it is given to [-pi, pi] (LaunchLug.java:113), where a fin set
///   reduces it to that range: Java (PodHandler.java:120-130) gives the lug its angle less the
///   pod's, and one beyond half a turn, as the export writes it for a lug at 1 on a pod at 2.5
///   (-2.78 in the file, the same place as 3.5), becomes half a turn. Here the difference is
///   reduced first (MathUtil::reducePi()), but for one that is half a turn within rounding, which
///   the lug's clamp makes exactly pi or -pi, of the difference's sign: the mirror of what the
///   export does with the sum (PodSetDto, OpenRocket bug 260).
/// - A component that leaves the tree (the pod set or the parallel stage, a child the stage does
///   not take) is kept by the handler until it ends (Java: the garbage collector).
/// - The numbers are read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader), failing the load as a number that
///   cannot be read does. OpenRocket stores them.
/// - The depth (BaseHandler::getDepth()): the pod's <BodyTube> is a part one level deeper, and
///   is ignored with LoaderWarnings::rockSimElementNestedTooDeeply() beyond the deepest level
///   (AttachedPartsHandler::isNestedTooDeeply()). Java's IllegalArgumentException for a null
///   parent cannot happen (it is a reference).
class PodHandler final : public PositionDependentHandler
{
public:
    /// The handler of an <ExternalPod> of the parent @p c, at the depth @p depth (that of a part
    /// of a stage unless given), of a file loaded with @p context, which must outlive the
    /// handler; the refusals of the parent go to @p warnings.
    PodHandler(const DocumentLoadingContext& context, RocketComponent& c, WarningSet& warnings,
               int depth = StageHandler::kPartDepth);

    /// A BodyTubeHandler of the pod set for <BodyTube> (RockSim pods allow body tubes, not inner
    /// tubes), an AttachedPartsHandler of it for <AttachedParts>, plain text otherwise.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the elements of the pod after PositionDependentHandler's (see the class comment);
    /// fails for a <RadialAngle>, <RadialLoc>, <Detachable> or <Removed> (or an <Xb> or
    /// <LocationMode>) that is no number.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// Places the pod set and makes the pod a pod set or a parallel stage (see the class
    /// comment). Never fails.
    [[nodiscard]] Result<void> endHandler(std::string_view element, const Attributes& attributes,
                                          std::string_view content, WarningSet& warnings) override;

    /// The pod set this handler makes (Java: getComponent(), the field podSet).
    [[nodiscard]] PodSet& getComponent() override;

    /// Material::Type::BULK.
    [[nodiscard]] Material::Type getMaterialType() const override;

    /// The parallel stage this handler makes (Java: the field parallelStage).
    [[nodiscard]] ParallelStage& getParallelStage() noexcept { return *m_parallelStage; }

private:
    /// Gives the parallel stage what BaseHandler::closeElement() gave the pod set for @p element,
    /// whose text is @p content (see the class comment).
    void mirrorCommonElement(std::string_view element, std::string_view content);

    /// Reads @p element if it is one of the pod's; the failure of a number that cannot be read.
    [[nodiscard]] Result<void> closePodElement(std::string_view element, std::string_view content);

    /// Moves the pod set's children to the parallel stage, which takes the pod set's offsets, and
    /// takes the pod set out of the parent (see the class comment).
    void detachPod(WarningSet& warnings);

    /// The parent component.
    RocketComponent* m_parent;
    /// The OpenRocket pod set (in the tree, or kept by the handler).
    PodSet* m_podSet{nullptr};
    /// A RockSim podset can be an OpenRocket PodSet, or a ParallelStage if it is detachable (in
    /// the tree, or kept by the handler).
    ParallelStage* m_parallelStage{nullptr};
    bool           m_isDetachable{false};
    bool           m_isEjected{false};
};

}  // namespace QtRocket
