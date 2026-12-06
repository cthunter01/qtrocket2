// The 3D materials' pins (figure3d/Figure3DMaterialPins.h, Figure3DMaterialPinChecks.h): the reader
// and the checks on small inputs, and the committed family
// tests/data/goldens/gui/figure3d-materials/ on its own (Milestone 6, run 1): every design of
// OpenDesignsExitGolden pinned, every binding following the rules of OpenRocket's binder from its
// material and its class's defaults (with QtRocket's fixes of OpenRocket's bugs 115-117), every fix
// recorded with its rule and its values, and the cases showing what they were made for. The
// comparisons with QtRocket's material model are Milestone 6's run 2 (Figure3DMaterialGolden).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
// The complete type of Result<nlohmann::json>, which misc-include-cleaner does not see as a use.
#include <nlohmann/json.hpp>  // IWYU pragma: keep
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "TestPaths.h"
#include "figure3d/Figure3DMaterialPinChecks.h"
#include "figure3d/Figure3DMaterialPins.h"
#include "figure3d/Figure3DMeshPins.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{
namespace
{

/// The OpenRocket commit of the goldens (tests/data/goldens/manifest.json).
constexpr std::string_view kOpenRocketCommit = "5f164fd0e05d6e188857b0185601293b7a6e9eaf";

using Mismatches = std::vector<std::string>;

// ------------------------------------------------------------------------------ the reader

constexpr std::string_view kSmallDesign = R"({
 "schema": "figure3d-materials", "schemaVersion": 1, "generator": "test",
 "openrocket": {"commit": "c"}, "design": "example_a", "kind": "example",
 "file": "data/examples/A.ork", "configuration": "id",
 "objects": [
  {"tree": 3, "class": "BodyTube", "name": "Body", "role": "PRIMARY", "instances": 1,
   "material": {"color": [0.5, 0.25, 0.125], "opacity": 1, "shine": 0.3, "roughness": 0.1,
                "opacityAffectsTexture": false, "style": "TEXTURED",
                "texture": {"source": "document", "name": "decals/a.png", "edgeMode": "STICKER",
                            "scaleFromTop": true,
                            "transform": [1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1]}},
   "modes": {
    "FINISHED": {"color": [0.5, 0.25, 0.125], "specular": [1, 1, 1], "style": "TEXTURED",
                 "shine": 0.3, "roughnessScale": 30, "roughnessStrength": 0.12,
                 "opacityAffectsTexture": false, "opacity": 1, "xray": false,
                 "texture": {"source": "document", "name": "decals/a.png",
                             "wrap": "CLAMP_TO_BORDER", "border": [0, 0, 0, 0],
                             "transform": [1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1],
                             "java": {"wrap": "CLAMP_TO_EDGE", "border": null}},
                 "draws": [{"pass": "OPAQUE", "cull": true, "hideInnerSurfaces": false}]},
    "XRAY": {"color": [0, 0, 0.87], "specular": [0.27, 0.27, 0.87], "style": "SOLID",
             "shine": 0.3, "roughnessScale": 30, "roughnessStrength": 0.12,
             "opacityAffectsTexture": false, "opacity": 0.1, "xray": true,
             "draws": [{"pass": "TRANSPARENT", "cull": false, "hideInnerSurfaces": true}]}}},
  {"tree": 4, "class": "InnerTube", "name": "Mount", "role": "MOTOR", "instances": 2,
   "motor": {"manufacturer": "Estes", "designation": "C6", "digest": "d"},
   "material": {"color": [0, 0, 0], "opacity": 1, "shine": 0, "roughness": 0,
                "opacityAffectsTexture": false, "style": "SOLID",
                "missingImage": "decals/gone.png"},
   "modes": {
    "UNFINISHED": {"color": [0, 0, 0], "specular": [0, 0, 0], "style": "SOLID", "shine": 0,
                   "roughnessScale": 0, "roughnessStrength": 0, "opacityAffectsTexture": false,
                   "opacity": 1, "xray": false,
                   "draws": [{"pass": "OPAQUE", "cull": true, "hideInnerSurfaces": false}],
                   "java": {"opacity": 0.2}}}}
 ],
 "toolFixes": [{"bug": 115, "entries": ["/objects/0/modes/FINISHED/texture/border",
                                        "/objects/0/modes/FINISHED/texture/wrap"]},
               {"bug": 116, "entries": ["/objects/1/modes/UNFINISHED/opacity"]}]
})";

[[nodiscard]] Result<MaterialDesignPin> parseDesignText(std::string_view text)
{
    const Result<nlohmann::json> document = parseGoldenJson(text);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseFigure3DMaterialDesign(*document);
}

