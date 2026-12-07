#include "figure3d/Figure3DMaterialPins.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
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
class MaterialPinsFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

constexpr std::array<std::pair<MaterialPinMode, std::string_view>, 3> kModeNames{{
    {MaterialPinMode::FINISHED, "FINISHED"},
    {MaterialPinMode::UNFINISHED, "UNFINISHED"},
    {MaterialPinMode::XRAY, "XRAY"},
}};

constexpr std::array<std::string_view, 3> kRoles{"PRIMARY", "SECONDARY", "MOTOR"};
constexpr std::array<std::string_view, 4> kEdgeModes{"REPEAT", "MIRROR", "CLAMP", "STICKER"};
constexpr std::array<std::string_view, 4> kWraps{"REPEAT", "MIRRORED_REPEAT", "CLAMP_TO_EDGE",
                                                 "CLAMP_TO_BORDER"};
constexpr std::array<std::string_view, 3> kPasses{"OPAQUE", "OPAQUE_TEXELS", "TRANSPARENT"};
constexpr std::array<std::string_view, 3> kQualities{"LOW", "MEDIUM", "HIGH"};
constexpr std::array<std::string_view, 9> kStepOps{"record",
                                                   "setColor",
                                                   "setDefaultColor",
                                                   "setPaint",
                                                   "setOpacityAffectsTexture",
                                                   "setDecalEdgeMode",
                                                   "setSeparateInside",
                                                   "setInsidePaint",
                                                   "setVisible"};

/// The member @p key of the object @p object.
[[nodiscard]] const Json& member(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw MaterialPinsFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] std::string stringOf(const Json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw MaterialPinsFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

/// A string of @p allowed.
template <std::size_t N>
[[nodiscard]] std::string nameOf(const Json& value, const std::array<std::string_view, N>& allowed,
                                 std::string_view what)
{
    std::string name = stringOf(value, what);
    if (std::ranges::find(allowed, name) == allowed.end())
    {
        throw MaterialPinsFormatError(std::format("{} {} is none of the README's", what, name));
    }
    return name;
}

[[nodiscard]] bool booleanOf(const Json& value, std::string_view what)
{
    if (!value.is_boolean())
    {
        throw MaterialPinsFormatError(std::format("{} is not a boolean", what));
    }
    return value.get<bool>();
}

[[nodiscard]] long long integerOf(const Json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw MaterialPinsFormatError(std::format("{} is not an integer", what));
    }
    return value.get<long long>();
}

/// A non-negative integer.
[[nodiscard]] std::size_t countOf(const Json& value, std::string_view what)
{
    const long long number = integerOf(value, what);
    if (number < 0)
    {
        throw MaterialPinsFormatError(std::format("{} is negative", what));
    }
    return static_cast<std::size_t>(number);
}

/// A number, or "NaN".
[[nodiscard]] double numberOf(const Json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw MaterialPinsFormatError(std::format("{} is not a number", what));
    }
    return *number;
}

/// The member @p key of the object @p object, which must be an array (of @p size elements when
/// given).
[[nodiscard]] const Json& arrayMember(const Json& object, std::string_view key,
                                      std::optional<std::size_t> size = std::nullopt)
{
    const Json& value = member(object, key);
    if (!value.is_array())
    {
        throw MaterialPinsFormatError(std::format("{} is not an array", key));
    }
    if (size.has_value() && value.size() != *size)
    {
        throw MaterialPinsFormatError(
            std::format("{} has {} elements, not {}", key, value.size(), *size));
    }
    return value;
}

/// The @p N numbers of the array member @p key of @p object.
template <std::size_t N>
[[nodiscard]] std::array<double, N> numbersOf(const Json& object, std::string_view key)
{
    const Json&           value = arrayMember(object, key, N);
    std::array<double, N> numbers{};
    for (std::size_t i = 0; i < N; ++i)
    {
        numbers.at(i) = numberOf(value.at(i), key);
    }
    return numbers;
}

