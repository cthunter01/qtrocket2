// figure3d's material model (ColorSpace, TextureTransform, Material3D, Material3DFactory,
// TransparencyPolicy and MaterialBinding's colour rules) against OpenRocket's own: every case of
// the probe tools/openrocket-probes/figure3d-material-model (Figure3DMaterialModelProbe), run here
// on the same inputs, printed the same way and compared line by line with what the probe printed
// (Figure3DMaterialModelProbeTranscript.h, its expected.txt). A line names its inputs, so a case
// table that drifts from the probe's fails as surely as a result does.
//
// AppearanceFactory's texture loader is the probe's stub: every image loads but those whose name
// starts with "missing"; here the same TextureLoadCheck. Java's two texture modes print as REPEAT
// (the decal's edge mode REPEAT) and STRETCH (any other); QtRocket keeps the edge mode itself
// (OpenRocket bug 115), printed here as Java's mode of it. The sections on OpenRocket bugs 116 and
// 117 hold Java's behaviour: their lines are compared with Java's rule (the mount's class, the
// cached colour) and QtRocket's fixed values are checked beside them.
//
// Every value is compared exactly but for those through Math.pow ('~' in the transcript, within 1
// ulp) and through sin and cos ('^', within 1e-6 of the line's largest '^' magnitude, at least 1).

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/CapturedAppearance.h"
#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/ComponentAppearanceSnapshot.h"
#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/TextureTransform.h"
#include "QtRocket/figure3d/TextureWrap.h"
#include "QtRocket/figure3d/TransparencyPolicy.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "figure3d/Figure3DMaterialModelProbeTranscript.h"