/// @p text with the one occurrence of @p from replaced by @p to.
[[nodiscard]] std::string replacedIn(std::string_view text, std::string_view from,
                                     std::string_view to)
{
    std::string       result(text);
    const std::size_t at = result.find(from);
    EXPECT_NE(at, std::string::npos) << from;
    if (at != std::string::npos)
    {
        result.replace(at, from.size(), to);
    }
    return result;
}

TEST(Figure3DMaterialPins, ReadsASmallDesign)
{
    const Result<MaterialDesignPin> design = parseDesignText(kSmallDesign);
    ASSERT_TRUE(design.has_value()) << design.error().message;
    EXPECT_EQ(design->design, "example_a");
    EXPECT_EQ(design->configuration, "id");
    ASSERT_EQ(design->objects.size(), 2U);
    const MaterialObjectPin* const body = design->find(3, "PRIMARY");
    ASSERT_NE(body, nullptr);
    EXPECT_TRUE(body->material.textured);
    const MaterialTexturePin texture = body->material.texture.value_or(MaterialTexturePin{});
    EXPECT_EQ(texture.source, TextureSourcePin::DOCUMENT);
    EXPECT_EQ(texture.edgeMode, "STICKER");
    EXPECT_EQ(body->at(MaterialPinMode::UNFINISHED), nullptr);
    const MaterialBindPin* const finished = body->at(MaterialPinMode::FINISHED);
    ASSERT_NE(finished, nullptr);
    const BoundTexturePin bound = finished->texture.value_or(BoundTexturePin{});
    EXPECT_EQ(bound.wrap, "CLAMP_TO_BORDER") << "QtRocket's value, not Java's";
    EXPECT_TRUE(bound.border.has_value());
    const MaterialObjectPin* const motor = design->find(4, "MOTOR");
    ASSERT_NE(motor, nullptr);
    EXPECT_EQ(motor->instances, 2U);
    EXPECT_EQ(motor->motor.value_or(MaterialMotorPin{}).designation, "C6");
    EXPECT_EQ(motor->material.missingImage.value_or(""), "decals/gone.png");
    ASSERT_EQ(design->toolFixes.size(), 2U);
    EXPECT_EQ(design->toolFixes.front().bug, 115);
    EXPECT_EQ(design->toolFixes.back().entries.size(), 1U);
}

TEST(Figure3DMaterialPins, RefusesAJavaValueWithoutItsEntry)
{
    const Result<MaterialDesignPin> design = parseDesignText(
        replacedIn(kSmallDesign, R"(["/objects/1/modes/UNFINISHED/opacity"])", "[]"));
    ASSERT_FALSE(design.has_value());
    EXPECT_NE(design.error().message.find("UNFINISHED/opacity"), std::string::npos)
        << design.error().message;
}

TEST(Figure3DMaterialPins, RefusesAnEntryWithoutItsJavaValue)
{
    const Result<MaterialDesignPin> design =
        parseDesignText(replacedIn(kSmallDesign, R"(, "border": null})", "}"));
    ASSERT_FALSE(design.has_value());
    EXPECT_NE(design.error().message.find("texture/border"), std::string::npos)
        << design.error().message;
}

TEST(Figure3DMaterialPins, RefusesWhatTheReadmeDoesNotList)
{
    for (const std::string& text : {
             replacedIn(kSmallDesign, R"("schemaVersion": 1)", R"("schemaVersion": 2)"),
             replacedIn(kSmallDesign, R"("wrap": "CLAMP_TO_BORDER")", R"("wrap": "CLAMP")"),
             replacedIn(kSmallDesign, R"("edgeMode": "STICKER")", R"("edgeMode": "STRETCH")"),
             replacedIn(kSmallDesign, R"("role": "PRIMARY")", R"("role": "OUTSIDE")"),
             replacedIn(kSmallDesign, R"("pass": "OPAQUE", "cull": true)",
                        R"("pass": "SCENE_COLOR", "cull": true)"),
             replacedIn(kSmallDesign, R"(false, "style": "TEXTURED")",
                        R"(false, "style": "SOLID")"),
             replacedIn(kSmallDesign, R"("XRAY": {)", R"("FIGURE": {)"),
             replacedIn(kSmallDesign, R"("border": [0, 0, 0, 0],)", ""),
             replacedIn(kSmallDesign, R"("role": "MOTOR")", R"("role": "PRIMARY")"),
         })
    {
        const Result<MaterialDesignPin> design = parseDesignText(text);
        EXPECT_FALSE(design.has_value()) << text;
    }
}

// ------------------------------------------------------------------------------ the checks

[[nodiscard]] MaterialObjectPin smallObject(std::size_t index)
{
    const Result<MaterialDesignPin> design = parseDesignText(kSmallDesign);
    if (!design.has_value() || design->objects.size() <= index)
    {
        ADD_FAILURE() << "the small design";
        return {};
    }
    return design->objects[index];
}

