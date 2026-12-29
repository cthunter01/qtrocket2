#include "QtRocket/file/svg/SvgBuilder.h"

#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"
#include "TestTempDir.h"
#include "unit/CommaDecimalGlobalLocale.h"

// SvgBuilder: OpenRocket's SVGBuilder and the text the JDK 17 serializer writes for its document.
// Java has no JUnit test of the class (the exporters' tests use it, ProfileSvgExporterTest and the
// others). The texts expected are OpenRocket's own, written by SVGBuilder.writeToFile() for the
// same calls (the probe svg-builder of tools/openrocket-probes, each test naming its case), except
// where decision E3 of tier 10 drops what XML 1.0 forbids: those tests say what OpenRocket writes.

namespace
{

using QtRocket::Color;
using QtRocket::Coordinate;
using QtRocket::SvgBuilder;

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

constexpr Color kBlack{0, 0, 0};
constexpr Color kRed{255, 0, 0};
constexpr Color kBlue{0, 0, 255};
constexpr Color kGray{128, 128, 128};

/// The probe's points(x0, y0, x1, y1, ...): Coordinates (x, y, 0).
[[nodiscard]] std::vector<Coordinate> svgPoints(std::initializer_list<double> xy)
{
    std::vector<Coordinate>   points;
    const std::vector<double> values(xy);
    for (std::size_t i = 0; i + 1 < values.size(); i += 2)
    {
        points.emplace_back(values.at(i), values.at(i + 1));
    }
    return points;
}

/// The code points @p codePoints as UTF-8.
[[nodiscard]] std::string utf8(std::u32string_view codePoints)
{
    return QtRocket::Strings::fromCodePoints(codePoints);
}

/// The probe's label of the case label-characters: every C0 control between brackets, DEL to
/// U+00A0 between braces, then the separators U+2028 and U+2029, U+D7FF, U+E000, the
/// noncharacters U+FDD0, U+FFFD, U+FFFE and U+FFFF, the supplementary characters U+10000,
/// U+1F600, U+1FFFE and U+10FFFF, the XML specials, "]]>", e acute and a CJK character.
[[nodiscard]] std::string probeLabelCharacters()
{
    std::u32string label;
    for (char32_t c = 0; c < 0x20; ++c)
    {
        label += U'[';
        label += c;
        label += U']';
    }
    for (char32_t c = 0x7F; c <= 0xA0; ++c)
    {
        label += U'{';
        label += c;
        label += U'}';
    }
    label += std::u32string{
        0x2028, U'|',  0x2029, U'|', 0xD7FF,  U'|', 0xE000,  U'|', 0xFDD0,  U'|', 0xFFFD,   U'|',
        0xFFFE, U'|',  0xFFFF, U'|', 0x10000, U'|', 0x1F600, U'|', 0x1FFFE, U'|', 0x10FFFF, U'|',
        U'"',   U'\'', U'&',   U'<', U'>',    U'|', U']',    U']', U'>',    U'|', 0xE9,     0x4E2D};
    return utf8(label);
}

/// A sheet of one <text> line: the probe's declaration and root with @p rootAttributes, the line's
/// start tag up to its text, @p escapedText, its end tag and the root's.
[[nodiscard]] std::string oneTextSheet(std::string_view rootAttributes, std::string_view startTag,
                                       std::string_view escapedText)
{
    std::string sheet = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>)";
    sheet += "\n<svg xmlns=\"http://www.w3.org/2000/svg\" ";
    sheet += rootAttributes;
    sheet += ">\n    ";
    sheet += startTag;
    sheet += escapedText;
    sheet += "</text>\n</svg>\n";
    return sheet;
}

// ------------------------------------------------------------------------------------- the texts

// The probe's case empty: a root without children is an empty element, and the extent of an empty
// sheet is 0 at the origin.
TEST(SvgBuilder, AnEmptySheetIsAnEmptyRootElement)
{
    SvgBuilder builder;
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="0.000mm" version="1.1" viewBox="0.000 0.000 0.000 0.000" width="0.000mm"/>
)svg");
}

// The probe's case empty-label: a text without characters is an empty element; its box is the
// font size high and nothing wide.
TEST(SvgBuilder, AnEmptyLabelIsAnEmptyTextElement)
{
    SvgBuilder builder;
    builder.addText(0, 0, "", 3.0, std::nullopt);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="3.900mm" version="1.1" viewBox="0.000 -3.000 0.000 3.900" width="0.000mm">
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="middle" x="0.000" y="0.000"/>
</svg>
)svg");
}

