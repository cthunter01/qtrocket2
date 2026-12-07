#include "figure3d/Figure3DScenePins.h"

#include <algorithm>
#include <array>
#include <cstddef>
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
#include "figure3d/Figure3DMeshPins.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// A member of the family that is missing or of the wrong type, or a document that does not
/// match: thrown by the readers below and turned into the Error of the parse, so that the
/// readers read straight on.
class ScenePinsFormatError : public std::runtime_error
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
        throw ScenePinsFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] std::string stringOf(const Json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw ScenePinsFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

[[nodiscard]] bool booleanOf(const Json& value, std::string_view what)
{
    if (!value.is_boolean())
    {
        throw ScenePinsFormatError(std::format("{} is not a boolean", what));
    }
    return value.get<bool>();
}

[[nodiscard]] long long integerOf(const Json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw ScenePinsFormatError(std::format("{} is not an integer", what));
    }
    return value.get<long long>();
}

/// A non-negative integer.
[[nodiscard]] std::size_t countOf(const Json& value, std::string_view what)
{
    const long long number = integerOf(value, what);
    if (number < 0)
    {
        throw ScenePinsFormatError(std::format("{} is negative", what));
    }
    return static_cast<std::size_t>(number);
}

/// A pixel count (a viewport's, a margin's).
[[nodiscard]] int pixelsOf(const Json& value, std::string_view what)
{
    const long long number = integerOf(value, what);
    if (number < 0 || number > 1'000'000)
    {
        throw ScenePinsFormatError(std::format("{} is {}", what, number));
    }
    return static_cast<int>(number);
}

/// A number (the family holds no NaN, but goldenNumber() would read one).
[[nodiscard]] double numberOf(const Json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw ScenePinsFormatError(std::format("{} is not a number", what));
    }
    return *number;
}