namespace QtRocket
{
namespace
{

using Lines = std::vector<std::string>;

// ---- printing as the probe prints

/// Float.floatToIntBits as hex (every NaN the canonical 7fc00000).
[[nodiscard]] std::string floatHex(float value)
{
    const std::uint32_t bits =
        std::isnan(value) ? 0x7fc00000U : std::bit_cast<std::uint32_t>(value);
    return std::format("{:08x}", bits);
}

/// Double.doubleToLongBits as hex (every NaN the canonical 7ff8000000000000).
[[nodiscard]] std::string doubleHex(double value)
{
    const std::uint64_t bits =
        std::isnan(value) ? 0x7ff8000000000000ULL : std::bit_cast<std::uint64_t>(value);
    return std::format("{:016x}", bits);
}

[[nodiscard]] std::string colorText(const Color& color)
{
    return std::format("{},{},{},{}", color.red(), color.green(), color.blue(), color.alpha());
}

[[nodiscard]] std::string colorOrNull(const std::optional<Color>& color)
{
    return color.has_value() ? colorText(*color) : std::string{"null"};
}

[[nodiscard]] std::string_view styleName(Material3D::RenderStyle style)
{
    return style == Material3D::RenderStyle::TEXTURED ? "TEXTURED" : "SOLID";
}

/// Java's Appearance3D.TextureMode of the decal's edge mode (OpenRocket bug 115: REPEAT for
/// REPEAT, STRETCH for the other three).
[[nodiscard]] std::string_view javaTextureMode(Decal::EdgeMode mode)
{
    return mode == Decal::EdgeMode::REPEAT ? "REPEAT" : "STRETCH";
}

/// The probe's describe(Appearance3D).
[[nodiscard]] std::string describe(const Material3D& material)
{
    const Vector3f&                     color     = material.getColor();
    const TextureTransform&             transform = material.getTextureTransform();
    const std::optional<TextureSource>& source    = material.getTextureSource();
    return std::format(
        "color ~{} ~{} ~{} unlit={} style={} shine={} roughness={} opacity={} oat={} source={} "
        "mode={} offset={},{} center={},{} scale={},{} rotation={} top={}",
        floatHex(color.x), floatHex(color.y), floatHex(color.z), material.isUnlit(),
        styleName(material.getStyle()), floatHex(material.getShine()),
        floatHex(material.getRoughnessAmount()), floatHex(material.getOpacity()),
        material.isOpacityAffectsTexture(), source.has_value() ? source->name : "-",
        javaTextureMode(material.getEdgeMode()), floatHex(transform.getOffset().x),
        floatHex(transform.getOffset().y), floatHex(transform.getCenter().x),
        floatHex(transform.getCenter().y), floatHex(transform.getScale().x),
        floatHex(transform.getScale().y), floatHex(transform.getRotation()),
        transform.isScaleFromTop());
}

[[nodiscard]] std::string vectorText(const Vector3f& v, std::string_view mark)
{
    return std::format("{}{} {}{} {}{}", mark, floatHex(v.x), mark, floatHex(v.y), mark,
                       floatHex(v.z));
}

/// The probe's stub texture loader: every image but "missing*" loads.
[[nodiscard]] bool probeLoads(const TextureSource& source)
{
    return !source.name.starts_with("missing");
}

// ---- the probe's inputs

/// A component of @p kind, as new X() in Java.
[[nodiscard]] std::unique_ptr<RocketComponent> newComponent(ComponentKind kind)
{
    if (kind == ComponentKind::ROCKET)
    {
        return std::make_unique<Rocket>();
    }
    return ComponentFactory::createWithBuiltinMaterials(kind);
}

/// The probe's motor of @p manufacturer (X6, single use, 18 mm by 70 mm).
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
    EXPECT_TRUE(motor.has_value());
    return std::move(motor).value();
}

/// The probe's decal(): an image of the design and its placement.
[[nodiscard]] Decal decal(std::string_view image, double offsetU, double offsetV, double centerU,
                          double centerV, double scaleU, double scaleV, double rotation,
                          Decal::EdgeMode mode)
{
    return {Coordinate(offsetU, offsetV), Coordinate(centerU, centerV),
            Coordinate(scaleU, scaleV),   rotation,
            std::string{image},           mode};
}

[[nodiscard]] std::string decalText(const std::optional<Decal>& d)
{
    if (!d.has_value())
    {
        return "null";
    }
    return std::format("{}|{}|{},{}|{},{}|{},{}|{}", d->getImageName(),
                       edgeModeName(d->getEdgeMode()), doubleHex(d->getOffset().x),
                       doubleHex(d->getOffset().y), doubleHex(d->getCenter().x),
                       doubleHex(d->getCenter().y), doubleHex(d->getScale().x),
                       doubleHex(d->getScale().y), doubleHex(d->getRotation()));
}

/// A configuration of @p mode with the x-ray opacity @p xray.
void configure(RenderingConfiguration& config, RenderMode mode, float xray)
{
    config.getDisplay().setMode(mode);
    config.getQuality().setXrayOpacity(xray);
}

[[nodiscard]] std::string_view modeName(RenderMode mode)
{
    switch (mode)
    {
        case RenderMode::FINISHED:
            return "FINISHED";
        case RenderMode::UNFINISHED:
            return "UNFINISHED";
        case RenderMode::XRAY:
            return "XRAY";
    }
    return "?";
}

constexpr std::array<RenderMode, 3> kModes{RenderMode::FINISHED, RenderMode::UNFINISHED,
                                           RenderMode::XRAY};

// ---- the sections

[[nodiscard]] std::string linearWord(float srgb)
{
    return std::format("{}{}", srgb <= 0.04045F ? '=' : '~',
                       floatHex(ColorSpace::srgbChannelToLinear(srgb)));
}

[[nodiscard]] std::string srgbWord(float linear)
{
    return std::format("{}{}", linear <= 0.0031308F ? '=' : '~',
                       floatHex(ColorSpace::linearChannelToSrgb(linear)));
}

[[nodiscard]] Lines srgbToLinearLines()
{
    Lines lines;
    for (int i = 0; i <= 255; ++i)
    {
        const float srgb = static_cast<float>(i) / 255.0F;
        lines.push_back(std::format("srgb {} {} -> {}", i, floatHex(srgb), linearWord(srgb)));
    }
    constexpr float             kInf = std::numeric_limits<float>::infinity();
    const std::array<float, 11> specials{-0.5F,
                                         -0.0F,
                                         0.04045F,
                                         std::nextafter(0.04045F, kInf),
                                         1.5F,
                                         2.0F,
                                         1.0e-30F,
                                         std::numeric_limits<float>::max(),
                                         std::numeric_limits<float>::quiet_NaN(),
                                         kInf,
                                         -kInf};
    for (const float srgb : specials)
    {
        lines.push_back(std::format("srgb special {} -> {}", floatHex(srgb), linearWord(srgb)));
    }
    const Vector3f three = ColorSpace::srgbToLinear(Vector3f(0.2F, 0.5F, 0.9F));
    lines.push_back(std::format("srgb vector3 {} {} {} -> {}", floatHex(0.2F), floatHex(0.5F),
                                floatHex(0.9F), vectorText(three, "~")));
    const Vector4f four = ColorSpace::srgbToLinear(Vector4f(0.01F, 0.6F, 1.0F, 0.25F));
    lines.push_back(std::format("srgb vector4 {} {} {} {} -> ~{} ~{} ~{} {}", floatHex(0.01F),
                                floatHex(0.6F), floatHex(1.0F), floatHex(0.25F), floatHex(four.x),
                                floatHex(four.y), floatHex(four.z), floatHex(four.w)));
    return lines;
}

[[nodiscard]] Lines linearToSrgbLines()
{
    constexpr float             kInf = std::numeric_limits<float>::infinity();
    const std::array<float, 16> inputs{0.0F,       -0.0F,
                                       0.0031308F, std::nextafter(0.0031308F, kInf),
                                       0.001F,     0.01F,
                                       0.18F,      0.5F,
                                       0.9F,       1.0F,
                                       1.5F,       -0.1F,
                                       1.0e-30F,   std::numeric_limits<float>::quiet_NaN(),
                                       kInf,       -kInf};
    Lines                       lines;
    for (const float linear : inputs)
    {
        lines.push_back(std::format("linear {} -> {}", floatHex(linear), srgbWord(linear)));
    }
    for (int i = 0; i <= 255; i += 5)
    {
        const float linear = ColorSpace::srgbChannelToLinear(static_cast<float>(i) / 255.0F);
        lines.push_back(std::format("roundtrip {} -> {}", i, srgbWord(linear)));
    }
    return lines;
}

/// A transform case: offset, centre, scale, rotation and scaleFromTop.
struct TransformCase
{
    float offsetU;
    float offsetV;
    float centerU;
    float centerV;
    float scaleU;
    float scaleV;
    float rotation;
    bool  top;
};

[[nodiscard]] TextureTransform transformOf(const TransformCase& c)
{
    TextureTransform transform;
    transform.setOffset(c.offsetU, c.offsetV);
    transform.setCenter(c.centerU, c.centerV);
    transform.setScale(c.scaleU, c.scaleV);
    transform.setRotation(c.rotation);
    transform.setScaleFromTop(c.top);
    return transform;
}

[[nodiscard]] std::string matrixText(const Matrix4f& m, bool trigonometric)
{
    std::string text = std::format("props={}", m.properties());
    for (const float value : m.data())
    {
        text += std::format(" {}{}", trigonometric ? '^' : '=', floatHex(value));
    }
    return text;
}

/// The scout's rows [m00 m10 m30 | m01 m11 m31] with six decimals.
[[nodiscard]] std::string rowsText(const Matrix4f& m)
{
    return std::format("[{:.6f} {:.6f} {:.6f} | {:.6f} {:.6f} {:.6f}]", m.m00(), m.m10(), m.m30(),
                       m.m01(), m.m11(), m.m31());
}

[[nodiscard]] Lines textureTransformLines()
{
    // NOLINTBEGIN(modernize-use-designated-initializers): the probe's table, column by column
    const std::array<TransformCase, 14> cases{{
        {0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 0.0F, true},
        {0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 0.0F, false},
        {0.1F, 0.2F, 0.5F, 0.5F, 2.0F, 3.0F, 0.3F, true},
        {0.1F, 0.2F, 0.5F, 0.5F, 2.0F, 3.0F, 0.3F, false},
        {0.25F, -0.5F, 0.0F, 0.0F, 1.0F, 1.0F, 0.0F, true},
        {0.0F, 0.0F, 0.5F, 0.5F, 0.5F, 4.0F, 0.0F, true},
        {0.0F, 0.0F, 0.5F, 0.5F, 1.0F, 1.0F, static_cast<float>(std::numbers::pi / 2), true},
        {0.3F, 0.0F, 0.2F, 0.7F, -1.0F, 2.0F, -1.0F, true},
        {0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, true},
        {10.5F, -3.25F, 0.0F, 0.0F, 3.0F, 3.0F, 2.5F, false},
        {0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F, static_cast<float>(0.7853981633974483), true},
        {0.0F, -0.7F, 0.0F, 0.0F, 1.0F, 10.0F, 0.0F, true},
        {0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F, static_cast<float>(std::numbers::pi), true},
        {-0.125F, 0.375F, 1.0F, -1.0F, 0.001F, 1000.0F, -3.0F, false},
    }};
    // NOLINTEND(modernize-use-designated-initializers)
    Lines lines;
    for (const TransformCase& c : cases)
    {
        const bool trigonometric = c.rotation != 0.0F || !c.top;
        lines.push_back(std::format(
            "transform offset={},{} center={},{} scale={},{} rotation={} top={} -> {}",
            floatHex(c.offsetU), floatHex(c.offsetV), floatHex(c.centerU), floatHex(c.centerV),
            floatHex(c.scaleU), floatHex(c.scaleV), floatHex(c.rotation), c.top,
            matrixText(transformOf(c).transformMatrix(), trigonometric)));
    }
    TextureTransform scout = transformOf({.offsetU  = 0.1F,
                                          .offsetV  = 0.2F,
                                          .centerU  = 0.5F,
                                          .centerV  = 0.5F,
                                          .scaleU   = 2.0F,
                                          .scaleV   = 3.0F,
                                          .rotation = 0.3F,
                                          .top      = true});
    lines.push_back("scout top -> " + rowsText(scout.transformMatrix()));
    scout.setScaleFromTop(false);
    lines.push_back("scout fin -> " + rowsText(scout.transformMatrix()));
    Matrix4f again = scout.transformMatrix();
    scout.setScaleFromTop(true);
    lines.push_back("scout again -> " + rowsText(scout.getTransformMatrix(again)));
    return lines;
}

[[nodiscard]] Lines materialLines()
{
    Lines lines;
    lines.push_back("material new -> " + describe(Material3D()));
    lines.push_back("material white -> " + describe(Material3D(Vector3f(1.0F, 1.0F, 1.0F))));
    lines.push_back(std::format("material color {} {} {} -> {}", floatHex(1.0F), floatHex(0.3F),
                                floatHex(0.3F), describe(Material3D(Vector3f(1.0F, 0.3F, 0.3F)))));
    constexpr float            kInf = std::numeric_limits<float>::infinity();
    const std::array<float, 9> values{
        -1.0F, -0.0F, 0.0F, 0.25F, 1.0F, 1.5F, std::numeric_limits<float>::quiet_NaN(),
        kInf,  -kInf};
    for (const float v : values)
    {
        Material3D material;
        material.setShine(v);
        material.setRoughnessAmount(v);
        material.setOpacity(v);
        lines.push_back(std::format("material clamps {} -> shine={} roughness={} opacity={}",
                                    floatHex(v), floatHex(material.getShine()),
                                    floatHex(material.getRoughnessAmount()),
                                    floatHex(material.getOpacity())));
    }
    return lines;
}

/// The probe's appearance(): the material AppearanceFactory makes of a snapshot.
[[nodiscard]] std::string appearanceLine(const Color& paint, double shine, bool oat,
                                         const std::optional<Decal>&  texture,
                                         const std::optional<Finish>& finish, bool top)
{
    const Appearance                  appearance(paint, shine, texture, oat);
    const ComponentAppearanceSnapshot snapshot{.appearance = CapturedAppearance::of(appearance),
                                               .finish     = finish,
                                               .scaleTextureFromTop = top};
    return std::format("appearance paint={} shine={} oat={} decal={} finish={} top={} -> {}",
                       colorText(paint), doubleHex(shine), oat, decalText(texture),
                       finish.has_value() ? std::string{finishName(*finish)} : "null", top,
                       describe(Material3DFactory::createFrom(snapshot, probeLoads)));
}

[[nodiscard]] Lines appearanceLines()
{
    const Decal stripe =
        decal("decals/stripe.png", 0.1, 0.2, 0.5, 0.5, 2.0, 3.0, 0.3, Decal::EdgeMode::CLAMP);
    Lines lines;
    lines.push_back(
        appearanceLine(Color{0, 0, 0, 255}, 0.0, false, std::nullopt, std::nullopt, true));
    lines.push_back(
        appearanceLine(Color{255, 255, 255, 255}, 1.0, false, std::nullopt, std::nullopt, true));
    lines.push_back(
        appearanceLine(Color{212, 185, 145, 128}, 0.3, true, std::nullopt, std::nullopt, true));
    lines.push_back(
        appearanceLine(Color{12, 34, 56, 0}, 1.5, false, std::nullopt, std::nullopt, true));
    lines.push_back(
        appearanceLine(Color{1, 1, 1, 255}, -0.2, false, std::nullopt, std::nullopt, true));
    lines.push_back(appearanceLine(Color{100, 150, 200, 255},
                                   std::numeric_limits<double>::quiet_NaN(), false, std::nullopt,
                                   std::nullopt, true));
    lines.push_back(appearanceLine(Color{77, 66, 55, 254}, 0.7000000000000001, false, std::nullopt,
                                   std::nullopt, true));
    for (const Finish finish : kAllFinishes)
    {
        lines.push_back(
            appearanceLine(Color{200, 200, 200, 255}, 0.3, false, std::nullopt, finish, true));
    }
    for (const Decal::EdgeMode mode : Decal::kAllEdgeModes)
    {
        lines.push_back(
            appearanceLine(Color{255, 255, 255, 255}, 0.0, false,
                           decal("decals/stripe.png", 0.1, 0.2, 0.5, 0.5, 2.0, 3.0, 0.3, mode),
                           Finish::NORMAL, true));
    }
    lines.push_back(
        appearanceLine(Color{10, 20, 30, 40}, 0.5, true, stripe, Finish::SMOOTH, false));
    lines.push_back(
        appearanceLine(Color{10, 20, 30, 255}, 0.5, false,
                       decal("decals/thirds.png", 1.0 / 3.0, -2.0 / 3.0, 0.1, 0.9, 1.0e-3, 1.0e6,
                             -std::numbers::pi, Decal::EdgeMode::STICKER),
                       std::nullopt, true));
    lines.push_back(appearanceLine(
        Color{10, 20, 30, 255}, 0.5, false,
        decal("missing.png", 0.1, 0.2, 0.5, 0.5, 2.0, 3.0, 0.3, Decal::EdgeMode::REPEAT),
        std::nullopt, true));
    return lines;
}

[[nodiscard]] Lines defaultLines()
{
    Lines lines;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        const std::unique_ptr<RocketComponent> component = newComponent(kind);
        lines.push_back(
            std::format("default {} -> {}", className(kind),
                        describe(Material3DFactory::createDefaultFrom(*component, probeLoads))));
    }
    for (const std::string_view name : {"Estes", "AeroTech", "Klima", "Cesaroni"})
    {
        lines.push_back(
            std::format("motor {} -> {}", name,
                        describe(Material3DFactory::createFrom(motorOf(name), probeLoads))));
    }
    return lines;
}

