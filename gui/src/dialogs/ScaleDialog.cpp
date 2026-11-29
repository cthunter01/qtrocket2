#include "QtRocket/gui/dialogs/ScaleDialog.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/SliderMapping.h"
#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::Gui
{

namespace
{

using ScaleScope  = UserPrompts::ScaleScope;
using ScaleChoice = UserPrompts::ScaleChoice;

/// The grid's columns ("[][65lp::][30lp::][]"): the labels, the spin boxes, the unit selectors and
/// the slider; "Scale from ... to ..." spans the last three ("span, split").
constexpr int kLabelColumn  = 0;
constexpr int kFieldColumn  = 1;
constexpr int kUnitColumn   = 2;
constexpr int kSliderColumn = 3;
constexpr int kFieldSpan    = 3;

/// The context of the dialog's guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Scale design");
}

/// Checks @p request as the constructor's comment says.
void requireUsable(const UserPrompts::ScaleRequest& request)
{
    if (request.scopes.empty())
    {
        bug("The scale dialog offers at least one scope");
    }
    if (std::ranges::find(request.scopes, request.initialScope) == request.scopes.end())
    {
        bug("The scale dialog's initial scope is not one it offers");
    }
    if (!std::isfinite(request.initialSize) || request.initialSize < 0)
    {
        bug("The scale dialog's initial size is not a length");
    }
}

/// @p label with @p tip, named @p name.
[[nodiscard]] QLabel* makeLabel(QWidget& parent, const QString& text, const QString& name,
                                const QString& tip)
{
    auto* const label = makeChild<QLabel>(&parent, text);
    label->setObjectName(name);
    label->setToolTip(tip);
    return label;
}

}  // namespace

ScaleDialog::ScaleDialog(const UserPrompts::ScaleRequest& request, QWidget* parent)
  : QDialog(parent), m_bindings(*this, nullptr), m_scopes(request.scopes)
{
    requireUsable(request);
    setObjectName(QStringLiteral("ScaleDialog"));
    //: ScaleDialog.title
    setWindowTitle(tr("Scale design"));
    // Dialog.ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);

    // DoubleModel(1.0, UNITS_RELATIVE, SCALE_MIN, SCALE_MAX) and DoubleModel(0, UNITS_LENGTH, 0),
    // the latter two set to the initial size before the listeners come.
    m_multiplier = m_bindings.make<DoubleBinding>(1.0, unitGroup(UnitGroupId::RELATIVE),
                                                  ScaleChoice::kMinimumMultiplier,
                                                  ScaleChoice::kMaximumMultiplier);
    m_fromField =
        m_bindings.make<DoubleBinding>(request.initialSize, unitGroup(UnitGroupId::LENGTH), 0.0);
    m_toField =
        m_bindings.make<DoubleBinding>(request.initialSize, unitGroup(UnitGroupId::LENGTH), 0.0);

    // MigLayout("gap rel unrel", "[][65lp::][30lp::][]", "").
    auto* const layout = makeChild<QVBoxLayout>(this);
    layout->setSpacing(0);
    addScopeRow(*layout, request);
    // "wrap para*2".
    layout->addSpacing(2 * kParagraphGap);
    auto* const fields = makeChild<QWidget>(this);
    fields->setObjectName(QStringLiteral("fields"));
    auto* const grid = makeChild<QGridLayout>(fields);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(kRelatedGap);
    // "wrap para" after the multiplier's row.
    grid->setVerticalSpacing(kParagraphGap);
    grid->setColumnStretch(kSliderColumn, 1);
    addMultiplierRow(*fields, *grid);
    addFromToRow(*fields, *grid);
    layout->addWidget(fields);
    // "wrap para*2".
    layout->addSpacing(2 * kParagraphGap);
    addCheckBoxes(*layout, request);
    // "wrap para*3".
    layout->addSpacing(3 * kParagraphGap);
    addButtons(*layout);

    connectValues();
    // listener.itemStateChanged(null): the offsets box as the initial scope wants it.
    scopeChanged();
    connect(m_selectionOption, &QComboBox::currentIndexChanged, this,
            guarded([this] { scopeChanged(); }, context()));
    // pack().
    adjustSize();
}