/// @p values with an entry of its material's texture transform moved by @p by.
[[nodiscard]] MaterialObjectValues withMovedTransform(MaterialObjectValues values, float by)
{
    if (values.material.texture.has_value())
    {
        values.material.texture->transform[13] += by;
    }
    return values;
}

/// @p values with its texture bound in FINISHED as OpenRocket binds a sticker (bug 115 unfixed).
[[nodiscard]] MaterialObjectValues withJavasStickerWrap(MaterialObjectValues values)
{
    std::optional<BoundTextureValues>& texture = values.modes.at(MaterialPinMode::FINISHED).texture;
    if (texture.has_value())
    {
        texture->wrap = "CLAMP_TO_EDGE";
        texture->border.reset();
    }
    return values;
}

TEST(Figure3DMaterialPins, ComparesWithinTheTolerances)
{
    const MaterialObjectPin    body   = smallObject(0);
    const MaterialObjectValues values = materialObjectValuesOf(body);
    EXPECT_EQ(materialObjectDifferences(body, values, "body"), Mismatches{});
    MaterialObjectValues close = values;
    close.material.color[1] += 5e-6F;
    close.modes.at(MaterialPinMode::FINISHED).roughnessScale += 2e-4F;
    EXPECT_EQ(materialObjectDifferences(body, close, "body"), Mismatches{})
        << "1e-5, relative above 1";
    MaterialObjectValues offColor = values;
    offColor.material.color[1] += 2e-5F;
    EXPECT_EQ(materialObjectDifferences(body, offColor, "body").size(), 1U);
    MaterialObjectValues offScale = values;
    offScale.modes.at(MaterialPinMode::FINISHED).roughnessScale += 5e-4F;
    EXPECT_EQ(materialObjectDifferences(body, offScale, "body").size(), 1U);
    EXPECT_EQ(materialObjectDifferences(body, withMovedTransform(values, 2e-5F), "body").size(),
              1U);
}

TEST(Figure3DMaterialPins, SeesWhatABindingChanges)
{
    const MaterialObjectPin    body   = smallObject(0);
    const MaterialObjectValues values = materialObjectValuesOf(body);
    // Java's wrap of a sticker (bug 115 unfixed): the wrap and the border.
    EXPECT_EQ(materialObjectDifferences(body, withJavasStickerWrap(values), "body").size(), 2U);
    // The draws, in their order.
    MaterialObjectValues swapped                               = values;
    swapped.modes.at(MaterialPinMode::XRAY).draws.front().pass = "OPAQUE";
    EXPECT_EQ(materialObjectDifferences(body, swapped, "body").size(), 1U);
    // A mode the pin does not bind, and one it binds missing.
    MaterialObjectValues extra = values;
    extra.modes.emplace(MaterialPinMode::UNFINISHED, values.modes.at(MaterialPinMode::XRAY));
    extra.modes.erase(MaterialPinMode::XRAY);
    EXPECT_EQ(materialObjectDifferences(body, extra, "body").size(), 2U);
    // Another object altogether.
    MaterialObjectValues other = values;
    other.role                 = "SECONDARY";
    EXPECT_EQ(materialObjectDifferences(body, other, "body").size(), 1U);
}

// ------------------------------------------------------------------------------ the family

/// The family, or a failure.
[[nodiscard]] const Figure3DMaterialPins* family()
{
    const Result<Figure3DMaterialPins>& pins = figure3DMaterialPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

TEST(Figure3DMaterialPinsGolden, TheFamilyLoads)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(pins->schemaVersion, kFigure3DMaterialPinsSchemaVersion);
    EXPECT_EQ(pins->openrocketCommit, kOpenRocketCommit);
    EXPECT_EQ(pins->index.size(), 66U);
    EXPECT_EQ(pins->documents.size(), 62U)
        << "four re-saves have their examples' values (the others lack their decal images)";
    EXPECT_EQ(pins->cases.size(), 6U);
    EXPECT_EQ(pins->classDefaults.size(), 18U);
    EXPECT_EQ(pins->motorDefaults.size(), 4U);
}

/// The mismatches of the index's design @p listed with the exit suite's @p design.
[[nodiscard]] Mismatches indexMismatches(const MaterialIndexDesignPin&              listed,
                                         const std::pair<std::string, std::string>& design)
{
    Mismatches mismatches;
    if (listed.design != design.first || listed.kind != design.second)
    {
        mismatches.push_back(std::format("{} ({}), not {} ({})", listed.design, listed.kind,
                                         design.first, design.second));
        return mismatches;
    }
    if (!listed.sameAs.empty() &&
        (listed.kind != "example-resave" || "resave_" + listed.sameAs != listed.design))
    {
        mismatches.push_back(std::format("{}: the values of '{}'", listed.design, listed.sameAs));
    }
    const std::filesystem::path repository = testDataDir().parent_path().parent_path();
    if (!std::filesystem::is_regular_file(repository / std::filesystem::path(listed.file)))
    {
        mismatches.push_back(std::format("{}: no file {}", listed.design, listed.file));
    }
    return mismatches;
}

