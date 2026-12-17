// The Expression Builder (OpenRocket's ExpressionBuilderDialog, which has no JUnit test): its walk,
// LEDs and pasteIntoExpression() as the probe expression-builder (tools/openrocket-probes) printed
// OpenRocket's; the insertions through the selectors, OK, Cancel, the close button and Escape on
// the copy it edits (OpenRocket bugs 148, 149 and 150's GUI path, each failing on OpenRocket's
// behaviour), and the Enter key.

#include "QtRocket/gui/dialogs/customexpression/ExpressionBuilderDialog.h"

#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QApplication>
#include <QDialog>
#include <QFontMetrics>
#include <QLabel>
#include <QLatin1Char>
#include <QLineEdit>
#include <QObject>
#include <QPixmap>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionSelectorDialog.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CompiledCustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"
#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"
#include "simulation/customexpression/CustomExpressionTestSupport.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using ExpressionBuilderDialogTest = Gui::Test::GuiTest;

using Led = Icons::Led;

/// The probe's LED line of @p builder: "name OK unit Bad expression Bad ok false" (a LED by its
/// icon's description, "OK" green, "Bad" red).
[[nodiscard]] std::string ledLine(const ExpressionBuilderDialog& builder)
{
    const auto led = [](Led state) { return std::string(state == Led::GREEN ? "OK" : "Bad"); };
    return "name " + led(builder.nameLed()) + " unit " + led(builder.unitLed()) + " expression " +
           led(builder.expressionLed()) + " ok " +
           (builder.okButton().isEnabled() ? "true" : "false");
}

/// The four texts of @p expression, "[name] [symbol] [unit] [expression]".
[[nodiscard]] std::string textsOf(const CustomExpression& expression)
{
    return "[" + expression.getName() + "] [" + expression.getSymbol() + "] [" +
           expression.getUnit() + "] [" + expression.getExpressionString() + "]";
}

/// The builder's fields, in the probe's order of the walk.
enum class Field
{
    NAME,
    SYMBOL,
    UNIT,
    EXPRESSION,
};

/// @p field of @p builder.
[[nodiscard]] QLineEdit& fieldOf(const ExpressionBuilderDialog& builder, Field field)
{
    switch (field)
    {
        case Field::NAME:
            return builder.nameField();
        case Field::SYMBOL:
            return builder.symbolField();
        case Field::UNIT:
            return builder.unitField();
        case Field::EXPRESSION:
            return builder.expressionField();
    }
    return builder.expressionField();
}

/// A step of the probe's "after ...: <LEDs>" lines: a field's new text and the LEDs then.
struct LedStep
{
    Field       field;
    const char* text;
    const char* leds;
};

/// The probe's steps on a new document's builder (its commits and key releases are edits here).
constexpr std::array<LedStep, 12> kLedSteps{{
    {.field = Field::NAME,
     .text  = "Average mass",
     .leds  = "name OK unit Bad expression Bad ok false"},
    {.field = Field::SYMBOL, .text = "Mavg", .leds = "name OK unit OK expression Bad ok false"},
    {.field = Field::UNIT, .text = "kg", .leds = "name OK unit OK expression Bad ok false"},
    {.field = Field::EXPRESSION,
     .text  = "mean(m[0:t])",
     .leds  = "name OK unit OK expression OK ok true"},
    {.field = Field::NAME,
     .text  = "Average (mass",
     .leds  = "name Bad unit OK expression OK ok false"},
    {.field = Field::NAME, .text = "Average mass", .leds = "name OK unit OK expression OK ok true"},
    {.field = Field::SYMBOL, .text = "Mavg1", .leds = "name OK unit Bad expression OK ok false"},
    {.field = Field::SYMBOL, .text = "", .leds = "name OK unit Bad expression OK ok false"},
    {.field = Field::SYMBOL, .text = "Mavg", .leds = "name OK unit OK expression OK ok true"},
    {.field = Field::UNIT, .text = "", .leds = "name OK unit OK expression OK ok true"},
    {.field = Field::EXPRESSION, .text = "h)(", .leds = "name OK unit OK expression Bad ok false"},
    {.field = Field::EXPRESSION,
     .text  = "mean(m[0:t])",
     .leds  = "name OK unit OK expression OK ok true"},
}};