/// A colour's four integers of 0 to 255.
[[nodiscard]] std::array<int, 4> colorOf(const Json& value, std::string_view what)
{
    if (!value.is_array() || value.size() != 4)
    {
        throw MaterialPinsFormatError(std::format("{} is not r, g, b, a", what));
    }
    std::array<int, 4> color{};
    for (std::size_t i = 0; i < color.size(); ++i)
    {
        const long long channel = integerOf(value.at(i), what);
        if (channel < 0 || channel > 255)
        {
            throw MaterialPinsFormatError(std::format("{} has a channel {}", what, channel));
        }
        color.at(i) = static_cast<int>(channel);
    }
    return color;
}

[[nodiscard]] MaterialPinMode modeOf(std::string_view name)
{
    for (const auto& [mode, modeName] : kModeNames)
    {
        if (modeName == name)
        {
            return mode;
        }
    }
    throw MaterialPinsFormatError(std::format("{} is no mode", name));
}

[[nodiscard]] TextureSourcePin sourceOf(const Json& value)
{
    const std::string source = stringOf(value, "a texture's source");
    if (source == "document")
    {
        return TextureSourcePin::DOCUMENT;
    }
    if (source == "builtin")
    {
        return TextureSourcePin::BUILTIN;
    }
    throw MaterialPinsFormatError(std::format("a texture's source {}", source));
}

/// "TEXTURED" (true) or "SOLID" (false).
[[nodiscard]] bool texturedOf(const Json& value)
{
    const std::string style = stringOf(value, "a style");
    if (style != "TEXTURED" && style != "SOLID")
    {
        throw MaterialPinsFormatError(std::format("a style {}", style));
    }
    return style == "TEXTURED";
}

[[nodiscard]] Material3DPin materialOf(const Json& value)
{
    Material3DPin material;
    material.color     = numbersOf<3>(value, "color");
    material.opacity   = numberOf(member(value, "opacity"), "an opacity");
    material.shine     = numberOf(member(value, "shine"), "a shine");
    material.roughness = numberOf(member(value, "roughness"), "a roughness");
    material.opacityAffectsTexture =
        booleanOf(member(value, "opacityAffectsTexture"), "opacityAffectsTexture");
    material.textured = texturedOf(member(value, "style"));
    if (value.contains("texture"))
    {
        const Json& texture = value.at("texture");
        material.texture    = MaterialTexturePin{
            .source       = sourceOf(member(texture, "source")),
            .name         = stringOf(member(texture, "name"), "a texture's name"),
            .edgeMode     = nameOf(member(texture, "edgeMode"), kEdgeModes, "an edge mode"),
            .scaleFromTop = booleanOf(member(texture, "scaleFromTop"), "scaleFromTop"),
            .transform    = numbersOf<16>(texture, "transform")};
    }
    if (value.contains("missingImage"))
    {
        material.missingImage = stringOf(value.at("missingImage"), "a missing image");
    }
    if (material.textured != material.texture.has_value() ||
        (material.texture.has_value() && material.missingImage.has_value()))
    {
        throw MaterialPinsFormatError("a material's style, texture and missing image disagree");
    }
    return material;
}

[[nodiscard]] MaterialDrawPin drawOf(const Json& value)
{
    return MaterialDrawPin{
        .pass              = nameOf(member(value, "pass"), kPasses, "a pass"),
        .cull              = booleanOf(member(value, "cull"), "a draw's culling"),
        .hideInnerSurfaces = booleanOf(member(value, "hideInnerSurfaces"), "hideInnerSurfaces")};
}

