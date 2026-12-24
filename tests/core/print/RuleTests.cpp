#include "QtRocket/print/Rule.h"

#include <array>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/PrintItem.h"
#include "print/PrintItemTranscript.h"

// The rule printed with the templates against OpenRocket's (commit 5f164fd0e): its 75 drawing
// calls with the horizontal rule at the bottom, as the print-templates scout's probe recorded them
// (PrintTemplatesProbe of the Milestone 8 scouting: "Rule BOTTOM drawing"; the golden family
// print-templates' rule.json holds the same calls), and at the top, as the probe part-templates of
// tools/openrocket-print/probes prints them; exactly (integer coordinates).

namespace
{

using QtRocket::PrintItem;
using QtRocket::Rule;
using QtRocket::Test::itemMatchesTranscript;
using QtRocket::Test::itemsMatchTranscript;

constexpr auto kBottomRule = std::to_array<std::string_view>({
    R"(text "in  cm" at 6,40 rot=0 font=sanserif/0/10 awtWidth=29 awtHeight=14 color=0,0,0)",
    R"(text "cm" at 170,188 rot=0 font=sanserif/0/10 awtWidth=14 awtHeight=14 color=0,0,0)",
    R"(text "in" at 170,202 rot=0 font=sanserif/0/10 awtWidth=9 awtHeight=14 color=0,0,0)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 20,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 14,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,172 L 14,172)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,154 L 14,154)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,136 L 14,136)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,118 L 14,118)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,100 L 14,100)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,82 L 14,82)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,64 L 14,64)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 14,46)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 11,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,154 L 11,154)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,118 L 11,118)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,82 L 11,82)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 11,46)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 6,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,118 L 6,118)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 6,46)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 164,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 20,196)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 38,190 L 38,196)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 56,190 L 56,196)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 74,190 L 74,196)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 92,190 L 92,196)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 110,190 L 110,196)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 128,190 L 128,196)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 146,190 L 146,196)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 164,190 L 164,196)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 20,199)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 56,190 L 56,199)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 92,190 L 92,199)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 128,190 L 128,199)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 164,190 L 164,199)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 20,204)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 92,190 L 92,204)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 164,190 L 164,204)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 20,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 29,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,175 L 29,175)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,161 L 29,161)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,147 L 29,147)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,133 L 29,133)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,119 L 29,119)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,104 L 29,104)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,90 L 29,90)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,76 L 29,76)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,62 L 29,62)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,48 L 29,48)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 34,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,161 L 34,161)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,133 L 34,133)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,104 L 34,104)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,76 L 34,76)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,48 L 34,48)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 164,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 20,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 34,190 L 34,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 48,190 L 48,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 62,190 L 62,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 76,190 L 76,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 90,190 L 90,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 105,190 L 105,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 119,190 L 119,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 133,190 L 133,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 147,190 L 147,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 161,190 L 161,181)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 20,176)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 48,190 L 48,176)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 76,190 L 76,176)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 105,190 L 105,176)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 133,190 L 133,176)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 161,190 L 161,176)",
});

constexpr auto kTopRule = std::to_array<std::string_view>({
    R"(text "in  cm" at 6,204 rot=0 font=sanserif/0/10 awtWidth=29 awtHeight=14 color=0,0,0)",
    R"(text "in" at 168,44 rot=0 font=sanserif/0/10 awtWidth=9 awtHeight=14 color=0,0,0)",
    R"(text "cm" at 168,58 rot=0 font=sanserif/0/10 awtWidth=14 awtHeight=14 color=0,0,0)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 20,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 14,46)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,64 L 14,64)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,82 L 14,82)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,100 L 14,100)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,118 L 14,118)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,136 L 14,136)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,154 L 14,154)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,172 L 14,172)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 14,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 11,46)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,82 L 11,82)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,118 L 11,118)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,154 L 11,154)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 11,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 6,46)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,118 L 6,118)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,190 L 6,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 164,46)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 20,40)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 38,46 L 38,40)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 56,46 L 56,40)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 74,46 L 74,40)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 92,46 L 92,40)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 110,46 L 110,40)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 128,46 L 128,40)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 146,46 L 146,40)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 164,46 L 164,40)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 20,37)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 56,46 L 56,37)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 92,46 L 92,37)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 128,46 L 128,37)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 164,46 L 164,37)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 20,32)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 92,46 L 92,32)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 164,46 L 164,32)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 20,190)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 29,46)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,60 L 29,60)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,74 L 29,74)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,88 L 29,88)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,102 L 29,102)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,116 L 29,116)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,131 L 29,131)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,145 L 29,145)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,159 L 29,159)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,173 L 29,173)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,187 L 29,187)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 34,46)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,74 L 34,74)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,102 L 34,102)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,131 L 34,131)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,159 L 34,159)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,187 L 34,187)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 164,46)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 20,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 34,46 L 34,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 48,46 L 48,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 62,46 L 62,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 76,46 L 76,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 90,46 L 90,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 105,46 L 105,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 119,46 L 119,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 133,46 L 133,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 147,46 L 147,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 161,46 L 161,55)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 20,46 L 20,60)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 48,46 L 48,60)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 76,46 L 76,60)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 105,46 L 105,60)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 133,46 L 133,60)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 161,46 L 161,60)",
});

TEST(Rule, ItsSizeIsTwoInchesAndThirtyTwoPoints)
{
    // (int) INCHES.toPoints(2) + 32, whichever the orientation.
    EXPECT_EQ(Rule(Rule::Orientation::BOTTOM).getWidth(), 176);
    EXPECT_EQ(Rule(Rule::Orientation::BOTTOM).getHeight(), 176);
    EXPECT_EQ(Rule(Rule::Orientation::TOP).getWidth(), 176);
    EXPECT_EQ(Rule(Rule::Orientation::TOP).getHeight(), 176);
}

TEST(Rule, AtTheBottomItIsOpenRockets)
{
    // The labels first, then the inch rules (ticks every 18 points, 6, 9 and 14 long) and the
    // centimetre rules (ticks at the int cast of every 5 mm, 9 and 14 long), to y = 204.
    EXPECT_TRUE(
        itemsMatchTranscript(Rule(Rule::Orientation::BOTTOM).paintComponent(), kBottomRule, 0.0));
}

TEST(Rule, AtTheTopItIsOpenRockets)
{
    EXPECT_TRUE(itemsMatchTranscript(Rule(Rule::Orientation::TOP).paintComponent(), kTopRule, 0.0));
}

TEST(Rule, ItsLabelsAreTheFixedTexts)
{
    // Java's literals, without keys: the GUI shows them through tr().
    const std::vector<PrintItem> items = Rule(Rule::Orientation::BOTTOM).paintComponent();
    ASSERT_GE(items.size(), 3U);
    EXPECT_EQ(items[0].text(), PrintItem::Text::RULE_IN_CM);
    EXPECT_EQ(items[1].text(), PrintItem::Text::RULE_CM);
    EXPECT_EQ(items[2].text(), PrintItem::Text::RULE_IN);
    EXPECT_EQ(items[0].pointSize(), 10.0F);
}

TEST(Rule, AtAnOffsetEveryCallMovesByIt)
{
    // The probe part-templates: the first and the last call of each orientation at the offset
    // (256, 221).
    Rule bottom(Rule::Orientation::BOTTOM);
    bottom.setPrintOffset(256, 221);
    const std::vector<PrintItem> bottomItems = bottom.print();
    ASSERT_EQ(bottomItems.size(), 75U);
    EXPECT_TRUE(itemMatchesTranscript(
        bottomItems.front(),
        R"(text "in  cm" at 262,261 rot=0 font=sanserif/0/10 awtWidth=29 awtHeight=14 color=0,0,0)",
        0.0));
    EXPECT_TRUE(itemMatchesTranscript(
        bottomItems.back(), R"(line w=1 cap=2 join=0 color=0,0,0 : M 417,411 L 417,397)", 0.0));
    Rule top(Rule::Orientation::TOP);
    top.setPrintOffset(256, 221);
    const std::vector<PrintItem> topItems = top.print();
    ASSERT_EQ(topItems.size(), 75U);
    EXPECT_TRUE(itemMatchesTranscript(
        topItems.front(),
        R"(text "in  cm" at 262,425 rot=0 font=sanserif/0/10 awtWidth=29 awtHeight=14 color=0,0,0)",
        0.0));
    EXPECT_TRUE(itemMatchesTranscript(
        topItems.back(), R"(line w=1 cap=2 join=0 color=0,0,0 : M 417,267 L 417,281)", 0.0));
}

}  // namespace