/// Whether each of kLedSteps, applied to @p builder in turn, gives the probe's LEDs.
[[nodiscard]] testing::AssertionResult followsTheProbesLedSteps(
    const ExpressionBuilderDialog& builder)
{
    for (const LedStep& step : kLedSteps)
    {
        fieldOf(builder, step.field).setText(QString::fromUtf8(step.text));
        if (ledLine(builder) != step.leds)
        {
            return testing::AssertionFailure()
                   << "after the text [" << step.text << "]: " << ledLine(builder)
                   << " (OpenRocket: " << step.leds << ")";
        }
    }
    return testing::AssertionSuccess();
}

/// pasteIntoExpression(@p inserted) into the expression field holding @p text with its cursor
/// at @p cursor: the probe's "-> [text] caret N".
[[nodiscard]] std::string pasted(ExpressionBuilderDialog& builder, const char* text, int cursor,
                                 const char* inserted)
{
    builder.expressionField().setText(QString::fromUtf8(text));
    builder.expressionField().setCursorPosition(cursor);
    builder.pasteIntoExpression(QString::fromUtf8(inserted));
    return "[" + QtStrings::toUtf8(builder.expressionField().text()) + "] caret " +
           std::to_string(builder.expressionField().cursorPosition());
}

/// Selects the row of the text given in the selector shown (an Operator or a Variable Selector)
/// and clicks Insert.
class InsertRow
{
public:
    explicit InsertRow(QString text) : m_text(std::move(text)) { }

    void operator()(QWidget& shown) const
    {
        auto* const selector = qobject_cast<ExpressionSelectorDialog*>(&shown);
        ASSERT_NE(selector, nullptr) << "not a selector: " << shown.metaObject()->className();
        if (!Gui::Test::selectSelectorRow(*selector, m_text))
        {
            ADD_FAILURE() << "no row " << m_text.toStdString();
            selector->reject();
            return;
        }
        selector->insertButton().click();
    }

private:
    QString m_text;
};

/// The name, symbol and unit of the expression the insertion test builds: a symbol of the tests'
/// own (the type it would register meets no other test's).
void fillNewExpression(const ExpressionBuilderDialog& builder)
{
    builder.nameField().setText(QStringLiteral("Builder product"));
    builder.symbolField().setText(QStringLiteral("qtrBuilderProduct"));
    builder.unitField().setText(QStringLiteral("kg m"));
}

/// Whether the LEDs and OK of @p builder show the checks of its copy (CustomExpression's, over its
/// checked types).
[[nodiscard]] testing::AssertionResult showsTheChecks(const ExpressionBuilderDialog& builder)
{
    const CustomExpression&                   expression = builder.expression();
    const std::vector<const FlightDataType*>& types      = builder.checkedTypes();
    const auto led = [](bool valid) { return valid ? Led::GREEN : Led::RED; };
    if (builder.nameLed() != led(expression.checkName(types)) ||
        builder.unitLed() != led(expression.checkUnit() && expression.checkSymbol(types)) ||
        builder.expressionLed() != led(expression.checkExpression(types)) ||
        builder.okButton().isEnabled() != expression.checkAll(types))
    {
        return testing::AssertionFailure() << "the LEDs and OK do not show the checks of "
                                           << textsOf(expression) << ": " << ledLine(builder);
    }
    return testing::AssertionSuccess();
}

/// Clicks OK of @p builder, which must be enabled; else a failure, and Cancel (so that the test
/// goes on).
void clickOK(ExpressionBuilderDialog& builder)
{
    if (!builder.okButton().isEnabled())
    {
        ADD_FAILURE() << "OK is disabled: " << ledLine(builder);
        builder.reject();
        return;
    }
    builder.okButton().click();
}

