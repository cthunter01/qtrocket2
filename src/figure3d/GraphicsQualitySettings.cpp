#include "QtRocket/figure3d/GraphicsQualitySettings.h"

#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{
namespace
{

/// MathUtil.clamp(float, 0.0f, 1.0f): the double overload gives the same float (the comparisons
/// of a widened float are exact and it returns either a bound or the value), a NaN unchanged.
[[nodiscard]] float clampAmount(float roughnessAmount) noexcept
{
    return static_cast<float>(MathUtil::clamp(static_cast<double>(roughnessAmount), 0.0, 1.0));
}

}  // namespace

int GraphicsQualitySettings::getSceneSampleCount() const
{
    if (!m_enableMsaa)
    {
        return 0;
    }
    switch (m_quality)
    {
        case RenderQuality::LOW:
            return 0;
        case RenderQuality::MEDIUM:
            return 2;
        case RenderQuality::HIGH:
            return 4;
    }
    QTROCKET_UNREACHABLE();
}

float GraphicsQualitySettings::getRoughnessStrength(float roughnessAmount) const
{
    const float amount = clampAmount(roughnessAmount);
    if (m_quality == RenderQuality::HIGH)
    {
        return kMaxRoughnessStrength * amount;
    }
    return static_cast<float>(
        static_cast<double>(kMaxRoughnessStrength) *
        MathUtil::javaPow(static_cast<double>(amount), kSoftRoughnessExponent));
}

float GraphicsQualitySettings::getRoughnessFrequency(float roughnessAmount) const
{
    const float amount = clampAmount(roughnessAmount);
    if (m_quality == RenderQuality::HIGH)
    {
        return kDetailedMaxFrequency * amount;
    }
    return kSoftFineFrequency + ((kSoftCoarseFrequency - kSoftFineFrequency) * amount);
}

bool GraphicsQualitySettings::isRoughnessBumpRendered() const noexcept
{
    return m_enableRoughnessBump && m_quality != RenderQuality::LOW;
}

float GraphicsQualitySettings::getShadowResolutionScale() const
{
    switch (m_quality)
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

int GraphicsQualitySettings::getAmbientOcclusionSampleCount() const
{
    switch (m_quality)
    {
        case RenderQuality::LOW:
            return 12;
        case RenderQuality::MEDIUM:
            return 24;
        case RenderQuality::HIGH:
            return 32;
    }
    QTROCKET_UNREACHABLE();
}

float GraphicsQualitySettings::getAmbientOcclusionRadius() const
{
    switch (m_quality)
    {
        case RenderQuality::LOW:
            return 0.30F;
        case RenderQuality::MEDIUM:
            return 0.40F;
        case RenderQuality::HIGH:
            return 0.50F;
    }
    QTROCKET_UNREACHABLE();
}

float GraphicsQualitySettings::getAmbientOcclusionStrength() const
{
    switch (m_quality)
    {
        case RenderQuality::LOW:
            return 0.70F;
        case RenderQuality::MEDIUM:
            return 0.85F;
        case RenderQuality::HIGH:
            return 1.0F;
    }
    QTROCKET_UNREACHABLE();
}

void GraphicsQualitySettings::resetToDefaults() noexcept
{
    m_quality                        = kDefaultQuality;
    m_xrayOpacity                    = kDefaultXrayOpacity;
    m_useBackfaceCulling             = kDefaultBackfaceCulling;
    m_enableRoughnessBump            = kDefaultRoughnessBump;
    m_enableFxaa                     = kDefaultFxaa;
    m_enableMsaa                     = kDefaultMsaa;
    m_shadowsEnabled                 = kDefaultShadows;
    m_ambientOcclusionEnabled        = kDefaultAmbientOcclusion;
    m_reduceEffectsDuringInteraction = kDefaultReduceEffectsDuringInteraction;
}

}  // namespace QtRocket