/// The same lines from createDefaultFrom(ComponentKind), which must be createDefaultFrom()'s.
[[nodiscard]] Lines defaultLinesByKind()
{
    Lines lines = defaultLines();
    for (std::size_t i = 0; i < kAllComponentKinds.size(); ++i)
    {
        const ComponentKind kind = kAllComponentKinds.at(i);
        lines.at(i) = std::format("default {} -> {}", className(kind),
                                  describe(Material3DFactory::createDefaultFrom(kind, probeLoads)));
    }
    return lines;
}

/// One case of the probe's snapshot(): @p kind's component with these appearances and flags.
struct SnapshotCase
{
    std::string_view          label;
    ComponentKind             kind;
    std::optional<Appearance> outside;
    std::optional<Appearance> inside;
    bool                      separate;
    bool                      edges;
    std::optional<Finish>     finish;
};

void addSnapshotLines(Lines& lines, const SnapshotCase& c)
{
    const std::unique_ptr<RocketComponent> component = newComponent(c.kind);
    if (c.finish.has_value())
    {
        dynamic_cast<ExternalComponent&>(*component).setFinish(*c.finish);
    }
    component->setAppearance(c.outside);
    if (auto* inside = dynamic_cast<InsideColorComponent*>(component.get()))
    {
        InsideColorComponentHandler& handler = inside->getInsideColorComponentHandler();
        handler.setInsideAppearance(c.inside);
        handler.setSeparateInsideOutside(c.separate);
        handler.setEdgesSameAsInside(c.edges);
    }
    const ComponentAppearancesSnapshot snapshot =
        Material3DFactory::captureComponentAppearances(*component);
    lines.push_back(std::format("snapshot {} -> separate={} edges={} finish={}", c.label,
                                snapshot.separateInsideOutside, snapshot.edgesSameAsInside,
                                snapshot.primary.finish.has_value()
                                    ? std::string{finishName(*snapshot.primary.finish)}
                                    : "null"));
    for (const auto& [role, name] : {std::pair{ComponentAppearanceRole::PRIMARY, "PRIMARY"},
                                     std::pair{ComponentAppearanceRole::SECONDARY, "SECONDARY"}})
    {
        lines.push_back(std::format(
            "snapshot {} {} -> {}", c.label, name,
            describe(Material3DFactory::createFrom(snapshot.forRole(role), probeLoads))));
    }
}

