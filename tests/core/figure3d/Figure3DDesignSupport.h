#pragma once

// The designs of the 3D pin families (figure3d-meshes, figure3d-materials, figure3d-scene), made
// in QtRocket as their Java probes made them, so that Milestone 6's generators, builder, camera
// and picker compare with the pins without writing their own loops (Milestone 6, run 2, part G1):
// - a pinned design (index.json's "design", "kind", "file"), loaded as the exit suite
//   OpenDesignsExitGolden loads it (tests/gui/exit/OpenDesigns.cpp's loadOpenDesign(), ported
//   here because the core's tests cannot include the GUI's) and settled as the probes settle it
//   (MeshPinsProbe.settle(), the golden harness's AutomaticDimensions:
//   settleAutomaticDimensions());
// - a case of cases.txt (figure3d-meshes' MeshCasePin, figure3d-scene's SceneCasePin) replayed
//   with QtRocket's setters of the names cases.txt gives, in order (MeshCases.build()), and
//   settled;
// - the core's Mesh as the checks' MeshValues (meshValuesOf());
// - a visitor that hands a test each pinned design, or each pinned component of each pinned
//   quality, with the component found at its tree index.
// Test-only, Qt-free: QtRocket_test_support.

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"
#include "file/DesignFileEnvironment.h"

namespace QtRocket::Test
{

/// The repository's top directory, to which index.json's "file"s are relative.
[[nodiscard]] std::filesystem::path figure3DRepositoryDir();

/// The motors a pinned design of @p kind is loaded with, as the probes' DesignInjectors and the
/// exit suite's openDesignMotors() give them: TestRockets' seven (testRocketMotors()) for
/// "testrocket", the bundled database (bundledMotorDatabase()) for any other kind. Both are read
/// once per test process.
[[nodiscard]] const ThrustCurveMotorSetDatabase& figure3DPinDesignMotors(std::string_view kind);

/// The render quality of a pin's quality.
[[nodiscard]] RenderQuality renderQualityOf(MeshPinQuality quality) noexcept;

/// The core's @p mesh as the checks' values (Figure3DMeshPinChecks.h): every vertex's floats and
/// surface id, and the indices, as they are.
[[nodiscard]] MeshValues meshValuesOf(const Mesh& mesh);

/// A pinned design, loaded and settled: its name, kind and file, the environment of its load
/// (which outlives the document: declared first) and the document.
struct Figure3DPinDesign
{
    std::string                            name;
    std::string                            kind;
    std::filesystem::path                  file;
    std::unique_ptr<DesignFileEnvironment> environment;
    std::unique_ptr<OpenRocketDocument>    document;

    /// The design's rocket.
    [[nodiscard]] Rocket& rocket() const { return document->getRocket(); }

    /// The rocket's components in tree order (the rocket 0, then depth-first pre-order: the pins'
    /// "tree" indices; DesignPinSupport.h's treeOrder()). The pointers are valid until the tree
    /// changes.
    [[nodiscard]] std::vector<const RocketComponent*> components() const;
};

/// Loads the design @p name of @p kind from @p file (relative to figure3DRepositoryDir(), or
/// absolute) as OpenDesignsExitGolden does (an environment of its own with the example designs'
/// presets, DesignFileEnvironment::Presets::EXAMPLES, and figure3DPinDesignMotors(@p kind), then
/// GeneralRocketLoader::load()), then settles its automatic dimensions
/// (settleAutomaticDimensions()), as every probe of the families did before it built anything.
/// The selected flight configuration is the one the load selects (the pins record its id:
/// MeshSnapshotPin::configuration). The Error of the load or of the settling.
[[nodiscard]] Result<Figure3DPinDesign> loadFigure3DPinDesign(std::string_view             name,
                                                              std::string_view             kind,
                                                              const std::filesystem::path& file);

/// loadFigure3DPinDesign() of a design as index.json lists it (its "design", "kind" and "file").
[[nodiscard]] Result<Figure3DPinDesign> loadFigure3DPinDesign(const MeshIndexDesignPin& listed);

/// The differences between the pinned components @p pinned and the components of @p components
/// (a design's or a case's, in tree order) at their tree indices: an index out of range, another
/// class (Java's simple name, className(kind())) or another name. Empty when they agree.
[[nodiscard]] std::vector<std::string> pinnedComponentDifferences(
    std::span<const MeshComponentPin> pinned, std::span<const RocketComponent* const> components);

/// A case of cases.txt replayed: its rocket, its stages in the rocket's order (the first the
/// case's own), its components in the order of the component lines (one per line), and its flight
/// configuration (new, selected). The pointers are valid until the rocket's tree changes.
struct Figure3DPinCase
{
    std::unique_ptr<Rocket>       rocket;
    std::vector<AxialStage*>      stages;
    std::vector<RocketComponent*> components;
    FlightConfigurationId         configuration;