[[nodiscard]] MaterialBindPin bindOf(const Json& value)
{
    MaterialBindPin bind;
    bind.color             = numbersOf<3>(value, "color");
    bind.specular          = numbersOf<3>(value, "specular");
    bind.textured          = texturedOf(member(value, "style"));
    bind.shine             = numberOf(member(value, "shine"), "a shine");
    bind.roughnessScale    = numberOf(member(value, "roughnessScale"), "a roughness scale");
    bind.roughnessStrength = numberOf(member(value, "roughnessStrength"), "a strength");
    bind.opacityAffectsTexture =
        booleanOf(member(value, "opacityAffectsTexture"), "opacityAffectsTexture");
    bind.opacity = numberOf(member(value, "opacity"), "an opacity");
    bind.xray    = booleanOf(member(value, "xray"), "xray");
    if (value.contains("texture"))
    {
        const Json&     texture = value.at("texture");
        BoundTexturePin bound{.source    = sourceOf(member(texture, "source")),
                              .name      = stringOf(member(texture, "name"), "a texture's name"),
                              .wrap      = nameOf(member(texture, "wrap"), kWraps, "a wrap"),
                              .border    = std::nullopt,
                              .transform = numbersOf<16>(texture, "transform")};
        if (texture.contains("border"))
        {
            bound.border = numbersOf<4>(texture, "border");
        }
        if (bound.border.has_value() != (bound.wrap == "CLAMP_TO_BORDER"))
        {
            throw MaterialPinsFormatError("a border colour without CLAMP_TO_BORDER, or not one");
        }
        bind.texture = std::move(bound);
    }
    for (const Json& draw : arrayMember(value, "draws"))
    {
        bind.draws.push_back(drawOf(draw));
    }
    if (bind.draws.empty())
    {
        throw MaterialPinsFormatError("an object drawn in no pass");
    }
    return bind;
}

[[nodiscard]] MaterialObjectPin objectOf(const Json& value)
{
    MaterialObjectPin object;
    object.tree      = countOf(member(value, "tree"), "a tree index");
    object.className = stringOf(member(value, "class"), "a class");
    object.name      = stringOf(member(value, "name"), "a name");
    object.role      = nameOf(member(value, "role"), kRoles, "a role");
    object.instances = countOf(member(value, "instances"), "instances");
    if (value.contains("motor"))
    {
        const Json& motor = value.at("motor");
        object.motor      = MaterialMotorPin{
            .manufacturer = stringOf(member(motor, "manufacturer"), "a manufacturer"),
            .designation  = stringOf(member(motor, "designation"), "a designation"),
            .digest       = stringOf(member(motor, "digest"), "a digest")};
    }
    if (object.motor.has_value() != (object.role == "MOTOR"))
    {
        throw MaterialPinsFormatError(
            std::format("{}: a motor's role without its motor, or not", object.name));
    }
    object.material = materialOf(member(value, "material"));
    for (const auto& [name, bind] : member(value, "modes").items())
    {
        object.modes.emplace(modeOf(name), bindOf(bind));
    }
    if (object.modes.empty())
    {
        throw MaterialPinsFormatError(std::format("{}: bound in no mode", object.name));
    }
    return object;
}

[[nodiscard]] std::vector<MaterialObjectPin> objectsOf(const Json& value)
{
    std::vector<MaterialObjectPin> objects;
    for (const Json& object : arrayMember(value, "objects"))
    {
        objects.push_back(objectOf(object));
    }
    return objects;
}

[[nodiscard]] std::vector<MaterialToolFixEntriesPin> toolFixEntriesOf(const Json& document)
{
    std::vector<MaterialToolFixEntriesPin> fixes;
    for (const Json& value : arrayMember(document, "toolFixes"))
    {
        MaterialToolFixEntriesPin fix;
        fix.bug = static_cast<int>(integerOf(member(value, "bug"), "a bug"));
        for (const Json& entry : arrayMember(value, "entries"))
        {
            fix.entries.push_back(stringOf(entry, "an entry"));
        }
        fixes.push_back(std::move(fix));
    }
    return fixes;
}

