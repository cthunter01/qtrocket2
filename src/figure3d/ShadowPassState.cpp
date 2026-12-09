#include "QtRocket/figure3d/ShadowPassState.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/SceneLightingUniforms.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

/// Java's Math.max(float, float), exact through double.
[[nodiscard]] float javaMaxFloat(float a, float b) noexcept
{
    return static_cast<float>(MathUtil::javaMax(static_cast<double>(a), static_cast<double>(b)));
}

/// Java's Math.round(float): floor(value + 1/2) computed exactly (a float widens to a double
/// exactly, and MathUtil::javaRound() is Math.round(double)), then Java's (int) narrowing: NaN 0,
/// saturated to the int range.
[[nodiscard]] int javaRoundFloat(float value) noexcept
{
    const std::int64_t rounded = MathUtil::javaRound(static_cast<double>(value));
    return static_cast<int>(std::clamp<std::int64_t>(rounded, std::numeric_limits<int>::min(),
                                                     std::numeric_limits<int>::max()));
}

/// resetBounds(): the bounds of nothing.
void resetBounds(Vector3f& minBounds, Vector3f& maxBounds) noexcept
{
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    minBounds.set(kInfinity, kInfinity, kInfinity);
    maxBounds.set(-kInfinity, -kInfinity, -kInfinity);
}

/// expandBoundsWithMesh(): @p minBounds and @p maxBounds grown by the eight corners of @p mesh's
/// bounding box through @p transform.
void expandBoundsWithMesh(const Mesh& mesh, const Matrix4f& transform, Vector3f& minBounds,
                          Vector3f& maxBounds) noexcept
{
    const Vector3f& boundsMin = mesh.boundsMin();
    const Vector3f& boundsMax = mesh.boundsMax();
    for (int xIndex = 0; xIndex < 2; ++xIndex)
    {
        const float x = xIndex == 0 ? boundsMin.x : boundsMax.x;
        for (int yIndex = 0; yIndex < 2; ++yIndex)
        {
            const float y = yIndex == 0 ? boundsMin.y : boundsMax.y;
            for (int zIndex = 0; zIndex < 2; ++zIndex)
            {
                const float z = zIndex == 0 ? boundsMin.z : boundsMax.z;
                Vector3f    corner(x, y, z);
                transform.transformPosition(corner);
                minBounds.min(corner);
                maxBounds.max(corner);
            }
        }
    }
}

/// computeShadowCasterBounds(): the bounds of @p plan's casters (of @p objects), through
/// @p spaceTransform when it is given; whether there is a caster.
bool computeShadowCasterBounds(const FramePlan& plan, std::span<const SceneObject> objects,
                               const Matrix4f* spaceTransform, Vector3f& minBounds,
                               Vector3f& maxBounds) noexcept
{
    resetBounds(minBounds, maxBounds);
    bool foundShadowCaster = false;
    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        if (!plan.objects()[index].shadowCaster)
        {
            continue;
        }
        const SceneObject& object = objects[index];
        Matrix4f           transform;
        if (spaceTransform == nullptr)
        {
            transform.set(object.getModelMatrix());
        }
        else
        {
            transform.set(*spaceTransform).mul(object.getModelMatrix());
        }
        expandBoundsWithMesh(*object.getMesh(), transform, minBounds, maxBounds);
        foundShadowCaster = true;
    }
    return foundShadowCaster;
}

/// snapProjectionCenter(): @p center on the texel grid of a map of @p shadowMapSize pixels over
/// @p span world units.
[[nodiscard]] float snapProjectionCenter(float center, float span, int shadowMapSize) noexcept
{
    if (shadowMapSize <= 0 || span <= 0.0F)
    {
        return center;
    }
    const float texelSize = span / static_cast<float>(shadowMapSize);
    return static_cast<float>(javaRoundFloat(center / texelSize)) * texelSize;
}

/// hashLong(): the FNV-1a step of a long.
[[nodiscard]] std::uint64_t hashLong(std::uint64_t hash, std::uint64_t value) noexcept
{
    hash ^= value;
    return hash * ShadowPassState::kHashPrime;
}

