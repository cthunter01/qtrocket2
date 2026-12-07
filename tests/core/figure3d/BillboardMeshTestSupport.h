#pragma once

// The checks of the billboard meshes (Milestone 6, run 2, part M2): the CG and CP carets
// (CGCaretGenerator, CPCaretGenerator) and the rotation pivot marker
// (CameraPointOfInterestGenerator), flat shapes in the plane z = 0 that the billboard shader turns
// to the camera. Test-only, Qt-free, header-only; the comparison with OpenRocket's meshes is
// caret_marker_generators_golden_tests.cpp's.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SurfaceId.h"

namespace QtRocket::Test
{

/// The vertices of @p mesh whose normal is not (0, 0, 1), whose texture coordinates are not
/// (0, 0), whose surface is not OUTSIDE or which lie off the plane z = 0, and the triangles that do
/// not face +z (the z of the cross product of their edges, in double, not above 0), as texts.
[[nodiscard]] inline std::vector<std::string> billboardMeshDifferences(const Mesh& mesh)
{
    std::vector<std::string>       out;
    const std::vector<MeshVertex>& vertices = mesh.vertices();
    for (std::size_t i = 0; i < vertices.size(); ++i)
    {
        const MeshVertex& vertex = vertices[i];
        if (vertex.normal.x != 0.0F || vertex.normal.y != 0.0F || vertex.normal.z != 1.0F ||
            vertex.uv.x != 0.0F || vertex.uv.y != 0.0F || vertex.position.z != 0.0F ||
            vertex.surfaceId != surfaceIdValue(SurfaceId::OUTSIDE))
        {
            out.push_back(std::format("vertex {}", i));
        }
    }
    const std::vector<std::uint32_t>& indices = mesh.indices();
    for (std::size_t t = 0; t + 2 < indices.size(); t += 3)
    {
        const MeshVertex& a      = vertices.at(indices[t]);
        const MeshVertex& b      = vertices.at(indices[t + 1]);
        const MeshVertex& c      = vertices.at(indices[t + 2]);
        const auto        ax     = static_cast<double>(a.position.x);
        const auto        ay     = static_cast<double>(a.position.y);
        const double      abx    = static_cast<double>(b.position.x) - ax;
        const double      aby    = static_cast<double>(b.position.y) - ay;
        const double      acx    = static_cast<double>(c.position.x) - ax;
        const double      acy    = static_cast<double>(c.position.y) - ay;
        const double      crossZ = (abx * acy) - (aby * acx);
        if (!(crossZ > 0.0))
        {
            out.push_back(std::format("triangle {}", t / 3));
        }
    }
    return out;
}

/// The vertices first, first + step, ... below first + count of @p mesh whose distance from the
/// origin differs from @p radius by more than 1e-7, as texts.
[[nodiscard]] inline std::vector<std::string> billboardRadiusDifferences(
    const Mesh& mesh, std::size_t first, std::size_t count, std::size_t step, double radius)
{
    std::vector<std::string> out;
    for (std::size_t i = first; i < first + count; i += step)
    {
        const MeshVertex& vertex   = mesh.vertices().at(i);
        const double      distance = std::hypot(static_cast<double>(vertex.position.x),
                                                static_cast<double>(vertex.position.y));
        if (std::abs(distance - radius) > 1e-7)
        {
            out.push_back(std::format("vertex {}: {} from the centre", i, distance));
        }
    }
    return out;
}

/// The indices of the @p count triangles of @p mesh from its triangle @p firstTriangle.
[[nodiscard]] inline std::vector<std::uint32_t> billboardTriangles(const Mesh& mesh,
                                                                   std::size_t firstTriangle,
                                                                   std::size_t count)
{
    std::vector<std::uint32_t> out;
    for (std::size_t i = 3 * firstTriangle; i < 3 * (firstTriangle + count); ++i)
    {
        out.push_back(mesh.indices().at(i));
    }
    return out;
}

}  // namespace QtRocket::Test