/// Refuses @p fixes unless their entries are exactly the pointers of @p document's Java values.
void checkJavaPointers(const Json& document, const std::vector<MaterialToolFixEntriesPin>& fixes)
{
    std::set<std::string> entries;
    for (const MaterialToolFixEntriesPin& fix : fixes)
    {
        entries.insert(fix.entries.begin(), fix.entries.end());
    }
    const std::vector<std::string> pointers = javaValuePointers(document);
    const std::set<std::string>    java(pointers.begin(), pointers.end());
    for (const std::string& entry : entries)
    {
        if (!java.contains(entry))
        {
            throw MaterialPinsFormatError(std::format("the entry {} has no Java value", entry));
        }
    }
    for (const std::string& pointer : java)
    {
        if (!entries.contains(pointer))
        {
            throw MaterialPinsFormatError(
                std::format("the Java value {} is no fix's entry", pointer));
        }
    }
}

void checkHead(const Json& document, std::string_view schema)
{
    if (stringOf(member(document, "schema"), "the schema") != schema)
    {
        throw MaterialPinsFormatError(std::format(R"(not the schema "{}")", schema));
    }
    const long long version = integerOf(member(document, "schemaVersion"), "the schema version");
    if (version != kFigure3DMaterialPinsSchemaVersion)
    {
        throw MaterialPinsFormatError(
            std::format("schema version {}, not {}", version, kFigure3DMaterialPinsSchemaVersion));
    }
}

[[nodiscard]] MaterialDesignPin designOf(const Json& document)
{
    checkHead(document, "figure3d-materials");
    MaterialDesignPin design;
    design.design        = stringOf(member(document, "design"), "the design");
    design.kind          = stringOf(member(document, "kind"), "the kind");
    design.file          = stringOf(member(document, "file"), "the file");
    design.configuration = stringOf(member(document, "configuration"), "the configuration");
    design.objects       = objectsOf(document);
    design.toolFixes     = toolFixEntriesOf(document);
    checkJavaPointers(document, design.toolFixes);
    return design;
}

[[nodiscard]] MaterialCaseStepPin stepOf(const Json& value)
{
    MaterialCaseStepPin step;
    step.op = nameOf(member(value, "op"), kStepOps, "a step");
    if (step.op == "record")
    {
        step.label   = stringOf(member(value, "label"), "a label");
        step.quality = nameOf(member(value, "quality"), kQualities, "a quality");
        for (const Json& mode : arrayMember(value, "modes"))
        {
            step.modes.push_back(modeOf(stringOf(mode, "a mode")));
        }
        return step;
    }
    if (step.op == "setDefaultColor")
    {
        step.className = stringOf(member(value, "class"), "a class");
        step.color     = colorOf(member(value, "color"), "a default colour");
        return step;
    }
    step.tree = countOf(member(value, "tree"), "a step's component");
    if (step.op == "setColor" || step.op == "setPaint" || step.op == "setInsidePaint")
    {
        const Json& color = member(value, "color");
        if (!color.is_null() || step.op == "setPaint")
        {
            step.color = colorOf(color, "a colour");
        }
    }
    else if (step.op == "setOpacityAffectsTexture" || step.op == "setSeparateInside" ||
             step.op == "setVisible")
    {
        step.value = booleanOf(member(value, "value"), "a flag");
    }
    else
    {
        step.edgeMode = nameOf(member(value, "edgeMode"), kEdgeModes, "an edge mode");
    }
    return step;
}

