#include "QtRocket/gui/dialogs/SvgOptionPanel.h"

#include <memory>
#include <utility>

#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLatin1Char>
#include <QLineEdit>
#include <QSize>
#include <QSizePolicy>
#include <QString>
#include <QStyle>
#include <QStyleOptionSpinBox>
#include <QWidget>
#include <Qt>

#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::Gui
{

namespace
{

/// The grid's columns: the labels, the fields, and the panel's other width (MigLayout() does not
/// fill its panel: the rows keep their preferred sizes at the top left).
constexpr int kLabelColumn = 0;
constexpr int kFieldColumn = 1;
constexpr int kFillColumn  = 2;
/// The columns a check box spans ("span").
constexpr int kRowSpan = 2;

/// The rows, in Java's order. Each row of the panel is followed by a row of the grid that holds
/// its gap, so that the grid needs no spacing of its own.
enum class Row : int
{
    STROKE_COLOR,
    STROKE_WIDTH,
    CROSSHAIR,
    CROSSHAIR_COLOR,
    CROSSHAIR_SIZE,
    SHOW_LABELS,
    LABEL_COLOR,
    PART_SPACING,
};

/// The row of the grid that holds @p row, and the one that holds the gap below it.
[[nodiscard]] constexpr int gridRow(Row row) noexcept
{
    return 2 * static_cast<int>(row);
}

[[nodiscard]] constexpr int gapRow(Row row) noexcept
{
    return gridRow(row) + 1;
}

/// The context of the panel's guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("SVG option panel");
}

/// A spin box whose editor is SvgOptionPanel::kSpinnerColumns columns wide (SpinnerEditor(spin,
/// 5): JTextField.setColumns(), a column being the width of 'm'), and no wider: what the fields'
/// column leaves is at the unit selector's side ("growx").
class ColumnSpinBox final : public UnitSpinBox
{
public:
    ColumnSpinBox(std::shared_ptr<DoubleBinding> binding, QWidget* parent)
      : UnitSpinBox(std::move(binding), parent)
    {
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }

    [[nodiscard]] QSize sizeHint() const override
    {
        // As UnitSpinBox and QAbstractSpinBox measure their texts: the text, and 2 pixels for the
        // cursor.
        ensurePolished();
        const int textWidth =
            SvgOptionPanel::kSpinnerColumns * fontMetrics().horizontalAdvance(QLatin1Char('m'));
        const QSize         contents(textWidth + kCursorWidth, lineEdit()->sizeHint().height());
        QStyleOptionSpinBox option;
        initStyleOption(&option);
        return style()->sizeFromContents(QStyle::CT_SpinBox, &option, contents, this);
    }

    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

private:
    static constexpr int kCursorWidth = 2;
};

/// A label of @p text with @p toolTip, named @p name, in the first column of @p grid at @p row.
QLabel* addLabel(QWidget& panel, QGridLayout& grid, Row row, const QString& text,
                 const QString& toolTip, const QString& name)
{
    auto* const label = makeChild<QLabel>(&panel, text);
    label->setObjectName(name);
    label->setToolTip(toolTip);
    grid.addWidget(label, gridRow(row), kLabelColumn);
    return label;
}

/// A colour button showing @p color with @p toolTip, named @p name, after @p label ("wrap"): as
/// large as it wants to be, at the left of its cell.
ColorChooserButton* addColorButton(QWidget& panel, QGridLayout& grid, Row row, QLabel& label,
                                   const Color& color, UserPrompts& prompts, const QString& name)
{
    auto* const button =
        makeChild<ColorChooserButton>(&panel, ColorConversion::toQColor(color), prompts);
    button->setObjectName(name);
    button->setToolTip(label.toolTip());
    // No button of the panel is a dialog's default button: Return in a field presses nothing.
    button->setAutoDefault(false);
    button->setDefault(false);
    grid.addWidget(button, gridRow(row), kFieldColumn, Qt::AlignLeft);
    label.setBuddy(button);
    return button;
}

/// The spin box and the unit selector of @p binding after @p label ("split 2" and "growx"): the
/// spin box with the label's tool tip, the selector without one. Java's selector is a label that
/// grows to the column's width with its text at its left; the button here keeps its width (its text
/// would be centred in a wider one), so that the unit stands right after the spin box as in Java,
/// and what the column leaves stays empty at its right.
struct NumberField
{
    UnitSpinBox*  spinner;
    UnitSelector* unit;
};

NumberField addNumberField(QWidget& panel, QGridLayout& grid, Row row, QLabel& label,
                           const std::shared_ptr<DoubleBinding>& binding, const QString& name)
{
    auto* const cell = makeChild<QWidget>(&panel);
    cell->setObjectName(name + QStringLiteral("Field"));
    auto* const layout = makeChild<QHBoxLayout>(cell);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(SvgOptionPanel::kRelatedGap);
    auto* const spinner = makeChild<ColumnSpinBox>(cell, binding);
    spinner->setObjectName(name + QStringLiteral("Spinner"));
    spinner->setToolTip(label.toolTip());
    auto* const unit = makeChild<UnitSelector>(cell, binding);
    unit->setObjectName(name + QStringLiteral("UnitSelector"));
    layout->addWidget(spinner);
    layout->addWidget(unit);
    layout->addStretch(1);
    grid.addWidget(cell, gridRow(row), kFieldColumn);
    label.setBuddy(spinner);
    return {.spinner = spinner, .unit = unit};
}

/// A check box of @p text with @p toolTip, named @p name, ticked or not, across the row ("span,
/// wrap").
QCheckBox* addCheckBox(QWidget& panel, QGridLayout& grid, Row row, const QString& text,
                       const QString& toolTip, const QString& name, bool checked)
{
    auto* const box = makeChild<QCheckBox>(&panel, text);
    box->setObjectName(name);
    box->setToolTip(toolTip);
    box->setChecked(checked);
    grid.addWidget(box, gridRow(row), kLabelColumn, 1, kRowSpan);
    return box;
}

/// The gaps below the rows: "wrap para" after the stroke width, the crosshair size and the label
/// colour, MigLayout's gap of related rows after the others; none below the last row.
void setRowGaps(QGridLayout& grid)
{
    for (const Row row :
         {Row::STROKE_COLOR, Row::CROSSHAIR, Row::CROSSHAIR_COLOR, Row::SHOW_LABELS})
    {
        grid.setRowMinimumHeight(gapRow(row), SvgOptionPanel::kRelatedGap);
    }
    for (const Row row : {Row::STROKE_WIDTH, Row::CROSSHAIR_SIZE, Row::LABEL_COLOR})
    {
        grid.setRowMinimumHeight(gapRow(row), SvgOptionPanel::kParagraphGap);
    }
}

}  // namespace

