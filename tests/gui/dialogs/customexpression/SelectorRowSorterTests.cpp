// The selectors' row order (Swing's TableRowSorter of the Operator and Variable Selectors' JTables,
// with Collator.getInstance() on every column): the orders the probe expression-builder
// (tools/openrocket-probes) printed of OpenRocket's own tables after header clicks
// (RowSorter.toggleSortOrder()), and the proxy's rules.

#include "QtRocket/gui/dialogs/customexpression/SelectorRowSorter.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <QAbstractItemModelTester>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTableView>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/customexpression/OperatorTableModel.h"
#include "QtRocket/gui/dialogs/customexpression/VariableTableModel.h"
#include "QtRocket/gui/util/TableSortKeys.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using SelectorRowSorterTest = Gui::Test::GuiTest;

using SortOrder = TableSortKeys::SortOrder;

/// "OP after click 0": the operators sorted by the Operator column, ascending.
constexpr std::array<std::string_view, 37> kOperatorsByOperator{
    "-",        "/",         "^",          "*",           "%",        "+",           "abs()",
    "acos()",   "asin()",    "atan()",     "binf([:],,)", "cbrt()",   "ceil()",      "cos()",
    "cosh()",   "exp()",     "expm1()",    "floor()",     "lclip(,)", "log()",       "log10()",
    "max([:])", "mean([:])", "min([:])",   "random()",    "rms([:])", "round()",     "sin()",
    "sinh()",   "sqrt()",    "stdev([:])", "tan()",       "tanh()",   "tnear([:],)", "trapz([:])",
    "uclip(,)", "var([:])"};

/// "OP after click 0 again": descending.
constexpr std::array<std::string_view, 37> kOperatorsByOperatorDescending{
    "var([:])",  "uclip(,)", "trapz([:])", "tnear([:],)", "tanh()",   "tan()",       "stdev([:])",
    "sqrt()",    "sinh()",   "sin()",      "round()",     "rms([:])", "random()",    "min([:])",
    "mean([:])", "max([:])", "log10()",    "log()",       "lclip(,)", "floor()",     "expm1()",
    "exp()",     "cosh()",   "cos()",      "ceil()",      "cbrt()",   "binf([:],,)", "atan()",
    "asin()",    "acos()",   "abs()",      "+",           "%",        "*",           "^",
    "/",         "-"};

/// "OP after click 1": the operators sorted by their descriptions, ascending.
constexpr std::array<std::string_view, 37> kOperatorsByDescription{
    "abs()",       "+",        "acos()",      "asin()",   "atan()",   "log10()",  "ceil()",
    "uclip(,)",    "lclip(,)", "cos()",       "cbrt()",   "/",        "exp()",    "^",
    "tnear([:],)", "floor()",  "binf([:],,)", "cosh()",   "sinh()",   "tanh()",   "trapz([:])",
    "%",           "*",        "log()",       "random()", "round()",  "sin()",    "sqrt()",
    "-",           "tan()",    "mean([:])",   "max([:])", "min([:])", "rms([:])", "expm1()",
    "stdev([:])",  "var([:])"};

