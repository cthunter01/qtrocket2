#include "figure3d/Figure3DMeshPins.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// A member of the family that is missing or of the wrong type, or a document that does not
/// match: thrown by the readers below and turned into the Error of the parse, so that the
/// readers read straight on.
class MeshPinsFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

constexpr std::array<std::pair<MeshPinQuality, std::string_view>, 3> kQualityNames{{
    {MeshPinQuality::LOW, "LOW"},
    {MeshPinQuality::MEDIUM, "MEDIUM"},
    {MeshPinQuality::HIGH, "HIGH"},
}};

/// The member @p key of the object @p object.
[[nodiscard]] const Json& member(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw MeshPinsFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] std::string stringOf(const Json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw MeshPinsFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

[[nodiscard]] bool booleanOf(const Json& value, std::string_view what)
{
    if (!value.is_boolean())
    {
        throw MeshPinsFormatError(std::format("{} is not a boolean", what));
    }
    return value.get<bool>();
}

[[nodiscard]] long long integerOf(const Json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw MeshPinsFormatError(std::format("{} is not an integer", what));
    }
    return value.get<long long>();
}

/// A non-negative integer.
[[nodiscard]] std::size_t countOf(const Json& value, std::string_view what)
{
    const long long number = integerOf(value, what);
    if (number < 0)
    {
        throw MeshPinsFormatError(std::format("{} is negative", what));
    }
    return static_cast<std::size_t>(number);
}

/// A number, or "NaN".
[[nodiscard]] double numberOf(const Json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw MeshPinsFormatError(std::format("{} is not a number", what));
    }
    return *number;
}

/// Refuses @p value unless it is an array of @p size elements (of any size when @p size is
/// nullopt).
void requireArray(const Json& value, std::string_view what,
                  std::optional<std::size_t> size = std::nullopt)
{
    if (!value.is_array())
    {
        throw MeshPinsFormatError(std::format("{} is not an array", what));
    }
    if (size.has_value() && value.size() != *size)
    {
        throw MeshPinsFormatError(
            std::format("{} has {} elements, not {}", what, value.size(), *size));
    }
}

/// The member @p key of the object @p object, which must be an array.
[[nodiscard]] const Json& arrayMember(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    requireArray(value, key);
    return value;
}

/// The @p N numbers of the array @p value.
template <std::size_t N>
[[nodiscard]] std::array<double, N> numbersOf(const Json& value, std::string_view what)
{
    requireArray(value, what, N);
    std::array<double, N> numbers{};
    for (std::size_t i = 0; i < N; ++i)
    {
        numbers.at(i) = numberOf(value.at(i), what);
    }
    return numbers;
}

[[nodiscard]] MeshPinQuality qualityOf(std::string_view name)
{
    for (const auto& [quality, qualityName] : kQualityNames)
    {
        if (qualityName == name)
        {
            return quality;
        }
    }
    throw MeshPinsFormatError(std::format("{} is no quality", name));
}

[[nodiscard]] int surfaceIdNamed(std::string_view name)
{
    for (std::size_t id = 0; id < kMeshSurfaceNames.size(); ++id)
    {
        if (kMeshSurfaceNames.at(id) == name)
        {
            return static_cast<int>(id);
        }
    }
    throw MeshPinsFormatError(std::format("{} is no surface", name));
}

[[nodiscard]] int surfaceIdOf(const Json& value)
{
    const long long id = integerOf(value, "a surface id");
    if (id < 0 || std::cmp_greater_equal(id, kMeshSurfaceNames.size()))
    {
        throw MeshPinsFormatError(std::format("a surface id {}", id));
    }
    return static_cast<int>(id);
}

/// The vertex of the nine values of @p row from @p first on: x, y, z, nx, ny, nz, u, v, surface.
[[nodiscard]] MeshVertexPin vertexOf(const Json& row, std::size_t first)
{
    MeshVertexPin vertex;
    for (std::size_t i = 0; i < 3; ++i)
    {
        vertex.position.at(i) = numberOf(row.at(first + i), "a position");
        vertex.normal.at(i)   = numberOf(row.at(first + 3 + i), "a normal");
    }
    vertex.uv      = {numberOf(row.at(first + 6), "a u"), numberOf(row.at(first + 7), "a v")};
    vertex.surface = surfaceIdOf(row.at(first + 8));
    return vertex;
}

[[nodiscard]] MeshSamplePin sampleOf(const Json& row)
{
    requireArray(row, "a sample", 10);
    return MeshSamplePin{.index  = countOf(row.at(0), "a sample's index"),
                         .vertex = vertexOf(row, 1)};
}

