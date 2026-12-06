#pragma once

#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"

/// The display-mode rules that decide whether a scene object of the 3D view is transparent
/// (OpenRocket's figure3d/rendering/TransparencyPolicy, line by line). The renderer's pass lists
/// and the material binding must agree on these rules: classifying an object as opaque while the
/// shader emits an alpha below one writes it into the depth buffer and hides the transparency
/// behind it; keeping the effective opacity here keeps the two together.
///
/// - "3D Finished" (FINISHED): the material's opacity, the paint's alpha.
/// - "3D Unfinished" (UNFINISHED): a body tube at kUnfinishedBodyTubeOpacity, everything else at
///   its material's opacity (the finished appearance's, as Java).
/// - "3D Figure" (XRAY): body tubes and transitions, not nose cones, at the x-ray opacity
///   (GraphicsQualitySettings::getXrayOpacity(), 0.1), everything else opaque.
///
/// Java's methods take the object's RocketComponent (null for an object of no component); here they
/// take the object's MaterialSubject (its class captured, MaterialSubject.h).
///
/// OpenRocket bug 116, fixed here: a motor's object belongs to its mount, and Java's rules read the
/// mount (TransparencyPolicy.java:27-29, GeometryPass.java:114-117, DefaultMaterialBinder.java:
/// 104-105), so a motor in a body tube is drawn at 0.2 in "3D Unfinished" and a motor in a body
/// tube or a transition at 0.1 in "3D Figure". Here a motor (MaterialSubject::motor) is never a
/// figure-transparent or a transparent body component and never an unfinished body tube: its
/// effective opacity is its own material's in every mode (a motor's default paint is opaque).
namespace QtRocket::TransparencyPolicy
{

/// UNFINISHED_BODY_TUBE_OPACITY
inline constexpr float kUnfinishedBodyTubeOpacity = 0.2F;

/// isTransparent(): the effective opacity is below 1.
[[nodiscard]] bool isTransparent(const MaterialSubject& subject, const Material3D& material,
                                 const RenderingConfiguration& config);

/// mayProduceOpaqueTextureFragments(): whether a transparent draw may still contain fully opaque
/// texture fragments, which then belong in the depth-writing pass: never for an opaque object or
/// in XRAY; always in UNFINISHED (the binder substitutes a default appearance there and the shader
/// decides); in FINISHED for a TEXTURED material whose opacity does not affect its texture.
[[nodiscard]] bool mayProduceOpaqueTextureFragments(const MaterialSubject&        subject,
                                                    const Material3D&             material,
                                                    const RenderingConfiguration& config);

/// getEffectiveOpacity(): the opacity the object is drawn with in the configuration's mode (the
/// namespace comment).
[[nodiscard]] float getEffectiveOpacity(const MaterialSubject& subject, const Material3D& material,
                                        const RenderingConfiguration& config);

/// isFigureTransparentComponent(): a body tube or a transition that is no nose cone, the
/// components "3D Figure" makes translucent (nose cones stay opaque, as OpenRocket's legacy Figure
/// rendering); never a motor (bug 116) or an object of no component.
[[nodiscard]] bool isFigureTransparentComponent(const MaterialSubject& subject) noexcept;

/// isTransparentBodyComponent(): a body tube, transition or nose cone, the curved shells whose
/// front and back faces both contribute when transparent; never a motor (bug 116) or an object of
/// no component.
[[nodiscard]] bool isTransparentBodyComponent(const MaterialSubject& subject) noexcept;

}  // namespace QtRocket::TransparencyPolicy