ScaleDialog::~ScaleDialog()
{
    // Before ~QDialog hides the dialog, whose focus loss can still commit a spin box's edit.
    m_bindings.release();
}

void ScaleDialog::addScopeRow(QVBoxLayout& layout, const UserPrompts::ScaleRequest& request)
{
    // "span, split, gapright unrel", then the combo box "growx".
    //: ScaleDialog.lbl.scale.ttip
    const QString tip =
        tr("Select whether to scale the entire design or only the selected component");
    auto* const row       = makeChild<QWidget>(this);
    auto* const rowLayout = makeChild<QHBoxLayout>(row);
    row->setObjectName(QStringLiteral("scopeRow"));
    rowLayout->setContentsMargins(0, 0, 0, 0);
    rowLayout->setSpacing(kUnrelatedGap);
    //: ScaleDialog.lbl.scale
    m_scopeLabel = makeLabel(*row, tr("Scale:"), QStringLiteral("scaleLabel"), tip);
    rowLayout->addWidget(m_scopeLabel);
    m_selectionOption = makeChild<QComboBox>(row);
    m_selectionOption->setObjectName(QStringLiteral("selectionOption"));
    m_selectionOption->setToolTip(tip);
    for (const ScaleScope option : m_scopes)
    {
        m_selectionOption->addItem(scopeText(option),
                                   QVariant::fromValue(static_cast<int>(option)));
    }
    m_selectionOption->setCurrentIndex(
        m_selectionOption->findData(static_cast<int>(request.initialScope)));
    m_scopeLabel->setBuddy(m_selectionOption);
    rowLayout->addWidget(m_selectionOption, 1);
    layout.addWidget(row);
}

void ScaleDialog::addMultiplierRow(QWidget& fields, QGridLayout& grid)
{
    //: ScaleDialog.lbl.scaling.ttip
    const QString tip =
        tr("Resulting size, values above 100% grow and values below 100% shrink the design.");
    // "gapright unrel"; the spin box "wmin 40lp, growx 1000", the unit "w 30lp", the slider
    // "w 100lp, growx".
    //: ScaleDialog.lbl.scaling
    m_scalingLabel =
        makeLabel(fields, tr("Scaling to apply:"), QStringLiteral("scalingLabel"), tip);
    m_multiplierSpinner = makeChild<UnitSpinBox>(&fields, m_multiplier);
    m_multiplierSpinner->setObjectName(QStringLiteral("multiplierSpinner"));
    m_multiplierSpinner->setToolTip(tip);
    m_multiplierUnit = makeChild<UnitSelector>(&fields, m_multiplier);
    m_multiplierUnit->setObjectName(QStringLiteral("multiplierUnit"));
    m_multiplierUnit->setToolTip(tip);
    m_multiplierSlider = makeChild<ValueSlider>(
        &fields, m_multiplier, SliderMapping::fromRange(kSliderMin, kSliderMid, kSliderMax));
    m_multiplierSlider->setObjectName(QStringLiteral("multiplierSlider"));
    m_multiplierSlider->setToolTip(tip);
    m_scalingLabel->setBuddy(m_multiplierSpinner);
    grid.addWidget(m_scalingLabel, 0, kLabelColumn);
    grid.addWidget(m_multiplierSpinner, 0, kFieldColumn);
    grid.addWidget(m_multiplierUnit, 0, kUnitColumn);
    grid.addWidget(m_multiplierSlider, 0, kSliderColumn);
}

