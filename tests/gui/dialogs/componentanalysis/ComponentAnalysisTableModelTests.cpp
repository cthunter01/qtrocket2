// The models of the component analysis' General tab tables (ComponentAnalysisGeneralPanel.java's
// CAColumnTableModels and their renderers): the columns, what each cell shows (texts, tool tips,
// icons, indents, bold, the drag table's heat map and stripes) and how a new computation changes
// the rows in place. The tables are the core's (ComponentAnalysisTables, golden-checked by the
// core's ComponentAnalysisGolden); here, the model shows them as OpenRocket's renderers do.

#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisTableModel.h"

#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <string>

#include <QAbstractItemModel>
#include <QAbstractItemModelTester>
#include <QColor>
#include <QFont>
#include <QIcon>
#include <QModelIndex>
#include <QPersistentModelIndex>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "DesignTextChecks.h"
#include "GuiTestSupport.h"
#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/componentanalysis/ComponentAnalysisTables.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisTableDelegate.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"
#include "dialogs/componentanalysis/ComponentAnalysisTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using ComponentAnalysisTableModelTest = Gui::Test::GuiTest;
using Table                           = ComponentAnalysisTableModel::Table;

/// The tables of the Estes Alpha III with a C6 at Mach 0.3, 5 degrees of angle of attack and a
/// roll rate of 1 rad/s (Worst off), as the General tab computes them.
class EstesTables
{
public:
    /// @p stageName: the name of the design's stage, its own without one.
    explicit EstesTables(const std::optional<std::string>& stageName = std::nullopt)
      : m_document(Gui::Test::caEstesAlphaIIIDocument())
    {
        if (stageName.has_value())
        {
            m_document->getRocket().getChild(0).setName(*stageName);
        }
        const Rocket& rocket = m_document->getRocket();
        CAParameters  parameters(rocket, 0.0, m_preferences);
        parameters.setAOA(std::numbers::pi / 36);
        parameters.setRollRate(1.0);
        FlightConditions    conditions(rocket.getSelectedConfiguration());
        BarrowmanCalculator calculator;
        m_tables = ComponentAnalysisTables::compute(rocket.getSelectedConfiguration(), calculator,
                                                    parameters, false, conditions);
    }

    [[nodiscard]] const ComponentAnalysisTables& tables() const noexcept { return m_tables; }

private:
    InMemoryPreferences                 m_preferences;
    std::unique_ptr<OpenRocketDocument> m_document;
    ComponentAnalysisTables             m_tables;
};

/// The display text of (@p row, @p column) of @p model.
[[nodiscard]] QString textAt(const ComponentAnalysisTableModel& model, int row, int column)
{
    return model.data(model.index(row, column), Qt::DisplayRole).toString();
}

/// Whether (@p row, @p column) of @p model is bold.
[[nodiscard]] bool boldAt(const ComponentAnalysisTableModel& model, int row, int column)
{
    const QVariant font = model.data(model.index(row, column), Qt::FontRole);
    return font.isValid() && font.value<QFont>().bold();
}

/// The headers of @p model.
[[nodiscard]] QStringList headersOf(const ComponentAnalysisTableModel& model, int role)
{
    QStringList headers;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        headers.append(model.headerData(column, Qt::Horizontal, role).toString());
    }
    return headers;
}

/// The name the Component column shows for @p component.
[[nodiscard]] QString nameOf(const ComponentAnalysisTables::RowComponent& component)
{
    return component.isRocket() ? QStringLiteral("Total (Rocket)")
                                : QtStrings::fromUtf8(component.name);
}

/// The text of @p id, empty for none.
[[nodiscard]] QString idText(const std::optional<Uuid>& id)
{
    return id.has_value() ? QtStrings::fromUtf8(id->toString()) : QString();
}

/// What @p model shows of its cell (@p row, @p column) beside the Component column: its text
/// and, in braces, "b" when bold, its background ("h") and foreground ("f") colours, "s" when
/// striped and "t" for a tool tip.
[[nodiscard]] QString cellLine(const ComponentAnalysisTableModel& model, int row, int column)
{
    const QModelIndex cell = model.index(row, column);
    QString           flags;
    if (boldAt(model, row, column))
    {
        flags += QStringLiteral("b");
    }
    if (const QVariant background = cell.data(Qt::BackgroundRole); background.isValid())
    {
        flags += QStringLiteral(" h") + background.value<QColor>().name();
    }
    if (const QVariant foreground = cell.data(Qt::ForegroundRole); foreground.isValid())
    {
        flags += QStringLiteral(" f") + foreground.value<QColor>().name();
    }
    if (cell.data(ComponentAnalysisTableModel::kStripedRole).toBool())
    {
        flags += QStringLiteral(" s");
    }
    if (cell.data(Qt::ToolTipRole).isValid())
    {
        flags += QStringLiteral(" t");
    }
    return cell.data().toString() + QStringLiteral("{") + flags + QStringLiteral("}");
}

