#include "file/svg/SvgExporterTestSupport.h"

#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Test
{

namespace
{

/// The start of a path's data in the pattern d="([^"]+)".
constexpr std::string_view kPathDataStart = "d=\"";

/// Whether @p c is in the class [\d.\-]: an ASCII digit (Java's \d without
/// UNICODE_CHARACTER_CLASS), a dot or a minus sign.
[[nodiscard]] bool isNumberCharacter(char c) noexcept
{
    return (c >= '0' && c <= '9') || c == '.' || c == '-';
}

/// The end of the run of [\d.\-] that starts at @p begin of @p text (@p begin when there is none).
[[nodiscard]] std::size_t numberRunEnd(std::string_view text, std::size_t begin) noexcept
{
    std::size_t end = begin;
    while (end < text.size() && isNumberCharacter(text[end]))
    {
        ++end;
    }
    return end;
}

/// Double.parseDouble() of @p text, NaN where Java throws.
[[nodiscard]] double parsePathNumber(std::string_view text)
{
    const std::optional<double> value = Strings::javaParseDouble(text);
    return value.value_or(std::numeric_limits<double>::quiet_NaN());
}

}  // namespace

std::size_t javaSplitLength(std::string_view text, std::string_view delimiter)
{
    // An empty delimiter would be found at the same place for ever (Java's split("") is a
    // regular expression's zero-width match, which this helper does not port).
    QTROCKET_ASSERT(!delimiter.empty());
    std::vector<std::string_view> pieces;
    std::size_t                   begin = 0;
    for (std::size_t found = text.find(delimiter); found != std::string_view::npos;
         found             = text.find(delimiter, begin))
    {
        pieces.push_back(text.substr(begin, found - begin));
        begin = found + delimiter.size();
    }
    if (pieces.empty())
    {
        // No match: the text itself, even an empty one.
        return 1;
    }
    pieces.push_back(text.substr(begin));

    std::size_t length = pieces.size();
    while (length > 0 && pieces[length - 1].empty())
    {
        --length;
    }
    return length;
}

bool svgTextContains(std::string_view text, std::string_view part)
{
    return text.contains(part);
}

std::vector<std::string> svgPathData(std::string_view svgText)
{
    std::vector<std::string> data;
    std::size_t              from = 0;
    while (true)
    {
        const std::size_t start = svgText.find(kPathDataStart, from);
        if (start == std::string_view::npos)
        {
            break;
        }
        const std::size_t valueStart = start + kPathDataStart.size();
        const std::size_t valueEnd   = svgText.find('"', valueStart);
        if (valueEnd == std::string_view::npos)
        {
            break;
        }
        if (valueEnd == valueStart)
        {
            // [^"]+ needs one character: no match here, the search goes on after the d.
            from = start + 1;
            continue;
        }
        data.emplace_back(svgText.substr(valueStart, valueEnd - valueStart));
        from = valueEnd + 1;
    }
    return data;
}

std::vector<SvgPathPoint> svgPathPoints(std::string_view pathData)
{
    std::vector<SvgPathPoint> points;
    std::size_t               position = 0;
    while (position < pathData.size())
    {
        const char command = pathData[position];
        if (command != 'M' && command != 'L')
        {
            ++position;
            continue;
        }
        const std::size_t xBegin = position + 1;
        const std::size_t xEnd   = numberRunEnd(pathData, xBegin);
        if (xEnd == xBegin || xEnd >= pathData.size() || pathData[xEnd] != ',')
        {
            ++position;
            continue;
        }
        const std::size_t yBegin = xEnd + 1;
        const std::size_t yEnd   = numberRunEnd(pathData, yBegin);
        if (yEnd == yBegin)
        {
            ++position;
            continue;
        }
        points.push_back(
            SvgPathPoint{.x = parsePathNumber(pathData.substr(xBegin, xEnd - xBegin)),
                         .y = parsePathNumber(pathData.substr(yBegin, yEnd - yBegin))});
        position = yEnd;
    }
    return points;
}

SvgPathExtent svgPathExtent(std::string_view pathData)
{
    SvgPathExtent extent{.minX = std::numeric_limits<double>::max(),
                         .maxX = -std::numeric_limits<double>::max(),
                         .minY = std::numeric_limits<double>::max(),
                         .maxY = -std::numeric_limits<double>::max()};
    for (const SvgPathPoint& point : svgPathPoints(pathData))
    {
        extent.minX = MathUtil::javaMin(extent.minX, point.x);
        extent.maxX = MathUtil::javaMax(extent.maxX, point.x);
        extent.minY = MathUtil::javaMin(extent.minY, point.y);
        extent.maxY = MathUtil::javaMax(extent.maxY, point.y);
    }
    return extent;
}

}  // namespace QtRocket::Test
