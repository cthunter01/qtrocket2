#pragma once

#include <memory>
#include <vector>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"

namespace QtRocket
{

/// The inside/outside partition of a component's mesh (OpenRocket's
/// RocketMeshBuilder.partitionComponentMesh() and mirrorFinRightTextureCoordinates(),
/// RocketMeshBuilder.java:183-223, 235-246): a component whose inside is styled apart from its
/// outside (InsideColorComponentHandler::isSeparateInsideOutside(), captured in a
/// ComponentAppearancesSnapshot) is drawn as two scene objects per instance, its PRIMARY part
/// (the outside, a fin's left side) and its SECONDARY part (the inside, a fin's right side, and
/// with isEdgesSameAsInside() the fore and aft caps and a fin's edges too), each with its own
/// material (ComponentAppearancesSnapshot::forRole()).
///
/// The rules, Java's:
/// - Without a separate inside, one PRIMARY part: the mesh itself (the same object, shared).
/// - Otherwise each triangle goes to the SECONDARY part when its first vertex's surface takes the
///   inside's look (usesSecondaryAppearance(surface, edgesSameAsInside)), else to the PRIMARY part,
///   in the mesh's order; a triangle whose three vertices disagree is a programming error (a
///   generator gave a triangle two surfaces), as is an index count that is not a multiple of three.
///   Each part keeps every vertex of the mesh (the indices are unchanged) and only its own
///   triangles; the PRIMARY part comes first, and a part without a triangle is dropped. When both
///   are empty (a mesh without triangles), the one PRIMARY part of the whole mesh.
/// - A fin set's SECONDARY part draws its vertices with the texture coordinate u of the surface
///   RIGHT mirrored, 1.0f - u (mirrorRightTextureCoordinates()), so that a decal on the right side
///   reads the right way round; its PRIMARY part keeps the mesh's vertices.
///
/// Both parts' bounds are the whole mesh's (every vertex, as Java's new Mesh() computes them). The
/// parts are new meshes (Java's new Mesh(vertices, indices)): their vertices are copies of the
/// mesh's, which an immutable C++ Mesh owns. Built on the calling thread (the GUI thread).
class MeshPartition
{
public:
    MeshPartition() = delete;

    /// One part of a component's mesh (Java's ComponentMeshPart without its appearance, which is
    /// the component's appearances' forRole(role)): its mesh and material role.
    struct Part
    {
        /// Never null.
        std::shared_ptr<const Mesh> mesh;
        ComponentAppearanceRole     role{ComponentAppearanceRole::PRIMARY};
    };

    /// partitionComponentMesh(component, mesh, appearances): the parts of @p mesh (never null) by
    /// @p appearances' flags (the class comment), @p mirrorRightTextureCoordinates for a fin set
    /// (Java: component instanceof FinSet).
    /// @throws BugError when @p mesh is null, its index count is not a multiple of three, an index
    /// is out of range, or a triangle crosses the appearance boundary (Java: "Mesh triangle crosses
    /// a component appearance boundary").
    [[nodiscard]] static std::vector<Part> partition(
        const std::shared_ptr<const Mesh>& mesh, const ComponentAppearancesSnapshot& appearances,
        bool mirrorRightTextureCoordinates);

    /// mirrorFinRightTextureCoordinates(source): copies of @p source's vertices, the texture
    /// coordinate u of each vertex of the surface RIGHT replaced by 1.0f - u (in float).
    [[nodiscard]] static std::vector<MeshVertex> mirrorRightTextureCoordinates(
        const std::vector<MeshVertex>& source);
};

}  // namespace QtRocket
