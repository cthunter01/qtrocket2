#include "figure3d/Figure3DSnapshotSupport.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/AxesGenerator.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RocketSceneSnapshot.h"
#include "QtRocket/figure3d/SphereGenerator.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Uuid.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"

namespace QtRocket::Test
{
namespace
{

using Differences = std::vector<std::string>;

void append(Differences& out, std::string_view what, const Differences& differences)
{
    for (const std::string& difference : differences)
    {
        out.push_back(std::format("{}: {}", what, difference));
    }
}

/// The smaller and the larger of @p a and @p b as JOML's transformAab() orders them
/// (if (a < b) {a, b} else {b, a}).
[[nodiscard]] std::pair<float, float> ordered(float a, float b) noexcept
{
    if (a < b)
    {
        return {a, b};
    }
    return {b, a};
}

[[nodiscard]] std::string_view roleName(ComponentAppearanceRole role) noexcept
{
    return role == ComponentAppearanceRole::SECONDARY ? "SECONDARY" : "PRIMARY";
}

/// The tree index of each component of @p treeOrder, by its id.
[[nodiscard]] std::map<Uuid, std::size_t> treeIndices(
    std::span<const RocketComponent* const> treeOrder)
{
    std::map<Uuid, std::size_t> trees;
    for (std::size_t i = 0; i < treeOrder.size(); ++i)
    {
        trees.emplace(treeOrder[i]->getId(), i);
    }
    return trees;
}

/// The number of parts of an instance among a component's entries @p entries: how many of its
/// roles they hold (each instance repeats its parts).
[[nodiscard]] std::size_t partsPerInstance(
    std::span<const RocketSceneSnapshot::ComponentInstance> entries)
{
    std::set<ComponentAppearanceRole> roles;
    for (const RocketSceneSnapshot::ComponentInstance& entry : entries)
    {
        roles.insert(entry.appearanceRole);
    }
    return roles.size();
}

/// The parts and instances of a component's entries @p entries into @p values; @p problems gets
/// a text where the instances' parts differ.
void readComponentEntries(std::span<const RocketSceneSnapshot::ComponentInstance> entries,
                          MeshComponentValues& values, std::vector<std::string>& problems,
                          std::string_view what)
{
    const std::size_t parts = partsPerInstance(entries);
    if (parts == 0 || entries.size() % parts != 0)
    {
        problems.push_back(std::format("{}: {} entries of {} parts", what, entries.size(), parts));
        return;
    }
    for (std::size_t p = 0; p < parts; ++p)
    {
        values.parts.push_back(
            MeshPartValues{.role = std::string(roleName(entries[p].appearanceRole)),
                           .mesh = meshValuesOf(*entries[p].mesh)});
    }
    for (std::size_t first = 0; first < entries.size(); first += parts)
    {
        for (std::size_t p = 0; p < parts; ++p)
        {
            const RocketSceneSnapshot::ComponentInstance& entry = entries[first + p];
            if (entry.mesh != entries[p].mesh ||
                entry.appearanceRole != entries[p].appearanceRole ||
                !(entry.modelMatrix == entries[first].modelMatrix))
            {
                problems.push_back(
                    std::format("{}: the parts of instance {} differ", what, first / parts));
            }
        }
        values.instances.push_back(
            meshInstanceValuesOf(entries[first].modelMatrix, *entries[first].mesh));
    }
}

/// The motor of a mount's motor instances @p entries; @p problems gets a text where they differ in
/// their mesh or motor.
[[nodiscard]] MeshMotorValues motorEntriesValues(
    std::span<const RocketSceneSnapshot::MotorInstance> entries, std::vector<std::string>& problems,
    std::string_view what)
{
    MeshMotorValues motor;
    motor.mesh = meshValuesOf(*entries.front().motorMesh);
    for (const RocketSceneSnapshot::MotorInstance& entry : entries)
    {
        if (entry.motorMesh != entries.front().motorMesh || entry.motor != entries.front().motor)
        {
            problems.push_back(std::format("{}: the motor instances differ", what));
        }
        motor.instances.push_back(meshInstanceValuesOf(entry.modelMatrix, *entry.motorMesh));
    }
    return motor;
}

/// The motor of a mount's motor instances, as the pins name it.
[[nodiscard]] Figure3DSnapshotMotor snapshotMotorOf(const Motor& motor)
{
    const auto* const thrustCurve = dynamic_cast<const ThrustCurveMotor*>(&motor);
    return Figure3DSnapshotMotor{
        .manufacturer =
            thrustCurve == nullptr ? std::string{} : thrustCurve->getManufacturer().getSimpleName(),
        .designation = motor.getDesignation(),
        .digest      = motor.getDigest(),
        .length      = static_cast<float>(motor.getLength()),
        .diameter    = static_cast<float>(motor.getDiameter())};
}

/// The differences between a pinned motor's name and floats and QtRocket's @p actual.
void compareMotorIdentity(const MeshMotorPin& expected, const Figure3DSnapshotMotor& actual,
                          std::string_view what, Differences& out)
{
    if (expected.manufacturer != actual.manufacturer ||
        expected.designation != actual.designation || expected.digest != actual.digest)
    {
        out.push_back(std::format("{}: the motor {} {} ({}), not {} {} ({})", what,
                                  actual.manufacturer, actual.designation, actual.digest,
                                  expected.manufacturer, expected.designation, expected.digest));
    }
    if (static_cast<float>(expected.length) != actual.length ||
        static_cast<float>(expected.diameter) != actual.diameter)
    {
        out.push_back(std::format("{}: the motor's length {} and diameter {}, not {} and {}", what,
                                  actual.length, actual.diameter, expected.length,
                                  expected.diameter));
    }
}

/// The runs of consecutive entries of @p entries with the same @p idOf: [begin, end) each.
template <typename Entry, typename IdOf>
[[nodiscard]] std::vector<std::pair<std::size_t, std::size_t>> runsOf(
    std::span<const Entry> entries, IdOf idOf)
{
    std::vector<std::pair<std::size_t, std::size_t>> runs;
    std::size_t                                      begin = 0;
    while (begin < entries.size())
    {
        std::size_t end = begin + 1;
        while (end < entries.size() && idOf(entries[end]) == idOf(entries[begin]))
        {
            ++end;
        }
        runs.emplace_back(begin, end);
        begin = end;
    }
    return runs;
}

/// The snapshot's component of @p id in @p byTree (made when new), or null with a problem when
/// @p id is not in @p trees or its entries came before (not contiguous).
[[nodiscard]] Figure3DSnapshotComponent* componentOf(
    const Uuid& id, const std::map<Uuid, std::size_t>& trees, std::set<Uuid>& seen,
    std::map<std::size_t, Figure3DSnapshotComponent>& byTree, std::vector<std::string>& problems,
    std::string_view kind)
{
    const auto tree = trees.find(id);
    if (tree == trees.end())
    {
        problems.push_back(std::format("{} of a component outside the tree", kind));
        return nullptr;
    }
    if (!seen.insert(id).second)
    {
        problems.push_back(
            std::format("{} of component {} are not contiguous", kind, tree->second));
        return nullptr;
    }
    Figure3DSnapshotComponent& component = byTree[tree->second];
    component.tree                       = tree->second;
    return &component;
}

/// The totals of @p snapshot (MeshPinsProbe.snapshotJson()), the face triangles of the component
/// of @p trees' fin outlines left out.
[[nodiscard]] MeshTotalsPin totalsOf(const RocketSceneSnapshot&              snapshot,
                                     const std::map<Uuid, std::size_t>&      trees,
                                     std::span<const RocketComponent* const> treeOrder)
{
    MeshTotalsPin totals;
    totals.objects = snapshot.getComponentInstances().size() + snapshot.getMotorInstances().size();
    for (const RocketSceneSnapshot::ComponentInstance& instance : snapshot.getComponentInstances())
    {
        const auto        tree = trees.find(instance.componentId);
        const std::size_t points =
            tree == trees.end() ? 0 : finOutlinePointsOf(*treeOrder[tree->second]);
        totals.drawnVertices += instance.mesh->vertices().size();
        totals.drawnTriangles += meshTrianglesBut(instance.mesh->indices(), 2 * points);
    }
    for (const RocketSceneSnapshot::MotorInstance& instance : snapshot.getMotorInstances())
    {
        totals.drawnVertices += instance.motorMesh->vertices().size();
        totals.drawnTriangles += meshTrianglesBut(instance.motorMesh->indices(), 0);
    }
    return totals;
}

void compareTotals(const MeshTotalsPin& expected, const MeshTotalsPin& actual,
                   std::string_view what, Differences& out)
{
    if (expected.objects != actual.objects || expected.drawnVertices != actual.drawnVertices ||
        expected.drawnTriangles != actual.drawnTriangles)
    {
        out.push_back(
            std::format("{} totals: {} objects, {} vertices, {} triangles, not {}, {}, {}", what,
                        actual.objects, actual.drawnVertices, actual.drawnTriangles,
                        expected.objects, expected.drawnVertices, expected.drawnTriangles));
    }
}

/// The mesh of @p dump's part (its role's) or motor in @p component, or null.
[[nodiscard]] const MeshValues* dumpedMesh(const MeshDumpPin&               dump,
                                           const Figure3DSnapshotComponent& component)
{
    if (dump.role == "MOTOR")
    {
        return component.values.motor.has_value() ? &component.values.motor->mesh : nullptr;
    }
    const auto part = std::ranges::find(component.values.parts, dump.role, &MeshPartValues::role);
    return part == component.values.parts.end() ? nullptr : &part->mesh;
}

/// The differences of the case @p pin's dumps from @p actual.
void compareDumps(const MeshCasePin& pin, const Figure3DSnapshotValues& actual, Differences& out)
{
    for (const MeshDumpPin& dump : pin.dumps)
    {
        const std::string what = std::format("{} dump {} {}", pin.name, dump.tree, dump.role);
        const Figure3DSnapshotComponent* const component = actual.find(dump.tree);
        const MeshValues* const                mesh =
            component == nullptr ? nullptr : dumpedMesh(dump, *component);
        if (mesh == nullptr)
        {
            out.push_back(std::format("{}: not drawn", what));
            continue;
        }
        const std::size_t faceLimit =
            dump.role == "MOTOR" ? 0 : 2 * component->values.finOutlinePoints;
        for (std::string& difference : meshDumpDifferences(dump, *mesh, faceLimit, what))
        {
            out.push_back(std::move(difference));
        }
    }
}

/// The quality named @p name, or nullopt.
[[nodiscard]] std::optional<MeshPinQuality> qualityNamed(std::string_view name) noexcept
{
    for (const MeshPinQuality quality :
         {MeshPinQuality::LOW, MeshPinQuality::MEDIUM, MeshPinQuality::HIGH})
    {
        if (meshPinQualityName(quality) == name)
        {
            return quality;
        }
    }
    return std::nullopt;
}

/// The pointer @p entry's segments ("/a/b/c": a, b, c).
[[nodiscard]] std::vector<std::string_view> segmentsOf(std::string_view entry)
{
    std::vector<std::string_view> segments;
    std::size_t                   begin = entry.starts_with('/') ? 1 : 0;
    while (begin <= entry.size())
    {
        const std::size_t end = std::min(entry.find('/', begin), entry.size());
        segments.push_back(entry.substr(begin, end - begin));
        begin = end + 1;
    }
    return segments;
}

}  // namespace

MeshInstanceValues meshInstanceValuesOf(const Matrix4f& model, const Mesh& mesh)
{
    MeshInstanceValues values;
    std::ranges::copy(model.data(), values.model.begin());
    const float minX = mesh.boundsMin().x;
    const float minY = mesh.boundsMin().y;
    const float minZ = mesh.boundsMin().z;
    const float maxX = mesh.boundsMax().x;
    const float maxY = mesh.boundsMax().y;
    const float maxZ = mesh.boundsMax().z;
    // JOML's Matrix4f.transformAab(minX, minY, minZ, maxX, maxY, maxZ, outMin, outMax).
    const auto [xminx, xmaxx] = ordered(model.m00() * minX, model.m00() * maxX);
    const auto [xminy, xmaxy] = ordered(model.m01() * minX, model.m01() * maxX);
    const auto [xminz, xmaxz] = ordered(model.m02() * minX, model.m02() * maxX);
    const auto [yminx, ymaxx] = ordered(model.m10() * minY, model.m10() * maxY);
    const auto [yminy, ymaxy] = ordered(model.m11() * minY, model.m11() * maxY);
    const auto [yminz, ymaxz] = ordered(model.m12() * minY, model.m12() * maxY);
    const auto [zminx, zmaxx] = ordered(model.m20() * minZ, model.m20() * maxZ);
    const auto [zminy, zmaxy] = ordered(model.m21() * minZ, model.m21() * maxZ);
    const auto [zminz, zmaxz] = ordered(model.m22() * minZ, model.m22() * maxZ);
    values.worldAabb = {xminx + yminx + zminx + model.m30(), xminy + yminy + zminy + model.m31(),
                        xminz + yminz + zminz + model.m32(), xmaxx + ymaxx + zmaxx + model.m30(),
                        xmaxy + ymaxy + zmaxy + model.m31(), xmaxz + ymaxz + zmaxz + model.m32()};
    return values;
}

std::size_t finOutlinePointsOf(const RocketComponent& component)
{
    const auto* const finSet = dynamic_cast<const FinSet*>(&component);
    if (finSet == nullptr)
    {
        return 0;
    }
    const std::size_t points = finSet->generateContinuousFinAndTabShape().size();
    return points >= 3 ? points : 0;
}

std::size_t meshTrianglesBut(std::span<const std::uint32_t> indices, std::size_t faceLimit)
{
    std::size_t triangles = 0;
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        if (indices[i] >= faceLimit || indices[i + 1] >= faceLimit || indices[i + 2] >= faceLimit)
        {
            ++triangles;
        }
    }
    return triangles;
}

