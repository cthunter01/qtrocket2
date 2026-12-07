#include "QtRocket/figure3d/FramePlan.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <span>
#include <string_view>
#include <vector>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/FrameDrawPass.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/TransparencyPolicy.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{

namespace
{

/// The pass names, in PassKind's order.
constexpr std::array<std::string_view, FramePlan::kPassCount> kPassNames{
    "SHADOWS",
    "CLEAR",
    "OPAQUE",
    "OPAQUE_TEXELS",
    "MSAA_RESOLVE",
    "TRANSPARENCY",
    "ORIGIN_AXES",
    "ON_TOP_OPAQUE_TEXELS",
    "ON_TOP_OPAQUE",
    "CARETS",
    "POINT_OF_INTEREST",
    "AMBIENT_OCCLUSION",
    "OUTLINE",
    "FXAA",
    "PRESENT",
};

/// The passes whose draws drawsOf() gives: the main shader's geometry in the scene's colour.
constexpr std::array kGeometryPasses{
    FramePlan::PassKind::OPAQUE,
    FramePlan::PassKind::OPAQUE_TEXELS,
    FramePlan::PassKind::TRANSPARENCY,
    FramePlan::PassKind::ORIGIN_AXES,
    FramePlan::PassKind::ON_TOP_OPAQUE_TEXELS,
    FramePlan::PassKind::ON_TOP_OPAQUE,
};

[[nodiscard]] constexpr std::size_t passIndex(FramePlan::PassKind kind) noexcept
{
    return static_cast<std::size_t>(kind);
}

/// ShadowPass.shouldSkipObject() negated: not on top, not unlit, and the material's own opacity
/// not 0 or below (a NaN opacity casts, as Java's comparison is false for it).
[[nodiscard]] bool castsShadow(const SceneObject& object) noexcept
{
    const Material3D& material = object.getMaterial();
    const float       opacity  = material.getOpacity();
    return !object.isRenderOnTop() && !material.isUnlit() &&
           (std::isnan(opacity) || opacity > 0.0F);
}

/// The entry of @p object (the class comment's Object).
[[nodiscard]] FramePlan::Object objectEntry(const SceneObject&            object,
                                            const SceneSelection&         selection,
                                            const RenderingConfiguration& config,
                                            const Preferences&            preferences,
                                            UnfinishedMaterialCache&      unfinishedMaterials)
{
    const MaterialSubject& subject  = object.getMaterialSubject();
    const Material3D&      material = object.getMaterial();
    FramePlan::Object      entry;
    entry.binding =
        MaterialBinding::compute(subject, material, config, preferences, unfinishedMaterials);
    entry.effectiveOpacity = TransparencyPolicy::getEffectiveOpacity(subject, material, config);
    entry.transparent      = TransparencyPolicy::isTransparent(subject, material, config);
    entry.opaqueTextureFragments =
        TransparencyPolicy::mayProduceOpaqueTextureFragments(subject, material, config);
    entry.transparentBody   = TransparencyPolicy::isTransparentBodyComponent(subject);
    entry.figureTransparent = TransparencyPolicy::isFigureTransparentComponent(subject);
    entry.selected          = selection.isSelected(object);
    entry.shadowCaster      = castsShadow(object);
    entry.sceneObjectId     = object.getId();
    return entry;
}

/// What the passes are made from.
class PassBuilder
{
public:
    PassBuilder(std::span<const SceneObject> objects, std::span<const FramePlan::Object> entries,
                bool cullBackFaces) noexcept
      : m_objects{objects}, m_entries{entries}, m_cullBackFaces{cullBackFaces}
    {
    }

    /// GeometryPass.renderObject(object, false): the frame's culling, the binding's
    /// hideInnerSurfaces.
    [[nodiscard]] FramePlan::Draw objectDraw(std::size_t index, FrameDrawPass pass,
                                             bool depthTest) const
    {
        return FramePlan::Draw{.object            = index,
                               .pass              = pass,
                               .cull              = m_cullBackFaces,
                               .hideInnerSurfaces = m_entries[index].binding.hideInnerSurfaces,
                               .depthTest         = depthTest};
    }

    /// GeometryPass.renderTransparentObject(): a transparent body shell without culling, its
    /// inside surfaces hidden unless its role is SECONDARY (GeometryPass.java:214-230: Java's
    /// null role, a motor's, is not SECONDARY); any other object as objectDraw().
    [[nodiscard]] FramePlan::Draw transparentObjectDraw(std::size_t index, FrameDrawPass pass,
                                                        bool depthTest) const
    {
        FramePlan::Draw draw = objectDraw(index, pass, depthTest);
        if (m_entries[index].transparentBody)
        {
            draw.cull = false;
            const bool forceHideInnerSurfaces =
                m_objects[index].getAppearanceRole() != ComponentAppearanceRole::SECONDARY;
            draw.hideInnerSurfaces = draw.hideInnerSurfaces || forceHideInnerSurfaces;
        }
        return draw;
    }

