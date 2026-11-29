// The textures of the Appearance tab's Create texture (util/TextureCreationService, OpenRocket's
// TextureCreationService): the ports of OpenRocket's TextureCreationServiceTest (swing
// gui/util/TextureCreationServiceTest.java, its 8 methods), and Java's values from the probe
// tools/openrocket-probes/texture-creation: the sizes for components of every supported class
// ("== dimensions"), the refusals' messages ("== refusals"), the outline of a fin whose edges are
// all on the image's border ("== outlines"), TextureCreationDialog's slugs and default file names
// ("== slugs", "== default file names") and a texture written and read back ("== written").
// These images are QtRocket's own and hold no text: they may be checked by pixel (the
// orchestrator's decision O-M5-15), with exact sizes and Java's relations only (Qt's rasterizer is
// not Java's: the outline's pixels at its edges differ a little).

#include "QtRocket/gui/util/TextureCreationService.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QRgb>
#include <QSize>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "TestTempDir.h"

namespace QtRocket::Gui
{

namespace
{

using TextureCreationServiceTest = Gui::Test::GuiTest;
using Texture                    = TextureCreationService::TextureGenerationResult;
using Options                    = TextureCreationService::Options;

/// The JUnit test's DPI and SCALE.
constexpr double kDpi   = 300.0;
constexpr double kScale = kDpi / 0.0254;

/// The texture of @p component (see TextureCreationService::generateTextureImage()); an empty
/// result with a test failure when it is refused.
[[nodiscard]] Texture textureOf(const RocketComponent& component, bool inside, double dpi,
                                const Options& options = Options{})
{
    Result<Texture> texture =
        TextureCreationService::generateTextureImage(component, inside, dpi, options);
    if (!texture.has_value())
    {
        ADD_FAILURE() << "refused: " << texture.error().message;
        return {};
    }
    return std::move(*texture);
}

/// The refusal's message of @p component's texture; empty with a test failure when it is made.
[[nodiscard]] std::string refusalOf(const RocketComponent& component, bool inside, double dpi)
{
    const Result<Texture> texture =
        TextureCreationService::generateTextureImage(component, inside, dpi);
    if (texture.has_value())
    {
        ADD_FAILURE() << "made a texture of " << texture->image.width() << " x "
                      << texture->image.height();
        return {};
    }
    return texture.error().message;
}

/// The JUnit test's fin set (its four tests make the same one).
[[nodiscard]] TrapezoidFinSet junitFinSet()
{
    TrapezoidFinSet finSet;
    finSet.setHeight(0.15);
    finSet.setRootChord(0.2);
    finSet.setTipChord(0.12);
    finSet.setSweep(0.05);
    return finSet;
}

/// Java's (pixel >>> 24) != 0.
[[nodiscard]] bool isOpaque(QRgb pixel) noexcept
{
    return qAlpha(pixel) != 0;
}

/// The JUnit test's hasOpaquePixels().
[[nodiscard]] bool hasOpaquePixels(const QImage& image)
{
    for (int x = 0; x < image.width(); ++x)
    {
        for (int y = 0; y < image.height(); ++y)
        {
            if (isOpaque(image.pixel(x, y)))
            {
                return true;
            }
        }
    }
    return false;
}

/// The JUnit test's countOpaquePixels().
[[nodiscard]] int countOpaquePixels(const QImage& image)
{
    int count = 0;
    for (int x = 0; x < image.width(); ++x)
    {
        for (int y = 0; y < image.height(); ++y)
        {
            count += isOpaque(image.pixel(x, y)) ? 1 : 0;
        }
    }
    return count;
}

/// The JUnit test's isHorizontallyMirror().
[[nodiscard]] bool isHorizontallyMirror(const QImage& original, const QImage& mirrored)
{
    if (original.size() != mirrored.size())
    {
        return false;
    }
    const int width = original.width();
    for (int x = 0; x < width; ++x)
    {
        for (int y = 0; y < original.height(); ++y)
        {
            if (original.pixel(x, y) != mirrored.pixel(width - 1 - x, y))
            {
                return false;
            }
        }
    }
    return true;
}

/// The JUnit test's findFirstOpaquePixelColor(): in Java's order (column by column).
[[nodiscard]] QRgb findFirstOpaquePixelColor(const QImage& image)
{
    for (int x = 0; x < image.width(); ++x)
    {
        for (int y = 0; y < image.height(); ++y)
        {
            if (const QRgb pixel = image.pixel(x, y); isOpaque(pixel))
            {
                return pixel;
            }
        }
    }
    return 0;
}

/// Java's (int) Math.round(metres * SCALE).
[[nodiscard]] int pixelsOf(double metres, double scale)
{
    return static_cast<int>(MathUtil::javaRound(metres * scale));
}

// ------------------------------------------------------------------ the ports of the JUnit test

TEST_F(TextureCreationServiceTest, GeneratesExpectedDimensionsForBodyTubeOutsideSurface)
{
    // Port of TextureCreationServiceTest.generatesExpectedDimensionsForBodyTubeOutsideSurface.
    BodyTube tube;
    tube.setLength(0.5);
    tube.setOuterRadius(0.05);

    const Texture result = textureOf(tube, false, kDpi);
    const QImage& image  = result.image;

    const double circumference  = 2 * std::numbers::pi * 0.05;
    const int    expectedWidth  = pixelsOf(circumference, kScale);
    const int    expectedHeight = pixelsOf(0.5, kScale);

    EXPECT_EQ(image.width(), expectedWidth);
    EXPECT_EQ(image.height(), expectedHeight);
    // The probe: 3711 x 5906 px, 0.3141592653589793 x 0.5 m.
    EXPECT_EQ(image.size(), QSize(3711, 5906));
    EXPECT_EQ(result.widthMeters, 0.3141592653589793);
    EXPECT_EQ(result.heightMeters, 0.5);
    EXPECT_EQ(result.dpi, kDpi);
    EXPECT_EQ(image.format(), QImage::Format_ARGB32);
}

TEST_F(TextureCreationServiceTest, UsesInnerRadiusForInsideSurface)
{
    // Port of TextureCreationServiceTest.usesInnerRadiusForInsideSurface.
    BodyTube tube;
    tube.setLength(0.4);
    tube.setOuterRadius(0.06);
    tube.setThickness(0.005);

    const Texture result = textureOf(tube, true, kDpi);
    const QImage& image  = result.image;

    const double innerRadius    = 0.06 - 0.005;
    const int    expectedWidth  = pixelsOf(2 * std::numbers::pi * innerRadius, kScale);
    const int    expectedHeight = pixelsOf(0.4, kScale);

    EXPECT_EQ(image.width(), expectedWidth);
    EXPECT_EQ(image.height(), expectedHeight);
    // The probe: 4082 x 4724 px.
    EXPECT_EQ(image.size(), QSize(4082, 4724));
}

/// The bounding box of @p finSet's points, as the JUnit test finds it: its size in pixels at the
/// test's SCALE.
[[nodiscard]] QSize finBoundingBoxPixels(const TrapezoidFinSet& finSet)
{
    double minX = std::numeric_limits<double>::infinity();
    double maxX = -std::numeric_limits<double>::infinity();
    double minY = std::numeric_limits<double>::infinity();
    double maxY = -std::numeric_limits<double>::infinity();
    for (const Coordinate& point : finSet.getFinPoints())
    {
        minX = MathUtil::javaMin(minX, point.x);
        maxX = MathUtil::javaMax(maxX, point.x);
        minY = MathUtil::javaMin(minY, point.y);
        maxY = MathUtil::javaMax(maxY, point.y);
    }
    return {pixelsOf(maxX - minX, kScale), pixelsOf(maxY - minY, kScale)};
}

TEST_F(TextureCreationServiceTest, DrawsOutlineForFinSet)
{
    // Port of TextureCreationServiceTest.drawsOutlineForFinSet.
    const TrapezoidFinSet finSet = junitFinSet();

    const Texture result = textureOf(finSet, false, kDpi);

    const QSize expected = finBoundingBoxPixels(finSet);
    EXPECT_EQ(result.image.width(), expected.width());
    EXPECT_EQ(result.image.height(), expected.height());
    // The probe: 2362 x 1772 px.
    EXPECT_EQ(result.image.size(), QSize(2362, 1772));

    EXPECT_TRUE(hasOpaquePixels(result.image))
        << "Outline should place opaque pixels into the image";
}

TEST_F(TextureCreationServiceTest, SkipsOutlineWhenDisabled)
{
    // Port of TextureCreationServiceTest.skipsOutlineWhenDisabled.
    const TrapezoidFinSet finSet = junitFinSet();

    const Texture result = textureOf(finSet, false, kDpi, {.drawFinOutline = false});

    EXPECT_FALSE(hasOpaquePixels(result.image)) << "Outline should be omitted when disabled";
}

TEST_F(TextureCreationServiceTest, RespectsCustomOutlineWidth)
{
    // Port of TextureCreationServiceTest.respectsCustomOutlineWidth.
    const TrapezoidFinSet finSet = junitFinSet();

    const Texture thin  = textureOf(finSet, false, kDpi, {.outlineWidthPx = 1.0F});
    const Texture thick = textureOf(finSet, false, kDpi, {.outlineWidthPx = 5.0F});

    EXPECT_TRUE(hasOpaquePixels(thin.image));
    EXPECT_TRUE(hasOpaquePixels(thick.image));
    EXPECT_GT(countOpaquePixels(thick.image), countOpaquePixels(thin.image))
        << "Thicker outlines should cover more pixels";
}

TEST_F(TextureCreationServiceTest, MirrorsFinTextureWhenRequested)
{
    // Port of TextureCreationServiceTest.mirrorsFinTextureWhenRequested.
    const TrapezoidFinSet finSet = junitFinSet();

    const Texture normal =
        textureOf(finSet, false, kDpi, {.outlineWidthPx = 2.0F, .mirror = false});
    const Texture mirrored =
        textureOf(finSet, false, kDpi, {.outlineWidthPx = 2.0F, .mirror = true});

    EXPECT_TRUE(hasOpaquePixels(normal.image));
    EXPECT_TRUE(hasOpaquePixels(mirrored.image));
    EXPECT_TRUE(isHorizontallyMirror(normal.image, mirrored.image))
        << "Mirrored texture should be a vertical reflection of the original";
    // The probe: and the fin is no mirror of itself.
    EXPECT_FALSE(isHorizontallyMirror(normal.image, normal.image));
}

TEST_F(TextureCreationServiceTest, AppliesCustomOutlineColor)
{
    // Port of TextureCreationServiceTest.appliesCustomOutlineColor.
    const TrapezoidFinSet finSet = junitFinSet();

    const QColor  outlineColor(120, 10, 180, 255);
    const Texture colored =
        textureOf(finSet, false, kDpi,
                  {.outlineWidthPx = 2.0F, .mirror = false, .outlineColor = outlineColor});

    const QRgb observed = findFirstOpaquePixelColor(colored.image);
    EXPECT_EQ(observed, outlineColor.rgba()) << "Outline color should match the requested color";
}

TEST_F(TextureCreationServiceTest, RejectsUnsupportedComponentTypes)
{
    // Port of TextureCreationServiceTest.rejectsUnsupportedComponentTypes.
    const Parachute parachute;

    EXPECT_FALSE(TextureCreationService::generateTextureImage(parachute, false, kDpi).has_value());
    // The probe's message.
    EXPECT_EQ(refusalOf(parachute, false, kDpi),
              "Component type Parachute is not supported for automatic texture creation.");
}

// ------------------------------------------------------------------- Java's values (the probe)

/// A component the probe's "== dimensions" makes, with Java's texture size.
struct DimensionCase
{
    std::string                                       label;
    std::function<std::unique_ptr<RocketComponent>()> make;
    bool                                              inside = false;
    double                                            dpi    = 0.0;
    QSize                                             pixels;
};

[[nodiscard]] std::unique_ptr<RocketComponent> smallBodyTube()
{
    auto tube = std::make_unique<BodyTube>();
    tube->setLength(0.3);
    tube->setOuterRadius(0.0124);
    tube->setThickness(0.0005);
    return tube;
}

[[nodiscard]] std::unique_ptr<RocketComponent> ogiveNoseCone(bool filled)
{
    auto nose = std::make_unique<NoseCone>();
    nose->setShapeType(TransitionShape::OGIVE);
    nose->setLength(0.15);
    nose->setAftRadiusAutomatic(false);
    nose->setAftRadius(0.025);
    nose->setThickness(0.002);
    nose->setFilled(filled);
    return nose;
}

[[nodiscard]] std::unique_ptr<RocketComponent> transitionOf(TransitionShape shape, double parameter,
                                                            double length, double fore, double aft)
{
    auto transition = std::make_unique<Transition>();
    transition->setShapeType(shape);
    transition->setShapeParameter(parameter);
    transition->setLength(length);
    transition->setForeRadiusAutomatic(false);
    transition->setAftRadiusAutomatic(false);
    transition->setForeRadius(fore);
    transition->setAftRadius(aft);
    transition->setThickness(0.003);
    return transition;
}

[[nodiscard]] std::unique_ptr<RocketComponent> innerTube()
{
    auto tube = std::make_unique<InnerTube>();
    tube->setLength(0.07);
    tube->setOuterRadius(0.012);
    tube->setThickness(0.0005);
    return tube;
}

[[nodiscard]] std::unique_ptr<RocketComponent> tubeCoupler()
{
    auto coupler = std::make_unique<TubeCoupler>();
    coupler->setLength(0.06);
    coupler->setOuterRadiusAutomatic(false);
    coupler->setOuterRadius(0.024);
    coupler->setThickness(0.001);
    return coupler;
}

[[nodiscard]] std::unique_ptr<RocketComponent> freeformOf(const std::vector<Coordinate>& points)
{
    auto fins = std::make_unique<FreeformFinSet>();
    fins->setPoints(points);
    return fins;
}

/// A row of dimensionCases().
[[nodiscard]] DimensionCase caseOf(std::string                                       label,
                                   std::function<std::unique_ptr<RocketComponent>()> make,
                                   bool inside, double dpi, QSize pixels)
{
    return {.label  = std::move(label),
            .make   = std::move(make),
            .inside = inside,
            .dpi    = dpi,
            .pixels = pixels};
}

[[nodiscard]] std::vector<DimensionCase> dimensionCases()
{
    const auto junit = [] { return std::make_unique<TrapezoidFinSet>(junitFinSet()); };
    return {
        caseOf("small body tube outside at 10", smallBodyTube, false, 10, {31, 118}),
        caseOf("small body tube inside at 10", smallBodyTube, true, 10, {29, 118}),
        caseOf("small body tube outside at 72", smallBodyTube, false, 72, {221, 850}),
        caseOf("small body tube inside at 72", smallBodyTube, true, 72, {212, 850}),
        caseOf("small body tube outside at 96", smallBodyTube, false, 96, {294, 1134}),
        caseOf("small body tube inside at 96", smallBodyTube, true, 96, {283, 1134}),
        caseOf("small body tube outside at 150", smallBodyTube, false, 150, {460, 1772}),
        caseOf("small body tube inside at 150", smallBodyTube, true, 150, {442, 1772}),
        caseOf("small body tube outside at 15.5", smallBodyTube, false, 15.5, {48, 183}),
        caseOf("ogive nose cone outside", [] { return ogiveNoseCone(false); }, false, 100,
               {618, 591}),
        caseOf("ogive nose cone inside", [] { return ogiveNoseCone(false); }, true, 100,
               {569, 591}),
        // Java's inner radius of a filled transition is still its radius less its thickness.
        caseOf("filled ogive nose cone inside", [] { return ogiveNoseCone(true); }, true, 100,
               {569, 591}),
        caseOf("conical transition outside",
               [] { return transitionOf(TransitionShape::CONICAL, 0.0, 0.06, 0.03, 0.02); }, false,
               200, {1484, 472}),
        caseOf("conical transition inside",
               [] { return transitionOf(TransitionShape::CONICAL, 0.0, 0.06, 0.03, 0.02); }, true,
               200, {1336, 472}),
        caseOf("Haack transition outside",
               [] { return transitionOf(TransitionShape::HAACK, 0.333, 0.08, 0.015, 0.035); },
               false, 300, {2597, 945}),
        caseOf("inner tube outside", innerTube, false, 300, {891, 827}),
        caseOf("inner tube inside (the outer radius)", innerTube, true, 300, {891, 827}),
        caseOf("tube coupler outside", tubeCoupler, false, 120, {712, 283}),
        caseOf("tube coupler inside (the outer radius)", tubeCoupler, true, 120, {712, 283}),
        caseOf("the JUnit fin set's inside", junit, true, 300, {2362, 1772}),
        caseOf("a trapezoid fin set without a tip chord",
               [] { return std::make_unique<TrapezoidFinSet>(3, 0.07, 0.0, 0.07, 0.05); }, false,
               300, {827, 591}),
        caseOf("an elliptical fin set",
               [] {
                   auto fins = std::make_unique<EllipticalFinSet>();
                   fins->setLength(0.08);
                   fins->setHeight(0.05);
                   return fins;
               },
               false, 300, {945, 591}),
        caseOf("a freeform fin set",
               [] {
                   return freeformOf({Coordinate{0, 0}, Coordinate{0.03, 0.06},
                                      Coordinate{0.09, 0.06}, Coordinate{0.12, 0}});
               },
               false, 250, {1181, 591}),
        caseOf("a swept freeform fin set",
               [] {
                   return freeformOf({Coordinate{0, 0}, Coordinate{0.08, 0.05},
                                      Coordinate{0.1, 0.05}, Coordinate{0.06, 0}});
               },
               false, 250, {984, 492}),
    };
}

/// The cases of dimensionCases() whose texture is not Java's size.
[[nodiscard]] std::string dimensionDifferences()
{
    std::string differences;
    for (const DimensionCase& entry : dimensionCases())
    {
        const std::unique_ptr<RocketComponent> component = entry.make();
        const Texture texture = textureOf(*component, entry.inside, entry.dpi);
        if (texture.image.size() != entry.pixels)
        {
            differences += entry.label + ": " + std::to_string(texture.image.width()) + " x " +
                           std::to_string(texture.image.height()) + "\n";
        }
    }
    return differences;
}

TEST_F(TextureCreationServiceTest, TheSizesAreJavasForEverySupportedClass)
{
    EXPECT_EQ(dimensionDifferences(), "");
}

TEST_F(TextureCreationServiceTest, ACantedFinSetsTextureCoversItsRootPoints)
{
    // The probe's fin set on a body tube, canted by 0.1 rad: its first and last points are on the
    // root, below the fin's frame (y -0.0026698849049924603), and the texture covers them.
    Rocket      rocket;
    AxialStage& stage = rocket.addChild(std::make_unique<AxialStage>());
    BodyTube&   body  = stage.addChild(std::make_unique<BodyTube>());
    body.setLength(0.3);
    body.setOuterRadius(0.02);
    TrapezoidFinSet& fins = body.addChild(std::make_unique<TrapezoidFinSet>(junitFinSet()));
    fins.setCantAngle(0.1);

    const Texture texture = textureOf(fins, false, kDpi);
    EXPECT_EQ(texture.image.size(), QSize(2362, 1803));
    EXPECT_NEAR(texture.widthMeters, 0.20000000000000012, 1e-15);
    EXPECT_NEAR(texture.heightMeters, 0.15266988490499245, 1e-12);
}

TEST_F(TextureCreationServiceTest, TheRefusalsAreJavas)
{
    BodyTube tube;
    tube.setLength(0.5);
    tube.setOuterRadius(0.05);
    EXPECT_EQ(refusalOf(tube, false, 0.0), "DPI must be larger than zero.");
    EXPECT_EQ(refusalOf(tube, false, -10.0), "DPI must be larger than zero.");
    // A deviation: Java goes on with a resolution that is not a number.
    EXPECT_EQ(refusalOf(tube, false, std::numeric_limits<double>::quiet_NaN()),
              "DPI must be larger than zero.");

    BodyTube zeroLength;
    zeroLength.setLength(0.0);
    zeroLength.setOuterRadius(0.05);
    EXPECT_EQ(refusalOf(zeroLength, false, kDpi),
              "Component length must be greater than zero to create a texture.");
    BodyTube zeroRadius;
    zeroRadius.setLength(0.3);
    zeroRadius.setOuterRadius(0.0);
    EXPECT_EQ(refusalOf(zeroRadius, false, kDpi),
              "Component radius must be greater than zero to create a texture.");
    BodyTube filled;
    filled.setLength(0.3);
    filled.setOuterRadius(0.02);
    filled.setFilled(true);
    EXPECT_EQ(refusalOf(filled, true, kDpi),
              "Component radius must be greater than zero to create a texture.");
    EXPECT_EQ(textureOf(filled, false, kDpi).image.size(), QSize(1484, 3543));

    InnerTube zeroInner;
    zeroInner.setLength(0.0);
    zeroInner.setOuterRadius(0.01);
    EXPECT_EQ(refusalOf(zeroInner, false, kDpi),
              "Component length must be greater than zero to create a texture.");
    InnerTube zeroInnerRadius;
    zeroInnerRadius.setLength(0.05);
    zeroInnerRadius.setOuterRadius(0.0);
    EXPECT_EQ(refusalOf(zeroInnerRadius, false, kDpi),
              "Component outer radius must be greater than zero to create a texture.");

    const TrapezoidFinSet flat(3, 0.05, 0.03, 0.01, 0.0);
    EXPECT_EQ(refusalOf(flat, false, kDpi), "Fin geometry has zero extent, cannot create texture.");

    EXPECT_EQ(refusalOf(LaunchLug(), false, kDpi),
              "Component type LaunchLug is not supported for automatic texture creation.");
    EXPECT_EQ(refusalOf(MassComponent(), false, kDpi),
              "Component type MassComponent is not supported for automatic texture creation.");
    EXPECT_EQ(refusalOf(TubeFinSet(), false, kDpi),
              "Component type TubeFinSet is not supported for automatic texture creation.");
}

TEST_F(TextureCreationServiceTest, ATextureBeyondTheBoundIsRefused)
{
    // QtRocket's bound (a deviation): 2000 DPI over a body tube of 1 m by 0.1 m would be
    // 49474 x 78740 pixels, 15.6 GB in Java.
    BodyTube tube;
    tube.setLength(1.0);
    tube.setOuterRadius(0.1);
    const double scale  = 2000.0 / 0.0254;
    const int    width  = pixelsOf(2 * std::numbers::pi * 0.1, scale);
    const int    height = pixelsOf(1.0, scale);
    EXPECT_EQ(refusalOf(tube, false, 2000.0),
              "The texture would be " + std::to_string(width) + " x " + std::to_string(height) +
                  " pixels. QtRocket makes textures of at most 67108864 pixels: choose a lower "
                  "resolution.");
    EXPECT_EQ(TextureCreationService::kMaxPixels, std::int64_t{67108864});
}

TEST_F(TextureCreationServiceTest, OnlyAFinSetHasAnOutline)
{
    // The probe: a width of 0 draws none, a body tube asked for one has none, and a rectangular
    // fin's outline lies outside the image (its outer half; the inner one is cleared).
    const TrapezoidFinSet finSet = junitFinSet();
    EXPECT_FALSE(hasOpaquePixels(textureOf(finSet, false, kDpi, {.outlineWidthPx = 0.0F}).image));
    BodyTube tube;
    tube.setLength(0.1);
    tube.setOuterRadius(0.01);
    EXPECT_FALSE(hasOpaquePixels(textureOf(tube, false, kDpi, {.outlineWidthPx = 5.0F}).image));
    const TrapezoidFinSet rectangle(3, 0.08, 0.08, 0.0, 0.05);
    const Texture         rectangular = textureOf(rectangle, false, kDpi, {.outlineWidthPx = 3.0F});
    EXPECT_EQ(rectangular.image.size(), QSize(945, 591));
    EXPECT_FALSE(hasOpaquePixels(rectangular.image));
    // The automatic width (max(1, scale * 0.0005) px, 5.9 at 300 DPI) is wider than 5 px; and a
    // null colour is Java's black at alpha 200.
    EXPECT_GT(countOpaquePixels(textureOf(finSet, false, kDpi).image),
              countOpaquePixels(textureOf(finSet, false, kDpi, {.outlineWidthPx = 5.0F}).image));
    EXPECT_EQ(findFirstOpaquePixelColor(textureOf(finSet, false, kDpi).image), qRgba(0, 0, 0, 200));
    EXPECT_EQ(TextureCreationService::defaultOutlineColor(), QColor(0, 0, 0, 200));
}

TEST_F(TextureCreationServiceTest, TheSupportedClassesAreJavas)
{
    // The probe's isComponentSupported().
    std::string supported;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (TextureCreationService::isComponentSupported(kind))
        {
            supported += std::string(className(kind)) + ' ';
        }
    }
    EXPECT_EQ(supported,
              "BodyTube Transition NoseCone TrapezoidFinSet EllipticalFinSet FreeformFinSet "
              "InnerTube TubeCoupler ");
}

TEST_F(TextureCreationServiceTest, ATextureIsWrittenAsAPngIntoMissingDirectories)
{
    // The probe's "== written": 236 x 177 px at 30 DPI, with alpha, every opaque pixel read back.
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = directory.path() / "OR_texture_x" / "sub" / "fins.png";
    const Texture texture = textureOf(junitFinSet(), false, 30.0, {.outlineWidthPx = 2.0F});
    ASSERT_TRUE(TextureCreationService::writeTexture(file, texture).has_value());
    const Gui::Test::ImageReadback read = Gui::Test::readImageFile(file);
    EXPECT_TRUE(read.valid);
    EXPECT_EQ(read.format, QByteArrayLiteral("png"));
    EXPECT_EQ(read.size, QSize(236, 177));
    EXPECT_TRUE(read.image.hasAlphaChannel());
    EXPECT_EQ(countOpaquePixels(read.image.convertToFormat(QImage::Format_ARGB32)),
              countOpaquePixels(texture.image));
}

TEST_F(TextureCreationServiceTest, AWriteIntoAFileThatIsADirectoryFails)
{
    const QtRocket::Test::TempDir directory;
    std::filesystem::create_directories(directory.path() / "taken.png");
    const Result<void> written = TextureCreationService::writeTexture(
        directory.path() / "taken.png", textureOf(junitFinSet(), false, 10.0));
    ASSERT_FALSE(written.has_value());
    EXPECT_EQ(written.error().code, ErrorCode::IO);
    EXPECT_FALSE(written.error().message.empty());
}

// ------------------------------------------------------------------ TextureCreationDialog's names

/// The names of the probe's "== slugs" whose slug is not Java's.
[[nodiscard]] std::string slugDifferences()
{
    const std::vector<std::pair<QString, QString>> cases{
        {QStringLiteral("Body tube"), QStringLiteral("body-tube")},
        {QStringLiteral("Nose cone"), QStringLiteral("nose-cone")},
        {QStringLiteral("Trapezoidal fin set"), QStringLiteral("trapezoidal-fin-set")},
        {QStringLiteral("  Leading and trailing  "), QStringLiteral("leading-and-trailing")},
        {QStringLiteral("--Dashes--"), QStringLiteral("dashes")},
        {QStringLiteral("fin_set#2 (left)"), QStringLiteral("fin-set-2-left")},
        {QStringLiteral("A.B.C"), QStringLiteral("a-b-c")},
        {QStringLiteral("UPPER lower 123"), QStringLiteral("upper-lower-123")},
        {QStringLiteral("\u00dcn\u00efc\u00f6d\u00e9 F\u00efn"), QStringLiteral("unicode-fin")},
        {QStringLiteral("Stra\u00dfe"), QStringLiteral("stra-e")},
        {QStringLiteral("\u00c5NGSTR\u00d6M"), QStringLiteral("angstrom")},
        {QStringLiteral("\u212a\u212b"), QStringLiteral("ka")},
        {QStringLiteral("\u0130stanbul"), QStringLiteral("istanbul")},
        {QStringLiteral("\ufb01n"), QStringLiteral("n")},
        {QStringLiteral("\uff21\uff22"), QString()},
        {QStringLiteral("\u65e5\u672c\u8a9e"), QString()},
        {QStringLiteral("\u65e5\u672c\u8a9e 2"), QStringLiteral("2")},
        {QStringLiteral("\u00e6\u00f8"), QString()},
        {QStringLiteral("\u00c7a\u00e7\u00e3o"), QStringLiteral("cacao")},
        {QStringLiteral("e\u0301\u0302"), QStringLiteral("e")},
        {QStringLiteral("\u1e9e"), QString()},
        {QStringLiteral("\u0391\u03b2\u03b3"), QString()},
        {QStringLiteral("Tab\tand\nnewline"), QStringLiteral("tab-and-newline")},
        {QString(), QString()},
        {QStringLiteral(" "), QString()},
        {QStringLiteral("-"), QString()},
        {QStringLiteral("\U0001f680 rocket \U0001f680"), QStringLiteral("rocket")},
    };
    std::string differences;
    for (const auto& [name, expected] : cases)
    {
        if (const QString slug = TextureCreationService::slugifyFileName(name); slug != expected)
        {
            differences += QtStrings::toUtf8(name) + " -> " + QtStrings::toUtf8(slug) + "\n";
        }
    }
    return differences;
}

TEST_F(TextureCreationServiceTest, TheSlugsAreJavas)
{
    EXPECT_EQ(slugDifferences(), "");
}

/// The default file name of a body tube named @p name.
[[nodiscard]] QString defaultFileNameOfTubeNamed(const std::string& name)
{
    BodyTube tube;
    tube.setName(name);
    return TextureCreationService::defaultFileName(tube);
}

TEST_F(TextureCreationServiceTest, TheDefaultFileNamesAreJavas)
{
    // The probe's "== default file names": the slug of the name, of the component name for a
    // name that trims to nothing, "texture" for an empty slug.
    EXPECT_EQ(TextureCreationService::defaultFileName(BodyTube()), QStringLiteral("body-tube"));
    EXPECT_EQ(TextureCreationService::defaultFileName(NoseCone()), QStringLiteral("nose-cone"));
    EXPECT_EQ(TextureCreationService::defaultFileName(Transition()), QStringLiteral("transition"));
    EXPECT_EQ(TextureCreationService::defaultFileName(InnerTube()), QStringLiteral("inner-tube"));
    EXPECT_EQ(TextureCreationService::defaultFileName(TubeCoupler()),
              QStringLiteral("tube-coupler"));
    EXPECT_EQ(TextureCreationService::defaultFileName(TrapezoidFinSet()),
              QStringLiteral("trapezoidal-fin-set"));
    EXPECT_EQ(TextureCreationService::defaultFileName(EllipticalFinSet()),
              QStringLiteral("elliptical-fin-set"));
    EXPECT_EQ(TextureCreationService::defaultFileName(FreeformFinSet()),
              QStringLiteral("freeform-fin-set"));
    EXPECT_EQ(defaultFileNameOfTubeNamed("My Tube!"), QStringLiteral("my-tube"));
    EXPECT_EQ(defaultFileNameOfTubeNamed(QtStrings::toUtf8(QStringLiteral("\u65e5\u672c\u8a9e"))),
              QStringLiteral("texture"));
    EXPECT_EQ(defaultFileNameOfTubeNamed("\x01"), QStringLiteral("body-tube"));
    EXPECT_EQ(defaultFileNameOfTubeNamed("  "), QStringLiteral("body-tube"));
    EXPECT_EQ(defaultFileNameOfTubeNamed(QtStrings::toUtf8(QStringLiteral("\u00c9tage 1"))),
              QStringLiteral("etage-1"));
}

}  // namespace

}  // namespace QtRocket::Gui