[[nodiscard]] MaterialCasePin caseOf(const Json& value)
{
    MaterialCasePin pin;
    pin.name           = stringOf(member(value, "name"), "a case's name");
    const Json& inputs = member(value, "inputs");
    pin.design         = stringOf(member(inputs, "design"), "a case's design");
    pin.about          = stringOf(member(inputs, "about"), "a case's text");
    for (const Json& step : arrayMember(inputs, "steps"))
    {
        pin.steps.push_back(stepOf(step));
    }
    for (const Json& record : arrayMember(value, "records"))
    {
        pin.records.push_back(
            MaterialCaseRecordPin{.label   = stringOf(member(record, "label"), "a record's label"),
                                  .objects = objectsOf(record)});
    }
    // The records answer the record steps, in order, each bound in its step's modes.
    std::size_t next = 0;
    for (const MaterialCaseStepPin& step : pin.steps)
    {
        if (step.op != "record")
        {
            continue;
        }
        if (next >= pin.records.size() || pin.records.at(next).label != step.label)
        {
            throw MaterialPinsFormatError(
                std::format("case {}: no record {}", pin.name, step.label));
        }
        for (const MaterialObjectPin& object : pin.records.at(next).objects)
        {
            if (object.modes.size() != step.modes.size() ||
                !std::ranges::all_of(
                    step.modes, [&](MaterialPinMode mode) { return object.modes.contains(mode); }))
            {
                throw MaterialPinsFormatError(
                    std::format("case {}, record {}: other modes", pin.name, step.label));
            }
        }
        ++next;
    }
    if (next != pin.records.size())
    {
        throw MaterialPinsFormatError(std::format("case {}: more records than steps", pin.name));
    }
    return pin;
}

[[nodiscard]] std::pair<std::vector<MaterialCasePin>, std::vector<MaterialToolFixEntriesPin>>
casesOf(const Json& document)
{
    checkHead(document, "figure3d-materials-cases");
    std::vector<MaterialCasePin> cases;
    for (const Json& value : arrayMember(document, "cases"))
    {
        cases.push_back(caseOf(value));
    }
    std::vector<MaterialToolFixEntriesPin> fixes = toolFixEntriesOf(document);
    checkJavaPointers(document, fixes);
    return {std::move(cases), std::move(fixes)};
}

[[nodiscard]] MaterialIndexDesignPin indexDesignOf(const Json& value)
{
    MaterialIndexDesignPin design;
    design.design = stringOf(member(value, "design"), "a design");
    design.kind   = stringOf(member(value, "kind"), "a kind");
    design.file   = stringOf(member(value, "file"), "a file");
    design.pins   = stringOf(member(value, "pins"), "a design's pins");
    if (value.contains("sameAs"))
    {
        design.sameAs = stringOf(value.at("sameAs"), "sameAs");
    }
    return design;
}

[[nodiscard]] MaterialToolFixPin toolFixOf(const Json& value)
{
    MaterialToolFixPin fix;
    fix.bug      = static_cast<int>(integerOf(member(value, "bug"), "a bug"));
    fix.source   = stringOf(member(value, "source"), "a fix's source");
    fix.java     = stringOf(member(value, "java"), "what Java does");
    fix.qtrocket = stringOf(member(value, "qtrocket"), "what QtRocket does");
    fix.rule     = stringOf(member(value, "rule"), "a fix's rule");
    for (const Json& file : arrayMember(value, "files"))
    {
        fix.files.push_back(stringOf(file, "a file"));
    }
    return fix;
}

[[nodiscard]] MaterialClassDefaultPin classDefaultOf(const Json& value)
{
    return MaterialClassDefaultPin{
        .className         = stringOf(member(value, "class"), "a class"),
        .unfinished        = materialOf(member(value, "unfinished")),
        .finished          = materialOf(member(value, "finished")),
        .figureColor       = colorOf(member(value, "figureColor"), "a figure colour"),
        .figureLinear      = numbersOf<3>(value, "figureLinear"),
        .figureTransparent = booleanOf(member(value, "figureTransparent"), "figureTransparent"),
        .bodyShell         = booleanOf(member(value, "bodyShell"), "bodyShell")};
}