/// What @p model shows of its row @p row: the Component column (text, tool tip, hierarchy
/// depth, indent, icon, id and bold), then each other cell (cellLine()).
[[nodiscard]] QString rowLine(const ComponentAnalysisTableModel& model, int row)
{
    const QModelIndex component = model.index(row, 0);
    QStringList       parts{
        component.data().toString(),
        component.data(Qt::ToolTipRole).toString(),
        QString::number(component.data(ComponentAnalysisTableModel::kHierarchyDepthRole).toInt()),
        QString::number(ComponentAnalysisTableDelegate::indentOf(component)),
        component.data(Qt::DecorationRole).value<QIcon>().isNull() ? QStringLiteral("no icon")
                                                                   : QStringLiteral("icon"),
        component.data(ComponentAnalysisTableModel::kComponentIdRole).toString(),
        idText(model.componentIdAt(row)),
        boldAt(model, row, 0) ? QStringLiteral("bold") : QStringLiteral("plain")};
    for (int column = 1; column < model.columnCount(); ++column)
    {
        parts.append(cellLine(model, row, column));
    }
    return parts.join(QStringLiteral(" | "));
}

/// rowLine() of every row of @p model.
[[nodiscard]] QStringList modelLines(const ComponentAnalysisTableModel& model)
{
    QStringList lines;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        lines.append(rowLine(model, row));
    }
    return lines;
}

/// rowLine()'s Component column of a row of @p component, bold when @p bold: its name twice (the
/// tool tip), its depth and indent, an icon unless it is the rocket or a motor (ComponentIcons),
/// and its id twice.
[[nodiscard]] QStringList expectedComponent(const ComponentAnalysisTables::RowComponent& component,
                                            bool                                         bold)
{
    return {nameOf(component),
            nameOf(component),
            QString::number(component.hierarchyDepth),
            QString::number(component.hierarchyDepth *
                            ComponentAnalysisTableModel::kComponentHierarchyIndent),
            component.isRocket() || component.isMotor() ? QStringLiteral("no icon")
                                                        : QStringLiteral("icon"),
            idText(component.componentId),
            idText(component.componentId),
            bold ? QStringLiteral("bold") : QStringLiteral("plain")};
}

/// cellLine() of a cell of @p text, bold when @p bold, on the heat map's colour of @p heat (in
/// black), striped when @p striped.
[[nodiscard]] QString expectedCell(const QString& text, bool bold,
                                   const std::optional<double>& heat    = std::nullopt,
                                   bool                         striped = false)
{
    QString flags = bold ? QStringLiteral("b") : QString();
    if (const std::optional<QColor> color =
            heat.has_value() ? ComponentAnalysisTableModel::dragHeatColor(*heat) : std::nullopt;
        color.has_value())
    {
        flags += QStringLiteral(" h") + color->name() + QStringLiteral(" f#000000");
    }
    if (striped)
    {
        flags += QStringLiteral(" s");
    }
    return text + QStringLiteral("{") + flags + QStringLiteral("}");
}

/// The rows of a Stability table of @p tables in grams and centimetres ("0.###"), the first
/// bold.
[[nodiscard]] QStringList expectedStabilityLines(const ComponentAnalysisTables& tables)
{
    const Unit& gram       = unitGroup(UnitGroupId::MASS).getDefaultUnit();
    const Unit& centimetre = unitGroup(UnitGroupId::LENGTH).getDefaultUnit();
    QStringList lines;
    for (const ComponentAnalysisTables::StabilityRow& row : tables.stabilityRows())
    {
        const bool  bold  = lines.isEmpty();
        QStringList parts = expectedComponent(row.component, bold);
        parts.append(
            expectedCell(ComponentAnalysisTableModel::numberText(gram.toUnit(row.eachMass)), bold));
        parts.append(expectedCell(
            ComponentAnalysisTableModel::numberText(gram.toUnit(row.aggregateMass)), bold));
        parts.append(
            expectedCell(ComponentAnalysisTableModel::numberText(centimetre.toUnit(row.cg)), bold));
        parts.append(expectedCell(
            ComponentAnalysisTableModel::numberText(centimetre.toUnit(row.cp.value_or(0))), bold));
        parts.append(
            expectedCell(ComponentAnalysisTableModel::numberText(row.cna.value_or(0)), bold));
        lines.append(parts.join(QStringLiteral(" | ")));
    }
    return lines;
}