[[nodiscard]] MeshSurfacePin surfaceOf(const Json& value)
{
    MeshSurfacePin surface;
    surface.vertices     = countOf(member(value, "vertices"), "a surface's vertices");
    surface.triangles    = countOf(member(value, "triangles"), "a surface's triangles");
    surface.sumPosition  = numbersOf<3>(member(value, "sumPosition"), "sumPosition");
    surface.sumNormal    = numbersOf<3>(member(value, "sumNormal"), "sumNormal");
    surface.sumUv        = numbersOf<2>(member(value, "sumUv"), "sumUv");
    surface.area         = numberOf(member(value, "area"), "an area");
    surface.orientedArea = numbersOf<3>(member(value, "orientedArea"), "orientedArea");
    surface.degenerate   = countOf(member(value, "degenerate"), "degenerate");
    surface.flipped      = countOf(member(value, "flipped"), "flipped");
    if (value.contains("fragile"))
    {
        surface.fragile = countOf(value.at("fragile"), "fragile");
    }
    return surface;
}

[[nodiscard]] std::uint64_t hashOf(const Json& value)
{
    const std::string text = stringOf(value, "an index hash");
    if (text.size() != 16 || text.find_first_not_of("0123456789abcdef") != std::string::npos)
    {
        throw MeshPinsFormatError(std::format("{} is no index hash", text));
    }
    return std::stoull(text, nullptr, 16);
}

[[nodiscard]] MeshDigestPin digestOf(const Json& value)
{
    MeshDigestPin digest;
    digest.vertices      = countOf(member(value, "vertices"), "a digest's vertices");
    digest.triangles     = countOf(member(value, "triangles"), "a digest's triangles");
    digest.bounds        = numbersOf<6>(member(value, "bounds"), "bounds");
    digest.indexHash     = hashOf(member(value, "indexHash"));
    const Json& surfaces = member(value, "surfaces");
    if (!surfaces.is_object())
    {
        throw MeshPinsFormatError("surfaces is not an object");
    }
    for (const auto& [name, surface] : surfaces.items())
    {
        if (name != "java")
        {
            digest.surfaces.emplace(surfaceIdNamed(name), surfaceOf(surface));
        }
    }
    for (const Json& sample : arrayMember(value, "samples"))
    {
        digest.samples.push_back(sampleOf(sample));
    }
    return digest;
}

[[nodiscard]] MeshInstancePin instanceOf(const Json& value)
{
    return MeshInstancePin{.model     = numbersOf<16>(member(value, "model"), "a model matrix"),
                           .worldAabb = numbersOf<6>(member(value, "worldAabb"), "worldAabb")};
}

[[nodiscard]] std::vector<MeshInstancePin> instancesOf(const Json& value)
{
    std::vector<MeshInstancePin> instances;
    for (const Json& instance : arrayMember(value, "instances"))
    {
        instances.push_back(instanceOf(instance));
    }
    return instances;
}

[[nodiscard]] FinFacePin faceOf(const Json& value)
{
    FinFacePin face;
    face.points     = countOf(member(value, "points"), "a face's points");
    face.welded     = countOf(member(value, "welded"), "a face's welded points");
    face.triangles  = countOf(member(value, "triangles"), "a face's triangles");
    face.area       = numberOf(member(value, "area"), "a face's area");
    face.clockwise  = countOf(member(value, "clockwise"), "clockwise");
    face.degenerate = countOf(member(value, "degenerate"), "a face's degenerate");
    face.perimeter  = numberOf(member(value, "perimeter"), "a perimeter");
    return face;
}

[[nodiscard]] MeshMotorPin motorOf(const Json& value)
{
    MeshMotorPin motor;
    motor.manufacturer = stringOf(member(value, "manufacturer"), "a manufacturer");
    motor.designation  = stringOf(member(value, "designation"), "a designation");
    motor.digest       = stringOf(member(value, "digest"), "a motor's digest");
    motor.length       = numberOf(member(value, "length"), "a motor's length");
    motor.diameter     = numberOf(member(value, "diameter"), "a motor's diameter");
    motor.mesh         = digestOf(member(value, "mesh"));
    motor.instances    = instancesOf(value);
    return motor;
}

[[nodiscard]] MeshComponentPin componentOf(const Json& value)
{
    MeshComponentPin component;
    component.tree      = countOf(member(value, "tree"), "a tree index");
    component.className = stringOf(member(value, "class"), "a class");
    component.name      = stringOf(member(value, "name"), "a name");
    for (const Json& part : arrayMember(value, "parts"))
    {
        component.parts.push_back(MeshPartPin{.role   = stringOf(member(part, "role"), "a role"),
                                              .digest = digestOf(part)});
    }
    component.instances = instancesOf(value);
    if (value.contains("face"))
    {
        component.face = faceOf(value.at("face"));
    }
    if (value.contains("motor"))
    {
        component.motor = motorOf(value.at("motor"));
    }
    return component;
}

[[nodiscard]] std::vector<MeshComponentPin> componentsOf(const Json& value)
{
    std::vector<MeshComponentPin> components;
    for (const Json& component : arrayMember(value, "components"))
    {
        components.push_back(componentOf(component));
    }
    return components;
}