// The probe's case elements: every element with its attributes in alphabetical order (the root's
// xmlns first), a path's points with their trailing spaces and its "Z", the offsets of a path,
// colours as rgb() without their alpha and "none" for none, the line caps (square for a path and
// the crosshair, butt for a line), the annulus' arcs and its fill-rule, an annulus without a hole
// as a circle, a text's default anchor "middle" and its black for no colour; the viewBox takes half
// the widest stroke drawn with a colour (0.3 mm; the filled circle's 0.4 mm has no stroke colour).
TEST(SvgBuilder, WritesEveryElementWithItsAttributesInAlphabeticalOrder)
{
    SvgBuilder builder;
    builder.addPath(svgPoints({0.01, 0.02, 0.03, 0.02, 0.03, 0.04, 0.01, 0.02}), std::nullopt,
                    kBlack, 0.1);
    builder.addPath(svgPoints({0.01, 0.02, 0.03, 0.02, 0.01, 0.02}), Color(10, 20, 30),
                    Color(40, 50, 60), 0.2, SvgBuilder::LineCap::ROUND);
    builder.addPath(svgPoints({0.01, 0.02, 0.03, 0.02}), 0.001, -0.002, std::nullopt,
                    Color(1, 2, 3, 4), 0.3, SvgBuilder::LineCap::BUTT);
    builder.addCircle(0.05, 0.06, 0.007, std::nullopt, kBlack, 0.1);
    builder.addCircle(0.05, 0.06, 0.007, kBlue, std::nullopt, 0.4);
    builder.addLine(0.01, 0.02, 0.03, 0.04, kRed, 0.1);
    builder.addLine(0.01, 0.02, 0.03, 0.04, kRed, 0.1, SvgBuilder::LineCap::ROUND);
    builder.addCrosshair(0.05, 0.06, 0.001, 0.002, kGray, 0.1);
    builder.addAnnulus(0.05, 0.06, 0.005, 0.002, std::nullopt, kBlack, 0.1);
    builder.addAnnulus(0.05, 0.06, 0.005, 0.0, std::nullopt, kBlack, 0.1);
    builder.addText(0.05, 0.07, "Body tube", 3.0, Color(0, 128, 0));
    builder.addText(0.05, 0.08, "Fins", 2.5, std::nullopt, "start");
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="63.050mm" version="1.1" viewBox="9.850 17.850 48.400 63.050" width="48.400mm">
    <path d="M10.000,20.000 L30.000,20.000 L30.000,40.000 L10.000,20.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <path d="M10.000,20.000 L30.000,20.000 L10.000,20.000 Z" fill="rgb(10,20,30)" stroke="rgb(40,50,60)" stroke-linecap="round" stroke-width="0.200"/>
    <path d="M11.000,18.000 L31.000,18.000 " fill="none" stroke="rgb(1,2,3)" stroke-linecap="butt" stroke-width="0.300"/>
    <circle cx="50.000" cy="60.000" fill="none" r="7.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="50.000" cy="60.000" fill="rgb(0,0,255)" r="7.000" stroke="none" stroke-width="0.400"/>
    <line stroke="rgb(255,0,0)" stroke-linecap="butt" stroke-width="0.100" x1="10.000" x2="30.000" y1="20.000" y2="40.000"/>
    <line stroke="rgb(255,0,0)" stroke-linecap="round" stroke-width="0.100" x1="10.000" x2="30.000" y1="20.000" y2="40.000"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="49.000" x2="51.000" y1="60.000" y2="60.000"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="50.000" x2="50.000" y1="58.000" y2="62.000"/>
    <path d="M55.000,60.000 A5.000,5.000 0 1,1 45.000,60.000 A5.000,5.000 0 1,1 55.000,60.000 M52.000,60.000 A2.000,2.000 0 1,0 48.000,60.000 A2.000,2.000 0 1,0 52.000,60.000 Z" fill="none" fill-rule="evenodd" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="50.000" cy="60.000" fill="none" r="5.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <text fill="rgb(0,128,0)" font-size="3.000" text-anchor="middle" x="50.000" y="70.000">Body tube</text>
    <text fill="rgb(0,0,0)" font-size="2.500" text-anchor="start" x="50.000" y="80.000">Fins</text>
</svg>
)svg");
}

