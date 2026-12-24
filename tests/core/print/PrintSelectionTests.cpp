#include "QtRocket/print/PrintSelection.h"

#include <optional>
#include <set>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/PrintableKind.h"

namespace
{

using QtRocket::PrintableKind;
using QtRocket::PrintSelection;
using Entry = PrintSelection::Entry;

TEST(PrintSelection, StartsEmpty)
{
    const PrintSelection selection;
    EXPECT_TRUE(selection.empty());
    EXPECT_TRUE(selection.entries().empty());
    EXPECT_FALSE(selection.contains(PrintableKind::DESIGN_REPORT));
    EXPECT_EQ(selection.stagesOf(PrintableKind::FIN_TEMPLATE), std::nullopt);
}

TEST(PrintSelection, EntriesComeInTheKindsOrder)
{
    // PrintableContext keeps a TreeMap keyed by the enum: whatever order the dialog adds the
    // kinds in, they come out in declaration order, the order of the PDF.
    PrintSelection selection;
    selection.add(std::nullopt, PrintableKind::FIN_MARKING_GUIDE);
    selection.add(1, PrintableKind::FIN_TEMPLATE);
    selection.add(std::nullopt, PrintableKind::DESIGN_REPORT);
    selection.add(0, PrintableKind::FIN_TEMPLATE);
    selection.add(0, PrintableKind::PARTS_DETAIL);
    EXPECT_EQ(selection.entries(),
              (std::vector<Entry>{{.kind = PrintableKind::DESIGN_REPORT, .stages = {}},
                                  {.kind = PrintableKind::PARTS_DETAIL, .stages = {0}},
                                  {.kind = PrintableKind::FIN_TEMPLATE, .stages = {0, 1}},
                                  {.kind = PrintableKind::FIN_MARKING_GUIDE, .stages = {}}}));
}

TEST(PrintSelection, AStageIsAddedOnce)
{
    // add(stage, printable): computeIfAbsent and a TreeSet; a null stage adds the kind alone.
    PrintSelection selection;
    selection.add(2, PrintableKind::FIN_TEMPLATE);
    selection.add(2, PrintableKind::FIN_TEMPLATE);
    selection.add(std::nullopt, PrintableKind::FIN_TEMPLATE);
    EXPECT_TRUE(selection.contains(PrintableKind::FIN_TEMPLATE));
    EXPECT_EQ(selection.stagesOf(PrintableKind::FIN_TEMPLATE), (std::set<int>{2}));
    selection.add(std::nullopt, PrintableKind::NOSE_CONE_TEMPLATE);
    EXPECT_EQ(selection.stagesOf(PrintableKind::NOSE_CONE_TEMPLATE), std::set<int>{});
    EXPECT_FALSE(selection.empty());
}

}  // namespace