/// "VAR after click 0": the variables' symbols with the rows sorted by the names, ascending.
constexpr std::array<std::string_view, 73> kSymbolsByName{"Ax",
                                                          "Ay",
                                                          "\u03C1",
                                                          "P",
                                                          "T",
                                                          "h",
                                                          "ha",
                                                          "\u03B1",
                                                          "Cda",
                                                          "Cdb",
                                                          "qtrProbeEk",
                                                          "qtrProbeOdd",
                                                          "Cg",
                                                          "tc",
                                                          "Ac",
                                                          "Ccm",
                                                          "Cp",
                                                          "Cdm",
                                                          "Cdm_aero",
                                                          "Cdm_prop",
                                                          "\u03B6",
                                                          "Cd",
                                                          "Fd",
                                                          "Cdf",
                                                          "g",
                                                          "Al",
                                                          "\u03B8l",
                                                          "Pl",
                                                          "\u03A6",
                                                          "Vl",
                                                          "\u03C6",
                                                          "\u03BB",
                                                          "Il",
                                                          "M",
                                                          "m",
                                                          "mp",
                                                          "\u03C9n",
                                                          "Cn",
                                                          "CN\u03B1",
                                                          "C\u03B6\u03B8",
                                                          "C\u03B8",
                                                          "d\u03B8",
                                                          "Px",
                                                          "Py",
                                                          "Cdp",
                                                          "Ar",
                                                          "Lr",
                                                          "R",
                                                          "C\u03B6\u03A6",
                                                          "Cf\u03A6",
                                                          "C\u03C4\u03A6",
                                                          "d\u03A6",
                                                          "Ir",
                                                          "C\u03C4s",
                                                          "dt",
                                                          "Vs",
                                                          "S",
                                                          "Ft",
                                                          "Twr",
                                                          "t",
                                                          "At",
                                                          "Vt",
                                                          "Az",
                                                          "\u0398",
                                                          "Vz",
                                                          "\u03B8w",
                                                          "Vw",
                                                          "Abx",
                                                          "C\u03B6\u03A8",
                                                          "C\u03C4\u03A8",
                                                          "d\u03A8",
                                                          "Aby",
                                                          "Abz"};

/// "VAR after click 1" (the names descending before): the rows sorted by the symbols, ascending.
constexpr std::array<std::string_view, 73> kSymbolsBySymbol{"Abx",
                                                            "Aby",
                                                            "Abz",
                                                            "Ac",
                                                            "Al",
                                                            "Ar",
                                                            "At",
                                                            "Ax",
                                                            "Ay",
                                                            "Az",
                                                            "Ccm",
                                                            "Cd",
                                                            "Cda",
                                                            "Cdb",
                                                            "Cdf",
                                                            "Cdm",
                                                            "Cdm_aero",
                                                            "Cdm_prop",
                                                            "Cdp",
                                                            "Cf\u03A6",
                                                            "Cg",
                                                            "Cn",
                                                            "CN\u03B1",
                                                            "Cp",
                                                            "C\u03B6\u03A6",
                                                            "C\u03B6\u03A8",
                                                            "C\u03B6\u03B8",
                                                            "C\u03B8",
                                                            "C\u03C4s",
                                                            "C\u03C4\u03A6",
                                                            "C\u03C4\u03A8",
                                                            "dt",
                                                            "d\u03A6",
                                                            "d\u03A8",
                                                            "d\u03B8",
                                                            "Fd",
                                                            "Ft",
                                                            "g",
                                                            "h",
                                                            "ha",
                                                            "Il",
                                                            "Ir",
                                                            "Lr",
                                                            "m",
                                                            "M",
                                                            "mp",
                                                            "P",
                                                            "Pl",
                                                            "Px",
                                                            "Py",
                                                            "qtrProbeEk",
                                                            "qtrProbeOdd",
                                                            "R",
                                                            "S",
                                                            "t",
                                                            "T",
                                                            "tc",
                                                            "Twr",
                                                            "Vl",
                                                            "Vs",
                                                            "Vt",
                                                            "Vw",
                                                            "Vz",
                                                            "\u0398",
                                                            "\u03A6",
                                                            "\u03B1",
                                                            "\u03B6",
                                                            "\u03B8l",
                                                            "\u03B8w",
                                                            "\u03BB",
                                                            "\u03C1",
                                                            "\u03C6",
                                                            "\u03C9n"};

