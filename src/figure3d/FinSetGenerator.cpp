#include "QtRocket/figure3d/FinSetGenerator.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/FinFaceTriangulator.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

using Vertices = std::vector<MeshVertex>;
using Indices  = std::vector<std::uint32_t>;
using Outline  = std::vector<Coordinate>;

/// The outline's bounding box, from which the texture coordinates are taken (Java's
/// globalMinX, globalSpanX, globalMinY, globalSpanY).
struct PlanformBox
{
    float minX{0.0F};
    float spanX{1.0F};
    float minY{0.0F};
    float spanY{1.0F};

    /// (x - globalMinX) / globalSpanX.
    [[nodiscard]] float u(float x) const noexcept { return (x - minX) / spanX; }

    /// (y - globalMinY) / globalSpanY.
    [[nodiscard]] float v(float y) const noexcept { return (y - minY) / spanY; }

    /// (u(p.x), v(p.y)).
    [[nodiscard]] Vector2f uvOf(const Vector3f& p) const noexcept { return {u(p.x), v(p.y)}; }
};

/// FinSetGenerator.SegmentType.
enum class SegmentType
{
    SIDE,
    ROOT,
    DEGENERATE,
};

/// FinSetGenerator.CurvedRootInfo: where a root segment's grid is, for its connections.
struct CurvedRootInfo
{
    /// The grid's vertices on the front side (z = +t/2) of the root patch.
    std::vector<std::uint32_t> frontEdgeVertices;
    /// The grid's vertices on the back side (z = -t/2).
    std::vector<std::uint32_t> backEdgeVertices;
    /// The grid's edge at the segment's start, across the thickness.
    std::vector<std::uint32_t> p1EdgeVertexIndices;
    /// The grid's edge at the segment's end.
    std::vector<std::uint32_t> p2EdgeVertexIndices;
    std::uint32_t              startVertexIndex{0};
    std::uint32_t              endVertexIndex{0};
    int                        segmentIndex{0};
};

/// FinSetGenerator.SideEdgeInfo: a side segment's band of four vertices (front start, front end,
/// back end, back start).
struct SideEdgeInfo
{
    std::vector<std::uint32_t> edgeVertices;
    int                        segmentIndex{0};
    bool                       isAdjacentToRoot{false};
};

/// FinSetGenerator.FinMeshData: the vertices and indices being built.
struct FinMeshData
{
    Vertices vertices;
    Indices  indices;

    void addTriangle(std::uint32_t i1, std::uint32_t i2, std::uint32_t i3)
    {
        indices.push_back(i1);
        indices.push_back(i2);
        indices.push_back(i3);
    }

    /// The index the next vertex gets (Java's vertices.size()).
    [[nodiscard]] std::uint32_t nextIndex() const noexcept
    {
        return static_cast<std::uint32_t>(vertices.size());
    }

    /// Adds a vertex and returns its index.
    std::uint32_t add(const Vector3f& position, const Vector3f& normal, const Vector2f& uv,
                      SurfaceId surface)
    {
        const std::uint32_t index = nextIndex();
        vertices.push_back(MeshVertex{.position  = position,
                                      .normal    = normal,
                                      .uv        = uv,
                                      .surfaceId = surfaceIdValue(surface)});
        return index;
    }

    /// A copy of the position of the vertex @p index (Java holds a reference; nothing changes a
    /// vertex once it is added, and a copy outlives the list's growth).
    [[nodiscard]] Vector3f positionOf(std::uint32_t index) const
    {
        return vertices.at(index).position;
    }

    /// A copy of the normal of the vertex @p index.
    [[nodiscard]] Vector3f normalOf(std::uint32_t index) const { return vertices.at(index).normal; }
};

/// An outline index as a vertex index (Java's int).
[[nodiscard]] std::uint32_t indexOf(std::size_t value) noexcept
{
    return static_cast<std::uint32_t>(value);
}

/// Java's (float) Math.sin(theta) of a float angle.
[[nodiscard]] float sinOf(float theta) noexcept
{
    return static_cast<float>(std::sin(static_cast<double>(theta)));
}

/// Java's (float) Math.cos(theta) of a float angle.
[[nodiscard]] float cosOf(float theta) noexcept
{
    return static_cast<float>(std::cos(static_cast<double>(theta)));
}

/// Java's Math.min(float, float) (NaN when either is NaN, -0.0 below 0.0): exact through double,
/// which holds every float.
[[nodiscard]] float javaMinFloat(float a, float b) noexcept
{
    return static_cast<float>(MathUtil::javaMin(static_cast<double>(a), static_cast<double>(b)));
}

/// Java's Math.max(float, float).
[[nodiscard]] float javaMaxFloat(float a, float b) noexcept
{
    return static_cast<float>(MathUtil::javaMax(static_cast<double>(a), static_cast<double>(b)));
}

/// (float) parent.getRadius(x) of a float position.
[[nodiscard]] float radiusAt(const SymmetricComponent& parent, float x)
{
    return static_cast<float>(parent.getRadius(static_cast<double>(x)));
}

/// isRootPoint(): whether @p p lies within @p tolerance of a point of @p rootPoints in x and y.
[[nodiscard]] bool isRootPoint(const Coordinate& p, std::span<const Coordinate> rootPoints,
                               float tolerance) noexcept
{
    const auto limit = static_cast<double>(tolerance);
    return std::ranges::any_of(rootPoints, [&p, limit](const Coordinate& rootPoint) {
        return std::abs(p.x - rootPoint.x) < limit && std::abs(p.y - rootPoint.y) < limit;
    });
}

