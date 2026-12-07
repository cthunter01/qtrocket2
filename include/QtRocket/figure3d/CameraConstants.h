#pragma once

#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/util/MathUtil.h"

/// The camera's movement, limits and projection constants (OpenRocket's
/// figure3d/constants/CameraConstants), every value Java's float.
///
/// These are a new Camera's defaults (Camera::Builder's: the field of view of 45 degrees, the
/// clipping planes 0.1 and 100, the distance 8, the yaw of 25 and the pitch of 30 degrees), which
/// OpenRocket's CameraTest, CameraControllerTest and CameraPointOfInterestPassTest use. The design
/// view makes its camera otherwise (Scene3DOrchestrator.create(): a field of view of 10 degrees, a
/// free centre of interest) and the camera controller turns it to the side view before anything is
/// shown.
namespace QtRocket::CameraConstants
{

// --- Camera movement

/// BASE_ROCKET_ROTATION_SENSITIVITY: radians per pixel of a drag that turns the rocket.
inline constexpr float kBaseRocketRotationSensitivity = 0.01F;
/// BASE_VIEW_ROTATION_SENSITIVITY: radians per pixel of a drag that orbits the camera.
inline constexpr float kBaseViewRotationSensitivity = kBaseRocketRotationSensitivity;
/// DEFAULT_ROTATION_SENSITIVITY_FACTOR: the Graphics page's default "3D drag sensitivity", which
/// VisualEffectsSettings defines (Java's DEFAULT_DRAG_ROTATION_SENSITIVITY is this constant).
inline constexpr float kDefaultRotationSensitivityFactor =
    VisualEffectsSettings::kDefaultDragRotationSensitivity;
/// ZOOM_PADDING_FACTOR: a fitted distance's margin (Camera::fitBounds()).
inline constexpr float kZoomPaddingFactor = 1.2F;

// --- Camera limits

/// DEFAULT_MIN_ZOOM and DEFAULT_MAX_ZOOM: a new camera's zoom limits (distances), until the first
/// fit replaces them.
inline constexpr float kDefaultMinZoom = 0.5F;
inline constexpr float kDefaultMaxZoom = 30.0F;
/// DEFAULT_DISTANCE: a new camera's distance from its centre of interest, also the distance the
/// clipping planes and the pan assume while the distance is not positive.
inline constexpr float kDefaultDistance = 8.0F;
/// MIN_DISTANCE: the smallest fitted distance and the smallest lower zoom limit.
inline constexpr float kMinDistance = 0.1F;

// --- Default camera angles (Java's (float) Math.toRadians(...))

/// DEFAULT_ANGLE_X: a new camera's yaw, 25 degrees.
inline constexpr float kDefaultAngleX = static_cast<float>(MathUtil::javaToRadians(25.0));
/// DEFAULT_ANGLE_Y: a new camera's pitch, 30 degrees.
inline constexpr float kDefaultAngleY = static_cast<float>(MathUtil::javaToRadians(30.0));
/// MIN_PITCH_ANGLE and MAX_PITCH_ANGLE: the pitch's limits while the camera clamps it
/// (Camera::setPitchClampingEnabled(); the design view never does).
inline constexpr float kMinPitchAngle = static_cast<float>(MathUtil::javaToRadians(-89.0));
inline constexpr float kMaxPitchAngle = static_cast<float>(MathUtil::javaToRadians(89.0));

// --- Projection settings

/// DEFAULT_FIELD_OF_VIEW: a new camera's vertical field of view, 45 degrees (radians).
inline constexpr float kDefaultFieldOfView = static_cast<float>(MathUtil::javaToRadians(45.0));
/// DEFAULT_Z_NEAR and DEFAULT_Z_FAR: a new camera's clipping planes, the bounds of the effective
/// ones (Camera::getEffectiveNearPlane(), getEffectiveFarPlane()).
inline constexpr float kDefaultZNear = 0.1F;
inline constexpr float kDefaultZFar  = 100.0F;
/// MIN_DYNAMIC_Z_NEAR: the effective near plane's lower bound.
inline constexpr float kMinDynamicZNear = 0.002F;
/// DYNAMIC_Z_NEAR_DISTANCE_FACTOR: the effective near plane as a fraction of the distance.
inline constexpr float kDynamicZNearDistanceFactor = 0.02F;
/// DYNAMIC_Z_FAR_DISTANCE_FACTOR: the effective far plane as a multiple of the distance.
inline constexpr float kDynamicZFarDistanceFactor = 25.0F;

}  // namespace QtRocket::CameraConstants
