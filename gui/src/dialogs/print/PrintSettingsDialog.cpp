#include "QtRocket/gui/dialogs/print/PrintSettingsDialog.h"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <optional>

#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSettings.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the dialog's guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Print settings dialog");
}

/// The place of @p value in @p values, the items of its combo box.
template <class Values, class Value>
[[nodiscard]] int indexIn(const Values& values, Value value)
{
    return static_cast<int>(
        std::ranges::distance(values.begin(), std::ranges::find(values, value)));
}

/// Adds the row of @p label and @p control to @p grid, at @p row, with a gap of @p gap pixels
/// below it (the grid's next row, which holds nothing).
void addRow(QGridLayout& grid, int row, QLabel* label, QWidget* control, Qt::Alignment alignment,
            int gap)
{
    label->setBuddy(control);
    grid.addWidget(label, row, 0);
    grid.addWidget(control, row, 1, alignment);
    grid.setRowMinimumHeight(row + 1, gap);
}

}  // namespace

PrintSettingsDialog::PrintSettingsDialog(const PrintSettings& settings, PaperSize defaultPaperSize,
                                         UserPrompts& prompts, QWidget* parent)
  : QDialog(parent),
    m_settings(settings),
    m_defaultPaperSize(defaultPaperSize),
    m_fillColor(makeChild<ColorChooserButton>(
        this, ColorConversion::toQColor(settings.getTemplateFillColor()), prompts)),
    m_borderColor(makeChild<ColorChooserButton>(
        this, ColorConversion::toQColor(settings.getTemplateBorderColor()), prompts)),
    m_size(makeChild<QComboBox>(this)),
    m_orientation(makeChild<QComboBox>(this))
{
    setObjectName(QStringLiteral("PrintSettingsDialog"));
    //: PrintSettingsDialog.title
    setWindowTitle(tr("Print settings"));
    // ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);

    m_fillColor->setObjectName(QStringLiteral("fillColorButton"));
    m_borderColor->setObjectName(QStringLiteral("borderColorButton"));
    m_size->setObjectName(QStringLiteral("sizeCombo"));
    for (const PaperSize size : kAllPaperSizes)
    {
        m_size->addItem(paperSizeText(size));
    }
    m_orientation->setObjectName(QStringLiteral("orientCombo"));
    for (const PaperOrientation orientation : kAllPaperOrientations)
    {
        m_orientation->addItem(paperOrientationText(orientation));
    }
    showSettings();

    // MigLayout("fill"): the labels, and the controls at their right; the gaps are rows.
    auto* const grid = makeChild<QGridLayout>(this);
    grid->setVerticalSpacing(0);
    grid->setColumnStretch(1, 1);
    // "wrap para"
    //: PrintSettingsDialog.lbl.Templatefillcolor
    addRow(*grid, 0, makeChild<QLabel>(this, tr("Template fill color:")), m_fillColor,
           Qt::AlignLeft, kParagraphGap);
    // "wrap para*2"
    //: PrintSettingsDialog.lbl.Templatebordercolor
    addRow(*grid, 2, makeChild<QLabel>(this, tr("Template border color:")), m_borderColor,
           Qt::AlignLeft, 2 * kParagraphGap);
    // "growx, wrap para"
    //: PrintSettingsDialog.lbl.Papersize
    addRow(*grid, 4, makeChild<QLabel>(this, tr("Paper size:")), m_size, {}, kParagraphGap);
    // "growx, wrap para*2"
    //: PrintSettingsDialog.lbl.Paperorientation
    addRow(*grid, 6, makeChild<QLabel>(this, tr("Paper orientation:")), m_orientation, {},
           2 * kParagraphGap);
    // "spanx, split, right"
    grid->addWidget(makeButtons(), 8, 0, 1, 2);

    // GUIUtil.setDisposableDialogOptions(this, closeButton): Close is the default button and no
    // other button of the dialog may become it (a QDialog takes its first auto-default button,
    // which every QPushButton in it is, the colour buttons too).
    for (QPushButton* const button :
         std::initializer_list<QPushButton*>{m_fillColor, m_borderColor, m_reset})
    {
        button->setAutoDefault(false);
    }
    m_close->setDefault(true);

    connectControls();
    // pack(). resize(), as adjustSize() would cap the dialog at two thirds of the screen.
    resize(sizeHint());
}