[[nodiscard]] Lines snapshotLines()
{
    const Appearance outside(
        Color{20, 40, 60, 255}, 0.25,
        decal("decals/outside.png", 0.0, 0.5, 0.0, 0.0, 1.0, 2.0, 0.0, Decal::EdgeMode::CLAMP));
    const Appearance inside(
        Color{200, 100, 50, 200}, 0.75,
        decal("decals/inside.png", 0.25, 0.0, 0.5, 0.5, 1.0, 1.0, 1.0, Decal::EdgeMode::STICKER),
        true);
    const Appearance plain(Color{90, 90, 90, 255}, 0.4);
    const Appearance mirror(
        Color{255, 255, 255, 255}, 0.1,
        decal("decals/fin.png", 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 0.0, Decal::EdgeMode::MIRROR));

    using K = ComponentKind;
    // NOLINTBEGIN(modernize-use-designated-initializers): the probe's table, column by column
    const std::array<SnapshotCase, 13> cases{{
        {"bodytube-default", K::BODY_TUBE, std::nullopt, std::nullopt, false, false, std::nullopt},
        {"bodytube-outside", K::BODY_TUBE, outside, std::nullopt, true, false, std::nullopt},
        {"bodytube-both", K::BODY_TUBE, outside, inside, true, true, std::nullopt},
        {"bodytube-joined", K::BODY_TUBE, outside, inside, false, true, std::nullopt},
        {"finset", K::TRAPEZOID_FIN_SET, mirror, inside, true, false, std::nullopt},
        {"nosecone-polished", K::NOSE_CONE, plain, std::nullopt, false, false, Finish::POLISHED},
        {"launchlug-default", K::LAUNCH_LUG, std::nullopt, std::nullopt, true, true, std::nullopt},
        {"innertube", K::INNER_TUBE, plain, std::nullopt, false, false, std::nullopt},
        {"tubefinset", K::TUBE_FIN_SET, mirror, std::nullopt, false, false, std::nullopt},
        {"masscomponent", K::MASS_COMPONENT, plain, std::nullopt, false, false, std::nullopt},
        {"parachute-default", K::PARACHUTE, std::nullopt, std::nullopt, false, false, std::nullopt},
        {"railbutton-rough", K::RAIL_BUTTON, plain, std::nullopt, false, false, Finish::ROUGH},
        {"transition-inside-default", K::TRANSITION, plain, std::nullopt, true, false,
         std::nullopt},
    }};
    // NOLINTEND(modernize-use-designated-initializers)
    Lines lines;
    for (const SnapshotCase& c : cases)
    {
        addSnapshotLines(lines, c);
    }
    return lines;
}