/// Clicks @p button of a builder (Insert Operator or Insert Variable) and inserts the row @p text
/// of the selector it opens.
void insertThrough(QPushButton& button, const QString& text)
{
    const Gui::Test::NextModalDialog insert{InsertRow(text)};
    button.click();
}

/// Whether the expression field and the copy of @p builder hold @p expression, with the LEDs and
/// OK showing its checks.
[[nodiscard]] testing::AssertionResult holdsExpression(const ExpressionBuilderDialog& builder,
                                                       const std::string&             expression)
{
    const std::string field = QtStrings::toUtf8(builder.expressionField().text());
    if (field != expression || builder.expression().getExpressionString() != expression)
    {
        return testing::AssertionFailure()
               << "the field holds [" << field << "] and the copy ["
               << builder.expression().getExpressionString() << "], not [" << expression << "]";
    }
    return showsTheChecks(builder);
}

/// The builder shown: the expression "h", then "*" inserted after it through Insert Operator and
/// "m" after that through Insert Variable, then OK (OpenRocket bug 148).
void insertAndAccept(QWidget& shown)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    ASSERT_NE(builder, nullptr) << "not the builder: " << shown.metaObject()->className();
    fillNewExpression(*builder);
    builder->expressionField().setText(QStringLiteral("h"));
    builder->expressionField().setCursorPosition(1);
    insertThrough(builder->insertOperatorButton(), QStringLiteral("*"));
    // The expression is the field's, and the LEDs and OK show its checks (OpenRocket's expression
    // stays "h", and its LEDs and OK show the checks of "h").
    EXPECT_TRUE(holdsExpression(*builder, "h * "));
    insertThrough(builder->insertVariableButton(), QStringLiteral("m"));
    EXPECT_TRUE(holdsExpression(*builder, "h *  m "));
    EXPECT_EQ(builder->expressionLed(), Led::GREEN);
    clickOK(*builder);
}

/// The builder shown: a valid expression filled in, then Cancel.
void fillAndCancel(QWidget& shown)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    ASSERT_NE(builder, nullptr);
    fillNewExpression(*builder);
    builder->expressionField().setText(QStringLiteral("2*h"));
    EXPECT_TRUE(builder->okButton().isEnabled());
    builder->cancelButton().click();
}

/// The builder shown: a valid expression filled in, then Escape.
void fillAndEscape(QWidget& shown)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    ASSERT_NE(builder, nullptr);
    fillNewExpression(*builder);
    builder->expressionField().setText(QStringLiteral("2*h"));
    QTest::keyClick(builder, Qt::Key_Escape);
}

/// The builder of an existing expression shown: its name emptied and its expression made one
/// that does not build, then the window's close button (OpenRocket bug 149).
void spoilAndClose(QWidget& shown)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    ASSERT_NE(builder, nullptr);
    EXPECT_TRUE(builder->isEditing());
    builder->nameField().setText(QString());
    builder->expressionField().setText(QStringLiteral("h)("));
    EXPECT_FALSE(builder->okButton().isEnabled());
    EXPECT_TRUE(builder->close());
}

/// The builder of an existing expression shown: its expression changed, then Cancel (OpenRocket
/// bug 150, its GUI path).
void changeAndCancel(QWidget& shown)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    ASSERT_NE(builder, nullptr);
    builder->expressionField().setText(QStringLiteral("h[0.2]+1"));
    EXPECT_TRUE(builder->okButton().isEnabled());
    builder->cancelButton().click();
}

/// The builder of an existing expression shown: renamed, then OK.
void renameAndAccept(QWidget& shown)
{
    auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
    ASSERT_NE(builder, nullptr);
    builder->nameField().setText(QStringLiteral("Builder probe energy renamed"));
    clickOK(*builder);
}