    /// The scene's objects for which @p wanted holds.
    template <typename Predicate>
    [[nodiscard]] std::vector<std::size_t> indicesWhere(Predicate wanted) const
    {
        std::vector<std::size_t> indices;
        for (std::size_t i = 0; i < m_objects.size(); ++i)
        {
            if (wanted(m_objects[i], m_entries[i]))
            {
                indices.push_back(i);
            }
        }
        return indices;
    }

    /// GeometryPass.render(): the opaque pass, then the opaque texels' pass.
    void addMainGeometry(FramePlan::Pass& opaque, FramePlan::Pass& texels) const
    {
        opaque.runs = true;
        for (const std::size_t i :
             indicesWhere([](const SceneObject& o, const FramePlan::Object& e) {
                 return !o.isRenderOnTop() && !e.transparent;
             }))
        {
            opaque.draws.push_back(objectDraw(i, FrameDrawPass::OPAQUE, true));
        }
        texels.runs = true;
        for (const std::size_t i :
             indicesWhere([](const SceneObject& o, const FramePlan::Object& e) {
                 return !o.isRenderOnTop() && e.opaqueTextureFragments;
             }))
        {
            texels.draws.push_back(transparentObjectDraw(i, FrameDrawPass::OPAQUE_TEXELS, true));
        }
    }

    /// GeometryPass.renderTransparent()'s weighted blended transparency
    /// (renderTransparentGeometry()): the transparent objects not on top, depth tested, then those
    /// on top without the depth test, when any object is transparent.
    void addTransparency(FramePlan::Pass& transparency) const
    {
        transparency.runs = std::ranges::any_of(
            m_entries, [](const FramePlan::Object& entry) { return entry.transparent; });
        if (!transparency.runs)
        {
            return;
        }
        for (const std::size_t i :
             indicesWhere([](const SceneObject& o, const FramePlan::Object& e) {
                 return !o.isRenderOnTop() && e.transparent;
             }))
        {
            transparency.draws.push_back(
                transparentObjectDraw(i, FrameDrawPass::TRANSPARENT, true));
        }
        for (const std::size_t i :
             indicesWhere([](const SceneObject& o, const FramePlan::Object& e) {
                 return o.isRenderOnTop() && e.transparent;
             }))
        {
            transparency.draws.push_back(
                transparentObjectDraw(i, FrameDrawPass::TRANSPARENT, false));
        }
    }

    /// GeometryPass.renderOpaqueOnTop(): the origin axes in their own depth buffer (when there are
    /// any on top), then the other objects on top without the depth test, their opaque texels and
    /// the opaque ones.
    void addOnTop(FramePlan::Pass& axes, FramePlan::Pass& texels, FramePlan::Pass& opaque) const
    {
        axes.runs = !indicesWhere([](const SceneObject& o, const FramePlan::Object&) {
                         return o.isRenderOnTop() && o.isOriginAxis();
                     }).empty();
        for (const std::size_t i :
             indicesWhere([](const SceneObject& o, const FramePlan::Object& e) {
                 return o.isRenderOnTop() && o.isOriginAxis() && !e.transparent;
             }))
        {
            axes.draws.push_back(objectDraw(i, FrameDrawPass::OPAQUE, true));
        }
        texels.runs = true;
        for (const std::size_t i :
             indicesWhere([](const SceneObject& o, const FramePlan::Object& e) {
                 return o.isRenderOnTop() && !o.isOriginAxis() && e.opaqueTextureFragments;
             }))
        {
            texels.draws.push_back(transparentObjectDraw(i, FrameDrawPass::OPAQUE_TEXELS, false));
        }
        opaque.runs = true;
        for (const std::size_t i :
             indicesWhere([](const SceneObject& o, const FramePlan::Object& e) {
                 return o.isRenderOnTop() && !o.isOriginAxis() && !e.transparent;
             }))
        {
            opaque.draws.push_back(objectDraw(i, FrameDrawPass::OPAQUE, false));
        }
    }

    /// ShadowPass's casters, each with back faces culled.
    void addShadows(FramePlan::Pass& shadows) const
    {
        for (const std::size_t i : indicesWhere(
                 [](const SceneObject&, const FramePlan::Object& e) { return e.shadowCaster; }))
        {
            FramePlan::Draw draw   = objectDraw(i, FrameDrawPass::OPAQUE, true);
            draw.cull              = true;
            draw.hideInnerSurfaces = false;
            shadows.draws.push_back(draw);
        }
    }