    /// The rocket's components in tree order, as Figure3DPinDesign::components().
    [[nodiscard]] std::vector<const RocketComponent*> treeComponents() const;
};

/// Replays a case (MeshCases.build(), then MeshPinsProbe.settle(); group N's fix notes, "Case
/// replay"): a new Rocket with one AxialStage per entry of @p stagesActive (the first the case's
/// own), a new flight configuration selected; for each line of @p components, in order, a new
/// component of its class (ComponentFactory::createWithBuiltinMaterials(), Java's new X()) added
/// to its stage (depth 1) or to the last component of its stage one level up, then its setters
/// called in order with the value texts: set<Property>(value) of the class's one-argument setter
/// taking a double, an int, a boolean, an enum constant's name or, for "points", a freeform fin
/// set's "x:y,x:y,..." points; "a.b=v" calls getA().setB(v) (only
/// insideColorComponentHandler.separateInsideOutside and .edgesSameAsInside exist); "motor=<name>"
/// gives the mount, for the case's configuration, TestRockets' generateMotor_<name>() (motorC6()
/// for C6_18mm, ...) through a new MotorConfiguration (new MotorConfiguration(mount, fcid),
/// setMotor(), mount.setMotorConfig()). Then enableEvents() and the configuration's update(), each
/// inactive stage deactivated with its sub-stages (FlightConfiguration::setStageActive(its stage
/// number, false), Java's _setStageActive()), update() again, and the dimensions settled
/// (settleAutomaticDimensions()). ErrorCode::INVALID_ARGUMENT for an unknown class, property or
/// motor, a value that does not parse, a line below nothing or a setter that does not apply.
[[nodiscard]] Result<Figure3DPinCase> replayFigure3DPinCase(
    std::span<const MeshCaseComponentPin> components, const std::vector<bool>& stagesActive);

/// replayFigure3DPinCase() of a figure3d-meshes case of the kind "case".
[[nodiscard]] Result<Figure3DPinCase> replayFigure3DPinCase(const MeshCasePin& pin);

/// What visitFigure3DPinDesigns() hands a test (pointers that are never null, valid during the
/// call): the design as the index lists it, its pinned document (an example's re-save: its
/// example's), the design loaded and settled, and its components in tree order.
struct Figure3DPinDesignVisit
{
    const MeshIndexDesignPin*               listed{nullptr};
    const MeshDesignPin*                    pins{nullptr};
    const Figure3DPinDesign*                design{nullptr};
    std::span<const RocketComponent* const> components;
};

/// What visitFigure3DPinComponents() hands a test (pointers that are never null, valid during
/// the call): the design's visit, a quality the index lists for it and its snapshot, a pinned
/// component of that snapshot and the design's component at its tree index.
struct Figure3DPinComponentVisit
{
    const Figure3DPinDesignVisit* design{nullptr};
    MeshPinQuality                quality{MeshPinQuality::HIGH};
    const MeshSnapshotPin*        snapshot{nullptr};
    const MeshComponentPin*       pin{nullptr};
    const RocketComponent*        component{nullptr};

    /// renderQualityOf(quality).
    [[nodiscard]] RenderQuality renderQuality() const noexcept { return renderQualityOf(quality); }
};

/// Hands @p visitor, in the index's order, every design of @p pins whose document @p pins holds
/// (figure3DMeshPins(): the 66; loadFigure3DMeshDesignPins(): one), loaded and settled
/// (loadFigure3DPinDesign()), under a SCOPED_TRACE of its name. A design that does not load, or
/// whose pinned components (at every quality the index lists) are not the design's at their tree
/// indices (pinnedComponentDifferences()) or whose selected configuration is not the pinned one,
/// is a test failure (ADD_FAILURE()) and is not visited. Returns how many designs were visited.
std::size_t visitFigure3DPinDesigns(
    const Figure3DMeshPins&                                   pins,
    const std::function<void(const Figure3DPinDesignVisit&)>& visitor);

/// visitFigure3DPinDesigns() of the one design @p design (as the index names it) of @p pins (a
/// test of one design: loadFigure3DMeshDesignPins()): true when it was visited; a design @p pins
/// has no document of is a test failure too.
bool visitFigure3DPinDesign(const Figure3DMeshPins& pins, std::string_view design,
                            const std::function<void(const Figure3DPinDesignVisit&)>& visitor);

/// visitFigure3DPinDesigns(), and in each design each quality the index lists for it, in the
/// index's order, and each pinned component of that quality's snapshot, in the pins' order (tree
/// order): hands @p visitor the component with the design's component at its tree index. Returns
/// how many components were visited.
std::size_t visitFigure3DPinComponents(
    const Figure3DMeshPins&                                      pins,
    const std::function<void(const Figure3DPinComponentVisit&)>& visitor);

/// visitFigure3DPinComponents() of the one design @p design of @p pins (visitFigure3DPinDesign()).
std::size_t visitFigure3DPinComponents(
    const Figure3DMeshPins& pins, std::string_view design,
    const std::function<void(const Figure3DPinComponentVisit&)>& visitor);

}  // namespace QtRocket::Test