void ScaleDialog::addFromToRow(QWidget& fields, QGridLayout& grid)
{
    //: ScaleDialog.lbl.scaleFromTo.ttip
    const QString tip = tr("Define the scaling based on an original and resulting length.");
    // "gapright unrel, right", then "span, split": the spin box "wmin 40lp, growx 1000", the unit
    // "w 30lp", "to" with "gap unrel", its spin box and unit.
    //: ScaleDialog.lbl.scaleFrom
    m_fromLabel     = makeLabel(fields, tr("Scale from"), QStringLiteral("scaleFromLabel"), tip);
    auto* const row = makeChild<QWidget>(&fields);
    auto* const rowLayout = makeChild<QHBoxLayout>(row);
    row->setObjectName(QStringLiteral("fromToRow"));
    rowLayout->setContentsMargins(0, 0, 0, 0);
    rowLayout->setSpacing(kRelatedGap);
    m_fromSpinner = makeChild<UnitSpinBox>(row, m_fromField);
    m_fromSpinner->setObjectName(QStringLiteral("fromSpinner"));
    m_fromSpinner->setToolTip(tip);
    m_fromUnit = makeChild<UnitSelector>(row, m_fromField);
    m_fromUnit->setObjectName(QStringLiteral("fromUnit"));
    m_fromUnit->setToolTip(tip);
    //: ScaleDialog.lbl.scaleTo
    m_toLabel   = makeLabel(*row, tr("to"), QStringLiteral("scaleToLabel"), tip);
    m_toSpinner = makeChild<UnitSpinBox>(row, m_toField);
    m_toSpinner->setObjectName(QStringLiteral("toSpinner"));
    m_toSpinner->setToolTip(tip);
    m_toUnit = makeChild<UnitSelector>(row, m_toField);
    m_toUnit->setObjectName(QStringLiteral("toUnit"));
    m_toUnit->setToolTip(tip);
    m_fromLabel->setBuddy(m_fromSpinner);
    m_toLabel->setBuddy(m_toSpinner);
    rowLayout->addWidget(m_fromSpinner, 1);
    rowLayout->addWidget(m_fromUnit);
    rowLayout->addSpacing(kUnrelatedGap - kRelatedGap);
    rowLayout->addWidget(m_toLabel);
    rowLayout->addWidget(m_toSpinner, 1);
    rowLayout->addWidget(m_toUnit);
    grid.addWidget(m_fromLabel, 1, kLabelColumn, Qt::AlignRight | Qt::AlignVCenter);
    grid.addWidget(row, 1, kFieldColumn, 1, kFieldSpan);
}

void ScaleDialog::addCheckBoxes(QVBoxLayout& layout, const UserPrompts::ScaleRequest& request)
{
    // "span, wrap": ticked, enabled when a mass can be scaled.
    //: ScaleDialog.checkbox.scaleMass
    m_scaleMassValues = makeChild<QCheckBox>(this, tr("Update explicit mass values"));
    m_scaleMassValues->setObjectName(QStringLiteral("scaleMassValues"));
    //: ScaleDialog.checkbox.scaleMass.ttip
    m_scaleMassValues->setToolTip(
        tr("Scale mass component and override mass values by the cube of the scaling factor"));
    m_scaleMassValues->setChecked(true);
    m_scaleMassValues->setEnabled(request.scaleMassEnabled);
    layout.addWidget(m_scaleMassValues);
    layout.addSpacing(kUnrelatedGap);
    // "span, wrap para*3": ticked as the scope wants it (scopeChanged()).
    //: ScaleDialog.checkbox.scaleOffsets
    m_scaleOffsets = makeChild<QCheckBox>(this, tr("Scale component offsets"));
    m_scaleOffsets->setObjectName(QStringLiteral("scaleOffsets"));
    //: ScaleDialog.checkbox.scaleOffsets.ttip
    m_scaleOffsets->setToolTip(tr("Also scale offsets between components"));
    layout.addWidget(m_scaleOffsets);
}

void ScaleDialog::addButtons(QVBoxLayout& layout)
{
    // "span, split, right, gap para" and "right, gap para": plain buttons, Scale the default one.
    auto* const row       = makeChild<QWidget>(this);
    auto* const rowLayout = makeChild<QHBoxLayout>(row);
    row->setObjectName(QStringLiteral("buttonRow"));
    rowLayout->setContentsMargins(0, 0, 0, 0);
    rowLayout->setSpacing(kParagraphGap);
    rowLayout->addStretch(1);
    //: ScaleDialog.button.scale
    m_scale = makeChild<QPushButton>(row, tr("Scale"));
    m_scale->setObjectName(QStringLiteral("scaleButton"));
    //: button.cancel
    m_cancel = makeChild<QPushButton>(row, tr("Cancel"));
    m_cancel->setObjectName(QStringLiteral("cancelButton"));
    rowLayout->addWidget(m_scale);
    rowLayout->addWidget(m_cancel);
    // GUIUtil.setDisposableDialogOptions(this, scale).
    m_scale->setDefault(true);
    layout.addWidget(row);

    connect(m_scale, &QPushButton::clicked, this, guarded([this] { scale(); }, context()));
    connect(m_cancel, &QPushButton::clicked, this, &QDialog::reject);
}