const Figure3DSnapshotComponent* Figure3DSnapshotValues::find(std::size_t tree) const
{
    const auto found = std::ranges::find(components, tree, &Figure3DSnapshotComponent::tree);
    return found == components.end() ? nullptr : &*found;
}

Figure3DSnapshotValues figure3DSnapshotValuesOf(const RocketSceneSnapshot&              snapshot,
                                                std::span<const RocketComponent* const> treeOrder)
{
    Figure3DSnapshotValues out;
    out.configuration = snapshot.getFlightConfigurationId().toString();
    const std::map<Uuid, std::size_t>                trees = treeIndices(treeOrder);
    std::map<std::size_t, Figure3DSnapshotComponent> byTree;

    const std::span<const RocketSceneSnapshot::ComponentInstance> parts =
        snapshot.getComponentInstances();
    std::set<Uuid> seenParts;
    for (const auto& [begin, end] : runsOf(
             parts,
             [](const RocketSceneSnapshot::ComponentInstance& entry) { return entry.componentId; }))
    {
        Figure3DSnapshotComponent* const component = componentOf(
            parts[begin].componentId, trees, seenParts, byTree, out.problems, "the parts");
        if (component != nullptr)
        {
            component->values.finOutlinePoints = finOutlinePointsOf(*treeOrder[component->tree]);
            readComponentEntries(parts.subspan(begin, end - begin), component->values, out.problems,
                                 std::format("component {}", component->tree));
        }
    }

    const std::span<const RocketSceneSnapshot::MotorInstance> motors = snapshot.getMotorInstances();
    std::set<Uuid>                                            seenMotors;
    for (const auto& [begin, end] : runsOf(
             motors, [](const RocketSceneSnapshot::MotorInstance& entry) { return entry.mountId; }))
    {
        Figure3DSnapshotComponent* const component = componentOf(
            motors[begin].mountId, trees, seenMotors, byTree, out.problems, "the motors");
        if (component != nullptr)
        {
            component->values.finOutlinePoints = finOutlinePointsOf(*treeOrder[component->tree]);
            component->values.motor =
                motorEntriesValues(motors.subspan(begin, end - begin), out.problems,
                                   std::format("component {} motor", component->tree));
            component->motor = snapshotMotorOf(*motors[begin].motor);
        }
    }

    for (auto& [tree, component] : byTree)
    {
        out.components.push_back(std::move(component));
    }
    out.totals = totalsOf(snapshot, trees, treeOrder);
    return out;
}