[[nodiscard]] MaterialConstantsPin constantsOf(const Json& value)
{
    return MaterialConstantsPin{
        .quality         = nameOf(member(value, "quality"), kQualities, "a quality"),
        .backfaceCulling = booleanOf(member(value, "backfaceCulling"), "backfaceCulling"),
        .renderInternalSurfaces =
            booleanOf(member(value, "renderInternalSurfaces"), "renderInternalSurfaces"),
        .xrayOpacity = numberOf(member(value, "xrayOpacity"), "the x-ray opacity"),
        .unfinishedBodyTubeOpacity =
            numberOf(member(value, "unfinishedBodyTubeOpacity"), "the body tube's opacity"),
        .minFilter = stringOf(member(value, "minFilter"), "the min filter"),
        .magFilter = stringOf(member(value, "magFilter"), "the mag filter")};
}

void readIndex(const Json& document, Figure3DMaterialPins& pins)
{
    checkHead(document, "figure3d-materials-index");
    pins.schemaVersion = kFigure3DMaterialPinsSchemaVersion;
    pins.openrocketCommit =
        stringOf(member(member(document, "openrocket"), "commit"), "the commit");
    for (const Json& design : arrayMember(document, "designs"))
    {
        pins.index.push_back(indexDesignOf(design));
    }
    for (const Json& item : arrayMember(document, "classDefaults"))
    {
        pins.classDefaults.push_back(classDefaultOf(item));
    }
    for (const Json& item : arrayMember(document, "motorDefaults"))
    {
        pins.motorDefaults.push_back(MaterialMotorDefaultPin{
            .manufacturer = stringOf(member(item, "manufacturer"), "a manufacturer"),
            .material     = materialOf(member(item, "material"))});
    }
    pins.constants = constantsOf(member(document, "constants"));
    for (const Json& fix : arrayMember(document, "toolFixes"))
    {
        pins.toolFixes.push_back(toolFixOf(fix));
    }
    const Json& stats = member(document, "stats");
    for (const auto& [mode, count] : member(stats, "edgeModes").items())
    {
        pins.edgeModes.emplace(mode, countOf(count, "an edge mode's count"));
    }
    for (const Json& image : arrayMember(stats, "missingImages"))
    {
        pins.missingImages.push_back(stringOf(image, "a missing image"));
    }
    if (stringOf(member(document, "cases"), "the cases") != "cases.json")
    {
        throw MaterialPinsFormatError("the cases are not cases.json");
    }
}

/// Reads @p directory/@p name.
[[nodiscard]] Json documentAt(const std::filesystem::path& directory, std::string_view name)
{
    Result<Json> document = loadGoldenJson(directory / std::filesystem::path(name));
    if (!document.has_value())
    {
        throw MaterialPinsFormatError(document.error().message);
    }
    return std::move(*document);
}

/// Refuses the index's fixes unless each names exactly the documents whose fixes list it.
void checkFixFiles(const Figure3DMaterialPins& pins)
{
    std::map<int, std::set<std::string>> files;
    for (const MaterialIndexDesignPin& listed : pins.index)
    {
        if (!listed.sameAs.empty())
        {
            continue;
        }
        for (const MaterialToolFixEntriesPin& fix : pins.documents.at(listed.design).toolFixes)
        {
            files[fix.bug].insert(listed.pins);
        }
    }
    for (const MaterialToolFixEntriesPin& fix : pins.caseToolFixes)
    {
        files[fix.bug].insert("cases.json");
    }
    std::set<int> listedFixes;
    for (const MaterialToolFixPin& fix : pins.toolFixes)
    {
        const std::set<std::string> named(fix.files.begin(), fix.files.end());
        listedFixes.insert(fix.bug);
        if (named != files[fix.bug])
        {
            throw MaterialPinsFormatError(
                std::format("fix {}: not the files that list it", fix.bug));
        }
    }
    for (const auto& [bug, documents] : files)
    {
        if (!listedFixes.contains(bug))
        {
            throw MaterialPinsFormatError(std::format("fix {} is not in the index", bug));
        }
    }
}