/// The probe's transparency subjects: seven classes and no component.
[[nodiscard]] std::vector<std::pair<std::string, MaterialSubject>> transparencySubjects()
{
    std::vector<std::pair<std::string, MaterialSubject>> subjects;
    for (const ComponentKind kind :
         {ComponentKind::BODY_TUBE, ComponentKind::TRANSITION, ComponentKind::NOSE_CONE,
          ComponentKind::INNER_TUBE, ComponentKind::TRAPEZOID_FIN_SET, ComponentKind::LAUNCH_LUG,
          ComponentKind::RAIL_BUTTON})
    {
        subjects.emplace_back(
            std::string{className(kind)},
            MaterialSubject{.componentKind = kind, .figureColor = std::nullopt, .motor = false});
    }
    subjects.emplace_back("null", MaterialSubject{});
    return subjects;
}

/// The probe's transparencyMaterial().
[[nodiscard]] Material3D transparencyMaterial(std::string_view which)
{
    Material3D material;
    if (which.starts_with("textured"))
    {
        material.setRenderStyle(Material3D::RenderStyle::TEXTURED);
    }
    if (which.ends_with("042") || which.ends_with("042oat"))
    {
        material.setOpacity(0.42F);
    }
    if (which.ends_with("oat"))
    {
        material.setOpacityAffectsTexture(true);
    }
    if (which == "solid0")
    {
        material.setOpacity(0.0F);
    }
    return material;
}

void addTransparencyLines(Lines& lines, const std::string& name, const MaterialSubject& subject)
{
    for (const std::string_view which :
         {"solid1", "solid042", "textured042", "textured042oat", "textured1", "solid0"})
    {
        for (const RenderMode mode : kModes)
        {
            for (const float xray : {0.1F, 0.15F})
            {
                if (mode != RenderMode::XRAY && xray != 0.1F)
                {
                    continue;
                }
                RenderingConfiguration config;
                configure(config, mode, xray);
                const Material3D material = transparencyMaterial(which);
                lines.push_back(std::format(
                    "transparency {} {} {} xray={} -> opacity={} opaqueTexels={}", name, which,
                    modeName(mode), floatHex(xray),
                    floatHex(TransparencyPolicy::getEffectiveOpacity(subject, material, config)),
                    TransparencyPolicy::mayProduceOpaqueTextureFragments(subject, material,
                                                                         config)));
            }
        }
    }
}

[[nodiscard]] Lines transparencyLines()
{
    const auto subjects = transparencySubjects();
    Lines      lines;
    for (const auto& [name, subject] : subjects)
    {
        lines.push_back(std::format("class {} -> figure={} body={}", name,
                                    TransparencyPolicy::isFigureTransparentComponent(subject),
                                    TransparencyPolicy::isTransparentBodyComponent(subject)));
    }
    for (const auto& [name, subject] : subjects)
    {
        addTransparencyLines(lines, name, subject);
    }
    return lines;
}

