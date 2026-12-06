#include "QtRocket/figure3d/CapturedAppearance.h"

#include <optional>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/DefaultAppearance.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"

// CapturedAppearance: what Material3DFactory reads of a component's own Appearance or of a
// DefaultAppearance, as values, with the kind of the texture's image.

namespace QtRocket
{
namespace
{

// A component's own appearance: its paint, shine and flag, its decal's placement and image, a
// DOCUMENT_IMAGE.
TEST(CapturedAppearance, OfAComponentsAppearance)
{
    const Appearance appearance(
        Color{10, 20, 30, 40}, 0.25,
        Decal(Coordinate(0.1, 0.2), Coordinate(0.3, 0.4), Coordinate(2.0, 3.0), 0.5, "decals/a.png",
              Decal::EdgeMode::MIRROR),
        true);
    const CapturedAppearance captured = CapturedAppearance::of(appearance);
    EXPECT_EQ((Color{10, 20, 30, 40}), captured.paint);
    EXPECT_EQ(0.25, captured.shine);
    EXPECT_TRUE(captured.opacityAffectsTexture);
    EXPECT_EQ((std::optional{CapturedAppearance::Texture{
                  .source   = TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE,
                                            .name = "decals/a.png"},
                  .offset   = Coordinate(0.1, 0.2),
                  .center   = Coordinate(0.3, 0.4),
                  .scale    = Coordinate(2.0, 3.0),
                  .rotation = 0.5,
                  .edgeMode = Decal::EdgeMode::MIRROR}}),
              captured.texture);
    EXPECT_FALSE(CapturedAppearance::of(Appearance(Color{1, 2, 3}, 0.5)).texture.has_value());
}

// A default: its paint and shine, the flag false, its built-in texture a BUILT_IN image placed as
// Java's simple(): offset and centre 0, scale 1, no rotation, REPEAT.
TEST(CapturedAppearance, OfADefault)
{
    const CapturedAppearance captured =
        CapturedAppearance::of(DefaultAppearance::of(ComponentKind::BODY_TUBE));
    EXPECT_EQ((Color{212, 185, 145}), captured.paint);
    EXPECT_EQ(static_cast<double>(0.3F), captured.shine);
    EXPECT_FALSE(captured.opacityAffectsTexture);
    EXPECT_EQ((std::optional{CapturedAppearance::Texture{
                  .source   = TextureSource{.kind = TextureSource::Kind::BUILT_IN,
                                            .name = "/datafiles/textures/spiral-wound-alpha.png"},
                  .offset   = Coordinate(0.0, 0.0),
                  .center   = Coordinate(0.0, 0.0),
                  .scale    = Coordinate(1.0, 1.0),
                  .rotation = 0.0,
                  .edgeMode = Decal::EdgeMode::REPEAT}}),
              captured.texture);
    EXPECT_FALSE(CapturedAppearance::of(DefaultAppearance::of(ComponentKind::NOSE_CONE))
                     .texture.has_value());
}

}  // namespace
}  // namespace QtRocket
