// The Variable Selector's table (OpenRocket's VariableTableModel): the port of its JUnit test and
// its rows and columns, which the probe expression-builder (tools/openrocket-probes) printed of
// OpenRocket's own table of a document with two custom expressions.

#include "QtRocket/gui/dialogs/customexpression/VariableTableModel.h"

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <QAbstractItemModelTester>
#include <QModelIndex>
#include <QString>
#include <QVariant>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using VariableTableModelTest = Gui::Test::GuiTest;

/// The probe's "VAR <row>" lines: each row's symbol, in the model's order (the document's flight
/// data types: the 71 built-in ones, then the two expressions').
constexpr std::array<std::string_view, 73> kSymbols{"t",
                                                    "h",
                                                    "ha",
                                                    "Vz",
                                                    "Az",
                                                    "Abz",
                                                    "Vt",
                                                    "At",
                                                    "Px",
                                                    "Ax",
                                                    "Abx",
                                                    "Py",
                                                    "Ay",
                                                    "Aby",
                                                    "Pl",
                                                    "\u03B8l",
                                                    "Vl",
                                                    "Al",
                                                    "\u03C6",
                                                    "\u03BB",
                                                    "g",
                                                    "\u03B1",
                                                    "d\u03A6",
                                                    "d\u03B8",
                                                    "d\u03A8",
                                                    "m",
                                                    "mp",
                                                    "Il",
                                                    "Ir",
                                                    "Cp",
                                                    "Cg",
                                                    "S",
                                                    "M",
                                                    "R",
                                                    "Ft",
                                                    "Twr",
                                                    "Fd",
                                                    "Cd",
                                                    "Cda",
                                                    "Cdf",
                                                    "Cdp",
                                                    "Cdb",
                                                    "Cn",
                                                    "CN\u03B1",
                                                    "C\u03B8",
                                                    "C\u03C4\u03A8",
                                                    "C\u03C4s",
                                                    "C\u03C4\u03A6",
                                                    "Cf\u03A6",
                                                    "C\u03B6\u03A6",
                                                    "C\u03B6\u03B8",
                                                    "C\u03B6\u03A8",
                                                    "Cdm",
                                                    "Cdm_aero",
                                                    "Cdm_prop",
                                                    "Ccm",
                                                    "\u03B6",
                                                    "\u03C9n",
                                                    "Ac",
                                                    "Lr",
                                                    "Ar",
                                                    "\u0398",
                                                    "\u03A6",
                                                    "Vw",
                                                    "\u03B8w",
                                                    "T",
                                                    "P",
                                                    "\u03C1",
                                                    "Vs",
                                                    "dt",
                                                    "tc",
                                                    "qtrProbeEk",
                                                    "qtrProbeOdd"};

/// The text the model row @p row shows in @p column, as UTF-8.
[[nodiscard]] std::string variableCell(const VariableTableModel& model, int row, int column)
{
    return QtStrings::toUtf8(model.cellText(row, column));
}

// Port of VariableTableModelTest.rowEqualToSizeReturnsNoSymbol (swing
// gui/customexpression/VariableTableModelTest.java).
TEST_F(VariableTableModelTest, RowEqualToSizeReturnsNoSymbol)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const VariableTableModel model(*document);

    EXPECT_EQ(model.getSymbolAt(model.rowCount()), QString());
}

TEST_F(VariableTableModelTest, GetSymbolAtGivesNothingOutsideTheRows)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const VariableTableModel model(*document);
    // The probe: getSymbolAt(-1) [] getSymbolAt(rows) [] getSymbolAt(0) [t].
    EXPECT_EQ(model.getSymbolAt(-1), QString());
    EXPECT_EQ(model.getSymbolAt(0), QStringLiteral("t"));
    // A new document has the 71 built-in types (FlightDataType.ALL_TYPES).
    EXPECT_EQ(model.rowCount(), 71);
}