// The probe's case numbers: Java's "%.3f", rounding half up on the shortest digits (1.5875 mm is
// "1.588" where printf gives "1.587", 2.0005 mm "2.001", -0.0005 mm "-0.001"), a large value in
// full, and a negative value that rounds to zero keeps its sign ("-0.000").
TEST(SvgBuilder, RoundsNumbersAsJavasFormat)
{
    SvgBuilder builder;
    builder.addCircle(0.0015875, -0.0000005, 0.0000005, std::nullopt, kBlack, 1.5875);
    builder.addCircle(-0.0, 1e17, 1e-3, kBlue, std::nullopt, 0.0005);
    builder.addCircle(0.0020005, 123456.7890125, -1e-7, std::nullopt, std::nullopt, 2.0005);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="100000000000000000000.000mm" version="1.1" viewBox="-1.794 -0.795 4.588 100000000000000000000.000" width="4.588mm">
    <circle cx="1.588" cy="-0.001" fill="none" r="0.001" stroke="rgb(0,0,0)" stroke-width="1.588"/>
    <circle cx="0.000" cy="100000000000000000000.000" fill="rgb(0,0,255)" r="1.000" stroke="none" stroke-width="0.001"/>
    <circle cx="2.001" cy="123456789.013" fill="none" r="-0.000" stroke="none" stroke-width="2.001"/>
</svg>
)svg");
}

/// The text of a sheet of a circle and a line, with a grey, a stroke width of a tenth and a
/// coordinate above a thousand.
[[nodiscard]] std::string greySheet()
{
    SvgBuilder builder;
    builder.addCircle(1.2345, 0.0015, 0.0005, kGray, kBlack, 0.1);
    builder.addLine(0.0, 0.0, 1.2345, 0.0015, kGray, 0.1);
    return builder.text();
}

// OpenRocket bug 208 (fixed): A colour's numbers in the digits of the system's language. Java
// formats the channels of a colour in its default locale; the text of a sheet is the same here
// whatever the global locale is, its colours and its numbers: digits of ASCII, a decimal point and
// no grouping.
TEST(SvgBuilder, WritesColoursAndNumbersAlikeUnderEveryLocale)
{
    const std::string sheet = greySheet();
    EXPECT_TRUE(sheet.contains(R"svg(fill="rgb(128,128,128)")svg")) << sheet;
    EXPECT_TRUE(sheet.contains(R"(cx="1234.500" cy="1.500")")) << sheet;
    const QtRocket::Test::CommaDecimalGlobalLocale german;
    EXPECT_EQ(greySheet(), sheet);
}

// The probe's case negative-zero: -0.0 m plus the origin's 0.0 is 0.0 (no sign), while a stroke
// width of -0.0 is written as it is; a negative zero widens no extent of 0.
TEST(SvgBuilder, WritesANegativeZeroOnlyWhereJavaKeepsOne)
{
    SvgBuilder builder;
    builder.addLine(-0.0, -0.0, -0.0, -0.0, kBlack, -0.0);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="0.000mm" version="1.1" viewBox="0.000 0.000 0.000 0.000" width="0.000mm">
    <line stroke="rgb(0,0,0)" stroke-linecap="butt" stroke-width="-0.000" x1="0.000" x2="0.000" y1="0.000" y2="0.000"/>
</svg>
)svg");
}

// The probe's case negative-rounding-to-zero: -1e-7 m is -0.0001 mm, "-0.000" in the line and in
// the viewBox.
TEST(SvgBuilder, ANegativeCoordinateThatRoundsToZeroKeepsItsSign)
{
    SvgBuilder builder;
    builder.addLine(-1e-7, -1e-7, 0.0, 0.0, kBlack, 0.0);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="0.000mm" version="1.1" viewBox="-0.000 -0.000 0.000 0.000" width="0.000mm">
    <line stroke="rgb(0,0,0)" stroke-linecap="butt" stroke-width="0.000" x1="-0.000" x2="0.000" y1="-0.000" y2="0.000"/>
</svg>
)svg");
}

// The probe's case nan-and-infinity: NaN and the infinities are written as Java writes them; a NaN
// coordinate widens nothing and a NaN stroke width counts for no bounds.
TEST(SvgBuilder, WritesNaNAndInfinityAsJava)
{
    SvgBuilder builder;
    builder.addLine(kNaN, 0.001, 0.002, kInfinity, kBlack, kNaN);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="Infinitymm" version="1.1" viewBox="2.000 1.000 0.000 Infinity" width="0.000mm">
    <line stroke="rgb(0,0,0)" stroke-linecap="butt" stroke-width="NaN" x1="NaN" x2="2.000" y1="1.000" y2="Infinity"/>
</svg>
)svg");
}

// The probe's case nan-x-only: nothing widened the extent in x, so the whole extent is 0 at the
// origin, although y was widened.
TEST(SvgBuilder, AnExtentWithoutXIsTheEmptyExtent)
{
    SvgBuilder builder;
    builder.addLine(kNaN, 0.001, kNaN, 0.002, kBlack, 0.1);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="0.100mm" version="1.1" viewBox="-0.050 -0.050 0.100 0.100" width="0.100mm">
    <line stroke="rgb(0,0,0)" stroke-linecap="butt" stroke-width="0.100" x1="NaN" x2="NaN" y1="1.000" y2="2.000"/>
</svg>
)svg");
}

