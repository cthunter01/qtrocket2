#include "util/SvgPictures.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/GzipStream.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The picture: a red rectangle of its whole size.
constexpr std::string_view kSvg =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="48" height="32"><rect width="48" height="32" fill="red"/></svg>)";

/// @p text as a gzip stream (a .svgz file).
[[nodiscard]] std::vector<std::byte> compressed(std::string_view text)
{
    Result<std::vector<std::byte>> bytes = gzipDeflate(stringToBytes(text));
    if (!bytes.has_value())
    {
        ADD_FAILURE() << bytes.error().message;
        return {};
    }
    return *std::move(bytes);
}

/// @p text, ASCII, in UTF-16 (little-endian, with its byte-order mark).
[[nodiscard]] std::vector<std::byte> inUtf16(std::string_view text)
{
    std::vector<std::byte> bytes{std::byte{0xFF}, std::byte{0xFE}};
    for (const std::byte character : stringToBytes(text))
    {
        bytes.push_back(character);
        bytes.push_back(std::byte{0});
    }
    return bytes;
}

}  // namespace

std::vector<SvgPicture> svgPictures()
{
    const std::string declaration = "<?xml version=\"1.0\"?>\n";
    const std::string documentType =
        "<!DOCTYPE svg PUBLIC \"-//W3C//DTD SVG 1.1//EN\" "
        "\"http://www.w3.org/Graphics/SVG/1.1/DTD/svg11.dtd\">\n";
    const std::string svg(kSvg);
    return {
        {.name = "decals/plain.svg", .bytes = stringToBytes(svg)},
        {.name = "decals/declared.svg", .bytes = stringToBytes(declaration + documentType + svg)},
        {.name = "decals/commented.svg", .bytes = stringToBytes("<!-- a picture -->\n" + svg)},
        {.name = "decals/utf-16.svg", .bytes = inUtf16(svg)},
        {.name = "decals/compressed.svgz", .bytes = compressed(declaration + svg)},
        {.name = "decals/plain-called.png", .bytes = stringToBytes(svg)},
        {.name = "decals/compressed-called.png", .bytes = compressed(svg)},
    };
}

}  // namespace QtRocket::Gui::Test