/// The value of @p expression of @p document on the custom expressions' synthetic flight (the
/// parity tables' flight, time step 0.05 s).
[[nodiscard]] double evaluatedOnTheSyntheticFlight(const OpenRocketDocument& document,
                                                   const CustomExpression&   expression)
{
    const CompiledCustomExpression compiled =
        CompiledCustomExpression::compile(expression, document.getFlightDataTypes());
    const std::shared_ptr<FlightDataBranch> branch = QtRocket::Test::syntheticFlightBranch();
    return compiled.evaluateDouble(CustomExpressionFlight(*branch, 0.05));
}

TEST_F(ExpressionBuilderDialogTest, TheBuilderIsOpenRockets)
{
    // The probe's walk of a new expression's builder: title [Expression Builder], DOCUMENT_MODAL;
    // the labels Name, Symbol, Units and Expression; the fields empty (20, 5, 5 and 20 columns);
    // the three LEDs red ("Bad") with their tool tips; Insert Operator, Insert Variable and Cancel
    // enabled, OK disabled.
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const ExpressionBuilderDialog builder(*document, nullptr);
    EXPECT_EQ(builder.objectName(), QStringLiteral("expressionBuilderDialog"));
    EXPECT_EQ(builder.windowTitle(), QStringLiteral("Expression Builder"));
    EXPECT_EQ(builder.windowModality(), Qt::WindowModal);
    EXPECT_FALSE(builder.isEditing());
    EXPECT_EQ(builder.checkedTypes(), document->getFlightDataTypes());

    EXPECT_EQ(builder.nameLabel().text(), QStringLiteral("Name"));
    EXPECT_EQ(builder.symbolLabel().text(), QStringLiteral("Symbol"));
    EXPECT_EQ(builder.unitLabel().text(), QStringLiteral("Units"));
    EXPECT_EQ(builder.expressionLabel().text(), QStringLiteral("Expression"));
    EXPECT_EQ(builder.nameLabel().objectName(), QStringLiteral("nameLabel"));
    EXPECT_EQ(builder.nameField().objectName(), QStringLiteral("nameField"));
    EXPECT_EQ(builder.symbolField().objectName(), QStringLiteral("symbolField"));
    EXPECT_EQ(builder.unitField().objectName(), QStringLiteral("unitField"));
    EXPECT_EQ(builder.expressionField().objectName(), QStringLiteral("expressionField"));
    EXPECT_TRUE(builder.nameField().text().isEmpty());
    EXPECT_TRUE(builder.symbolField().text().isEmpty());
    EXPECT_TRUE(builder.unitField().text().isEmpty());
    EXPECT_TRUE(builder.expressionField().text().isEmpty());
    const int m = QFontMetrics(builder.nameField().font()).horizontalAdvance(QLatin1Char('m'));
    EXPECT_EQ(builder.nameField().minimumWidth(), 20 * m);
    EXPECT_EQ(builder.symbolField().minimumWidth(), 5 * m);
    EXPECT_EQ(builder.unitField().minimumWidth(), 5 * m);
    EXPECT_EQ(builder.expressionField().minimumWidth(), 20 * m);

    EXPECT_EQ(builder.nameCheck().objectName(), QStringLiteral("nameCheck"));
    EXPECT_EQ(builder.unitCheck().objectName(), QStringLiteral("unitCheck"));
    EXPECT_EQ(builder.expressionCheck().objectName(), QStringLiteral("expressionCheck"));
    EXPECT_EQ(builder.nameCheck().toolTip(),
              QStringLiteral("Name must not have already been used"));
    EXPECT_EQ(builder.unitCheck().toolTip(),
              QStringLiteral("Symbol must not have already been used"));
    EXPECT_EQ(builder.expressionCheck().toolTip(),
              QStringLiteral("Expression must use only known symbols and operators"));
    EXPECT_EQ(ledLine(builder), "name Bad unit Bad expression Bad ok false");
    EXPECT_EQ(builder.nameCheck().pixmap().size(), QSize(16, 16));

    EXPECT_EQ(builder.insertOperatorButton().text(), QStringLiteral("Insert Operator"));
    EXPECT_EQ(builder.insertVariableButton().text(), QStringLiteral("Insert Variable"));
    EXPECT_EQ(builder.cancelButton().text(), QStringLiteral("Cancel"));
    EXPECT_EQ(builder.okButton().text(), QStringLiteral("OK"));
    EXPECT_EQ(builder.insertOperatorButton().objectName(), QStringLiteral("insertOperatorButton"));
    EXPECT_EQ(builder.insertVariableButton().objectName(), QStringLiteral("insertVariableButton"));
    EXPECT_EQ(builder.cancelButton().objectName(), QStringLiteral("cancelButton"));
    EXPECT_EQ(builder.okButton().objectName(), QStringLiteral("okButton"));
    EXPECT_TRUE(builder.insertOperatorButton().isEnabled());
    EXPECT_TRUE(builder.insertVariableButton().isEnabled());
    EXPECT_TRUE(builder.cancelButton().isEnabled());
    EXPECT_FALSE(builder.okButton().isEnabled());
    // No button is a default button: Enter moves the focus.
    EXPECT_FALSE(builder.okButton().autoDefault());
    EXPECT_FALSE(builder.cancelButton().autoDefault());
    EXPECT_FALSE(builder.insertOperatorButton().autoDefault());
    EXPECT_FALSE(builder.insertVariableButton().autoDefault());
    EXPECT_EQ(builder.okButton().maximumWidth(), ExpressionBuilderDialog::kButtonMaximumWidth);
    EXPECT_EQ(builder.cancelButton().maximumWidth(), ExpressionBuilderDialog::kButtonMaximumWidth);
}