[[nodiscard]] MeshTotalsPin totalsOf(const Json& totals)
{
    return MeshTotalsPin{
        .objects        = countOf(member(totals, "objects"), "objects"),
        .drawnVertices  = countOf(member(totals, "drawnVertices"), "drawnVertices"),
        .drawnTriangles = countOf(member(totals, "drawnTriangles"), "drawnTriangles")};
}

[[nodiscard]] MeshSnapshotPin snapshotOf(const Json& value)
{
    MeshSnapshotPin snapshot;
    snapshot.configuration = stringOf(member(value, "configuration"), "a configuration");
    snapshot.components    = componentsOf(value);
    snapshot.totals        = totalsOf(member(value, "totals"));
    return snapshot;
}

/// A fix's identity: its "bug" number, or its "decision" (and bug 0).
void identityOf(const Json& value, int& bug, std::string& decision)
{
    if (value.contains("bug"))
    {
        bug = static_cast<int>(integerOf(value.at("bug"), "a bug"));
    }
    else
    {
        decision = stringOf(member(value, "decision"), "a decision");
    }
}

[[nodiscard]] std::vector<MeshToolFixEntriesPin> toolFixEntriesOf(const Json& document)
{
    std::vector<MeshToolFixEntriesPin> fixes;
    for (const Json& value : arrayMember(document, "toolFixes"))
    {
        MeshToolFixEntriesPin fix;
        identityOf(value, fix.bug, fix.decision);
        for (const Json& entry : arrayMember(value, "entries"))
        {
            fix.entries.push_back(stringOf(entry, "an entry"));
        }
        fixes.push_back(std::move(fix));
    }
    return fixes;
}

/// RFC 6901's escape of a key.
[[nodiscard]] std::string pointerToken(std::string_view key)
{
    std::string token;
    for (const char c : key)
    {
        if (c == '~')
        {
            token += "~0";
        }
        else if (c == '/')
        {
            token += "~1";
        }
        else
        {
            token += c;
        }
    }
    return token;
}

void collectJavaPointers(const Json& value, const std::string& pointer,
                         std::vector<std::string>& pointers)
{
    if (value.is_array())
    {
        for (std::size_t i = 0; i < value.size(); ++i)
        {
            // Only an object can hold a Java value: a list of numbers is passed by.
            if (value.at(i).is_structured())
            {
                collectJavaPointers(value.at(i), std::format("{}/{}", pointer, i), pointers);
            }
        }
        return;
    }
    if (!value.is_object())
    {
        return;
    }
    if (value.contains("java"))
    {
        for (const auto& [key, java] : value.at("java").items())
        {
            const std::string here = std::format("{}/{}", pointer, pointerToken(key));
            const auto        own  = value.find(key);
            if (own != value.end() && own->is_array() && java.is_object())
            {
                for (const auto& [index, element] : java.items())
                {
                    pointers.push_back(std::format("{}/{}", here, index));
                }
            }
            else
            {
                pointers.push_back(here);
            }
        }
    }
    for (const auto& [key, child] : value.items())
    {
        if (key != "java")
        {
            collectJavaPointers(child, std::format("{}/{}", pointer, pointerToken(key)), pointers);
        }
    }
}

/// Java's element @p element in place of QtRocket's @p target: a row (a sample, a dumped vertex)
/// whose values are null where Java's equal QtRocket's, anything else whole.
void applyJavaElement(Json& target, const Json& element)
{
    if (target.is_array() && element.is_array() && target.size() == element.size())
    {
        for (std::size_t i = 0; i < element.size(); ++i)
        {
            if (!element.at(i).is_null())
            {
                target.at(i) = element.at(i);
            }
        }
        return;
    }
    target = element;
}

/// withJavaValues() of @p value, in place: the children first (Java's values hold no "java").
void applyJavaValues(Json& value)
{
    if (value.is_array())
    {
        for (Json& element : value)
        {
            applyJavaValues(element);
        }
        return;
    }
    if (!value.is_object())
    {
        return;
    }
    Json java;
    if (value.contains("java"))
    {
        java = value.at("java");
        value.erase("java");
    }
    for (Json& child : value)
    {
        applyJavaValues(child);
    }
    if (!java.is_object())
    {
        return;
    }
    for (const auto& [key, javaValue] : java.items())
    {
        const auto own = value.find(key);
        if (own != value.end() && own->is_array() && javaValue.is_object())
        {
            for (const auto& [index, element] : javaValue.items())
            {
                if (index.empty() || index.find_first_not_of("0123456789") != std::string::npos)
                {
                    throw MeshPinsFormatError(std::format("a Java element {} of {}", index, key));
                }
                const std::size_t i = std::stoull(index);
                if (i >= own->size())
                {
                    throw MeshPinsFormatError(std::format("a Java element {} of {}", index, key));
                }
                applyJavaElement(own->at(i), element);
            }
        }
        else if (javaValue.is_null())
        {
            value.erase(key);
        }
        else
        {
            value[key] = javaValue;
        }
    }
}

