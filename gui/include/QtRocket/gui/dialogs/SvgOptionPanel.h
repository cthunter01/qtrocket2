#pragma once

#include <memory>

#include <QObject>
#include <QWidget>

#include "QtRocket/gui/widgets/BindingScope.h"

class QCheckBox;
class QLabel;

namespace QtRocket
{
class SvgExportOptions;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class ColorChooserButton;
class DoubleBinding;
class UnitSelector;
class UnitSpinBox;
class UserPrompts;

/// The fields of the SVG export's options (OpenRocket's SVGOptionPanel, swing
/// gui/components/SVGOptionPanel.java, as SVGOptionPanel(true) makes it, the only form OpenRocket
/// constructs): the left part of the SVG Export Options dialog (dialogs/SvgOptionsDialog). Its
/// rows, in Java's order (MigLayout: a label and its field in two columns, a check box across
/// both), each text SVGOptionPanel.lbl.<name> and each tool tip SVGOptionPanel.lbl.<name>.ttip, on
/// the label and on its field (not on a unit selector):
/// - "Stroke color:" (strokeColor), a colour button ("colorChooser");
/// - "Stroke width:" (strokeWidth), a spin box ("strokeWidthSpinner") and its unit selector
///   ("strokeWidthUnitSelector") in the stroke width's units (mm, the micrometre, mil), 0.001 to
///   10 mm; a paragraph's gap below;
/// - the check box "Draw center crosshair" (crosshair, "crosshairCheckbox");
/// - "Crosshair color:" (crosshairColor, "crosshairColorLabel"), a colour button
///   ("crosshairColorChooser");
/// - "Crosshair size:" (crosshairSize, "crosshairSizeLabel"), a spin box ("crosshairSizeSpinner")
///   and its unit selector ("crosshairSizeUnitSelector") in the units of length, 0.0001 to 0.1 m;
///   a paragraph's gap below;
/// - the check box "Show component names" (showLabels, "showLabelsCheckbox");
/// - "Label color:" (labelColor, "labelColorLabel"), a colour button ("labelColorChooser"); a
///   paragraph's gap below;
/// - "Part spacing:" (partSpacing, "spacingLabel"), a spin box ("spacingSpinner") and its unit
///   selector ("spacingUnitSelector") in the units of length, 0 to 1 m.
/// The objectNames are Java's field names where it has one; the others are strokeColorLabel,
/// strokeWidthLabel, strokeWidthSpinner and strokeWidthUnitSelector. Each spin box's editor is
/// kSpinnerColumns columns wide (SpinnerEditor(spin, 5): a column the width of 'm'), and its unit
/// selector stands right after it.
///
/// Enabled only while "Draw center crosshair" is ticked: the crosshair colour's label and button
/// and the crosshair size's label, spin box and unit selector (updateCrosshairInputs()); only
/// while "Show component names" is ticked: the label colour's label and button. options() gives
/// the crosshair's colour and size and the labels' colour also while their box is not ticked, as
/// Java's getters do.
///
/// The panel holds the values itself (bindings of their own values; Java's DoubleModels over the
/// panel's own fields) and stores no preference: it starts with the options it is given, and
/// options() gives the fields' values back. What a field holds when the panel is made, and so what
/// options() gives for a field nobody edits, is Java's state after the constructor and
/// SvgOptionsDialog.setFromPreferences():
/// - the colours and the two boxes as given;
/// - the stroke width as given, also outside 0.001 to 10 mm (setFromPreferences() calls
///   setStrokeWidth(), which sets the field past the model);
/// - the crosshair size clamped to its bounds: clamp(mm / 1000.0, 0.0001, 0.1) * 1000.0 (the
///   constructor's crosshairSizeModel.setValue(), DoubleModel.setValue()'s clamp before the
///   setter; setFromPreferences() leaves it alone). The option is in mm and the field in m:
///   options() gives the field's m * 1000.0 (setCrosshairSize(), getCrosshairSizeMm());
/// - the part spacing clamped to 0 to 1 m (spacingModel.setValue()).
/// A value typed or stepped is clamped to its field's bounds (DoubleBinding::setValue()).
///
/// Java's storePreferences() (the spacing and the crosshair size, stored at the dialog's OK) is
/// not ported: the SVG export stores all eight preferences from the dialog's answer.
///
/// Deviations from OpenRocket:
/// - The stroke width's field shows the value the export takes. For a stored stroke width outside
///   0.001 to 10 mm Java's spinner keeps the constructor's clamp as its text (SVGOptionPanel.java:
///   69-70) while the export takes the stored value (SvgOptionsDialog.java:202 sets the field
///   without an event: a stored 20 mm is exported as 20 mm beside the text "10"). Here the field
///   shows 20 mm, and options() gives it until the field is edited. The text is the unit's, as
///   everywhere: in mm a stored 0.0001 mm reads "0" (Unit::toString(): "0" for a number up to
///   0.0005 in the unit shown), where Java's text is the bound "0.001".
/// - The colour buttons are no default buttons of a dialog (Java's buttons are none either: a
///   QPushButton in a QDialog would be pressed by Return).
/// - A unit selector keeps its own width. Java's is a label as wide as the fields' column leaves it
///   ("growx"; the column is as wide as its widest row, and the panel's other width is nobody's),
///   at most some 13 pixels wider than its text, which stands at its left: the unit stands at the
///   same place.
/// - What the widgets themselves do differently is said at ColorChooserButton, UnitSpinBox and
///   UnitSelector.
class SvgOptionPanel final : public QWidget
{
    Q_OBJECT

public:
    /// The bounds of "Stroke width:", in mm (DoubleModel(this, "StrokeWidth", UNITS_STROKE_WIDTH,
    /// 0.001, 10)).
    static constexpr double kMinimumStrokeWidthMm = 0.001;
    static constexpr double kMaximumStrokeWidthMm = 10.0;
    /// The bounds of "Crosshair size:", in m: 0.1 mm to 100 mm (DoubleModel(this, "CrosshairSize",
    /// UNITS_LENGTH, 0.0001, 0.1)).
    static constexpr double kMinimumCrosshairSizeM = 0.0001;
    static constexpr double kMaximumCrosshairSizeM = 0.1;
    /// The bounds of "Part spacing:", in m (DoubleModel(this, "PartSpacing", UNITS_LENGTH, 0.0,
    /// 1.0)).
    static constexpr double kMinimumPartSpacingM = 0.0;
    static constexpr double kMaximumPartSpacingM = 1.0;
    /// The crosshair size's option is in mm, its field in m (setCrosshairSize(): size * 1000.0).
    static constexpr double kMillimetresPerMetre = 1000.0;
    /// The columns of each spin box's editor (SpinnerEditor(spin, 5)).
    static constexpr int kSpinnerColumns = 5;
    /// MigLayout's gaps: between a label and its field and between two rows ("rel"), and below a
    /// row that ends a paragraph ("wrap para").
    static constexpr int kRelatedGap   = 6;
    static constexpr int kParagraphGap = 12;

