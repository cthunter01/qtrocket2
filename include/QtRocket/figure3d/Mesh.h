#pragma once

#include <cstdint>
#include <vector>

#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

/// A triangle mesh (OpenRocket's figure3d/geometry/Mesh): its vertices, the indices of its
/// triangles (three per triangle, counter-clockwise for a front face) and the bounds of its
/// vertices. A plain data container, independent of any rendering API: the generators build one on
/// the GUI thread, the GL mesh uploads its two arrays as they are (a vertex buffer of MeshVertex
/// and an element buffer of std::uint32_t), and picking and the pins read it on the CPU. Immutable
/// once made.
class Mesh
{
public:
    /// An empty mesh: no vertices, no indices, bounds (0, 0, 0)..(0, 0, 0).
    Mesh() = default;

    /// Takes @p vertices and @p indices as they are (Java's constructor; nothing checks the
    /// indices) and computes the bounds as Java does: the per-component minimum and maximum of
    /// every vertex's position (Vector3f's min() and max() from +inf and -inf, whether a vertex is
    /// indexed or not), or (0, 0, 0) for both when there is no vertex.
    Mesh(std::vector<MeshVertex> vertices, std::vector<std::uint32_t> indices);

    /// The vertices (getVertices()).
    [[nodiscard]] const std::vector<MeshVertex>& vertices() const noexcept { return m_vertices; }

    /// The indices, three per triangle (getIndices()).
    [[nodiscard]] const std::vector<std::uint32_t>& indices() const noexcept { return m_indices; }

    /// The smallest x, y and z of the vertices' positions (getBoundsMin()).
    [[nodiscard]] const Vector3f& boundsMin() const noexcept { return m_boundsMin; }

    /// The largest x, y and z of the vertices' positions (getBoundsMax()).
    [[nodiscard]] const Vector3f& boundsMax() const noexcept { return m_boundsMax; }

    /// The same vertices, indices and bounds (IEEE equality of the floats).
    [[nodiscard]] friend bool operator==(const Mesh& a, const Mesh& b) = default;

private:
    std::vector<MeshVertex>    m_vertices;
    std::vector<std::uint32_t> m_indices;
    Vector3f                   m_boundsMin;
    Vector3f                   m_boundsMax;
};

}  // namespace QtRocket