/// hashInt(): of an int, as Integer.toUnsignedLong() widens it.
[[nodiscard]] std::uint64_t hashInt(std::uint64_t hash, std::int32_t value) noexcept
{
    return hashLong(hash, static_cast<std::uint64_t>(static_cast<std::uint32_t>(value)));
}

/// hashBoolean().
[[nodiscard]] std::uint64_t hashBoolean(std::uint64_t hash, bool value) noexcept
{
    return hashInt(hash, value ? 1 : 0);
}

/// hashFloat(): of Float.floatToIntBits() (every NaN the canonical one).
[[nodiscard]] std::uint64_t hashFloat(std::uint64_t hash, float value) noexcept
{
    constexpr std::uint32_t kCanonicalNan = 0x7fc00000U;
    const std::uint32_t     bits =
        std::isnan(value) ? kCanonicalNan : std::bit_cast<std::uint32_t>(value);
    return hashLong(hash, static_cast<std::uint64_t>(bits));
}

/// hashVector().
[[nodiscard]] std::uint64_t hashVector(std::uint64_t hash, const Vector3f& vector) noexcept
{
    hash = hashFloat(hash, vector.x);
    hash = hashFloat(hash, vector.y);
    return hashFloat(hash, vector.z);
}

/// hashMatrix(): its sixteen values, column by column (m00, m01, ..., m33).
[[nodiscard]] std::uint64_t hashMatrix(std::uint64_t hash, const Matrix4f& matrix) noexcept
{
    for (const float value : matrix.data())
    {
        hash = hashFloat(hash, value);
    }
    return hash;
}

/// hashUuid().
[[nodiscard]] std::uint64_t hashUuid(std::uint64_t hash, const Uuid& id) noexcept
{
    hash = hashLong(hash, id.mostSignificantBits());
    return hashLong(hash, id.leastSignificantBits());
}

/// Whether @p plan is of @p objects (FramePlan's rule for a plan kept apart from its objects).
[[nodiscard]] bool planOf(const FramePlan& plan, std::span<const SceneObject> objects) noexcept
{
    const std::span<const FramePlan::Object> entries = plan.objects();
    if (entries.size() != objects.size())
    {
        return false;
    }
    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        if (entries[index].sceneObjectId != objects[index].getId())
        {
            return false;
        }
    }
    return true;
}

}  // namespace

ShadowPassState::ShadowPassState(int initialWidth, int initialHeight, int maxShadowMapSize) noexcept
  : m_maxShadowMapSize(maxShadowMapSize),
    m_lastViewportWidth(initialWidth),
    m_lastViewportHeight(initialHeight)
{
    m_shadowMapSize =
        shadowMapSizeFor(initialWidth, initialHeight, m_resolutionScale, m_maxShadowMapSize);
}

bool ShadowPassState::resize(int width, int height) noexcept
{
    m_lastViewportWidth    = width;
    m_lastViewportHeight   = height;
    const int previousSize = m_shadowMapSize;
    m_shadowMapSize        = shadowMapSizeFor(width, height, m_resolutionScale, m_maxShadowMapSize);
    return previousSize != m_shadowMapSize;
}

bool ShadowPassState::setQuality(RenderQuality quality)
{
    const float newScale = resolutionScaleOf(quality);
    if (m_quality == quality && m_resolutionScale == newScale)
    {
        return false;
    }
    m_quality              = quality;
    m_resolutionScale      = newScale;
    const int previousSize = m_shadowMapSize;
    m_shadowMapSize = shadowMapSizeFor(m_lastViewportWidth, m_lastViewportHeight, m_resolutionScale,
                                       m_maxShadowMapSize);
    markShadowMapDirty();
    return previousSize != m_shadowMapSize;
}

void ShadowPassState::setEnabled(bool enabled) noexcept
{
    if (m_enabled == enabled)
    {
        return;
    }
    m_enabled = enabled;
    if (!enabled)
    {
        resetShadowState();
    }
    else
    {
        markShadowMapDirty();
    }
}

