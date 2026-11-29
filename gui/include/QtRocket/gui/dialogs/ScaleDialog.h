#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <QDialog>
#include <QObject>
#include <QString>

#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/BindingScope.h"

class QCheckBox;
class QComboBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QVBoxLayout;
class QWidget;

namespace QtRocket::Gui
{

class DoubleBinding;
class UnitSelector;
class UnitSpinBox;
class ValueSlider;

/// OpenRocket's ScaleDialog (swing gui/dialogs/ScaleDialog.java, its constructors and init() at
/// 216-510, updateToField() and updateMultiplier() at 637-654): "Scale design", which Edit >
/// Scale..., the tree's and the figure's popup, the configuration dialog's kebab menu and the fin
/// point editor's Scale Fin open through UserPrompts::askScale(), with the request
/// util/DesignScaling works out of the design (the scopes, the initial scope and size, whether
/// masses can be scaled). Application-modal, over its window. In a grid ("gap rel unrel": the
/// columns MigLayout's related gap apart, the rows its unrelated gap), from the top:
/// - "Scale:" and the scope combo box ("selectionOption"), both with the tooltip
///   ScaleDialog.lbl.scale.ttip: the request's scopes ("Entire rocket", "Selection and all
///   subcomponents", "Only selected component(s)"), its initial scope chosen; twice the paragraph
///   gap below;
/// - "Scaling to apply:", the multiplier's spin box ("multiplierSpinner"), unit selector
///   ("multiplierUnit") and slider ("multiplierSlider"), all with ScaleDialog.lbl.scaling.ttip:
///   a value of its own in the relative unit group (UNITS_RELATIVE: shown in %), 1 % to 10000 %,
///   starting at 100 %; the slider is SliderMapping::fromRange(0.25, 1, 4) (DoubleModel's
///   getSliderModel(0.25, 1.0, 4.0)); a paragraph gap below;
/// - "Scale from" (right-aligned), its spin box ("fromSpinner") and unit selector ("fromUnit"),
///   "to", its spin box ("toSpinner") and unit selector ("toUnit"), all with
///   ScaleDialog.lbl.scaleFromTo.ttip: two values of their own in lengths, at least 0, both
///   starting at the request's initial size; twice the paragraph gap below;
/// - "Update explicit mass values" ("scaleMassValues", ticked, enabled as the request says) and
///   "Scale component offsets" ("scaleOffsets"), each with its tooltip; three paragraph gaps
///   below;
/// - Scale ("scaleButton", the default button) and Cancel ("cancelButton"), plain buttons at the
///   right.
///
/// The coupling (init()'s three change listeners, each guarded by Java's "changing" flag, so
/// that a change made by one of them sets nothing off): a change of the multiplier or of "Scale
/// from" sets "to" to from times the multiplier (updateToField()); a change of "to" sets the
/// multiplier to to / from clamped to its range, unless from is 0 (MathUtil.equals), and then
/// "to" to from times the multiplier again (updateMultiplier()), so that with from 0 "to" goes
/// back to 0. Everything in SI units, as Java computes it. The binding of a value of its own tells
/// its listeners of a change only (DoubleBinding), where Java's model fires on every setValue():
/// a value set again to itself changes nothing either way.
///
/// "Scale component offsets" is ticked unless the scope chosen is "Only selected component(s)",
/// when the dialog opens and whenever the scope changes (Java's item listener, "since this is a
/// common action").
///
/// Scale commits a pending edit of a spin box (a button that takes no focus, as on macOS, leaves
/// it pending) and closes the dialog with QDialog::Accepted: answer() is then the choice
/// (UserPrompts::ScaleChoice: the scope, the multiplier, the two boxes, the mass box read also
/// while it is disabled, as Java's doScale() does), which DesignScaling applies. Cancel, Escape and
/// the window's close button close it without one (GUIUtil.setDisposableDialogOptions(): Escape
/// closes the dialog). The dialog holds no component and no document.
///
/// Deviations from OpenRocket:
/// - It opens over its window (U-M5-7); Java's Edit > Scale passes no parent, so its dialog opens
///   in the middle of the screen.
/// - The dialog answers its choice and DesignScaling scales after it has closed (UserPrompts);
///   Java scales in the Scale button's action, before the dialog hides.
/// - Layout (slightly visible): MigLayout's gaps approximated (paragraph 12 px, related 6 px,
///   unrelated 12 px); the spin boxes, unit selectors and the slider keep Qt's own sizes where
///   Java gives "wmin 40lp", "w 30lp" and "w 100lp".
class ScaleDialog final : public QDialog
{
    Q_OBJECT

public:
    /// MigLayout's paragraph gap ("wrap para").
    static constexpr int kParagraphGap = 12;
    /// MigLayout's related gap, between the grid's columns ("gap rel unrel").
    static constexpr int kRelatedGap = 6;
    /// MigLayout's unrelated gap, between the grid's rows and after a label ("gapright unrel").
    static constexpr int kUnrelatedGap = 12;
    /// The multiplier's slider: getSliderModel(0.25, 1.0, 4.0).
    static constexpr double kSliderMin = 0.25;
    static constexpr double kSliderMid = 1.0;
    static constexpr double kSliderMax = 4.0;

    /// The dialog of @p request, not shown yet.
    /// @throws BugError when the request offers no scope, its initial scope is not one of them or
    ///         its initial size is not a finite number of at least 0
    explicit ScaleDialog(const UserPrompts::ScaleRequest& request, QWidget* parent = nullptr);
    ~ScaleDialog() override;
    ScaleDialog(const ScaleDialog&)            = delete;
    ScaleDialog& operator=(const ScaleDialog&) = delete;
    ScaleDialog(ScaleDialog&&)                 = delete;
    ScaleDialog& operator=(ScaleDialog&&)      = delete;