TEST(Figure3DMaterialPinsGolden, PinsEveryDesignOfTheExitSuite)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const Result<std::vector<std::pair<std::string, std::string>>> designs = figure3DPinDesigns();
    ASSERT_TRUE(designs.has_value()) << designs.error().message;
    ASSERT_EQ(designs->size(), 66U);
    ASSERT_EQ(pins->index.size(), designs->size());
    Mismatches mismatches;
    for (std::size_t i = 0; i < designs->size(); ++i)
    {
        const Mismatches found = indexMismatches(pins->index[i], (*designs)[i]);
        mismatches.insert(mismatches.end(), found.begin(), found.end());
        if (pins->design((*designs)[i].first) == nullptr)
        {
            mismatches.push_back(std::format("{}: no document", (*designs)[i].first));
        }
    }
    EXPECT_EQ(mismatches, Mismatches{});
}

// The rules of OpenRocket's binder (DefaultMaterialBinder, TransparencyPolicy, GeometryPass), with
// QtRocket's fixes of bugs 115-117, as the README states them: every committed binding follows
// them from its object's material and its class's defaults.

/// Whether two of the family's floats are equal: the probe wrote both from the same float.
[[nodiscard]] bool same(double a, double b) noexcept
{
    return a == b || (std::isnan(a) && std::isnan(b));
}

template <std::size_t N>
[[nodiscard]] bool sameAll(const std::array<double, N>& a, const std::array<double, N>& b) noexcept
{
    return std::ranges::equal(a, b, [](double x, double y) { return same(x, y); });
}

/// QtRocket's wrap of a decal's edge mode (OpenRocket bug 115).
[[nodiscard]] std::string_view wrapOf(std::string_view edgeMode) noexcept
{
    if (edgeMode == "REPEAT")
    {
        return "REPEAT";
    }
    if (edgeMode == "MIRROR")
    {
        return "MIRRORED_REPEAT";
    }
    return edgeMode == "STICKER" ? "CLAMP_TO_BORDER" : "CLAMP_TO_EDGE";
}

/// The problems of @p bound as the binding of the material @p material (its texture, transform
/// and wrap).
void checkBoundMaterial(const MaterialBindPin& bound, const Material3DPin& material,
                        std::string_view what, Mismatches& out)
{
    if (!sameAll(bound.color, material.color) || !same(bound.shine, material.shine) ||
        bound.textured != material.textured ||
        bound.opacityAffectsTexture != material.opacityAffectsTexture)
    {
        out.push_back(std::format("{}: not its material's", what));
    }
    if (bound.texture.has_value() != material.texture.has_value())
    {
        out.push_back(std::format("{}: a texture where the material has none, or none", what));
        return;
    }
    if (bound.texture.has_value() && material.texture.has_value() &&
        (bound.texture->name != material.texture->name ||
         bound.texture->source != material.texture->source ||
         !sameAll(bound.texture->transform, material.texture->transform) ||
         bound.texture->wrap != wrapOf(material.texture->edgeMode)))
    {
        out.push_back(std::format("{}: not its material's texture", what));
    }
}

/// The problems of the draws of a binding of opacity @p opacity in @p mode, for a body shell
/// (@p shell) or not.
void checkDraws(const MaterialBindPin& bind, MaterialPinMode mode, bool shell, bool secondary,
                std::string_view what, Mismatches& out)
{
    const bool               transparent = bind.opacity < 1.0;
    const bool               frameCull   = mode != MaterialPinMode::XRAY;
    std::vector<std::string> passes;
    for (const MaterialDrawPin& draw : bind.draws)
    {
        passes.push_back(draw.pass);
        const bool opaque = draw.pass == "OPAQUE";
        const bool cull   = opaque || !shell ? frameCull : false;
        const bool hide   = !opaque && shell && !secondary;
        if (draw.cull != cull || draw.hideInnerSurfaces != hide)
        {
            out.push_back(
                std::format("{}: the {} draw's culling or hideInnerSurfaces", what, draw.pass));
        }
    }
    const bool texels =
        transparent && mode != MaterialPinMode::XRAY &&
        (mode == MaterialPinMode::UNFINISHED || (bind.textured && !bind.opacityAffectsTexture));
    std::vector<std::string> expected;
    if (!transparent)
    {
        expected.emplace_back("OPAQUE");
    }
    if (texels)
    {
        expected.emplace_back("OPAQUE_TEXELS");
    }
    if (transparent)
    {
        expected.emplace_back("TRANSPARENT");
    }
    if (passes != expected)
    {
        out.push_back(std::format("{}: the passes", what));
    }
}