/// "VAR after click 2": the rows sorted by the units, then the symbols, then the names
/// descending (three sort keys).
constexpr std::array<std::string_view, 73> kSymbolsByUnits{"Cd",
                                                           "Cda",
                                                           "Cdb",
                                                           "Cdf",
                                                           "Cdp",
                                                           "Cf\u03A6",
                                                           "Cn",
                                                           "CN\u03B1",
                                                           "C\u03B6\u03A6",
                                                           "C\u03B6\u03A8",
                                                           "C\u03B6\u03B8",
                                                           "C\u03B8",
                                                           "C\u03C4s",
                                                           "C\u03C4\u03A6",
                                                           "C\u03C4\u03A8",
                                                           "M",
                                                           "R",
                                                           "S",
                                                           "Twr",
                                                           "\u03B6",
                                                           "\u03BB",
                                                           "\u03C6",
                                                           "qtrProbeOdd",
                                                           "qtrProbeEk",
                                                           "T",
                                                           "m",
                                                           "mp",
                                                           "\u03C1",
                                                           "Il",
                                                           "Ir",
                                                           "Cdm",
                                                           "Cdm_aero",
                                                           "Cdm_prop",
                                                           "Cg",
                                                           "Cp",
                                                           "h",
                                                           "ha",
                                                           "Lr",
                                                           "Pl",
                                                           "Px",
                                                           "Py",
                                                           "Vl",
                                                           "Vs",
                                                           "Vt",
                                                           "Vw",
                                                           "Vz",
                                                           "Abx",
                                                           "Aby",
                                                           "Abz",
                                                           "Ac",
                                                           "Al",
                                                           "At",
                                                           "Ax",
                                                           "Ay",
                                                           "Az",
                                                           "g",
                                                           "Ar",
                                                           "Fd",
                                                           "Ft",
                                                           "Ccm",
                                                           "P",
                                                           "\u0398",
                                                           "\u03A6",
                                                           "\u03B1",
                                                           "\u03B8l",
                                                           "\u03B8w",
                                                           "d\u03A6",
                                                           "d\u03A8",
                                                           "d\u03B8",
                                                           "\u03C9n",
                                                           "dt",
                                                           "t",
                                                           "tc"};

/// The keys of @p sorter as {column, ascending} pairs, for a comparison.
[[nodiscard]] std::vector<TableSortKeys::SortKey> keysOf(const SelectorRowSorter& sorter)
{
    return sorter.sortKeys().keys();
}