void ShadowPassState::resetShadowState() noexcept
{
    m_hasValidShadow    = false;
    m_castingLightIndex = SceneLightingUniforms::kNoShadowLight;
    m_activeLightDirection.zero();
    m_lightSpaceMatrix.identity();
    markShadowMapDirty();
}

void ShadowPassState::markShadowMapDirty() noexcept
{
    m_shadowMapDirty   = true;
    m_hasLastSignature = false;
}

ShadowPassState::Step ShadowPassState::prepare(const FramePlan&             plan,
                                               std::span<const SceneObject> objects,
                                               std::span<const Light>       lights)
{
    QTROCKET_ASSERT(planOf(plan, objects));
    if (!m_enabled)
    {
        resetShadowState();
        return Step::NONE;
    }

    const std::optional<std::size_t> light = SceneLightingUniforms::shadowCastingLight(lights);
    if (!light.has_value())
    {
        resetShadowState();
        return Step::NONE;
    }

    m_activeLightDirection.set(lights[*light].getDirection());
    m_castingLightIndex           = static_cast<int>(*light);
    const std::uint64_t signature = signatureOf(plan, objects, *light);
    if (m_hasValidShadow && !m_shadowMapDirty && m_hasLastSignature && signature == m_lastSignature)
    {
        return Step::KEEP;
    }

    const std::optional<Matrix4f> matrix =
        fitLightSpaceMatrix(plan, objects, lights[*light].getDirection(), m_shadowMapSize);
    if (!matrix.has_value())
    {
        resetShadowState();
        return Step::NONE;
    }
    m_lightSpaceMatrix.set(*matrix);
    m_hasValidShadow   = true;
    m_pendingSignature = signature;
    return Step::DRAW;
}

void ShadowPassState::markDrawn() noexcept
{
    m_lastSignature    = m_pendingSignature;
    m_hasLastSignature = true;
    m_shadowMapDirty   = false;
}

std::optional<SceneLightingUniforms::ShadowMap> ShadowPassState::shadowMap() const noexcept
{
    if (!m_hasValidShadow)
    {
        return std::nullopt;
    }
    return SceneLightingUniforms::ShadowMap{.castingLightIndex = m_castingLightIndex,
                                            .strength          = kShadowStrength};
}

float ShadowPassState::resolutionScaleOf(RenderQuality quality)
{
    switch (quality)
    {
        case RenderQuality::LOW:
            return 0.6F;
        case RenderQuality::MEDIUM:
            return 1.0F;
        case RenderQuality::HIGH:
            return 1.4F;
    }
    QTROCKET_UNREACHABLE();
}

int ShadowPassState::shadowMapSizeFor(int width, int height, float scale,
                                      int maxShadowMapSize) noexcept
{
    int targetSize = std::max(width, height);
    // (int) (targetSize * resolutionScale): the int widened to float, the product in float.
    targetSize = MathUtil::javaIntCast(static_cast<double>(static_cast<float>(targetSize) * scale));
    return MathUtil::clamp(targetSize, kMinShadowMapSize, maxShadowMapSize);
}

