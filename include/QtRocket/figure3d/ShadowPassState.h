#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/SceneLightingUniforms.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

/// The CPU part of OpenRocket's figure3d/rendering/passes/ShadowPass (ShadowPass.java): what the
/// 3D view's shadow map is, which the GUI's ShadowPass (the area figure3d, Milestone 6 run 4, O1)
/// draws with the depth program of shadow_vertex.glsl and shadow_fragment.glsl and the main
/// program samples (SceneLighting's shadow uniforms). A plain value of the GUI thread, Qt-free and
/// GL-free: the map's size, whether shadows are on, the light that casts them, the matrix into its
/// clip space fitted to the shadow casters, and whether the map must be drawn again.
///
/// - The map's size (updateShadowMapSize(), ShadowPass.java:505-510): the larger of the frame's
///   width and height (the last resize()), times the quality's resolution scale (LOW 0.6, MEDIUM
///   1.0, HIGH 1.4, setQuality(); 1.0 before any quality) in float, narrowed to an int as Java's
///   (int) cast narrows, then clamped to [kMinShadowMapSize, the largest size]: the largest size is
///   given at construction (Java's 4096, or 2048 on a GPU that shares the system's memory: the
///   GUI's GpuMemoryProfile::maxShadowMapSize()). resize() and setQuality() say whether the size
///   changed, after which the GUI makes its map again (initializeFramebuffer()) and calls
///   markShadowMapDirty().
/// - Shadows are drawn while setEnabled(true) (RealisticRenderer.render() sets it at every frame
///   to the quality's shadows and not an interaction that reduces the effects,
///   RealisticRenderer.java:203-205: FramePlan's SHADOWS pass runs). Turned off, and whenever no
///   shadow can be made, the state is reset (resetShadowState(): no map, no casting light, the
///   identity matrix, the map to be drawn again).
/// - prepare() is render()'s decision before it draws (ShadowPass.java:155-179): with shadows on,
///   the first directional light casts them (SceneLightingUniforms::shadowCastingLight(),
///   selectDirectionalLight()); a signature of what the map depends on (the quality, the map's
///   size, the light's index and direction, every object's id, whether it is on top or unlit, its
///   material's opacity, and of each caster its mesh and model matrix: computeShadowSignature(),
///   with Java's FNV-1a constants) keeps the map of the frame before when nothing changed and it
///   is valid and not dirty (KEEP); otherwise the light-space matrix is fitted to the casters
///   (DRAW), or, without a caster, the state is reset (NONE). The GUI draws the casters after a
///   DRAW and then calls markDrawn(); a draw that fails leaves the map dirty.
/// - The casters are FramePlan's (FramePlan::Object::shadowCaster, ShadowPass.shouldSkipObject()
///   negated: not on top, not unlit, a material opacity not 0 or below), in the scene's order: the
///   draws of the plan's SHADOWS pass.
/// - The light-space matrix (buildLightSpaceMatrix(), ShadowPass.java:238-285), all in float as
///   Java computes it with JOML: the casters' world bounds (each mesh's bounding box's eight
///   corners through its model matrix: computeShadowCasterBounds()), their centre and radius; the
///   light placed at max(28, radius + 18) against its normalized direction from the centre,
///   looking at it with +y up (+z when the direction is within 0.99 of vertical); the casters'
///   bounds again in that view; an orthographic box of their x and y spans (at least 6 each), each
///   padded by max(15 %, 1.5) on both sides, its centre snapped to the map's texel grid
///   (snapProjectionCenter(): Math.round(c / texel) * texel), its near plane max(0.5,
///   -(maxZ + zPadding)) and its far plane max(near + 24, -(minZ - zPadding)), zPadding being
///   max(35 % of the largest span (z's at least 1), 6); the projection times the view.
///
/// Deviations from OpenRocket: the casters' mesh identity in the signature is the address of the
/// core's Mesh (SceneObject::getMeshKey(), through std::hash) where Java hashes
/// System.identityHashCode() of its Mesh: the signature's values differ, not when they change;
/// Java's mesh-less objects (never in QtRocket) are not checked. The GL half (the framebuffer and
/// its depth texture, the depth program, the pass's GL state) is the GUI's ShadowPass.
class ShadowPassState
{
public:
    /// MIN_SHADOW_MAP_SIZE: the smallest map, in pixels.
    static constexpr int kMinShadowMapSize = 1024;
    /// MIN_LIGHT_DISTANCE: the light's least distance from the casters' centre, in world units.
    static constexpr float kMinLightDistance = 28.0F;
    /// LIGHT_DISTANCE_MARGIN: added to the casters' radius for the light's distance.
    static constexpr float kLightDistanceMargin = 18.0F;
    /// MIN_SHADOW_WORLD_SIZE: the least x and y span of the light's box.
    static constexpr float kMinShadowWorldSize = 6.0F;
    /// XY_PADDING_RATIO and MIN_XY_PADDING: the box's x and y padding on each side.
    static constexpr float kXyPaddingRatio = 0.15F;
    static constexpr float kMinXyPadding   = 1.5F;
    /// Z_PADDING_RATIO and MIN_Z_PADDING: the box's depth padding.
    static constexpr float kZPaddingRatio = 0.35F;
    static constexpr float kMinZPadding   = 6.0F;
    /// MIN_NEAR_PLANE: the box's nearest near plane.
    static constexpr float kMinNearPlane = 0.5F;
    /// MIN_DEPTH_RANGE: the box's least depth.
    static constexpr float kMinDepthRange = 24.0F;
    /// SHADOW_STRENGTH: how much a shadow takes from its light (the shader's shadowStrength).
    static constexpr float kShadowStrength = 0.68F;
    /// The polygon offset of the casters' depth (glPolygonOffset(2.0f, 4.0f)).
    static constexpr float kPolygonOffsetFactor = 2.0F;
    static constexpr float kPolygonOffsetUnits  = 4.0F;
    /// HASH_OFFSET and HASH_PRIME: the signature's FNV-1a constants.
    static constexpr std::uint64_t kHashOffset = 0xcbf29ce484222325ULL;
    static constexpr std::uint64_t kHashPrime  = 0x100000001b3ULL;

