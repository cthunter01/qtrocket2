#pragma once

// QtRocket's scene snapshots (RocketMeshBuilder::buildSnapshot(), Milestone 6 run 2, part G4) as
// the gui-pins family figure3d-meshes records OpenRocket's (tools/openrocket-gui-pins/
// figure3d-meshes, MeshPinsProbe.snapshotJson(); README.md, "figure3d-meshes", "A snapshot"), and
// their differences from the pins within the tolerances of decision O-M6-12, so that the builder's
// golden (Figure3DMeshGolden) compares whole snapshots without writing its own loops (the tube
// generators' golden, TubeGeneratorsGolden, takes the primitives below):
// - a snapshot as the checks' values: per drawn component (by its tree index) its parts, its
//   instances with their model matrices and world bounds (JOML's transformAab() of the mesh's
//   bounds), its fin faces' outline and its motor, and the totals;
// - the differences from a design's pinned snapshot (every drawn component, the configuration,
//   the totals) and from a case's (its recorded components, its dumps, the totals);
// - the primitives of cases.json that the tube family's generators make (the sphere, the origin
//   axes' arrow with QtRocket's fixes of OpenRocket's bugs 109 and 110);
// - the components and cases a fix's JSON pointers name (a document's "toolFixes"), so that a test
//   can refuse Java's values of each fix where the fix changes them (withJavaValuesOf()).
// Test-only, Qt-free: QtRocket_test_support.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RocketSceneSnapshot.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"

namespace QtRocket::Test
{

/// An instance of @p mesh under @p model as MeshPinsProbe records it (MeshDigest.instance()): the
/// model matrix's sixteen floats in column-major order and JOML's Matrix4f.transformAab() of the
/// mesh's bounds (each axis' two products per column in float, the smaller to the minimum, the
/// three and the translation added in that order).
[[nodiscard]] MeshInstanceValues meshInstanceValuesOf(const Matrix4f& model, const Mesh& mesh);

/// The outline's points of @p component's fin faces as the probe counts them
/// (MeshPinsProbe.outlinePoints()): generateContinuousFinAndTabShape()'s size for a FinSet of at
/// least three points, else 0 (any other component; a fin set without faces).
[[nodiscard]] std::size_t finOutlinePointsOf(const RocketComponent& component);

/// MeshDigest.trianglesBut(): the triangles of @p indices but those whose three indices are below
/// @p faceLimit (a fin set's face triangles).
[[nodiscard]] std::size_t meshTrianglesBut(std::span<const std::uint32_t> indices,
                                           std::size_t                    faceLimit);

/// The motor a mount's motor instances draw, as the pins name it (MeshMotorPin's manufacturer,
/// designation and digest; the floats MotorGenerator reads).
struct Figure3DSnapshotMotor
{
    /// The ThrustCurveMotor's manufacturer's simple name (empty for another kind of motor).
    std::string manufacturer;
    std::string designation;
    std::string digest;
    float       length{};
    float       diameter{};
};

/// A component the snapshot draws: its tree index, its values and the motor it draws.
struct Figure3DSnapshotComponent
{
    std::size_t                          tree{};
    MeshComponentValues                  values;
    std::optional<Figure3DSnapshotMotor> motor;
};

/// A snapshot as the pins record it.
struct Figure3DSnapshotValues
{
    /// The flight configuration's id.
    std::string configuration;
    /// Every drawn component (with a part or a motor), in tree order.
    std::vector<Figure3DSnapshotComponent> components;
    /// What the snapshot draws in all.
    MeshTotalsPin totals;
    /// What the snapshot does that the pins' format cannot hold, as text (a component outside the
    /// tree, a component's entries not contiguous, instances whose parts differ): empty for a
    /// snapshot RocketMeshBuilder's invariants hold for.
    std::vector<std::string> problems;