SvgOptionPanel::SvgOptionPanel(const SvgExportOptions& initial, UserPrompts& prompts,
                               QWidget* parent)
  : QWidget(parent), m_bindings(*this, nullptr)
{
    setObjectName(QStringLiteral("SvgOptionPanel"));

    // The fields' values (see the class comment): the stroke width as given (setFromPreferences()
    // sets the field past the model), the crosshair size and the spacing clamped as
    // DoubleModel.setValue() clamps them in Java's constructor. A binding of its own value keeps
    // the value it is made with.
    m_strokeWidth   = m_bindings.make<DoubleBinding>(initial.getStrokeWidthMm(),
                                                     unitGroup(UnitGroupId::STROKE_WIDTH),
                                                     kMinimumStrokeWidthMm, kMaximumStrokeWidthMm);
    m_crosshairSize = m_bindings.make<DoubleBinding>(
        MathUtil::clamp(initial.getCrosshairSizeMm() / kMillimetresPerMetre, kMinimumCrosshairSizeM,
                        kMaximumCrosshairSizeM),
        unitGroup(UnitGroupId::LENGTH), kMinimumCrosshairSizeM, kMaximumCrosshairSizeM);
    m_partSpacing = m_bindings.make<DoubleBinding>(
        MathUtil::clamp(initial.getPartSpacingM(), kMinimumPartSpacingM, kMaximumPartSpacingM),
        unitGroup(UnitGroupId::LENGTH), kMinimumPartSpacingM, kMaximumPartSpacingM);

    // MigLayout(): two columns, the rows at their preferred sizes at the top left.
    auto* const grid = makeChild<QGridLayout>(this);
    grid->setHorizontalSpacing(kRelatedGap);
    grid->setVerticalSpacing(0);
    grid->setColumnStretch(kFillColumn, 1);
    setRowGaps(*grid);
    grid->setRowStretch(gapRow(Row::PART_SPACING), 1);

    //: SVGOptionPanel.lbl.strokeColor.ttip
    const QString strokeColorTip = tr("The color of the lines in the SVG image.");
    //: SVGOptionPanel.lbl.strokeColor
    m_strokeColorLabel = addLabel(*this, *grid, Row::STROKE_COLOR, tr("Stroke color:"),
                                  strokeColorTip, QStringLiteral("strokeColorLabel"));
    m_colorChooser =
        addColorButton(*this, *grid, Row::STROKE_COLOR, *m_strokeColorLabel,
                       initial.getStrokeColor(), prompts, QStringLiteral("colorChooser"));

    //: SVGOptionPanel.lbl.strokeWidth.ttip
    const QString strokeWidthTip = tr("The width of the lines in the SVG image in millimeters.");
    //: SVGOptionPanel.lbl.strokeWidth
    m_strokeWidthLabel = addLabel(*this, *grid, Row::STROKE_WIDTH, tr("Stroke width:"),
                                  strokeWidthTip, QStringLiteral("strokeWidthLabel"));
    const NumberField strokeWidth =
        addNumberField(*this, *grid, Row::STROKE_WIDTH, *m_strokeWidthLabel, m_strokeWidth,
                       QStringLiteral("strokeWidth"));
    m_strokeWidthSpinner      = strokeWidth.spinner;
    m_strokeWidthUnitSelector = strokeWidth.unit;

    //: SVGOptionPanel.lbl.crosshair.ttip
    const QString crosshairTip =
        tr("Toggle whether exported SVGs include crosshair guides for alignment.");
    //: SVGOptionPanel.lbl.crosshair
    m_crosshairCheckbox =
        addCheckBox(*this, *grid, Row::CROSSHAIR, tr("Draw center crosshair"), crosshairTip,
                    QStringLiteral("crosshairCheckbox"), initial.isDrawCrosshair());

    //: SVGOptionPanel.lbl.crosshairColor.ttip
    const QString crosshairColorTip = tr("Color used for the center crosshair guide.");
    //: SVGOptionPanel.lbl.crosshairColor
    m_crosshairColorLabel   = addLabel(*this, *grid, Row::CROSSHAIR_COLOR, tr("Crosshair color:"),
                                       crosshairColorTip, QStringLiteral("crosshairColorLabel"));
    m_crosshairColorChooser = addColorButton(*this, *grid, Row::CROSSHAIR_COLOR,
                                             *m_crosshairColorLabel, initial.getCrosshairColor(),
                                             prompts, QStringLiteral("crosshairColorChooser"));

    //: SVGOptionPanel.lbl.crosshairSize.ttip
    const QString crosshairSizeTip = tr("The length of one full crosshair line in millimeters.");
    //: SVGOptionPanel.lbl.crosshairSize
    m_crosshairSizeLabel = addLabel(*this, *grid, Row::CROSSHAIR_SIZE, tr("Crosshair size:"),
                                    crosshairSizeTip, QStringLiteral("crosshairSizeLabel"));
    const NumberField crosshairSize =
        addNumberField(*this, *grid, Row::CROSSHAIR_SIZE, *m_crosshairSizeLabel, m_crosshairSize,
                       QStringLiteral("crosshairSize"));
    m_crosshairSizeSpinner      = crosshairSize.spinner;
    m_crosshairSizeUnitSelector = crosshairSize.unit;

    //: SVGOptionPanel.lbl.showLabels.ttip
    const QString showLabelsTip =
        tr("Toggle whether exported SVGs include text labels identifying each component.");
    //: SVGOptionPanel.lbl.showLabels
    m_showLabelsCheckbox =
        addCheckBox(*this, *grid, Row::SHOW_LABELS, tr("Show component names"), showLabelsTip,
                    QStringLiteral("showLabelsCheckbox"), initial.isShowLabels());

    //: SVGOptionPanel.lbl.labelColor.ttip
    const QString labelColorTip = tr("The color of the component name labels.");
    //: SVGOptionPanel.lbl.labelColor
    m_labelColorLabel = addLabel(*this, *grid, Row::LABEL_COLOR, tr("Label color:"), labelColorTip,
                                 QStringLiteral("labelColorLabel"));
    m_labelColorChooser =
        addColorButton(*this, *grid, Row::LABEL_COLOR, *m_labelColorLabel, initial.getLabelColor(),
                       prompts, QStringLiteral("labelColorChooser"));

    //: SVGOptionPanel.lbl.partSpacing.ttip
    const QString spacingTip = tr("Spacing between parts in the exported SVG.");
    //: SVGOptionPanel.lbl.partSpacing
    m_spacingLabel = addLabel(*this, *grid, Row::PART_SPACING, tr("Part spacing:"), spacingTip,
                              QStringLiteral("spacingLabel"));
    const NumberField spacing = addNumberField(*this, *grid, Row::PART_SPACING, *m_spacingLabel,
                                               m_partSpacing, QStringLiteral("spacing"));
    m_spacingSpinner          = spacing.spinner;
    m_spacingUnitSelector     = spacing.unit;

    // The boxes' action listeners, and the state they give at first (updateCrosshairInputs() and
    // "Initial state").
    connect(m_crosshairCheckbox, &QCheckBox::toggled, this,
            guarded([this] { updateCrosshairInputs(); }, context()));
    connect(m_showLabelsCheckbox, &QCheckBox::toggled, this,
            guarded([this] { updateLabelInputs(); }, context()));
    updateCrosshairInputs();
    updateLabelInputs();
}

