#include "QtRocket/rocket/DefaultAppearance.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RadiusRingComponent.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"

// Port of OpenRocket's core/src/main/java/info/openrocket/core/appearance/defaults/
// DefaultAppearance.java (commit 5f164fd0e).

namespace QtRocket
{

namespace
{

// The built-in images, in the order of Java's constants (builtInTextureNames()).
constexpr std::string_view kBalsa     = "/datafiles/textures/balsa.jpg";
constexpr std::string_view kWood      = "/datafiles/textures/wood.jpg";
constexpr std::string_view kHardboard = "/datafiles/textures/hardboard.jpg";
constexpr std::string_view kWadding   = "/datafiles/textures/wadding.png";
constexpr std::string_view kChute     = "/datafiles/textures/chute.jpg";
/// The image of Java's ESTES_BT, ESTES_IT and WHITE_BT.
constexpr std::string_view kSpiralWound   = "/datafiles/textures/spiral-wound-alpha.png";
constexpr std::string_view kEstesMotor    = "/datafiles/textures/motors/estes.jpg";
constexpr std::string_view kAerotechMotor = "/datafiles/textures/motors/aerotech.png";
constexpr std::string_view kKlimaMotor    = "/datafiles/textures/motors/klima.jpg";
constexpr std::string_view kReusableMotor = "/datafiles/textures/motors/reusable.png";
constexpr std::array<std::string_view, 10> kBuiltInTextureNames{
    kBalsa,       kWood,       kHardboard,     kWadding,    kChute,
    kSpiralWound, kEstesMotor, kAerotechMotor, kKlimaMotor, kReusableMotor};

/// Java's `c instanceof T`.
template <typename T>
[[nodiscard]] bool isA(const RocketComponent& component) noexcept
{
    return dynamic_cast<const T*>(&component) != nullptr;
}

/// The decal of Java's simple() and simpleAlpha(): new Decal(new Coordinate(0, 0),
/// new Coordinate(0, 0), new Coordinate(1, 1), 0, new ResourceDecalImage(resource),
/// EdgeMode.REPEAT), its offset, center, scale, rotation, image and edge mode.
[[nodiscard]] DefaultAppearance::Texture builtInTexture(std::string_view resource) noexcept
{
    return {.resourceName = resource,
            .offset       = Coordinate{0.0, 0.0},
            .center       = Coordinate{0.0, 0.0},
            .scale        = Coordinate{1.0, 1.0},
            .rotation     = 0.0,
            .edgeMode     = Decal::EdgeMode::REPEAT};
}

}  // namespace

DefaultAppearance::DefaultAppearance(const Color& paint, double shine,
                                     std::optional<Texture> texture)
  : m_withoutTexture(paint, shine), m_texture(texture)
{
}

DefaultAppearance DefaultAppearance::simple(std::string_view resource)
{
    // Java: new Appearance(new ORColor(1, 1, 1), 0, decal), an int shine.
    return {Color{1, 1, 1}, 0.0, builtInTexture(resource)};
}

DefaultAppearance DefaultAppearance::simpleAlpha(const Color& base, float shine,
                                                 std::string_view resource)
{
    // Java: new Appearance(base, shine, decal), the float shine widened to double.
    return {base, static_cast<double>(shine), builtInTexture(resource)};
}

DefaultAppearance DefaultAppearance::plastic(const Color& paint)
{
    // Java: new Appearance(c, 0.3), a double shine.
    constexpr double kPlasticShine = 0.3;
    return {paint, kPlasticShine, std::nullopt};
}

/// Java's static constants of the component classes.
struct DefaultAppearance::ComponentDefaults
{
    DefaultAppearance balsa{simple(kBalsa)};
    DefaultAppearance wood{simple(kWood)};
    DefaultAppearance hardboard{simple(kHardboard)};
    DefaultAppearance wadding{simple(kWadding)};
    DefaultAppearance chute{simple(kChute)};
    DefaultAppearance estesBt{simpleAlpha(Color{212, 185, 145}, 0.3F, kSpiralWound)};
    DefaultAppearance estesIt{simpleAlpha(Color{168, 146, 116}, 0.1F, kSpiralWound)};
    DefaultAppearance whiteBt{simpleAlpha(Color{240, 240, 240}, 0.3F, kSpiralWound)};
    DefaultAppearance whitePlastic{plastic(Color{255, 255, 255})};
    DefaultAppearance buttonPlastic{plastic(Color{255, 255, 220})};
    // Java returns Appearance.MISSING.
    DefaultAppearance missing{Appearance::missing().getPaint(), Appearance::missing().getShine(),
                              std::nullopt};
};

const DefaultAppearance::ComponentDefaults& DefaultAppearance::componentDefaults()
{
    static const ComponentDefaults kDefaults;
    return kDefaults;
}

const DefaultAppearance& DefaultAppearance::of(const RocketComponent& component)
{
    const ComponentDefaults& defaults = componentDefaults();
    if (isA<BodyTube>(component))
    {
        return defaults.estesBt;
    }
    if (isA<InnerTube>(component) || isA<TubeCoupler>(component) || isA<TubeFinSet>(component))
    {
        return defaults.estesIt;
    }
    if (isA<FinSet>(component))
    {
        return defaults.balsa;
    }
    if (isA<LaunchLug>(component))
    {
        return defaults.whiteBt;
    }
    if (isA<Transition>(component))
    {
        return defaults.whitePlastic;
    }
    if (isA<RadiusRingComponent>(component))
    {
        return defaults.wood;
    }
    if (isA<Parachute>(component))
    {
        return defaults.chute;
    }
    if (isA<EngineBlock>(component))
    {
        return defaults.hardboard;
    }
    if (isA<MassObject>(component))
    {
        return defaults.wadding;
    }
    if (isA<RailButton>(component))
    {
        return defaults.buttonPlastic;
    }
    return defaults.missing;
}

const DefaultAppearance& DefaultAppearance::of(ComponentKind kind)
{
    // Java's instanceof chain of of(component) over the class of each kind.
    const ComponentDefaults& defaults = componentDefaults();
    switch (kind)
    {
        case ComponentKind::BODY_TUBE:
            return defaults.estesBt;
        case ComponentKind::INNER_TUBE:
        case ComponentKind::TUBE_COUPLER:
        case ComponentKind::TUBE_FIN_SET:
            return defaults.estesIt;
        case ComponentKind::TRAPEZOID_FIN_SET:
        case ComponentKind::ELLIPTICAL_FIN_SET:
        case ComponentKind::FREEFORM_FIN_SET:
            return defaults.balsa;
        case ComponentKind::LAUNCH_LUG:
            return defaults.whiteBt;
        case ComponentKind::TRANSITION:
        case ComponentKind::NOSE_CONE:
            return defaults.whitePlastic;
        case ComponentKind::CENTERING_RING:
        case ComponentKind::BULKHEAD:
            return defaults.wood;
        case ComponentKind::PARACHUTE:
            return defaults.chute;
        case ComponentKind::ENGINE_BLOCK:
            return defaults.hardboard;
        case ComponentKind::MASS_COMPONENT:
        case ComponentKind::SHOCK_CORD:
        case ComponentKind::STREAMER:
            return defaults.wadding;
        case ComponentKind::RAIL_BUTTON:
            return defaults.buttonPlastic;
        case ComponentKind::ROCKET:
        case ComponentKind::AXIAL_STAGE:
        case ComponentKind::PARALLEL_STAGE:
        case ComponentKind::POD_SET:
            return defaults.missing;
    }
    return defaults.missing;
}

const DefaultAppearance& DefaultAppearance::of(const Motor& motor)
{
    static const DefaultAppearance kEstes    = simple(kEstesMotor);
    static const DefaultAppearance kAerotech = simple(kAerotechMotor);
    static const DefaultAppearance kKlima    = simple(kKlimaMotor);
    static const DefaultAppearance kReusable =
        simpleAlpha(Color{195, 60, 50}, 0.6F, kReusableMotor);

    if (const auto* thrustCurveMotor = dynamic_cast<const ThrustCurveMotor*>(&motor))
    {
        const std::string& manufacturer = thrustCurveMotor->getManufacturer().getSimpleName();
        if (manufacturer == "Estes")
        {
            return kEstes;
        }
        if (manufacturer == "AeroTech")
        {
            return kAerotech;
        }
        if (manufacturer == "Klima")
        {
            return kKlima;
        }
    }
    return kReusable;
}

std::span<const std::string_view> DefaultAppearance::builtInTextureNames() noexcept
{
    return kBuiltInTextureNames;
}

}  // namespace QtRocket