TEST_F(SelectorRowSorterTest, TheOperatorsSortAsOpenRocketsRowSorter)
{
    OperatorTableModel             model;
    SelectorRowSorter              sorter(model, nullptr);
    constexpr int                  kOperator = OperatorTableModel::kOperatorColumn;
    const QAbstractItemModelTester tester(&sorter,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    // No keys: the model's order.
    EXPECT_TRUE(sorter.sortKeys().keys().empty());
    EXPECT_EQ(Gui::Test::selectorColumnTexts(sorter, kOperator),
              Gui::Test::selectorColumnTexts(model, kOperator));

    sorter.toggleSortOrder(kOperator);
    EXPECT_EQ(Gui::Test::selectorColumnTexts(sorter, kOperator),
              Gui::Test::selectorTexts(kOperatorsByOperator));
    sorter.toggleSortOrder(kOperator);
    EXPECT_EQ(Gui::Test::selectorColumnTexts(sorter, kOperator),
              Gui::Test::selectorTexts(kOperatorsByOperatorDescending));
    sorter.toggleSortOrder(OperatorTableModel::kDescriptionColumn);
    EXPECT_EQ(Gui::Test::selectorColumnTexts(sorter, kOperator),
              Gui::Test::selectorTexts(kOperatorsByDescription));
    // "OP after click 1 again": the exact reverse, no two descriptions being equal.
    sorter.toggleSortOrder(OperatorTableModel::kDescriptionColumn);
    std::vector<std::string> reversed = Gui::Test::selectorTexts(kOperatorsByDescription);
    std::ranges::reverse(reversed);
    EXPECT_EQ(Gui::Test::selectorColumnTexts(sorter, kOperator), reversed);
}

TEST_F(SelectorRowSorterTest, TheVariablesSortAsOpenRocketsRowSorter)
{
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    VariableTableModel                        model(*document);
    SelectorRowSorter                         sorter(model, nullptr);
    constexpr int                             kSymbol = VariableTableModel::kSymbolColumn;
    const QAbstractItemModelTester tester(&sorter,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);

    sorter.toggleSortOrder(VariableTableModel::kNameColumn);
    EXPECT_EQ(Gui::Test::selectorColumnTexts(sorter, kSymbol),
              Gui::Test::selectorTexts(kSymbolsByName));
    sorter.toggleSortOrder(VariableTableModel::kNameColumn);
    std::vector<std::string> reversed = Gui::Test::selectorTexts(kSymbolsByName);
    std::ranges::reverse(reversed);
    EXPECT_EQ(Gui::Test::selectorColumnTexts(sorter, kSymbol), reversed);
    sorter.toggleSortOrder(kSymbol);
    EXPECT_EQ(Gui::Test::selectorColumnTexts(sorter, kSymbol),
              Gui::Test::selectorTexts(kSymbolsBySymbol));
    sorter.toggleSortOrder(VariableTableModel::kUnitsColumn);
    EXPECT_EQ(Gui::Test::selectorColumnTexts(sorter, kSymbol),
              Gui::Test::selectorTexts(kSymbolsByUnits));
    EXPECT_EQ(keysOf(sorter), (std::vector<TableSortKeys::SortKey>{
                                  {VariableTableModel::kUnitsColumn, SortOrder::ASCENDING},
                                  {kSymbol, SortOrder::ASCENDING},
                                  {VariableTableModel::kNameColumn, SortOrder::DESCENDING}}));
}

TEST_F(SelectorRowSorterTest, TheHeaderShowsThePrimaryKeyAndAClickToggles)
{
    OperatorTableModel model;
    SelectorRowSorter  sorter(model, nullptr);
    QTableView         view;
    view.setModel(&sorter);
    QHeaderView& header = *view.horizontalHeader();
    sorter.connectHeader(header);
    EXPECT_TRUE(header.isSortIndicatorShown());
    EXPECT_TRUE(header.sectionsClickable());
    EXPECT_EQ(header.sortIndicatorSection(), -1);

    const QSignalSpy keysChanged(&sorter, &SelectorRowSorter::sortKeysChanged);
    // A click on a section is the header's sectionClicked(), which a platform's click gives.
    Q_EMIT header.sectionClicked(OperatorTableModel::kDescriptionColumn);
    EXPECT_EQ(keysChanged.count(), 1);
    EXPECT_EQ(header.sortIndicatorSection(), OperatorTableModel::kDescriptionColumn);
    EXPECT_EQ(header.sortIndicatorOrder(), Qt::AscendingOrder);
    EXPECT_EQ(sorter.index(0, 0).data().toString(), QStringLiteral("abs()"));
    Q_EMIT header.sectionClicked(OperatorTableModel::kDescriptionColumn);
    EXPECT_EQ(header.sortIndicatorOrder(), Qt::DescendingOrder);
    EXPECT_EQ(sorter.index(0, 0).data().toString(), QStringLiteral("var([:])"));
}

TEST_F(SelectorRowSorterTest, TheSelectionStaysOnItsRowAcrossASort)
{
    OperatorTableModel model;
    SelectorRowSorter  sorter(model, nullptr);
    QTableView         view;
    view.setModel(&sorter);
    // The model row 22, "mean([:])", selected while the rows are in the model's order.
    view.selectionModel()->select(sorter.index(22, 0),
                                  QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    sorter.toggleSortOrder(OperatorTableModel::kDescriptionColumn);
    const QModelIndexList selected = view.selectionModel()->selectedRows();
    ASSERT_EQ(selected.size(), 1);
    EXPECT_EQ(selected.front().data().toString(), QStringLiteral("mean([:])"));
    EXPECT_EQ(sorter.modelRow(selected.front().row()), 22);
}

TEST_F(SelectorRowSorterTest, ModelRowMapsTheViewRows)
{
    OperatorTableModel model;
    SelectorRowSorter  sorter(model, nullptr);
    sorter.toggleSortOrder(OperatorTableModel::kDescriptionColumn);
    // "abs()" is the model row 6, "+" the model row 2.
    EXPECT_EQ(sorter.modelRow(0), 6);
    EXPECT_EQ(sorter.modelRow(1), 2);
    EXPECT_EQ(sorter.modelRow(-1), -1);
    EXPECT_EQ(sorter.modelRow(37), -1);
    EXPECT_THROW(sorter.toggleSortOrder(2), BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