/// The problems of an object's binding in '3D Figure' (the colour is its component's figure
/// colour, which the pins hold where it is the class's default only).
void checkXray(const MaterialObjectPin& object, const MaterialBindPin& xray, bool figureTransparent,
               std::string_view what, Mismatches& out)
{
    const bool   transparentHere = object.role != "MOTOR" && figureTransparent;
    const double opacity         = transparentHere ? 0.1 : 1.0;
    if (xray.textured || xray.texture.has_value() || xray.xray != transparentHere ||
        std::abs(xray.opacity - opacity) > 1e-7 || !same(xray.shine, object.material.shine))
    {
        out.push_back(std::format("{} in XRAY: not the x-ray rules", what));
    }
    const double shineMix = std::max(object.material.shine, 0.15);
    for (std::size_t i = 0; i < 3; ++i)
    {
        if (std::abs(xray.specular.at(i) - (std::max(xray.color.at(i), 0.9) * shineMix)) > 1e-6)
        {
            out.push_back(std::format("{} in XRAY: the specular", what));
            break;
        }
    }
}

/// The problems of an object's binding in '3D Unfinished': the class default's material (a motor
/// its own: OpenRocket bug 116), at the body tube's opacity for a body tube.
void checkUnfinished(const MaterialObjectPin& object, const MaterialBindPin& unfinished,
                     const MaterialClassDefaultPin& defaults, std::string_view what,
                     Mismatches& out)
{
    const bool           motor = object.role == "MOTOR";
    const Material3DPin& own   = motor ? object.material : defaults.unfinished;
    checkBoundMaterial(unfinished, own, std::format("{} in UNFINISHED", what), out);
    if (!sameAll(unfinished.specular, {own.shine, own.shine, own.shine}))
    {
        out.push_back(std::format("{} in UNFINISHED: the specular", what));
    }
    const double opacity = !motor && object.className == "BodyTube" ? 0.2 : object.material.opacity;
    if (std::abs(unfinished.opacity - opacity) > 1e-7)
    {
        out.push_back(std::format("{} in UNFINISHED: the opacity", what));
    }
}

/// The problems of an object of a design or a case.
void checkObject(const Figure3DMaterialPins& pins, const MaterialObjectPin& object,
                 std::string_view what, Mismatches& out)
{
    const MaterialClassDefaultPin* const defaults = pins.classDefault(object.className);
    if (defaults == nullptr)
    {
        out.push_back(std::format("{}: no defaults of {}", what, object.className));
        return;
    }
    const bool shell     = object.role != "MOTOR" && defaults->bodyShell;
    const bool secondary = object.role == "SECONDARY";
    for (const auto& [mode, bind] : object.modes)
    {
        checkDraws(bind, mode, shell, secondary,
                   std::format("{} in {}", what, materialPinModeName(mode)), out);
    }
    if (const MaterialBindPin* const finished = object.at(MaterialPinMode::FINISHED))
    {
        checkBoundMaterial(*finished, object.material, std::format("{} in FINISHED", what), out);
        if (!sameAll(finished->specular, {1.0, 1.0, 1.0}) ||
            !same(finished->opacity, object.material.opacity))
        {
            out.push_back(std::format("{} in FINISHED: the specular or the opacity", what));
        }
    }
    if (const MaterialBindPin* const unfinished = object.at(MaterialPinMode::UNFINISHED))
    {
        checkUnfinished(object, *unfinished, *defaults, what, out);
    }
    if (const MaterialBindPin* const xray = object.at(MaterialPinMode::XRAY))
    {
        checkXray(object, *xray, defaults->figureTransparent, what, out);
    }
}

/// The order of a component's objects.
constexpr std::array<std::string_view, 3> kRoleOrder{"PRIMARY", "SECONDARY", "MOTOR"};

/// The rank of @p role in kRoleOrder (its size for another).
[[nodiscard]] std::size_t roleRank(std::string_view role) noexcept
{
    for (std::size_t i = 0; i < kRoleOrder.size(); ++i)
    {
        if (kRoleOrder.at(i) == role)
        {
            return i;
        }
    }
    return kRoleOrder.size();
}

/// The problems of the order of a scene's objects: by tree index, a component's PRIMARY, then
/// SECONDARY, then MOTOR.
void checkOrder(const std::vector<MaterialObjectPin>& objects, std::string_view what,
                Mismatches& out)
{
    const auto rank = [](const MaterialObjectPin& object) {
        return std::pair(object.tree, roleRank(object.role));
    };
    for (std::size_t i = 1; i < objects.size(); ++i)
    {
        if (!(rank(objects[i - 1]) < rank(objects[i])))
        {
            out.push_back(std::format("{}: object {} out of order", what, i));
        }
    }
}