/// The drag text of @p cd: "<0.###>  (<%.0f>%)" of its share of @p tables' reference CD.
[[nodiscard]] QString dragShareText(double cd, const ComponentAnalysisTables& tables)
{
    return ComponentAnalysisTableModel::numberText(cd) + QStringLiteral("  (") +
           QtStrings::fromUtf8(Strings::formatFixed(100 * cd / tables.dragShareReference(), 0)) +
           QStringLiteral("%)");
}

/// The rows of a Drag characteristics table of @p tables: the CDs with their shares on the heat
/// map, the per-instance CD alone (nothing, striped, on the first row), the rocket's row and the
/// total CD bold.
[[nodiscard]] QStringList expectedDragLines(const ComponentAnalysisTables& tables)
{
    QStringList lines;
    for (const ComponentAnalysisTables::DragRow& row : tables.dragRows())
    {
        const bool  first  = lines.isEmpty();
        const bool  rocket = row.component.isRocket();
        QStringList parts  = expectedComponent(row.component, rocket);
        parts.append(expectedCell(dragShareText(row.pressureCD, tables), rocket, row.pressureCD));
        parts.append(expectedCell(dragShareText(row.baseCD, tables), rocket, row.baseCD));
        parts.append(expectedCell(dragShareText(row.frictionCD, tables), rocket, row.frictionCD));
        parts.append(first
                         ? expectedCell(QString(), rocket, std::nullopt, true)
                         : expectedCell(ComponentAnalysisTableModel::numberText(row.perInstanceCD),
                                        rocket, row.perInstanceCD));
        parts.append(expectedCell(dragShareText(row.totalCD, tables), true, row.totalCD));
        lines.append(parts.join(QStringLiteral(" | ")));
    }
    return lines;
}

/// The rows of a Roll dynamics table of @p tables ("0.###", nothing bold).
[[nodiscard]] QStringList expectedRollLines(const ComponentAnalysisTables& tables)
{
    QStringList lines;
    for (const ComponentAnalysisTables::RollRow& row : tables.rollRows())
    {
        QStringList parts = expectedComponent(row.component, false);
        parts.append(expectedCell(ComponentAnalysisTableModel::numberText(row.rollForcing), false));
        parts.append(expectedCell(ComponentAnalysisTableModel::numberText(row.rollDamping), false));
        parts.append(expectedCell(ComponentAnalysisTableModel::numberText(row.totalRoll), false));
        lines.append(parts.join(QStringLiteral(" | ")));
    }
    return lines;
}