/// The selected Java values of @p java (an object's "java") applied to its object @p value at
/// @p pointer (applySelectedJavaValues()): a list's elements by their pointers, any other value by
/// its key's.
void applySelectedJavaObject(Json& value, const Json& java, const std::string& pointer,
                             const std::set<std::string, std::less<>>& selected,
                             std::size_t&                              applied)
{
    for (const auto& [key, javaValue] : java.items())
    {
        const std::string here = std::format("{}/{}", pointer, pointerToken(key));
        const auto        own  = value.find(key);
        if (own != value.end() && own->is_array() && javaValue.is_object())
        {
            for (const auto& [index, element] : javaValue.items())
            {
                if (index.empty() || index.find_first_not_of("0123456789") != std::string::npos ||
                    std::stoull(index) >= own->size())
                {
                    throw MeshPinsFormatError(std::format("a Java element {} of {}", index, key));
                }
                if (selected.contains(std::format("{}/{}", here, index)))
                {
                    applyJavaElement(own->at(std::stoull(index)), element);
                    ++applied;
                }
            }
        }
        else if (selected.contains(here))
        {
            if (javaValue.is_null())
            {
                value.erase(key);
            }
            else
            {
                value[key] = javaValue;
            }
            ++applied;
        }
    }
}

/// withJavaValuesOf() of @p value, in place: the "java" of every object dropped, its values
/// applied where their pointers are @p selected (as applyJavaValues() applies them all), the
/// children first; @p applied counts the values applied.
void applySelectedJavaValues(Json& value, const std::string& pointer,
                             const std::set<std::string, std::less<>>& selected,
                             std::size_t&                              applied)
{
    if (value.is_array())
    {
        for (std::size_t i = 0; i < value.size(); ++i)
        {
            applySelectedJavaValues(value.at(i), std::format("{}/{}", pointer, i), selected,
                                    applied);
        }
        return;
    }
    if (!value.is_object())
    {
        return;
    }
    Json java;
    if (value.contains("java"))
    {
        java = value.at("java");
        value.erase("java");
    }
    for (auto child = value.begin(); child != value.end(); ++child)
    {
        applySelectedJavaValues(child.value(),
                                std::format("{}/{}", pointer, pointerToken(child.key())), selected,
                                applied);
    }
    if (java.is_object())
    {
        applySelectedJavaObject(value, java, pointer, selected, applied);
    }
}

/// Refuses @p fixes unless their entries are exactly the pointers of @p document's Java values.
void checkJavaPointers(const Json& document, const std::vector<MeshToolFixEntriesPin>& fixes)
{
    std::set<std::string> entries;
    for (const MeshToolFixEntriesPin& fix : fixes)
    {
        entries.insert(fix.entries.begin(), fix.entries.end());
    }
    const std::vector<std::string> pointers = javaValuePointers(document);
    const std::set<std::string>    java(pointers.begin(), pointers.end());
    for (const std::string& entry : entries)
    {
        if (!java.contains(entry))
        {
            throw MeshPinsFormatError(std::format("the entry {} has no Java value", entry));
        }
    }
    for (const std::string& pointer : java)
    {
        if (!entries.contains(pointer))
        {
            throw MeshPinsFormatError(std::format("the Java value {} is no fix's entry", pointer));
        }
    }
}

void checkHead(const Json& document, std::string_view schema)
{
    if (stringOf(member(document, "schema"), "the schema") != schema)
    {
        throw MeshPinsFormatError(std::format(R"(not the schema "{}")", schema));
    }
    const long long version = integerOf(member(document, "schemaVersion"), "the schema version");
    if (version != kFigure3DMeshPinsSchemaVersion)
    {
        throw MeshPinsFormatError(
            std::format("schema version {}, not {}", version, kFigure3DMeshPinsSchemaVersion));
    }
}

[[nodiscard]] MeshDesignPin designOf(const Json& document)
{
    checkHead(document, "figure3d-meshes");
    MeshDesignPin design;
    design.design     = stringOf(member(document, "design"), "the design");
    design.kind       = stringOf(member(document, "kind"), "the kind");
    design.file       = stringOf(member(document, "file"), "the file");
    const Json& value = member(document, "qualities");
    if (!value.is_object() || value.empty())
    {
        throw MeshPinsFormatError("no qualities");
    }
    for (const auto& [name, snapshot] : value.items())
    {
        design.qualities.emplace(qualityOf(name), snapshotOf(snapshot));
    }
    design.toolFixes = toolFixEntriesOf(document);
    checkJavaPointers(document, design.toolFixes);
    return design;
}