std::vector<std::string> figure3DSnapshotComponentDifferences(
    const MeshComponentPin& expected, const Figure3DSnapshotComponent& actual)
{
    Differences out = meshComponentDifferences(expected, actual.values);
    if (expected.motor.has_value() && actual.motor.has_value())
    {
        compareMotorIdentity(*expected.motor, *actual.motor,
                             std::format("component {} '{}'", expected.tree, expected.name), out);
    }
    return out;
}

std::vector<std::string> figure3DSnapshotDifferences(const MeshSnapshotPin&        pin,
                                                     const Figure3DSnapshotValues& actual,
                                                     std::string_view              what)
{
    Differences out;
    append(out, what, actual.problems);
    if (pin.configuration != actual.configuration)
    {
        out.push_back(std::format("{}: the configuration {}, not {}", what, actual.configuration,
                                  pin.configuration));
    }
    for (const MeshComponentPin& expected : pin.components)
    {
        const Figure3DSnapshotComponent* const component = actual.find(expected.tree);
        if (component == nullptr)
        {
            out.push_back(
                std::format("{}: component {} '{}' not drawn", what, expected.tree, expected.name));
            continue;
        }
        append(out, what, figure3DSnapshotComponentDifferences(expected, *component));
    }
    for (const Figure3DSnapshotComponent& component : actual.components)
    {
        if (pin.find(component.tree) == nullptr)
        {
            out.push_back(
                std::format("{}: draws component {}, which the pin has not", what, component.tree));
        }
    }
    compareTotals(pin.totals, actual.totals, what, out);
    return out;
}