    /// Asks @p request, modal, parented to @p parent (or none): the choice when Scale closed it,
    /// nullopt for Cancel, Escape, the close button and a parent destroyed while it is open (the
    /// dialog is made for the call: ModalDialog).
    /// @throws BugError as the constructor
    [[nodiscard]] static std::optional<UserPrompts::ScaleChoice> ask(
        QWidget* parent, const UserPrompts::ScaleRequest& request);

    /// The text of @p scope in the "Scale:" combo box (ScaleDialog.lbl.scaleRocket,
    /// scaleSubselection, scaleSelection).
    [[nodiscard]] static QString scopeText(UserPrompts::ScaleScope scope);

    /// The choice as Scale answers it: the scope chosen, the multiplier (1 for 100 %), whether the
    /// two boxes are ticked.
    [[nodiscard]] UserPrompts::ScaleChoice answer() const;

    /// The scope chosen in the "Scale:" combo box.
    [[nodiscard]] UserPrompts::ScaleScope scope() const;

    /// The widgets, in the order of the dialog.
    [[nodiscard]] QLabel&       scopeLabel() const noexcept { return *m_scopeLabel; }
    [[nodiscard]] QComboBox&    selectionOption() const noexcept { return *m_selectionOption; }
    [[nodiscard]] QLabel&       scalingLabel() const noexcept { return *m_scalingLabel; }
    [[nodiscard]] UnitSpinBox&  multiplierSpinner() const noexcept { return *m_multiplierSpinner; }
    [[nodiscard]] UnitSelector& multiplierUnit() const noexcept { return *m_multiplierUnit; }
    [[nodiscard]] ValueSlider&  multiplierSlider() const noexcept { return *m_multiplierSlider; }
    [[nodiscard]] QLabel&       fromLabel() const noexcept { return *m_fromLabel; }
    [[nodiscard]] UnitSpinBox&  fromSpinner() const noexcept { return *m_fromSpinner; }
    [[nodiscard]] UnitSelector& fromUnit() const noexcept { return *m_fromUnit; }
    [[nodiscard]] QLabel&       toLabel() const noexcept { return *m_toLabel; }
    [[nodiscard]] UnitSpinBox&  toSpinner() const noexcept { return *m_toSpinner; }
    [[nodiscard]] UnitSelector& toUnit() const noexcept { return *m_toUnit; }
    [[nodiscard]] QCheckBox&    scaleMassValues() const noexcept { return *m_scaleMassValues; }
    [[nodiscard]] QCheckBox&    scaleOffsets() const noexcept { return *m_scaleOffsets; }
    [[nodiscard]] QPushButton&  scaleButton() const noexcept { return *m_scale; }
    [[nodiscard]] QPushButton&  cancelButton() const noexcept { return *m_cancel; }

    /// The three values (Java's multiplier, fromField and toField models).
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& multiplier() const noexcept
    {
        return m_multiplier;
    }
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& fromField() const noexcept
    {
        return m_fromField;
    }
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& toField() const noexcept
    {
        return m_toField;
    }

    /// Scale: commits the spin boxes' pending edits and closes the dialog with QDialog::Accepted.
    void scale();

private:
    /// Adds the rows: "Scale:" to @p layout, the multiplier and "Scale from ... to ..." to the
    /// grid of @p fields, the boxes to @p layout.
    void addScopeRow(QVBoxLayout& layout, const UserPrompts::ScaleRequest& request);
    void addMultiplierRow(QWidget& fields, QGridLayout& grid);
    void addFromToRow(QWidget& fields, QGridLayout& grid);
    void addCheckBoxes(QVBoxLayout& layout, const UserPrompts::ScaleRequest& request);
    /// Adds the buttons below the grid.
    void addButtons(QVBoxLayout& layout);
    /// Connects the coupling of the three values (see the class comment).
    void connectValues();
    /// updateToField(): to = from * multiplier.
    void updateToField();
    /// updateMultiplier(): the multiplier of to / from, clamped, unless from is 0; then
    /// updateToField().
    void updateMultiplier();
    /// The item listener: "Scale component offsets" ticked unless "Only selected component(s)".
    void scopeChanged();

    BindingScope                         m_bindings;
    std::vector<UserPrompts::ScaleScope> m_scopes;
    std::shared_ptr<DoubleBinding>       m_multiplier;
    std::shared_ptr<DoubleBinding>       m_fromField;
    std::shared_ptr<DoubleBinding>       m_toField;
    /// Java's "changing": set while a listener of the coupling sets a value.
    bool          m_changing{false};
    QLabel*       m_scopeLabel{nullptr};
    QComboBox*    m_selectionOption{nullptr};
    QLabel*       m_scalingLabel{nullptr};
    UnitSpinBox*  m_multiplierSpinner{nullptr};
    UnitSelector* m_multiplierUnit{nullptr};
    ValueSlider*  m_multiplierSlider{nullptr};
    QLabel*       m_fromLabel{nullptr};
    UnitSpinBox*  m_fromSpinner{nullptr};
    UnitSelector* m_fromUnit{nullptr};
    QLabel*       m_toLabel{nullptr};
    UnitSpinBox*  m_toSpinner{nullptr};
    UnitSelector* m_toUnit{nullptr};
    QCheckBox*    m_scaleMassValues{nullptr};
    QCheckBox*    m_scaleOffsets{nullptr};
    QPushButton*  m_scale{nullptr};
    QPushButton*  m_cancel{nullptr};
};

}  // namespace QtRocket::Gui
