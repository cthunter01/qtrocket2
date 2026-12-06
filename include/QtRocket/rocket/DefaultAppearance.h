#pragma once

#include <optional>
#include <span>
#include <string_view>

#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"

namespace QtRocket
{

class Motor;
class RocketComponent;

/// The appearance OpenRocket gives what has none of its own (OpenRocket's
/// appearance.defaults.DefaultAppearance): a paint, a shine and, for most classes, one of
/// OpenRocket's built-in texture images, per component class and, for a motor, per manufacturer.
/// OpenRocket draws a component without an appearance (RocketComponent::getAppearance() is
/// nullopt; an inside appearance alike) with its default in the 3D view and the OBJ export, its
/// Appearance tab shows the default while "Use default appearance" is ticked (the tab's builder
/// of such a component starts from it, AppearancePanel.java:241-246), and "Components of same
/// color" compares the default's paint for such a component (RocketActions.java:1056-1057).
///
/// The invariant: a built-in texture never reaches a component. Java's default texture is a
/// ResourceDecalImage, an image of the program whose bytes OpenRocket's saver writes into the
/// .ork when a component names it; QtRocket's decal names an image of the document
/// (document/DecalRegistry.h), and its saver refuses a decal whose image the document lacks
/// (GeneralRocketSaver: decalNotFound(), GeneralRocketSaver.cpp:286-292), so a component given
/// Java's default with its texture could no longer be saved. Hence this class makes no Appearance
/// and no Decal that names a built-in texture:
/// - withoutTexture() is the one Appearance a default gives: its paint and shine, no decal. The
///   GUI seeds its builders with it and compares its paint (Milestone 5); it may reach a
///   component.
/// - getTexture() describes the built-in texture (its resource name and its placement) as plain
///   data, not as a Decal, for what draws the default itself: the 3D view and the OBJ export
///   (Milestones 6 and 8), which ship the images' bytes. Never make a component's decal of it.
/// tests/core/file/default_appearance_save_tests.cpp checks the rule against the saver.
///
/// The defaults are shared constants (Java's static fields): of() gives the same object for the
/// classes that share one of Java's constants, and the objects live as long as the program.
/// Whether a component uses its default is whether it has no appearance (has_value()), never a
/// comparison with withoutTexture(): Java's AppearancePanel compares with its default by
/// identity, and an explicit appearance equal to the default (the examples hold such) is the
/// component's own.
///
/// Deviations from OpenRocket:
/// - Java's getDefaultAppearance() returns an Appearance with the texture's Decal; here the
///   texture is apart (above). Without its texture the default equals Java's in paint, shine and
///   opacityAffectsTexture (false).
/// - Java caches its plastic appearances by colour in a HashMap (getPlastic()); the two colours
///   it asks for are two constants here. Java's unused constant CARDBOARD
///   ("/datafiles/textures/cardboard.jpg") is not ported.
class DefaultAppearance
{
public:
    /// A built-in texture as Java's Decal of a default holds it: the image and where it sits in
    /// the component's (u, v) texture space. Java's simple() and simpleAlpha() place every one
    /// alike: offset (0, 0), center (0, 0), scale (1, 1), rotation 0, edges REPEAT, which are
    /// also the members' defaults.
    struct Texture
    {
        /// The image, a resource of the program (Java: ResourceDecalImage, whose name is the
        /// resource's path), e.g. "/datafiles/textures/balsa.jpg". No document holds an image of
        /// this name unless a loaded archive brought one (see the class comment).
        std::string_view resourceName;
        /// The image offset (x = u, y = v).
        Coordinate offset{0.0, 0.0};
        /// The image center (x = u, y = v).
        Coordinate center{0.0, 0.0};
        /// The image scale (x = u, y = v).
        Coordinate scale{1.0, 1.0};
        /// The rotation, in radians.
        double rotation{0.0};
        /// What happens at the edge of the image.
        Decal::EdgeMode edgeMode{Decal::EdgeMode::REPEAT};
    };

    /// The default of @p component's class (Java: getDefaultAppearance(RocketComponent)), by
    /// Java's instanceof tests in Java's order:
    /// - BodyTube: paint (212, 185, 145), shine 0.3f (0.30000001192092896),
    ///   "/datafiles/textures/spiral-wound-alpha.png" (Java's ESTES_BT);
    /// - InnerTube, TubeCoupler or TubeFinSet: (168, 146, 116), 0.1f (0.10000000149011612), the
    ///   same image (ESTES_IT);
    /// - a FinSet (trapezoidal, elliptical, freeform): (1, 1, 1), shine 0,
    ///   "/datafiles/textures/balsa.jpg" (BALSA);
    /// - LaunchLug: (240, 240, 240), 0.3f, the spiral-wound image (WHITE_BT);
    /// - a Transition (a NoseCone too): plastic (255, 255, 255), shine 0.3, no texture;
    /// - a RadiusRingComponent (CenteringRing, Bulkhead): (1, 1, 1), 0,
    ///   "/datafiles/textures/wood.jpg" (WOOD);
    /// - Parachute: (1, 1, 1), 0, "/datafiles/textures/chute.jpg" (CHUTE);
    /// - EngineBlock: (1, 1, 1), 0, "/datafiles/textures/hardboard.jpg" (HARDBOARD);
    /// - another MassObject (Streamer, ShockCord, MassComponent): (1, 1, 1), 0,
    ///   "/datafiles/textures/wadding.png" (WADDING);
    /// - RailButton: plastic (255, 255, 220), shine 0.3, no texture;
    /// - anything else (the Rocket, the stages, the booster and pod sets): Appearance::missing()
    ///   (black, shine 1, no texture).
    /// Every paint is opaque. Java's float shines are widened to double as Java widens them.
    [[nodiscard]] static const DefaultAppearance& of(const RocketComponent& component);