std::vector<std::string> figure3DCaseSnapshotDifferences(
    const MeshCasePin& pin, std::span<const std::size_t> lineComponents,
    const Figure3DSnapshotValues& actual)
{
    Differences out;
    append(out, pin.name, actual.problems);
    if (lineComponents.size() != pin.components.size())
    {
        out.push_back(std::format("{}: {} components for {} lines", pin.name, lineComponents.size(),
                                  pin.components.size()));
        return out;
    }
    std::set<std::size_t> recordedTrees;
    for (std::size_t line = 0; line < pin.components.size(); ++line)
    {
        if (!pin.components[line].recorded)
        {
            continue;
        }
        const std::size_t tree = lineComponents[line];
        recordedTrees.insert(tree);
        const auto record = std::ranges::find(pin.recorded, tree, &MeshComponentPin::tree);
        const Figure3DSnapshotComponent* const component = actual.find(tree);
        if (record == pin.recorded.end())
        {
            if (component != nullptr)
            {
                out.push_back(
                    std::format("{}: draws component {}, which the pin does not", pin.name, tree));
            }
            continue;
        }
        if (component == nullptr)
        {
            out.push_back(std::format("{}: component {} not drawn", pin.name, tree));
            continue;
        }
        append(out, pin.name, figure3DSnapshotComponentDifferences(*record, *component));
    }
    for (const MeshComponentPin& record : pin.recorded)
    {
        if (!recordedTrees.contains(record.tree))
        {
            out.push_back(std::format("{}: a record of component {}, of no recorded line", pin.name,
                                      record.tree));
        }
    }
    compareDumps(pin, actual, out);
    if (pin.totals.has_value())
    {
        compareTotals(*pin.totals, actual.totals, pin.name, out);
    }
    else
    {
        out.push_back(std::format("{}: no totals", pin.name));
    }
    return out;
}