SvgOptionPanel::~SvgOptionPanel()
{
    // Before ~QWidget hides the fields, whose focus loss can still commit a spin box's edit.
    m_bindings.release();
}

SvgExportOptions SvgOptionPanel::options() const
{
    // SvgOptionsDialog.getExportOptions(): the panel's getters, the crosshair size in mm
    // (setCrosshairSize(): the model's metres * 1000.0).
    return {ColorConversion::fromQColor(m_colorChooser->selectedColor()),
            m_strokeWidth->value(),
            m_crosshairCheckbox->isChecked(),
            ColorConversion::fromQColor(m_crosshairColorChooser->selectedColor()),
            m_crosshairSize->value() * kMillimetresPerMetre,
            m_showLabelsCheckbox->isChecked(),
            ColorConversion::fromQColor(m_labelColorChooser->selectedColor()),
            m_partSpacing->value()};
}

bool SvgOptionPanel::commitEdits()
{
    return m_bindings.commitAll();
}

void SvgOptionPanel::updateCrosshairInputs()
{
    const bool enabled = m_crosshairCheckbox->isChecked();
    m_crosshairColorLabel->setEnabled(enabled);
    m_crosshairColorChooser->setEnabled(enabled);
    m_crosshairSizeLabel->setEnabled(enabled);
    // A binding's widgets are enabled through setFieldEnabled(): setEnabled() would last only
    // until the binding's next change.
    m_crosshairSizeSpinner->setFieldEnabled(enabled);
    m_crosshairSizeUnitSelector->setFieldEnabled(enabled);
}

void SvgOptionPanel::updateLabelInputs()
{
    const bool enabled = m_showLabelsCheckbox->isChecked();
    m_labelColorLabel->setEnabled(enabled);
    m_labelColorChooser->setEnabled(enabled);
}

}  // namespace QtRocket::Gui
