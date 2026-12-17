// The Operator Selector's table (OpenRocket's OperatorTableModel, which has no JUnit test): its
// rows and columns, the descriptions' tool tips (OperatorSelector.wrap()) and the model's rules.
// The expected texts are what the probe expression-builder (tools/openrocket-probes) printed of
// OpenRocket's own table and selector.

#include "QtRocket/gui/dialogs/customexpression/OperatorTableModel.h"

#include <array>
#include <string>
#include <string_view>

#include <QAbstractItemModelTester>
#include <QModelIndex>
#include <QString>
#include <QVariant>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using OperatorTableModelTest = Gui::Test::GuiTest;

/// The probe's "OP <row>" lines: each row's operator, in the model's order.
constexpr std::array<std::string_view, 37> kOperators{
    "%",        "*",         "+",          "-",           "/",        "^",           "abs()",
    "acos()",   "asin()",    "atan()",     "binf([:],,)", "cbrt()",   "ceil()",      "cos()",
    "cosh()",   "exp()",     "expm1()",    "floor()",     "lclip(,)", "log()",       "log10()",
    "max([:])", "mean([:])", "min([:])",   "random()",    "rms([:])", "round()",     "sin()",
    "sinh()",   "sqrt()",    "stdev([:])", "tan()",       "tanh()",   "tnear([:],)", "trapz([:])",
    "uclip(,)", "var([:])"};

/// The probe's "OP <row>" lines: each row's description, in the model's order.
constexpr std::array<std::string_view, 37> kDescriptions{
    "Modulo",
    "Multiplication",
    "Addition",
    "Subtraction",
    "Division",
    "Exponentiation",
    "Absolute value",
    "Arc cosine",
    "Arc sine",
    "Arc tangent",
    "Gives the fraction of values in a given range (1st parameter) inside a bin with given lower "
    "(2nd parameter) and upper (3rd parameter) bounds",
    "Cubic root",
    "Ceiling (next integer value)",
    "Cosine",
    "Hyperbolic cosine",
    "Euler's number raised to the value (e^x)",
    "The same as exp(x)-1, but more accurate for small x",
    "Floor (previous integer value)",
    "Clips a value (1st parameter) to be no less than a given value (2nd parameter)",
    "Natural logarithm",
    "Base 10 logarithm",
    "The maximum value in a given range",
    "The arithmetic mean of a given range",
    "The minimum value in a given range",
    "Random number between zero and given value",
    "The root-mean-squared value of a given range",
    "Round to nearest integer value",
    "Sine",
    "Hyperbolic sine",
    "Square root",
    "The standard deviation of a given range",
    "Tangent",
    "Hyperbolic tangent",
    "Find the time corresponding to the point in a range (1st parameter) nearest to a given value "
    "(2nd parameter)",
    "Integrates the given range using trapezoidal integration",
    "Clips a value (1st parameter) to be no greater than a given value (2nd parameter)",
    "The variance of a given range"};

/// The tool tip of the model row @p row's Description cell, as UTF-8.
[[nodiscard]] std::string descriptionToolTip(const OperatorTableModel& model, int row)
{
    return QtStrings::toUtf8(
        model.index(row, OperatorTableModel::kDescriptionColumn).data(Qt::ToolTipRole).toString());
}

/// Whether every Operator cell of @p model has no tool tip (Java's mouse listener clears it
/// outside column 1).
[[nodiscard]] testing::AssertionResult noOperatorToolTips(const OperatorTableModel& model)
{
    for (int row = 0; row < model.rowCount(); ++row)
    {
        const QVariant tip =
            model.index(row, OperatorTableModel::kOperatorColumn).data(Qt::ToolTipRole);
        if (tip.isValid())
        {
            return testing::AssertionFailure() << "the row " << row << " has an Operator tool tip";
        }
    }
    return testing::AssertionSuccess();
}

/// wrapDescription(@p text) as UTF-8.
[[nodiscard]] std::string wrapped(const char* text)
{
    return QtStrings::toUtf8(OperatorTableModel::wrapDescription(QString::fromUtf8(text)));
}

TEST_F(OperatorTableModelTest, TheRowsAreOpenRocketsOperators)
{
    const OperatorTableModel model;
    EXPECT_EQ(model.rowCount(), 37);
    EXPECT_EQ(model.columnCount(), 2);
    EXPECT_EQ(Gui::Test::selectorColumnTexts(model, OperatorTableModel::kOperatorColumn),
              Gui::Test::selectorTexts(kOperators));
    EXPECT_EQ(Gui::Test::selectorColumnTexts(model, OperatorTableModel::kDescriptionColumn),
              Gui::Test::selectorTexts(kDescriptions));
    EXPECT_EQ(model.getOperatorAt(22), QStringLiteral("mean([:])"));
    EXPECT_EQ(model.getDescriptionAt(22), QStringLiteral("The arithmetic mean of a given range"));
    EXPECT_EQ(OperatorTableModel::description("Operator.hcos"),
              QStringLiteral("Hyperbolic cosine"));
}