/// The problems of every object of the family's designs and cases.
[[nodiscard]] Mismatches bindingMismatches(const Figure3DMaterialPins& pins)
{
    Mismatches mismatches;
    for (const auto& [name, design] : pins.documents)
    {
        checkOrder(design.objects, name, mismatches);
        for (std::size_t i = 0; i < design.objects.size(); ++i)
        {
            const MaterialObjectPin& object = design.objects[i];
            if (object.modes.size() != 3)
            {
                mismatches.push_back(std::format("{}: object {} not in the three modes", name, i));
            }
            checkObject(pins, object, std::format("{}: object {}", name, i), mismatches);
        }
    }
    for (const MaterialCasePin& pin : pins.cases)
    {
        for (const MaterialCaseRecordPin& record : pin.records)
        {
            for (std::size_t i = 0; i < record.objects.size(); ++i)
            {
                checkObject(pins, record.objects[i],
                            std::format("case {}, {}: object {}", pin.name, record.label, i),
                            mismatches);
            }
        }
    }
    return mismatches;
}

TEST(Figure3DMaterialPinsGolden, EveryBindingFollowsTheRules)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(bindingMismatches(*pins), Mismatches{});
}

/// The problems of a material whose decal image could not be read.
void checkMissingImage(const Figure3DMaterialPins& pins, const std::string& design,
                       const MaterialObjectPin& object, Mismatches& out)
{
    const std::string image = object.material.missingImage.value_or("");
    const bool listed = std::ranges::any_of(pins.missingImages, [&](const std::string& entry) {
        return entry.starts_with(std::format("{}: {} ", design, image));
    });
    const MaterialBindPin* const finished = object.at(MaterialPinMode::FINISHED);
    if (object.material.textured || !listed || finished == nullptr || finished->texture.has_value())
    {
        out.push_back(std::format("{}: {} without its image drawn otherwise", design, object.name));
    }
}

/// The problems of every material of the designs whose decal image could not be read, and how
/// many there are (@p missing).
[[nodiscard]] Mismatches missingImageMismatches(const Figure3DMaterialPins& pins,
                                                std::size_t&                missing)
{
    Mismatches mismatches;
    for (const auto& [name, design] : pins.documents)
    {
        for (const MaterialObjectPin& object : design.objects)
        {
            if (object.material.missingImage.has_value())
            {
                ++missing;
                checkMissingImage(pins, name, object, mismatches);
            }
        }
    }
    return mismatches;
}

TEST(Figure3DMaterialPinsGolden, ADecalWithoutItsImageIsNotDrawn)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    std::size_t missing = 0;
    EXPECT_EQ(missingImageMismatches(*pins, missing), Mismatches{});
    EXPECT_GT(missing, 0U) << "the re-saves name images they do not hold";
}

TEST(Figure3DMaterialPinsGolden, TheDefaultsAreOpenRocketsOwn)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const MaterialClassDefaultPin* const body = pins->classDefault("BodyTube");
    ASSERT_NE(body, nullptr);
    EXPECT_TRUE(body->figureTransparent);
    EXPECT_TRUE(body->bodyShell);
    EXPECT_EQ(body->figureColor, (std::array<int, 4>{0, 0, 240, 255}));
    EXPECT_EQ(body->unfinished.texture.value_or(MaterialTexturePin{}).name,
              "/datafiles/textures/spiral-wound-alpha.png");
    const MaterialClassDefaultPin* const nose = pins->classDefault("NoseCone");
    ASSERT_NE(nose, nullptr);
    EXPECT_FALSE(nose->figureTransparent) << "nose cones stay opaque in 3D Figure";
    EXPECT_TRUE(nose->bodyShell);
    const MaterialClassDefaultPin* const fins = pins->classDefault("TrapezoidFinSet");
    ASSERT_NE(fins, nullptr);
    MaterialTexturePin fromTop;
    fromTop.scaleFromTop = true;
    EXPECT_FALSE(fins->unfinished.texture.value_or(fromTop).scaleFromTop)
        << "a fin set's texture is scaled from the bottom";
    const MaterialMotorDefaultPin* const reusable = pins->motorDefault("Cesaroni Technology");
    ASSERT_NE(reusable, nullptr);
    EXPECT_EQ(reusable->material.texture.value_or(MaterialTexturePin{}).name,
              "/datafiles/textures/motors/reusable.png");
    EXPECT_EQ(reusable->material.shine, 0.0) << "a motor's shine is 0";
    EXPECT_EQ(pins->constants.quality, "HIGH");
    EXPECT_NEAR(pins->constants.xrayOpacity, 0.1, 1e-7);
    EXPECT_NEAR(pins->constants.unfinishedBodyTubeOpacity, 0.2, 1e-7);
}

/// The bugs of the index's fixes, in order, each described ("<bug>: not described" otherwise).
[[nodiscard]] std::vector<std::string> describedFixes(const Figure3DMaterialPins& pins)
{
    std::vector<std::string> fixes;
    for (const MaterialToolFixPin& fix : pins.toolFixes)
    {
        const bool described = !fix.rule.empty() && !fix.java.empty() && !fix.qtrocket.empty() &&
                               !fix.source.empty() && !fix.files.empty();
        fixes.push_back(described ? std::to_string(fix.bug)
                                  : std::format("{}: not described", fix.bug));
    }
    return fixes;
}