/// Refuses @p value unless it is an array (of @p size elements when given).
void requireArray(const Json& value, std::string_view what,
                  std::optional<std::size_t> size = std::nullopt)
{
    if (!value.is_array())
    {
        throw ScenePinsFormatError(std::format("{} is not an array", what));
    }
    if (size.has_value() && value.size() != *size)
    {
        throw ScenePinsFormatError(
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

/// The @p N numbers of the member @p key of @p object.
template <std::size_t N>
[[nodiscard]] std::array<double, N> numbersOf(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    requireArray(value, key, N);
    std::array<double, N> numbers{};
    for (std::size_t i = 0; i < N; ++i)
    {
        numbers.at(i) = numberOf(value.at(i), key);
    }
    return numbers;
}

[[nodiscard]] double numberMember(const Json& object, std::string_view key)
{
    return numberOf(member(object, key), key);
}

[[nodiscard]] std::array<int, 4> viewportOf(const Json& object)
{
    const Json& value = member(object, "viewport");
    requireArray(value, "a viewport", 4);
    std::array<int, 4> viewport{};
    for (std::size_t i = 0; i < viewport.size(); ++i)
    {
        viewport.at(i) = pixelsOf(value.at(i), "a viewport's size");
    }
    return viewport;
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
    throw ScenePinsFormatError(std::format("{} is no quality", name));
}

[[nodiscard]] SceneComponentPin componentOf(const Json& value)
{
    SceneComponentPin component;
    component.tree         = countOf(member(value, "tree"), "a component's tree index");
    component.className    = stringOf(member(value, "class"), "a component's class");
    component.name         = stringOf(member(value, "name"), "a component's name");
    const std::string code = stringOf(member(value, "code"), "a component's code");
    if (code.size() != 1 || code.front() == kScenePickNothing)
    {
        throw ScenePinsFormatError(std::format("a component's code '{}'", code));
    }
    component.code = code.front();
    return component;
}

[[nodiscard]] SceneSettingsPin settingsOf(const Json& value)
{
    SceneSettingsPin settings;
    settings.quality = stringOf(member(value, "quality"), "the quality");
    static_cast<void>(qualityOf(settings.quality));
    settings.rotateRocketOnDrag =
        booleanOf(member(value, "rotateRocketOnDrag"), "rotateRocketOnDrag");
    settings.dragSensitivity = numberMember(value, "dragSensitivity");
    return settings;
}

[[nodiscard]] SceneCameraPin cameraOf(const Json& value)
{
    SceneCameraPin camera;
    camera.step             = stringOf(member(value, "step"), "a step");
    camera.viewport         = viewportOf(value);
    camera.angleX           = numberMember(value, "angleX");
    camera.angleY           = numberMember(value, "angleY");
    camera.distance         = numberMember(value, "distance");
    camera.fov              = numberMember(value, "fov");
    camera.aspect           = numberMember(value, "aspect");
    camera.nearPlane        = numberMember(value, "near");
    camera.farPlane         = numberMember(value, "far");
    camera.minZoom          = numberMember(value, "minZoom");
    camera.maxZoom          = numberMember(value, "maxZoom");
    camera.centerOfInterest = numbersOf<3>(value, "centerOfInterest");
    camera.viewOffset       = numbersOf<3>(value, "viewOffset");
    camera.lookAt           = numbersOf<3>(value, "lookAt");
    camera.position         = numbersOf<3>(value, "position");
    camera.view             = numbersOf<16>(value, "view");
    camera.projection       = numbersOf<16>(value, "projection");
    camera.zoomScale        = numberMember(value, "zoomScale");
    camera.focusedDistance  = numberMember(value, "focusedDistance");
    camera.fitting          = booleanOf(member(value, "fitting"), "fitting");
    camera.rotateRocketOnDrag =
        booleanOf(member(value, "rotateRocketOnDrag"), "rotateRocketOnDrag");
    camera.rocketYaw       = numberMember(value, "rocketYaw");
    camera.rocketRoll      = numberMember(value, "rocketRoll");
    camera.rocketTransform = numbersOf<16>(value, "rocketTransform");
    camera.pivot           = numbersOf<3>(value, "pivot");
    camera.marker          = numbersOf<3>(value, "marker");
    camera.light           = numbersOf<3>(value, "light");
    return camera;
}

/// A (row, column) of the pick grid.
[[nodiscard]] std::array<std::size_t, 2> cellOf(const Json& value)
{
    requireArray(value, "a cell", 2);
    const std::size_t row    = countOf(value.at(0), "a cell's row");
    const std::size_t column = countOf(value.at(1), "a cell's column");
    if (row >= kScenePickRows || column >= kScenePickColumns)
    {
        throw ScenePinsFormatError(
            std::format("the cell ({}, {}) is outside the grid", row, column));
    }
    return {row, column};
}

[[nodiscard]] ScenePickRayPin rayOf(const Json& value)
{
    ScenePickRayPin ray;
    const auto      cell = cellOf(member(value, "cell"));
    ray.row              = cell.at(0);
    ray.column           = cell.at(1);
    ray.origin           = numbersOf<3>(value, "origin");
    ray.direction        = numbersOf<3>(value, "direction");
    return ray;
}

[[nodiscard]] ScenePickSamplePin sampleOf(const Json& value)
{
    ScenePickSamplePin sample;
    sample.tree     = countOf(member(value, "tree"), "a sample's tree index");
    const auto cell = cellOf(member(value, "cell"));
    sample.row      = cell.at(0);
    sample.column   = cell.at(1);
    sample.distance = numberMember(value, "distance");
    return sample;
}

[[nodiscard]] ScenePickPin pickOf(const Json& value)
{
    ScenePickPin pick;
    pick.step = stringOf(member(value, "step"), "a pick's step");
    for (const Json& row : arrayMember(value, "rows"))
    {
        pick.rows.push_back(stringOf(row, "a pick's row"));
    }
    for (const Json& ray : arrayMember(value, "rays"))
    {
        pick.rays.push_back(rayOf(ray));
    }
    for (const Json& sample : arrayMember(value, "samples"))
    {
        pick.samples.push_back(sampleOf(sample));
    }
    return pick;
}

/// Refuses @p pick unless it is a grid of @p run's codes whose samples lie on their components.
void checkPick(const SceneRunPin& run, const ScenePickPin& pick)
{
    if (pick.rows.size() != kScenePickRows)
    {
        throw ScenePinsFormatError(std::format("{}: {} rows", pick.step, pick.rows.size()));
    }
    for (const std::string& row : pick.rows)
    {
        if (row.size() != kScenePickColumns)
        {
            throw ScenePinsFormatError(std::format("{}: a row of {}", pick.step, row.size()));
        }
        for (const char code : row)
        {
            if (code != kScenePickNothing && run.componentOfCode(code) == nullptr)
            {
                throw ScenePinsFormatError(
                    std::format("{}: the code '{}' is no component's", pick.step, code));
            }
        }
    }
    std::set<std::size_t> sampled;
    for (const ScenePickSamplePin& sample : pick.samples)
    {
        if (run.pickedAt(pick, sample.row, sample.column) != sample.tree ||
            !sampled.insert(sample.tree).second)
        {
            throw ScenePinsFormatError(std::format("{}: the sample of {} is not on its component",
                                                   pick.step, sample.tree));
        }
    }
}

[[nodiscard]] SceneRunPin runOf(const Json& value)
{
    SceneRunPin run;
    run.settings = settingsOf(member(value, "settings"));
    run.bounds   = numbersOf<6>(value, "bounds");
    std::set<char>        codes;
    std::set<std::size_t> trees;
    for (const Json& component : arrayMember(value, "components"))
    {
        run.components.push_back(componentOf(component));
        if (!codes.insert(run.components.back().code).second ||
            !trees.insert(run.components.back().tree).second)
        {
            throw ScenePinsFormatError("two components of one code or tree index");
        }
    }
    run.viewport = viewportOf(value);
    for (const Json& step : arrayMember(value, "steps"))
    {
        run.steps.push_back(cameraOf(step));
    }
    for (const Json& pick : arrayMember(value, "picks"))
    {
        run.picks.push_back(pickOf(pick));
        checkPick(run, run.picks.back());
    }
    return run;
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
            throw ScenePinsFormatError(std::format("the entry {} has no Java value", entry));
        }
    }
    for (const std::string& pointer : java)
    {
        if (!entries.contains(pointer))
        {
            throw ScenePinsFormatError(std::format("the Java value {} is no fix's entry", pointer));
        }
    }
}

void checkHead(const Json& document, std::string_view schema)
{
    if (stringOf(member(document, "schema"), "the schema") != schema)
    {
        throw ScenePinsFormatError(std::format(R"(not the schema "{}")", schema));
    }
    const long long version = integerOf(member(document, "schemaVersion"), "the schema version");
    if (version != kFigure3DScenePinsSchemaVersion)
    {
        throw ScenePinsFormatError(
            std::format("schema version {}, not {}", version, kFigure3DScenePinsSchemaVersion));
    }
}

[[nodiscard]] SceneDesignPin designOf(const Json& document)
{
    checkHead(document, "figure3d-scene");
    SceneDesignPin design;
    design.design        = stringOf(member(document, "design"), "the design");
    design.kind          = stringOf(member(document, "kind"), "the kind");
    design.file          = stringOf(member(document, "file"), "the file");
    design.configuration = stringOf(member(document, "configuration"), "the configuration");
    design.run           = runOf(document);
    design.toolFixes     = toolFixEntriesOf(document);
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

[[nodiscard]] SceneMarkerPin markerOf(const Json& value)
{
    SceneMarkerPin marker;
    marker.pivot              = numbersOf<3>(value, "pivot");
    marker.lookAt             = numbersOf<3>(value, "lookAt");
    marker.viewOffset         = numbersOf<3>(value, "viewOffset");
    marker.centerOfInterest   = numbersOf<3>(value, "centerOfInterest");
    marker.position           = numbersOf<3>(value, "position");
    marker.view               = numbersOf<16>(value, "view");
    marker.markerRotateRocket = numbersOf<3>(value, "markerRotateRocket");
    marker.markerOrbitCamera  = numbersOf<3>(value, "markerOrbitCamera");
    return marker;
}

[[nodiscard]] SceneCasePin caseOf(const Json& value)
{
    SceneCasePin pin;
    pin.name           = stringOf(member(value, "name"), "a case's name");
    pin.kind           = stringOf(member(value, "kind"), "a case's kind");
    const Json& result = member(value, "result");
    if (pin.kind == "case")
    {
        const Json& inputs = member(value, "inputs");
        if (stringOf(member(inputs, "kind"), "a case's input kind") != "case")
        {
            throw ScenePinsFormatError(std::format("{}: not a design of cases.txt", pin.name));
        }
        pin.quality = qualityOf(stringOf(member(inputs, "quality"), "a case's quality"));
        for (const Json& stage : arrayMember(inputs, "stages"))
        {
            pin.stagesActive.push_back(booleanOf(member(stage, "active"), "a stage's activity"));
        }
        for (const Json& component : arrayMember(inputs, "components"))
        {
            pin.components.push_back(caseComponentOf(component));
            if (pin.components.back().stage >= pin.stagesActive.size())
            {
                throw ScenePinsFormatError(std::format("{}: a component of no stage", pin.name));
            }
        }
        pin.run = runOf(result);
    }
    else if (pin.kind == "scaled" || pin.kind == "sensitivity")
    {
        pin.design = stringOf(member(value, "design"), "a case's design");
        pin.run    = runOf(result);
    }
    else if (pin.kind == "marker")
    {
        pin.marker = markerOf(result);
    }
    else
    {
        throw ScenePinsFormatError(std::format("a case of the kind {}", pin.kind));
    }
    return pin;
}

[[nodiscard]] std::pair<std::vector<SceneCasePin>, std::vector<MeshToolFixEntriesPin>> casesOf(
    const Json& document)
{
    checkHead(document, "figure3d-scene-cases");
    std::vector<SceneCasePin> cases;
    for (const Json& value : arrayMember(document, "cases"))
    {
        cases.push_back(caseOf(value));
    }
    std::vector<MeshToolFixEntriesPin> fixes = toolFixEntriesOf(document);
    checkJavaPointers(document, fixes);
    return {std::move(cases), std::move(fixes)};
}

[[nodiscard]] SceneIndexDesignPin indexDesignOf(const Json& value)
{
    SceneIndexDesignPin design;
    design.design = stringOf(member(value, "design"), "a design");
    design.kind   = stringOf(member(value, "kind"), "a kind");
    design.file   = stringOf(member(value, "file"), "a file");
    design.pins   = stringOf(member(value, "pins"), "a pins file");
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

[[nodiscard]] std::vector<std::string> stringsOf(const Json& object, std::string_view key)
{
    std::vector<std::string> strings;
    for (const Json& value : arrayMember(object, key))
    {
        strings.push_back(stringOf(value, key));
    }
    return strings;
}

[[nodiscard]] SceneConstantsPin constantsOf(const Json& value)
{
    SceneConstantsPin constants;
    const Json&       window = member(value, "window");
    requireArray(window, "the window", 2);
    constants.window = {pixelsOf(window.at(0), "the window"), pixelsOf(window.at(1), "the window")};
    const Json& grid = member(value, "grid");
    constants.columns = countOf(member(grid, "columns"), "the grid's columns");
    constants.rows    = countOf(member(grid, "rows"), "the grid's rows");
    constants.cell    = pixelsOf(member(grid, "cell"), "the grid's cell");
    if (constants.window != std::array<int, 2>{800, 400} ||
        constants.columns != kScenePickColumns || constants.rows != kScenePickRows ||
        constants.cell != kScenePickCell)
    {
        throw ScenePinsFormatError("the window or the grid is not the README's");
    }
    constants.codes  = stringOf(member(value, "codes"), "the codes");
    constants.steps  = stringsOf(value, "steps");
    constants.picked = stringsOf(value, "picked");
    for (const Json& cell : arrayMember(value, "rayCells"))
    {
        constants.rayCells.push_back(cellOf(cell));
    }
    constants.sampleMargin   = pixelsOf(member(value, "sampleMargin"), "the sample margin");
    constants.sampleDepthGap = numberMember(value, "sampleDepthGap");
    constants.modes          = stringsOf(value, "modes");
    return constants;
}

void readIndex(const Json& document, Figure3DScenePins& pins)
{
    checkHead(document, "figure3d-scene-index");
    pins.schemaVersion = kFigure3DScenePinsSchemaVersion;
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
    pins.constants = constantsOf(member(document, "constants"));
    if (stringOf(member(document, "cases"), "the cases") != "cases.json")
    {
        throw ScenePinsFormatError("the cases are not cases.json");
    }
}

/// Reads @p directory/@p name.
[[nodiscard]] Json documentAt(const std::filesystem::path& directory, std::string_view name)
{
    Result<Json> document = loadGoldenJson(directory / std::filesystem::path(name));
    if (!document.has_value())
    {
        throw ScenePinsFormatError(document.error().message);
    }
    return std::move(*document);
}

/// Refuses @p run unless its steps and picks are the constants' and its rays are of the constants'
/// cells.
void checkRun(const SceneRunPin& run, const SceneConstantsPin& constants, std::string_view what)
{
    std::vector<std::string> steps;
    steps.reserve(run.steps.size());
    for (const SceneCameraPin& step : run.steps)
    {
        steps.push_back(step.step);
    }
    std::vector<std::string> picked;
    picked.reserve(run.picks.size());
    for (const ScenePickPin& pick : run.picks)
    {
        picked.push_back(pick.step);
        std::vector<std::array<std::size_t, 2>> cells;
        cells.reserve(pick.rays.size());
        for (const ScenePickRayPin& ray : pick.rays)
        {
            cells.push_back({ray.row, ray.column});
        }
        if (cells != constants.rayCells)
        {
            throw ScenePinsFormatError(std::format("{}: the rays are not the constants'", what));
        }
    }
    if (constants.steps.empty() || constants.picked.empty() || steps != constants.steps ||
        picked != constants.picked)
    {
        throw ScenePinsFormatError(std::format("{}: the steps are not the constants'", what));
    }
    for (const SceneComponentPin& component : run.components)
    {
        if (!constants.codes.contains(component.code))
        {
            throw ScenePinsFormatError(std::format("{}: a code of none of the constants'", what));
        }
    }
}

/// Refuses a design's document unless it is what the index says.
void checkDocument(const SceneIndexDesignPin& listed, const SceneDesignPin& design)
{
    if (design.design != listed.design || design.kind != listed.kind || design.file != listed.file)
    {
        throw ScenePinsFormatError(std::format("{}: not the design the index lists", listed.pins));
    }
}

/// The identity of a fix, "104" or a decision.
[[nodiscard]] std::string fixIdentity(int bug, const std::string& decision)
{
    return bug != 0 ? std::to_string(bug) : decision;
}

/// Refuses the index's fixes unless each names exactly the documents whose fixes list it.
void checkFixFiles(const Figure3DScenePins& pins)
{
    std::map<std::string, std::set<std::string>, std::less<>> files;
    for (const SceneIndexDesignPin& listed : pins.index)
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
        if (named.empty() || named != files[identity])
        {
            throw ScenePinsFormatError(std::format("fix {}: not the files that list it", identity));
        }
    }
    for (const auto& [identity, documents] : files)
    {
        if (!listedFixes.contains(identity))
        {
            throw ScenePinsFormatError(std::format("fix {} is not in the index", identity));
        }
    }
}

void readDesigns(const std::filesystem::path& directory, Figure3DScenePins& pins)
{
    for (const SceneIndexDesignPin& listed : pins.index)
    {
        if (!listed.sameAs.empty())
        {
            continue;
        }
        const Result<SceneDesignPin> design =
            parseFigure3DSceneDesign(documentAt(directory, listed.pins));
        if (!design.has_value())
        {
            throw ScenePinsFormatError(std::format("{}: {}", listed.pins, design.error().message));
        }
        checkDocument(listed, *design);
        checkRun(design->run, pins.constants, listed.pins);
        if (!pins.documents.emplace(listed.design, *design).second)
        {
            throw ScenePinsFormatError(std::format("{} is listed twice", listed.design));
        }
    }
    for (const SceneIndexDesignPin& listed : pins.index)
    {
        if (!listed.sameAs.empty() &&
            (!pins.documents.contains(listed.sameAs) || listed.pins != listed.sameAs + ".json" ||
             listed.kind != "example-resave"))
        {
            throw ScenePinsFormatError(
                std::format("{}: not the run of {}", listed.design, listed.sameAs));
        }
    }
}

/// Whether @p pins can resolve the design @p name of a "scaled" or "sensitivity" case: its
/// document is read, or (a load of the cases alone) the index lists it.
[[nodiscard]] bool knowsDesign(const Figure3DScenePins& pins, std::string_view name)
{
    if (pins.documents.empty())
    {
        return std::ranges::find(pins.index, name, &SceneIndexDesignPin::design) !=
               pins.index.end();
    }
    return pins.documents.contains(name);
}

void readCases(const std::filesystem::path& directory, Figure3DScenePins& pins)
{
    auto cases = parseFigure3DSceneCases(documentAt(directory, "cases.json"));
    if (!cases.has_value())
    {
        throw ScenePinsFormatError(std::format("cases.json: {}", cases.error().message));
    }
    pins.cases         = std::move(cases->first);
    pins.caseToolFixes = std::move(cases->second);
    for (const SceneCasePin& pin : pins.cases)
    {
        if (pin.run.has_value())
        {
            checkRun(*pin.run, pins.constants, pin.name);
        }
        if ((pin.kind == "scaled" || pin.kind == "sensitivity") && !knowsDesign(pins, pin.design))
        {
            throw ScenePinsFormatError(std::format("{}: {} is no design", pin.name, pin.design));
        }
    }
}

/// loadFigure3DSceneDesignPins(): the index and the one document of @p design, or nullopt for a
/// design the index does not list.
[[nodiscard]] std::optional<Figure3DScenePins> designFamilyOf(
    const std::filesystem::path& directory, std::string_view design)
{
    Figure3DScenePins pins;
    readIndex(documentAt(directory, "index.json"), pins);
    const auto listed = std::ranges::find(pins.index, design, &SceneIndexDesignPin::design);
    if (listed == pins.index.end())
    {
        return std::nullopt;
    }
    const std::string_view owner = listed->sameAs.empty() ? listed->design : listed->sameAs;
    const auto ownerListed = std::ranges::find(pins.index, owner, &SceneIndexDesignPin::design);
    if (ownerListed == pins.index.end() || !ownerListed->sameAs.empty() ||
        (!listed->sameAs.empty() &&
         (listed->pins != listed->sameAs + ".json" || listed->kind != "example-resave")))
    {
        throw ScenePinsFormatError(
            std::format("{}: not the run of {}", listed->design, listed->sameAs));
    }
    const Result<SceneDesignPin> document =
        parseFigure3DSceneDesign(documentAt(directory, ownerListed->pins));
    if (!document.has_value())
    {
        throw ScenePinsFormatError(
            std::format("{}: {}", ownerListed->pins, document.error().message));
    }
    checkDocument(*ownerListed, *document);
    checkRun(document->run, pins.constants, ownerListed->pins);
    pins.documents.emplace(ownerListed->design, *document);
    return pins;
}

/// loadFigure3DSceneCasePins(): the index and cases.json.
[[nodiscard]] Figure3DScenePins caseFamilyOf(const std::filesystem::path& directory)
{
    Figure3DScenePins pins;
    readIndex(documentAt(directory, "index.json"), pins);
    readCases(directory, pins);
    return pins;
}

[[nodiscard]] Figure3DScenePins familyOf(const std::filesystem::path& directory)
{
    Figure3DScenePins pins;
    readIndex(documentAt(directory, "index.json"), pins);
    readDesigns(directory, pins);
    readCases(directory, pins);
    checkFixFiles(pins);
    return pins;
}

}  // namespace

const SceneCameraPin* SceneRunPin::step(std::string_view name) const
{
    const auto found = std::ranges::find(steps, name, &SceneCameraPin::step);
    return found == steps.end() ? nullptr : &*found;
}

const ScenePickPin* SceneRunPin::pick(std::string_view name) const
{
    const auto found = std::ranges::find(picks, name, &ScenePickPin::step);
    return found == picks.end() ? nullptr : &*found;
}

const SceneComponentPin* SceneRunPin::componentOfCode(char code) const
{
    const auto found = std::ranges::find(components, code, &SceneComponentPin::code);
    return found == components.end() ? nullptr : &*found;
}

std::optional<std::size_t> SceneRunPin::pickedAt(const ScenePickPin& pick, std::size_t row,
                                                 std::size_t column) const
{
    if (row >= pick.rows.size() || column >= pick.rows.at(row).size())
    {
        return std::nullopt;
    }
    const SceneComponentPin* const component = componentOfCode(pick.rows.at(row).at(column));
    return component == nullptr ? std::nullopt : std::optional<std::size_t>(component->tree);
}

const SceneDesignPin* Figure3DScenePins::design(std::string_view name) const
{
    const auto listed = std::ranges::find(index, name, &SceneIndexDesignPin::design);
    if (listed == index.end())
    {
        return nullptr;
    }
    const auto found = documents.find(listed->sameAs.empty() ? name : listed->sameAs);
    return found == documents.end() ? nullptr : &found->second;
}

const SceneCasePin* Figure3DScenePins::findCase(std::string_view name) const
{
    const auto found = std::ranges::find(cases, name, &SceneCasePin::name);
    return found == cases.end() ? nullptr : &*found;
}

Result<SceneDesignPin> parseFigure3DSceneDesign(const nlohmann::json& document)
{
    try
    {
        return designOf(document);
    }
    catch (const ScenePinsFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

Result<std::pair<std::vector<SceneCasePin>, std::vector<MeshToolFixEntriesPin>>>
parseFigure3DSceneCases(const nlohmann::json& document)
{
    try
    {
        return casesOf(document);
    }
    catch (const ScenePinsFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

Result<Figure3DScenePins> loadFigure3DScenePins(const std::filesystem::path& directory)
{
    try
    {
        return familyOf(directory);
    }
    catch (const ScenePinsFormatError& error)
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

const Result<Figure3DScenePins>& figure3DScenePins()
{
    static const Result<Figure3DScenePins> kPins =
        loadFigure3DScenePins(figure3DScenePinsDirectory());
    return kPins;
}

std::filesystem::path figure3DScenePinsDirectory()
{
    return goldensDir() / "gui" / "figure3d-scene";
}

Result<Figure3DScenePins> loadFigure3DSceneDesignPins(const std::filesystem::path& directory,
                                                      std::string_view             design)
{
    try
    {
        std::optional<Figure3DScenePins> pins = designFamilyOf(directory, design);
        if (!pins.has_value())
        {
            return fail(ErrorCode::NOT_FOUND, std::format("no design {} in the index", design));
        }
        return std::move(*pins);
    }
    catch (const ScenePinsFormatError& error)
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

Result<Figure3DScenePins> loadFigure3DSceneCasePins(const std::filesystem::path& directory)
{
    try
    {
        return caseFamilyOf(directory);
    }
    catch (const ScenePinsFormatError& error)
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

}  // namespace QtRocket::Test