[[nodiscard]] MeshCaseComponentPin caseComponentOf(const Json& value)
{
    MeshCaseComponentPin component;
    component.stage     = countOf(member(value, "stage"), "a stage");
    component.depth     = countOf(member(value, "depth"), "a depth");
    component.className = stringOf(member(value, "class"), "a class");
    for (const Json& property : arrayMember(value, "properties"))
    {
        requireArray(property, "a property", 2);
        component.properties.emplace_back(stringOf(property.at(0), "a property's name"),
                                          stringOf(property.at(1), "a property's value"));
    }
    component.recorded = booleanOf(member(value, "recorded"), "recorded");
    component.dumped   = booleanOf(member(value, "dumped"), "dumped");
    return component;
}

[[nodiscard]] MeshDumpPin dumpOf(const Json& value)
{
    MeshDumpPin dump;
    dump.tree = countOf(member(value, "tree"), "a dump's tree index");
    dump.role = stringOf(member(value, "role"), "a dump's role");
    for (const Json& row : arrayMember(value, "vertices"))
    {
        requireArray(row, "a dumped vertex", 9);
        dump.vertices.push_back(vertexOf(row, 0));
    }
    const Json& indices = arrayMember(value, "indices");
    if (indices.size() % 3 != 0)
    {
        throw MeshPinsFormatError(std::format("{} indices", indices.size()));
    }
    for (const Json& index : indices)
    {
        const std::size_t number = countOf(index, "an index");
        if (number >= dump.vertices.size())
        {
            throw MeshPinsFormatError(
                std::format("an index {} of {} vertices", number, dump.vertices.size()));
        }
        dump.indices.push_back(static_cast<std::uint32_t>(number));
    }
    return dump;
}

void readCaseInputs(const Json& inputs, MeshCasePin& pin)
{
    pin.kind = stringOf(member(inputs, "kind"), "a case's kind");
    if (!member(inputs, "quality").is_null())
    {
        pin.quality = qualityOf(stringOf(inputs.at("quality"), "a case's quality"));
    }
    if (pin.kind == "case")
    {
        for (const Json& stage : arrayMember(inputs, "stages"))
        {
            pin.stagesActive.push_back(booleanOf(member(stage, "active"), "a stage's activity"));
        }
        if (pin.stagesActive.empty() || !pin.stagesActive.front())
        {
            throw MeshPinsFormatError(std::format("case {}: no active first stage", pin.name));
        }
        for (const Json& component : arrayMember(inputs, "components"))
        {
            pin.components.push_back(caseComponentOf(component));
            if (pin.components.back().stage >= pin.stagesActive.size())
            {
                throw MeshPinsFormatError(
                    std::format("case {}: a component of no stage", pin.name));
            }
        }
        return;
    }
    if (pin.kind != "primitive")
    {
        throw MeshPinsFormatError(std::format("a case of the kind {}", pin.kind));
    }
    pin.generator = stringOf(member(inputs, "generator"), "a generator");
    for (const Json& argument : arrayMember(inputs, "arguments"))
    {
        pin.arguments.push_back(numberOf(argument, "an argument"));
    }
}

[[nodiscard]] MeshCasePin caseOf(const Json& value)
{
    MeshCasePin pin;
    pin.name = stringOf(member(value, "name"), "a case's name");
    readCaseInputs(member(value, "inputs"), pin);
    const Json& result = member(value, "result");
    if (pin.kind == "primitive")
    {
        pin.mesh = digestOf(member(result, "mesh"));
        pin.dumps.push_back(dumpOf(member(result, "dump")));
        return pin;
    }
    pin.recorded = componentsOf(result);
    pin.totals   = totalsOf(member(result, "totals"));
    for (const Json& dump : arrayMember(result, "dumps"))
    {
        pin.dumps.push_back(dumpOf(dump));
    }
    if (result.contains("java") && result.at("java").contains("error"))
    {
        pin.javaError = stringOf(result.at("java").at("error"), "Java's error");
    }
    return pin;
}

[[nodiscard]] std::pair<std::vector<MeshCasePin>, std::vector<MeshToolFixEntriesPin>> casesOf(
    const Json& document)
{
    checkHead(document, "figure3d-meshes-cases");
    std::vector<MeshCasePin> cases;
    for (const Json& value : arrayMember(document, "cases"))
    {
        cases.push_back(caseOf(value));
    }
    std::vector<MeshToolFixEntriesPin> fixes = toolFixEntriesOf(document);
    checkJavaPointers(document, fixes);
    return {std::move(cases), std::move(fixes)};
}

[[nodiscard]] MeshIndexDesignPin indexDesignOf(const Json& value)
{
    MeshIndexDesignPin design;
    design.design = stringOf(member(value, "design"), "a design");
    design.kind   = stringOf(member(value, "kind"), "a kind");
    design.file   = stringOf(member(value, "file"), "a file");
    design.pins   = stringOf(member(value, "pins"), "a pins file");
    for (const Json& quality : arrayMember(value, "qualities"))
    {
        design.qualities.push_back(qualityOf(stringOf(quality, "a quality")));
    }
    if (value.contains("sameAs"))
    {
        design.sameAs = stringOf(value.at("sameAs"), "sameAs");
    }
    return design;
}

