#include "QtRocket/gui/figure3d/BuiltinTextures.h"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/figure3d/TextureImage.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/rocket/DefaultAppearance.h"
#include "QtRocket/util/Error.h"
#include "TextureTestSupport.h"

// OpenRocket's built-in textures as Qt resources (O-M6-17): every name of
// DefaultAppearance::builtInTextureNames() resolves to its resource and decodes, at the size its
// README gives (sizes only, never a texel); a name that is none has no resource.

namespace QtRocket::Gui
{

namespace
{

using BuiltinTexturesTest = Test::GuiTest;

/// Each built-in image's width and height (gui/resources/textures/README.md).
[[nodiscard]] std::map<std::string, std::pair<int, int>, std::less<>> expectedSizes()
{
    return {
        {"/datafiles/textures/balsa.jpg", {512, 512}},
        {"/datafiles/textures/wood.jpg", {512, 512}},
        {"/datafiles/textures/hardboard.jpg", {256, 256}},
        {"/datafiles/textures/wadding.png", {128, 128}},
        {"/datafiles/textures/chute.jpg", {128, 128}},
        {"/datafiles/textures/spiral-wound-alpha.png", {200, 200}},
        {"/datafiles/textures/motors/estes.jpg", {256, 256}},
        {"/datafiles/textures/motors/aerotech.png", {256, 256}},
        {"/datafiles/textures/motors/klima.jpg", {256, 256}},
        {"/datafiles/textures/motors/reusable.png", {256, 256}},
    };
}

/// Checks that the built-in image @p name decodes at @p size.
void expectDecodesAt(std::string_view name, std::pair<int, int> size)
{
    const Result<std::vector<std::byte>> bytes = BuiltinTextures::bytes(name);
    ASSERT_TRUE(bytes.has_value()) << bytes.error().message;
    const Result<TextureImage> image = TextureImage::decode(*bytes, Gui::Test::kTestMaxTextureSize);
    ASSERT_TRUE(image.has_value()) << image.error().message;
    EXPECT_EQ(image->width(), size.first);
    EXPECT_EQ(image->height(), size.second);
}

/// Checks that the built-in image @p name resolves to its resource and decodes at its size of
/// @p sizes.
void expectResolvesAndDecodes(std::string_view                                               name,
                              const std::map<std::string, std::pair<int, int>, std::less<>>& sizes)
{
    SCOPED_TRACE(std::string(name));
    const auto size = sizes.find(name);
    ASSERT_NE(size, sizes.end());
    EXPECT_TRUE(BuiltinTextures::isBuiltIn(name));
    EXPECT_EQ(BuiltinTextures::resourcePath(name),
              std::optional<QString>(QStringLiteral(":/textures") + QtStrings::fromUtf8(name)));
    expectDecodesAt(name, size->second);
}

/// Checks that @p name is no built-in image and has no resource.
void expectNoBuiltIn(std::string_view name)
{
    SCOPED_TRACE(std::string(name));
    EXPECT_FALSE(BuiltinTextures::isBuiltIn(name));
    EXPECT_EQ(BuiltinTextures::resourcePath(name), std::nullopt);
    const Result<std::vector<std::byte>> bytes = BuiltinTextures::bytes(name);
    ASSERT_FALSE(bytes.has_value());
    EXPECT_EQ(bytes.error().code, ErrorCode::NOT_FOUND);
}

TEST_F(BuiltinTexturesTest, EveryBuiltInTextureResolvesAndDecodes)
{
    const std::span<const std::string_view> names = DefaultAppearance::builtInTextureNames();
    const auto                              sizes = expectedSizes();
    EXPECT_EQ(names.size(), sizes.size());
    for (const std::string_view name : names)
    {
        expectResolvesAndDecodes(name, sizes);
    }
}

TEST_F(BuiltinTexturesTest, ANameThatIsNoBuiltInTextureHasNoResource)
{
    // OpenRocket's unused cardboard.jpg is not shipped; a design's image name is no built-in, nor
    // is a built-in's name without its leading '/'.
    expectNoBuiltIn("/datafiles/textures/cardboard.jpg");
    expectNoBuiltIn("decals/a.png");
    expectNoBuiltIn("datafiles/textures/balsa.jpg");
    expectNoBuiltIn("");
}

}  // namespace

}  // namespace QtRocket::Gui