std::vector<std::size_t> figure3DCaseLineTrees(std::span<RocketComponent* const> lineComponents,
                                               std::span<const RocketComponent* const> treeOrder)
{
    std::vector<std::size_t> trees;
    trees.reserve(lineComponents.size());
    for (const RocketComponent* const component : lineComponents)
    {
        const auto found = std::ranges::find(treeOrder, component);
        trees.push_back(static_cast<std::size_t>(found - treeOrder.begin()));
    }
    return trees;
}

MeshDumpPin axisArrowDumpWithFixesOf109And110(MeshDumpPin dump, std::size_t shaftVertices,
                                              double shaftLength)
{
    std::set<std::uint32_t> aftCap;
    for (std::size_t i = 0; i < dump.vertices.size(); ++i)
    {
        MeshVertexPin& vertex = dump.vertices.at(i);
        if (vertex.surface == surfaceIdValue(SurfaceId::OUTSIDE))
        {
            vertex.normal[0] = -vertex.normal[0];
        }
        else if (i < shaftVertices && vertex.surface == surfaceIdValue(SurfaceId::FORE) &&
                 static_cast<float>(vertex.position[0]) == static_cast<float>(shaftLength / 2.0))
        {
            vertex.surface = surfaceIdValue(SurfaceId::AFT);
            vertex.normal  = {1.0, 0.0, 0.0};
            aftCap.insert(static_cast<std::uint32_t>(i));
        }
    }
    for (std::size_t t = 0; t + 2 < dump.indices.size(); t += 3)
    {
        if (aftCap.contains(dump.indices[t]) && aftCap.contains(dump.indices[t + 1]) &&
            aftCap.contains(dump.indices[t + 2]))
        {
            std::swap(dump.indices[t + 1], dump.indices[t + 2]);
        }
    }
    return dump;
}

