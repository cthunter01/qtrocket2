#pragma once

// The comparisons of the 3D meshes' pins (Figure3DMeshPins.h) with what QtRocket computes: the
// digest of a mesh computed exactly as the probe computes it (tools/openrocket-gui-pins/
// figure3d-meshes, MeshDigest.java; README.md, "figure3d-meshes"), and the differences between
// a pinned record and an actual one within the tolerances of decision O-M6-12, as text (empty
// when they agree). Test-only, Qt-free: QtRocket_test_support. The inputs are plain values, which
// a test fills from QtRocket's meshes (Milestone 6, run 2) or from a case's dump.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "figure3d/Figure3DMeshPins.h"

namespace QtRocket::Test
{

/// A position, in mesh space (metres).
inline constexpr double kMeshPositionTolerance = 1e-6;
/// A position in world space (WORLD_SCALE = 20 times mesh space): the world bounds.
inline constexpr double kMeshWorldPositionTolerance = 2e-5;
/// A normal's or texture coordinate's component.
inline constexpr double kMeshDirectionTolerance = 1e-5;
/// A model matrix's entry.
inline constexpr double kMeshMatrixTolerance = 1e-5;
/// A sum s (of positions, normals, texture coordinates, areas): kMeshSumTolerance * max(1, |s|).
inline constexpr double kMeshSumTolerance = 1e-5;
/// A triangle whose doubled area (m^2) is below this is degenerate.
inline constexpr double kMeshDegenerateTwiceArea = 1e-14;

/// A vertex of a mesh: the floats and the surface id OpenRocket's Vertex holds.
struct MeshVertexValues
{
    std::array<float, 3> position{};
    std::array<float, 3> normal{};
    std::array<float, 2> uv{};
    std::int32_t         surface{};
};

/// A mesh: its vertices and its triangles' indices.
struct MeshValues
{
    std::vector<MeshVertexValues> vertices;
    std::vector<std::uint32_t>    indices;
};

/// An instance: its model matrix (column-major) and the world bounds of its mesh (min x, y, z,
/// max x, y, z).
struct MeshInstanceValues
{
    std::array<float, 16> model{};
    std::array<float, 6>  worldAabb{};
};

/// A part of a component's mesh: its role ("PRIMARY" or "SECONDARY") and mesh.
struct MeshPartValues
{
    std::string role;
    MeshValues  mesh;
};

/// A motor drawn in a mount: its mesh and instances.
struct MeshMotorValues
{
    MeshValues                      mesh;
    std::vector<MeshInstanceValues> instances;
};

/// A component as QtRocket draws it.
struct MeshComponentValues
{
    std::vector<MeshPartValues>     parts;
    std::vector<MeshInstanceValues> instances;
    std::optional<MeshMotorValues>  motor;
    /// A fin set's outline's points (generateContinuousFinAndTabShape(): the front face's vertices
    /// 0 .. points - 1, the back face's points .. 2 points - 1); 0 for any other component and a
    /// fin set of fewer than three points.
    std::size_t finOutlinePoints{};
};

/// The vertices a digest samples of a mesh of @p vertexCount vertices: floor(i (n - 1) / 7) for
/// i = 0..7, every vertex when there are at most eight.
[[nodiscard]] std::vector<std::size_t> meshSampleIndices(std::size_t vertexCount);

/// FNV-1a 64 over the four bytes, least significant first, of every index of every triangle of
/// @p indices but those whose three indices are below @p faceLimit.
[[nodiscard]] std::uint64_t meshIndexHash(std::span<const std::uint32_t> indices,
                                          std::size_t                    faceLimit);

/// The digest of @p mesh, as MeshPinsProbe computes it; a triangle whose three indices are below
/// @p faceLimit (twice a fin set's outline points, 0 otherwise) is a face triangle, left out of
/// the triangles, the surfaces and the index hash (the faces are finFaceDifferences()'). Each
/// surface's "fragile" counts its triangles whose classification a move of every coordinate that
/// is not 0 by one ulp of itself could change (MeshDigest.ulpBound(): 0 for a triangle with two
/// vertices at the same place). Throws BugError for an index out of range or a triangle of several
/// surfaces.
[[nodiscard]] MeshDigestPin computeMeshDigest(const MeshValues& mesh, std::size_t faceLimit);

/// The invariants of a fin set's faces over @p parts' triangles (the front face's: three indices
/// below @p points), as MeshPinsProbe computes them; @p problems gets a text where the back face
/// does not mirror the front.
[[nodiscard]] FinFacePin computeFinFace(std::span<const MeshVertexValues>     vertices,
                                        const std::vector<const MeshValues*>& parts,
                                        std::size_t points, std::vector<std::string>& problems);

/// The differences between the pinned @p expected and @p actual: the counts, the index hash, the
/// surfaces present and their counts and the samples' indices and surfaces exactly (but a
/// surface's degenerate and flipped counts, each within the pin's fragile triangles); the bounds
/// and the samples' positions within kMeshPositionTolerance, their normals and texture coordinates
/// within kMeshDirectionTolerance, the sums and areas within kMeshSumTolerance max(1, |s|); a NaN
/// only against a NaN. Each prefixed with @p what.
[[nodiscard]] std::vector<std::string> meshDigestDifferences(const MeshDigestPin& expected,
                                                             const MeshDigestPin& actual,
                                                             std::string_view     what);

/// The differences between a pinned instance and @p actual: the model matrix within
/// kMeshMatrixTolerance, the world bounds within kMeshWorldPositionTolerance.
[[nodiscard]] std::vector<std::string> meshInstanceDifferences(const MeshInstancePin&    expected,
                                                               const MeshInstanceValues& actual,
                                                               std::string_view          what);

/// The differences between a fin set's pinned faces and QtRocket's (its own triangulation of the
/// welded outline) in @p parts (O-M6-12, O-M6-13): the points and the number of front triangles
/// that are not degenerate exactly (the pin's welded points less two; JTS's degenerate triangles
/// of a repeated point left out), no degenerate front triangle of QtRocket's; each front triangle
/// counter-clockwise (positive z of its cross product) with its centroid inside the outline, no
/// edge of a front triangle crossing the outline, the back face mirroring the front; and the area
/// within the tolerance the position tolerance gives (finFaceAreaTolerance()).
[[nodiscard]] std::vector<std::string> finFaceDifferences(
    const FinFacePin& expected, std::span<const MeshVertexValues> vertices,
    const std::vector<const MeshValues*>& parts, std::string_view what);

/// The area tolerance of a fin set's faces (finFaceDifferences()): every coordinate within e =
/// kMeshPositionTolerance moves a vertex by at most e sqrt(2) in x and y, and the shoelace area by
/// at most sqrt(2) P e + 2 n e^2 (P the perimeter, n the points), plus the pin's rounding (1e-8 of
/// the area).
[[nodiscard]] double finFaceAreaTolerance(const FinFacePin& expected) noexcept;

/// The differences between a pinned component and QtRocket's: the parts (their roles and
/// digests), the faces, the instances and the motor.
[[nodiscard]] std::vector<std::string> meshComponentDifferences(const MeshComponentPin&    expected,
                                                                const MeshComponentValues& actual);

/// The differences between a pinned dump and a mesh: the vertices one by one (positions within
/// kMeshPositionTolerance, normals and texture coordinates within kMeshDirectionTolerance,
/// surfaces exactly), the number of face triangles that are not degenerate (their order and their
/// triangles are the triangulator's: finFaceDifferences()), and every other triangle exactly and in
/// order.
[[nodiscard]] std::vector<std::string> meshDumpDifferences(const MeshDumpPin& expected,
                                                           const MeshValues&  actual,
                                                           std::size_t        faceLimit,
                                                           std::string_view   what);

/// A dump's mesh as values (its doubles are floats' exactly).
[[nodiscard]] MeshValues meshValuesOf(const MeshDumpPin& dump);

}  // namespace QtRocket::Test