/// Reads the document of the index's design @p listed (one of its own, no "sameAs") into
/// @p pins' documents, refused unless it is the design the index lists.
void readDesignDocument(const std::filesystem::path&  directory,
                        const MaterialIndexDesignPin& listed, Figure3DMaterialPins& pins)
{
    const Result<MaterialDesignPin> design =
        parseFigure3DMaterialDesign(documentAt(directory, listed.pins));
    if (!design.has_value())
    {
        throw MaterialPinsFormatError(std::format("{}: {}", listed.pins, design.error().message));
    }
    if (design->design != listed.design || design->kind != listed.kind ||
        design->file != listed.file)
    {
        throw MaterialPinsFormatError(
            std::format("{}: not the design the index lists", listed.pins));
    }
    if (!pins.documents.emplace(listed.design, *design).second)
    {
        throw MaterialPinsFormatError(std::format("{} is listed twice", listed.design));
    }
}

/// Refuses the index's design @p listed when it has "sameAs" but is no example's re-save whose
/// example's document @p pins holds.
void checkSameAs(const MaterialIndexDesignPin& listed, const Figure3DMaterialPins& pins)
{
    if (!listed.sameAs.empty() &&
        (listed.kind != "example-resave" || listed.pins != listed.sameAs + ".json" ||
         !pins.documents.contains(listed.sameAs)))
    {
        throw MaterialPinsFormatError(
            std::format("{}: not the values of {}", listed.design, listed.sameAs));
    }
}

/// Reads @p directory's cases.json into @p pins.
void readCases(const std::filesystem::path& directory, Figure3DMaterialPins& pins)
{
    auto cases = parseFigure3DMaterialCases(documentAt(directory, "cases.json"));
    if (!cases.has_value())
    {
        throw MaterialPinsFormatError(std::format("cases.json: {}", cases.error().message));
    }
    pins.cases         = std::move(cases->first);
    pins.caseToolFixes = std::move(cases->second);
}

[[nodiscard]] Figure3DMaterialPins familyOf(const std::filesystem::path& directory)
{
    Figure3DMaterialPins pins;
    readIndex(documentAt(directory, "index.json"), pins);
    for (const MaterialIndexDesignPin& listed : pins.index)
    {
        if (listed.sameAs.empty())
        {
            readDesignDocument(directory, listed, pins);
        }
    }
    for (const MaterialIndexDesignPin& listed : pins.index)
    {
        checkSameAs(listed, pins);
    }
    readCases(directory, pins);
    checkFixFiles(pins);
    return pins;
}

/// loadFigure3DMaterialDesignPins(): the index and the one document of @p design.
[[nodiscard]] Result<Figure3DMaterialPins> designFamilyOf(const std::filesystem::path& directory,
                                                          std::string_view             design)
{
    Figure3DMaterialPins pins;
    readIndex(documentAt(directory, "index.json"), pins);
    const auto listed = std::ranges::find(pins.index, design, &MaterialIndexDesignPin::design);
    if (listed == pins.index.end())
    {
        return fail(ErrorCode::NOT_FOUND, std::format("no design {} in the index", design));
    }
    const std::string_view owner = listed->sameAs.empty() ? listed->design : listed->sameAs;
    const auto ownerListed = std::ranges::find(pins.index, owner, &MaterialIndexDesignPin::design);
    if (ownerListed == pins.index.end() || !ownerListed->sameAs.empty())
    {
        throw MaterialPinsFormatError(
            std::format("{}: not the values of {}", listed->design, listed->sameAs));
    }
    readDesignDocument(directory, *ownerListed, pins);
    checkSameAs(*listed, pins);
    return pins;
}

/// loadFigure3DMaterialCasePins(): the index and cases.json.
[[nodiscard]] Figure3DMaterialPins caseFamilyOf(const std::filesystem::path& directory)
{
    Figure3DMaterialPins pins;
    readIndex(documentAt(directory, "index.json"), pins);
    readCases(directory, pins);
    return pins;
}