    /// The component of tree index @p tree, or null.
    [[nodiscard]] const Figure3DSnapshotComponent* find(std::size_t tree) const;
};

/// @p snapshot as the pins record it (MeshPinsProbe.snapshotJson() and component()), its
/// components identified by their positions in @p treeOrder (a rocket's components in tree order:
/// Figure3DPinDesign::components(), Figure3DPinCase::treeComponents()): per component the parts
/// of its first instance (each component's entries are the parts of its instances in turn), one
/// instance per group of parts (the first part's model matrix and mesh), its fin outline's points
/// and its motor (the mesh of the first motor instance and every instance's matrix).
[[nodiscard]] Figure3DSnapshotValues figure3DSnapshotValuesOf(
    const RocketSceneSnapshot& snapshot, std::span<const RocketComponent* const> treeOrder);

/// The differences between a pinned component @p expected and QtRocket's @p actual:
/// meshComponentDifferences() and, where both draw a motor, the motor's manufacturer, designation
/// and digest exactly and its length and diameter as floats.
[[nodiscard]] std::vector<std::string> figure3DSnapshotComponentDifferences(
    const MeshComponentPin& expected, const Figure3DSnapshotComponent& actual);

/// The differences between a design's pinned snapshot @p pin and QtRocket's @p actual: the
/// problems, the configuration, every pinned component (figure3DSnapshotComponentDifferences()),
/// no component drawn that the pin has not, and the totals exactly. Each prefixed with @p what.
[[nodiscard]] std::vector<std::string> figure3DSnapshotDifferences(
    const MeshSnapshotPin& pin, const Figure3DSnapshotValues& actual, std::string_view what);

/// The differences between the case @p pin and QtRocket's snapshot @p actual of it replayed
/// (@p lineComponents: the tree index of each of its component lines, Figure3DPinCase's
/// components found in treeComponents()): the problems; each recorded line's component compared
/// with its record (meshComponentDifferences()), or not drawn where the pin has no record of it
/// (a hidden component, one of an inactive stage; figure3DSnapshotComponentDifferences()); every
/// dump (a part by its role, the motor's) vertex by vertex (meshDumpDifferences()); the totals
/// exactly.
[[nodiscard]] std::vector<std::string> figure3DCaseSnapshotDifferences(
    const MeshCasePin& pin, std::span<const std::size_t> lineComponents,
    const Figure3DSnapshotValues& actual);

/// The tree index of each component line of a replayed case (the position of
/// Figure3DPinCase::components[i] in @p treeOrder).
[[nodiscard]] std::vector<std::size_t> figure3DCaseLineTrees(
    std::span<RocketComponent* const>       lineComponents,
    std::span<const RocketComponent* const> treeOrder);

/// OpenRocket's arrow of the primitive "axis-arrow" (made with OpenRocket's own AxesGenerator from
/// two filled TubeGenerator meshes: figure3d-meshes records the primitives with OpenRocket's
/// generators alone) with QtRocket's fixes of OpenRocket's bugs 109 and 110 by their rules
/// (figure3d-meshes' fixes.py), the shaft's first @p shaftVertices vertices of length
/// @p shaftLength:
/// - 109: every wall normal (the surface OUTSIDE) is Java's with its x negated (the head's cone
///   has a slope; the shaft's 0, whose x stays a zero);
/// - 110: the shaft's aft cap (its vertices of the surface FORE at x = +shaftLength / 2; the
///   head's fore cap there is the head's own, after the shaft's vertices) gets the surface AFT and
///   the normal (+1, 0, 0), and its triangles (centre, i + 1, i) become (centre, i, i + 1).
[[nodiscard]] MeshDumpPin axisArrowDumpWithFixesOf109And110(MeshDumpPin dump,
                                                            std::size_t shaftVertices,
                                                            double      shaftLength);

/// The differences between the primitive @p pin ("sphere" or "axis-arrow", which the tube family's
/// generators make) and QtRocket's mesh of it: its dump vertex by vertex and its digest (the arrow
/// against axisArrowDumpWithFixesOf109And110() of its dump, and, so that the fixes show, not
/// against the dump itself); nullopt for a primitive of another generator (the carets and the
/// point of interest, group M's).
[[nodiscard]] std::optional<std::vector<std::string>> figure3DPrimitiveDifferences(
    const MeshCasePin& pin);

/// The name of a fix of @p entries: its bug's number ("104") or its decision ("O-M6-13").
[[nodiscard]] std::string figure3DFixName(const MeshToolFixEntriesPin& entries);

/// The members of a document's collection @p collection ("cases", "components") whose values the
/// fix @p fix of @p fixes changes: the n of its pointers' "/<collection>/<n>/", each with the
/// quality of a pointer of a design's snapshot ("/qualities/<Q>/...", nullopt for cases.json).
[[nodiscard]] std::set<std::pair<std::optional<MeshPinQuality>, std::size_t>> figure3DFixTargets(
    std::span<const MeshToolFixEntriesPin> fixes, std::string_view fix,
    std::string_view collection);

/// The qualities of a design's snapshot whose totals the fix @p fix of @p fixes changes (its
/// pointers "/qualities/<Q>/totals/...").
[[nodiscard]] std::set<MeshPinQuality> figure3DFixTotals(
    std::span<const MeshToolFixEntriesPin> fixes, std::string_view fix);

}  // namespace QtRocket::Test