TEST_F(ComponentAnalysisTableModelTest, TheColumnsAreOpenRockets)
{
    // The headers in the default units of the moment (gram, centimetre), the HTML ones as Java
    // writes them; header tool tips in the Stability table only (its ColumnTable).
    const ComponentAnalysisTableModel stability(Table::STABILITY);
    EXPECT_EQ(headersOf(stability, Qt::DisplayRole),
              (QStringList{QStringLiteral("Component"), QStringLiteral("Instance Mass (g)"),
                           QStringLiteral("Aggregate Mass (g)"),
                           QStringLiteral("Aggregate CG Location (cm)"), QStringLiteral("CP (cm)"),
                           QStringLiteral("<html>C<sub>N<sub>\u03B1</sub></sub>")}));
    EXPECT_EQ(
        headersOf(stability, Qt::ToolTipRole),
        (QStringList{
            QStringLiteral("The component, motor, stage, or rocket total represented by this row."),
            QStringLiteral("Launch mass of one component, motor, or assembly instance. Assembly "
                           "values include descendants, motors, and propellant."),
            QStringLiteral("Combined launch mass of all active instances represented by this row. "
                           "Assembly values include descendants, motors, and propellant."),
            QStringLiteral("Center of gravity of the aggregate mass, measured along the rocket "
                           "axis from the rocket reference point."),
            QStringLiteral("Center of pressure of the component or assembly aggregate, measured "
                           "along the rocket axis from the rocket reference point."),
            QStringLiteral(
                "Normal-force coefficient derivative of the component or assembly aggregate.")}));

    const ComponentAnalysisTableModel drag(Table::DRAG);
    EXPECT_EQ(
        headersOf(drag, Qt::DisplayRole),
        (QStringList{QStringLiteral("Component"), QStringLiteral("<html>Pressure C<sub>D</sub>"),
                     QStringLiteral("<html>Base C<sub>D</sub>"),
                     QStringLiteral("<html>Friction C<sub>D</sub>"),
                     QStringLiteral("<html>Per instance C<sub>D</sub>"),
                     QStringLiteral("<html>Total C<sub>D</sub>")}));
    EXPECT_EQ(headersOf(drag, Qt::ToolTipRole), QStringList(6, QString()));

    const ComponentAnalysisTableModel roll(Table::ROLL);
    EXPECT_EQ(headersOf(roll, Qt::DisplayRole),
              (QStringList{QStringLiteral("Component"), QStringLiteral("Roll forcing coefficient"),
                           QStringLiteral("Roll damping coefficient"),
                           QStringLiteral("<html>Total C<sub>l</sub>")}));
    EXPECT_EQ(headersOf(roll, Qt::ToolTipRole), QStringList(4, QString()));
    EXPECT_EQ(roll.rowCount(), 0);
    EXPECT_FALSE(roll.headerData(0, Qt::Vertical, Qt::DisplayRole).isValid());
}

TEST_F(ComponentAnalysisTableModelTest, ComponentCellToolTipUsesTheFullNameOnlyInTheComponentColumn)
{
    // Port of
    // ComponentAnalysisGeneralPanelTest.componentCellToolTipUsesTheFullNameOnlyInTheComponentColumn.
    const QString componentName =
        QStringLiteral("A component name that is wider than its table cell");

    EXPECT_EQ(ComponentAnalysisTableModel::componentCellToolTip(componentName, 0), componentName);
    EXPECT_TRUE(ComponentAnalysisTableModel::componentCellToolTip(componentName, 1).isNull());
    EXPECT_TRUE(ComponentAnalysisTableModel::componentCellToolTip(QVariant(), 0).isNull());
}

TEST_F(ComponentAnalysisTableModelTest, TheStabilityTableIsTheRenderersText)
{
    // The rows in tree order, a motor's after its mount; the masses in grams, the lengths in
    // centimetres, "0.###".
    const EstesTables              estes;
    ComponentAnalysisTableModel    model(Table::STABILITY);
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    model.setTables(estes.tables());
    EXPECT_EQ(modelLines(model), expectedStabilityLines(estes.tables()));
    // The rocket, its stage, ..., and the motor ("C6", without a component).
    ASSERT_GT(model.rowCount(), 2);
    EXPECT_EQ(textAt(model, 0, 0), QStringLiteral("Total (Rocket)"));
    int motors = 0;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        motors += model.componentIdAt(row).has_value() ? 0 : 1;
    }
    EXPECT_EQ(motors, 1);
}

TEST_F(ComponentAnalysisTableModelTest, TheDragTableShowsTheSharesOnTheHeatMap)
{
    const EstesTables              estes;
    ComponentAnalysisTableModel    model(Table::DRAG);
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    model.setTables(estes.tables());
    EXPECT_EQ(modelLines(model), expectedDragLines(estes.tables()));
    // The rocket's total CD is all of it.
    ASSERT_GT(model.rowCount(), 1);
    EXPECT_TRUE(textAt(model, 0, 5).endsWith(QStringLiteral("  (100%)")))
        << textAt(model, 0, 5).toStdString();
}

TEST_F(ComponentAnalysisTableModelTest, TheRollTableIsTheRenderersText)
{
    const EstesTables              estes;
    ComponentAnalysisTableModel    model(Table::ROLL);
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    model.setTables(estes.tables());
    EXPECT_EQ(modelLines(model), expectedRollLines(estes.tables()));
    // The rocket, its stage and the fin set (fin sets and assemblies).
    EXPECT_EQ(model.rowCount(), 3);
}