    /// What prepare() decided for a frame.
    enum class Step : std::uint8_t
    {
        /// No shadow (off, no directional light or no caster): the state was reset.
        NONE,
        /// The map of the frame before is the frame's (its signature did not change).
        KEEP,
        /// The map must be drawn: the casters with lightSpaceMatrix(), then markDrawn().
        DRAW,
    };

    /// The state of a map for frames of @p initialWidth x @p initialHeight pixels, at most
    /// @p maxShadowMapSize pixels large (ShadowPass's constructor: 4096, or 2048 on a GPU that
    /// shares the system's memory), shadows on (as a new ShadowPass is, until setEnabled()), no
    /// quality yet (the resolution scale 1), no map drawn.
    ShadowPassState(int initialWidth, int initialHeight, int maxShadowMapSize) noexcept;

    /// The largest map, as given at construction.
    [[nodiscard]] int maxShadowMapSize() const noexcept { return m_maxShadowMapSize; }
    /// The map's size in pixels (its width and its height).
    [[nodiscard]] int shadowMapSize() const noexcept { return m_shadowMapSize; }
    /// The quality setQuality() was given last (none before the first).
    [[nodiscard]] const std::optional<RenderQuality>& quality() const noexcept { return m_quality; }
    /// The resolution scale of that quality (1 before the first).
    [[nodiscard]] float resolutionScale() const noexcept { return m_resolutionScale; }

    /// resize(int, int): the frame's new size; whether the map's size changed (the map is then
    /// made again, and markShadowMapDirty() called).
    [[nodiscard]] bool resize(int width, int height) noexcept;

    /// setQuality(): the resolution scale of @p quality; nothing when the quality and its scale
    /// are those already set; otherwise the map's size computed again and the map marked dirty:
    /// whether its size changed (the map is then made again). @throws BugError for a quality
    /// outside LOW, MEDIUM and HIGH.
    [[nodiscard]] bool setQuality(RenderQuality quality);

    /// setEnabled(): shadows on or off; turned off, the state is reset; turned on, the map is
    /// marked dirty; nothing when it already is so.
    void setEnabled(bool enabled) noexcept;
    /// Whether shadows are on.
    [[nodiscard]] bool isEnabled() const noexcept { return m_enabled; }