/// The bugs whose fixes change a value of the cases.
[[nodiscard]] std::set<int> fixesOnCases(const Figure3DMaterialPins& pins)
{
    std::set<int> bugs;
    for (const MaterialToolFixEntriesPin& fix : pins.caseToolFixes)
    {
        bugs.insert(fix.bug);
    }
    return bugs;
}

TEST(Figure3DMaterialPinsGolden, RecordsEveryFixWithItsRule)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(describedFixes(*pins), (std::vector<std::string>{"115", "116", "117"}));
    EXPECT_EQ(fixesOnCases(*pins), (std::set<int>{115, 116, 117})) << "every fix shows on a case";
}

/// The problems of a fix's entries in a design: 115 changes a texture's wrap and border, 116 the
/// UNFINISHED and XRAY values of a motor's object.
void checkFixEntries(const MaterialDesignPin& design, Mismatches& out)
{
    for (const MaterialToolFixEntriesPin& fix : design.toolFixes)
    {
        for (const std::string& entry : fix.entries)
        {
            const bool wrap =
                entry.ends_with("/texture/wrap") || entry.ends_with("/texture/border");
            const std::size_t object =
                std::stoul(entry.substr(std::string_view("/objects/").size()));
            const bool motor =
                object < design.objects.size() && design.objects[object].role == "MOTOR";
            const bool unfinishedOrXray =
                entry.contains("/modes/UNFINISHED/") || entry.contains("/modes/XRAY/");
            if ((fix.bug == 115 && !wrap) || (fix.bug == 116 && !(motor && unfinishedOrXray)) ||
                fix.bug == 117)
            {
                out.push_back(std::format("{}: bug {} changes {}", design.design, fix.bug, entry));
            }
        }
    }
}

TEST(Figure3DMaterialPinsGolden, EachFixChangesItsOwnValues)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    Mismatches mismatches;
    for (const auto& [name, design] : pins->documents)
    {
        checkFixEntries(design, mismatches);
    }
    EXPECT_EQ(mismatches, Mismatches{});
}

/// The binding of the object (@p tree, @p role) in @p mode of the record @p label of the case
/// @p name, or null after a failure.
[[nodiscard]] const MaterialBindPin* caseBinding(const Figure3DMaterialPins& pins,
                                                 std::string_view name, std::string_view label,
                                                 std::size_t tree, std::string_view role,
                                                 MaterialPinMode mode)
{
    const MaterialCasePin* const       pin    = pins.findCase(name);
    const MaterialCaseRecordPin* const record = pin == nullptr ? nullptr : pin->record(label);
    if (record != nullptr)
    {
        for (const MaterialObjectPin& object : record->objects)
        {
            if (object.tree == tree && object.role == role)
            {
                return object.at(mode);
            }
        }
    }
    ADD_FAILURE() << std::format("no binding {} {} of {} in {}, {}", tree, role,
                                 materialPinModeName(mode), name, label);
    return nullptr;
}

TEST(Figure3DMaterialPinsGolden, ASavedDefaultColourShowsAtOnce)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    constexpr std::size_t        kNoseCone = 2;
    const MaterialBindPin* const before  = caseBinding(*pins, "save-as-default-style", "before",
                                                       kNoseCone, "PRIMARY", MaterialPinMode::XRAY);
    const MaterialBindPin* const colored = caseBinding(*pins, "save-as-default-style", "colored",
                                                       kNoseCone, "PRIMARY", MaterialPinMode::XRAY);
    const MaterialBindPin* const saved   = caseBinding(*pins, "save-as-default-style", "saved",
                                                       kNoseCone, "PRIMARY", MaterialPinMode::XRAY);
    ASSERT_TRUE(before != nullptr && colored != nullptr && saved != nullptr);
    EXPECT_NE(before->color, colored->color);
    EXPECT_EQ(saved->color, colored->color)
        << "OpenRocket bug 117: the class's new default colour, not the cached one";
}

TEST(Figure3DMaterialPinsGolden, RepeatAndMirrorWrapsMirrored)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    // OpenRocket bug 115 on a body tube's decal and on a fin set's.
    const MaterialBindPin* const body =
        caseBinding(*pins, "decal-mirror", "mirrored", 3, "PRIMARY", MaterialPinMode::FINISHED);
    const MaterialBindPin* const fins =
        caseBinding(*pins, "decal-mirror", "mirrored", 8, "PRIMARY", MaterialPinMode::FINISHED);
    ASSERT_TRUE(body != nullptr && fins != nullptr);
    EXPECT_EQ(body->texture.value_or(BoundTexturePin{}).wrap, "MIRRORED_REPEAT");
    EXPECT_EQ(fins->texture.value_or(BoundTexturePin{}).wrap, "MIRRORED_REPEAT");
}