// The probe's case negative-infinity: "-Infinity", and an infinite stroke width widens the viewBox
// to the infinities.
TEST(SvgBuilder, WritesNegativeInfinityAsJava)
{
    SvgBuilder builder;
    builder.addCircle(-kInfinity, 0.0, 0.001, std::nullopt, kBlack, kInfinity);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="Infinitymm" version="1.1" viewBox="-Infinity -Infinity Infinity Infinity" width="Infinitymm">
    <circle cx="-Infinity" cy="0.000" fill="none" r="1.000" stroke="rgb(0,0,0)" stroke-width="Infinity"/>
</svg>
)svg");
}

// The probe's case paths: no point gives an empty d, one point "M" with its trailing space, two
// equal points no "Z" (it takes more than two), the last point within 1e-10 m of the first in x and
// y closes the path, at 1e-10 m in x or 2e-10 m in y it does not; the offsets move every point.
TEST(SvgBuilder, WritesPathsWithTrailingSpacesAndClosesThemWithinATenthOfANanometre)
{
    SvgBuilder builder;
    builder.addPath({}, std::nullopt, kBlack, 0.1);
    builder.addPath(svgPoints({0.001, 0.002}), std::nullopt, kBlack, 0.1);
    builder.addPath(svgPoints({0.001, 0.002, 0.001, 0.002}), std::nullopt, kBlack, 0.1);
    builder.addPath(svgPoints({0.001, 0.002, 0.003, 0.002, 0.001 + 0.5e-10, 0.002 - 0.5e-10}),
                    std::nullopt, kBlack, 0.1);
    builder.addPath(svgPoints({0.001, 0.002, 0.003, 0.002, 0.001 + 1e-10, 0.002}), std::nullopt,
                    kBlack, 0.1);
    builder.addPath(svgPoints({0.001, 0.002, 0.003, 0.002, 0.001, 0.002 + 2e-10}), std::nullopt,
                    kBlack, 0.1);
    builder.addPath(svgPoints({0, 0, 0.01, 0, 0, 0}), 0.1, 0.2, std::nullopt, kBlack, 0.05);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="198.100mm" version="1.1" viewBox="0.950 1.950 109.100 198.100" width="109.100mm">
    <path d="" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <path d="M1.000,2.000 " fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <path d="M1.000,2.000 L1.000,2.000 " fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <path d="M1.000,2.000 L3.000,2.000 L1.000,2.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <path d="M1.000,2.000 L3.000,2.000 L1.000,2.000 " fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <path d="M1.000,2.000 L3.000,2.000 L1.000,2.000 " fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <path d="M100.000,200.000 L110.000,200.000 L100.000,200.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.050"/>
</svg>
)svg");
}

// ---------------------------------------------------------------------------------- the escaping

// The probe's case label-characters: &, <, > as entities ("]]>" too), a carriage return and DEL to
// U+009F as references, tab, line feed, quotes, the no-break space, the separators, U+FDD0 and
// U+FFFD as they are, every character beyond U+FFFF as its reference. Decision E3 of tier 10: the
// C0 controls but tab, line feed and carriage return, and U+FFFE and U+FFFF, are dropped, where
// OpenRocket writes "&#0;" to "&#8;", "&#11;", "&#12;", "&#14;" to "&#31;" and the two
// noncharacters as they are, which no XML reader accepts. The estimated width still counts them.
TEST(SvgBuilder, EscapesALabelAsTheJdkWithoutTheCharactersXmlForbids)
{
    SvgBuilder builder;
    builder.addText(0, 0, probeLabelCharacters(), 3.0, std::nullopt);
    const std::string text = builder.text();
    EXPECT_EQ(
        text,
        oneTextSheet(
            R"(height="3.900mm" version="1.1" viewBox="-214.200 -3.000 428.400 3.900" )"
            R"(width="428.400mm")",
            R"svg(<text fill="rgb(0,0,0)" font-size="3.000" text-anchor="middle" x="0.000" )svg"
            R"(y="0.000">)",
            "[][][][][][][][][][\t][\n][][][&#13;][][][][][][][][][][][][][][][][][][]"
            "{&#127;}{&#128;}{&#129;}{&#130;}{&#131;}{&#132;}{&#133;}{&#134;}{&#135;}"
            "{&#136;}{&#137;}{&#138;}{&#139;}{&#140;}{&#141;}{&#142;}{&#143;}{&#144;}"
            "{&#145;}{&#146;}{&#147;}{&#148;}{&#149;}{&#150;}{&#151;}{&#152;}{&#153;}"
            "{&#154;}{&#155;}{&#156;}{&#157;}{&#158;}{&#159;}{\xc2\xa0}"
            "\xe2\x80\xa8|\xe2\x80\xa9|\xed\x9f\xbf|\xee\x80\x80|\xef\xb7\x90|"
            "\xef\xbf\xbd|||&#65536;|&#128512;|&#131070;|&#1114111;|\"'&amp;&lt;&gt;|]]&gt;|"
            "\xc3\xa9\xe4\xb8\xad"));
}

