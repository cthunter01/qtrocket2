#include "figure3d/Figure3DMaterialSupport.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/FrameDrawPass.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneObjectKind.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/TextureWrap.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Uuid.h"
#include "figure3d/Figure3DMaterialPinChecks.h"
#include "figure3d/Figure3DMaterialPins.h"

namespace QtRocket::Test
{

namespace
{

/// The frame of the plans: the scene probe's 800 x 400 viewport, the default background.
constexpr int kFrameWidth  = 800;
constexpr int kFrameHeight = 400;

/// A component's objects come PRIMARY, SECONDARY, then its motor.
constexpr std::size_t kPrimaryRank   = 0;
constexpr std::size_t kSecondaryRank = 1;
constexpr std::size_t kMotorRank     = 2;

[[nodiscard]] TextureSourcePin sourcePinOf(const TextureSource& source) noexcept
{
    return source.kind == TextureSource::Kind::BUILT_IN ? TextureSourcePin::BUILTIN
                                                        : TextureSourcePin::DOCUMENT;
}

[[nodiscard]] std::array<float, 3> floatsOf(const Vector3f& v) noexcept
{
    return {v.x, v.y, v.z};
}

/// The pins' role and rank of @p object, or nullopt for a kind the pins do not hold.
[[nodiscard]] std::optional<std::pair<std::string, std::size_t>> roleOf(const SceneObject& object)
{
    if (object.getKind() == SceneObjectKind::MOTOR)
    {
        return std::pair(std::string("MOTOR"), kMotorRank);
    }
    if (object.getKind() != SceneObjectKind::COMPONENT || !object.getAppearanceRole().has_value())
    {
        return std::nullopt;
    }
    return *object.getAppearanceRole() == ComponentAppearanceRole::SECONDARY
               ? std::pair(std::string("SECONDARY"), kSecondaryRank)
               : std::pair(std::string("PRIMARY"), kPrimaryRank);
}

/// The draws of @p draws without their objects' indices.
[[nodiscard]] std::vector<MaterialDrawValues> drawValuesOf(std::span<const FramePlan::Draw> draws)
{
    std::vector<MaterialDrawValues> values;
    values.reserve(draws.size());
    for (const FramePlan::Draw& draw : draws)
    {
        values.push_back(MaterialDrawValues{.pass = std::string(frameDrawPassName(draw.pass)),
                                            .cull = draw.cull,
                                            .hideInnerSurfaces = draw.hideInnerSurfaces});
    }
    return values;
}

[[nodiscard]] bool sameDraws(std::span<const FramePlan::Draw> a,
                             std::span<const FramePlan::Draw> b) noexcept
{
    return std::ranges::equal(a, b, [](const FramePlan::Draw& x, const FramePlan::Draw& y) {
        return x.pass == y.pass && x.cull == y.cull && x.hideInnerSurfaces == y.hideInnerSurfaces &&
               x.depthTest == y.depthTest;
    });
}

/// The motor of @p object as the pins name it, or nullopt for no motor.
[[nodiscard]] std::optional<MaterialMotorPin> motorOf(const SceneObject& object)
{
    const std::shared_ptr<const Motor>& motor = object.getMotor();
    if (motor == nullptr)
    {
        return std::nullopt;
    }
    const auto* const thrustCurve = dynamic_cast<const ThrustCurveMotor*>(motor.get());
    return MaterialMotorPin{.manufacturer = thrustCurve == nullptr
                                                ? std::string{}
                                                : thrustCurve->getManufacturer().getSimpleName(),
                            .designation  = motor->getDesignation(),
                            .digest       = motor->getDigest()};
}

/// The objects of one group: its key's tree index and role, and the indices of its objects.
struct Group
{
    std::size_t              tree{0};
    std::string              role;
    std::vector<std::size_t> members;
};

/// @p objects' groups in the pins' order; an object outside @p treeOrder or of another kind goes
/// to @p problems.
[[nodiscard]] std::vector<Group> groupsOf(std::span<const SceneObject>            objects,
                                          std::span<const RocketComponent* const> treeOrder,
                                          std::vector<std::string>&               problems)
{
    std::map<Uuid, std::size_t> treeIndices;
    for (std::size_t i = 0; i < treeOrder.size(); ++i)
    {
        treeIndices.emplace(treeOrder[i]->getId(), i);
    }
    std::map<std::pair<std::size_t, std::size_t>, Group> groups;
    for (std::size_t i = 0; i < objects.size(); ++i)
    {
        const SceneObject& object = objects[i];
        const auto         role   = roleOf(object);
        const auto         tree   = object.getComponentId().has_value()
                                        ? treeIndices.find(*object.getComponentId())
                                        : treeIndices.end();
        if (!role.has_value() || tree == treeIndices.end())
        {
            problems.push_back(
                std::format("object {}: no pinned role of a component of the tree", i));
            continue;
        }
        Group& group = groups[{tree->second, role->second}];
        group.tree   = tree->second;
        group.role   = role->first;
        group.members.push_back(i);
    }
    std::vector<Group> ordered;
    ordered.reserve(groups.size());
    for (auto& [key, group] : groups)
    {
        ordered.push_back(std::move(group));
    }
    return ordered;
}

/// The pinned images of the decals QtRocket's loader ignores in
/// kFigure3DMaterialIgnoredDecalsDesign (figure3DMaterialPinsWithoutIgnoredDecals()).
constexpr std::array<std::string_view, 6> kParallelBoosterTextures{
    "decals/wadding.png", "decals/spiral-wound-alpha.png", "decals/balsa.jpg",
    "decals/wood.jpg",    "decals/hardboard.jpg",          "decals/chute.jpg"};

/// The entry of kParallelBoosterTextures named @p image, or nullopt.
[[nodiscard]] std::optional<std::string_view> parallelBoosterTextureNamed(
    std::string_view image) noexcept
{
    for (const std::string_view texture : kParallelBoosterTextures)
    {
        if (texture == image)
        {
            return texture;
        }
    }
    return std::nullopt;
}

/// Whether @p plan is the plan of @p objects: as many entries, each with its object's id; a
/// problem goes to @p problems otherwise.
[[nodiscard]] bool isPlanOf(const FramePlan& plan, std::span<const SceneObject> objects,
                            MaterialPinMode mode, std::vector<std::string>& problems)
{
    const std::span<const FramePlan::Object> entries = plan.objects();
    if (entries.size() != objects.size())
    {
        problems.push_back(std::format("the plan in {} holds {} objects, the scene {}",
                                       materialPinModeName(mode), entries.size(), objects.size()));
        return false;
    }
    for (std::size_t i = 0; i < objects.size(); ++i)
    {
        if (entries[i].sceneObjectId != objects[i].getId())
        {
            problems.push_back(std::format("the plan in {}: its object {} is not the scene's",
                                           materialPinModeName(mode), i));
            return false;
        }
    }
    return true;
}

/// The problems of @p group's members that are not bound and drawn as its first in @p plan.
void checkGroupBinding(std::span<const SceneObject> objects, const Group& group,
                       MaterialPinMode mode, const FramePlan& plan, std::vector<std::string>& out)
{
    const std::size_t                  first = group.members.front();
    const std::vector<FramePlan::Draw> draws = plan.drawsOf(first);
    for (const std::size_t i : group.members)
    {
        if (!(objects[i].getMaterial() == objects[first].getMaterial()) ||
            !(plan.object(i).binding == plan.object(first).binding) ||
            !sameDraws(plan.drawsOf(i), draws))
        {
            out.push_back(std::format("{} {} in {}: object {} not as object {}", group.tree,
                                      group.role, materialPinModeName(mode), i, first));
        }
    }
}

}  // namespace

RenderMode renderModeOf(MaterialPinMode mode) noexcept
{
    switch (mode)
    {
        case MaterialPinMode::FINISHED:
            return RenderMode::FINISHED;
        case MaterialPinMode::UNFINISHED:
            return RenderMode::UNFINISHED;
        case MaterialPinMode::XRAY:
            return RenderMode::XRAY;
    }
    return RenderMode::FINISHED;
}

std::optional<RenderQuality> renderQualityNamed(std::string_view name) noexcept
{
    if (name == "LOW")
    {
        return RenderQuality::LOW;
    }
    if (name == "MEDIUM")
    {
        return RenderQuality::MEDIUM;
    }
    if (name == "HIGH")
    {
        return RenderQuality::HIGH;
    }
    return std::nullopt;
}

Material3DValues material3DValuesOf(const Material3D& material)
{
    Material3DValues values{.color                 = floatsOf(material.getColor()),
                            .opacity               = material.getOpacity(),
                            .shine                 = material.getShine(),
                            .roughness             = material.getRoughnessAmount(),
                            .opacityAffectsTexture = material.isOpacityAffectsTexture(),
                            .textured = material.getStyle() == Material3D::RenderStyle::TEXTURED,
                            .texture  = std::nullopt,
                            .missingImage = std::nullopt};
    const std::optional<TextureSource>& source = material.getTextureSource();
    if (source.has_value() && values.textured)
    {
        values.texture = MaterialTextureValues{
            .source       = sourcePinOf(*source),
            .name         = source->name,
            .edgeMode     = std::string(edgeModeName(material.getEdgeMode())),
            .scaleFromTop = material.getTextureTransform().isScaleFromTop(),
            .transform    = material.getTextureTransform().transformMatrix().data()};
    }
    else if (source.has_value())
    {
        values.missingImage = source->name;
    }
    return values;
}

MaterialBindValues materialBindValuesOf(const MaterialBinding&           binding,
                                        std::span<const FramePlan::Draw> draws)
{
    MaterialBindValues values{.color    = floatsOf(binding.objectColor),
                              .specular = floatsOf(binding.materialSpecular),
                              .textured = binding.renderStyle == Material3D::RenderStyle::TEXTURED,
                              .shine    = binding.shine,
                              .roughnessScale        = binding.roughnessScale,
                              .roughnessStrength     = binding.roughnessStrength,
                              .opacityAffectsTexture = binding.textureOpacityAffectsAlpha,
                              .opacity               = binding.opacity,
                              .xray                  = binding.xrayMode,
                              .texture               = std::nullopt,
                              .draws                 = drawValuesOf(draws)};
    if (binding.texture.has_value())
    {
        values.texture =
            BoundTextureValues{.source    = sourcePinOf(binding.texture->source),
                               .name      = binding.texture->source.name,
                               .wrap      = std::string(textureWrapName(binding.texture->wrap)),
                               .border    = binding.texture->wrap == TextureWrap::CLAMP_TO_BORDER
                                                ? std::optional(kStickerBorderColor)
                                                : std::nullopt,
                               .transform = binding.textureTransform.data()};
    }
    return values;
}

Material3DFactory::TextureLoadCheck documentTextureLoadCheck(const OpenRocketDocument& document)
{
    return [&document](const TextureSource& source) {
        if (source.kind == TextureSource::Kind::BUILT_IN)
        {
            return true;
        }
        const std::shared_ptr<DecalImage> image = document.findDecalImage(source.name);
        if (image == nullptr)
        {
            return false;
        }
        const auto bytes = image->getBytes();
        return bytes.has_value() && !bytes->empty();
    };
}

std::map<MaterialPinMode, FramePlan> figure3DMaterialPlansOf(
    std::span<const SceneObject> objects, std::span<const MaterialPinMode> modes,
    RenderQuality quality, const Preferences& preferences,
    UnfinishedMaterialCache& unfinishedMaterials)
{
    const SceneSelection                 nothing;
    const FramePlan::Frame               frame{.framebufferWidth  = kFrameWidth,
                                               .framebufferHeight = kFrameHeight};
    std::map<MaterialPinMode, FramePlan> plans;
    for (const MaterialPinMode mode : modes)
    {
        RenderingConfiguration config;
        config.getDisplay().setMode(renderModeOf(mode));
        config.getQuality().setQuality(quality);
        plans.emplace(mode, FramePlan::create(objects, nothing, config, frame, preferences,
                                              unfinishedMaterials));
    }
    return plans;
}

Figure3DMaterialRecord figure3DMaterialRecordOf(std::span<const SceneObject>                objects,
                                                const std::map<MaterialPinMode, FramePlan>& plans,
                                                std::span<const RocketComponent* const> treeOrder)
{
    Figure3DMaterialRecord                                    record;
    std::vector<std::pair<MaterialPinMode, const FramePlan*>> ofTheseObjects;
    for (const auto& [mode, plan] : plans)
    {
        if (isPlanOf(plan, objects, mode, record.problems))
        {
            ofTheseObjects.emplace_back(mode, &plan);
        }
    }
    for (const Group& group : groupsOf(objects, treeOrder, record.problems))
    {
        const SceneObject&   first = objects[group.members.front()];
        MaterialObjectValues values{.tree      = group.tree,
                                    .role      = group.role,
                                    .instances = group.members.size(),
                                    .material  = material3DValuesOf(first.getMaterial()),
                                    .modes     = {}};
        for (const auto& [mode, planOfMode] : ofTheseObjects)
        {
            const FramePlan& plan = *planOfMode;
            checkGroupBinding(objects, group, mode, plan, record.problems);
            values.modes.emplace(mode,
                                 materialBindValuesOf(plan.object(group.members.front()).binding,
                                                      plan.drawsOf(group.members.front())));
        }
        record.objects.push_back(std::move(values));
        record.motors.push_back(motorOf(first));
    }
    return record;
}

std::vector<MaterialObjectPin> figure3DMaterialPinsWithoutIgnoredDecals(
    std::vector<MaterialObjectPin> objects, std::string_view design,
    std::vector<std::string>& problems)
{
    if (design != kFigure3DMaterialIgnoredDecalsDesign)
    {
        return objects;
    }
    std::set<std::string_view> met;
    for (MaterialObjectPin& object : objects)
    {
        const std::optional<std::string>& image = object.material.missingImage;
        if (!image.has_value())
        {
            continue;
        }
        if (const std::optional<std::string_view> texture = parallelBoosterTextureNamed(*image);
            texture.has_value())
        {
            met.insert(*texture);
            object.material.missingImage.reset();
        }
    }
    if (met.size() != kParallelBoosterTextures.size())
    {
        problems.push_back(std::format("{}: {} of the {} ignored decals' images pinned", design,
                                       met.size(), kParallelBoosterTextures.size()));
    }
    return objects;
}

std::vector<std::string> figure3DMaterialMotorDifferences(
    std::span<const MaterialObjectPin> expected, const Figure3DMaterialRecord& record,
    std::string_view what)
{
    std::vector<std::string> out;
    if (expected.size() != record.motors.size())
    {
        return out;
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const std::optional<MaterialMotorPin>& pinned = expected[i].motor;
        const std::optional<MaterialMotorPin>& actual = record.motors[i];
        if (pinned.has_value() != actual.has_value() ||
            (pinned.has_value() && actual.has_value() &&
             (pinned->manufacturer != actual->manufacturer ||
              pinned->designation != actual->designation || pinned->digest != actual->digest)))
        {
            out.push_back(std::format("{}: object {} ({} {}): another motor", what, i,
                                      expected[i].tree, expected[i].role));
        }
    }
    return out;
}

}  // namespace QtRocket::Test
