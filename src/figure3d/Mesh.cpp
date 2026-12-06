#include "QtRocket/figure3d/Mesh.h"

#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

Mesh::Mesh(std::vector<MeshVertex> vertices, std::vector<std::uint32_t> indices)
  : m_vertices{std::move(vertices)},
    m_indices{std::move(indices)},
    m_boundsMin{std::numeric_limits<float>::infinity()},
    m_boundsMax{-std::numeric_limits<float>::infinity()}
{
    for (const MeshVertex& vertex : m_vertices)
    {
        m_boundsMin.min(vertex.position);
        m_boundsMax.max(vertex.position);
    }
    if (m_vertices.empty())
    {
        m_boundsMin.set(0.0F, 0.0F, 0.0F);
        m_boundsMax.set(0.0F, 0.0F, 0.0F);
    }
}

}  // namespace QtRocket