    /// resetShadowState(): no map, no casting light (-1), no light direction (0, 0, 0), the
    /// identity matrix, the map dirty.
    void resetShadowState() noexcept;
    /// markShadowMapDirty(): the map is drawn at the next frame that makes one.
    void markShadowMapDirty() noexcept;

    /// render()'s decision for a frame of @p plan (FramePlan::create() of @p objects) lit by
    /// @p lights (LightModel::getLights()), as the class comment says. @throws BugError when
    /// @p plan is not of @p objects (another count, or an entry of another object).
    [[nodiscard]] Step prepare(const FramePlan& plan, std::span<const SceneObject> objects,
                               std::span<const Light> lights);

    /// After a DRAW whose casters were drawn: the signature kept, the map no longer dirty.
    void markDrawn() noexcept;

    /// hasShadowMap(): whether the frame has a map (a DRAW or a KEEP).
    [[nodiscard]] bool hasShadowMap() const noexcept { return m_hasValidShadow; }
    /// getShadowCastingLightIndex(): the index of the light casting the shadow, -1 without one.
    [[nodiscard]] int castingLightIndex() const noexcept { return m_castingLightIndex; }
    /// getActiveLightDirection(): the casting light's direction as it was given ((0, 0, 0)
    /// without one).
    [[nodiscard]] const Vector3f& activeLightDirection() const noexcept
    {
        return m_activeLightDirection;
    }
    /// getLightSpaceMatrix(): the matrix into the casting light's clip space (the identity without
    /// a map).
    [[nodiscard]] const Matrix4f& lightSpaceMatrix() const noexcept { return m_lightSpaceMatrix; }
    /// Whether the map must be drawn at the next frame that makes one.
    [[nodiscard]] bool isShadowMapDirty() const noexcept { return m_shadowMapDirty; }

    /// What SceneLighting's shadow uniforms take of the map (SceneLightingUniforms::compute()'s
    /// shadowMap): the casting light and kShadowStrength while there is a map, else none.
    [[nodiscard]] std::optional<SceneLightingUniforms::ShadowMap> shadowMap() const noexcept;

    /// The resolution scale of @p quality (ShadowPass.setQuality()'s switch): LOW 0.6, MEDIUM 1.0,
    /// HIGH 1.4. @throws BugError for another value.
    [[nodiscard]] static float resolutionScaleOf(RenderQuality quality);

    /// updateShadowMapSize(): the size of a map for frames of @p width x @p height pixels at the
    /// resolution scale @p scale, at most @p maxShadowMapSize (the class comment).
    [[nodiscard]] static int shadowMapSizeFor(int width, int height, float scale,
                                              int maxShadowMapSize) noexcept;

    /// buildLightSpaceMatrix(): the matrix into the clip space of a directional light shining in
    /// @p lightDirection that holds every caster of @p plan (of @p objects) in a map of
    /// @p shadowMapSize pixels (the class comment); none without a caster.
    [[nodiscard]] static std::optional<Matrix4f> fitLightSpaceMatrix(
        const FramePlan& plan, std::span<const SceneObject> objects, const Vector3f& lightDirection,
        int shadowMapSize);

private:
    /// computeShadowSignature().
    [[nodiscard]] std::uint64_t signatureOf(const FramePlan&             plan,
                                            std::span<const SceneObject> objects,
                                            std::size_t                  lightIndex) const;

    int                          m_maxShadowMapSize;
    int                          m_lastViewportWidth;
    int                          m_lastViewportHeight;
    int                          m_shadowMapSize{0};
    std::optional<RenderQuality> m_quality;
    float                        m_resolutionScale{1.0F};
    bool                         m_enabled{true};
    int                          m_castingLightIndex{SceneLightingUniforms::kNoShadowLight};
    bool                         m_hasValidShadow{false};
    bool                         m_shadowMapDirty{true};
    bool                         m_hasLastSignature{false};
    std::uint64_t                m_lastSignature{0};
    std::uint64_t                m_pendingSignature{0};
    Vector3f                     m_activeLightDirection;
    Matrix4f                     m_lightSpaceMatrix;
};

}  // namespace QtRocket