// The probe's case label-line-breaks: a carriage return is "&#13;", a line feed is written as it
// is, so that "\r\n" is "&#13;" and a new line; no carriage return reaches the file (OpenRocket on
// Windows writes its line separator "\r\n" for the line feed and at every line end, U-M8-4).
TEST(SvgBuilder, WritesALineFeedOfALabelAsItIsAndNoCarriageReturn)
{
    SvgBuilder builder;
    builder.addText(0, 0, "cr\rlf\ncrlf\r\nend", 3.0, std::nullopt);
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="3.900mm" version="1.1" viewBox="-13.500 -3.000 27.000 3.900" width="27.000mm">
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="middle" x="0.000" y="0.000">cr&#13;lf
crlf&#13;
end</text>
</svg>
)svg");
    EXPECT_EQ(text.find('\r'), std::string::npos);
}

// The probe's case label-blank: a label of spaces is written as it is (no indentation is added to
// or taken from a text).
TEST(SvgBuilder, KeepsTheSpacesOfABlankLabel)
{
    SvgBuilder builder;
    builder.addText(0, 0, "  ", 3.0, std::nullopt, "start");
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="3.900mm" version="1.1" viewBox="0.000 -3.000 3.600 3.900" width="3.600mm">
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="start" x="0.000" y="0.000">  </text>
</svg>
)svg");
}

// QtRocket's own (a Java String cannot hold it): a byte sequence that is not UTF-8 is written as
// U+FFFD, which counts as one character of the estimated width, as Java's decoder would have read
// it. (A lone surrogate makes OpenRocket's export fail, the probe's case label-lone-surrogate:
// "Invalid UTF-16 surrogate detected"; UTF-8 text cannot hold one.)
TEST(SvgBuilder, WritesMalformedUtf8OfALabelAsTheReplacementCharacter)
{
    SvgBuilder builder;
    builder.addText(0, 0, "a\xff", 3.0, std::nullopt);
    EXPECT_EQ(
        builder.text(),
        oneTextSheet(
            R"(height="3.900mm" version="1.1" viewBox="-1.800 -3.000 3.600 3.900" )"
            R"(width="3.600mm")",
            R"svg(<text fill="rgb(0,0,0)" font-size="3.000" text-anchor="middle" x="0.000" )svg"
            R"(y="0.000">)",
            "a\xef\xbf\xbd"));
}

// The probe's case attribute-escaping: an attribute value (the anchor is the only one a caller
// gives) has &, <, >, " as entities, tab, line feed and carriage return as references, an
// apostrophe as it is and a supplementary character as its reference. Decision E3 of tier 10: the
// control U+0001 is dropped (OpenRocket writes "&#1;").
TEST(SvgBuilder, EscapesAnAttributeValueAsTheJdkWithoutTheCharactersXmlForbids)
{
    SvgBuilder builder;
    builder.addText(0, 0, "a", 3.0, kRed,
                    "q\"a'amp&lt<gt>tab\tlf\ncr\rnul\x01sup" + utf8(U"\U0001F600") + "e" +
                        utf8(std::u32string{0xE9}));
    EXPECT_EQ(
        builder.text(),
        oneTextSheet(
            R"(height="3.900mm" version="1.1" viewBox="0.000 -3.000 1.800 3.900" )"
            R"(width="1.800mm")",
            R"svg(<text fill="rgb(255,0,0)" font-size="3.000" )svg"
            R"(text-anchor="q&quot;a'amp&amp;lt&lt;gt&gt;tab&#9;lf&#10;cr&#13;nulsup&#128512;e)"
            "\xc3\xa9"
            R"(" x="0.000" y="0.000">)",
            "a"));
}