std::optional<Matrix4f> ShadowPassState::fitLightSpaceMatrix(const FramePlan&             plan,
                                                             std::span<const SceneObject> objects,
                                                             const Vector3f& lightDirection,
                                                             int             shadowMapSize)
{
    QTROCKET_ASSERT(planOf(plan, objects));
    Vector3f worldBoundsMin;
    Vector3f worldBoundsMax;
    if (!computeShadowCasterBounds(plan, objects, nullptr, worldBoundsMin, worldBoundsMax))
    {
        return std::nullopt;
    }

    Vector3f center;
    center.set(worldBoundsMin).add(worldBoundsMax).mul(0.5F);
    Vector3f dimensions;
    dimensions.set(worldBoundsMax).sub(worldBoundsMin);
    const float worldRadius   = dimensions.length() * 0.5F;
    const float lightDistance = javaMaxFloat(kMinLightDistance, worldRadius + kLightDistanceMargin);

    Vector3f direction;
    direction.set(lightDirection).normalize();
    Vector3f up(0.0F, 1.0F, 0.0F);
    if (std::abs(direction.dot(up)) > 0.99F)
    {
        up.set(0.0F, 0.0F, 1.0F);
    }

    Vector3f lightPosition;
    lightPosition.set(direction).mul(-lightDistance).add(center);
    Matrix4f lightView;
    lightView.identity().lookAt(lightPosition, center, up);

    Vector3f lightBoundsMin;
    Vector3f lightBoundsMax;
    if (!computeShadowCasterBounds(plan, objects, &lightView, lightBoundsMin, lightBoundsMax))
    {
        return std::nullopt;
    }

    const float spanX = javaMaxFloat(lightBoundsMax.x - lightBoundsMin.x, kMinShadowWorldSize);
    const float spanY = javaMaxFloat(lightBoundsMax.y - lightBoundsMin.y, kMinShadowWorldSize);
    const float spanZ = javaMaxFloat(lightBoundsMax.z - lightBoundsMin.z, 1.0F);

    const float paddingX = javaMaxFloat(spanX * kXyPaddingRatio, kMinXyPadding);
    const float paddingY = javaMaxFloat(spanY * kXyPaddingRatio, kMinXyPadding);
    const float paddingZ = javaMaxFloat(
        javaMaxFloat(javaMaxFloat(spanX, spanY), spanZ) * kZPaddingRatio, kMinZPadding);

    const float width  = spanX + (paddingX * 2.0F);
    const float height = spanY + (paddingY * 2.0F);
    const float centerX =
        snapProjectionCenter((lightBoundsMin.x + lightBoundsMax.x) * 0.5F, width, shadowMapSize);
    const float centerY =
        snapProjectionCenter((lightBoundsMin.y + lightBoundsMax.y) * 0.5F, height, shadowMapSize);

    const float left   = centerX - (width * 0.5F);
    const float right  = centerX + (width * 0.5F);
    const float bottom = centerY - (height * 0.5F);
    const float top    = centerY + (height * 0.5F);

    const float nearPlane = javaMaxFloat(kMinNearPlane, -(lightBoundsMax.z + paddingZ));
    const float farPlane = javaMaxFloat(nearPlane + kMinDepthRange, -(lightBoundsMin.z - paddingZ));

    Matrix4f lightProjection;
    lightProjection.identity().ortho(left, right, bottom, top, nearPlane, farPlane);
    Matrix4f lightSpace;
    lightProjection.mul(lightView, lightSpace);
    return lightSpace;
}

std::uint64_t ShadowPassState::signatureOf(const FramePlan&             plan,
                                           std::span<const SceneObject> objects,
                                           std::size_t                  lightIndex) const
{
    std::uint64_t hash = kHashOffset;
    hash = hashInt(hash, m_quality.has_value() ? static_cast<std::int32_t>(*m_quality) : -1);
    hash = hashInt(hash, m_shadowMapSize);
    hash = hashInt(hash, static_cast<std::int32_t>(lightIndex));
    hash = hashVector(hash, m_activeLightDirection);

    hash = hashInt(hash, static_cast<std::int32_t>(objects.size()));
    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        const SceneObject& object   = objects[index];
        const Material3D&  material = object.getMaterial();
        hash                        = hashUuid(hash, object.getId());
        hash                        = hashBoolean(hash, object.isRenderOnTop());
        hash                        = hashBoolean(hash, material.isUnlit());
        hash                        = hashFloat(hash, material.getOpacity());
        if (!plan.objects()[index].shadowCaster)
        {
            hash = hashBoolean(hash, false);
            continue;
        }
        hash = hashBoolean(hash, true);
        hash = hashLong(hash, std::hash<const Mesh*>{}(object.getMeshKey()));
        hash = hashMatrix(hash, object.getModelMatrix());
    }
    return hash;
}

}  // namespace QtRocket