/// The Result of @p read() for @p directory: its value, or the Error of the format error it
/// throws (ErrorCode::PARSE, with the directory).
template <typename Read>
[[nodiscard]] Result<Figure3DMaterialPins> readFamily(const std::filesystem::path& directory,
                                                      Read                         read)
{
    try
    {
        return read();
    }
    catch (const MaterialPinsFormatError& error)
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

}  // namespace

std::string_view materialPinModeName(MaterialPinMode mode) noexcept
{
    for (const auto& [value, name] : kModeNames)
    {
        if (value == mode)
        {
            return name;
        }
    }
    return "?";
}

const MaterialBindPin* MaterialObjectPin::at(MaterialPinMode mode) const
{
    const auto found = modes.find(mode);
    return found == modes.end() ? nullptr : &found->second;
}

const MaterialObjectPin* MaterialDesignPin::find(std::size_t tree, std::string_view role) const
{
    const auto found = std::ranges::find_if(objects, [&](const MaterialObjectPin& object) {
        return object.tree == tree && object.role == role;
    });
    return found == objects.end() ? nullptr : &*found;
}

const MaterialCaseRecordPin* MaterialCasePin::record(std::string_view label) const
{
    const auto found = std::ranges::find(records, label, &MaterialCaseRecordPin::label);
    return found == records.end() ? nullptr : &*found;
}

const MaterialDesignPin* Figure3DMaterialPins::design(std::string_view name) const
{
    const auto listed = std::ranges::find(index, name, &MaterialIndexDesignPin::design);
    if (listed == index.end())
    {
        return nullptr;
    }
    const auto found = documents.find(listed->sameAs.empty() ? name : listed->sameAs);
    return found == documents.end() ? nullptr : &found->second;
}

const MaterialCasePin* Figure3DMaterialPins::findCase(std::string_view name) const
{
    const auto found = std::ranges::find(cases, name, &MaterialCasePin::name);
    return found == cases.end() ? nullptr : &*found;
}

const MaterialClassDefaultPin* Figure3DMaterialPins::classDefault(std::string_view className) const
{
    const auto found =
        std::ranges::find(classDefaults, className, &MaterialClassDefaultPin::className);
    return found == classDefaults.end() ? nullptr : &*found;
}

const MaterialMotorDefaultPin* Figure3DMaterialPins::motorDefault(
    std::string_view manufacturer) const
{
    const auto found =
        std::ranges::find(motorDefaults, manufacturer, &MaterialMotorDefaultPin::manufacturer);
    return found == motorDefaults.end() ? nullptr : &*found;
}

Result<MaterialDesignPin> parseFigure3DMaterialDesign(const nlohmann::json& document)
{
    try
    {
        return designOf(document);
    }
    catch (const MaterialPinsFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

Result<std::pair<std::vector<MaterialCasePin>, std::vector<MaterialToolFixEntriesPin>>>
parseFigure3DMaterialCases(const nlohmann::json& document)
{
    try
    {
        return casesOf(document);
    }
    catch (const MaterialPinsFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

Result<Figure3DMaterialPins> loadFigure3DMaterialPins(const std::filesystem::path& directory)
{
    return readFamily(directory, [&directory] { return familyOf(directory); });
}

Result<Figure3DMaterialPins> loadFigure3DMaterialDesignPins(const std::filesystem::path& directory,
                                                            std::string_view             design)
{
    return readFamily(directory,
                      [&directory, design] { return designFamilyOf(directory, design); });
}

Result<Figure3DMaterialPins> loadFigure3DMaterialCasePins(const std::filesystem::path& directory)
{
    return readFamily(directory, [&directory] { return caseFamilyOf(directory); });
}

std::filesystem::path figure3DMaterialPinsDirectory()
{
    return goldensDir() / "gui" / "figure3d-materials";
}

const Result<Figure3DMaterialPins>& figure3DMaterialPins()
{
    static const Result<Figure3DMaterialPins> kPins =
        loadFigure3DMaterialPins(figure3DMaterialPinsDirectory());
    return kPins;
}

}  // namespace QtRocket::Test