    /// The fields showing @p initial (see the class comment for the values they hold), whose
    /// colour buttons ask @p prompts, which must outlive the panel.
    SvgOptionPanel(const SvgExportOptions& initial, UserPrompts& prompts, QWidget* parent);
    ~SvgOptionPanel() override;
    SvgOptionPanel(const SvgOptionPanel&)            = delete;
    SvgOptionPanel& operator=(const SvgOptionPanel&) = delete;
    SvgOptionPanel(SvgOptionPanel&&)                 = delete;
    SvgOptionPanel& operator=(SvgOptionPanel&&)      = delete;

    /// The fields' values (Java: the panel's getters, as SvgOptionsDialog.getExportOptions() reads
    /// them): the colours selected, the two boxes, the stroke width in mm, the crosshair size in mm
    /// (the field's m * 1000.0) and the part spacing in m. A text still being typed is not in it:
    /// commitEdits() first.
    [[nodiscard]] SvgExportOptions options() const;

    /// Commits the text still being typed in a spin box (Java: the focus loss of the spinner's
    /// editor when OK is clicked; a button that takes no focus, as on macOS, leaves it pending):
    /// true when a field took a value.
    bool commitEdits();

    [[nodiscard]] QLabel& strokeColorLabel() const noexcept { return *m_strokeColorLabel; }
    [[nodiscard]] ColorChooserButton& colorChooser() const noexcept { return *m_colorChooser; }
    [[nodiscard]] QLabel&      strokeWidthLabel() const noexcept { return *m_strokeWidthLabel; }
    [[nodiscard]] UnitSpinBox& strokeWidthSpinner() const noexcept { return *m_strokeWidthSpinner; }
    [[nodiscard]] UnitSelector& strokeWidthUnitSelector() const noexcept
    {
        return *m_strokeWidthUnitSelector;
    }
    [[nodiscard]] QCheckBox& crosshairCheckbox() const noexcept { return *m_crosshairCheckbox; }
    [[nodiscard]] QLabel&    crosshairColorLabel() const noexcept { return *m_crosshairColorLabel; }
    [[nodiscard]] ColorChooserButton& crosshairColorChooser() const noexcept
    {
        return *m_crosshairColorChooser;
    }
    [[nodiscard]] QLabel&      crosshairSizeLabel() const noexcept { return *m_crosshairSizeLabel; }
    [[nodiscard]] UnitSpinBox& crosshairSizeSpinner() const noexcept
    {
        return *m_crosshairSizeSpinner;
    }
    [[nodiscard]] UnitSelector& crosshairSizeUnitSelector() const noexcept
    {
        return *m_crosshairSizeUnitSelector;
    }
    [[nodiscard]] QCheckBox& showLabelsCheckbox() const noexcept { return *m_showLabelsCheckbox; }
    [[nodiscard]] QLabel&    labelColorLabel() const noexcept { return *m_labelColorLabel; }
    [[nodiscard]] ColorChooserButton& labelColorChooser() const noexcept
    {
        return *m_labelColorChooser;
    }
    [[nodiscard]] QLabel&       spacingLabel() const noexcept { return *m_spacingLabel; }
    [[nodiscard]] UnitSpinBox&  spacingSpinner() const noexcept { return *m_spacingSpinner; }
    [[nodiscard]] UnitSelector& spacingUnitSelector() const noexcept
    {
        return *m_spacingUnitSelector;
    }