[[nodiscard]] Lines binderLines()
{
    Lines lines;
    lines.push_back("xrayBase null -> " +
                    vectorText(MaterialBinding::figureXrayBaseColor(std::nullopt), "~"));
    for (const Color& c :
         {Color{0, 0, 240}, Color{255, 0, 0}, Color{12, 200, 99, 128}, Color{255, 255, 255},
          Color{0, 0, 0}, Color{0, 0, 200}, Color{0, 0, 0, 0}})
    {
        lines.push_back(std::format("xrayBase {} -> {}", colorText(c),
                                    vectorText(MaterialBinding::figureXrayBaseColor(c), "~")));
    }
    const std::array<Vector3f, 4> colours{Vector3f(0.0F, 0.0F, 0.8713672F),
                                          Vector3f(1.0F, 0.5F, 0.25F), Vector3f(0.95F, 0.9F, 0.85F),
                                          Vector3f(0.0F, 0.0F, 0.0F)};
    const std::array<float, 7>    shines{
        0.0F, 0.1F, 0.15F, 0.3F, 0.5F, 1.0F, std::numeric_limits<float>::quiet_NaN()};
    for (const Vector3f& c : colours)
    {
        for (const float shine : shines)
        {
            lines.push_back(
                std::format("xraySpecular {} shine={} -> {}", vectorText(c, ""), floatHex(shine),
                            vectorText(MaterialBinding::figureXraySpecular(c, shine), "")));
        }
    }
    lines.push_back("unfinishedSpecular null -> " +
                    vectorText(MaterialBinding::unfinishedSpecular(nullptr), ""));
    for (const float shine : {0.0F, 0.1F, 0.3F, 1.0F})
    {
        Material3D material;
        material.setShine(shine);
        lines.push_back(
            std::format("unfinishedSpecular {} -> {}", floatHex(shine),
                        vectorText(MaterialBinding::unfinishedSpecular(&material), "")));
    }
    const InMemoryPreferences preferences;
    const MaterialSubject     coloured{.componentKind = ComponentKind::BODY_TUBE,
                                       .figureColor   = Color{10, 20, 30, 40},
                                       .motor         = false};
    lines.push_back("figureSource BodyTube color=10,20,30,40 -> " +
                    colorOrNull(MaterialBinding::figureSourceColor(coloured, preferences)));
    for (const ComponentKind kind : kAllComponentKinds)
    {
        const std::unique_ptr<RocketComponent> component = newComponent(kind);
        lines.push_back(std::format("figureSource {} -> {}", className(kind),
                                    colorOrNull(MaterialBinding::figureSourceColor(
                                        MaterialSubject::ofComponent(*component), preferences))));
    }
    lines.push_back("figureSource null -> " + colorOrNull(MaterialBinding::figureSourceColor(
                                                  MaterialSubject{}, preferences)));
    return lines;
}

/// The motors' section as Java computes it: the policy reads the mount (OpenRocket bug 116).
[[nodiscard]] Lines javaMotorLines()
{
    const Material3D estes = Material3DFactory::createFrom(motorOf("Estes"), probeLoads);
    Lines            lines;
    for (const ComponentKind mountKind :
         {ComponentKind::BODY_TUBE, ComponentKind::INNER_TUBE, ComponentKind::TRANSITION})
    {
        const std::unique_ptr<RocketComponent> mount = newComponent(mountKind);
        // Java's rule: the mount as if the motor were the mount itself.
        const MaterialSubject asMount = MaterialSubject::ofComponent(*mount);
        for (const RenderMode mode : kModes)
        {
            RenderingConfiguration config;
            configure(config, mode, 0.1F);
            lines.push_back(std::format(
                "motor in {} {} -> opacity={} figure={} unfinishedMaterial={}",
                className(mountKind), modeName(mode),
                floatHex(TransparencyPolicy::getEffectiveOpacity(asMount, estes, config)),
                mode == RenderMode::XRAY &&
                    TransparencyPolicy::isFigureTransparentComponent(asMount),
                mode == RenderMode::UNFINISHED
                    ? describe(Material3DFactory::createDefaultFrom(*mount, probeLoads))
                    : "-"));
        }
    }
    return lines;
}

// ---- comparing with the transcript

/// The lines of the probe's section @p title (without the "== " line), each without its " # "
/// decimals.
[[nodiscard]] std::vector<std::string_view> probeSection(std::string_view title)
{
    std::vector<std::string_view> lines;
    bool                          inside = false;
    for (const std::string_view line : Test::kFigure3DMaterialModelProbeTranscript)
    {
        if (line.starts_with("== "))
        {
            inside = line.substr(3) == title;
            continue;
        }
        if (inside)
        {
            lines.push_back(line.substr(0, line.find(" # ")));
        }
    }
    return lines;
}

[[nodiscard]] std::vector<std::string> probeSectionTitles()
{
    std::vector<std::string> titles;
    for (const std::string_view line : Test::kFigure3DMaterialModelProbeTranscript)
    {
        if (line.starts_with("== "))
        {
            titles.emplace_back(line.substr(3));
        }
    }
    return titles;
}

/// The distance in ulps between two floats, through the ordered integer mapping of IEEE floats
/// (+0 and -0 are one apart).
[[nodiscard]] std::int64_t floatUlpDistance(float a, float b)
{
    const auto ordered = [](float value) {
        const auto bits = static_cast<std::int64_t>(std::bit_cast<std::uint32_t>(value));
        return (bits & 0x80000000) != 0 ? 0x80000000 - (bits & 0x7fffffff) - 1 : bits + 0x80000000;
    };
    return std::abs(ordered(a) - ordered(b));
}