TEST_F(ExpressionBuilderDialogTest, TheLedsAndOKFollowTheChecks)
{
    // The probe's "after ..." lines; here every edit is checked at once (OpenRocket: at a field's
    // focus loss, the expression at a key release).
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const ExpressionBuilderDialog builder(*document, nullptr);
    EXPECT_TRUE(followsTheProbesLedSteps(builder));
    // The copy holds what the fields hold.
    EXPECT_EQ(textsOf(builder.expression()), "[Average mass] [Mavg] [] [mean(m[0:t])]");
}

TEST_F(ExpressionBuilderDialogTest, TheChecksCompareWithTheDocumentsTypes)
{
    // The checks are CustomExpression's over the document's types, with the fixes of run 1: a
    // symbol another type has (OpenRocket bug 144: "h", and an expression's "qtrProbeEk") and a
    // name another type has (bug 145: "altitude") turn their LED red, where OpenRocket's is green.
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    const ExpressionBuilderDialog             builder(*document, nullptr);
    builder.nameField().setText(QStringLiteral("Builder height"));
    builder.symbolField().setText(QStringLiteral("qtrBuilderHeight"));
    builder.expressionField().setText(QStringLiteral("2*m"));
    EXPECT_EQ(ledLine(builder), "name OK unit OK expression OK ok true");
    builder.symbolField().setText(QStringLiteral("h"));
    EXPECT_EQ(ledLine(builder), "name OK unit Bad expression OK ok false");
    builder.symbolField().setText(QStringLiteral("qtrProbeEk"));
    EXPECT_EQ(ledLine(builder), "name OK unit Bad expression OK ok false");
    builder.symbolField().setText(QStringLiteral("qtrBuilderHeight"));
    builder.nameField().setText(QStringLiteral("altitude"));
    EXPECT_EQ(ledLine(builder), "name Bad unit OK expression OK ok false");
    // An expression of the document's (qtrProbeOdd) is a variable of the expression.
    builder.nameField().setText(QStringLiteral("Builder height"));
    builder.expressionField().setText(QStringLiteral("qtrProbeOdd*2"));
    EXPECT_EQ(ledLine(builder), "name OK unit OK expression OK ok true");
}

