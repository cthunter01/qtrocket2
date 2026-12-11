// A table whose header's tool tips a provider gives by model column (Java: HeaderToolTipTable).
//
// Expectations marked "probe" are OpenRocket's own results, printed by the Java probe
// tools/openrocket-probes/shared-widgets (SharedWidgetsProbe, its expected.txt, HEADER lines).

#include "QtRocket/gui/widgets/HeaderToolTipTable.h"

#include <QCoreApplication>
#include <QEvent>
#include <QHeaderView>
#include <QHelpEvent>
#include <QPoint>
#include <QStandardItemModel>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QToolTip>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using HeaderToolTipTableTest = Test::GuiTest;

/// An empty table model with the columns @p names (Java: DefaultTableModel(new Object[0][0],
/// names)).
class ColumnsModel
{
public:
    explicit ColumnsModel(const QStringList& names) : m_model(0, static_cast<int>(names.size()))
    {
        m_model.setHorizontalHeaderLabels(names);
    }

    [[nodiscard]] QStandardItemModel* get() noexcept { return &m_model; }

private:
    QStandardItemModel m_model;
};

/// The probe's provider: a tool tip for the first two model columns, none for another.
[[nodiscard]] QString probeToolTip(int column)
{
    if (column == 0)
    {
        return QStringLiteral("First tooltip");
    }
    return column == 1 ? QStringLiteral("Second tooltip") : QString();
}

/// Sets every section of @p table's header to 75 pixels, as the Java test does.
void setSectionWidths(const HeaderToolTipTable& table)
{
    QHeaderView* const header = table.horizontalHeader();
    for (int section = 0; section < header->count(); ++section)
    {
        header->resizeSection(section, 75);
    }
}

// Port of HeaderToolTipTableTest.testHeaderTooltipFollowsTheModelColumnWhenColumnsAreReordered
// (swing gui/widgets/HeaderToolTipTableTest.java).
TEST_F(HeaderToolTipTableTest, HeaderTooltipFollowsTheModelColumnWhenColumnsAreReordered)
{
    ColumnsModel             model({QStringLiteral("First"), QStringLiteral("Second")});
    const HeaderToolTipTable table(model.get(), [](int column) {
        return column == 0 ? QStringLiteral("First tooltip") : QStringLiteral("Second tooltip");
    });
    setSectionWidths(table);

    EXPECT_EQ(table.headerToolTipAt(10), QStringLiteral("First tooltip"));
    table.horizontalHeader()->moveSection(0, 1);
    EXPECT_EQ(table.headerToolTipAt(10), QStringLiteral("Second tooltip"));
}

TEST_F(HeaderToolTipTableTest, GivesNoTooltipWhereThereIsNoneOrNoColumn)
{
    // probe: HEADER at 10: First tooltip; at 100: Second tooltip; at 160: null; at 400: null;
    // column 0 moved to 1: at 10: Second tooltip; at 100: First tooltip.
    ColumnsModel model(
        {QStringLiteral("First"), QStringLiteral("Second"), QStringLiteral("Third")});
    const HeaderToolTipTable table(model.get(), probeToolTip);
    setSectionWidths(table);
    EXPECT_EQ(table.headerToolTipAt(10), QStringLiteral("First tooltip"));
    EXPECT_EQ(table.headerToolTipAt(100), QStringLiteral("Second tooltip"));
    EXPECT_EQ(table.headerToolTipAt(160), QString());
    EXPECT_EQ(table.headerToolTipAt(400), QString());
    table.horizontalHeader()->moveSection(0, 1);
    EXPECT_EQ(table.headerToolTipAt(10), QStringLiteral("Second tooltip"));
    EXPECT_EQ(table.headerToolTipAt(100), QStringLiteral("First tooltip"));
}

TEST_F(HeaderToolTipTableTest, WithoutAProviderGivesNoTooltip)
{
    // probe: HEADER without a provider at 10: null.
    ColumnsModel             model({QStringLiteral("A")});
    const HeaderToolTipTable table(model.get(), HeaderToolTipTable::ToolTipProvider());
    setSectionWidths(table);
    EXPECT_EQ(table.headerToolTipAt(10), QString());
}

TEST_F(HeaderToolTipTableTest, TheProviderTakesThePlaceOfTheModelsTooltips)
{
    // Java's header shows what getToolTipText() returns, the provider's text, and nothing else.
    ColumnsModel model({QStringLiteral("First"), QStringLiteral("Second")});
    model.get()->setHeaderData(1, Qt::Horizontal, QStringLiteral("The model's"), Qt::ToolTipRole);
    const HeaderToolTipTable table(model.get(), probeToolTip);
    setSectionWidths(table);
    EXPECT_EQ(table.headerToolTipAt(100), QStringLiteral("Second tooltip"));
}

TEST_F(HeaderToolTipTableTest, AModelSetLaterIsShown)
{
    ColumnsModel       model({QStringLiteral("First")});
    HeaderToolTipTable table(nullptr, probeToolTip);
    EXPECT_EQ(table.headerToolTipAt(10), QString());
    table.setModel(model.get());
    setSectionWidths(table);
    EXPECT_EQ(table.headerToolTipAt(10), QStringLiteral("First tooltip"));
    EXPECT_TRUE(table.horizontalHeader()->sectionsClickable());
    EXPECT_TRUE(table.horizontalHeader()->highlightSections());
}

TEST_F(HeaderToolTipTableTest, TheUserDragsAColumnAndItsTooltipFollows)
{
    // probe (OpenRocket's own class): reorderingAllowed=true resizingAllowed=true. Java's
    // JTableHeader lets the user drag a column into another order, and the column keeps its tool
    // tip there.
    ColumnsModel             model({QStringLiteral("First"), QStringLiteral("Second")});
    const HeaderToolTipTable table(model.get(), probeToolTip);
    setSectionWidths(table);
    const QHeaderView* const header = table.horizontalHeader();
    EXPECT_TRUE(header->sectionsMovable());
    EXPECT_EQ(header->sectionResizeMode(0), QHeaderView::Interactive);

    // The first column dragged past the middle of the second (75 + 37 pixels).
    QWidget* const viewport = header->viewport();
    QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, QPoint(10, 5));
    QTest::mouseMove(viewport, QPoint(60, 5));
    QTest::mouseMove(viewport, QPoint(140, 5));
    QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, QPoint(140, 5));
    EXPECT_EQ(header->visualIndex(0), 1);
    EXPECT_EQ(table.headerToolTipAt(10), QStringLiteral("Second tooltip"));
    EXPECT_EQ(table.headerToolTipAt(100), QStringLiteral("First tooltip"));
}

TEST_F(HeaderToolTipTableTest, AToolTipEventWithoutATooltipShowsNone)
{
    // The header's tool tip event where the provider gives none: ignored, and no tool tip shown
    // (a shown one would be a top-level widget the fixture finds).
    ColumnsModel model(
        {QStringLiteral("First"), QStringLiteral("Second"), QStringLiteral("Third")});
    const HeaderToolTipTable table(model.get(), probeToolTip);
    setSectionWidths(table);
    QWidget* const viewport = table.horizontalHeader()->viewport();
    QHelpEvent     event(QEvent::ToolTip, QPoint(160, 5), viewport->mapToGlobal(QPoint(160, 5)));
    QCoreApplication::sendEvent(viewport, &event);
    EXPECT_FALSE(event.isAccepted());
    EXPECT_FALSE(QToolTip::isVisible());
}

}  // namespace

}  // namespace QtRocket::Gui
