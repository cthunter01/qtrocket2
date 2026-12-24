#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// What OpenRocket's JUnit tests of the SVG exporters (ProfileSvgExporterTest,
// RailButtonSvgExporterTest, RingSvgExporterTest) read from a written sheet, without std::regex
// (which QtRocket does not use): Java's String.split() count of a plain delimiter and the two
// patterns the tests find over the text, d="([^"]+)" for every path's data and
// ([ML])([\d.\-]+),([\d.\-]+) for its points. The ports read the text SvgBuilder::text() gives
// (Java's tests write a temporary file and read it back: the same text).

namespace QtRocket::Test
{

/// Java's text.split(delimiter).length for a @p delimiter without a regular expression's special
/// characters: the pieces between the occurrences of @p delimiter, the trailing empty ones dropped
/// (an empty text is one piece, the text itself). The JUnit tests count the paths of a sheet with
/// contents.split("<path").length - 1. An empty @p delimiter is a BugError.
[[nodiscard]] std::size_t javaSplitLength(std::string_view text, std::string_view delimiter);

/// Whether @p text contains @p part (Java's String.contains()).
[[nodiscard]] bool svgTextContains(std::string_view text, std::string_view part);

/// The data of every path in @p svgText, in the order of the text: the first group of each match
/// of the pattern d="([^"]+)" found from the start of the text (Matcher.find()).
[[nodiscard]] std::vector<std::string> svgPathData(std::string_view svgText);

/// One point of a path's data, in the sheet's mm.
struct SvgPathPoint
{
    double x{0.0};
    double y{0.0};
};

/// The points of @p pathData: each match of the pattern ([ML])([\d.\-]+),([\d.\-]+) found from
/// the start (an M or an L, then ASCII digits, dots and minus signs, a comma and more of them),
/// its numbers read as Double.parseDouble() reads them (NaN for a text that is no number, where
/// Java throws a NumberFormatException; the sheets have none).
[[nodiscard]] std::vector<SvgPathPoint> svgPathPoints(std::string_view pathData);

/// The extent of a path's points as the JUnit tests compute it: Java's Math.min and Math.max
/// folded from Double.MAX_VALUE and -Double.MAX_VALUE.
struct SvgPathExtent
{
    double minX{0.0};
    double maxX{0.0};
    double minY{0.0};
    double maxY{0.0};

    /// maxX - minX.
    [[nodiscard]] double width() const noexcept { return maxX - minX; }
    /// maxY - minY.
    [[nodiscard]] double height() const noexcept { return maxY - minY; }
};

/// The extent of the points of @p pathData (svgPathPoints()).
[[nodiscard]] SvgPathExtent svgPathExtent(std::string_view pathData);

}  // namespace QtRocket::Test