TEST_F(ExpressionBuilderDialogTest, AnEditStartsFromTheExpression)
{
    // The probe's builder of an existing expression: fields [Builder probe energy] [qtrProbeEk]
    // [J] [.5*m*Vt^2], all green: the expression's own name and symbol are no other type's.
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    const CustomExpression                    edited   = document->getCustomExpressions().front();
    const ExpressionBuilderDialog             builder(*document, edited, nullptr);
    EXPECT_TRUE(builder.isEditing());
    EXPECT_EQ(builder.nameField().text(), QStringLiteral("Builder probe energy"));
    EXPECT_EQ(builder.symbolField().text(), QStringLiteral("qtrProbeEk"));
    EXPECT_EQ(builder.unitField().text(), QStringLiteral("J"));
    EXPECT_EQ(builder.expressionField().text(), QStringLiteral(".5*m*Vt^2"));
    EXPECT_EQ(ledLine(builder), "name OK unit OK expression OK ok true");
    EXPECT_EQ(builder.expression(), edited);
    EXPECT_EQ(builder.checkedTypes(),
              CustomExpression::otherTypes(document->getFlightDataTypes(), edited));
    EXPECT_EQ(builder.checkedTypes().size(), 72U);
    // The other expression's symbol stays refused.
    builder.symbolField().setText(QStringLiteral("qtrProbeOdd"));
    EXPECT_EQ(ledLine(builder), "name OK unit Bad expression OK ok false");
}

TEST_F(ExpressionBuilderDialogTest, PasteInsertsAtTheCursor)
{
    // The probe's PASTE lines: the text before the cursor, a space, the text, a space and the
    // rest; the cursor after the first '(' of the text, else after the space that follows it.
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    ExpressionBuilderDialog builder(*document, nullptr);
    EXPECT_EQ(pasted(builder, "h", 1, "*"), "[h * ] caret 4");
    EXPECT_EQ(pasted(builder, "h", 0, "*"), "[ * h] caret 3");
    EXPECT_EQ(pasted(builder, "h", 1, "mean([:])"), "[h mean([:]) ] caret 7");
    EXPECT_EQ(pasted(builder, "", 0, "lclip(,)"), "[ lclip(,) ] caret 7");
    EXPECT_EQ(pasted(builder, "2*", 2, "h"), "[2* h ] caret 5");
    EXPECT_EQ(pasted(builder, "ab", 1, "Vz"), "[a Vz b] caret 5");
    // The field has the focus, and the copy holds the field's text (OpenRocket bug 148).
    EXPECT_EQ(builder.focusWidget(), &builder.expressionField());
    EXPECT_EQ(builder.expression().getExpressionString(), "a Vz b");
}

TEST_F(ExpressionBuilderDialogTest, AnInsertedOperatorAndVariableAreKeptByOK)
{
    // OpenRocket bug 148: Insert Operator and Insert Variable followed by OK. OpenRocket saves the
    // expression as it was before the insertions (the probes: field "h * ", saved "h").
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    std::optional<CustomExpression> built;
    {
        const Gui::Test::NextModalDialog build(&insertAndAccept);
        built = ExpressionBuilderDialog::createExpression(nullptr, *document);
        EXPECT_TRUE(build.acted());
    }
    ASSERT_TRUE(built.has_value());
    EXPECT_EQ(textsOf(built.value_or(CustomExpression())),
              "[Builder product] [qtrBuilderProduct] [kg m] [h *  m ]");
    // The builder never changes the document: its caller adds the expression.
    EXPECT_TRUE(document->getCustomExpressions().empty());
}

TEST_F(ExpressionBuilderDialogTest, CancelAndEscapeKeepNothing)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    {
        const Gui::Test::NextModalDialog cancel(&fillAndCancel);
        EXPECT_EQ(ExpressionBuilderDialog::createExpression(nullptr, *document), std::nullopt);
    }
    {
        const Gui::Test::NextModalDialog escape(&fillAndEscape);
        EXPECT_EQ(ExpressionBuilderDialog::createExpression(nullptr, *document), std::nullopt);
    }
    EXPECT_TRUE(document->getCustomExpressions().empty());
}

