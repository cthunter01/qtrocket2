#pragma once

#include <array>
#include <memory>

#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/util/ThemeController.h"

class QComboBox;
class QLabel;

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class BindingScope;
class DoubleBinding;
class IntBinding;
class IntSpinBox;
class ObjectSelection;
class StyledLabel;
class UIPreviewPanel;
class UnitSpinBox;

/// The UI page of the preferences dialog (OpenRocket's UIPreferencesPanel, swing
/// gui/dialogs/preferences/; the user's decisions U-M5-2 and U-M5-4): the look of the user
/// interface, its labels and their fields in two columns (Java's MigLayout(), each label
/// "gapright para", the fields of one width, "sizegroup uiSettings"):
/// - "UI Theme:" (themesCombo): "Auto (detect)", "Dark" and "Light" (QtRocket's themes,
///   ThemeController::Theme), in the order of their texts as OpenRocket's collator sorts them
///   (Java: Collections.sort() of Named themes, JavaCollator here), the stored theme
///   (UiPreferences::theme()) chosen. A choice (QComboBox::activated(), also of the theme shown:
///   Java's JComboBox fires its action every time) stores the theme (UiPreferences::setTheme())
///   and applies it at once through the ThemeController (applyTheme(), which ignores the theme in
///   force).
/// - "UI Scale:" (UIScale, Java's DoubleModel(preferences, "UIScale", ...)): the scale of the
///   whole interface, 0.50 to 2.00, shown with two decimals and stepped by 0.05 (Java's
///   FixedPrecisionUnit(ZWSP, 0.05)); stored at once (UiPreferences::setUiScale()), applied at the
///   next start (QT_SCALE_FACTOR, gui/main.cpp).
/// - "Font Size:" (UIFontSizeRaw, Java's IntegerModel(preferences, "UIFontSizeRaw", 5, 25)): the
///   interface's font size in points, 5 to 25, stored at once (UiPreferences::setFontSize()),
///   applied at the next start (ApplicationTheme::applyStoredPreferences()). Unset, it shows the
///   default font size the page was given: the application font's (applicationFontSize(), which
///   is the platform's unless the start applied a stored size; OpenRocket's is its look and
///   feel's default font, which applying a stored size sets too).
/// - the restart notice (lblRestartOR), in DARK_ERROR (by key: it follows a palette change), "You
///   must restart QtRocket for the UI changes to take effect." while the scale or the font size
///   differs from the value the page opened with (needsRestart()); empty otherwise;
/// - the preview (previewPanel, UIPreviewPanel) of the chosen font size: the font the next start
///   applies (UiPreferences::appliedFontSize(): at least 8 points), shown at once, from when the
///   page is made; the application font is not changed.
/// Each label's tooltip is its field's too ("UI Scale:", "Font Size:"). The page stores nothing
/// until the user changes a field (OpenRocket's getters store the defaults they read).
///
/// Lifetime: @p preferences and @p themeController (null: a choice of theme is stored, applied by
/// nobody) must outlive the page; the fields' bindings and their selection of the preferences are
/// kept by @p scope, which the dialog commits before Apply and OK and releases when it closes.
///
/// Deviations from OpenRocket:
/// - OpenRocket's "Font Style:" and "Character Spacing:" rows are left out (the user's decision
///   U-M5-4: the platform's fonts may lack the weights of OpenRocket's bundled Inter font, and the
///   spacing is FlatLaf's tracking), so its bugs 97 (their tooltips' wrong defaults) and 98 (the
///   spacing never shows the restart notice) do not apply.
/// - The themes are QtRocket's (U-M5-2): "Auto (detect)" is the default (OpenRocket's is "Light
///   (default)", hence QtRocket's "Light"), and OpenRocket's "Dark, high-contrast" is not offered.
/// - The preview and the restart notice take the font size as the next start applies it,
///   without the UI scale: OpenRocket's preview font and its notice's comparison use the stored
///   size times the scale (getUIFontSize()), as its scale multiplies the font size; QtRocket's
///   scale (QT_SCALE_FACTOR) scales the text with everything else. So changing the scale alone
///   leaves the preview as it is.
/// - The default font size is the application font's (above); OpenRocket's is FlatLaf's.
class UIPreferencesPanel final : public QWidget
{
    Q_OBJECT

public:
    using Theme = ThemeController::Theme;

    /// MigLayout's paragraph gap ("gapright para").
    static constexpr int kParagraphGap = 12;
    /// MigLayout's related gap (between the rows).
    static constexpr int kRelatedGap = 6;
    /// The UI scale's step and decimals (Java: FixedPrecisionUnit("" + ZWSP, 0.05)).
    static constexpr double kUiScaleStep = 0.05;

