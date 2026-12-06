#pragma once

#include <cstdint>

namespace QtRocket
{

/// What a scene object of the 3D view draws (SceneObject): OpenRocket's SceneObject tells these
/// apart by its component (null or not), its appearance source (null for a motor) and its
/// origin-axis flag; QtRocket names them.
enum class SceneObjectKind : std::uint8_t
{
    /// One material role of one instance of a component (RocketMeshBuilder's component instances:
    /// SceneObject.withRenderable(component, ..., role)); its appearance follows the component.
    COMPONENT = 0,
    /// One instance of the motor of a motor mount (SceneObject.withIndependentAppearance(mount,
    /// ...)): grouped with its mount for selection and the rocket's rotation, drawn with the
    /// motor's own appearance.
    MOTOR = 1,
    /// One arrow of the origin axes (RocketMeshBuilder.createOriginAxes(): no component, the
    /// origin-axis flag), not selectable.
    ORIGIN_AXIS = 2,
    /// One part of a light's visualizer (LightVisualizer: no component), drawn on top.
    LIGHT_VISUALIZER = 3,
};

}  // namespace QtRocket