void ScaleDialog::connectValues()
{
    // init()'s change listeners, each behind the "changing" flag.
    const auto guardedBy = [this](void (ScaleDialog::*coupling)()) {
        return [this, coupling] {
            if (!m_changing)
            {
                m_changing = true;
                try
                {
                    (this->*coupling)();
                }
                catch (...)
                {
                    m_changing = false;
                    throw;
                }
                m_changing = false;
            }
        };
    };
    m_bindings.keepConnection(
        m_multiplier->addChangeListener(guardedBy(&ScaleDialog::updateToField)));
    m_bindings.keepConnection(
        m_fromField->addChangeListener(guardedBy(&ScaleDialog::updateToField)));
    m_bindings.keepConnection(
        m_toField->addChangeListener(guardedBy(&ScaleDialog::updateMultiplier)));
}

void ScaleDialog::updateToField()
{
    const double mul  = m_multiplier->value();
    const double from = m_fromField->value();
    const double to   = from * mul;
    m_toField->setValue(to);
}

void ScaleDialog::updateMultiplier()
{
    const double from = m_fromField->value();
    const double to   = m_toField->value();
    double       mul  = to / from;
    if (!MathUtil::equals(from, 0))
    {
        mul =
            MathUtil::clamp(mul, ScaleChoice::kMinimumMultiplier, ScaleChoice::kMaximumMultiplier);
        m_multiplier->setValue(mul);
    }
    updateToField();
}

void ScaleDialog::scopeChanged()
{
    m_scaleOffsets->setChecked(scope() != ScaleScope::SELECTION);
}

std::optional<UserPrompts::ScaleChoice> ScaleDialog::ask(QWidget*                         parent,
                                                         const UserPrompts::ScaleRequest& request)
{
    ModalDialog<ScaleDialog> dialog(parent, request);
    const int                result   = dialog.exec();
    const ScaleDialog* const answered = dialog.get();
    if (result != QDialog::Accepted || answered == nullptr)
    {
        return std::nullopt;
    }
    return answered->answer();
}

QString ScaleDialog::scopeText(UserPrompts::ScaleScope scope)
{
    switch (scope)
    {
        case ScaleScope::ROCKET:
            //: ScaleDialog.lbl.scaleRocket
            return tr("Entire rocket");
        case ScaleScope::SUBSELECTION:
            //: ScaleDialog.lbl.scaleSubselection
            return tr("Selection and all subcomponents");
        case ScaleScope::SELECTION:
            //: ScaleDialog.lbl.scaleSelection
            return tr("Only selected component(s)");
    }
    QTROCKET_UNREACHABLE();
}

UserPrompts::ScaleChoice ScaleDialog::answer() const
{
    // doScale(): multiplier.getValue(), scaleMassValues.isSelected() (also while disabled),
    // selectionOption.getSelectedItem() and scaleOffsets.isSelected().
    return {.scope        = scope(),
            .multiplier   = m_multiplier->value(),
            .scaleMass    = m_scaleMassValues->isChecked(),
            .scaleOffsets = m_scaleOffsets->isChecked()};
}

UserPrompts::ScaleScope ScaleDialog::scope() const
{
    return static_cast<ScaleScope>(m_selectionOption->currentData().toInt());
}

void ScaleDialog::scale()
{
    // A button that takes no focus (macOS) leaves a spin box's edit pending.
    static_cast<void>(m_bindings.commitAll());
    accept();
}

}  // namespace QtRocket::Gui
