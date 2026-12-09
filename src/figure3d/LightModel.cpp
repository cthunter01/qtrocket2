#include "QtRocket/figure3d/LightModel.h"

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/LightType.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{

namespace
{

/// RenderingConstants.MAX_LIGHTS as a count.
constexpr std::size_t kMaxLightCount = static_cast<std::size_t>(RenderingConstants::kMaxLights);

/// The light drag's axis test: Java compares the float squared length with the double 0.001.
constexpr double kMinimumAxisLengthSquared = 0.001;

}  // namespace

Light LightModel::designViewLight() noexcept
{
    return Light::directional(-0.5F, -1.0F, -0.5F);
}

LightModel::LightModel(const VisualEffectsSettings& effects)
{
    setVisualizersVisible(effects.areLightVisualizersVisible());
    addLight(designViewLight());
}

bool LightModel::addLight(const Light& light, bool addVisualizer)
{
    if (m_lights.size() >= kMaxLightCount)
    {
        return false;
    }
    m_lights.push_back(light);
    m_visualizerSerials.push_back(0);
    if (updateLightVisualizer(m_lights.size() - 1, addVisualizer || m_visualizersVisible) !=
        VisualizerUpdate::NONE)
    {
        m_visualizersChanged.emit();
    }
    return true;
}

bool LightModel::addLight(const Light& light)
{
    return addLight(light, m_visualizersVisible);
}

const Light& LightModel::getLight(std::size_t index) const
{
    QTROCKET_ASSERT(index < m_lights.size());
    return m_lights[index];
}

void LightModel::setLight(const Light& light, std::size_t index)
{
    QTROCKET_ASSERT(index < m_lights.size());
    // The old light's visuals go first.
    const bool hadVisualizer   = m_visualizerSerials[index] != 0;
    m_visualizerSerials[index] = 0;
    m_lights[index]            = light;
    const bool made = updateLightVisualizer(index, m_visualizersVisible) != VisualizerUpdate::NONE;
    if (made || hadVisualizer)
    {
        m_visualizersChanged.emit();
    }
}

bool LightModel::removeLight(std::size_t index)
{
    if (index >= m_lights.size())
    {
        return false;
    }
    const bool hadVisualizer = m_visualizerSerials[index] != 0;
    const auto offset        = static_cast<std::ptrdiff_t>(index);
    m_lights.erase(std::next(m_lights.begin(), offset));
    m_visualizerSerials.erase(std::next(m_visualizerSerials.begin(), offset));
    if (hadVisualizer)
    {
        m_visualizersChanged.emit();
    }
    return true;
}

void LightModel::setVisualizersVisible(bool visible)
{
    if (m_visualizersVisible == visible)
    {
        return;
    }
    m_visualizersVisible                   = visible;
    bool                     madeOrRemoved = false;
    std::vector<std::size_t> moved;
    for (std::size_t i = 0; i < m_lights.size(); ++i)
    {
        switch (updateLightVisualizer(i, visible))
        {
            case VisualizerUpdate::NONE:
                break;
            case VisualizerUpdate::MADE_OR_REMOVED:
                madeOrRemoved = true;
                break;
            case VisualizerUpdate::MOVED:
                moved.push_back(i);
                break;
        }
    }
    if (madeOrRemoved)
    {
        m_visualizersChanged.emit();
    }
    for (const std::size_t index : moved)
    {
        m_visualizerMoved.emit(index);
    }
}

bool LightModel::hasVisualizer(std::size_t index) const noexcept
{
    return visualizerSerial(index) != 0;
}

std::uint64_t LightModel::visualizerSerial(std::size_t index) const noexcept
{
    return index < m_visualizerSerials.size() ? m_visualizerSerials[index] : 0;
}

void LightModel::refreshVisualizer(std::size_t index)
{
    if (!m_visualizersVisible || !hasVisualizer(index))
    {
        return;
    }
    m_visualizerMoved.emit(index);
}

void LightModel::fireLightChanged(std::size_t index) const
{
    m_lightChanged.emit(index);
}

void LightModel::rotateMainLight(float dx, float dy)
{
    QTROCKET_ASSERT(!m_lights.empty());
    Light& mainLight = m_lights.front();
    if (mainLight.getType() != LightType::DIRECTIONAL)
    {
        return;
    }

    // Horizontal movement turns about the world's y axis, vertical movement about the axis
    // perpendicular to the light and the world's y axis.
    const float rotationY = dx * kDragSensitivity;
    const float rotationX = dy * kDragSensitivity;

    Vector3f direction = mainLight.getDirection();
    direction.rotateY(rotationY);

    Vector3f rotationAxis = direction;
    rotationAxis.cross(Vector3f{0.0F, 1.0F, 0.0F}).normalize();
    if (static_cast<double>(rotationAxis.lengthSquared()) > kMinimumAxisLengthSquared)
    {
        direction.rotateAxis(rotationX, rotationAxis.x, rotationAxis.y, rotationAxis.z);
    }

    mainLight.setDirection(direction.x, direction.y, direction.z);
    refreshVisualizer(0);
    fireLightChanged(0);
}

LightModel::VisualizerUpdate LightModel::updateLightVisualizer(std::size_t index, bool shouldShow)
{
    const bool hadVisualizer = m_visualizerSerials[index] != 0;
    // Shown: placed again when it was there, else made (a new serial); hidden: removed when it was
    // there.
    if (shouldShow)
    {
        if (hadVisualizer)
        {
            return VisualizerUpdate::MOVED;
        }
        m_visualizerSerials[index] = m_nextVisualizerSerial++;
        return VisualizerUpdate::MADE_OR_REMOVED;
    }
    m_visualizerSerials[index] = 0;
    return hadVisualizer ? VisualizerUpdate::MADE_OR_REMOVED : VisualizerUpdate::NONE;
}

}  // namespace QtRocket