TEST_F(VariableTableModelTest, TheRowsAreTheDocumentsFlightDataTypes)
{
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    const VariableTableModel                  model(*document);
    EXPECT_EQ(model.rowCount(), 73);
    EXPECT_EQ(model.columnCount(), 3);
    EXPECT_EQ(model.types(), document->getFlightDataTypes());
    EXPECT_EQ(Gui::Test::selectorColumnTexts(model, VariableTableModel::kSymbolColumn),
              Gui::Test::selectorTexts(kSymbols));

    // The probe's rows: the name, the symbol and the SI unit of the type's unit group (a
    // zero-width space for none).
    EXPECT_EQ(variableCell(model, 0, VariableTableModel::kNameColumn), "Time");
    EXPECT_EQ(variableCell(model, 0, VariableTableModel::kUnitsColumn), "s");
    EXPECT_EQ(variableCell(model, 4, VariableTableModel::kNameColumn), "Vertical acceleration");
    EXPECT_EQ(variableCell(model, 4, VariableTableModel::kUnitsColumn), "m/s\u00B2");
    EXPECT_EQ(variableCell(model, 18, VariableTableModel::kUnitsColumn), "\u00B0 N");
    EXPECT_EQ(variableCell(model, 27, VariableTableModel::kUnitsColumn), "kg\u00B7m\u00B2");
    EXPECT_EQ(variableCell(model, 31, VariableTableModel::kNameColumn),
              "Stability margin calibers");
    EXPECT_EQ(variableCell(model, 31, VariableTableModel::kUnitsColumn), "\u200B");
    EXPECT_EQ(variableCell(model, 43, VariableTableModel::kNameColumn),
              "Normal force coefficient derivative (CN\u03B1)");
    EXPECT_EQ(variableCell(model, 70, VariableTableModel::kNameColumn), "Computation time");
    EXPECT_EQ(variableCell(model, 71, VariableTableModel::kNameColumn), "Builder probe energy");
    EXPECT_EQ(variableCell(model, 71, VariableTableModel::kUnitsColumn), "J");
    EXPECT_EQ(variableCell(model, 72, VariableTableModel::kNameColumn), "Builder probe odd");
    EXPECT_EQ(variableCell(model, 72, VariableTableModel::kUnitsColumn), "furlongs");
    EXPECT_EQ(model.getSymbolAt(72), QStringLiteral("qtrProbeOdd"));
    EXPECT_EQ(&model.typeAt(1), &FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE));
}

TEST_F(VariableTableModelTest, TheColumnsAreNameSymbolAndUnits)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const VariableTableModel model(*document);
    EXPECT_EQ(model.headerData(0, Qt::Horizontal, Qt::DisplayRole).toString(),
              QStringLiteral("Name"));
    EXPECT_EQ(model.headerData(1, Qt::Horizontal, Qt::DisplayRole).toString(),
              QStringLiteral("Symbol"));
    EXPECT_EQ(model.headerData(2, Qt::Horizontal, Qt::DisplayRole).toString(),
              QStringLiteral("Units"));
    EXPECT_FALSE(model.headerData(0, Qt::Vertical, Qt::DisplayRole).isValid());
    EXPECT_FALSE(model.headerData(3, Qt::Horizontal, Qt::DisplayRole).isValid());
    EXPECT_EQ(model.flags(model.index(2, 2)), Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    EXPECT_FALSE(model.index(2, 0).data(Qt::ToolTipRole).isValid());
    EXPECT_FALSE(model.index(2, 0).data(Qt::EditRole).isValid());
}

TEST_F(VariableTableModelTest, TheRowsAreTheTypesWhenTheModelWasMade)
{
    // Java's constructor copies doc.getFlightDataTypes(): a later expression is not a row.
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const VariableTableModel model(*document);
    document->addCustomExpression(
        CustomExpression("Builder probe energy", "qtrProbeEk", "J", ".5*m*Vt^2"));
    EXPECT_EQ(model.rowCount(), 71);
    EXPECT_EQ(document->getFlightDataTypes().size(), 72U);
}

TEST_F(VariableTableModelTest, ARowOrAColumnOutsideTheTableIsABug)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const VariableTableModel model(*document);
    EXPECT_THROW(static_cast<void>(model.typeAt(71)), BugError);
    EXPECT_THROW(static_cast<void>(model.typeAt(-1)), BugError);
    EXPECT_THROW(static_cast<void>(model.cellText(0, 3)), BugError);
    EXPECT_THROW(static_cast<void>(VariableTableModel::columnName(-1)), BugError);
    EXPECT_FALSE(model.index(71, 0).isValid());
    EXPECT_EQ(model.rowCount(model.index(0, 0)), 0);
}

TEST_F(VariableTableModelTest, TheModelPassesQAbstractItemModelTester)
{
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    VariableTableModel                        model(*document);
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    EXPECT_EQ(model.rowCount(), 73);
}

}  // namespace

}  // namespace QtRocket::Gui