[[nodiscard]] float floatOfHex(std::string_view hex)
{
    return std::bit_cast<float>(
        static_cast<std::uint32_t>(std::stoul(std::string(hex), nullptr, 16)));
}

[[nodiscard]] std::vector<std::string_view> wordsOf(std::string_view line)
{
    std::vector<std::string_view> words;
    std::size_t                   start = 0;
    while (start <= line.size())
    {
        const std::size_t end = std::min(line.find(' ', start), line.size());
        words.push_back(line.substr(start, end - start));
        start = end + 1;
    }
    return words;
}

/// The largest magnitude of the '^' values of a line's words, at least 1.
[[nodiscard]] float trigonometricScale(const std::vector<std::string_view>& words)
{
    float scale = 1.0F;
    for (const std::string_view word : words)
    {
        if (word.starts_with('^'))
        {
            const float value = floatOfHex(word.substr(1));
            if (std::isfinite(value))
            {
                scale = std::max(scale, std::abs(value));
            }
        }
    }
    return scale;
}

/// Whether two words of a line agree: the same text, or the same marked value within its
/// tolerance ('~' 1 ulp, '^' 1e-6 of @p scale).
[[nodiscard]] bool sameWord(std::string_view expected, std::string_view actual, float scale)
{
    if (expected == actual)
    {
        return true;
    }
    const std::size_t mark = expected.find_first_of("~^");
    if (mark == std::string_view::npos ||
        actual.substr(0, mark + 1) != expected.substr(0, mark + 1))
    {
        return false;
    }
    const float expectedValue = floatOfHex(expected.substr(mark + 1));
    const float actualValue   = floatOfHex(actual.substr(mark + 1));
    if (std::isnan(expectedValue) || std::isnan(actualValue))
    {
        return std::isnan(expectedValue) && std::isnan(actualValue);
    }
    if (expected[mark] == '~')
    {
        return floatUlpDistance(expectedValue, actualValue) <= 1;
    }
    return std::abs(expectedValue - actualValue) <= 1.0e-6F * scale;
}

[[nodiscard]] bool sameLine(std::string_view expected, std::string_view actual)
{
    const std::vector<std::string_view> expectedWords = wordsOf(expected);
    const std::vector<std::string_view> actualWords   = wordsOf(actual);
    if (expectedWords.size() != actualWords.size())
    {
        return false;
    }
    const float scale = trigonometricScale(expectedWords);
    for (std::size_t i = 0; i < expectedWords.size(); ++i)
    {
        if (!sameWord(expectedWords[i], actualWords[i], scale))
        {
            return false;
        }
    }
    return true;
}

void expectSameAsProbe(std::string_view title, const Lines& actual)
{
    const std::vector<std::string_view> expected = probeSection(title);
    ASSERT_FALSE(expected.empty()) << "no section \"" << title << "\" in the probe's transcript";
    ASSERT_EQ(expected.size(), actual.size()) << "section " << title;
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        EXPECT_TRUE(sameLine(expected[i], actual[i]))
            << "line " << i << " of section " << title << "\n  probe:    " << expected[i]
            << "\n  QtRocket: " << actual[i];
    }
}

/// The text after " -> " of the probe's line of section @p title that starts with @p prefix.
[[nodiscard]] std::string probeResult(std::string_view title, std::string_view prefix)
{
    for (const std::string_view line : probeSection(title))
    {
        if (line.starts_with(prefix))
        {
            return std::string{line.substr(line.find(" -> ") + 4)};
        }
    }
    ADD_FAILURE() << "no line \"" << prefix << "\" in section " << title;
    return {};
}

constexpr std::string_view kMotorsSection = "motors (OpenRocket bug 116)";
constexpr std::string_view kCacheSection  = "figure colour cache (OpenRocket bug 117)";

/// QtRocket's motor @p motor (@p material, Estes') in @p mode: its own opacity, no x-ray flag
/// (OpenRocket bug 116), where Java's line shows the mount's.
void expectFixedMotorIn(const MaterialSubject& motor, const Material3D& material, RenderMode mode)
{
    RenderingConfiguration config;
    configure(config, mode, 0.1F);
    const InMemoryPreferences preferences;
    EXPECT_EQ(TransparencyPolicy::getEffectiveOpacity(motor, material, config), 1.0F);
    const MaterialBinding binding =
        MaterialBinding::compute(motor, material, config, preferences, probeLoads);
    EXPECT_FALSE(binding.xrayMode);
    EXPECT_EQ(binding.opacity, 1.0F);
}

/// QtRocket's motor in @p mountKind's "3D Unfinished" material: its own (OpenRocket bug 116), where
/// Java's line shows the mount class's default.
void expectOwnUnfinishedMaterial(const MaterialSubject& motor, const Material3D& material)
{
    RenderingConfiguration config;
    configure(config, RenderMode::UNFINISHED, 0.1F);
    const InMemoryPreferences preferences;
    const MaterialBinding     binding =
        MaterialBinding::compute(motor, material, config, preferences, probeLoads);
    EXPECT_EQ(binding.objectColor, material.getColor());
    EXPECT_EQ((std::optional{MaterialBinding::Texture{
                  .source = TextureSource{.kind = TextureSource::Kind::BUILT_IN,
                                          .name = "/datafiles/textures/motors/estes.jpg"},
                  .wrap   = TextureWrap::REPEAT}}),
              binding.texture);
}