[[nodiscard]] MeshToolFixPin toolFixOf(const Json& value)
{
    MeshToolFixPin fix;
    identityOf(value, fix.bug, fix.decision);
    fix.source   = stringOf(member(value, "source"), "a fix's source");
    fix.java     = stringOf(member(value, "java"), "a fix's java");
    fix.qtrocket = stringOf(member(value, "qtrocket"), "a fix's qtrocket");
    fix.rule     = stringOf(member(value, "rule"), "a fix's rule");
    for (const Json& file : arrayMember(value, "files"))
    {
        fix.files.push_back(stringOf(file, "a fix's file"));
    }
    return fix;
}

void readIndex(const Json& document, Figure3DMeshPins& pins)
{
    checkHead(document, "figure3d-meshes-index");
    pins.schemaVersion = kFigure3DMeshPinsSchemaVersion;
    pins.openrocketCommit =
        stringOf(member(member(document, "openrocket"), "commit"), "the commit");
    for (const Json& design : arrayMember(document, "designs"))
    {
        pins.index.push_back(indexDesignOf(design));
    }
    for (const Json& fix : arrayMember(document, "toolFixes"))
    {
        pins.toolFixes.push_back(toolFixOf(fix));
    }
    for (const auto& [name, value] : member(document, "margins").items())
    {
        pins.margins.emplace(name, numberOf(value, "a margin"));
    }
    if (stringOf(member(document, "cases"), "the cases") != "cases.json")
    {
        throw MeshPinsFormatError("the cases are not cases.json");
    }
}

/// Reads @p directory/@p name.
[[nodiscard]] Json documentAt(const std::filesystem::path& directory, std::string_view name)
{
    Result<Json> document = loadGoldenJson(directory / std::filesystem::path(name));
    if (!document.has_value())
    {
        throw MeshPinsFormatError(document.error().message);
    }
    return std::move(*document);
}

/// Refuses a design's document unless it is what the index says.
void checkDocument(const MeshIndexDesignPin& listed, const MeshDesignPin& design)
{
    if (design.design != listed.design || design.kind != listed.kind || design.file != listed.file)
    {
        throw MeshPinsFormatError(std::format("{}: not the design the index lists", listed.pins));
    }
    std::vector<MeshPinQuality> qualities;
    qualities.reserve(design.qualities.size());
    for (const auto& [quality, snapshot] : design.qualities)
    {
        qualities.push_back(quality);
    }
    if (qualities != listed.qualities)
    {
        throw MeshPinsFormatError(
            std::format("{}: not the qualities the index lists", listed.pins));
    }
}

/// The identity of a fix, "104" or "O-M6-13".
[[nodiscard]] std::string fixIdentity(int bug, const std::string& decision)
{
    return bug != 0 ? std::to_string(bug) : decision;
}

/// Refuses the index's fixes unless each names exactly the documents whose fixes list it.
void checkFixFiles(const Figure3DMeshPins& pins)
{
    std::map<std::string, std::set<std::string>, std::less<>> files;
    for (const MeshIndexDesignPin& listed : pins.index)
    {
        if (!listed.sameAs.empty())
        {
            continue;
        }
        for (const MeshToolFixEntriesPin& fix : pins.documents.at(listed.design).toolFixes)
        {
            files[fixIdentity(fix.bug, fix.decision)].insert(listed.pins);
        }
    }
    for (const MeshToolFixEntriesPin& fix : pins.caseToolFixes)
    {
        files[fixIdentity(fix.bug, fix.decision)].insert("cases.json");
    }
    std::set<std::string> listedFixes;
    for (const MeshToolFixPin& fix : pins.toolFixes)
    {
        const std::string           identity = fixIdentity(fix.bug, fix.decision);
        const std::set<std::string> named(fix.files.begin(), fix.files.end());
        listedFixes.insert(identity);
        if (named != files[identity])
        {
            throw MeshPinsFormatError(std::format("fix {}: not the files that list it", identity));
        }
    }
    for (const auto& [identity, documents] : files)
    {
        if (!listedFixes.contains(identity))
        {
            throw MeshPinsFormatError(std::format("fix {} is not in the index", identity));
        }
    }
}