    /// The fields' values, for a test: the stroke width in mm, the crosshair size in m and the
    /// part spacing in m.
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& strokeWidth() const noexcept
    {
        return m_strokeWidth;
    }
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& crosshairSize() const noexcept
    {
        return m_crosshairSize;
    }
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& partSpacing() const noexcept
    {
        return m_partSpacing;
    }

private:
    /// Enables the crosshair's colour and size as its box says (Java: updateCrosshairInputs()).
    void updateCrosshairInputs();
    /// Enables the labels' colour as its box says (Java: the box's action listener).
    void updateLabelInputs();

    /// Declared before the widgets: the state the children's events may meet.
    BindingScope                   m_bindings;
    std::shared_ptr<DoubleBinding> m_strokeWidth;
    std::shared_ptr<DoubleBinding> m_crosshairSize;
    std::shared_ptr<DoubleBinding> m_partSpacing;

    QLabel*             m_strokeColorLabel{nullptr};
    ColorChooserButton* m_colorChooser{nullptr};
    QLabel*             m_strokeWidthLabel{nullptr};
    UnitSpinBox*        m_strokeWidthSpinner{nullptr};
    UnitSelector*       m_strokeWidthUnitSelector{nullptr};
    QCheckBox*          m_crosshairCheckbox{nullptr};
    QLabel*             m_crosshairColorLabel{nullptr};
    ColorChooserButton* m_crosshairColorChooser{nullptr};
    QLabel*             m_crosshairSizeLabel{nullptr};
    UnitSpinBox*        m_crosshairSizeSpinner{nullptr};
    UnitSelector*       m_crosshairSizeUnitSelector{nullptr};
    QCheckBox*          m_showLabelsCheckbox{nullptr};
    QLabel*             m_labelColorLabel{nullptr};
    ColorChooserButton* m_labelColorChooser{nullptr};
    QLabel*             m_spacingLabel{nullptr};
    UnitSpinBox*        m_spacingSpinner{nullptr};
    UnitSelector*       m_spacingUnitSelector{nullptr};
};

}  // namespace QtRocket::Gui