    /// The page over @p preferences (see the class comment), with @p defaultFontSize (positive)
    /// as the font size an unset "Font Size" shows (the dialog's: applicationFontSize()).
    /// @throws BugError for a default font size that is not positive
    UIPreferencesPanel(Preferences& preferences, ThemeController* themeController,
                       BindingScope& scope, int defaultFontSize, QWidget* parent);
    ~UIPreferencesPanel() override;
    UIPreferencesPanel(const UIPreferencesPanel&)            = delete;
    UIPreferencesPanel& operator=(const UIPreferencesPanel&) = delete;
    UIPreferencesPanel(UIPreferencesPanel&&)                 = delete;
    UIPreferencesPanel& operator=(UIPreferencesPanel&&)      = delete;

    /// The text of @p theme in the theme box: "Auto (detect)", "Light" or "Dark".
    [[nodiscard]] static QString themeText(Theme theme);
    /// The themes in the theme box's order: sorted by their themeText() as OpenRocket's collator
    /// sorts (JavaCollator::compare()), "Auto (detect)", "Dark", "Light" in English.
    [[nodiscard]] static std::array<Theme, ThemeController::kAllThemes.size()> themesInOrder();
    /// The application font's point size now (QGuiApplication::font()), the default of an unset
    /// "Font Size"; GuiPreferenceKeys::kUiFontSizeFallback (12, OpenRocket's without a default
    /// font) for a font sized in pixels.
    [[nodiscard]] static int applicationFontSize();

    /// The theme the theme box shows.
    [[nodiscard]] Theme selectedTheme() const;
    /// The font size an unset "Font Size" shows (the constructor's).
    [[nodiscard]] int defaultFontSize() const noexcept { return m_defaultFontSize; }
    /// Whether the restart notice shows (Java's updateRestartLabel()): the stored UI scale
    /// (UiPreferences::uiScale()) differs from the one the page opened with, or the font size the
    /// next start applies (UiPreferences::appliedFontSize() of the shown size) differs from the
    /// one it applied when the page opened.
    [[nodiscard]] bool needsRestart() const;

    [[nodiscard]] QLabel&         themeLabel() const noexcept { return *m_themeLabel; }
    [[nodiscard]] QComboBox&      themesCombo() const noexcept { return *m_themesCombo; }
    [[nodiscard]] QLabel&         uiScaleLabel() const noexcept { return *m_uiScaleLabel; }
    [[nodiscard]] UnitSpinBox&    uiScaleSpinner() const noexcept { return *m_uiScaleSpinner; }
    [[nodiscard]] QLabel&         fontSizeLabel() const noexcept { return *m_fontSizeLabel; }
    [[nodiscard]] IntSpinBox&     fontSizeSpinner() const noexcept { return *m_fontSizeSpinner; }
    [[nodiscard]] StyledLabel&    restartLabel() const noexcept { return *m_restartLabel; }
    [[nodiscard]] UIPreviewPanel& previewPanel() const noexcept { return *m_previewPanel; }
    /// The fields' bindings (of the preferences: the scope's ObjectSelection).
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& uiScaleBinding() const noexcept
    {
        return m_uiScale;
    }
    [[nodiscard]] const std::shared_ptr<IntBinding>& fontSizeBinding() const noexcept
    {
        return m_fontSize;
    }

private:
    /// The theme box's choice of the item @p index (see the class comment).
    void chooseTheme(int index);
    /// The font size shown: the stored one, or the default.
    [[nodiscard]] int shownFontSize() const;
    /// Java's updatePreview(): the preview in the font the next start applies.
    void updatePreview();
    /// Java's updateRestartLabel().
    void updateRestartLabel();

    Preferences*     m_preferences;
    ThemeController* m_themeController;
    int              m_defaultFontSize;
    /// The scale and the applied font size when the page opened (Java: currentUIScale,
    /// currentFontSize).
    double                           m_openedUiScale;
    int                              m_openedFontSize;
    std::shared_ptr<ObjectSelection> m_selection;
    std::shared_ptr<DoubleBinding>   m_uiScale;
    std::shared_ptr<IntBinding>      m_fontSize;
    QLabel*                          m_themeLabel{nullptr};
    QComboBox*                       m_themesCombo{nullptr};
    QLabel*                          m_uiScaleLabel{nullptr};
    UnitSpinBox*                     m_uiScaleSpinner{nullptr};
    QLabel*                          m_fontSizeLabel{nullptr};
    IntSpinBox*                      m_fontSizeSpinner{nullptr};
    StyledLabel*                     m_restartLabel{nullptr};
    UIPreviewPanel*                  m_previewPanel{nullptr};
};

}  // namespace QtRocket::Gui
