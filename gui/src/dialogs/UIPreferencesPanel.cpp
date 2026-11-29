#include "QtRocket/gui/dialogs/UIPreferencesPanel.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>

#include <QComboBox>
#include <QFont>
#include <QGridLayout>
#include <QGuiApplication>
#include <QLabel>
#include <QString>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/IntBinding.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/gui/dialogs/UIPreviewPanel.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/UiPreferences.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/gui/widgets/IntSpinBox.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/unit/FixedPrecisionUnit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Chars.h"
#include "QtRocket/util/JavaCollator.h"

namespace QtRocket::Gui
{

namespace
{

/// The grid's columns: the labels, the fields, and the rest of the width.
constexpr int kLabelColumn   = 0;
constexpr int kFieldColumn   = 1;
constexpr int kColumnCount   = 3;
constexpr int kStretchColumn = 2;

/// The context of the page's reports (Guard).
[[nodiscard]] QString context()
{
    return QStringLiteral("UI preferences");
}

/// Java's scaleUnit: a group of one unit, FixedPrecisionUnit("" + ZWSP, 0.05), which shows the
/// scale with two decimals and steps it by 0.05. Made once; never changed.
[[nodiscard]] const UnitGroup& uiScaleUnits()
{
    static const std::unique_ptr<UnitGroup> kUnits = [] {
        auto units = std::make_unique<UnitGroup>();
        units->addUnit(std::make_unique<FixedPrecisionUnit>(std::string(Chars::kZwsp),
                                                            UIPreferencesPanel::kUiScaleStep));
        return units;
    }();
    return *kUnits;
}

/// DoubleModel(preferences, "UIScale", ...): SwingPreferences' getUIScale() and setUIScale().
[[nodiscard]] DoubleSource uiScaleSource()
{
    return DoubleSource::ofObject<Preferences>({
        .get = [](const Preferences& preferences) { return UiPreferences::uiScale(preferences); },
        .set = [](Preferences&  preferences,
                  const double& scale) { UiPreferences::setUiScale(preferences, scale); },
    });
}

/// IntegerModel(preferences, "UIFontSizeRaw", 5, 25): getUIFontSizeRaw() (the stored size, or
/// @p defaultSize) and setUIFontSizeRaw().
[[nodiscard]] IntSource fontSizeSource(int defaultSize)
{
    return IntSource::ofObject<Preferences>({
        .get =
            [defaultSize](const Preferences& preferences) {
                return UiPreferences::fontSize(preferences, defaultSize);
            },
        .set = [](Preferences& preferences,
                  const int&   size) { UiPreferences::setFontSize(preferences, size); },
    });
}

/// @p size, which must be positive.
[[nodiscard]] int checkedFontSize(int size)
{
    if (size <= 0)
    {
        bug("The UI page's default font size must be positive");
    }
    return size;
}

}  // namespace

QString UIPreferencesPanel::themeText(Theme theme)
{
    switch (theme)
    {
        case Theme::AUTO:
            //: UITheme.Auto
            return tr("Auto (detect)");
        case Theme::LIGHT:
            // OpenRocket's "Light (default)": QtRocket's default is Auto (detect) (the user's
            // decision U-M5-2).
            //: UITheme.Light
            return tr("Light");
        case Theme::DARK:
            //: UITheme.Dark
            return tr("Dark");
    }
    QTROCKET_UNREACHABLE();
}

std::array<UIPreferencesPanel::Theme, ThemeController::kAllThemes.size()>
UIPreferencesPanel::themesInOrder()
{
    std::array<Theme, ThemeController::kAllThemes.size()> themes = ThemeController::kAllThemes;
    // Java: Collections.sort() of Named<Theme>, whose compareTo() is the collator's compare() of
    // the texts. A stable sort, as Java's merge sort.
    std::ranges::stable_sort(themes, [](Theme a, Theme b) {
        return JavaCollator::compare(QtStrings::toUtf8(themeText(a)),
                                     QtStrings::toUtf8(themeText(b))) < 0;
    });
    return themes;
}

int UIPreferencesPanel::applicationFontSize()
{
    const int size = QGuiApplication::font().pointSize();
    return size > 0 ? size : GuiPreferenceKeys::kUiFontSizeFallback;
}

UIPreferencesPanel::UIPreferencesPanel(Preferences& preferences, ThemeController* themeController,
                                       BindingScope& scope, int defaultFontSize, QWidget* parent)
  : QWidget(parent),
    m_preferences(&preferences),
    m_themeController(themeController),
    m_defaultFontSize(checkedFontSize(defaultFontSize)),
    m_openedUiScale(UiPreferences::uiScale(preferences)),
    m_openedFontSize(
        UiPreferences::appliedFontSize(UiPreferences::fontSize(preferences, m_defaultFontSize))),
    m_selection(scope.keepContext(ObjectSelection::make<Preferences>(preferences))),
    m_uiScale(scope.make<DoubleBinding>(
        m_selection, uiScaleSource(), uiScaleUnits(),
        DoubleBinding::Options{.min = GuiPreferenceKeys::kUiScalingMinimum,
                               .max = GuiPreferenceKeys::kUiScalingMaximum})),
    m_fontSize(scope.make<IntBinding>(m_selection, fontSizeSource(m_defaultFontSize),
                                      GuiPreferenceKeys::kUiFontSizeMinimum,
                                      GuiPreferenceKeys::kUiFontSizeMaximum)),
    // UI Theme selector
    //: generalprefs.lbl.UITheme
    m_themeLabel(makeChild<QLabel>(this, tr("UI Theme:"))),
    m_themesCombo(makeChild<QComboBox>(this)),
    // UI Scale selector
    //: generalprefs.lbl.UIScale
    m_uiScaleLabel(makeChild<QLabel>(this, tr("UI Scale:"))),
    m_uiScaleSpinner(makeChild<UnitSpinBox>(this, m_uiScale)),
    // Font size selector
    //: generalprefs.lbl.FontSize
    m_fontSizeLabel(makeChild<QLabel>(this, tr("Font Size:"))),
    m_fontSizeSpinner(makeChild<IntSpinBox>(this, m_fontSize)),
    // Restart warning label
    m_restartLabel(makeChild<StyledLabel>(this)),
    // Add preview panel
    m_previewPanel(makeChild<UIPreviewPanel>(this))
{
    setObjectName(QStringLiteral("uiPreferencesPanel"));
    // MigLayout(): the labels, then the fields, which are as wide as the widest of them
    // ("sizegroup uiSettings": the column's width, which the last column's stretch keeps).
    auto* layout = makeChild<QGridLayout>(this);
    layout->setHorizontalSpacing(kParagraphGap);
    layout->setVerticalSpacing(kRelatedGap);
    layout->setColumnStretch(kStretchColumn, 1);
    int row = 0;
    // Adds @p label and its @p field as the next row, the label's tooltip the field's too.
    const auto addRow = [layout, &row](QLabel* label, QWidget* field) {
        label->setBuddy(field);
        field->setToolTip(label->toolTip());
        layout->addWidget(label, row, kLabelColumn);
        layout->addWidget(field, row, kFieldColumn);
        ++row;
    };

    // UI Theme selector
    m_themesCombo->setObjectName(QStringLiteral("themesCombo"));
    const Theme stored = UiPreferences::theme(preferences);
    for (const Theme theme : themesInOrder())
    {
        m_themesCombo->addItem(themeText(theme), static_cast<int>(theme));
        if (theme == stored)
        {
            m_themesCombo->setCurrentIndex(m_themesCombo->count() - 1);
        }
    }
    addRow(m_themeLabel, m_themesCombo);

    // UI Scale selector
    //: generalprefs.lbl.UIScale.ttip
    m_uiScaleLabel->setToolTip(
        tr("The scale of the user interface (default = 1.0, < 1.0 = "
           "smaller UI, > 1.0 = bigger UI)."));
    m_uiScaleSpinner->setObjectName(QStringLiteral("UIScale"));
    addRow(m_uiScaleLabel, m_uiScaleSpinner);

    // Font size selector. OpenRocket's tooltip names its own default (13; its look and feel's is
    // 14), kept as its text: its bug 97 does not apply here (the user's decision U-M5-4).
    //: generalprefs.lbl.FontSize.ttip
    m_fontSizeLabel->setToolTip(tr("The font size of the user interface (default = 13)."));
    m_fontSizeSpinner->setObjectName(QStringLiteral("UIFontSizeRaw"));
    addRow(m_fontSizeLabel, m_fontSizeSpinner);

    // OpenRocket's "Font Style:" and "Character Spacing:" are left out (the class comment).

    // Restart warning label: "spanx, wrap, growx".
    m_restartLabel->setObjectName(QStringLiteral("lblRestartOR"));
    m_restartLabel->setFontColor(ThemeColors::Key::DARK_ERROR);
    layout->addWidget(m_restartLabel, row++, kLabelColumn, 1, kColumnCount);

    // Add preview panel: "span, grow, wrap".
    layout->addWidget(m_previewPanel, row++, kLabelColumn, 1, kColumnCount);
    layout->setRowStretch(row, 1);

    // Add change listeners
    connect(m_themesCombo, &QComboBox::activated, this,
            guarded([this](int index) { chooseTheme(index); }, context()));
    const auto changed = [this] {
        Guard::run(
            [this] {
                updatePreview();
                updateRestartLabel();
            },
            context());
    };
    scope.keepConnection(m_uiScale->addChangeListener(changed));
    scope.keepConnection(m_fontSize->addChangeListener(changed));

    updatePreview();
    updateRestartLabel();
}

UIPreferencesPanel::~UIPreferencesPanel() = default;

UIPreferencesPanel::Theme UIPreferencesPanel::selectedTheme() const
{
    return static_cast<Theme>(m_themesCombo->currentData().toInt());
}

bool UIPreferencesPanel::needsRestart() const
{
    // Check if any UI settings have changed
    return UiPreferences::uiScale(*m_preferences) != m_openedUiScale ||
           UiPreferences::appliedFontSize(shownFontSize()) != m_openedFontSize;
}

void UIPreferencesPanel::chooseTheme(int index)
{
    if (index < 0 || index >= m_themesCombo->count())
    {
        return;
    }
    const auto theme = static_cast<Theme>(m_themesCombo->itemData(index).toInt());
    UiPreferences::setTheme(*m_preferences, theme);
    if (m_themeController != nullptr)
    {
        m_themeController->applyTheme(theme);
    }
}

int UIPreferencesPanel::shownFontSize() const
{
    return UiPreferences::fontSize(*m_preferences, m_defaultFontSize);
}

void UIPreferencesPanel::updatePreview()
{
    m_previewPanel->updatePreview(UiPreferences::appliedFontSize(shownFontSize()));
}

void UIPreferencesPanel::updateRestartLabel()
{
    if (needsRestart())
    {
        //: generalprefs.lbl.themeRestartOR
        m_restartLabel->setText(tr("You must restart QtRocket for the UI changes to take effect."));
    }
    else
    {
        m_restartLabel->setText(QString());
    }
}

}  // namespace QtRocket::Gui
