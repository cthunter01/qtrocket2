#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"

// RockSimXmlWriter against what JAXB writes for OpenRocket's RockSim export: the two trees of the
// goldens' text-rules (tests/data/goldens/interchange/rocksim-export/text-rules, made by
// tools/openrocket-interchange's RockSimTextRules.java) written call by call, byte for byte, and
// each rule of the writer alone. OpenRocket has no JUnit test of the marshalled text itself;
// hand-made.rkt is the tree of RockSimDocumentDTOTest.testDTO().

#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenRockSimExport.h"

namespace
{

using QtRocket::RockSimXmlWriter;
using namespace std::string_view_literals;

/// The text of the export @p file of the goldens' text-rules, or an empty one after reporting why
/// it cannot be read.
[[nodiscard]] std::string textRulesExport(std::string_view file)
{
    const QtRocket::Result<QtRocket::Test::GoldenRockSimExportCase> golden =
        QtRocket::Test::loadGoldenRockSimExportCase("text-rules");
    if (!golden)
    {
        ADD_FAILURE() << golden.error().toString();
        return {};
    }
    const QtRocket::Test::GoldenRockSimExportFile* const exported = golden->findExport(file);
    if (exported == nullptr)
    {
        ADD_FAILURE() << "text-rules has no export " << file;
        return {};
    }
    return exported->text;
}

/// What a tree of the text rules sets of a design (RocketDesignDTO's other fields are Java's
/// defaults).
struct DesignFields
{
    std::string_view name;
    int              stageCount{1};
    int              lastSerialNumber{-1};
};

/// What a tree of the text rules sets of a nose cone (NoseConeDTO's other fields are Java's
/// defaults); a name of nullopt is Java's null, which JAXB leaves out.
struct NoseConeFields
{
    std::optional<std::string_view> name{""sv};
    std::string_view                material;
    double                          knownMass{0.0};
    double                          knownCG{0.0};
    double                          calcCG{0.0};
    int                             serialNo{1};
    double                          baseDia{0.0};
};

/// RockSimDocumentDTO, RockSimDesignDTO and RocketDesignDTO down to the open Stage3Parts, in
/// the order of their propOrder.
void startDesign(RockSimXmlWriter& writer, const DesignFields& design)
{
    writer.startElement("RockSimDocument");
    writer.element("FileVersion", "4");
    writer.startElement("DesignInformation");
    writer.startElement("RocketDesign");
    writer.element("Name", design.name);
    writer.element("StageCount", design.stageCount);
    writer.element("DisplayFlags", 7);
    writer.element("ViewType", 0);
    writer.element("ViewStageCount", 3);
    writer.element("ViewTypeEdit", 0);
    writer.element("ViewStageCountEdit", 3);
    writer.element("ZoomFactor", 0.0);
    writer.element("ZoomFactorEdit", 0.0);
    writer.element("ScrollPosX", 0);
    writer.element("ScrollPosY", 0);
    writer.element("ScrollPosXEdit", 0);
    writer.element("ScrollPosYEdit", 0);
    writer.element("ThreeDFlags", 0);
    writer.element("ThreeDFlagsEdit", 0);
    writer.element("LastSerialNumber", design.lastSerialNumber);
    writer.element("Stage3Mass", 0.0);
    writer.element("Stage2Mass", 0.0);
    writer.element("Stage1Mass", 0.0);
    writer.element("Stage3CG", 0.0);
    writer.element("Stage2CGAlone", 0.0);
    writer.element("Stage1CGAlone", 0.0);
    writer.element("Stage321CG", 0.0);
    writer.element("Stage32CG", 0.0);
    writer.element("CPCalcFlags", 1);
    writer.element("CPSimFlags", 1);
    writer.element("UseKnownMass", 0);
    writer.startElement("Stage3Parts");
}

/// The end of Stage3Parts, the two empty stages and the ends of the three elements above them.
void endDesign(RockSimXmlWriter& writer)
{
    writer.endElement();
    writer.startElement("Stage2Parts");
    writer.endElement();
    writer.startElement("Stage1Parts");
    writer.endElement();
    writer.endElement();
    writer.endElement();
    writer.endElement();
}

/// A NoseConeDTO: BasePartDTO's elements, AbstractTransitionDTO's and its own.
void writeNoseCone(RockSimXmlWriter& writer, const NoseConeFields& cone)
{
    writer.startElement("NoseCone");
    writer.element("KnownMass", cone.knownMass);
    writer.element("Density", 0.0);
    writer.element("Material", cone.material);
    if (cone.name.has_value())
    {
        writer.element("Name", *cone.name);
    }
    writer.element("KnownCG", cone.knownCG);
    writer.element("UseKnownCG", 1);
    writer.element("Xb", 0.0);
    writer.element("CalcMass", 0.0);
    writer.element("CalcCG", cone.calcCG);
    writer.element("DensityType", 0);
    writer.element("RadialLoc", 0.0);
    writer.element("RadialAngle", 0.0);
    writer.element("Opacity", 1.0);
    writer.element("UseSingleColor", 1);
    writer.element("LocationMode", 0);
    writer.element("Len", 0.0);
    writer.element("FinishCode", 0);
    writer.element("SerialNo", cone.serialNo);
    writer.element("ShapeCode", 1);
    writer.element("ConstructionType", 1);
    writer.element("WallThickness", 0.0);
    writer.element("ShapeParameter", 0.0);
    writer.startElement("AttachedParts");
    writer.endElement();
    writer.element("BaseDia", cone.baseDia);
    writer.element("ShoulderLen", 0.0);
    writer.element("ShoulderOD", 0.0);
    writer.endElement();
}

/// A rule of texts.rkt: the name and the base diameter of its nose cone
/// (RockSimTextRules.cones()).
struct TextRule
{
    std::optional<std::string_view> name;
    double                          baseDia{0.0};
};

/// RockSimTextRules.cones(), in their order: the texts as QtRocket's export is given them, the
/// characters XML 1.0 forbids included.
[[nodiscard]] std::vector<TextRule> textRules()
{
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    return {
        {.name = "Plain"sv, .baseDia = 0.0},
        {.name = R"("double" and 'single' quotes)"sv, .baseDia = -0.0},
        {.name = "a tab\tinside"sv, .baseDia = 1.0E-4},
        {.name = "a line\nfeed"sv, .baseDia = 0.001},
        {.name = "a carriage\rreturn and a pair\r\nof both"sv, .baseDia = 9999999.0},
        {.name = "fish & chips <b>bold</b> a > b"sv, .baseDia = 1.0E7},
        {.name    = "the end of a CDATA section ]]> in a text"sv,
         .baseDia = std::numeric_limits<double>::denorm_min()},
        {.name = "  outer blanks  "sv, .baseDia = std::numeric_limits<double>::quiet_NaN()},
        {.name = ""sv, .baseDia = kInfinity},
        {.name = std::nullopt, .baseDia = -kInfinity},
        {.name = "caf\xC3\xA9"sv, .baseDia = 1.0},
        {.name = "rocket \xF0\x9F\x9A\x80"sv, .baseDia = -1.5},
        {.name    = "delete\x7F"
                    "d"sv,
         .baseDia = 0.1},
        {.name    = "next\xC2\x85"
                    "line"sv,
         .baseDia = 123456.789},
        {.name    = "start of heading\x01"
                    "removed"sv,
         .baseDia = 100.0},
        {.name    = "unit separator\x1F"
                    "removed"sv,
         .baseDia = 2.6E10},
        {.name    = "noncharacter FFFE\xEF\xBF\xBE"
                    "removed"sv,
         .baseDia = 3.0E-4},
        {.name    = "noncharacter FFFF\xEF\xBF\xBF"
                    "removed"sv,
         .baseDia = 980.0},
        {.name = "nul\0removed"sv, .baseDia = std::numeric_limits<double>::max()},
        {.name = "an entity &amp; a reference &#65; stay texts"sv, .baseDia = -1.0E-4},
    };
}

/// texts.rkt: a nose cone per rule, the first with a material, a mass and a CG of its own.
void writeTextRules(RockSimXmlWriter& writer)
{
    const std::vector<TextRule> rules = textRules();
    startDesign(writer, {.name             = R"(Texts & <doubles> "as JAXB writes them")",
                         .stageCount       = 1,
                         .lastSerialNumber = static_cast<int>(rules.size())});
    int serialNo = 0;
    for (const TextRule& rule : rules)
    {
        ++serialNo;
        const bool first = serialNo == 1;
        writeNoseCone(writer, {.name      = rule.name,
                               .material  = first ? R"(Oak & "ash" <ply>)"sv : ""sv,
                               .knownMass = first ? 12.5 : 0.0,
                               .knownCG   = first ? -0.0 : 0.0,
                               .calcCG    = 0.0,
                               .serialNo  = serialNo,
                               .baseDia   = rule.baseDia});
    }
    endDesign(writer);
}

/// What one element() of @p text writes.
[[nodiscard]] std::string writtenText(std::string_view text)
{
    RockSimXmlWriter writer;
    writer.element("Name", text);
    return writer.text();
}

/// What one element() of @p value writes.
[[nodiscard]] std::string writtenDouble(double value)
{
    RockSimXmlWriter writer;
    writer.element("Len", value);
    return writer.text();
}

/// Whether a writer that wrote @p value alone says it wrote a NaN or an infinity.
[[nodiscard]] bool tellsNonFinite(double value)
{
    RockSimXmlWriter writer;
    writer.element("Len", value);
    return writer.wroteNonFinite();
}

/// How many characters a writer that wrote @p text alone dropped.
[[nodiscard]] std::size_t droppedOf(std::string_view text)
{
    RockSimXmlWriter writer;
    writer.element("Name", text);
    return writer.droppedCharacters();
}

// ============================================================================== the goldens

// The tree of RockSimDocumentDTOTest.testDTO() (a design named Test whose first stage holds a
// nose cone with a base diameter of 10 and a calculated CG of 1.3), as JAXB marshals it for
// RockSimSaver: every byte.
TEST(RockSimXmlWriter, WritesTheHandMadeTreeAsJaxbDoes)
{
    RockSimXmlWriter writer;
    startDesign(writer, {.name = "Test", .stageCount = 1, .lastSerialNumber = -1});
    writeNoseCone(writer, {.name      = ""sv,
                           .material  = ""sv,
                           .knownMass = 0.0,
                           .knownCG   = 0.0,
                           .calcCG    = 1.3,
                           .serialNo  = 1,
                           .baseDia   = 10.0});
    endDesign(writer);

    const std::string expected = textRulesExport("hand-made.rkt");
    ASSERT_FALSE(expected.empty());
    EXPECT_EQ(writer.text(), expected);
    EXPECT_EQ(writer.depth(), 0U);
    EXPECT_EQ(writer.droppedCharacters(), 0U);
    EXPECT_FALSE(writer.wroteNonFinite());
}

// A nose cone per rule of a text and of a double, as JAXB marshals them with QtRocket's fix (the
// characters XML 1.0 forbids removed): every byte. The five forbidden characters are counted, and
// the NaN and the infinities are told.
TEST(RockSimXmlWriter, WritesTheTextRulesAsJaxbDoes)
{
    RockSimXmlWriter writer;
    writeTextRules(writer);

    const std::string expected = textRulesExport("texts.rkt");
    ASSERT_FALSE(expected.empty());
    EXPECT_EQ(writer.text(), expected);
    EXPECT_EQ(writer.depth(), 0U);
    EXPECT_EQ(writer.droppedCharacters(), 5U);
    EXPECT_TRUE(writer.wroteNonFinite());
}

// ============================================================================== the layout

TEST(RockSimXmlWriter, ANewWriterHasWrittenNothing)
{
    const RockSimXmlWriter writer;
    EXPECT_EQ(writer.text(), "");
    EXPECT_EQ(writer.depth(), 0U);
    EXPECT_EQ(writer.droppedCharacters(), 0U);
    EXPECT_FALSE(writer.wroteNonFinite());
}

// No XML declaration, no byte order mark, and nothing after the last tag: no final line feed.
TEST(RockSimXmlWriter, TheTextIsTheElementsAlone)
{
    RockSimXmlWriter writer;
    writer.startElement("RockSimDocument");
    writer.element("FileVersion", "4");
    writer.endElement();
    EXPECT_EQ(writer.text(),
              "<RockSimDocument>\n    <FileVersion>4</FileVersion>\n</RockSimDocument>");
}

// An element without content is one tag (JAXB's empty wrapper), at any depth and as the root.
TEST(RockSimXmlWriter, AnElementWithNothingInItIsOneTag)
{
    RockSimXmlWriter root;
    root.startElement("AttachedParts");
    root.endElement();
    EXPECT_EQ(root.text(), "<AttachedParts/>");

    RockSimXmlWriter nested;
    nested.startElement("NoseCone");
    nested.startElement("AttachedParts");
    nested.endElement();
    nested.endElement();
    EXPECT_EQ(nested.text(), "<NoseCone>\n    <AttachedParts/>\n</NoseCone>");
}

// An empty text is a start and an end tag (JAXB's empty String), not the one tag of an empty
// wrapper.
TEST(RockSimXmlWriter, AnEmptyTextIsAStartAndAnEndTag)
{
    EXPECT_EQ(writtenText(""), "<Name></Name>");
}

// Four blanks per level; an element with content ends on a line of its own, at its own level.
TEST(RockSimXmlWriter, EachLevelIsIndentedByFourBlanks)
{
    RockSimXmlWriter writer;
    writer.startElement("A");
    EXPECT_EQ(writer.depth(), 1U);
    writer.startElement("B");
    writer.startElement("C");
    EXPECT_EQ(writer.depth(), 3U);
    writer.element("D", 1);
    writer.startElement("E");
    writer.endElement();
    writer.endElement();
    writer.element("F", "f");
    writer.endElement();
    writer.endElement();
    EXPECT_EQ(writer.depth(), 0U);
    EXPECT_EQ(writer.text(),
              "<A>\n"
              "    <B>\n"
              "        <C>\n"
              "            <D>1</D>\n"
              "            <E/>\n"
              "        </C>\n"
              "        <F>f</F>\n"
              "    </B>\n"
              "</A>");
}

// A fragment: JAXB marshals one root, but nothing here needs one.
TEST(RockSimXmlWriter, ElementsFollowEachOtherAtOneLevel)
{
    RockSimXmlWriter writer;
    writer.element("A", 1);
    writer.startElement("B");
    writer.endElement();
    writer.element("C", "c");
    EXPECT_EQ(writer.text(), "<A>1</A>\n<B/>\n<C>c</C>");
}

// A programming error: there is no element to close.
TEST(RockSimXmlWriter, ClosingWithoutAnOpenElementIsABug)
{
    RockSimXmlWriter writer;
    EXPECT_THROW(writer.endElement(), QtRocket::BugError);
    writer.startElement("A");
    writer.endElement();
    EXPECT_THROW(writer.endElement(), QtRocket::BugError);
    EXPECT_EQ(writer.text(), "<A/>");
}

// ============================================================================== the texts

TEST(RockSimXmlWriter, AnAmpersandAndTheAngleBracketsAreEntities)
{
    EXPECT_EQ(writtenText("a & b"), "<Name>a &amp; b</Name>");
    EXPECT_EQ(writtenText("a < b"), "<Name>a &lt; b</Name>");
    EXPECT_EQ(writtenText("a > b"), "<Name>a &gt; b</Name>");
    EXPECT_EQ(writtenText("]]>"), "<Name>]]&gt;</Name>");
    EXPECT_EQ(writtenText("<&>"), "<Name>&lt;&amp;&gt;</Name>");
    // What looks like an entity or a reference is a text: its ampersand is escaped.
    EXPECT_EQ(writtenText("&amp; &#65;"), "<Name>&amp;amp; &amp;#65;</Name>");
}

TEST(RockSimXmlWriter, ACarriageReturnIsACharacterReference)
{
    EXPECT_EQ(writtenText("a\rb"), "<Name>a&#13;b</Name>");
    EXPECT_EQ(writtenText("a\r\nb"), "<Name>a&#13;\nb</Name>");
}

// Quotes, a tab, a line feed (the continuation line is not indented) and blanks stay.
TEST(RockSimXmlWriter, QuotesTabsLineFeedsAndBlanksStay)
{
    EXPECT_EQ(writtenText(R"("double" and 'single')"), R"(<Name>"double" and 'single'</Name>)");
    EXPECT_EQ(writtenText("a\tb"), "<Name>a\tb</Name>");
    EXPECT_EQ(writtenText("  a  b  "), "<Name>  a  b  </Name>");

    RockSimXmlWriter writer;
    writer.startElement("NoseCone");
    writer.element("Name", "a line\nfeed");
    writer.endElement();
    EXPECT_EQ(writer.text(), "<NoseCone>\n    <Name>a line\nfeed</Name>\n</NoseCone>");
}

// Every other character is written as it is, in UTF-8: non-ASCII characters, one outside the
// Basic Multilingual Plane, U+007F and U+0085.
TEST(RockSimXmlWriter, OtherCharactersAreWrittenAsTheyAre)
{
    EXPECT_EQ(writtenText("caf\xC3\xA9"), "<Name>caf\xC3\xA9</Name>");
    EXPECT_EQ(writtenText("\xF0\x9F\x9A\x80"), "<Name>\xF0\x9F\x9A\x80</Name>");
    EXPECT_EQ(writtenText("a\x7F"
                          "b"),
              "<Name>a\x7F"
              "b</Name>");
    EXPECT_EQ(writtenText("a\xC2\x85"
                          "b"),
              "<Name>a\xC2\x85"
              "b</Name>");
    EXPECT_EQ(droppedOf("caf\xC3\xA9 \xF0\x9F\x9A\x80 \x7F \xC2\x85 \t\n\r"), 0U);
}

// The characters XML 1.0 forbids in a document are dropped and counted: those below U+0020
// other than tab, line feed and carriage return, and U+FFFE and U+FFFF (JAXB writes them as
// they are, and no reader opens the file).
TEST(RockSimXmlWriter, ForbiddenCharactersAreDroppedAndCounted)
{
    EXPECT_EQ(writtenText("a\x01"
                          "b"),
              "<Name>ab</Name>");
    EXPECT_EQ(writtenText("a\x1F"
                          "b"),
              "<Name>ab</Name>");
    EXPECT_EQ(writtenText("a\0b"sv), "<Name>ab</Name>");
    EXPECT_EQ(writtenText("a\xEF\xBF\xBE"
                          "b"),
              "<Name>ab</Name>");
    EXPECT_EQ(writtenText("a\xEF\xBF\xBF"
                          "b"),
              "<Name>ab</Name>");
    // U+FFFD, the character before them, stays.
    EXPECT_EQ(writtenText("a\xEF\xBF\xBD"
                          "b"),
              "<Name>a\xEF\xBF\xBD"
              "b</Name>");

    EXPECT_EQ(droppedOf("plain"), 0U);
    EXPECT_EQ(droppedOf("a\x01"
                        "b"),
              1U);
    EXPECT_EQ(droppedOf("\x01\x02\x1F"), 3U);
    EXPECT_EQ(droppedOf("\xEF\xBF\xBE\xEF\xBF\xBF"), 2U);
}

// droppedCharacters() counts over every text the writer was given.
TEST(RockSimXmlWriter, TheDroppedCharactersAddUp)
{
    RockSimXmlWriter writer;
    writer.element("Name", "a\x01");
    EXPECT_EQ(writer.droppedCharacters(), 1U);
    writer.element("Material", "plain");
    EXPECT_EQ(writer.droppedCharacters(), 1U);
    writer.element("Comments", "\x02\x03");
    EXPECT_EQ(writer.droppedCharacters(), 3U);
    writer.element("Len", 1.0);
    writer.element("SerialNo", 1);
    EXPECT_EQ(writer.droppedCharacters(), 3U);
    EXPECT_EQ(writer.text(),
              "<Name>a</Name>\n<Material>plain</Material>\n<Comments></Comments>\n"
              "<Len>1.0</Len>\n<SerialNo>1</SerialNo>");
}

// A byte sequence that is not well-formed UTF-8 becomes U+FFFD, as Java's decoder reads it; it is
// not a dropped character.
TEST(RockSimXmlWriter, InvalidUtf8BecomesTheReplacementCharacter)
{
    EXPECT_EQ(writtenText("a\xFF"
                          "b"),
              "<Name>a\xEF\xBF\xBD"
              "b</Name>");
    // A lead byte without its continuation; an encoded surrogate, whose three bytes are one.
    EXPECT_EQ(writtenText("caf\xC3"), "<Name>caf\xEF\xBF\xBD</Name>");
    EXPECT_EQ(writtenText("\xED\xA0\x80"), "<Name>\xEF\xBF\xBD</Name>");
    EXPECT_EQ(droppedOf("a\xFF"
                        "b"),
              0U);
}

// ============================================================================== the numbers

// Double.toString(): the plain notation from 0.001 up to 10^7, the scientific one outside, the
// shortest digits that give the double back.
TEST(RockSimXmlWriter, ADoubleIsJavasDoubleToString)
{
    EXPECT_EQ(writtenDouble(0.0), "<Len>0.0</Len>");
    EXPECT_EQ(writtenDouble(-0.0), "<Len>-0.0</Len>");
    EXPECT_EQ(writtenDouble(1.0), "<Len>1.0</Len>");
    EXPECT_EQ(writtenDouble(-1.5), "<Len>-1.5</Len>");
    EXPECT_EQ(writtenDouble(0.1), "<Len>0.1</Len>");
    EXPECT_EQ(writtenDouble(10.0), "<Len>10.0</Len>");
    EXPECT_EQ(writtenDouble(100.0), "<Len>100.0</Len>");
    EXPECT_EQ(writtenDouble(980.0), "<Len>980.0</Len>");
    EXPECT_EQ(writtenDouble(123456.789), "<Len>123456.789</Len>");
    EXPECT_EQ(writtenDouble(0.001), "<Len>0.001</Len>");
    EXPECT_EQ(writtenDouble(1.0E-4), "<Len>1.0E-4</Len>");
    EXPECT_EQ(writtenDouble(-1.0E-4), "<Len>-1.0E-4</Len>");
    EXPECT_EQ(writtenDouble(3.0E-4), "<Len>3.0E-4</Len>");
    EXPECT_EQ(writtenDouble(9999999.0), "<Len>9999999.0</Len>");
    EXPECT_EQ(writtenDouble(1.0E7), "<Len>1.0E7</Len>");
    EXPECT_EQ(writtenDouble(2.6E10), "<Len>2.6E10</Len>");
    EXPECT_EQ(writtenDouble(0.006700000000000001), "<Len>0.006700000000000001</Len>");
    EXPECT_EQ(writtenDouble(103.87720099084208), "<Len>103.87720099084208</Len>");
    EXPECT_EQ(writtenDouble(std::numeric_limits<double>::denorm_min()), "<Len>4.9E-324</Len>");
    EXPECT_EQ(writtenDouble(std::numeric_limits<double>::max()),
              "<Len>1.7976931348623157E308</Len>");
}

// JAXB prints an xsd:double: INF and -INF where Double.toString() says Infinity, and NaN.
TEST(RockSimXmlWriter, TheInfinitiesAreInfAndANaNIsNaN)
{
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    EXPECT_EQ(writtenDouble(kInfinity), "<Len>INF</Len>");
    EXPECT_EQ(writtenDouble(-kInfinity), "<Len>-INF</Len>");
    EXPECT_EQ(writtenDouble(std::numeric_limits<double>::quiet_NaN()), "<Len>NaN</Len>");
    EXPECT_EQ(writtenDouble(-std::numeric_limits<double>::quiet_NaN()), "<Len>NaN</Len>");
}

// wroteNonFinite() tells a NaN or an infinity, and stays told.
TEST(RockSimXmlWriter, TellsThatItWroteANumberThatIsNone)
{
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    EXPECT_FALSE(tellsNonFinite(0.0));
    EXPECT_FALSE(tellsNonFinite(-0.0));
    EXPECT_FALSE(tellsNonFinite(std::numeric_limits<double>::denorm_min()));
    EXPECT_FALSE(tellsNonFinite(std::numeric_limits<double>::max()));
    EXPECT_TRUE(tellsNonFinite(kInfinity));
    EXPECT_TRUE(tellsNonFinite(-kInfinity));
    EXPECT_TRUE(tellsNonFinite(std::numeric_limits<double>::quiet_NaN()));

    RockSimXmlWriter writer;
    writer.element("Name", "NaN");
    writer.element("SerialNo", 1);
    EXPECT_FALSE(writer.wroteNonFinite());
    writer.element("Len", kInfinity);
    EXPECT_TRUE(writer.wroteNonFinite());
    writer.element("Len", 1.0);
    EXPECT_TRUE(writer.wroteNonFinite());
}

/// Whether a writer that was told the numbers @p values says that it wrote one that is none.
[[nodiscard]] bool tellsNonFiniteOf(const std::vector<double>& values)
{
    RockSimXmlWriter writer;
    writer.noteNumbers(values);
    EXPECT_EQ(writer.text(), "");
    return writer.wroteNonFinite();
}

// The numbers of a list are a text to the writer: noteNumbers() takes note of a NaN or an
// infinity among them, wherever it stands, and writes nothing.
TEST(RockSimXmlWriter, TakesNoteOfTheNumbersOfAList)
{
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
    EXPECT_FALSE(tellsNonFiniteOf({}));
    EXPECT_FALSE(tellsNonFiniteOf({0.0, -0.0, std::numeric_limits<double>::max()}));
    EXPECT_TRUE(tellsNonFiniteOf({kInfinity, 1.0, 2.0}));
    EXPECT_TRUE(tellsNonFiniteOf({1.0, -kInfinity, 2.0}));
    EXPECT_TRUE(tellsNonFiniteOf({1.0, 2.0, kNaN}));

    // Finite numbers do not take back what was noted.
    RockSimXmlWriter writer;
    writer.element("PointList", "NaN,0.0|");
    EXPECT_FALSE(writer.wroteNonFinite());
    writer.noteNumbers(std::vector<double>{kNaN, 0.0});
    EXPECT_TRUE(writer.wroteNonFinite());
    writer.noteNumbers(std::vector<double>{1.0});
    EXPECT_TRUE(writer.wroteNonFinite());
    EXPECT_EQ(writer.text(), "<PointList>NaN,0.0|</PointList>");
}

// An int is its decimal digits, as Java's Integer.toString().
TEST(RockSimXmlWriter, AnIntIsItsDecimalDigits)
{
    RockSimXmlWriter writer;
    writer.element("SerialNo", 0);
    writer.element("SerialNo", 42);
    writer.element("LastSerialNumber", -1);
    writer.element("Max", std::numeric_limits<int>::max());
    writer.element("Min", std::numeric_limits<int>::min());
    EXPECT_EQ(writer.text(),
              "<SerialNo>0</SerialNo>\n<SerialNo>42</SerialNo>\n"
              "<LastSerialNumber>-1</LastSerialNumber>\n<Max>2147483647</Max>\n"
              "<Min>-2147483648</Min>");
    EXPECT_FALSE(writer.wroteNonFinite());
}

}  // namespace