std::optional<std::vector<std::string>> figure3DPrimitiveDifferences(const MeshCasePin& pin)
{
    Differences out;
    if (pin.name == "sphere" && pin.dumps.size() == 1 && pin.arguments.size() == 3 &&
        pin.mesh.has_value())
    {
        const MeshValues mesh = meshValuesOf(SphereGenerator::create(
            static_cast<float>(pin.arguments[0]), static_cast<int>(pin.arguments[1]),
            static_cast<int>(pin.arguments[2])));
        out                   = meshDumpDifferences(pin.dumps.front(), mesh, 0, pin.name);
        for (std::string& difference :
             meshDigestDifferences(*pin.mesh, computeMeshDigest(mesh, 0), pin.name))
        {
            out.push_back(std::move(difference));
        }
        return out;
    }
    if (pin.name == "axis-arrow" && pin.dumps.size() == 1 && pin.arguments.size() == 4)
    {
        const MeshValues mesh = meshValuesOf(AxesGenerator::createArrowMesh(
            static_cast<float>(pin.arguments[0]), static_cast<float>(pin.arguments[1]),
            static_cast<float>(pin.arguments[2]), static_cast<float>(pin.arguments[3])));
        // The shaft: a filled cylinder of the MEDIUM count, 24 segments, 4 n + 6 vertices.
        constexpr std::size_t kShaftVertices = (4 * 24) + 6;
        out                                  = meshDumpDifferences(
            axisArrowDumpWithFixesOf109And110(pin.dumps.front(), kShaftVertices, pin.arguments[0]),
            mesh, 0, pin.name);
        if (meshDumpDifferences(pin.dumps.front(), mesh, 0, pin.name).empty())
        {
            out.push_back(std::format("{}: OpenRocket's own arrow, without the fixes", pin.name));
        }
        return out;
    }
    return std::nullopt;
}

std::string figure3DFixName(const MeshToolFixEntriesPin& entries)
{
    return entries.bug != 0 ? std::to_string(entries.bug) : entries.decision;
}

std::set<std::pair<std::optional<MeshPinQuality>, std::size_t>> figure3DFixTargets(
    std::span<const MeshToolFixEntriesPin> fixes, std::string_view fix, std::string_view collection)
{
    std::set<std::pair<std::optional<MeshPinQuality>, std::size_t>> targets;
    for (const MeshToolFixEntriesPin& entries : fixes)
    {
        if (figure3DFixName(entries) != fix)
        {
            continue;
        }
        for (const std::string& entry : entries.entries)
        {
            const std::vector<std::string_view> segments = segmentsOf(entry);
            std::optional<MeshPinQuality>       quality;
            if (segments.size() >= 2 && segments[0] == "qualities")
            {
                quality = qualityNamed(segments[1]);
            }
            for (std::size_t i = 0; i + 1 < segments.size(); ++i)
            {
                if (segments[i] == collection)
                {
                    targets.emplace(quality, std::stoull(std::string(segments[i + 1])));
                    break;
                }
            }
        }
    }
    return targets;
}

std::set<MeshPinQuality> figure3DFixTotals(std::span<const MeshToolFixEntriesPin> fixes,
                                           std::string_view                       fix)
{
    std::set<MeshPinQuality> qualities;
    for (const MeshToolFixEntriesPin& entries : fixes)
    {
        if (figure3DFixName(entries) != fix)
        {
            continue;
        }
        for (const std::string& entry : entries.entries)
        {
            const std::vector<std::string_view> segments = segmentsOf(entry);
            if (segments.size() >= 3 && segments[0] == "qualities" && segments[2] == "totals")
            {
                if (const std::optional<MeshPinQuality> quality = qualityNamed(segments[1]))
                {
                    qualities.insert(*quality);
                }
            }
        }
    }
    return qualities;
}

}  // namespace QtRocket::Test