[[nodiscard]] Figure3DMeshPins familyOf(const std::filesystem::path& directory)
{
    Figure3DMeshPins pins;
    readIndex(documentAt(directory, "index.json"), pins);
    for (const MeshIndexDesignPin& listed : pins.index)
    {
        if (!listed.sameAs.empty())
        {
            continue;
        }
        const Result<MeshDesignPin> design =
            parseFigure3DMeshDesign(documentAt(directory, listed.pins));
        if (!design.has_value())
        {
            throw MeshPinsFormatError(std::format("{}: {}", listed.pins, design.error().message));
        }
        checkDocument(listed, *design);
        if (!pins.documents.emplace(listed.design, *design).second)
        {
            throw MeshPinsFormatError(std::format("{} is listed twice", listed.design));
        }
    }
    for (const MeshIndexDesignPin& listed : pins.index)
    {
        const MeshDesignPin* const example =
            listed.sameAs.empty() ? nullptr : pins.design(listed.sameAs);
        if (!listed.sameAs.empty() &&
            (example == nullptr || example->at(MeshPinQuality::HIGH) == nullptr ||
             listed.qualities != std::vector<MeshPinQuality>{MeshPinQuality::HIGH} ||
             listed.pins != listed.sameAs + ".json"))
        {
            throw MeshPinsFormatError(
                std::format("{}: not the snapshot of {}", listed.design, listed.sameAs));
        }
    }
    auto cases = parseFigure3DMeshCases(documentAt(directory, "cases.json"));
    if (!cases.has_value())
    {
        throw MeshPinsFormatError(std::format("cases.json: {}", cases.error().message));
    }
    pins.cases         = std::move(cases->first);
    pins.caseToolFixes = std::move(cases->second);
    checkFixFiles(pins);
    return pins;
}

/// loadFigure3DMeshDesignPins(): the index and the one document of @p design.
[[nodiscard]] Result<Figure3DMeshPins> designFamilyOf(const std::filesystem::path& directory,
                                                      std::string_view             design)
{
    Figure3DMeshPins pins;
    readIndex(documentAt(directory, "index.json"), pins);
    const auto listed = std::ranges::find(pins.index, design, &MeshIndexDesignPin::design);
    if (listed == pins.index.end())
    {
        return fail(ErrorCode::NOT_FOUND, std::format("no design {} in the index", design));
    }
    const std::string_view owner = listed->sameAs.empty() ? listed->design : listed->sameAs;
    const auto ownerListed = std::ranges::find(pins.index, owner, &MeshIndexDesignPin::design);
    if (ownerListed == pins.index.end() || !ownerListed->sameAs.empty())
    {
        throw MeshPinsFormatError(
            std::format("{}: not the snapshot of {}", listed->design, listed->sameAs));
    }
    const Result<MeshDesignPin> document =
        parseFigure3DMeshDesign(documentAt(directory, ownerListed->pins));
    if (!document.has_value())
    {
        throw MeshPinsFormatError(
            std::format("{}: {}", ownerListed->pins, document.error().message));
    }
    checkDocument(*ownerListed, *document);
    pins.documents.emplace(ownerListed->design, *document);
    if (!listed->sameAs.empty() &&
        (document->at(MeshPinQuality::HIGH) == nullptr ||
         listed->qualities != std::vector<MeshPinQuality>{MeshPinQuality::HIGH} ||
         listed->pins != listed->sameAs + ".json"))
    {
        throw MeshPinsFormatError(
            std::format("{}: not the snapshot of {}", listed->design, listed->sameAs));
    }
    return pins;
}

}  // namespace

std::string_view meshPinQualityName(MeshPinQuality quality) noexcept
{
    for (const auto& [value, name] : kQualityNames)
    {
        if (value == quality)
        {
            return name;
        }
    }
    return "?";
}

const MeshComponentPin* MeshSnapshotPin::find(std::size_t tree) const
{
    const auto found = std::ranges::find(components, tree, &MeshComponentPin::tree);
    return found == components.end() ? nullptr : &*found;
}

const MeshSnapshotPin* MeshDesignPin::at(MeshPinQuality quality) const
{
    const auto found = qualities.find(quality);
    return found == qualities.end() ? nullptr : &found->second;
}

const MeshDesignPin* Figure3DMeshPins::design(std::string_view name) const
{
    const auto listed = std::ranges::find(index, name, &MeshIndexDesignPin::design);
    if (listed == index.end())
    {
        return nullptr;
    }
    const auto found = documents.find(listed->sameAs.empty() ? name : listed->sameAs);
    return found == documents.end() ? nullptr : &found->second;
}

const MeshCasePin* Figure3DMeshPins::findCase(std::string_view name) const
{
    const auto found = std::ranges::find(cases, name, &MeshCasePin::name);
    return found == cases.end() ? nullptr : &*found;
}

