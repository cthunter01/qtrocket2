#pragma once

#include <optional>

#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/Color.h"

namespace QtRocket
{

class RocketComponent;

/// What the 3D view's mode rules (TransparencyPolicy, MaterialBinding) know of the component a
/// scene object belongs to, captured when the scene is built: its class, its own figure colour
/// and whether the object is a motor grouped with it.
///
/// Java reads these from the live component at draw time (SceneObject.getRocketComponent(): the
/// class by instanceof, getColor()); QtRocket's scene holds values and Uuids, never a
/// RocketComponent pointer, which a TREE or UNDO event may free before the next paint (O-M6-7).
/// So a change of the component's figure colour (RocketComponent::setColor(), a NONFUNCTIONAL
/// change) needs the scene objects' subjects captured again, which OpenRocket's appearance update
/// (RocketSceneSynchronizer.java:100-128, 300-330) does not do for the colour, as it reads it live:
/// SceneAppearanceUpdate captures it again for every object of the component, ofComponent() for
/// its own objects and ofMotor() for the motors grouped with it (Java's appearance update matches
/// only the objects whose appearance source the component is, which a motor's never is; a motor
/// still follows its mount's colour in "3D Figure" there, as it reads the mount's colour at every
/// bind).
///
/// A motor's object belongs to its mount (Java: SceneObject.withIndependentAppearance(mount, ...),
/// for selection) but draws its own appearance: its subject has the mount's class and colour and
/// motor true. OpenRocket bug 116, fixed through this flag: Java's rules read the mount, so a motor
/// takes the mount's class default in "3D Unfinished" and the body tube's 0.2 opacity there, and a
/// body tube's or transition's x-ray opacity 0.1 in "3D Figure"; QtRocket's rules never apply a
/// class rule to a motor (TransparencyPolicy.h, MaterialBinding.h).
struct MaterialSubject
{
    /// The class of the component (Java: getRocketComponent().getClass()), or nullopt for an object
    /// of no component (the origin axes, the light visualizers: Java's null component).
    std::optional<ComponentKind> componentKind;
    /// The component's own figure colour (RocketComponent::getColor()), or nullopt when it uses its
    /// class's default colour, which MaterialBinding reads from the preferences when it binds
    /// (OpenRocket bug 117).
    std::optional<Color> figureColor;
    /// Whether the object is a motor grouped with the component (its mount; OpenRocket bug 116).
    bool motor{false};

    /// The subject of an object that draws @p component (one of its material roles): its kind()
    /// and getColor().
    [[nodiscard]] static MaterialSubject ofComponent(const RocketComponent& component);

    /// The subject of a motor's object grouped with @p mount: the mount's kind() and getColor(),
    /// motor true.
    [[nodiscard]] static MaterialSubject ofMotor(const RocketComponent& mount);

    [[nodiscard]] friend bool operator==(const MaterialSubject& a,
                                         const MaterialSubject& b) = default;
};

}  // namespace QtRocket