/// planformSpanAtY(): how far the outline @p shapePoints reaches along x at the height @p y, its
/// perimeter cut by the horizontal line there: (xMin, xMax), or nullopt (Java's null) when @p y
/// lies outside the planform or the section is too short.
[[nodiscard]] std::optional<std::pair<float, float>> planformSpanAtY(
    std::span<const Coordinate> shapePoints, float y)
{
    float      xMin          = std::numeric_limits<float>::infinity();
    float      xMax          = -std::numeric_limits<float>::infinity();
    bool       hadHorizontal = false;
    int        hits          = 0;
    const auto sampleY       = static_cast<double>(y);

    for (std::size_t k = 0; k < shapePoints.size(); k++)
    {
        const Coordinate& a  = shapePoints[k];
        const Coordinate& b  = shapePoints[(k + 1) % shapePoints.size()];
        const double      ya = a.y;
        const double      yb = b.y;

        const double ylo =
            MathUtil::javaMin(ya, yb) - FinSetGenerator::kPlanformIntersectionEpsilon;
        const double yhi =
            MathUtil::javaMax(ya, yb) + FinSetGenerator::kPlanformIntersectionEpsilon;
        if (sampleY < ylo || sampleY > yhi)
        {
            continue;
        }

        if (std::abs(ya - yb) < FinSetGenerator::kPlanformIntersectionEpsilon)
        {
            // A horizontal edge lies along the sample line, so it bounds the section itself.
            hadHorizontal = true;
            const auto xa = static_cast<float>(a.x);
            const auto xb = static_cast<float>(b.x);
            xMin          = javaMinFloat(xMin, javaMinFloat(xa, xb));
            xMax          = javaMaxFloat(xMax, javaMaxFloat(xa, xb));
        }
        else
        {
            const double te = (sampleY - ya) / (yb - ya);
            if (te >= -FinSetGenerator::kPlanformIntersectionEpsilon &&
                te <= 1.0 + FinSetGenerator::kPlanformIntersectionEpsilon)
            {
                const auto xHit = static_cast<float>(a.x + (te * (b.x - a.x)));
                xMin            = javaMinFloat(xMin, xHit);
                xMax            = javaMaxFloat(xMax, xHit);
                hits++;
            }
        }
    }

    const bool spanOk = (hadHorizontal || hits >= 2) &&
                        (xMax - xMin) > FinSetGenerator::kPlanformSpanEpsilon &&
                        std::isfinite(xMin) && std::isfinite(xMax);
    if (!spanOk)
    {
        return std::nullopt;
    }
    return std::pair{xMin, xMax};
}