PrintSettingsDialog::~PrintSettingsDialog() = default;

std::optional<PrintSettings> PrintSettingsDialog::edit(QWidget*             parent,
                                                       const PrintSettings& settings,
                                                       PaperSize            defaultPaperSize,
                                                       UserPrompts&         prompts)
{
    ModalDialog<PrintSettingsDialog> dialog(parent, settings, defaultPaperSize, prompts);
    dialog.exec();
    const PrintSettingsDialog* const closed = dialog.get();
    if (closed == nullptr)
    {
        return std::nullopt;
    }
    return closed->settings();
}

QWidget* PrintSettingsDialog::makeButtons()
{
    // Plain buttons in Java's order: a QDialogButtonBox would order them as the platform does.
    auto* const panel = makeChild<QWidget>(this);
    panel->setObjectName(QStringLiteral("buttons"));
    auto* const row = makeChild<QHBoxLayout>(panel);
    row->setContentsMargins(0, 0, 0, 0);
    row->addStretch(1);
    //: PrintSettingsDialog.but.Reset
    m_reset = makeChild<QPushButton>(panel, tr("Reset"));
    m_reset->setObjectName(QStringLiteral("resetButton"));
    row->addWidget(m_reset);
    //: PrintSettingsDialog.but.Close
    m_close = makeChild<QPushButton>(panel, tr("Close"));
    m_close->setObjectName(QStringLiteral("closeButton"));
    row->addWidget(m_close);
    return panel;
}

void PrintSettingsDialog::connectControls()
{
    // The user's choices alone (colorChosen(), activated()): showing a value writes nothing back.
    connect(m_fillColor, &ColorChooserButton::colorChosen, this,
            guarded(
                [this](const QColor& color) {
                    m_settings.setTemplateFillColor(ColorConversion::fromQColor(color));
                },
                context()));
    connect(m_borderColor, &ColorChooserButton::colorChosen, this,
            guarded(
                [this](const QColor& color) {
                    m_settings.setTemplateBorderColor(ColorConversion::fromQColor(color));
                },
                context()));
    connect(m_size, &QComboBox::activated, this,
            guarded(
                [this](int index) {
                    m_settings.setPaperSize(kAllPaperSizes.at(static_cast<std::size_t>(index)));
                },
                context()));
    connect(m_orientation, &QComboBox::activated, this,
            guarded(
                [this](int index) {
                    m_settings.setPaperOrientation(
                        kAllPaperOrientations.at(static_cast<std::size_t>(index)));
                },
                context()));
    connect(m_reset, &QPushButton::clicked, this, guarded([this] { reset(); }, context()));
    connect(m_close, &QPushButton::clicked, this, &QDialog::accept);
}

void PrintSettingsDialog::reset()
{
    m_settings = PrintSettings(m_defaultPaperSize);
    // OpenRocket bug 249: all four controls, not the two colours alone.
    showSettings();
}

void PrintSettingsDialog::showSettings()
{
    m_fillColor->setSelectedColor(ColorConversion::toQColor(m_settings.getTemplateFillColor()));
    m_borderColor->setSelectedColor(ColorConversion::toQColor(m_settings.getTemplateBorderColor()));
    m_size->setCurrentIndex(indexIn(kAllPaperSizes, m_settings.getPaperSize()));
    m_orientation->setCurrentIndex(
        indexIn(kAllPaperOrientations, m_settings.getPaperOrientation()));
}

}  // namespace QtRocket::Gui