// The probe's case attribute-controls: in an attribute value DEL and the C1 controls are written as
// they are (in a text they are references). Decision E3 of tier 10: U+FFFE, U+FFFF, U+0000 and
// U+001F are dropped (OpenRocket writes the first two as they are, the others as "&#0;" and
// "&#31;").
TEST(SvgBuilder, WritesTheC1ControlsOfAnAttributeValueAsTheyAre)
{
    SvgBuilder           builder;
    const std::u32string anchor{U'd', U'e',    U'l', 0x7F,   U'|', 0x80,   U'|', 0x9F,
                                U'|', 0xA0,    U'|', 0xFFFE, U'|', 0xFFFF, U'|', 0x2028,
                                U'|', 0x10000, U'|', 0x0,    U'|', 0x1F};
    builder.addText(0, 0, "a", 3.0, kRed, utf8(anchor));
    EXPECT_EQ(builder.text(),
              oneTextSheet(
                  R"(height="3.900mm" version="1.1" viewBox="0.000 -3.000 1.800 3.900" )"
                  R"(width="1.800mm")",
                  "<text fill=\"rgb(255,0,0)\" font-size=\"3.000\" text-anchor=\"del\x7f|\xc2\x80|"
                  "\xc2\x9f|\xc2\xa0|||\xe2\x80\xa8|&#65536;||\" x=\"0.000\" y=\"0.000\">",
                  "a"));
}

// ---------------------------------------------------------------------------- anchors and bounds

// The probe's case anchors: no text-anchor attribute for an empty anchor (Java's null or empty
// one), the anchor as it is otherwise; the five-argument addText() is "middle".
TEST(SvgBuilder, WritesTheAnchorUnlessItIsEmpty)
{
    SvgBuilder builder;
    builder.addText(0, 0, "abc", 3.0, std::nullopt, "");
    builder.addText(0, 0.01, "abc", 3.0, std::nullopt, {});
    builder.addText(0, 0.02, "abc", 3.0, std::nullopt, "start");
    builder.addText(0, 0.03, "abc", 3.0, std::nullopt, "end");
    builder.addText(0, 0.04, "abc", 3.0, std::nullopt);
    builder.addText(0, 0.05, "abc", 3.0, std::nullopt, "weird");
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="53.900mm" version="1.1" viewBox="-5.400 -3.000 10.800 53.900" width="10.800mm">
    <text fill="rgb(0,0,0)" font-size="3.000" x="0.000" y="0.000">abc</text>
    <text fill="rgb(0,0,0)" font-size="3.000" x="0.000" y="10.000">abc</text>
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="start" x="0.000" y="20.000">abc</text>
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="end" x="0.000" y="30.000">abc</text>
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="middle" x="0.000" y="40.000">abc</text>
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="weird" x="0.000" y="50.000">abc</text>
</svg>
)svg");
}

// The probe's cases anchor-end-bounds, anchor-middle-bounds and anchor-other-bounds: a label's box
// is length x size x 0.6 wide (4 x 3 x 0.6 = 7.2 mm), to the left of the anchor point for "end",
// centred for "middle", to the right for any other anchor ("Middle" is not "middle"); from the
// size above the baseline to 0.3 times it below.
TEST(SvgBuilder, EstimatesALabelsBoxFromItsAnchor)
{
    SvgBuilder end;
    end.addText(0, 0, "abcd", 3.0, std::nullopt, "end");
    EXPECT_EQ(end.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="3.900mm" version="1.1" viewBox="-7.200 -3.000 7.200 3.900" width="7.200mm">
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="end" x="0.000" y="0.000">abcd</text>
</svg>
)svg");
    SvgBuilder middle;
    middle.addText(0, 0, "abcd", 3.0, std::nullopt, "middle");
    EXPECT_EQ(middle.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="3.900mm" version="1.1" viewBox="-3.600 -3.000 7.200 3.900" width="7.200mm">
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="middle" x="0.000" y="0.000">abcd</text>
</svg>
)svg");
    SvgBuilder other;
    other.addText(0, 0, "abcd", 3.0, std::nullopt, "Middle");
    EXPECT_EQ(other.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="3.900mm" version="1.1" viewBox="0.000 -3.000 7.200 3.900" width="7.200mm">
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="Middle" x="0.000" y="0.000">abcd</text>
</svg>
)svg");
}

// The probe's case label-width-of-supplementary: a character beyond U+FFFF counts twice in the
// estimated width, as Java's String.length() counts its two UTF-16 code units (2 x 2 x 3 x 0.6).
TEST(SvgBuilder, CountsALabelsWidthInUtf16CodeUnits)
{
    SvgBuilder builder;
    builder.addText(0, 0, utf8(U"\U0001F600\U0001F600"), 3.0, std::nullopt, "start");
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="3.900mm" version="1.1" viewBox="0.000 -3.000 7.200 3.900" width="7.200mm">
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="start" x="0.000" y="0.000">&#128512;&#128512;</text>
</svg>
)svg");
}

