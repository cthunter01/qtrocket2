#include "QtRocket/rocket/DefaultAppearance.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"

// DefaultAppearance (OpenRocket's appearance.defaults.DefaultAppearance, which no JUnit test
// covers). Every value is OpenRocket's, as the probe tools/openrocket-probes/default-appearance
// (DefaultAppearanceProbe, OpenRocket 5f164fd0e, JDK 17; its expected.txt) printed it from
// getDefaultAppearance() for a new component of every class of ComponentKind and for motors of
// several manufacturers. The values are read and written without arithmetic (Java's float
// shines are widened, which is exact), so they are compared exactly. The rule that no built-in
// texture reaches a component is checked against the saver in
// tests/core/file/default_appearance_save_tests.cpp.

namespace
{

using QtRocket::Appearance;
using QtRocket::Color;
using QtRocket::ComponentFactory;
using QtRocket::ComponentKind;
using QtRocket::Coordinate;
using QtRocket::DefaultAppearance;
using QtRocket::Manufacturer;
using QtRocket::Motor;
using QtRocket::Result;
using QtRocket::RocketComponent;
using QtRocket::ThrustCurveMotor;

/// Java's 0.3f, 0.1f and 0.6f widened to double, as the probe printed them (Double.toString,
/// which round-trips; the bits 3fd3333340000000, 3fb99999a0000000 and 3fe3333340000000).
constexpr double kFloat03 = 0.30000001192092896;
constexpr double kFloat01 = 0.10000000149011612;
constexpr double kFloat06 = 0.6000000238418579;

constexpr std::string_view kSpiralWound = "/datafiles/textures/spiral-wound-alpha.png";
constexpr std::string_view kBalsa       = "/datafiles/textures/balsa.jpg";
constexpr std::string_view kWood        = "/datafiles/textures/wood.jpg";
constexpr std::string_view kHardboard   = "/datafiles/textures/hardboard.jpg";
constexpr std::string_view kWadding     = "/datafiles/textures/wadding.png";
constexpr std::string_view kChute       = "/datafiles/textures/chute.jpg";

/// What the probe printed for one default: the paint (always opaque), the shine and the
/// texture's image, if any.
struct JavaDefault
{
    Color                           paint{Color::black()};
    double                          shine{0.0};
    std::optional<std::string_view> image;
};

/// The defaults of the probe's "== components", in the order of kAllComponentKinds.
constexpr std::array<JavaDefault, 22> kJavaComponentDefaults{{
    {.paint = Color{0, 0, 0}, .shine = 1.0, .image = std::nullopt},             // Rocket
    {.paint = Color{0, 0, 0}, .shine = 1.0, .image = std::nullopt},             // AxialStage
    {.paint = Color{0, 0, 0}, .shine = 1.0, .image = std::nullopt},             // ParallelStage
    {.paint = Color{0, 0, 0}, .shine = 1.0, .image = std::nullopt},             // PodSet
    {.paint = Color{212, 185, 145}, .shine = kFloat03, .image = kSpiralWound},  // BodyTube
    {.paint = Color{255, 255, 255}, .shine = 0.3, .image = std::nullopt},       // Transition
    {.paint = Color{255, 255, 255}, .shine = 0.3, .image = std::nullopt},       // NoseCone
    {.paint = Color{1, 1, 1}, .shine = 0.0, .image = kBalsa},                   // TrapezoidFinSet
    {.paint = Color{1, 1, 1}, .shine = 0.0, .image = kBalsa},                   // EllipticalFinSet
    {.paint = Color{1, 1, 1}, .shine = 0.0, .image = kBalsa},                   // FreeformFinSet
    {.paint = Color{168, 146, 116}, .shine = kFloat01, .image = kSpiralWound},  // TubeFinSet
    {.paint = Color{240, 240, 240}, .shine = kFloat03, .image = kSpiralWound},  // LaunchLug
    {.paint = Color{255, 255, 220}, .shine = 0.3, .image = std::nullopt},       // RailButton
    {.paint = Color{168, 146, 116}, .shine = kFloat01, .image = kSpiralWound},  // InnerTube
    {.paint = Color{168, 146, 116}, .shine = kFloat01, .image = kSpiralWound},  // TubeCoupler
    {.paint = Color{1, 1, 1}, .shine = 0.0, .image = kHardboard},               // EngineBlock
    {.paint = Color{1, 1, 1}, .shine = 0.0, .image = kWood},                    // CenteringRing
    {.paint = Color{1, 1, 1}, .shine = 0.0, .image = kWood},                    // Bulkhead
    {.paint = Color{1, 1, 1}, .shine = 0.0, .image = kWadding},                 // MassComponent
    {.paint = Color{1, 1, 1}, .shine = 0.0, .image = kWadding},                 // ShockCord
    {.paint = Color{1, 1, 1}, .shine = 0.0, .image = kChute},                   // Parachute
    {.paint = Color{1, 1, 1}, .shine = 0.0, .image = kWadding},                 // Streamer
}};

/// A new component of @p kind: the Rocket, or what the factory makes.
[[nodiscard]] std::unique_ptr<RocketComponent> newComponent(ComponentKind kind)
{
    if (kind == ComponentKind::ROCKET)
    {
        return std::make_unique<QtRocket::Rocket>();
    }
    return ComponentFactory::createWithBuiltinMaterials(kind);
}

/// @p texture as text, every double in its shortest decimal form: "image '<name>' offset=u,v
/// center=u,v scale=u,v rotation=r edge=<mode>", or "none".
[[nodiscard]] std::string textureText(const std::optional<DefaultAppearance::Texture>& texture)
{
    if (!texture.has_value())
    {
        return "none";
    }
    return std::format("image '{}' offset={},{} center={},{} scale={},{} rotation={} edge={}",
                       texture->resourceName, texture->offset.x, texture->offset.y,
                       texture->center.x, texture->center.y, texture->scale.x, texture->scale.y,
                       texture->rotation, QtRocket::edgeModeName(texture->edgeMode));
}

/// The texture as Java's simple() and simpleAlpha() place @p image (the probe's "offset=0.0,0.0
/// center=0.0,0.0 scale=1.0,1.0 rotation=0.0 edge=REPEAT"), as textureText() gives it.
[[nodiscard]] std::string javaTextureText(std::optional<std::string_view> image)
{
    if (!image.has_value())
    {
        return "none";
    }
    return std::format("image '{}' offset=0,0 center=0,0 scale=1,1 rotation=0 edge=REPEAT", *image);
}

/// Expects @p actual to be @p expected, its texture placed as Java's, and its appearance without
/// the texture to hold the paint and the shine alone (Appearance::toString(): no texture,
/// opacityAffectsTexture false).
void expectJavaDefault(const DefaultAppearance& actual, const JavaDefault& expected)
{
    EXPECT_EQ(actual.getPaint(), expected.paint);
    EXPECT_EQ(actual.getShine(), expected.shine);
    EXPECT_EQ(textureText(actual.getTexture()), javaTextureText(expected.image));
    EXPECT_EQ(actual.withoutTexture().toString(),
              Appearance(expected.paint, expected.shine).toString());
}

// Every kind's default is Java's: paint, shine, texture image and its placement, by Java's
// instanceof tests in Java's order (a NoseCone is a Transition, every fin set a FinSet, a
// centering ring and a bulkhead RadiusRingComponents; a Parachute, a MassObject, takes its chute
// before the other MassObjects' wadding).
TEST(DefaultAppearance, EveryKindHasJavasDefault)
{
    for (std::size_t i = 0; i < QtRocket::kAllComponentKinds.size(); ++i)
    {
        const ComponentKind kind = QtRocket::kAllComponentKinds.at(i);
        SCOPED_TRACE(std::string{QtRocket::className(kind)});
        const std::unique_ptr<RocketComponent> component = newComponent(kind);
        expectJavaDefault(DefaultAppearance::of(*component), kJavaComponentDefaults.at(i));
    }
}

// A component without a default of its class (the assemblies) gets Java's Appearance.MISSING:
// the probe's "Rocket's default is Appearance.MISSING: true".
TEST(DefaultAppearance, TheAssembliesGetTheMissingAppearance)
{
    for (const ComponentKind kind : {ComponentKind::ROCKET, ComponentKind::AXIAL_STAGE,
                                     ComponentKind::PARALLEL_STAGE, ComponentKind::POD_SET})
    {
        SCOPED_TRACE(std::string{QtRocket::className(kind)});
        const std::unique_ptr<RocketComponent> component = newComponent(kind);
        EXPECT_EQ(DefaultAppearance::of(*component).withoutTexture(), Appearance::missing());
    }
}

/// The kind whose default @p kind's default is: the first kind, in the order of
/// kAllComponentKinds, of which of() gives the same object.
[[nodiscard]] std::string_view sharedWith(ComponentKind kind)
{
    const std::unique_ptr<RocketComponent> component = newComponent(kind);
    const DefaultAppearance&               shared    = DefaultAppearance::of(*component);
    for (const ComponentKind earlier : QtRocket::kAllComponentKinds)
    {
        const std::unique_ptr<RocketComponent> other = newComponent(earlier);
        if (&DefaultAppearance::of(*other) == &shared)
        {
            return QtRocket::className(earlier);
        }
    }
    return "(none)";
}

// The classes that share one of Java's constants share one default, as the probe's "instance="
// shows (two nose cones give one instance; the stages and the pod set share Appearance.MISSING
// with the Rocket; ESTES_IT, BALSA, WOOD and WADDING serve several classes). The body tube and
// the launch lug have their own, of the same image.
TEST(DefaultAppearance, TheClassesOfOneOfJavasConstantsShareIt)
{
    std::vector<std::string> shared;
    shared.reserve(QtRocket::kAllComponentKinds.size());
    for (const ComponentKind kind : QtRocket::kAllComponentKinds)
    {
        shared.emplace_back(sharedWith(kind));
    }
    EXPECT_EQ(shared, (std::vector<std::string>{
                          "Rocket",          "Rocket",          "Rocket",        "Rocket",
                          "BodyTube",        "Transition",      "Transition",    "TrapezoidFinSet",
                          "TrapezoidFinSet", "TrapezoidFinSet", "TubeFinSet",    "LaunchLug",
                          "RailButton",      "TubeFinSet",      "TubeFinSet",    "EngineBlock",
                          "CenteringRing",   "CenteringRing",   "MassComponent", "MassComponent",
                          "Parachute",       "MassComponent",
                      }));
}

/// A thrust curve motor of the manufacturer that getManufacturer(@p manufacturer) gives: the
/// probe's motor (X6, single use, 18 mm by 70 mm, one second of thrust).
[[nodiscard]] ThrustCurveMotor motorOf(std::string_view manufacturer)
{
    ThrustCurveMotor::Builder builder;
    builder.setManufacturer(Manufacturer::getManufacturer(manufacturer))
        .setDesignation("X6")
        .setMotorType(Motor::Type::SINGLE)
        .setStandardDelays({0})
        .setDiameter(0.018)
        .setLength(0.07)
        .setTimePoints({0, 1})
        .setThrustPoints({1, 0})
        .setCGPoints({Coordinate(0.035, 0, 0, 0.01), Coordinate(0.035, 0, 0, 0.008)})
        .setDigest("digest");
    Result<ThrustCurveMotor> motor = builder.build();
    EXPECT_TRUE(motor.has_value()) << motor.error().toString();
    return std::move(motor).value();
}

// A motor's default follows its manufacturer's simple name: Estes, AeroTech and Klima have their
// own texture (also through another of their names, "ES" and "AT"), every other manufacturer
// the reusable motor's ("Cesaroni Technology", "Quest", "Unknown"). The probe also gives a motor
// that is no ThrustCurveMotor the reusable one, the same last branch here (QtRocket's only such
// motors are test doubles).
TEST(DefaultAppearance, AMotorsDefaultFollowsItsManufacturer)
{
    const JavaDefault estes{
        .paint = Color{1, 1, 1}, .shine = 0.0, .image = "/datafiles/textures/motors/estes.jpg"};
    const JavaDefault aerotech{
        .paint = Color{1, 1, 1}, .shine = 0.0, .image = "/datafiles/textures/motors/aerotech.png"};
    const JavaDefault klima{
        .paint = Color{1, 1, 1}, .shine = 0.0, .image = "/datafiles/textures/motors/klima.jpg"};
    const JavaDefault reusable{.paint = Color{195, 60, 50},
                               .shine = kFloat06,
                               .image = "/datafiles/textures/motors/reusable.png"};
    expectJavaDefault(DefaultAppearance::of(motorOf("Estes")), estes);
    expectJavaDefault(DefaultAppearance::of(motorOf("ES")), estes);
    expectJavaDefault(DefaultAppearance::of(motorOf("AeroTech")), aerotech);
    expectJavaDefault(DefaultAppearance::of(motorOf("AT")), aerotech);
    expectJavaDefault(DefaultAppearance::of(motorOf("Klima")), klima);
    expectJavaDefault(DefaultAppearance::of(motorOf("Cesaroni")), reusable);
    expectJavaDefault(DefaultAppearance::of(motorOf("Quest")), reusable);
    expectJavaDefault(DefaultAppearance::of(motorOf("Unknown")), reusable);

    EXPECT_EQ(&DefaultAppearance::of(motorOf("Estes")), &DefaultAppearance::of(motorOf("ES")));
    EXPECT_EQ(&DefaultAppearance::of(motorOf("Quest")), &DefaultAppearance::of(motorOf("Unknown")));
}

// The invariant (the class comment): the one Appearance a default gives names no image, for
// every kind and every motor, so neither the GUI's builders seeded from it nor a component given
// it can carry a built-in texture into a design.
TEST(DefaultAppearance, NoAppearanceOfADefaultHasADecal)
{
    for (const ComponentKind kind : QtRocket::kAllComponentKinds)
    {
        SCOPED_TRACE(std::string{QtRocket::className(kind)});
        const std::unique_ptr<RocketComponent> component = newComponent(kind);
        EXPECT_FALSE(DefaultAppearance::of(*component).withoutTexture().getTexture().has_value());
    }
    for (const std::string_view manufacturer : {"Estes", "AeroTech", "Klima", "Unknown"})
    {
        SCOPED_TRACE(std::string{manufacturer});
        EXPECT_FALSE(
            DefaultAppearance::of(motorOf(manufacturer)).withoutTexture().getTexture().has_value());
    }
}

// of(ComponentKind) gives the very default of() gives a component of that kind, for every kind
// (the 3D view's scene keeps a component's kind, Milestone 6).
TEST(DefaultAppearance, TheDefaultOfAKindIsItsComponents)
{
    for (const ComponentKind kind : QtRocket::kAllComponentKinds)
    {
        SCOPED_TRACE(std::string{QtRocket::className(kind)});
        const std::unique_ptr<RocketComponent> component = newComponent(kind);
        EXPECT_EQ(&DefaultAppearance::of(*component), &DefaultAppearance::of(kind));
    }
}

/// The built-in images the defaults of every kind and of the probe's motors name, each once, in
/// the order met.
[[nodiscard]] std::vector<std::string> imagesTheDefaultsName()
{
    std::vector<std::string> images;
    const auto               add = [&images](const DefaultAppearance& appearance) {
        if (const std::optional<DefaultAppearance::Texture>& texture = appearance.getTexture();
            texture.has_value() && std::ranges::find(images, texture->resourceName) == images.end())
        {
            images.emplace_back(texture->resourceName);
        }
    };
    for (const ComponentKind kind : QtRocket::kAllComponentKinds)
    {
        add(DefaultAppearance::of(kind));
    }
    for (const std::string_view manufacturer : {"Estes", "AeroTech", "Klima", "Unknown"})
    {
        add(DefaultAppearance::of(motorOf(manufacturer)));
    }
    std::ranges::sort(images);
    return images;
}

// builtInTextureNames(): the ten images in the order of Java's constants (BALSA, WOOD, HARDBOARD,
// WADDING, CHUTE, the spiral-wound tube of ESTES_BT, ESTES_IT and WHITE_BT, then the four
// motors'), without the unused CARDBOARD; exactly the images the defaults name.
TEST(DefaultAppearance, TheBuiltInTextureNames)
{
    const std::vector<std::string> names(DefaultAppearance::builtInTextureNames().begin(),
                                         DefaultAppearance::builtInTextureNames().end());
    EXPECT_EQ(names, (std::vector<std::string>{
                         "/datafiles/textures/balsa.jpg",
                         "/datafiles/textures/wood.jpg",
                         "/datafiles/textures/hardboard.jpg",
                         "/datafiles/textures/wadding.png",
                         "/datafiles/textures/chute.jpg",
                         "/datafiles/textures/spiral-wound-alpha.png",
                         "/datafiles/textures/motors/estes.jpg",
                         "/datafiles/textures/motors/aerotech.png",
                         "/datafiles/textures/motors/klima.jpg",
                         "/datafiles/textures/motors/reusable.png",
                     }));
    std::vector<std::string> sorted = names;
    std::ranges::sort(sorted);
    EXPECT_EQ(sorted, imagesTheDefaultsName());
}

}  // namespace
