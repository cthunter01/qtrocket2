// The ticks of a chart's value axis (print/NumberAxisTicks) against JFreeChart's own choice, as the
// probe number-axis-ticks printed it (tools/openrocket-print/probes/number-axis-ticks/
// expected.txt, read from the source tree): 18 tick units and 38 axes of the size of the Monte
// Carlo report's charts, with the widths and the line height Java measured in the bundled DejaVu
// Sans. The transcript's two strokes are the box plot's, which the chart's painter has.

#include "QtRocket/gui/print/NumberAxisTicks.h"

#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"
#include "TestPaths.h"

namespace QtRocket::Gui
{

namespace
{

using NumberAxisTicksTest = Gui::Test::GuiTest;
using Unit                = NumberAxisTicks::Unit;

constexpr double kInfinity = std::numeric_limits<double>::infinity();
constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
/// How far a unit may be from Java's, as a share of it (a power of ten is not exact).
constexpr double kUnitTolerance = 1e-12;

/// The parts of @p text between the characters @p separator; none of an empty text.
[[nodiscard]] std::vector<std::string> split(std::string_view text, char separator)
{
    std::vector<std::string> parts;
    while (!text.empty())
    {
        const std::size_t end = text.find(separator);
        parts.emplace_back(text.substr(0, end));
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    }
    return parts;
}

/// The lines of the probe's transcript that begin with the word @p kind, or none after a failure.
[[nodiscard]] std::vector<std::string> transcriptLines(std::string_view kind)
{
    const std::filesystem::path path = QtRocket::Test::dataDir().parent_path() / "tools" /
                                       "openrocket-print" / "probes" / "number-axis-ticks" /
                                       "expected.txt";
    const Result<std::string>   text = readTextFile(path);
    if (!text.has_value())
    {
        ADD_FAILURE() << "the probe number-axis-ticks's transcript: " << text.error().toString();
        return {};
    }
    std::vector<std::string> lines = split(*text, '\n');
    std::erase_if(lines, [&](const std::string& line) {
        return !line.starts_with(std::format("{} ", kind));
    });
    return lines;
}

/// The text between @p before and @p after in @p line.
[[nodiscard]] std::string between(std::string_view line, std::string_view before,
                                  std::string_view after)
{
    const std::size_t begin = line.find(before);
    const std::size_t end   = line.find(after, begin + before.size());
    if (begin == std::string_view::npos || end == std::string_view::npos)
    {
        ADD_FAILURE() << before << " is not in " << line;
        return {};
    }
    return std::string(line.substr(begin + before.size(), end - begin - before.size()));
}

/// The number Java wrote as @p text; NaN, which no expectation holds, after a failure.
[[nodiscard]] double numberOf(std::string_view text)
{
    return Strings::javaParseDouble(text).value_or(kNaN);
}

/// Expects @p unit to be @p expected within Java's rounding.
void expectUnit(double unit, double expected, const std::string& line)
{
    EXPECT_NEAR(unit, expected, expected * kUnitTolerance) << line;
}

/// An axis of the transcript.
struct Axis
{
    bool   horizontal{false};
    double lower{0.0};
    double upper{0.0};
    double pixels{0.0};
    double unit{0.0};
    /// The labels of its ticks.
    std::vector<std::string> texts;
    /// Of a horizontal axis: the width of every text the choice of the unit asks for.
    std::map<std::string, double, std::less<>> widths;
    /// Of a vertical one.
    double lineHeight{0.0};
};

/// The axis the line @p line describes.
[[nodiscard]] Axis axisOf(const std::string& line)
{
    const std::vector<std::string> words = split(line, ' ');
    Axis                           axis;
    axis.horizontal = words.at(1) == "H";
    axis.lower      = numberOf(words.at(2));
    axis.upper      = numberOf(words.at(3));
    axis.pixels     = numberOf(between(line, "px=", " "));
    axis.unit       = numberOf(between(line, "unit=", " "));
    axis.texts      = split(between(line, " [", "]"), '|');
    EXPECT_EQ(std::format("{}", axis.texts.size()), between(line, "ticks=", " ")) << line;
    const std::string measured = between(line, "measured=[", "]");
    if (!axis.horizontal)
    {
        axis.lineHeight = numberOf(measured);
        return axis;
    }
    for (const std::string& width : split(measured, '|'))
    {
        const std::size_t equals = width.rfind('=');
        axis.widths.emplace(width.substr(0, equals), numberOf(width.substr(equals + 1)));
    }
    return axis;
}

/// The ticks of @p axis with the widths and the line height Java measured.
[[nodiscard]] NumberAxisTicks ticksOf(const Axis& axis)
{
    if (!axis.horizontal)
    {
        return NumberAxisTicks::vertical(axis.lower, axis.upper, axis.pixels, axis.lineHeight);
    }
    return NumberAxisTicks::horizontal(axis.lower, axis.upper, axis.pixels,
                                       [&](std::string_view text) {
                                           const auto width = axis.widths.find(text);
                                           if (width == axis.widths.end())
                                           {
                                               ADD_FAILURE() << "Java did not measure " << text;
                                               return 0.0;
                                           }
                                           return width->second;
                                       });
}

/// The labels of @p ticks.
[[nodiscard]] std::vector<std::string> labelsOf(const NumberAxisTicks& ticks)
{
    std::vector<std::string> labels;
    for (const NumberAxisTicks::Tick& tick : ticks.ticks())
    {
        labels.push_back(tick.label);
    }
    return labels;
}

/// Expects @p value to be a multiple of @p unit, as exactly as a double holds one.
void expectAMultiple(double value, double unit)
{
    const double multiple = value / unit;
    EXPECT_NEAR(multiple, std::round(multiple), 1e-6 + (std::abs(multiple) * 1e-15)) << value;
}

/// Expects the ticks to be the multiples of their unit from @p lower to @p upper.
void expectTheMultiplesOfTheUnit(const NumberAxisTicks& ticks, double lower, double upper)
{
    ASSERT_FALSE(ticks.ticks().empty());
    const double unit      = ticks.unitSize();
    const double tolerance = unit * 1e-3;
    // The first and the last are the outermost in the range, and none is left out between them.
    EXPECT_NEAR(ticks.ticks().front().value, lower + (unit / 2), (unit / 2) + tolerance);
    EXPECT_NEAR(ticks.ticks().back().value, upper - (unit / 2), (unit / 2) + tolerance);
    double expected = ticks.ticks().front().value;
    for (const NumberAxisTicks::Tick& tick : ticks.ticks())
    {
        expectAMultiple(tick.value, unit);
        EXPECT_NEAR(tick.value, expected, tolerance);
        expected += unit;
    }
}

/// Expects no unit and no ticks.
void expectNone(const NumberAxisTicks& ticks)
{
    EXPECT_EQ(ticks.unitSize(), 0.0);
    EXPECT_TRUE(ticks.ticks().empty());
}

/// The width of a text of a font whose characters are all ten wide.
[[nodiscard]] double tenEach(std::string_view text)
{
    constexpr double kWidth = 10.0;
    return kWidth * static_cast<double>(text.size());
}

/// Expects the ticks of the transcript's axis @p line to be its own.
void expectTheTicksOf(const std::string& line)
{
    const Axis            axis  = axisOf(line);
    const NumberAxisTicks ticks = ticksOf(axis);
    expectUnit(ticks.unitSize(), axis.unit, line);
    EXPECT_EQ(labelsOf(ticks), axis.texts) << line;
    // More than 500 give none.
    if (!axis.texts.empty())
    {
        expectTheMultiplesOfTheUnit(ticks, axis.lower, axis.upper);
    }
}

/// The vertical axis of a font whose lines are @p lineHeight high.
void askForTheLineHeight(double lineHeight)
{
    static_cast<void>(NumberAxisTicks::vertical(0, 12, 520, lineHeight));
}

/// The horizontal axis of a font whose texts are all @p width wide.
void askForTheWidth(double width)
{
    static_cast<void>(NumberAxisTicks::horizontal(
        0, 12, 1220, [width](std::string_view /*text*/) { return width; }));
}

TEST_F(NumberAxisTicksTest, TheTranscriptHasTheUnitsTheAxesAndTheStrokes)
{
    EXPECT_EQ(transcriptLines("unit").size(), 18U);
    EXPECT_EQ(transcriptLines("axis").size(), 38U);
    EXPECT_EQ(transcriptLines("stroke").size(), 2U);
}

TEST_F(NumberAxisTicksTest, TheUnitsAreJFreeCharts)
{
    for (const std::string& line : transcriptLines("unit"))
    {
        const Unit unit = Unit::ceiling(numberOf(split(line, ' ').at(1)));
        expectUnit(unit.size(), numberOf(between(line, "ceiling=", " ")), line);
        expectUnit(unit.larger().size(), numberOf(between(line, "larger=", " ")), line);
        EXPECT_EQ(std::format("{}|{}", unit.text(unit.size() * 3), unit.text(-1234.5678)),
                  between(line, "texts=[", "]"))
            << line;
    }
}

TEST_F(NumberAxisTicksTest, TheTicksAreJFreeCharts)
{
    for (const std::string& line : transcriptLines("axis"))
    {
        expectTheTicksOf(line);
    }
}

TEST_F(NumberAxisTicksTest, AUnitIsOneTwoOrFiveTimesAPowerOfTen)
{
    Unit unit = Unit::ceiling(1.0);
    for (const double size : {1.0, 2.0, 5.0, 10.0, 20.0, 50.0, 100.0})
    {
        EXPECT_EQ(unit.size(), size);
        // A unit's own size gives the unit again.
        EXPECT_EQ(Unit::ceiling(size), unit);
        unit = unit.larger();
    }
    EXPECT_EQ(Unit::ceiling(0.051).size(), 0.1);
    // The largest unit is its own next.
    const Unit largest = Unit::ceiling(4e300);
    EXPECT_NEAR(largest.size() / 5e300, 1.0, kUnitTolerance);
    EXPECT_EQ(largest.larger(), largest);
}

TEST_F(NumberAxisTicksTest, AUnitOfNoSizeIsABug)
{
    EXPECT_THROW(static_cast<void>(Unit::ceiling(0.0)), BugError);
    EXPECT_THROW(static_cast<void>(Unit::ceiling(-1.0)), BugError);
    EXPECT_THROW(static_cast<void>(Unit::ceiling(kInfinity)), BugError);
    EXPECT_THROW(static_cast<void>(Unit::ceiling(kNaN)), BugError);
}

TEST_F(NumberAxisTicksTest, AZeroThatIsNegativeKeepsItsSign)
{
    // Java's DecimalFormat, whose text the axis shows as it is.
    EXPECT_EQ(Unit::ceiling(0.1).text(-1e-17), "-0.0");
    // The first tick of a range that begins just below 0 is 0 itself.
    const NumberAxisTicks ticks = NumberAxisTicks::vertical(-0.4, 9.7, 520, 25);
    ASSERT_FALSE(ticks.ticks().empty());
    EXPECT_EQ(ticks.ticks().front().label, "0");
}

TEST_F(NumberAxisTicksTest, ARangeThatHoldsNothingHasNoTicks)
{
    // A range 1e-8 wide at 1e9 is one double, so it is empty.
    constexpr double kBillion = 1e9;
    for (const auto& [lower, upper] :
         {std::pair(kBillion, kBillion + 1e-8), std::pair(3.0, 3.0), std::pair(3.0, 2.0),
          std::pair(-kInfinity, 1.0), std::pair(1.0, kInfinity), std::pair(kNaN, 1.0),
          std::pair(1.0, kNaN), std::pair(-1.7e308, 1.7e308)})
    {
        expectNone(NumberAxisTicks::horizontal(lower, upper, 1220, tenEach));
        expectNone(NumberAxisTicks::vertical(lower, upper, 520, 25));
    }
}

TEST_F(NumberAxisTicksTest, TheNarrowestRangeHasTicksOfOneText)
{
    // Two doubles beside each other: no unit tells them apart.
    constexpr double      kLower = 1e9;
    const double          upper  = std::nextafter(kLower, kInfinity);
    const NumberAxisTicks ticks  = NumberAxisTicks::horizontal(kLower, upper, 1220, tenEach);
    EXPECT_GT(ticks.unitSize(), 0.0);
    EXPECT_LE(ticks.ticks().size(), 500U);
    for (const NumberAxisTicks::Tick& tick : ticks.ticks())
    {
        EXPECT_EQ(tick.label, "1E9");
    }
}

TEST_F(NumberAxisTicksTest, AnAxisWithoutALengthHasAUnitAllTheSame)
{
    // JFreeChart keeps its first unit at the bottom, and takes a twentieth of the range at the left
    // (and then the next larger unit, as no label fits).
    EXPECT_EQ(NumberAxisTicks::horizontal(0, 12, 0, tenEach).unitSize(), 1.0);
    EXPECT_EQ(NumberAxisTicks::vertical(0, 12, 0, 25).unitSize(), 2.0);
}

TEST_F(NumberAxisTicksTest, AMeasureThatIsNoneIsABug)
{
    EXPECT_NO_THROW(askForTheLineHeight(0.0));
    EXPECT_THROW(askForTheLineHeight(-1.0), BugError);
    EXPECT_THROW(askForTheLineHeight(kInfinity), BugError);
    EXPECT_THROW(askForTheLineHeight(kNaN), BugError);
    EXPECT_NO_THROW(askForTheWidth(0.0));
    EXPECT_THROW(askForTheWidth(-1.0), BugError);
    EXPECT_THROW(askForTheWidth(kInfinity), BugError);
    EXPECT_THROW(askForTheWidth(kNaN), BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