TEST(Figure3DMaterialPinsGolden, ATranslucentBodyKeepsItsOpaqueTexels)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    // A body tube whose decal is not affected by its opacity: its opaque texels drawn with the
    // opaque geometry, both of its faces.
    const MaterialBindPin* const body = caseBinding(*pins, "translucent-paints", "translucent", 3,
                                                    "PRIMARY", MaterialPinMode::FINISHED);
    ASSERT_NE(body, nullptr);
    ASSERT_EQ(body->draws.size(), 2U);
    EXPECT_EQ(body->draws[0].pass, "OPAQUE_TEXELS");
    EXPECT_EQ(body->draws[1].pass, "TRANSPARENT");
    EXPECT_FALSE(body->draws[1].cull);
    EXPECT_TRUE(body->draws[1].hideInnerSurfaces);
    // A fin set whose decal its opacity affects: no body shell, culled as the frame.
    const MaterialBindPin* const fins = caseBinding(*pins, "translucent-paints", "translucent", 8,
                                                    "PRIMARY", MaterialPinMode::FINISHED);
    ASSERT_NE(fins, nullptr);
    ASSERT_EQ(fins->draws.size(), 1U);
    EXPECT_EQ(fins->draws[0].pass, "TRANSPARENT");
    EXPECT_TRUE(fins->draws[0].cull);
}

TEST(Figure3DMaterialPinsGolden, TheRoughnessBelowHighIsCoarser)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const MaterialBindPin* const low =
        caseBinding(*pins, "qualities", "low", 3, "PRIMARY", MaterialPinMode::FINISHED);
    const MaterialBindPin* const medium =
        caseBinding(*pins, "qualities", "medium", 3, "PRIMARY", MaterialPinMode::FINISHED);
    const MaterialDesignPin* const design = pins->design("example_a_simple_model_rocket");
    ASSERT_TRUE(low != nullptr && medium != nullptr && design != nullptr);
    const MaterialObjectPin* const body = design->find(3, "PRIMARY");
    ASSERT_NE(body, nullptr);
    const MaterialBindPin* const high = body->at(MaterialPinMode::FINISHED);
    ASSERT_NE(high, nullptr);
    EXPECT_EQ(low->roughnessScale, medium->roughnessScale);
    EXPECT_LT(low->roughnessScale, high->roughnessScale);
}

TEST(Figure3DMaterialPinsGolden, AFinSetsInsideIsItsRightSide)
{
    // A fin set with a separate inside appearance has a SECONDARY object: DefaultAppearance's
    // material when it has no inside appearance of its own (its decal not scaled from the top),
    // then the paint it is given.
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    constexpr std::size_t        kFins = 8;
    const MaterialCasePin* const pin   = pins->findCase("fin-set-inside");
    ASSERT_NE(pin, nullptr);
    const MaterialCaseRecordPin* const fallback = pin->record("default-inside");
    const MaterialCaseRecordPin* const painted  = pin->record("painted-inside");
    ASSERT_TRUE(fallback != nullptr && painted != nullptr);
    const auto secondary = [](const MaterialCaseRecordPin& record) {
        const auto found = std::ranges::find_if(record.objects, [](const MaterialObjectPin& o) {
            return o.tree == kFins && o.role == "SECONDARY";
        });
        return found == record.objects.end() ? MaterialObjectPin{} : *found;
    };
    const MaterialObjectPin inside = secondary(*fallback);
    ASSERT_EQ(inside.role, "SECONDARY");
    ASSERT_TRUE(inside.material.texture.has_value());
    EXPECT_FALSE(inside.material.texture.value_or(MaterialTexturePin{}).scaleFromTop);
    EXPECT_EQ(inside.modes.size(), 3U);
    const MaterialObjectPin blue = secondary(*painted);
    ASSERT_EQ(blue.role, "SECONDARY");
    EXPECT_EQ(blue.material.color, (std::array<double, 3>{0, 0, 1}));
    EXPECT_FALSE(blue.material.textured);
}

TEST(Figure3DMaterialPinsGolden, AHiddenComponentIsNoObject)
{
    const Figure3DMaterialPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const MaterialCasePin* const pin = pins->findCase("hidden-component");
    ASSERT_NE(pin, nullptr);
    const MaterialCaseRecordPin* const record = pin->record("hidden");
    ASSERT_NE(record, nullptr);
    EXPECT_TRUE(std::ranges::none_of(record->objects, [](const MaterialObjectPin& o) {
        return o.tree == 2;
    })) << "the hidden nose cone";
    EXPECT_FALSE(record->objects.empty());
}

}  // namespace
}  // namespace QtRocket::Test