TEST_F(OperatorTableModelTest, TheColumnsAreOperatorAndDescription)
{
    const OperatorTableModel model;
    EXPECT_EQ(model.headerData(0, Qt::Horizontal, Qt::DisplayRole).toString(),
              QStringLiteral("Operator"));
    EXPECT_EQ(model.headerData(1, Qt::Horizontal, Qt::DisplayRole).toString(),
              QStringLiteral("Description"));
    EXPECT_FALSE(model.headerData(0, Qt::Vertical, Qt::DisplayRole).isValid());
    EXPECT_FALSE(model.headerData(2, Qt::Horizontal, Qt::DisplayRole).isValid());
    // Enabled and selectable, never editable.
    EXPECT_EQ(model.flags(model.index(3, 1)), Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    EXPECT_EQ(model.flags(QModelIndex()), Qt::NoItemFlags);
    EXPECT_FALSE(model.index(3, 0).data(Qt::EditRole).isValid());
}

TEST_F(OperatorTableModelTest, TheDescriptionsToolTipsAreWrappedAtSixty)
{
    // OperatorSelector.java:66-80 and 173-181, as the probe printed them; "<br>" is a line end
    // here, and the repeated "<html>" is gone (the deviation of wrapDescription()).
    const OperatorTableModel model;
    EXPECT_EQ(descriptionToolTip(model, 10),
              "Gives the fraction of values in a given range (1st\nparameter) inside a bin with "
              "given lower (2nd parameter) and\nupper (3rd parameter) bounds");
    EXPECT_EQ(descriptionToolTip(model, 18),
              "Clips a value (1st parameter) to be no less than a given\nvalue (2nd parameter)");
    EXPECT_EQ(descriptionToolTip(model, 33),
              "Find the time corresponding to the point in a range (1st\nparameter) nearest to a "
              "given value (2nd parameter)");
    EXPECT_EQ(descriptionToolTip(model, 35),
              "Clips a value (1st parameter) to be no greater than a given\nvalue (2nd parameter)");
    // The shorter ones as they are.
    EXPECT_EQ(descriptionToolTip(model, 16), "The same as exp(x)-1, but more accurate for small x");
    EXPECT_EQ(descriptionToolTip(model, 0), "Modulo");
    EXPECT_TRUE(noOperatorToolTips(model));
}

TEST_F(OperatorTableModelTest, WrapIsOpenRocketsWrap)
{
    // The probe's WRAP lines (OperatorSelector.wrap(text, 60)).
    EXPECT_EQ(wrapped(""), "");
    EXPECT_EQ(wrapped("short"), "short");
    EXPECT_EQ(wrapped("   padded and short   "), "padded and short");
    // 59 chars stay one line, 60 are wrapped.
    EXPECT_EQ(wrapped("exactly sixty characters long, which is not less than sixty"),
              "exactly sixty characters long, which is not less than sixty");
    EXPECT_EQ(wrapped("exactly sixty characters long, which is not less than sixty!"),
              "exactly sixty characters long, which is not less than\nsixty!");
    // A line end among the first 60 chars: a blank line after the first line.
    EXPECT_EQ(wrapped("a first line\nand a second one that is long enough to be wrapped somewhere "
                      "after sixty"),
              "a first line\n\nand a second one that is long enough to be wrapped somewhere\n"
              "after sixty");
    // The last break may be a tab or a hyphen, which starts the next line.
    EXPECT_EQ(wrapped("a text whose last break before sixty is a\ttab, followed by enough words to "
                      "wrap it"),
              "a text whose last break before sixty is a\ttab, followed by\nenough words to wrap "
              "it");
    EXPECT_EQ(wrapped("a text whose last break before the sixtieth character is a-hyphen and more "
                      "words"),
              "a text whose last break before the sixtieth character is a\n-hyphen and more "
              "words");
    EXPECT_EQ(wrapped("Gives the fraction of values in a given range (1st parameter) inside a bin "
                      "with given lower"),
              "Gives the fraction of values in a given range (1st\nparameter) inside a bin with "
              "given lower");
}

TEST_F(OperatorTableModelTest, WrapBreaksAWordWithoutABreak)
{
    // The deviation of wrapDescription(): OpenRocket's wrap() throws
    // StringIndexOutOfBoundsException for the first (no break) and StackOverflowError for the
    // second (a hyphen first, no other break), as the probe printed; QtRocket breaks after the
    // first 60 chars.
    EXPECT_EQ(
        wrapped("abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz"),
        "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefgh\nijklmnopqrstuvwxyz");
    EXPECT_EQ(
        wrapped("-abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz"),
        "-abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefg\nhijklmnopqrstuvwxyz");
}

TEST_F(OperatorTableModelTest, ARowOrAKeyOutsideTheTableIsABug)
{
    const OperatorTableModel model;
    EXPECT_THROW(static_cast<void>(model.getOperatorAt(37)), BugError);
    EXPECT_THROW(static_cast<void>(model.getOperatorAt(-1)), BugError);
    EXPECT_THROW(static_cast<void>(model.getDescriptionAt(37)), BugError);
    EXPECT_THROW(static_cast<void>(OperatorTableModel::description("Operator.none")), BugError);
    EXPECT_THROW(static_cast<void>(OperatorTableModel::columnName(2)), BugError);
    // The model's own reads give nothing outside it.
    EXPECT_FALSE(model.index(37, 0).isValid());
    EXPECT_EQ(model.rowCount(model.index(0, 0)), 0);
}

TEST_F(OperatorTableModelTest, TheModelPassesQAbstractItemModelTester)
{
    OperatorTableModel             model;
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    EXPECT_EQ(model.rowCount(), 37);
}

}  // namespace

}  // namespace QtRocket::Gui
