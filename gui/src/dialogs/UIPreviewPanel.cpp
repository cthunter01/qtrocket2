#include "QtRocket/gui/dialogs/UIPreviewPanel.h"

#include <array>

#include <QCheckBox>
#include <QComboBox>
#include <QFont>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtContainerFwd>

#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The grid's columns (Java: "[grow][grow]").
constexpr int kColumnCount = 2;

}  // namespace

UIPreviewPanel::UIPreviewPanel(QWidget* parent)
  : QGroupBox(parent),
    //: UIPreviewPanel.lbl.PreviewHeading
    m_heading(makeChild<QLabel>(this, tr("Preview Heading"))),
    //: UIPreviewPanel.lbl.NormalText
    m_normalText(makeChild<QLabel>(this, tr("This is how your text will look"))),
    //: UIPreviewPanel.lbl.Button
    m_button(makeChild<QPushButton>(this, tr("Sample Button"))),
    //: UIPreviewPanel.lbl.TextInput
    m_textField(makeChild<QLineEdit>(this, tr("Sample Text Input"))),
    m_comboBox(makeChild<QComboBox>(this)),
    m_spinner(makeChild<QSpinBox>(this)),
    //: UIPreviewPanel.check
    m_checkBox(makeChild<QCheckBox>(this, tr("Sample Checkbox")))
{
    setObjectName(QStringLiteral("previewPanel"));
    //: UIPreviewPanel.title
    setTitle(tr("UI Preview"));

    m_heading->setObjectName(QStringLiteral("heading"));
    m_normalText->setObjectName(QStringLiteral("normalText"));
    m_button->setObjectName(QStringLiteral("button"));
    // A plain button: Return in the preferences dialog's field must not press it.
    m_button->setAutoDefault(false);
    m_textField->setObjectName(QStringLiteral("textField"));
    m_comboBox->setObjectName(QStringLiteral("comboBox"));
    m_comboBox->addItems(QStringList{
        //: UIPreviewPanel.combo.item1
        tr("Combo Box Item 1"),
        //: UIPreviewPanel.combo.item2
        tr("Combo Box Item 2"),
    });
    m_spinner->setObjectName(QStringLiteral("spinner"));
    m_spinner->setRange(kSpinnerMinimum, kSpinnerMaximum);
    m_spinner->setValue(kSpinnerValue);
    m_checkBox->setObjectName(QStringLiteral("checkBox"));
    m_checkBox->setChecked(true);

    // MigLayout("fill, wrap 2", "[grow][grow]"): both columns share the width.
    auto* layout = makeChild<QGridLayout>(this);
    layout->setColumnStretch(0, 1);
    layout->setColumnStretch(1, 1);
    int row = 0;
    // "span 2, wrap".
    layout->addWidget(m_heading, row++, 0, 1, kColumnCount);
    // "span 2, wrap 15".
    layout->addWidget(m_normalText, row++, 0, 1, kColumnCount);
    layout->setRowMinimumHeight(row++, kGroupGap);
    // "growx" each.
    layout->addWidget(m_button, row, 0);
    layout->addWidget(m_textField, row++, 1);
    layout->addWidget(m_comboBox, row, 0);
    layout->addWidget(m_spinner, row++, 1);
    // "span 2, wrap 15".
    layout->addWidget(m_checkBox, row++, 0, 1, kColumnCount);
    layout->setRowMinimumHeight(row, kGroupGap);
}

UIPreviewPanel::~UIPreviewPanel() = default;

void UIPreviewPanel::updatePreview(int pointSize)
{
    if (pointSize <= 0)
    {
        bug("The UI preview shows a font of a positive point size");
    }
    m_pointSize = pointSize;
    QFont font  = QGuiApplication::font();
    font.setPointSize(pointSize);
    // heading.setFont(newFont.deriveFont(Font.BOLD, newFont.getSize() + 2f)).
    QFont headingFont = font;
    headingFont.setBold(true);
    headingFont.setPointSize(pointSize + kHeadingIncrease);
    m_heading->setFont(headingFont);
    // The spin box's editor takes its spin box's font.
    for (QWidget* const widget : std::array<QWidget*, 6>{m_normalText, m_button, m_textField,
                                                         m_comboBox, m_spinner, m_checkBox})
    {
        widget->setFont(font);
    }
}

}  // namespace QtRocket::Gui
