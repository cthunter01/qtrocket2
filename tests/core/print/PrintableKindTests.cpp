#include "QtRocket/print/PrintableKind.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

namespace
{

using QtRocket::descriptionKey;
using QtRocket::englishDescription;
using QtRocket::isInitiallySelected;
using QtRocket::isStageSpecific;
using QtRocket::kAllPrintableKinds;
using QtRocket::PrintableKind;
using QtRocket::printableKindFromName;
using QtRocket::printableKindName;
using QtRocket::printOrder;
using QtRocket::unstagedPrintableKinds;

/// A kind as OpenRocketPrintable declares it, with its text in messages.properties.
struct KindCase
{
    PrintableKind    kind;
    std::string_view name;
    std::string_view key;
    std::string_view english;
    bool             stageSpecific;
    int              order;
};

// OpenRocketPrintable.java:18-32 and messages.properties (OpenRocket 5f164fd0e).
constexpr std::array<KindCase, 8> kKindCases{{
    {.kind          = PrintableKind::DESIGN_REPORT,
     .name          = "DESIGN_REPORT",
     .key           = "OpenRocketPrintable.DesignReport",
     .english       = "Design Report",
     .stageSpecific = false,
     .order         = 1},
    {.kind          = PrintableKind::MONTE_CARLO_REPORT,
     .name          = "MONTE_CARLO_REPORT",
     .key           = "OpenRocketPrintable.MonteCarloReport",
     .english       = "Monte Carlo analysis report",
     .stageSpecific = false,
     .order         = 2},
    {.kind          = PrintableKind::PARTS_DETAIL,
     .name          = "PARTS_DETAIL",
     .key           = "OpenRocketPrintable.Partsdetail",
     .english       = "Parts detail",
     .stageSpecific = true,
     .order         = 3},
    {.kind          = PrintableKind::NOSE_CONE_TEMPLATE,
     .name          = "NOSE_CONE_TEMPLATE",
     .key           = "OpenRocketPrintable.Noseconetemplates",
     .english       = "Nose Cone templates",
     .stageSpecific = false,
     .order         = 4},
    {.kind          = PrintableKind::TRANSITION_TEMPLATE,
     .name          = "TRANSITION_TEMPLATE",
     .key           = "OpenRocketPrintable.Transitiontemplates",
     .english       = "Transition templates",
     .stageSpecific = false,
     .order         = 5},
    {.kind          = PrintableKind::CENTERING_RING_TEMPLATE,
     .name          = "CENTERING_RING_TEMPLATE",
     .key           = "OpenRocketPrintable.Centeringringtemplates",
     .english       = "Centering Ring templates",
     .stageSpecific = false,
     .order         = 6},
    {.kind          = PrintableKind::FIN_TEMPLATE,
     .name          = "FIN_TEMPLATE",
     .key           = "OpenRocketPrintable.Fintemplates",
     .english       = "Fin templates",
     .stageSpecific = true,
     .order         = 7},
    {.kind          = PrintableKind::FIN_MARKING_GUIDE,
     .name          = "FIN_MARKING_GUIDE",
     .key           = "OpenRocketPrintable.Finmarkingguide",
     .english       = "Fin marking guide",
     .stageSpecific = false,
     .order         = 8},
}};

void expectKindNamesAsJava(const KindCase& c)
{
    EXPECT_EQ(printableKindName(c.kind), c.name);
    EXPECT_EQ(printableKindFromName(c.name), c.kind);
    EXPECT_EQ(descriptionKey(c.kind), c.key);
    EXPECT_EQ(englishDescription(c.kind), c.english);
}

void expectKindsAsJava(std::span<const KindCase> cases)
{
    ASSERT_EQ(cases.size(), kAllPrintableKinds.size());
    for (std::size_t i = 0; i < cases.size(); ++i)
    {
        const KindCase& c = cases[i];
        SCOPED_TRACE(std::string(c.name));
        EXPECT_EQ(kAllPrintableKinds.at(i), c.kind);  // declaration order, the PDF's
        expectKindNamesAsJava(c);
        EXPECT_EQ(isStageSpecific(c.kind), c.stageSpecific);
        EXPECT_EQ(printOrder(c.kind), c.order);
    }
}

TEST(PrintableKind, KindsAreOpenRocketPrintables)
{
    expectKindsAsJava(kKindCases);
}

TEST(PrintableKind, UnstagedKindsInOrder)
{
    // getUnstaged(): every kind but the parts detail and the fin templates.
    EXPECT_EQ(unstagedPrintableKinds(),
              (std::vector<PrintableKind>{
                  PrintableKind::DESIGN_REPORT, PrintableKind::MONTE_CARLO_REPORT,
                  PrintableKind::NOSE_CONE_TEMPLATE, PrintableKind::TRANSITION_TEMPLATE,
                  PrintableKind::CENTERING_RING_TEMPLATE, PrintableKind::FIN_MARKING_GUIDE}));
}

// Port of RocketPrintTreeTest.leavesThePotentiallyExpensiveMonteCarloReportUnselectedByDefault
// (swing/src/test/java/info/openrocket/swing/gui/print/components/RocketPrintTreeTest.java).
TEST(PrintableKind, LeavesThePotentiallyExpensiveMonteCarloReportUnselectedByDefault)
{
    EXPECT_FALSE(isInitiallySelected(PrintableKind::MONTE_CARLO_REPORT));
    EXPECT_TRUE(isInitiallySelected(PrintableKind::DESIGN_REPORT));
}

TEST(PrintableKind, EveryOtherKindIsInitiallySelected)
{
    // RocketPrintTree.isInitiallySelected(): printable != MONTE_CARLO_REPORT.
    for (const PrintableKind kind : kAllPrintableKinds)
    {
        EXPECT_EQ(isInitiallySelected(kind), kind != PrintableKind::MONTE_CARLO_REPORT)
            << printableKindName(kind);
    }
}

TEST(PrintableKind, UnknownNameIsNone)
{
    EXPECT_EQ(printableKindFromName("Design Report"), std::nullopt);
    EXPECT_EQ(printableKindFromName(""), std::nullopt);
}

}  // namespace
