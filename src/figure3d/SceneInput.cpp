#include "QtRocket/figure3d/SceneInput.h"

#include <span>
#include <utility>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraConstants.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/ViewportDimensions.h"

namespace QtRocket
{

SceneInput::SceneInput(CameraController& controller, RocketRotation& rotation, LightModel& lights,
                       const RenderingConfiguration& configuration,
                       const ViewportDimensions& viewport, RocketObjects objects)
  : m_controller{controller},
    m_rotation{rotation},
    m_lights{lights},
    m_configuration{configuration},
    m_viewport{viewport},
    m_objects{std::move(objects)}
{
}

SceneInput::DragMode SceneInput::dragModeOf(Button button, bool altDown, bool ctrlDown,
                                            bool panMode) noexcept
{
    // The light wins over the pan: isPanning = !isLightDragging && (...).
    if (button == Button::RIGHT || altDown)
    {
        return DragMode::LIGHT;
    }
    if (panMode || ctrlDown || button == Button::MIDDLE)
    {
        return DragMode::PAN;
    }
    return DragMode::ROTATE;
}

void SceneInput::drag(float dx, float dy, DragMode mode, bool newDrag)
{
    if (dx != 0.0F || dy != 0.0F)
    {
        if (mode == DragMode::LIGHT)
        {
            // DefaultSceneInputProcessor.updateMainLightRadialAngle(): a fixed 0.01 radian per
            // pixel; neither the drag sensitivity nor the zoom applies.
            m_lights.rotateMainLight(dx, dy);
        }
        else if (mode == DragMode::PAN)
        {
            m_controller.handlePan(dx, dy, m_viewport.getWindowWidth(),
                                   m_viewport.getWindowHeight());
        }
        else if (m_configuration.getVisualEffects().isRotateRocketOnDrag())
        {
            if (newDrag)
            {
                // The pivot of the whole gesture, so that the model matrices and the carets stay
                // consistent while it lasts.
                m_rotation.updateRocketPivotFromCamera(m_controller.getCamera());
            }
            if (m_rotation.orbitRocket(dx, dy, rocketDragSensitivity()))
            {
                m_rotation.applyIncrementToRocketObjects(rocketObjects());
            }
        }
        else
        {
            m_controller.handleOrbit(dx, dy);
        }
    }
    m_controller.update();
}

void SceneInput::scroll(float notches, int windowX, int windowY)
{
    if (notches != 0.0F)
    {
        m_controller.handleScroll(notches, windowX, windowY, m_viewport.getWindowWidth(),
                                  m_viewport.getWindowHeight());
    }
    m_controller.update();
}

void SceneInput::focusOnRocket()
{
    m_controller.focusOnRocket();
    m_controller.update();
}

void SceneInput::resetViewAndFocusOnRocket()
{
    // Scene.resetRocketRotation() turns the rocket objects back at once (applyRocketRotation()).
    m_rotation.resetRocketRotation();
    m_rotation.applyIncrementToRocketObjects(rocketObjects());
    m_controller.resetView();
    m_controller.focusOnRocket();
    m_controller.update();
}

float SceneInput::rocketDragSensitivity() const noexcept
{
    return CameraConstants::kBaseRocketRotationSensitivity *
           m_configuration.getVisualEffects().getDragRotationSensitivity() *
           m_controller.computeZoomSensitivityFactor();
}

Vector3f SceneInput::getMarkerPosition() const noexcept
{
    return markerPosition(m_rotation, m_controller.getCamera(),
                          m_configuration.getVisualEffects().isRotateRocketOnDrag());
}

Vector3f SceneInput::markerPosition(const RocketRotation& rotation, const Camera& camera,
                                    bool rotateRocketOnDrag) noexcept
{
    if (rotateRocketOnDrag)
    {
        return rotation.getRocketRotationPivot();
    }
    return camera.getEffectiveLookAt();
}

std::span<SceneObject> SceneInput::rocketObjects() const
{
    if (!m_objects)
    {
        return {};
    }
    return m_objects();
}

}  // namespace QtRocket
