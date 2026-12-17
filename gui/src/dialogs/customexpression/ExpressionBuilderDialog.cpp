#include "QtRocket/gui/dialogs/customexpression/ExpressionBuilderDialog.h"

#include <optional>

#include <QChar>
#include <QDialog>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLatin1Char>
#include <QLineEdit>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QSizePolicy>
#include <QString>
#include <QWidget>
#include <Qt>
#include <QtTypes>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/dialogs/customexpression/OperatorSelector.h"
#include "QtRocket/gui/dialogs/customexpression/VariableSelector.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"

namespace QtRocket::Gui
{

namespace
{

/// Java's new JPanel() between the symbol's field and "Units": a FlowLayout panel, whose
/// preferred width is its two gaps of 5 pixels.
constexpr int kSymbolRowFillerWidth = 10;

/// The context of the builder's error reports.
[[nodiscard]] QString builderContext()
{
    return QStringLiteral("Expression Builder");
}

/// A field of the builder, named @p name, @p columns widths of the letter 'm' wide at least
/// (JTextField's columns), showing @p text.
[[nodiscard]] QLineEdit* builderField(QWidget* parent, const QString& name, int columns,
                                      const QString& text)
{
    auto* field = makeChild<QLineEdit>(parent, text);
    field->setObjectName(name);
    field->setMinimumWidth(QFontMetrics(field->font()).horizontalAdvance(QLatin1Char('m')) *
                           columns);
    return field;
}

/// A label of the builder, named @p name.
[[nodiscard]] QLabel* builderLabel(QWidget* parent, const QString& text, const QString& name)
{
    auto* label = makeChild<QLabel>(parent, text);
    label->setObjectName(name);
    return label;
}

/// A LED of the builder, named @p name, red until the checks run, with the tool tip @p toolTip.
[[nodiscard]] QLabel* builderLed(QWidget* parent, const QString& name, const QString& toolTip)
{
    auto* led = makeChild<QLabel>(parent);
    led->setObjectName(name);
    led->setPixmap(Icons::ledPixmap(Icons::Led::RED));
    led->setToolTip(toolTip);
    return led;
}

/// A button of the builder, named @p name, never a default button (Enter moves the focus).
[[nodiscard]] QPushButton* builderButton(QWidget* parent, const QString& text, const QString& name)
{
    auto* button = makeChild<QPushButton>(parent, text);
    button->setObjectName(name);
    button->setAutoDefault(false);
    return button;
}

/// What a builder shown by @p dialog gave: the expression of an accepted dialog that still
/// exists, else nullopt.
[[nodiscard]] std::optional<CustomExpression> resultOf(ModalDialog<ExpressionBuilderDialog>& dialog)
{
    const int                            result   = dialog.exec();
    const ExpressionBuilderDialog* const answered = dialog.get();
    if (result != QDialog::Accepted || answered == nullptr)
    {
        return std::nullopt;
    }
    return answered->expression();
}

}  // namespace

ExpressionBuilderDialog::ExpressionBuilderDialog(const OpenRocketDocument& document,
                                                 QWidget*                  parent)
  : QDialog(parent),
    m_document(&document),
    m_editing(false),
    m_checkedTypes(document.getFlightDataTypes())
{
    build();
}

ExpressionBuilderDialog::ExpressionBuilderDialog(const OpenRocketDocument& document,
                                                 const CustomExpression& edited, QWidget* parent)
  : QDialog(parent),
    m_document(&document),
    m_expression(edited),
    m_editing(true),
    m_checkedTypes(CustomExpression::otherTypes(document.getFlightDataTypes(), edited))
{
    build();
}

ExpressionBuilderDialog::~ExpressionBuilderDialog() = default;

std::optional<CustomExpression> ExpressionBuilderDialog::createExpression(
    QWidget* parent, const OpenRocketDocument& document)
{
    ModalDialog<ExpressionBuilderDialog> dialog(parent, document);
    return resultOf(dialog);
}

std::optional<CustomExpression> ExpressionBuilderDialog::editExpression(
    QWidget* parent, const OpenRocketDocument& document, const CustomExpression& edited)
{
    ModalDialog<ExpressionBuilderDialog> dialog(parent, document, edited);
    return resultOf(dialog);
}

void ExpressionBuilderDialog::build()
{
    setObjectName(QStringLiteral("expressionBuilderDialog"));
    //: ExpressionBuilderDialog.title
    setWindowTitle(tr("Expression Builder"));
    // DOCUMENT_MODAL: the window it is shown over waits.
    setWindowModality(Qt::WindowModal);

    auto* grid = makeChild<QGridLayout>(this);
    buildFields(*grid);
    buildButtons(*grid);
    updateOK();
}

void ExpressionBuilderDialog::buildFields(QGridLayout& grid)
{
    // Name: the field, then its LED ("wrap, center").
    //: customExpression.Name
    m_nameLabel = builderLabel(this, tr("Name"), QStringLiteral("nameLabel"));
    m_nameField = builderField(this, QStringLiteral("nameField"), kWideFieldColumns,
                               QtStrings::fromUtf8(m_expression.getName()));
    m_nameLabel->setBuddy(m_nameField);
    //: ExpressionBuilderDialog.led.ttip.Name
    m_nameCheck =
        builderLed(this, QStringLiteral("nameCheck"), tr("Name must not have already been used"));
    grid.addWidget(m_nameLabel, 0, 0);
    grid.addWidget(m_nameField, 0, 1);
    grid.addWidget(m_nameCheck, 0, 2, Qt::AlignCenter);

    // Symbol: "split 4" of the symbol's field (growx), a filler panel, "Units" and the unit's
    // field (growx) in the second column, then the LED of both.
    //: customExpression.Symbol
    m_symbolLabel   = builderLabel(this, tr("Symbol"), QStringLiteral("symbolLabel"));
    auto* symbolRow = makeChild<QWidget>(this);
    auto* rowLayout = makeChild<QHBoxLayout>(symbolRow);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    m_symbolField = builderField(symbolRow, QStringLiteral("symbolField"), kNarrowFieldColumns,
                                 QtStrings::fromUtf8(m_expression.getSymbol()));
    //: customExpression.Units
    m_unitLabel = builderLabel(symbolRow, tr("Units"), QStringLiteral("unitLabel"));
    m_unitField = builderField(symbolRow, QStringLiteral("unitField"), kNarrowFieldColumns,
                               QtStrings::fromUtf8(m_expression.getUnit()));
    // The two narrow fields share what the second column leaves them, from their 5 columns up.
    m_symbolField->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_unitField->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_symbolLabel->setBuddy(m_symbolField);
    m_unitLabel->setBuddy(m_unitField);
    rowLayout->addWidget(m_symbolField, 1);
    rowLayout->addSpacing(kSymbolRowFillerWidth);
    rowLayout->addWidget(m_unitLabel, 0, Qt::AlignRight);
    rowLayout->addWidget(m_unitField, 1);
    //: ExpressionBuilderDialog.led.ttip.Symbol
    m_unitCheck =
        builderLed(this, QStringLiteral("unitCheck"), tr("Symbol must not have already been used"));
    grid.addWidget(m_symbolLabel, 1, 0);
    grid.addWidget(symbolRow, 1, 1);
    grid.addWidget(m_unitCheck, 1, 2, Qt::AlignCenter);

    // Expression: the field, then its LED.
    //: customExpression.Expression
    m_expressionLabel = builderLabel(this, tr("Expression"), QStringLiteral("expressionLabel"));
    m_expressionField = builderField(this, QStringLiteral("expressionField"), kWideFieldColumns,
                                     QtStrings::fromUtf8(m_expression.getExpressionString()));
    m_expressionLabel->setBuddy(m_expressionField);
    //: ExpressionBuilderDialog.led.ttip.Expression
    m_expressionCheck = builderLed(this, QStringLiteral("expressionCheck"),
                                   tr("Expression must use only known symbols and operators"));
    grid.addWidget(m_expressionLabel, 2, 0);
    grid.addWidget(m_expressionField, 2, 1);
    grid.addWidget(m_expressionCheck, 2, 2, Qt::AlignCenter);

    // Every edit goes into the copy at once (OpenRocket bugs 148 and 149: see the class comment;
    // Java takes the name, the symbol and the unit at a focus loss, the expression at a key
    // release), and the LEDs and OK follow. Enter moves the focus on (Java: transferFocus()).
    for (const QLineEdit* const field :
         {m_nameField, m_symbolField, m_unitField, m_expressionField})
    {
        connect(field, &QLineEdit::textChanged, this,
                guarded([this] { takeFields(); }, builderContext()));
        connect(field, &QLineEdit::returnPressed, this,
                [this] { static_cast<void>(focusNextChild()); });
    }
}

void ExpressionBuilderDialog::buildButtons(QGridLayout& grid)
{
    // "span 2, right, split 2": Insert Operator and Insert Variable at the right of the first two
    // columns.
    auto* insertRow    = makeChild<QWidget>(this);
    auto* insertLayout = makeChild<QHBoxLayout>(insertRow);
    insertLayout->setContentsMargins(0, 0, 0, 0);
    insertLayout->addStretch(1);
    //: ExpressionBuilderDialog.InsertOperator
    m_insertOperatorButton =
        builderButton(insertRow, tr("Insert Operator"), QStringLiteral("insertOperatorButton"));
    //: ExpressionBuilderDialog.InsertVariable
    m_insertVariableButton =
        builderButton(insertRow, tr("Insert Variable"), QStringLiteral("insertVariableButton"));
    insertLayout->addWidget(m_insertOperatorButton);
    insertLayout->addWidget(m_insertVariableButton);
    grid.addWidget(insertRow, 3, 0, 1, 2);

    // Cancel ("span 2, right, width :50:100") and OK ("right, width :50:100"), disabled until the
    // checks pass.
    //: dlg.but.cancel
    m_cancelButton = builderButton(this, tr("Cancel"), QStringLiteral("cancelButton"));
    m_cancelButton->setMaximumWidth(kButtonMaximumWidth);
    //: dlg.but.ok
    m_okButton = builderButton(this, tr("OK"), QStringLiteral("okButton"));
    m_okButton->setMaximumWidth(kButtonMaximumWidth);
    m_okButton->setEnabled(false);
    grid.addWidget(m_cancelButton, 4, 0, 1, 2, Qt::AlignRight);
    grid.addWidget(m_okButton, 4, 2, Qt::AlignRight);

    connect(m_insertOperatorButton, &QPushButton::clicked, this,
            guarded([this] { insertOperator(); }, builderContext()));
    connect(m_insertVariableButton, &QPushButton::clicked, this,
            guarded([this] { insertVariable(); }, builderContext()));
    // OK hands the copy to the caller (Java: addToDocument()); Cancel keeps nothing (Java:
    // overwrite() with the clone made when the dialog opened).
    connect(m_okButton, &QPushButton::clicked, this, [this] { accept(); });
    connect(m_cancelButton, &QPushButton::clicked, this, [this] { reject(); });
}

void ExpressionBuilderDialog::takeFields()
{
    m_expression.setName(QtStrings::toUtf8(m_nameField->text()));
    m_expression.setSymbol(QtStrings::toUtf8(m_symbolField->text()));
    m_expression.setUnit(QtStrings::toUtf8(m_unitField->text()));
    m_expression.setExpression(QtStrings::toUtf8(m_expressionField->text()));
    updateOK();
}

void ExpressionBuilderDialog::updateOK()
{
    const bool nameOK       = m_expression.checkName(m_checkedTypes);
    const bool unitOK       = m_expression.checkUnit();
    const bool symbolOK     = m_expression.checkSymbol(m_checkedTypes);
    const bool expressionOK = m_expression.checkExpression(m_checkedTypes);

    showLed(*m_nameCheck, m_nameLed, nameOK);
    showLed(*m_unitCheck, m_unitLed, unitOK && symbolOK);
    showLed(*m_expressionCheck, m_expressionLed, expressionOK);

    m_okButton->setEnabled(nameOK && unitOK && symbolOK && expressionOK);
}

void ExpressionBuilderDialog::showLed(QLabel& label, Icons::Led& state, bool valid)
{
    const Icons::Led led = valid ? Icons::Led::GREEN : Icons::Led::RED;
    if (led != state)
    {
        label.setPixmap(Icons::ledPixmap(led));
    }
    state = led;
}

void ExpressionBuilderDialog::pasteIntoExpression(const QString& text)
{
    const int     position = m_expressionField->cursorPosition();
    const QString current  = m_expressionField->text();
    m_expressionField->setText(current.first(position) + QChar(u' ') + text + QChar(u' ') +
                               current.sliced(position));
    m_expressionField->setFocus();
    const qsizetype bracket = text.indexOf(QChar(u'('));
    m_expressionField->setCursorPosition(
        static_cast<int>(bracket != -1 ? position + 2 + bracket : position + 2 + text.size()));
}

void ExpressionBuilderDialog::insertOperator()
{
    // The builder may go while the selector is open (its window closed in the selector's event
    // loop).
    const QPointer<ExpressionBuilderDialog> alive(this);
    const std::optional<QString>            text = OperatorSelector::choose(this);
    if (!alive.isNull() && text.has_value())
    {
        pasteIntoExpression(*text);
    }
}

void ExpressionBuilderDialog::insertVariable()
{
    const QPointer<ExpressionBuilderDialog> alive(this);
    const std::optional<QString>            text = VariableSelector::choose(this, *m_document);
    if (!alive.isNull() && text.has_value())
    {
        pasteIntoExpression(*text);
    }
}

}  // namespace QtRocket::Gui
