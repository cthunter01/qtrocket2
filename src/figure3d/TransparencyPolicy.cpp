#include "QtRocket/figure3d/TransparencyPolicy.h"

#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/rocket/ComponentKind.h"

// Port of OpenRocket's swing/src/main/java/info/openrocket/swing/gui/figure3d/rendering/
// TransparencyPolicy.java (commit 5f164fd0e), with QtRocket's fix of OpenRocket bug 116.

namespace QtRocket::TransparencyPolicy
{
namespace
{

/// The subject's class, read as Java's instanceof tests read the component: a motor (OpenRocket
/// bug 116) and an object of no component have none.
[[nodiscard]] bool isKind(const MaterialSubject& subject, ComponentKind kind) noexcept
{
    return !subject.motor && subject.componentKind == kind;
}

}  // namespace

bool isTransparent(const MaterialSubject& subject, const Material3D& material,
                   const RenderingConfiguration& config)
{
    return getEffectiveOpacity(subject, material, config) < 1.0F;
}

bool mayProduceOpaqueTextureFragments(const MaterialSubject& subject, const Material3D& material,
                                      const RenderingConfiguration& config)
{
    if (getEffectiveOpacity(subject, material, config) >= 1.0F)
    {
        return false;
    }

    const RenderMode mode = config.getDisplay().getMode();
    if (mode == RenderMode::XRAY)
    {
        return false;
    }
    if (mode == RenderMode::UNFINISHED)
    {
        // The material binder substitutes a generated default appearance in this mode. Let the
        // shader decide whether that appearance actually contains opaque texels.
        return true;
    }
    return material.getStyle() == Material3D::RenderStyle::TEXTURED &&
           !material.isOpacityAffectsTexture();
}

float getEffectiveOpacity(const MaterialSubject& subject, const Material3D& material,
                          const RenderingConfiguration& config)
{
    const RenderMode mode = config.getDisplay().getMode();
    if (mode == RenderMode::XRAY)
    {
        return isFigureTransparentComponent(subject) ? config.getQuality().getXrayOpacity() : 1.0F;
    }
    // OpenRocket bug 116: a motor in a body tube is no body tube (isKind()).
    if (mode == RenderMode::UNFINISHED && isKind(subject, ComponentKind::BODY_TUBE))
    {
        return kUnfinishedBodyTubeOpacity;
    }
    return material.getOpacity();
}

bool isFigureTransparentComponent(const MaterialSubject& subject) noexcept
{
    // Java: BodyTube, or a Transition that is no NoseCone (NOSE_CONE is a kind of its own).
    return isKind(subject, ComponentKind::BODY_TUBE) || isKind(subject, ComponentKind::TRANSITION);
}

bool isTransparentBodyComponent(const MaterialSubject& subject) noexcept
{
    // Java: BodyTube or Transition (a NoseCone is a Transition).
    return isKind(subject, ComponentKind::BODY_TUBE) ||
           isKind(subject, ComponentKind::TRANSITION) || isKind(subject, ComponentKind::NOSE_CONE);
}

}  // namespace QtRocket::TransparencyPolicy