    /// OutlinePass's mask: the selected objects, depth tested, with the frame's culling
    /// (forceWhite: no inside surface is hidden).
    void addOutline(FramePlan::Pass& outline) const
    {
        for (const std::size_t i : indicesWhere(
                 [](const SceneObject&, const FramePlan::Object& e) { return e.selected; }))
        {
            FramePlan::Draw draw   = objectDraw(i, FrameDrawPass::OPAQUE, true);
            draw.hideInnerSurfaces = false;
            outline.draws.push_back(draw);
        }
    }

private:
    std::span<const SceneObject>       m_objects;
    std::span<const FramePlan::Object> m_entries;
    bool                               m_cullBackFaces;
};

/// The colour clearRenderTarget() and BackgroundPass leave in the scene target (the class comment).
[[nodiscard]] Vector4f clearColorOf(const FramePlan::Frame& frame) noexcept
{
    const Vector4f& color = frame.background;
    if (frame.renderBackground)
    {
        return {color.x, color.y, color.z, 1.0F};
    }
    return {color.x * color.w, color.y * color.w, color.z * color.w, color.w};
}

}  // namespace

FramePlan FramePlan::create(std::span<const SceneObject> objects, const SceneSelection& selection,
                            const RenderingConfiguration& config, const Frame& frame,
                            const Preferences&       preferences,
                            UnfinishedMaterialCache& unfinishedMaterials)
{
    const GraphicsQualitySettings& quality = config.getQuality();
    const VisualEffectsSettings&   effects = config.getVisualEffects();
    FramePlan                      plan;
    plan.m_frame         = frame;
    plan.m_mode          = config.getDisplay().getMode();
    plan.m_quality       = quality.getQuality();
    plan.m_reduceEffects = frame.interactionMode && quality.shouldReduceEffectsDuringInteraction();
    plan.m_cullBackFaces = quality.isBackfaceCullingEnabled() && plan.m_mode != RenderMode::XRAY;
    plan.m_roughnessBump = MaterialBinding::roughnessBumpEnabled(quality, plan.m_reduceEffects);
    plan.m_clearColor    = clearColorOf(frame);
    plan.m_sampleCount   = quality.getSceneSampleCount();

    plan.m_objects.reserve(objects.size());
    for (const SceneObject& object : objects)
    {
        plan.m_objects.push_back(
            objectEntry(object, selection, config, preferences, unfinishedMaterials));
    }

    plan.m_passes.reserve(kPassCount);
    for (const PassKind kind : kAllPasses)
    {
        plan.m_passes.push_back(Pass{.kind = kind, .runs = false, .draws = {}});
    }
    const auto passAt = [&plan](PassKind kind) -> Pass& { return plan.m_passes[passIndex(kind)]; };
    const PassBuilder builder(objects, plan.m_objects, plan.m_cullBackFaces);

    Pass& shadows = passAt(PassKind::SHADOWS);
    shadows.runs  = quality.isShadowsEnabled() && !plan.m_reduceEffects;
    if (shadows.runs)
    {
        builder.addShadows(shadows);
    }
    passAt(PassKind::CLEAR).runs = true;
    builder.addMainGeometry(passAt(PassKind::OPAQUE), passAt(PassKind::OPAQUE_TEXELS));
    passAt(PassKind::MSAA_RESOLVE).runs = plan.m_sampleCount > 0;
    builder.addTransparency(passAt(PassKind::TRANSPARENCY));
    builder.addOnTop(passAt(PassKind::ORIGIN_AXES), passAt(PassKind::ON_TOP_OPAQUE_TEXELS),
                     passAt(PassKind::ON_TOP_OPAQUE));
    passAt(PassKind::CARETS).runs            = effects.areCaretsVisible();
    passAt(PassKind::POINT_OF_INTEREST).runs = effects.isCameraPointOfInterestVisible();
    passAt(PassKind::AMBIENT_OCCLUSION).runs =
        quality.isAmbientOcclusionEnabled() && !plan.m_reduceEffects;
    Pass& outline = passAt(PassKind::OUTLINE);
    outline.runs  = !plan.m_reduceEffects;
    if (outline.runs)
    {
        builder.addOutline(outline);
    }
    passAt(PassKind::FXAA).runs    = quality.isFxaaEnabled();
    passAt(PassKind::PRESENT).runs = true;
    return plan;
}

std::string_view FramePlan::passName(PassKind kind) noexcept
{
    const std::size_t index = passIndex(kind);
    return index < kPassNames.size() ? kPassNames.at(index) : std::string_view("?");
}

const FramePlan::Pass& FramePlan::pass(PassKind kind) const noexcept
{
    return m_passes[passIndex(kind)];
}

const FramePlan::Object& FramePlan::object(std::size_t index) const
{
    if (index >= m_objects.size())
    {
        bug(std::format("FramePlan: no object {} of {}", index, m_objects.size()));
    }
    return m_objects[index];
}

std::vector<FramePlan::Draw> FramePlan::drawsOf(std::size_t index) const
{
    if (index >= m_objects.size())
    {
        bug(std::format("FramePlan: no object {} of {}", index, m_objects.size()));
    }
    std::vector<Draw> draws;
    for (const PassKind kind : kGeometryPasses)
    {
        for (const Draw& draw : pass(kind).draws)
        {
            if (draw.object == index)
            {
                draws.push_back(draw);
            }
        }
    }
    return draws;
}

}  // namespace QtRocket
