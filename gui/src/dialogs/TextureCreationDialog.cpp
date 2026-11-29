#include "QtRocket/gui/dialogs/TextureCreationDialog.h"

#include <algorithm>
#include <array>
#include <optional>

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFontMetrics>
#include <QGridLayout>
#include <QLabel>
#include <QLatin1Char>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"

namespace QtRocket::Gui
{

namespace
{

/// A label of @p text with @p toolTip (none when empty) in the first column of @p grid at @p row:
/// right-aligned (MigLayout's "[right]").
QLabel* addLabel(QWidget& panel, QGridLayout& grid, int row, const QString& text,
                 const QString& toolTip)
{
    auto* label = makeChild<QLabel>(&panel, text);
    if (!toolTip.isEmpty())
    {
        label->setToolTip(toolTip);
    }
    grid.addWidget(label, row, 0, Qt::AlignRight | Qt::AlignVCenter);
    return label;
}

}  // namespace

TextureCreationDialog::TextureCreationDialog(const UserPrompts::TextureCreationRequest& request,
                                             UserPrompts& prompts, QWidget* parent)
  : QDialog(parent), m_request(request)
{
    setObjectName(QStringLiteral("TextureCreationDialog"));
    //: AppearanceCfg.createTexture.dialog.title
    setWindowTitle(tr("Create texture"));
    // JOptionPane.showConfirmDialog(): modal to the application.
    setWindowModality(Qt::ApplicationModal);

    // MigLayout("ins 0", "[right][grow]", ...).
    auto* panel = makeChild<QWidget>(this);
    auto* grid  = makeChild<QGridLayout>(panel);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setColumnStretch(1, 1);

    //: AppearanceCfg.createTexture.lbl.ttip.dpi
    const QString dpiTip = tr("Dots per inch (DPI) of the generated texture");
    //: AppearanceCfg.createTexture.lbl.dpi
    m_dpiLabel = addLabel(*panel, *grid, 0, tr("Resolution (DPI):"), dpiTip);
    m_dpiLabel->setObjectName(QStringLiteral("dpiLabel"));
    // SpinnerNumberModel(prefs.getTextureGenerationDPI(), 10d, 2000d, 10d), the format "0".
    m_dpi = makeChild<QDoubleSpinBox>(panel);
    m_dpi->setObjectName(QStringLiteral("dpiSpinner"));
    m_dpi->setDecimals(0);
    m_dpi->setRange(kMinimumDpi, kMaximumDpi);
    m_dpi->setSingleStep(kDpiStep);
    m_dpi->setValue(request.initial.dpi);
    m_dpi->setToolTip(dpiTip);
    m_dpiLabel->setBuddy(m_dpi);
    grid->addWidget(m_dpi, 0, 1, Qt::AlignLeft);

    //: AppearanceCfg.createTexture.lbl.filename
    m_fileNameLabel = addLabel(*panel, *grid, 1, tr("File name:"), QString());
    // JTextField(20), "growx".
    m_fileName = makeChild<QLineEdit>(panel, request.initial.fileName);
    m_fileName->setObjectName(QStringLiteral("fileNameField"));
    m_fileName->setMinimumWidth(
        QFontMetrics(m_fileName->font()).horizontalAdvance(QLatin1Char('m')) * kFileNameColumns);
    m_fileNameLabel->setBuddy(m_fileName);
    grid->addWidget(m_fileName, 1, 1);

    //: AppearanceCfg.createTexture.lbl.resetTransforms
    m_reset = makeChild<QCheckBox>(panel, tr("Reset texture transforms"));
    m_reset->setObjectName(QStringLiteral("resetTransformsCheckbox"));
    m_reset->setChecked(request.initial.resetTransforms);
    //: AppearanceCfg.createTexture.lbl.ttip.resetTransforms
    m_reset->setToolTip(
        tr("Set texture scale to 1, offsets to 0, and rotation to 0 when creating "
           "a new texture"));
    // "skip, wrap": the second column.
    grid->addWidget(m_reset, 2, 1);

    if (request.finSet)
    {
        addOutlineFields(*panel, *grid, 3, prompts);
    }

    // JOptionPane.OK_CANCEL_OPTION.
    auto* buttons = makeChild<QDialogButtonBox>(this);
    //: dlg.but.ok
    m_ok = buttons->addButton(tr("OK"), QDialogButtonBox::AcceptRole);
    m_ok->setObjectName(QStringLiteral("okButton"));
    //: dlg.but.cancel
    m_cancel = buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
    m_cancel->setObjectName(QStringLiteral("cancelButton"));
    // The initial value of the option pane: OK, the default button with the focus.
    m_ok->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* top = makeChild<QVBoxLayout>(this);
    top->addWidget(panel);
    top->addWidget(buttons);
    m_ok->setFocus();
    adjustSize();
}

TextureCreationDialog::~TextureCreationDialog() = default;

void TextureCreationDialog::addOutlineFields(QWidget& panel, QGridLayout& grid, int row,
                                             UserPrompts& prompts)
{
    // Outline checkbox ("skip, wrap").
    //: AppearanceCfg.createTexture.lbl.outline
    m_outline = makeChild<QCheckBox>(&panel, tr("Draw component outline"));
    m_outline->setObjectName(QStringLiteral("outlineCheckbox"));
    m_outline->setChecked(m_request.initial.drawOutline);
    //: AppearanceCfg.createTexture.lbl.ttip.outline
    m_outline->setToolTip(tr("Adds a fin outline guide for the generated texture"));
    grid.addWidget(m_outline, row, 1);

    // Outline width: SpinnerNumberModel(Math.max(0, storedWidth), 0, 50, 1).
    //: AppearanceCfg.createTexture.lbl.ttip.outlineWidth
    const QString widthTip = tr("Thickness of the fin-outline guide in pixels");
    //: AppearanceCfg.createTexture.lbl.outlineWidth
    m_widthLabel = addLabel(panel, grid, row + 1, tr("Outline width (px):"), widthTip);
    m_widthLabel->setObjectName(QStringLiteral("outlineWidthLabel"));
    m_width = makeChild<QSpinBox>(&panel);
    m_width->setObjectName(QStringLiteral("outlineWidthSpinner"));
    m_width->setRange(0, kMaximumOutlineWidth);
    m_width->setSingleStep(1);
    m_width->setValue(std::max(0, m_request.initial.outlineWidth));
    m_width->setToolTip(widthTip);
    m_widthLabel->setBuddy(m_width);
    grid.addWidget(m_width, row + 1, 1, Qt::AlignLeft);

    // Outline color.
    //: AppearanceCfg.createTexture.lbl.ttip.outlineColor
    const QString colorTip = tr("Select the color used to draw the fin outline guide");
    //: AppearanceCfg.createTexture.lbl.outlineColor
    m_colorLabel = addLabel(panel, grid, row + 2, tr("Outline color"), colorTip);
    m_colorLabel->setObjectName(QStringLiteral("outlineColorLabel"));
    m_color = makeChild<ColorChooserButton>(&panel, m_request.initial.outlineColor, prompts);
    m_color->setObjectName(QStringLiteral("outlineColorButton"));
    m_color->setToolTip(colorTip);
    m_color->setAutoDefault(false);
    grid.addWidget(m_color, row + 2, 1, Qt::AlignLeft);

    // Kept as Java: at first only the width, its label and the colour button follow the box (the
    // colour's label is left out of Java's first enable list); the box's action listener sets all
    // four.
    const bool drawn = m_outline->isChecked();
    m_widthLabel->setEnabled(drawn);
    m_width->setEnabled(drawn);
    m_color->setEnabled(drawn);
    connect(m_outline, &QCheckBox::clicked, this,
            guarded([this] { refreshOutlineEnabled(); }, QStringLiteral("outlineCheckbox")));
}

void TextureCreationDialog::refreshOutlineEnabled()
{
    const bool drawn = m_outline->isChecked();
    for (QWidget* const field :
         std::array<QWidget*, 4>{m_widthLabel, m_width, m_colorLabel, m_color})
    {
        field->setEnabled(drawn);
    }
}

std::optional<UserPrompts::TextureCreationSettings> TextureCreationDialog::ask(
    QWidget* parent, const UserPrompts::TextureCreationRequest& request, UserPrompts& prompts)
{
    ModalDialog<TextureCreationDialog> dialog(parent, request, prompts);
    const int                          result   = dialog.exec();
    const TextureCreationDialog* const answered = dialog.get();
    if (result != QDialog::Accepted || answered == nullptr)
    {
        return std::nullopt;
    }
    return answered->settings();
}

UserPrompts::TextureCreationSettings TextureCreationDialog::settings() const
{
    UserPrompts::TextureCreationSettings chosen;
    chosen.dpi             = m_dpi->value();
    chosen.fileName        = m_fileName->text();
    chosen.resetTransforms = m_reset->isChecked();
    if (m_outline != nullptr)
    {
        chosen.drawOutline  = m_outline->isChecked();
        chosen.outlineWidth = m_width->value();
        chosen.outlineColor = m_color->selectedColor();
    }
    else
    {
        // Java: false, 0 and the stored colour.
        chosen.drawOutline  = false;
        chosen.outlineWidth = 0;
        chosen.outlineColor = m_request.initial.outlineColor;
    }
    return chosen;
}

void TextureCreationDialog::accept()
{
    // Java: dpiSpinner.commitEdit() (here the width's too, which Java's spinner commits as it loses
    // the focus to OK).
    m_dpi->interpretText();
    if (m_width != nullptr)
    {
        m_width->interpretText();
    }
    QDialog::accept();
}

}  // namespace QtRocket::Gui