// The probe's case stroke-widths: the viewBox is widened by half the widest stroke drawn with a
// colour (0.2 mm): not by one without a colour (5 mm), nor by a NaN; the label widens the extent
// upwards by its size.
TEST(SvgBuilder, WidensTheViewBoxByHalfTheWidestStrokeWithAColour)
{
    SvgBuilder builder;
    builder.addCircle(0, 0, 0.001, std::nullopt, std::nullopt, 5.0);
    builder.addCircle(0, 0, 0.001, std::nullopt, kBlack, kNaN);
    builder.addCircle(0, 0, 0.001, std::nullopt, kBlack, 0.2);
    builder.addCircle(0, 0, 0.001, std::nullopt, kBlack, 0.1);
    builder.addText(0, 0, "x", 3.0, kBlack);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="4.200mm" version="1.1" viewBox="-1.100 -3.100 2.200 4.200" width="2.200mm">
    <circle cx="0.000" cy="0.000" fill="none" r="1.000" stroke="none" stroke-width="5.000"/>
    <circle cx="0.000" cy="0.000" fill="none" r="1.000" stroke="rgb(0,0,0)" stroke-width="NaN"/>
    <circle cx="0.000" cy="0.000" fill="none" r="1.000" stroke="rgb(0,0,0)" stroke-width="0.200"/>
    <circle cx="0.000" cy="0.000" fill="none" r="1.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="middle" x="0.000" y="0.000">x</text>
</svg>
)svg");
}

// ------------------------------------------------------------------- origin and finalization

// The probe's case origin: setOrigin() and translate() move every element added afterwards (Java's
// left-to-right sums: 0.01 + 0.001 and 0.02 + -0.002, then x 1000).
TEST(SvgBuilder, TheOriginMovesEveryElement)
{
    SvgBuilder builder;
    builder.setOrigin(0.01, 0.02);
    builder.translate(0.001, -0.002);
    EXPECT_EQ(QtRocket::Strings::javaDoubleToString(builder.getOriginX()), "0.011");
    EXPECT_EQ(QtRocket::Strings::javaDoubleToString(builder.getOriginY()), "0.018000000000000002");
    builder.addPath(svgPoints({0, 0, 0.01, 0, 0, 0}), std::nullopt, kBlack, 0.1);
    builder.addCircle(0, 0, 0.001, std::nullopt, kBlack, 0.1);
    builder.addLine(0, 0, 0.001, 0.001, kBlack, 0.1);
    builder.addAnnulus(0, 0, 0.002, 0.001, std::nullopt, kBlack, 0.1);
    builder.addText(0, 0, "o", 2.0, kBlack);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="4.100mm" version="1.1" viewBox="8.950 15.950 12.100 4.100" width="12.100mm">
    <path d="M11.000,18.000 L21.000,18.000 L11.000,18.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <circle cx="11.000" cy="18.000" fill="none" r="1.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <line stroke="rgb(0,0,0)" stroke-linecap="butt" stroke-width="0.100" x1="11.000" x2="12.000" y1="18.000" y2="19.000"/>
    <path d="M13.000,18.000 A2.000,2.000 0 1,1 9.000,18.000 A2.000,2.000 0 1,1 13.000,18.000 M12.000,18.000 A1.000,1.000 0 1,0 10.000,18.000 A1.000,1.000 0 1,0 12.000,18.000 Z" fill="none" fill-rule="evenodd" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <text fill="rgb(0,0,0)" font-size="2.000" text-anchor="middle" x="11.000" y="18.000">o</text>
</svg>
)svg");
}

// The probe's case finalize-before-elements: finalizing a sheet that nothing has widened fixes its
// extent at 0, so that a circle added afterwards at 49 to 51 mm gives a sheet from 0 to 51 mm, as
// in Java.
TEST(SvgBuilder, FinalizingAnEmptySheetKeepsTheOriginInItsExtent)
{
    SvgBuilder builder;
    builder.finalizeSvg();
    EXPECT_EQ(builder.root().attribute("viewBox"), "0.000 0.000 0.000 0.000");
    builder.addCircle(0.05, 0.05, 0.001, std::nullopt, kBlack, 0.0);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="51.000mm" version="1.1" viewBox="0.000 0.000 51.000 51.000" width="51.000mm">
    <circle cx="50.000" cy="50.000" fill="none" r="1.000" stroke="rgb(0,0,0)" stroke-width="0.000"/>
</svg>
)svg");
}

// The probe's "WRITTEN TWICE same" and case element-after-a-write: the same builder gives the same
// text again, and an element added after a write is in the next text, with the extent grown.
TEST(SvgBuilder, GivesTheSameTextAgainAndFollowsLaterElements)
{
    SvgBuilder builder;
    builder.addCircle(0.05, 0.05, 0.001, std::nullopt, kBlack, 0.1);
    const std::string first = builder.text();
    EXPECT_EQ(builder.text(), first);
    builder.addCircle(0.08, 0.05, 0.001, std::nullopt, kBlack, 0.1);
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="2.100mm" version="1.1" viewBox="48.950 48.950 32.100 2.100" width="32.100mm">
    <circle cx="50.000" cy="50.000" fill="none" r="1.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="80.000" cy="50.000" fill="none" r="1.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
</svg>
)svg");
}

