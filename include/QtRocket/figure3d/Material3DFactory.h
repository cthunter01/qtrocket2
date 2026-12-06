#pragma once

#include <functional>

#include "QtRocket/figure3d/ComponentAppearanceSnapshot.h"
#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Finish.h"

namespace QtRocket
{

class Motor;
class RocketComponent;

/// Makes the 3D view's materials from OpenRocket's data model (OpenRocket's
/// figure3d/materials/AppearanceFactory without its GL decal texture cache, which is the GUI's,
/// Milestone 6 run 3): a component's appearance (its own, else its class's default,
/// rocket/DefaultAppearance) for each material role, captured first as a snapshot of values, the
/// class defaults "3D Unfinished" draws, and a motor's default.
///
/// From an appearance (applyOrAppearanceToAppearance3D(), AppearanceFactory.java:186-217): the
/// style SOLID; the paint's red, green and blue / 255.0f converted to linear and its alpha / 255.0f
/// as the opacity; opacityAffectsTexture; the shine as (float), clamped; with a decal, the texture
/// (below), else none; the roughness amount (float) clamp((roughness size - kRoughnessSizeMin) /
/// (kRoughnessSizeMax - kRoughnessSizeMin), 0, 1) in double of an external component's finish, else
/// 0 (internal components and motors render smooth). With a decal (updateTexture(), :219-245): the
/// texture's image is kept whether or not it loads; when it loads, the edge mode (OpenRocket bug
/// 115: the decal's own, where Java keeps REPEAT or STRETCH; TextureWrap.h), the style TEXTURED and
/// the transform's scale, offset, centre and rotation, each a (float) of the decal's double; when
/// it does not, the style stays SOLID and the edge mode and transform as they were.
///
/// Whether a texture loads is the TextureLoadCheck's answer, which the GUI gives (its texture cache
/// decodes the image: a design's from the document, a built-in one from the resources); without
/// one, every texture loads (as OpenRocket's own tests and probes stub it). Java loads the GL
/// texture here, on its GL thread; QtRocket's GL upload is the renderer's, later.
///
/// The check is asked once for every texture of every material made or updated here: for each
/// component role when the scene is built, for each role on every appearance-only change (each
/// tick of an appearance slider: SceneAppearanceUpdate) and, through UnfinishedMaterialCache, once
/// per class default of "3D Unfinished". So it must be a lookup in the GUI's texture cache, which
/// decodes each image once per source and image version (Java's DecalTextureCache,
/// AppearanceFactory.java:247-300), never a decode of its own on each call.
///
/// Java's ComponentAppearanceSnapshot, ComponentAppearancesSnapshot and ComponentAppearanceRole are
/// the standalone figure3d types of the same names; the snapshot holds a CapturedAppearance.
namespace Material3DFactory
{

/// Whether the image of @p source can be drawn (Java: the TextureLoader gave a texture). Empty:
/// every image can.
using TextureLoadCheck = std::function<bool(const TextureSource& source)>;

/// ROUGHNESS_SIZE_MIN: the smoothest finish's roughness, in metres (drawn without roughness).
inline constexpr double kRoughnessSizeMin = 0.5e-6;
/// ROUGHNESS_SIZE_MAX: the roughest finish's roughness, in metres (drawn at full roughness).
inline constexpr double kRoughnessSizeMax = 500e-6;

/// createFrom(RocketComponent): the material of @p component's appearance
/// (createFrom(captureComponentAppearance(component))).
[[nodiscard]] Material3D createFrom(const RocketComponent&  component,
                                    const TextureLoadCheck& loads = {});

/// createFrom(ComponentAppearanceSnapshot): a new material updated from @p snapshot (updateFrom()).
[[nodiscard]] Material3D createFrom(const ComponentAppearanceSnapshot& snapshot,
                                    const TextureLoadCheck&            loads = {});

/// updateFrom(Appearance3D, RocketComponent): updateFrom(material,
/// captureComponentAppearance(component)).
void updateFrom(Material3D& material, const RocketComponent& component,
                const TextureLoadCheck& loads = {});

/// updateFrom(Appearance3D, ComponentAppearanceSnapshot): @p material from the snapshot's
/// appearance and finish (the class comment), its texture scaled from the top as the snapshot
/// says. What the appearance does not set stays (unlit; the edge mode and transform when there is
/// no texture), as Java's update of an existing Appearance3D keeps them.
void updateFrom(Material3D& material, const ComponentAppearanceSnapshot& snapshot,
                const TextureLoadCheck& loads = {});

/// captureComponentAppearance(RocketComponent): @p component's own appearance, else its class's
/// default (DefaultAppearance::of()), with its finish when it is an ExternalComponent and the scale
/// from the top unless it is a FinSet.
[[nodiscard]] ComponentAppearanceSnapshot captureComponentAppearance(
    const RocketComponent& component);

/// captureComponentAppearances(RocketComponent): both roles of @p component. The primary is
/// captureComponentAppearance(); for an InsideColorComponent the secondary is its inside
/// appearance, else its class's default (the inside of a component whose inside has no appearance
/// of its own is drawn with the default), with the same finish and scale, and the handler's two
/// flags; for any other component the primary twice and neither flag.
[[nodiscard]] ComponentAppearancesSnapshot captureComponentAppearances(
    const RocketComponent& component);

/// createDefaultFrom(RocketComponent): the material of @p component's class default, as "3D
/// Unfinished" draws every component: no finish (roughness 0), scaled from the top unless it is a
/// FinSet.
[[nodiscard]] Material3D createDefaultFrom(const RocketComponent&  component,
                                           const TextureLoadCheck& loads = {});

/// createDefaultFrom() of the class @p kind (DefaultAppearance::of(ComponentKind)), for what holds
/// a component's kind and no longer the component (MaterialBinding).
[[nodiscard]] Material3D createDefaultFrom(ComponentKind kind, const TextureLoadCheck& loads = {});

/// createFrom(Motor): the material of @p motor's default (DefaultAppearance::of(Motor)), no finish,
/// scaled from the top, shine 0.
[[nodiscard]] Material3D createFrom(const Motor& motor, const TextureLoadCheck& loads = {});

/// applyFinishRoughness()'s amount for @p finish: (float) MathUtil.clamp((roughnessSize(finish) -
/// kRoughnessSizeMin) / (kRoughnessSizeMax - kRoughnessSizeMin), 0.0, 1.0), the division in
/// double: ROUGH 1, NORMAL 0.11911912, FINISHPOLISHED and MIRROR 0.
[[nodiscard]] float roughnessAmountOf(Finish finish) noexcept;

}  // namespace Material3DFactory

}  // namespace QtRocket