TEST_F(ExpressionBuilderDialogTest, TheCloseButtonKeepsNoEdit)
{
    // OpenRocket bug 149: OpenRocket's builder edits the document's expression and hides itself on
    // the close button, which leaves the emptied name and the expression "h)(" in the document
    // (the scout's probe: name=[] expression=[h)(], checkAll false). Here the edit is discarded.
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    const std::vector<CustomExpression>       before   = document->getCustomExpressions();
    {
        const Gui::Test::NextModalDialog close(&spoilAndClose);
        EXPECT_EQ(ExpressionBuilderDialog::editExpression(nullptr, *document, before.front()),
                  std::nullopt);
    }
    EXPECT_EQ(document->getCustomExpressions(), before);
}

TEST_F(ExpressionBuilderDialogTest, OKGivesTheEditedCopy)
{
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    const std::vector<CustomExpression>       before   = document->getCustomExpressions();
    std::optional<CustomExpression>           edited;
    {
        const Gui::Test::NextModalDialog rename(&renameAndAccept);
        edited = ExpressionBuilderDialog::editExpression(nullptr, *document, before.front());
    }
    ASSERT_TRUE(edited.has_value());
    EXPECT_EQ(textsOf(edited.value_or(CustomExpression())),
              "[Builder probe energy renamed] [qtrProbeEk] [J] [.5*m*Vt^2]");
    EXPECT_EQ(document->getCustomExpressions(), before);
}

TEST_F(ExpressionBuilderDialogTest, CancelAfterAnEditKeepsAnIndexAndARangeWorking)
{
    // OpenRocket bug 150, its GUI path: in OpenRocket, Cancel after an edit of an expression with
    // an index or a range restores it from a shallow clone whose sub-expressions the edit
    // cleared, and the expression evaluates NaN until the design is opened again (the scout's
    // probe: 55.0 before, NaN after Cancel). The builder edits a copy: the document's expression
    // keeps its value.
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    document->addCustomExpression(CustomExpression("Builder altitude at a tenth", "qtrBuilderTenth",
                                                   "m", "h[0.1] + mean(h[0:0.1])"));
    const CustomExpression original = document->getCustomExpressions().front();
    const double           before   = evaluatedOnTheSyntheticFlight(*document, original);
    EXPECT_FALSE(std::isnan(before));
    {
        const Gui::Test::NextModalDialog cancel(&changeAndCancel);
        EXPECT_EQ(ExpressionBuilderDialog::editExpression(nullptr, *document, original),
                  std::nullopt);
    }
    ASSERT_EQ(document->getCustomExpressions().size(), 1U);
    EXPECT_EQ(document->getCustomExpressions().front(), original);
    const double after =
        evaluatedOnTheSyntheticFlight(*document, document->getCustomExpressions().front());
    EXPECT_EQ(after, before);
}

TEST_F(ExpressionBuilderDialogTest, EnterMovesTheFocusOn)
{
    // Java: Enter in a field transfers the focus to the next one; no button is the default, so
    // Enter never accepts the dialog.
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    ExpressionBuilderDialog builder(*document, nullptr);
    ASSERT_TRUE(Gui::Test::showActive(builder));
    builder.nameField().setFocus();
    QTest::keyClick(&builder.nameField(), Qt::Key_Return);
    EXPECT_EQ(QApplication::focusWidget(), &builder.symbolField());
    QTest::keyClick(&builder.symbolField(), Qt::Key_Return);
    EXPECT_EQ(QApplication::focusWidget(), &builder.unitField());
    QTest::keyClick(&builder.unitField(), Qt::Key_Return);
    EXPECT_EQ(QApplication::focusWidget(), &builder.expressionField());
    // A valid expression and Enter: still open.
    fillNewExpression(builder);
    builder.expressionField().setText(QStringLiteral("2*h"));
    ASSERT_TRUE(builder.okButton().isEnabled());
    QTest::keyClick(&builder.expressionField(), Qt::Key_Return);
    EXPECT_TRUE(builder.isVisible());
    EXPECT_EQ(builder.result(), QDialog::Rejected);
    builder.cancelButton().click();
    EXPECT_FALSE(builder.isVisible());
}

}  // namespace

}  // namespace QtRocket::Gui