// ------------------------------------------------------------------------------ the model and file

// The document model: the root's attributes sorted by name (xmlns among them, written first), each
// child's attributes sorted by name with the values Java sets (not escaped), a text's label as it
// was given.
TEST(SvgBuilder, KeepsJavasDocumentModel)
{
    SvgBuilder builder;
    EXPECT_EQ(builder.root().name, "svg");
    ASSERT_EQ(builder.root().attributes.size(), 2U);
    EXPECT_EQ(builder.root().attributes.at(0).name, "version");
    EXPECT_EQ(builder.root().attributes.at(1).name, "xmlns");
    EXPECT_EQ(builder.root().attribute("xmlns"), SvgBuilder::kSvgNamespace);
    EXPECT_FALSE(builder.root().attribute("width").has_value());

    builder.addLine(0.001, 0.002, 0.003, 0.004, kRed, 0.25, SvgBuilder::LineCap::SQUARE);
    builder.addText(0, 0, "a<b&\x01", 3.0, std::nullopt, "end");
    builder.finalizeSvg();
    ASSERT_EQ(builder.root().attributes.size(), 5U);
    EXPECT_EQ(builder.root().attributes.at(0).name, "height");
    EXPECT_EQ(builder.root().attributes.at(2).name, "viewBox");
    EXPECT_EQ(builder.root().attributes.at(3).name, "width");
    ASSERT_EQ(builder.elements().size(), 2U);

    const SvgBuilder::Element& line = builder.elements().front();
    EXPECT_EQ(line.name, "line");
    ASSERT_EQ(line.attributes.size(), 7U);
    EXPECT_EQ(line.attributes.at(0).name, "stroke");
    EXPECT_EQ(line.attributes.at(1).name, "stroke-linecap");
    EXPECT_EQ(line.attributes.at(2).name, "stroke-width");
    EXPECT_EQ(line.attributes.at(6).name, "y2");
    EXPECT_EQ(line.attribute("stroke-linecap"), "square");
    EXPECT_EQ(line.attribute("stroke-width"), "0.250");
    EXPECT_EQ(line.attribute("x2"), "3.000");
    EXPECT_TRUE(line.text.empty());

    const SvgBuilder::Element& label = builder.elements().back();
    EXPECT_EQ(label.attribute("text-anchor"), "end");
    EXPECT_EQ(label.text, "a<b&\x01");
}

// LineCap.getValue().
TEST(SvgBuilder, NamesTheLineCapsAsJava)
{
    EXPECT_EQ(SvgBuilder::lineCapValue(SvgBuilder::LineCap::BUTT), "butt");
    EXPECT_EQ(SvgBuilder::lineCapValue(SvgBuilder::LineCap::ROUND), "round");
    EXPECT_EQ(SvgBuilder::lineCapValue(SvgBuilder::LineCap::SQUARE), "square");
}

// writeToFile(): the file holds text() byte for byte (UTF-8, '\n' line ends).
TEST(SvgBuilder, WritesItsTextToAFile)
{
    const QtRocket::Test::TempDir dir;
    SvgBuilder                    builder;
    builder.addCircle(0.05, 0.05, 0.001, std::nullopt, kBlack, 0.1);
    builder.addText(0.05, 0.06, "\xc3\xa9t\xc3\xa9\n", 3.0, std::nullopt);
    const std::filesystem::path file = dir.resolve("sheet.svg");
    ASSERT_TRUE(builder.writeToFile(file).has_value());
    const QtRocket::Result<std::string> written = QtRocket::readTextFile(file);
    ASSERT_TRUE(written.has_value());
    EXPECT_EQ(written.value(), builder.text());
    EXPECT_EQ(written.value().find('\r'), std::string::npos);
}

// writeToFile() into a directory that does not exist: ErrorCode::IO with FileIo's message (Java
// throws a TransformerException).
TEST(SvgBuilder, FailsToWriteIntoAMissingDirectory)
{
    const QtRocket::Test::TempDir dir;
    SvgBuilder                    builder;
    const QtRocket::Result<void>  result = builder.writeToFile(dir.resolve("missing/sheet.svg"));
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, QtRocket::ErrorCode::IO);
    EXPECT_FALSE(result.error().message.empty());
    EXPECT_FALSE(std::filesystem::exists(dir.resolve("missing")));
}

}  // namespace
