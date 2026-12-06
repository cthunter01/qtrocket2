#include "QtRocket/figure3d/VisualEffectsSettings.h"

#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

// Java's Math.max(float, float) through the double one: a float widens exactly, the result is one
// of the two widened values (or NaN), and narrowing it back gives that float again.

void VisualEffectsSettings::setDragRotationSensitivity(float sensitivity) noexcept
{
    m_dragRotationSensitivity = static_cast<float>(MathUtil::javaMax(
        static_cast<double>(kMinDragRotationSensitivity), static_cast<double>(sensitivity)));
}

void VisualEffectsSettings::setAmbientLightFactor(float factor) noexcept
{
    m_ambientLightFactor = static_cast<float>(MathUtil::javaMax(0.0, static_cast<double>(factor)));
}

void VisualEffectsSettings::resetToDefaults() noexcept
{
    m_originAxesVisible            = kDefaultOriginAxesVisible;
    m_lightVisualizersVisible      = kDefaultLightVisualizersVisible;
    m_cameraPointOfInterestVisible = kDefaultCameraPointOfInterestVisible;
    m_caretsVisible                = kDefaultCaretsVisible;
    m_rotateRocketOnDrag           = kDefaultRotateRocketOnDrag;
    m_dragRotationSensitivity      = kDefaultDragRotationSensitivity;
    m_caretScaleWithView           = kDefaultCaretScaleWithView;
    m_ambientLightFactor           = kDefaultAmbientLightFactor;
}

}  // namespace QtRocket