/// QtRocket's motor in @p mountKind in every mode (OpenRocket bug 116).
void expectFixedMotor(ComponentKind mountKind)
{
    SCOPED_TRACE(className(mountKind));
    const Material3D estes = Material3DFactory::createFrom(motorOf("Estes"), probeLoads);
    const std::unique_ptr<RocketComponent> mount = newComponent(mountKind);
    const MaterialSubject                  motor = MaterialSubject::ofMotor(*mount);
    EXPECT_FALSE(TransparencyPolicy::isFigureTransparentComponent(motor));
    expectFixedMotorIn(motor, estes, RenderMode::FINISHED);
    expectFixedMotorIn(motor, estes, RenderMode::UNFINISHED);
    expectFixedMotorIn(motor, estes, RenderMode::XRAY);
    expectOwnUnfinishedMaterial(motor, estes);
}

}  // namespace

TEST(Figure3DMaterialModelProbe, SrgbToLinearAsOpenRocket)
{
    expectSameAsProbe("srgb to linear", srgbToLinearLines());
}

TEST(Figure3DMaterialModelProbe, LinearToSrgbAsOpenRocket)
{
    expectSameAsProbe("linear to srgb", linearToSrgbLines());
}

TEST(Figure3DMaterialModelProbe, TextureTransformsAsOpenRocket)
{
    expectSameAsProbe("texture transform", textureTransformLines());
}

TEST(Figure3DMaterialModelProbe, MaterialsAsOpenRocket)
{
    expectSameAsProbe("material", materialLines());
}

TEST(Figure3DMaterialModelProbe, AppearancesAsOpenRocket)
{
    expectSameAsProbe("appearance", appearanceLines());
}

TEST(Figure3DMaterialModelProbe, DefaultsAsOpenRocket)
{
    expectSameAsProbe("defaults", defaultLines());
}

TEST(Figure3DMaterialModelProbe, DefaultsByKindAsOpenRocket)
{
    expectSameAsProbe("defaults", defaultLinesByKind());
}

TEST(Figure3DMaterialModelProbe, SnapshotsAsOpenRocket)
{
    expectSameAsProbe("snapshots", snapshotLines());
}

TEST(Figure3DMaterialModelProbe, TransparencyAsOpenRocket)
{
    expectSameAsProbe("transparency", transparencyLines());
}

TEST(Figure3DMaterialModelProbe, BinderColoursAsOpenRocket)
{
    expectSameAsProbe("binder", binderLines());
}

// OpenRocket bug 116: Java's lines are its rules applied to the motor's mount; QtRocket's motor
// keeps its own opacity and material in every mode.
TEST(Figure3DMaterialModelProbe, MotorsTakeTheirMountsRulesInOpenRocketOnly)
{
    expectSameAsProbe(kMotorsSection, javaMotorLines());
    EXPECT_EQ(probeResult(kMotorsSection, "motor in BodyTube XRAY").substr(0, 16),
              "opacity=3dcccccd");
    EXPECT_EQ(probeResult(kMotorsSection, "motor in BodyTube UNFINISHED").substr(0, 16),
              "opacity=3e4ccccd");
    expectFixedMotor(ComponentKind::BODY_TUBE);
    expectFixedMotor(ComponentKind::INNER_TUBE);
    expectFixedMotor(ComponentKind::TRANSITION);
}

// OpenRocket bug 117: Java's "3D Figure" keeps the class default colour it read first; QtRocket
// reads the preferences each time.
TEST(Figure3DMaterialModelProbe, FigureColoursFollowThePreferencesInQtRocketOnly)
{
    EXPECT_EQ(probeResult(kCacheSection, "before BodyTube"), "0,0,240,255");
    EXPECT_EQ(probeResult(kCacheSection, "preferences BodyTube"), "10,20,30,255");
    EXPECT_EQ(probeResult(kCacheSection, "after BodyTube"), "0,0,240,255");
    EXPECT_EQ(probeResult(kCacheSection, "preferences NoseCone"), "40,50,60,255");
    EXPECT_EQ(probeResult(kCacheSection, "after NoseCone"), "0,0,240,255");

    InMemoryPreferences   preferences;
    const MaterialSubject bodyTube{
        .componentKind = ComponentKind::BODY_TUBE, .figureColor = std::nullopt, .motor = false};
    const MaterialSubject noseCone{
        .componentKind = ComponentKind::NOSE_CONE, .figureColor = std::nullopt, .motor = false};
    EXPECT_EQ(colorOrNull(MaterialBinding::figureSourceColor(bodyTube, preferences)),
              "0,0,240,255");
    preferences.setDefaultColor("BodyTube", Color{10, 20, 30});
    EXPECT_EQ(colorOrNull(MaterialBinding::figureSourceColor(bodyTube, preferences)),
              "10,20,30,255");
    EXPECT_EQ(colorOrNull(MaterialBinding::figureSourceColor(noseCone, preferences)),
              "0,0,240,255");
    preferences.setDefaultColor("SymmetricComponent", Color{40, 50, 60});
    EXPECT_EQ(colorOrNull(MaterialBinding::figureSourceColor(noseCone, preferences)),
              "40,50,60,255");
}

TEST(Figure3DMaterialModelProbe, TranscriptHasExactlyTheseSections)
{
    const std::vector<std::string> expected{"srgb to linear",
                                            "linear to srgb",
                                            "texture transform",
                                            "material",
                                            "appearance",
                                            "defaults",
                                            "snapshots",
                                            "transparency",
                                            "binder",
                                            std::string{kMotorsSection},
                                            std::string{kCacheSection}};
    EXPECT_EQ(expected, probeSectionTitles());
}

}  // namespace QtRocket