/// findShapePointIndex(): the index of the first point of @p shapePoints within 1e-5 of
/// @p target in x and y, or -1.
[[nodiscard]] int findShapePointIndex(std::span<const Coordinate> shapePoints,
                                      const Coordinate&           target) noexcept
{
    constexpr float kTolerance = 1.0e-5F;
    const auto      limit      = static_cast<double>(kTolerance);
    for (std::size_t i = 0; i < shapePoints.size(); i++)
    {
        if (std::abs(shapePoints[i].x - target.x) < limit &&
            std::abs(shapePoints[i].y - target.y) < limit)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

/// perimeterUAt(): the length walked around the outline up to its point @p targetIndex, over
/// @p spanX: the edge band's texture u there.
[[nodiscard]] float perimeterUAt(std::span<const Coordinate> shapePoints, int targetIndex,
                                 float spanX) noexcept
{
    float accumulated = 0.0F;
    for (std::size_t i = 0; std::cmp_less(i, targetIndex) && i < shapePoints.size(); i++)
    {
        const std::size_t end = (i + 1) % shapePoints.size();
        const auto        dx  = static_cast<float>(shapePoints[end].x - shapePoints[i].x);
        const auto        dy  = static_cast<float>(shapePoints[end].y - shapePoints[i].y);
        accumulated += static_cast<float>(std::sqrt(static_cast<double>((dx * dx) + (dy * dy))));
    }
    return accumulated / spanX;
}

/// adjacentEdgeNormal(): the normal of the edge band that meets the fillet at the root corner
/// @p cornerIndex, made as the band makes its own: the segment arriving at the corner
/// (@p incomingEdge, the trailing corner) or leaving it (the leading corner); nullopt (Java's
/// null) when it is shorter than kNormalLengthSquaredEpsilon.
[[nodiscard]] std::optional<Vector3f> adjacentEdgeNormal(std::span<const Coordinate> shapePoints,
                                                         int cornerIndex, float thickness,
                                                         bool incomingEdge) noexcept
{
    const auto        size      = static_cast<int>(shapePoints.size());
    const int         from      = incomingEdge ? (cornerIndex - 1 + size) % size : cornerIndex;
    const int         to        = incomingEdge ? cornerIndex : (cornerIndex + 1) % size;
    const Coordinate& fromPoint = shapePoints[static_cast<std::size_t>(from)];
    const Coordinate& toPoint   = shapePoints[static_cast<std::size_t>(to)];

    const Vector3f p1Front(static_cast<float>(fromPoint.x), static_cast<float>(fromPoint.y),
                           thickness / 2.0F);
    const Vector3f p2Front(static_cast<float>(toPoint.x), static_cast<float>(toPoint.y),
                           thickness / 2.0F);
    const Vector3f p1Back(static_cast<float>(fromPoint.x), static_cast<float>(fromPoint.y),
                          -thickness / 2.0F);
    Vector3f       edge   = Vector3f(p2Front).sub(p1Front);
    Vector3f       normal = edge.cross(Vector3f(p1Back).sub(p1Front));
    if (normal.lengthSquared() < FinSetGenerator::kNormalLengthSquaredEpsilon)
    {
        return std::nullopt;
    }
    return normal.normalize();
}

/// A fillet's grid: (filletXSegments + 1) rows of 2 (filletSegments + 1) vertex indices, the
/// right wall's then the left wall's.
using FilletGrid = std::vector<std::vector<std::uint32_t>>;

/// What addFilletCaps() reads besides the grid.
struct FilletCapInput
{
    const FinSet*               finSet{nullptr};
    const SymmetricComponent*   parent{nullptr};
    std::span<const Coordinate> shapePoints;
    PlanformBox                 box;
    int                         arcSegments{0};
};

/// The normal and texture u of a fillet cap (addFilletCaps()'s first lines).
struct CapBasis
{
    Vector3f normal;
    /// The texture u of every vertex of the cap, or NaN: the vertices' own.
    float capUOverride{std::numeric_limits<float>::quiet_NaN()};
};

/// Each cap sits at the seam where the fillet meets one of the fin's edge bands: aligned with the
/// band it abuts (its perimeter-walk u and its own normal) when @p rootPoint is a corner of the
/// outline, the cap shades and unwraps as the band does; otherwise its normal is -x (+x for the
/// end cap, @p isEndCap) and its u the vertices' own.
[[nodiscard]] CapBasis capBasisOf(const Coordinate& rootPoint, bool isEndCap,
                                  const FilletCapInput& input)
{
    CapBasis basis{.normal = isEndCap ? Vector3f(1.0F, 0.0F, 0.0F) : Vector3f(-1.0F, 0.0F, 0.0F)};
    if (input.shapePoints.size() < 2)
    {
        return basis;
    }
    const int cornerIndex = findShapePointIndex(input.shapePoints, rootPoint);
    if (cornerIndex < 0)
    {
        return basis;
    }
    basis.capUOverride = perimeterUAt(input.shapePoints, cornerIndex, input.box.spanX);
    const std::optional<Vector3f> edgeNormal = adjacentEdgeNormal(
        input.shapePoints, cornerIndex, static_cast<float>(input.finSet->getThickness()), isEndCap);
    if (edgeNormal.has_value())
    {
        basis.normal = *edgeNormal;
    }
    return basis;
}

/// addFilletCaps(): the cap closing the fillet at its row @p segmentIndex, against the root
/// point @p rootPoint: each wall's arc down to the parent's surface below it, with the normal and
/// texture u of the edge band the cap abuts (the leading band, or the trailing one at the end
/// cap, @p isEndCap), surface EDGE.
void addFilletCaps(FinMeshData& mesh, const FilletGrid& gridIndices, std::size_t segmentIndex,
                   const Coordinate& rootPoint, bool isEndCap, const FilletCapInput& input)
{
    const FinSet&             finSet      = *input.finSet;
    const SymmetricComponent& parent      = *input.parent;
    const int                 arcSegments = input.arcSegments;
    const auto                x           = static_cast<float>(rootPoint.x);
    // The y of the fin root from the 2D profile.
    const auto  y            = static_cast<float>(rootPoint.y);
    const auto  axialOffset  = static_cast<float>(finSet.getAxialOffset(AxialMethod::TOP));
    const float parentRadius = radiusAt(parent, x + axialOffset);

    const CapBasis basis        = capBasisOf(rootPoint, isEndCap, input);
    const Vector3f normal       = basis.normal;
    const float    capUOverride = basis.capUOverride;

    // The vertices of the fillet's edge and of the new curved root edge, the left side's then
    // the right side's.
    std::vector<std::uint32_t> filletEdge;
    std::vector<std::uint32_t> rootEdge;
    const auto                 arc = static_cast<std::size_t>(arcSegments);
    for (std::size_t side = 0; side < 2; side++)
    {
        for (std::size_t j = 0; j <= arc; j++)
        {
            // The original vertex of the fillet's strip: the left wall's from its base up, the
            // right wall's from its top down.
            const std::uint32_t originalVertexIndex =
                side == 0 ? gridIndices[segmentIndex][arc - j + arc + 1]
                          : gridIndices[segmentIndex][j];
            const Vector3f filletPos = mesh.positionOf(originalVertexIndex);
            const float    filletU =
                std::isnan(capUOverride) ? input.box.u(filletPos.x) : capUOverride;
            filletEdge.push_back(mesh.add(
                filletPos, normal, Vector2f(filletU, input.box.v(filletPos.y)), SurfaceId::EDGE));

            // The root vertex below it on the parent: the drop from the fin root's baseline to
            // the parent's curved surface.
            const float zFillet = filletPos.z;
            const auto  yDrop   = static_cast<float>(
                std::sqrt(static_cast<double>(
                    javaMaxFloat(0.0F, (parentRadius * parentRadius) - (zFillet * zFillet)))) -
                static_cast<double>(parentRadius));
            const float yNew  = y + yDrop;
            const float rootU = std::isnan(capUOverride) ? input.box.u(x) : capUOverride;
            rootEdge.push_back(mesh.add(Vector3f(x, yNew, zFillet), normal,
                                        Vector2f(rootU, input.box.v(yNew)), SurfaceId::EDGE));
        }
    }

    // The left cap's quads, then the right cap's.
    for (std::size_t base = 0; base <= arc + 1; base += arc + 1)
    {
        for (std::size_t j = 0; j < arc; j++)
        {
            const std::uint32_t rJ  = rootEdge[base + j];
            const std::uint32_t fJ  = filletEdge[base + j];
            const std::uint32_t rJ1 = rootEdge[base + j + 1];
            const std::uint32_t fJ1 = filletEdge[base + j + 1];
            if (isEndCap)
            {
                mesh.addTriangle(rJ, fJ, fJ1);
                mesh.addTriangle(rJ, fJ1, rJ1);
            }
            else
            {
                mesh.addTriangle(rJ, fJ1, fJ);
                mesh.addTriangle(rJ, rJ1, fJ1);
            }
        }
    }
}

/// findNextNonDegenerateSegment(): the next segment after @p currentIndex in @p direction (1 or
/// -1, around the outline) that is not DEGENERATE, or -1 when there is none but itself.
[[nodiscard]] int findNextNonDegenerateSegment(int                             currentIndex,
                                               const std::vector<SegmentType>& segmentTypes,
                                               int                             direction)
{
    const auto length    = static_cast<int>(segmentTypes.size());
    int        nextIndex = (currentIndex + direction + length) % length;
    while (segmentTypes[static_cast<std::size_t>(nextIndex)] == SegmentType::DEGENERATE &&
           nextIndex != currentIndex)
    {
        nextIndex = (nextIndex + direction + length) % length;
    }
    return nextIndex == currentIndex ? -1 : nextIndex;
}

/// What the root's builders read besides the mesh.
struct RootInput
{
    const FinSet*             finSet{nullptr};
    const SymmetricComponent* parent{nullptr};
    PlanformBox               box;
    std::uint32_t             backFaceOffset{0};
    int                       rootSegments{0};
    int                       rootXSegments{0};
};

/// createCurvedRootSurface(): the grid of the root segment from the outline point @p p1Index to
/// @p p2Index, following the parent's surface: rootXSegments + 1 rows along the segment, each of
/// rootSegments + 1 vertices across the thickness (surface EDGE).
[[nodiscard]] CurvedRootInfo createCurvedRootSurface(FinMeshData& mesh, std::uint32_t p1Index,
                                                     std::uint32_t p2Index, const RootInput& input)
{
    const Vector3f p1Base = mesh.positionOf(p1Index);
    const Vector3f p2Base = mesh.positionOf(p2Index);

    const auto finThickness = static_cast<float>(input.finSet->getThickness());
    const auto axialOffset  = static_cast<float>(input.finSet->getAxialOffset(AxialMethod::TOP));

    const auto rows    = static_cast<std::size_t>(input.rootXSegments) + 1;
    const auto columns = static_cast<std::size_t>(input.rootSegments) + 1;
    std::vector<std::vector<std::uint32_t>> gridIndices(rows, std::vector<std::uint32_t>(columns));

    for (int j = 0; j <= input.rootXSegments; j++)
    {
        const float tx = static_cast<float>(j) / static_cast<float>(input.rootXSegments);

        // The base x and y interpolated along the 2D fin profile.
        const float currentX = p1Base.x + (tx * (p2Base.x - p1Base.x));
        const float baseY    = p1Base.y + (tx * (p2Base.y - p1Base.y));

        const float r = radiusAt(*input.parent, currentX + axialOffset);

        for (int i = 0; i <= input.rootSegments; i++)
        {
            const float tz = static_cast<float>(i) / static_cast<float>(input.rootSegments);
            const float z  = (-finThickness / 2.0F) + (tz * finThickness);

            // The drop from the fin root's baseline to the curved surface.
            const float yDrop =
                (r > std::abs(z))
                    ? static_cast<float>(std::sqrt(static_cast<double>((r * r) - (z * z))) -
                                         static_cast<double>(r))
                    : -r;

            // The tapered baseline's y plus the drop.
            const float finalY = baseY + yDrop;

            const Vector3f pos(currentX, finalY, z);
            // QtRocket's fix of OpenRocket bug 111: the root patch faces out of the fin, into the
            // body, as its winding does (Java: normalize(0, y_drop + r, z), the body's outward
            // normal, into the fin).
            const Vector3f normal = Vector3f(0.0F, -(yDrop + r), -z).normalize();
            const Vector2f uv(input.box.u(currentX), input.box.v(finalY));

            gridIndices[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] =
                mesh.add(pos, normal, uv, SurfaceId::EDGE);
        }
    }

    // The grid's triangles.
    for (std::size_t j = 0; j + 1 < rows; j++)
    {
        for (std::size_t i = 0; i + 1 < columns; i++)
        {
            const std::uint32_t v00 = gridIndices[j][i];
            const std::uint32_t v10 = gridIndices[j + 1][i];
            const std::uint32_t v11 = gridIndices[j + 1][i + 1];
            const std::uint32_t v01 = gridIndices[j][i + 1];
            mesh.addTriangle(v00, v11, v10);
            mesh.addTriangle(v00, v01, v11);
        }
    }

    CurvedRootInfo rootInfo;
    rootInfo.startVertexIndex = p1Index;
    rootInfo.endVertexIndex   = p2Index;
    for (std::size_t i = 0; i < columns; i++)
    {
        rootInfo.p1EdgeVertexIndices.push_back(gridIndices.front()[i]);
        rootInfo.p2EdgeVertexIndices.push_back(gridIndices.back()[i]);
    }
    for (std::size_t j = 0; j < rows; j++)
    {
        rootInfo.backEdgeVertices.push_back(gridIndices[j].front());
        rootInfo.frontEdgeVertices.push_back(gridIndices[j].back());
    }
    return rootInfo;
}

/// The fan joining a face (the front, z = +t/2, or the back) to the root grid's edge on its
/// side (createRootConnectionFaces()'s two blocks): the face's segment and the grid's edge get
/// vertices of their own with the fan's normal (the face's surface, RIGHT or OUTSIDE).
void connectFaceToRoot(FinMeshData& mesh, const CurvedRootInfo& rootInfo, bool front,
                       const RootInput& input)
{
    const std::vector<std::uint32_t>& curvedEdge =
        front ? rootInfo.frontEdgeVertices : rootInfo.backEdgeVertices;
    if (curvedEdge.size() <= 1)
    {
        return;
    }
    const std::uint32_t offset    = front ? 0 : input.backFaceOffset;
    const std::uint32_t p1FaceIdx = rootInfo.startVertexIndex + offset;
    const std::uint32_t p2FaceIdx = rootInfo.endVertexIndex + offset;

    const Vector3f p1FacePos = mesh.positionOf(p1FaceIdx);
    const Vector3f p2FacePos = mesh.positionOf(p2FaceIdx);
    const Vector3f c0Pos     = mesh.positionOf(curvedEdge.front());

    const Vector3f edge1 = Vector3f(p2FacePos).sub(p1FacePos);
    const Vector3f edge2 = Vector3f(c0Pos).sub(p1FacePos);
    Vector3f       normal =
        front ? Vector3f(edge1).cross(edge2).normalize() : Vector3f(edge2).cross(edge1).normalize();

    if (std::isnan(normal.x))
    {
        Vector3f segmentDir = Vector3f(p2FacePos).sub(p1FacePos);
        normal              = front ? segmentDir.cross(Vector3f(0.0F, 0.0F, 1.0F)).normalize()
                                    : Vector3f(0.0F, 0.0F, -1.0F).cross(segmentDir).normalize();
    }

    const SurfaceId     surface = front ? SurfaceId::RIGHT : SurfaceId::OUTSIDE;
    const std::uint32_t p1New   = mesh.add(p1FacePos, normal, input.box.uvOf(p1FacePos), surface);
    const std::uint32_t p2New   = mesh.add(p2FacePos, normal, input.box.uvOf(p2FacePos), surface);

    std::vector<std::uint32_t> curvedEdgeNew;
    curvedEdgeNew.reserve(curvedEdge.size());
    for (const std::uint32_t idx : curvedEdge)
    {
        const Vector3f pos = mesh.positionOf(idx);
        curvedEdgeNew.push_back(mesh.add(pos, normal, input.box.uvOf(pos), surface));
    }

    if (front)
    {
        // Counter-clockwise.
        mesh.addTriangle(p1New, p2New, curvedEdgeNew.back());
        for (std::size_t i = curvedEdgeNew.size() - 1; i > 0; i--)
        {
            mesh.addTriangle(p1New, curvedEdgeNew[i], curvedEdgeNew[i - 1]);
        }
    }
    else
    {
        // Clockwise.
        mesh.addTriangle(p1New, curvedEdgeNew.back(), p2New);
        for (std::size_t i = curvedEdgeNew.size() - 1; i > 0; i--)
        {
            mesh.addTriangle(p1New, curvedEdgeNew[i - 1], curvedEdgeNew[i]);
        }
    }
}

/// connectRootToRoot(): the zipper of quads joining a root grid's start edge @p currentEdgeIndices
/// to the previous root grid's end edge @p prevEdgeIndices (surface EDGE).
void connectRootToRoot(FinMeshData& mesh, const std::vector<std::uint32_t>& currentEdgeIndices,
                       const std::vector<std::uint32_t>& prevEdgeIndices, const PlanformBox& box)
{
    if (currentEdgeIndices.size() != prevEdgeIndices.size() || currentEdgeIndices.empty())
    {
        // Mismatched or empty edges.
        return;
    }

    const std::size_t segments = currentEdgeIndices.size() - 1;
    for (std::size_t i = 0; i < segments; i++)
    {
        const Vector3f pCurrI  = mesh.positionOf(currentEdgeIndices[i]);
        const Vector3f pCurrI1 = mesh.positionOf(currentEdgeIndices[i + 1]);
        const Vector3f pPrevI  = mesh.positionOf(prevEdgeIndices[i]);
        const Vector3f pPrevI1 = mesh.positionOf(prevEdgeIndices[i + 1]);

        const Vector3f vEdge  = Vector3f(pCurrI1).sub(pCurrI);
        Vector3f       vLink  = Vector3f(pPrevI).sub(pCurrI);
        Vector3f       normal = vLink.cross(vEdge).normalize();

        // The fallback for the co-linear points that can occur at the seam: the sum of the two
        // grid vertices' normals (with QtRocket's fix of OpenRocket bug 111, the fixed ones).
        if (std::isnan(normal.x) || normal.length() < FinSetGenerator::kPointEpsilon)
        {
            const Vector3f pCurrNormal = mesh.normalOf(currentEdgeIndices[i]);
            const Vector3f pPrevNormal = mesh.normalOf(prevEdgeIndices[i]);
            normal                     = Vector3f(pCurrNormal).add(pPrevNormal).normalize();
        }

        const std::uint32_t baseIdx = mesh.add(pCurrI, normal, box.uvOf(pCurrI), SurfaceId::EDGE);
        mesh.add(pPrevI, normal, box.uvOf(pPrevI), SurfaceId::EDGE);
        mesh.add(pPrevI1, normal, box.uvOf(pPrevI1), SurfaceId::EDGE);
        mesh.add(pCurrI1, normal, box.uvOf(pCurrI1), SurfaceId::EDGE);

        // The winding that joins the two patches.
        mesh.addTriangle(baseIdx, baseIdx + 2, baseIdx + 1);
        mesh.addTriangle(baseIdx, baseIdx + 3, baseIdx + 2);
    }
}

/// connectRootToSideEdge(): the quads joining a root grid's edge (its start edge when
/// @p connectToStart, its end edge otherwise) to the side band before it (or after it), whose
/// front and back vertices at that end are interpolated across the thickness (surface EDGE).
void connectRootToSideEdge(FinMeshData& mesh, const CurvedRootInfo& rootInfo,
                           const SideEdgeInfo& sideEdge, bool connectToStart,
                           const RootInput& input)
{
    const std::vector<std::uint32_t>& rootEdgeIndices =
        connectToStart ? rootInfo.p1EdgeVertexIndices : rootInfo.p2EdgeVertexIndices;

    if (sideEdge.edgeVertices.size() < 4 || rootEdgeIndices.size() <= 1)
    {
        return;
    }

    const std::uint32_t sideFrontIdx =
        connectToStart ? sideEdge.edgeVertices[1] : sideEdge.edgeVertices[0];
    const std::uint32_t sideBackIdx =
        connectToStart ? sideEdge.edgeVertices[2] : sideEdge.edgeVertices[3];
    const Vector3f pSideFront = mesh.positionOf(sideFrontIdx);
    const Vector3f pSideBack  = mesh.positionOf(sideBackIdx);

    for (int i = 0; i < input.rootSegments; i++)
    {
        const auto     edgeIndex = static_cast<std::size_t>(i);
        const Vector3f pRootI    = mesh.positionOf(rootEdgeIndices.at(edgeIndex));
        const Vector3f pRootI1   = mesh.positionOf(rootEdgeIndices.at(edgeIndex + 1));

        const float    t0      = static_cast<float>(i) / static_cast<float>(input.rootSegments);
        const float    t1      = static_cast<float>(i + 1) / static_cast<float>(input.rootSegments);
        const Vector3f pSideI  = Vector3f(pSideBack).lerp(pSideFront, t0);
        const Vector3f pSideI1 = Vector3f(pSideBack).lerp(pSideFront, t1);

        Vector3f vRootEdge = Vector3f(pRootI1).sub(pRootI);
        Vector3f vLink     = Vector3f(pSideI).sub(pRootI);
        // Java: connectToStart ^ reverseEdgeWinding, the latter always false.
        const Vector3f normal = connectToStart ? vLink.cross(vRootEdge).normalize()
                                               : vRootEdge.cross(vLink).normalize();

        const std::uint32_t baseIdx =
            mesh.add(pRootI, normal, input.box.uvOf(pRootI), SurfaceId::EDGE);
        mesh.add(pRootI1, normal, input.box.uvOf(pRootI1), SurfaceId::EDGE);
        mesh.add(pSideI1, normal, input.box.uvOf(pSideI1), SurfaceId::EDGE);
        mesh.add(pSideI, normal, input.box.uvOf(pSideI), SurfaceId::EDGE);

        if (connectToStart)
        {
            mesh.addTriangle(baseIdx, baseIdx + 2, baseIdx + 1);
            mesh.addTriangle(baseIdx, baseIdx + 3, baseIdx + 2);
        }
        else
        {
            mesh.addTriangle(baseIdx, baseIdx + 1, baseIdx + 2);
            mesh.addTriangle(baseIdx, baseIdx + 2, baseIdx + 3);
        }
    }
}

/// createRootConnectionFaces(): for each root segment, the fans to the two faces and the quads to
/// the segments before and after it.
void createRootConnectionFaces(FinMeshData&                         mesh,
                               const std::map<int, CurvedRootInfo>& curvedRootInfoMap,
                               const std::map<int, SideEdgeInfo>&   sideEdgeInfoMap,
                               const std::vector<SegmentType>& segmentTypes, const RootInput& input)
{
    // Decision O-M6-13: the root segments in ascending order of their segment index (the map's
    // order). Java iterates a HashMap<Integer, CurvedRootInfo>, ascending for most outlines but
    // not for the legacy elliptical fins of v1.0 and v1.4's roll-stabilized designs (keys 31 to
    // 54 in a table of 32 buckets: 32 to 54, then 31); only the order of the appended vertices
    // and triangles differs.
    for (const auto& [segmentIndex, rootInfo] : curvedRootInfoMap)
    {
        // The front face (z = +t/2) to the curved root's front edge, the back face to its back
        // edge.
        connectFaceToRoot(mesh, rootInfo, true, input);
        connectFaceToRoot(mesh, rootInfo, false, input);

        // The adjacent segments. A root-to-root connection is made once, from the later segment
        // to the previous one; a root-to-side connection on both sides.
        const int prevSegment = findNextNonDegenerateSegment(segmentIndex, segmentTypes, -1);
        if (prevSegment != -1)
        {
            if (const auto side = sideEdgeInfoMap.find(prevSegment); side != sideEdgeInfoMap.end())
            {
                connectRootToSideEdge(mesh, rootInfo, side->second, true, input);
            }
            else if (const auto root = curvedRootInfoMap.find(prevSegment);
                     root != curvedRootInfoMap.end())
            {
                connectRootToRoot(mesh, rootInfo.p1EdgeVertexIndices,
                                  root->second.p2EdgeVertexIndices, input.box);
            }
        }

        // The next segment, if it is a side.
        const int nextSegment = findNextNonDegenerateSegment(segmentIndex, segmentTypes, 1);
        if (nextSegment != -1)
        {
            if (const auto side = sideEdgeInfoMap.find(nextSegment); side != sideEdgeInfoMap.end())
            {
                connectRootToSideEdge(mesh, rootInfo, side->second, false, input);
            }
        }
    }
}

/// The edge band of the side segment @p i of @p shapePoints, from its point @p p1Index to
/// @p p2Index, its texture u from @p accumulatedLength to that plus @p segmentLength.
[[nodiscard]] SideEdgeInfo addSideBand(FinMeshData& mesh, std::span<const Coordinate> shapePoints,
                                       int i, float accumulatedLength, float segmentLength,
                                       const RootInput& input)
{
    const FinSet&       finSet  = *input.finSet;
    const auto          index   = static_cast<std::size_t>(i);
    const std::uint32_t p1Index = indexOf(index);
    const std::uint32_t p2Index = indexOf((index + 1) % shapePoints.size());

    const Vector3f p1Front = mesh.positionOf(p1Index);
    const Vector3f p2Front = mesh.positionOf(p2Index);
    const Vector3f p1Back  = mesh.positionOf(p1Index + input.backFaceOffset);
    const Vector3f p2Back  = mesh.positionOf(p2Index + input.backFaceOffset);

    const std::uint32_t baseIndex = mesh.nextIndex();
    const auto          thickness = static_cast<float>(finSet.getThickness());

    // u: the unwrapped distance along the perimeter over the fin's width; v: across the
    // thickness, over the fin's height.
    const float u0 = accumulatedLength / input.box.spanX;
    const float u1 = (accumulatedLength + segmentLength) / input.box.spanX;
    const float v0 = 0.0F;
    const float v1 = thickness / input.box.spanY;

    Vector3f normal1;
    Vector3f normal2;
    if (dynamic_cast<const EllipticalFinSet*>(&finSet) != nullptr)
    {
        // The smooth normals of the true curve: the gradient of (x/a)^2 + (y/b)^2 = 1, relative
        // to the ellipse's centre.
        const double      a      = finSet.getLength() / 2.0;
        const double      b      = finSet.getSpan();
        const Coordinate& p1     = shapePoints[p1Index];
        const Coordinate& p2     = shapePoints[p2Index];
        const double      p1XRel = p1.x - a;
        const double      p2XRel = p2.x - a;
        normal1 =
            Vector3f(static_cast<float>(p1XRel / (a * a)), static_cast<float>(p1.y / (b * b)), 0.0F)
                .normalize();
        normal2 =
            Vector3f(static_cast<float>(p2XRel / (a * a)), static_cast<float>(p2.y / (b * b)), 0.0F)
                .normalize();
    }
    else
    {
        // One normal, for a faceted look.
        const Vector3f edge         = Vector3f(p2Front).sub(p1Front);
        const Vector3f thicknessVec = Vector3f(p1Back).sub(p1Front);
        normal1                     = Vector3f(edge).cross(thicknessVec).normalize();
        normal2                     = normal1;
    }

    // The edge band, apart from the broad faces.
    mesh.add(p1Front, normal1, Vector2f(u0, v1), SurfaceId::EDGE);
    mesh.add(p2Front, normal2, Vector2f(u1, v1), SurfaceId::EDGE);
    mesh.add(p2Back, normal2, Vector2f(u1, v0), SurfaceId::EDGE);
    mesh.add(p1Back, normal1, Vector2f(u0, v0), SurfaceId::EDGE);

    SideEdgeInfo sideInfo;
    sideInfo.segmentIndex = i;
    sideInfo.edgeVertices = {baseIndex, baseIndex + 1, baseIndex + 2, baseIndex + 3};

    mesh.addTriangle(baseIndex, baseIndex + 1, baseIndex + 2);
    mesh.addTriangle(baseIndex, baseIndex + 2, baseIndex + 3);
    return sideInfo;
}

/// createShapeMesh() (reverseEdgeWinding false, as its one caller passes it): the faces, the
/// perimeter's bands and root grids, and their connections.
[[nodiscard]] FinMeshData createShapeMesh(std::span<const Coordinate> shapePoints,
                                          const RootInput&            input)
{
    const FinSet& finSet = *input.finSet;
    FinMeshData   meshData;
    const auto    pointCount = shapePoints.size();
    meshData.vertices.reserve(2 * pointCount);

    // The front and back faces' vertices first.
    for (const Coordinate& c : shapePoints)
    {
        const auto x = static_cast<float>(c.x);
        const auto y = static_cast<float>(c.y);
        meshData.add(Vector3f(x, y, static_cast<float>(finSet.getThickness()) / 2.0F),
                     Vector3f(0.0F, 0.0F, 1.0F), Vector2f(input.box.u(x), input.box.v(y)),
                     SurfaceId::RIGHT);
    }
    for (const Coordinate& c : shapePoints)
    {
        const auto x = static_cast<float>(c.x);
        const auto y = static_cast<float>(c.y);
        meshData.add(Vector3f(x, y, static_cast<float>(-finSet.getThickness()) / 2.0F),
                     Vector3f(0.0F, 0.0F, -1.0F), Vector2f(input.box.u(x), input.box.v(y)),
                     SurfaceId::OUTSIDE);
    }

    // The front and back faces' triangles: QtRocket's ear clipper where Java's are JTS's
    // (decision O-M6-13), none for an outline of no area (QtRocket's fix of OpenRocket bug 105:
    // JTS throws "Unable to find a convex corner" there, and OpenRocket's whole 3D view fails).
    const std::vector<std::uint32_t> triangleIndices =
        FinFaceTriangulator::triangulate(shapePoints);
    for (std::size_t i = 0; i + 2 < triangleIndices.size(); i += 3)
    {
        meshData.addTriangle(triangleIndices[i], triangleIndices[i + 1], triangleIndices[i + 2]);
        meshData.addTriangle(input.backFaceOffset + triangleIndices[i],
                             input.backFaceOffset + triangleIndices[i + 2],
                             input.backFaceOffset + triangleIndices[i + 1]);
    }

    // Pass 1: classify the perimeter's segments (a root segment has both points in the fin's
    // root points).
    const std::vector<Coordinate> rootPoints = finSet.getRootPoints();
    std::vector<SegmentType>      segmentTypes(pointCount, SegmentType::SIDE);
    std::vector<float>            segmentLengths(pointCount, 0.0F);
    for (std::size_t i = 0; i < pointCount; i++)
    {
        const Coordinate& p1 = shapePoints[i];
        const Coordinate& p2 = shapePoints[(i + 1) % pointCount];

        if (Vector3f(static_cast<float>(p1.x), static_cast<float>(p1.y), 0.0F)
                .equals(Vector3f(static_cast<float>(p2.x), static_cast<float>(p2.y), 0.0F),
                        FinSetGenerator::kPointEpsilon))
        {
            segmentTypes[i]   = SegmentType::DEGENERATE;
            segmentLengths[i] = 0.0F;
            continue;
        }
        // Math.pow(d, 2) is d * d (fdlibm's pow for an exponent of 2).
        const double dx   = p2.x - p1.x;
        const double dy   = p2.y - p1.y;
        segmentLengths[i] = static_cast<float>(std::sqrt((dx * dx) + (dy * dy)));

        segmentTypes[i] = isRootPoint(p1, rootPoints, FinSetGenerator::kPointEpsilon) &&
                                  isRootPoint(p2, rootPoints, FinSetGenerator::kPointEpsilon)
                              ? SegmentType::ROOT
                              : SegmentType::SIDE;
    }

    // Pass 2: the perimeter's geometry, and what pass 3 joins.
    std::map<int, CurvedRootInfo> curvedRootInfoMap;
    std::map<int, SideEdgeInfo>   sideEdgeInfoMap;
    float                         accumulatedLength = 0.0F;
    for (std::size_t index = 0; index < pointCount; index++)
    {
        const auto        i    = static_cast<int>(index);
        const SegmentType type = segmentTypes[index];
        if (type == SegmentType::DEGENERATE)
        {
            continue;
        }
        if (type == SegmentType::ROOT)
        {
            CurvedRootInfo rootInfo = createCurvedRootSurface(
                meshData, indexOf(index), indexOf((index + 1) % pointCount), input);
            rootInfo.segmentIndex = i;
            curvedRootInfoMap.insert_or_assign(i, std::move(rootInfo));
        }
        else
        {
            SideEdgeInfo sideInfo   = addSideBand(meshData, shapePoints, i, accumulatedLength,
                                                  segmentLengths[index], input);
            const int    prevSegIdx = findNextNonDegenerateSegment(i, segmentTypes, -1);
            const int    nextSegIdx = findNextNonDegenerateSegment(i, segmentTypes, 1);
            sideInfo.isAdjacentToRoot =
                (prevSegIdx != -1 &&
                 segmentTypes[static_cast<std::size_t>(prevSegIdx)] == SegmentType::ROOT) ||
                (nextSegIdx != -1 &&
                 segmentTypes[static_cast<std::size_t>(nextSegIdx)] == SegmentType::ROOT);
            sideEdgeInfoMap.insert_or_assign(i, std::move(sideInfo));
            accumulatedLength += segmentLengths[index];
        }
    }

    // Pass 3: the faces that join the surfaces.
    createRootConnectionFaces(meshData, curvedRootInfoMap, sideEdgeInfoMap, segmentTypes, input);

    return meshData;
}

/// The fillet's band of one wall of the grid's column range from @p base (createFilletMesh()'s
/// "right band" when @p right, else its "left band").
void addFilletBand(FinMeshData& mesh, const FilletGrid& grid, std::size_t row, std::size_t base,
                   std::size_t arcSegments, bool right)
{
    for (std::size_t j = 0; j < arcSegments; j++)
    {
        const std::uint32_t v00 = grid[row][base + j];
        const std::uint32_t v10 = grid[row + 1][base + j];
        const std::uint32_t v11 = grid[row + 1][base + j + 1];
        const std::uint32_t v01 = grid[row][base + j + 1];
        if (right)
        {
            mesh.addTriangle(v00, v11, v10);
            mesh.addTriangle(v00, v01, v11);
        }
        else
        {
            mesh.addTriangle(v00, v10, v11);
            mesh.addTriangle(v00, v11, v01);
        }
    }
}

}  // namespace

Mesh FinSetGenerator::create(const FinSet& finSet, const SymmetricComponent& parent,
                             RenderQuality quality)
{
    const Outline finShape = finSet.generateContinuousFinAndTabShape();
    FinMeshData   combinedMeshData;

    // The segments of the curved root across and along it, of the fillet's arc and along it.
    const int rootSegments    = RenderingConstants::finRootSegments(quality);
    const int rootXSegments   = RenderingConstants::finRootXSegments(quality);
    const int filletSegments  = RenderingConstants::finFilletSegments(quality);
    const int filletXSegments = RenderingConstants::finFilletXSegments(quality);

    if (finShape.empty())
    {
        return Mesh{};
    }

    // Java starts the largest x and y at Float.MIN_VALUE, the smallest positive subnormal.
    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::denorm_min();
    float minY = std::numeric_limits<float>::max();
    float maxY = std::numeric_limits<float>::denorm_min();
    for (const Coordinate& c : finShape)
    {
        if (c.x < static_cast<double>(minX))
        {
            minX = static_cast<float>(c.x);
        }
        if (c.x > static_cast<double>(maxX))
        {
            maxX = static_cast<float>(c.x);
        }
        if (c.y < static_cast<double>(minY))
        {
            minY = static_cast<float>(c.y);
        }
        if (c.y > static_cast<double>(maxY))
        {
            maxY = static_cast<float>(c.y);
        }
    }
    float spanX = maxX - minX;
    float spanY = maxY - minY;
    if (std::abs(spanX) < kPointEpsilon)
    {
        spanX = 1.0F;
    }
    if (std::abs(spanY) < kPointEpsilon)
    {
        spanY = 1.0F;
    }
    const PlanformBox box{.minX = minX, .spanX = spanX, .minY = minY, .spanY = spanY};

    if (finShape.size() >= 3)
    {
        const RootInput input{.finSet         = &finSet,
                              .parent         = &parent,
                              .box            = box,
                              .backFaceOffset = indexOf(finShape.size()),
                              .rootSegments   = rootSegments,
                              .rootXSegments  = rootXSegments};
        combinedMeshData = createShapeMesh(finShape, input);
    }

    // The fillet's mesh.
    if (quality != RenderQuality::LOW)
    {
        const std::optional<Mesh> filletMesh = createFilletMesh(
            finSet, parent, filletSegments, filletXSegments, minX, spanX, minY, spanY);
        if (filletMesh.has_value() && !filletMesh->vertices().empty())
        {
            const std::uint32_t offset = combinedMeshData.nextIndex();
            combinedMeshData.vertices.insert(combinedMeshData.vertices.end(),
                                             filletMesh->vertices().begin(),
                                             filletMesh->vertices().end());
            for (const std::uint32_t index : filletMesh->indices())
            {
                combinedMeshData.indices.push_back(index + offset);
            }
        }
    }

    if (combinedMeshData.vertices.empty())
    {
        return Mesh{};
    }
    return {std::move(combinedMeshData.vertices), std::move(combinedMeshData.indices)};
}

Mesh FinSetGenerator::create(const FinSet& finSet, RenderQuality quality)
{
    const auto* const parent = dynamic_cast<const SymmetricComponent*>(finSet.getParent());
    if (parent == nullptr)
    {
        bug("FinSetGenerator: the fin set's parent is not a SymmetricComponent");
    }
    return create(finSet, *parent, quality);
}

std::optional<Mesh> FinSetGenerator::createFilletMesh(const FinSet&             finSet,
                                                      const SymmetricComponent& parent,
                                                      int filletSegments, int filletXSegments,
                                                      float globalMinX, float globalSpanX,
                                                      float globalMinY, float globalSpanY)
{
    const auto filletRadius = static_cast<float>(finSet.getFilletRadius());
    if (filletRadius <= 0.0F)
    {
        return std::nullopt;
    }

    FinMeshData mesh;

    const auto                    finThickness = static_cast<float>(finSet.getThickness());
    const std::vector<Coordinate> rootPoints   = finSet.getRootPoints();
    if (rootPoints.size() < 2)
    {
        return std::nullopt;
    }

    // The fin's planform, in the fin's x and y, for the rings' extent.
    const Outline shapePoints = finSet.generateContinuousFinAndTabShape();

    const auto  axialOffset    = static_cast<float>(finSet.getAxialOffset(AxialMethod::TOP));
    const auto  rootChordStart = static_cast<float>(rootPoints.front().x);
    const auto  rootChordEnd   = static_cast<float>(rootPoints.back().x);
    const float rootLength     = std::abs(rootChordEnd - rootChordStart);

    const auto rows        = static_cast<std::size_t>(filletXSegments) + 1;
    const auto arcSegments = static_cast<std::size_t>(filletSegments);
    FilletGrid grid(rows, std::vector<std::uint32_t>(2 * (arcSegments + 1)));

    const float       startRadius = radiusAt(parent, rootChordStart + axialOffset);
    const PlanformBox box{
        .minX = globalMinX, .spanX = globalSpanX, .minY = globalMinY, .spanY = globalSpanY};

    for (std::size_t i = 0; i < rows; i++)
    {
        const float t            = static_cast<float>(i) / static_cast<float>(filletXSegments);
        const float currentX     = rootChordStart + (t * rootLength);
        const float parentRadius = radiusAt(parent, currentX + axialOffset);

        // The fillet circle at this x.
        const float zCenterR = (finThickness / 2.0F) + filletRadius;

        double cosArg =
            ((static_cast<double>(finThickness) / 2.0) + static_cast<double>(filletRadius)) /
            static_cast<double>(filletRadius + parentRadius);
        // Java's two ifs, which keep a NaN (as Java's Math.min and max do).
        cosArg          = MathUtil::javaMax(MathUtil::javaMin(cosArg, 1.0), -1.0);
        const auto beta = static_cast<float>(std::acos(cosArg));

        // Math.pow(d, 2) of a float widened: the exact square in double.
        const auto sumRadius  = static_cast<double>(filletRadius + parentRadius);
        const auto zCenter    = static_cast<double>(zCenterR);
        double     insideSqrt = (sumRadius * sumRadius) - (zCenter * zCenter);
        // Java's if (insideSqrt < 0) insideSqrt = 0, but for -0.0, whose square root minus the
        // radius is the same.
        insideSqrt = MathUtil::javaMax(insideSqrt, 0.0);
        const float yCenter =
            static_cast<float>(std::sqrt(insideSqrt) - static_cast<double>(parentRadius)) -
            (startRadius - parentRadius);

        const float zCenterL = -zCenterR;

        for (std::size_t j = 0; j <= arcSegments; j++)
        {
            const float theta = (static_cast<float>(j) / static_cast<float>(filletSegments)) * beta;

            const float yRing = yCenter - (filletRadius * sinOf(theta));
            const float zR    = zCenterR - (filletRadius * cosOf(theta));  // the right wall
            const float zL    = zCenterL + (filletRadius * cosOf(theta));  // the left wall

            // Each ring above the base lies against the fin some way up its span, where a sweep
            // has moved the leading and trailing edges: it spans the planform at its own y, so
            // that the top of the fillet ends where the fin does. The base ring lies below the
            // root, where there is no planform, and keeps the root chord.
            float ringX = currentX;
            if (j < arcSegments)
            {
                const std::optional<std::pair<float, float>> finSpan =
                    planformSpanAtY(shapePoints, yRing);
                if (finSpan.has_value())
                {
                    ringX = finSpan->first + (t * (finSpan->second - finSpan->first));
                }
                // Else: y outside the fin, the root chord's x.
            }

            // Texture coordinates projected from the planform, as the faces'.
            const Vector2f uv(box.u(ringX), box.v(yRing));

            // The right vertex.
            const Vector3f posR(ringX, yRing, zR);
            const Vector3f nrmR = Vector3f(0.0F, yCenter - yRing, zCenterR - zR).normalize();
            grid[i][j]          = mesh.add(posR, nrmR, uv, SurfaceId::RIGHT);

            // The left vertex.
            const Vector3f posL(ringX, yRing, zL);
            const Vector3f nrmL = Vector3f(0.0F, yCenter - yRing, zCenterL - zL).normalize();
            grid[i][j + arcSegments + 1] = mesh.add(posL, nrmL, uv, SurfaceId::OUTSIDE);
        }
    }

    // The bands: per row, the right one, then the left one.
    for (std::size_t i = 0; i + 1 < rows; i++)
    {
        addFilletBand(mesh, grid, i, 0, arcSegments, true);
        addFilletBand(mesh, grid, i, arcSegments + 1, arcSegments, false);
    }

    // The end caps.
    const FilletCapInput capInput{.finSet      = &finSet,
                                  .parent      = &parent,
                                  .shapePoints = shapePoints,
                                  .box         = box,
                                  .arcSegments = filletSegments};
    addFilletCaps(mesh, grid, 0, rootPoints.front(), false, capInput);
    addFilletCaps(mesh, grid, rows - 1, rootPoints.back(), true, capInput);

    return Mesh(std::move(mesh.vertices), std::move(mesh.indices));
}

}  // namespace QtRocket