    /// The default of the class @p kind, the same object of() gives a component of that kind:
    /// Java's instanceof tests over QtRocket's concrete classes (BODY_TUBE the body tube's;
    /// INNER_TUBE, TUBE_COUPLER and TUBE_FIN_SET the inner tube's; the three fin sets balsa;
    /// LAUNCH_LUG its own; TRANSITION and NOSE_CONE white plastic; CENTERING_RING and BULKHEAD
    /// wood; PARACHUTE the chute; ENGINE_BLOCK hardboard; MASS_COMPONENT, SHOCK_CORD and STREAMER
    /// wadding; RAIL_BUTTON its plastic; the assemblies Appearance::missing()). For what holds a
    /// component's kind and no longer the component: the 3D view's scene draws "3D Unfinished"
    /// from it (Milestone 6).
    [[nodiscard]] static const DefaultAppearance& of(ComponentKind kind);

    /// The default of @p motor (Java: getDefaultAppearance(Motor)): for a ThrustCurveMotor whose
    /// manufacturer's simple name (Manufacturer::getSimpleName(), compared exactly) is "Estes",
    /// "AeroTech" or "Klima", paint (1, 1, 1), shine 0 and "/datafiles/textures/motors/estes.jpg",
    /// "aerotech.png" or "klima.jpg"; for any other motor (195, 60, 50), shine 0.6f
    /// (0.6000000238418579) and "/datafiles/textures/motors/reusable.png".
    [[nodiscard]] static const DefaultAppearance& of(const Motor& motor);

    /// Every built-in texture image the defaults use, each once, in the order of Java's constants
    /// (BALSA, WOOD, HARDBOARD, WADDING, CHUTE, ESTES_BT's spiral-wound tube, which ESTES_IT and
    /// WHITE_BT share, then the motors' ESTES_MOTOR, AEROTECH_MOTOR, KLIMA_MOTOR and
    /// REUSABLE_MOTOR): "/datafiles/textures/balsa.jpg", "wood.jpg", "hardboard.jpg",
    /// "wadding.png", "chute.jpg", "spiral-wound-alpha.png", "motors/estes.jpg",
    /// "motors/aerotech.png", "motors/klima.jpg" and "motors/reusable.png" (Java's unused
    /// CARDBOARD is not among them). The GUI ships these images' bytes as resources (Milestone 6)
    /// and checks that each one decodes.
    [[nodiscard]] static std::span<const std::string_view> builtInTextureNames() noexcept;

    /// The paint, opaque.
    [[nodiscard]] const Color& getPaint() const noexcept { return m_withoutTexture.getPaint(); }

    /// The shine, 0 to 1.
    [[nodiscard]] double getShine() const noexcept { return m_withoutTexture.getShine(); }

    /// The built-in texture, or nullopt for a default without one (the plastics and the missing
    /// appearance). Data for what draws the default itself, never for a component's decal (the
    /// class comment).
    [[nodiscard]] const std::optional<Texture>& getTexture() const noexcept { return m_texture; }

    /// The paint and the shine as an Appearance without a decal, opacityAffectsTexture false:
    /// the one Appearance of a default that may reach a component (the class comment). The
    /// Appearance tab's builders start from it, and "Components of same color" compares its
    /// paint.
    [[nodiscard]] const Appearance& withoutTexture() const noexcept { return m_withoutTexture; }

private:
    /// Java's static constants of the component classes (BALSA, ..., getPlastic()'s two colours,
    /// Appearance.MISSING), made once.
    struct ComponentDefaults;

    DefaultAppearance(const Color& paint, double shine, std::optional<Texture> texture);

    /// The component classes' constants.
    [[nodiscard]] static const ComponentDefaults& componentDefaults();

    /// Java's simple(resource): paint (1, 1, 1), shine 0 and the texture @p resource.
    [[nodiscard]] static DefaultAppearance simple(std::string_view resource);

    /// Java's simpleAlpha(base, shine, resource): paint @p base, the float @p shine widened to
    /// double, and the texture @p resource.
    [[nodiscard]] static DefaultAppearance simpleAlpha(const Color& base, float shine,
                                                       std::string_view resource);

    /// Java's getPlastic(colour): paint @p paint, shine 0.3, no texture.
    [[nodiscard]] static DefaultAppearance plastic(const Color& paint);

    Appearance             m_withoutTexture;
    std::optional<Texture> m_texture;
};

}  // namespace QtRocket
