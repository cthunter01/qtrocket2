#include "QtRocket/rocket/DefaultAppearance.h"

#include <optional>
#include <string>
#include <string_view>

#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/BodyTube.h"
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

/// The image of Java's ESTES_BT, ESTES_IT and WHITE_BT.
constexpr std::string_view kSpiralWound = "/datafiles/textures/spiral-wound-alpha.png";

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

const DefaultAppearance& DefaultAppearance::of(const RocketComponent& component)
{
    static const DefaultAppearance kBalsa     = simple("/datafiles/textures/balsa.jpg");
    static const DefaultAppearance kWood      = simple("/datafiles/textures/wood.jpg");
    static const DefaultAppearance kHardboard = simple("/datafiles/textures/hardboard.jpg");
    static const DefaultAppearance kWadding   = simple("/datafiles/textures/wadding.png");
    static const DefaultAppearance kChute     = simple("/datafiles/textures/chute.jpg");
    static const DefaultAppearance kEstesBt = simpleAlpha(Color{212, 185, 145}, 0.3F, kSpiralWound);
    static const DefaultAppearance kEstesIt = simpleAlpha(Color{168, 146, 116}, 0.1F, kSpiralWound);
    static const DefaultAppearance kWhiteBt = simpleAlpha(Color{240, 240, 240}, 0.3F, kSpiralWound);
    static const DefaultAppearance kWhitePlastic  = plastic(Color{255, 255, 255});
    static const DefaultAppearance kButtonPlastic = plastic(Color{255, 255, 220});
    // Java returns Appearance.MISSING.
    static const DefaultAppearance kMissing{Appearance::missing().getPaint(),
                                            Appearance::missing().getShine(), std::nullopt};

    if (isA<BodyTube>(component))
    {
        return kEstesBt;
    }
    if (isA<InnerTube>(component) || isA<TubeCoupler>(component) || isA<TubeFinSet>(component))
    {
        return kEstesIt;
    }
    if (isA<FinSet>(component))
    {
        return kBalsa;
    }
    if (isA<LaunchLug>(component))
    {
        return kWhiteBt;
    }
    if (isA<Transition>(component))
    {
        return kWhitePlastic;
    }
    if (isA<RadiusRingComponent>(component))
    {
        return kWood;
    }
    if (isA<Parachute>(component))
    {
        return kChute;
    }
    if (isA<EngineBlock>(component))
    {
        return kHardboard;
    }
    if (isA<MassObject>(component))
    {
        return kWadding;
    }
    if (isA<RailButton>(component))
    {
        return kButtonPlastic;
    }
    return kMissing;
}

const DefaultAppearance& DefaultAppearance::of(const Motor& motor)
{
    static const DefaultAppearance kEstesMotor = simple("/datafiles/textures/motors/estes.jpg");
    static const DefaultAppearance kAerotechMotor =
        simple("/datafiles/textures/motors/aerotech.png");
    static const DefaultAppearance kKlimaMotor = simple("/datafiles/textures/motors/klima.jpg");
    static const DefaultAppearance kReusableMotor =
        simpleAlpha(Color{195, 60, 50}, 0.6F, "/datafiles/textures/motors/reusable.png");

    if (const auto* thrustCurveMotor = dynamic_cast<const ThrustCurveMotor*>(&motor))
    {
        const std::string& manufacturer = thrustCurveMotor->getManufacturer().getSimpleName();
        if (manufacturer == "Estes")
        {
            return kEstesMotor;
        }
        if (manufacturer == "AeroTech")
        {
            return kAerotechMotor;
        }
        if (manufacturer == "Klima")
        {
            return kKlimaMotor;
        }
    }
    return kReusableMotor;
}

}  // namespace QtRocket