TEST_F(ComponentAnalysisTableModelTest, ANewComputationChangesTheRowsInPlace)
{
    // The rows both computations have change their data, the others come and go at the end: no
    // reset, so that a view keeps its scroll position (a JTable over fireTableDataChanged()).
    // This test asserted until the review of run 2 that a view's selected rows stay, citing Java,
    // whose JTable clears its selection there: the General tab now clears it
    // (ComponentAnalysisGeneralPanelTest.ARowSelectsItsComponentInTheWindow), and a row kept in
    // place is checked through a persistent index instead.
    const EstesTables              estes;
    ComponentAnalysisTableModel    model(Table::STABILITY);
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    model.setTables(estes.tables());
    const int                   rows = model.rowCount();
    const QPersistentModelIndex third(model.index(2, 0));
    const QSignalSpy            resets(&model, &QAbstractItemModel::modelReset);

    model.setTables(estes.tables());
    EXPECT_EQ(model.rowCount(), rows);
    EXPECT_TRUE(third.isValid());
    EXPECT_EQ(third.row(), 2);
    EXPECT_EQ(resets.count(), 0);

    // No rows (the tables before the first computation), then the rows again.
    model.setTables(ComponentAnalysisTables());
    EXPECT_EQ(model.rowCount(), 0);
    EXPECT_FALSE(third.isValid());
    model.setTables(estes.tables());
    EXPECT_EQ(model.rowCount(), rows);
    EXPECT_EQ(modelLines(model), expectedStabilityLines(estes.tables()));
    EXPECT_EQ(resets.count(), 0);
}

TEST_F(ComponentAnalysisTableModelTest, NumbersAreDecimalFormats)
{
    // DecimalFormat("0.###"): half to even from the double's digits, "NaN", a negative zero kept.
    EXPECT_EQ(ComponentAnalysisTableModel::numberText(0.6376482208597289), QStringLiteral("0.638"));
    EXPECT_EQ(ComponentAnalysisTableModel::numberText(2.0), QStringLiteral("2"));
    EXPECT_EQ(ComponentAnalysisTableModel::numberText(14.902577021149774),
              QStringLiteral("14.903"));
    EXPECT_EQ(ComponentAnalysisTableModel::numberText(0.25), QStringLiteral("0.25"));
    EXPECT_EQ(ComponentAnalysisTableModel::numberText(-0.0001), QStringLiteral("-0"));
    EXPECT_EQ(ComponentAnalysisTableModel::numberText(std::numeric_limits<double>::quiet_NaN()),
              QStringLiteral("NaN"));
}

TEST_F(ComponentAnalysisTableModelTest, TheHeatMapGoesFromGreenToRed)
{
    // r = cd / 1.5: the hue 0.3333 (1 - 2r) and the saturation 0.8r + 0.1(1 - r), each clamped.
    EXPECT_EQ(ComponentAnalysisTableModel::dragHeatColor(0.0),
              QColor::fromHsvF(0.3333F, 0.1F, 1.0F));
    EXPECT_EQ(ComponentAnalysisTableModel::dragHeatColor(0.75),
              QColor::fromHsvF(0.0F, 0.45F, 1.0F));
    EXPECT_EQ(ComponentAnalysisTableModel::dragHeatColor(3.0), QColor::fromHsvF(0.0F, 1.0F, 1.0F));
    EXPECT_EQ(ComponentAnalysisTableModel::dragHeatColor(-3.0),
              QColor::fromHsvF(0.3333F, 0.0F, 1.0F));
    EXPECT_FALSE(
        ComponentAnalysisTableModel::dragHeatColor(std::numeric_limits<double>::quiet_NaN())
            .has_value());
    EXPECT_FALSE(ComponentAnalysisTableModel::dragHeatColor(std::numeric_limits<double>::infinity())
                     .has_value());
    EXPECT_FALSE(ComponentAnalysisTableModel::dragHeatColor(1e300).has_value());
}

TEST_F(ComponentAnalysisTableModelTest, AComponentsToolTipIsPlainText)
{
    const std::string           name = Gui::Test::pictureName();
    const EstesTables           tables(name);
    ComponentAnalysisTableModel model(Table::STABILITY);
    model.setTables(tables.tables());
    int found = 0;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        const QModelIndex cell = model.index(row, 0);
        EXPECT_TRUE(Gui::Test::showsPlainly(cell.data(Qt::ToolTipRole).toString(),
                                            cell.data(Qt::DisplayRole).toString()));
        found += cell.data(Qt::DisplayRole).toString() == QtStrings::fromUtf8(name) ? 1 : 0;
    }
    EXPECT_EQ(found, 1);
}

}  // namespace

}  // namespace QtRocket::Gui