Result<MeshDesignPin> parseFigure3DMeshDesign(const nlohmann::json& document)
{
    try
    {
        return designOf(document);
    }
    catch (const MeshPinsFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

Result<std::pair<std::vector<MeshCasePin>, std::vector<MeshToolFixEntriesPin>>>
parseFigure3DMeshCases(const nlohmann::json& document)
{
    try
    {
        return casesOf(document);
    }
    catch (const MeshPinsFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

Result<Figure3DMeshPins> loadFigure3DMeshPins(const std::filesystem::path& directory)
{
    try
    {
        return familyOf(directory);
    }
    catch (const MeshPinsFormatError& error)
    {
        return fail(ErrorCode::PARSE,
                    std::format("{}: {}", directory.generic_string(), error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE,
                    std::format("{}: {}", directory.generic_string(), error.what()));
    }
}

std::vector<std::string> javaValuePointers(const nlohmann::json& document)
{
    std::vector<std::string> pointers;
    collectJavaPointers(document, "", pointers);
    std::ranges::sort(pointers);
    return pointers;
}

Result<nlohmann::json> withJavaValues(const nlohmann::json& document)
{
    try
    {
        Json java = document;
        applyJavaValues(java);
        if (java.is_object() && java.contains("toolFixes"))
        {
            java["toolFixes"] = Json::array();
        }
        return java;
    }
    catch (const MeshPinsFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

Result<std::vector<std::pair<std::string, std::string>>> figure3DPinDesigns()
{
    const Result<Json> manifest = loadGoldenJson("manifest.json");
    if (!manifest.has_value())
    {
        return std::unexpected(manifest.error());
    }
    const auto name = [](std::string text) {
        std::ranges::replace(text, '-', '_');
        return text;
    };
    const auto ofKind = [&](const Json& inputs, std::string_view kind) {
        std::vector<std::string> names;
        for (const Json& input : inputs)
        {
            if (input.at("kind").get<std::string>() == kind)
            {
                names.push_back(name(input.at("name").get<std::string>()));
            }
        }
        return names;
    };
    try
    {
        std::vector<std::pair<std::string, std::string>> designs;
        const std::vector<std::string> examples = ofKind(manifest->at("inputs"), "example");
        designs.reserve(2 * examples.size());
        for (const std::string& example : examples)
        {
            designs.emplace_back(example, "example");
        }
        for (const std::string& example : examples)
        {
            designs.emplace_back("resave_" + example, "example-resave");
        }
        for (const std::string& rocket : ofKind(manifest->at("inputs"), "testrocket"))
        {
            designs.emplace_back(rocket, "testrocket");
        }
        for (const std::string_view kind : {"legacy", "coverage"})
        {
            for (const std::string& resave : ofKind(manifest->at("resaves").at("inputs"), kind))
            {
                designs.emplace_back(resave, std::string(kind));
            }
        }
        designs.emplace_back("gui_from_scratch", "gui");
        return designs;
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("manifest.json: {}", error.what()));
    }
}

const Result<Figure3DMeshPins>& figure3DMeshPins()
{
    static const Result<Figure3DMeshPins> kPins = loadFigure3DMeshPins(figure3DMeshPinsDirectory());
    return kPins;
}

std::filesystem::path figure3DMeshPinsDirectory()
{
    return goldensDir() / "gui" / "figure3d-meshes";
}

Result<Figure3DMeshPins> loadFigure3DMeshDesignPins(const std::filesystem::path& directory,
                                                    std::string_view             design)
{
    try
    {
        return designFamilyOf(directory, design);
    }
    catch (const MeshPinsFormatError& error)
    {
        return fail(ErrorCode::PARSE,
                    std::format("{}: {}", directory.generic_string(), error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE,
                    std::format("{}: {}", directory.generic_string(), error.what()));
    }
}

Result<Figure3DMeshPins> loadFigure3DMeshCasePins(const std::filesystem::path& directory)
{
    try
    {
        Figure3DMeshPins pins;
        readIndex(documentAt(directory, "index.json"), pins);
        auto cases = parseFigure3DMeshCases(documentAt(directory, "cases.json"));
        if (!cases.has_value())
        {
            throw MeshPinsFormatError(std::format("cases.json: {}", cases.error().message));
        }
        pins.cases         = std::move(cases->first);
        pins.caseToolFixes = std::move(cases->second);
        return pins;
    }
    catch (const MeshPinsFormatError& error)
    {
        return fail(ErrorCode::PARSE,
                    std::format("{}: {}", directory.generic_string(), error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE,
                    std::format("{}: {}", directory.generic_string(), error.what()));
    }
}

Result<nlohmann::json> withJavaValuesOf(const nlohmann::json& document, std::string_view fix)
{
    try
    {
        std::set<std::string, std::less<>> selected;
        for (const MeshToolFixEntriesPin& entries : toolFixEntriesOf(document))
        {
            if (fixIdentity(entries.bug, entries.decision) == fix)
            {
                selected.insert(entries.entries.begin(), entries.entries.end());
            }
        }
        if (selected.empty())
        {
            return fail(ErrorCode::NOT_FOUND, std::format("no value of the fix {}", fix));
        }
        Json        java    = document;
        std::size_t applied = 0;
        applySelectedJavaValues(java, "", selected, applied);
        if (applied != selected.size())
        {
            throw MeshPinsFormatError(std::format("{} entries of the fix {} have {} Java values",
                                                  selected.size(), fix, applied));
        }
        if (java.is_object() && java.contains("toolFixes"))
        {
            java["toolFixes"] = Json::array();
        }
        return java;
    }
    catch (const MeshPinsFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

}  // namespace QtRocket::Test
