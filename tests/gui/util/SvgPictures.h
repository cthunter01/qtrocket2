#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace QtRocket::Gui::Test
{

/// An SVG picture as a design may hold one.
struct SvgPicture
{
    /// The picture's name inside the design ("decals/plain.svg").
    std::string name;
    /// Its bytes.
    std::vector<std::byte> bytes;
};

/// SVG pictures of 48 x 32 pixels that Qt's image plugin qsvg reads, one for each way it knows an
/// SVG by: a bare element, one behind an XML declaration with a document type, one behind a
/// comment, one in UTF-16, a compressed one, and a plain and a compressed one with the name of a
/// PNG image. No design image of them may show (DesignImageReader; decision O-M9-6).
[[nodiscard]] std::vector<SvgPicture> svgPictures();

}  // namespace QtRocket::Gui::Test
