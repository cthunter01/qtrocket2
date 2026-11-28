#pragma once

#include <optional>

#include <QFont>
#include <QObject>
#include <QPalette>
#include <QPointer>
#include <QString>
#include <QStyle>
#include <Qt>

#include "QtRocket/gui/util/ThemeController.h"

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The application's UI theme (OpenRocket's UITheme.Themes' applyTheme() and postApplyTheme(),
/// as far as they change the look of the running application; the user's decisions U-M5-2 to
/// U-M5-4): the ThemeController of the application's services (ApplicationContext owns it), and
/// the only code that changes the process-wide look: the widget style, the application palette,
/// the application font and the colour scheme asked of the platform (util/ColorSchemeRequest).
///
/// It notes the start's look when it is made (the style object, the palette and whether it was
/// set explicitly, the font) and applies a theme so:
/// - AUTO, "Auto (detect)": the start's look. A colour scheme asked for is withdrawn, the start's
///   style object is put back (the same object, so its name and state are the start's exactly),
///   and so is the start's palette (an application palette that was not set explicitly is unset
///   again: QApplication::setPalette(QPalette()), so that it follows the platform's). Qt then
///   follows the platform's colour scheme by itself, also a later change of it: the platform's
///   palette changes, and what follows the palette with it (ThemeColors, the figure, the plots
///   through plot/PlotTheme's rule, the icons, StyledLabel's colours by key).
/// - LIGHT or DARK: first the platform is asked for the scheme (QStyleHints::setColorScheme(),
///   through ColorSchemeRequest). If QStyleHints::colorScheme() then is that scheme, the start's
///   style and palette are put back and kept when the platform's palette is light or dark as the
///   theme is (ThemeColors::theme()): look() PLATFORM. Otherwise (the offscreen platform, X11
///   without a platform theme, a style without a dark palette) the application switches to the
///   Fusion style (QStyleFactory, made once and kept while explicit themes follow each other)
///   with QtRocket's palette of the theme (util/ThemePalettes): look() FALLBACK. The start's
///   style object is kept meanwhile, for AUTO.
/// Applying the current theme again changes nothing. While an explicit theme is applied, a
/// change of the platform's colour scheme (QStyleHints::colorSchemeChanged()) decides between the
/// platform and the fallback again: the platform may have taken the request after the theme was
/// applied, or dropped it. The first decision is made at once, from QStyleHints::colorScheme()
/// right after the request: on a platform that reports a scheme it took only later, with its
/// window system's theme event (perhaps macOS, where Qt sets NSApp.appearance; not checked, as
/// the offscreen platform, X11 and the KDE platform theme refuse the request), the fallback shows
/// first and the platform's look replaces it when colorSchemeChanged() arrives, a turn of the
/// event loop later (a short flash of Fusion at the start or at the UI page's theme box; the
/// manual check on macOS and Windows tells). Deciding a turn later instead would show the
/// platform's look first wherever the request is refused, the usual case on Linux.
///
/// The start (ApplicationSession, before its first window) applies the stored theme and font
/// size (applyStoredPreferences()); the UI page applies the theme it shows at once (run 2), and
/// the preferences dialog's Cancel and "Reset all preferences" apply the theme the preferences
/// hold again (run 3, OpenRocket bugs 95 and 96): currentTheme() is the choice in force,
/// applyTheme(UiPreferences::theme(preferences)) the restore. Destroying it gives back the start's
/// look, font and colour scheme (AUTO), so that what comes after the application object's
/// session (the next test) finds the process as it was.
///
/// One at a time: the application has one. Another one made while this one shows an explicit
/// theme notes that look as its start's. GUI thread only.
///
/// Deviations from OpenRocket: OpenRocket's themes are FlatLaf looks and feels, its Auto asks the
/// platform once at start and picks "Dark, high-contrast" for a dark one; QtRocket keeps the
/// platform's style where the platform follows the request (on macOS, Windows 11, a desktop
/// whose platform theme takes colour scheme requests), its fallback is Fusion with QtRocket's
/// palettes (the user's decision U-M5-3), and Auto follows a later change of the platform's
/// scheme live (U-M5-2). The font size is the application font's point size, which a widget
/// with a font of its own keeps (Java's setGlobalFont() sets every UIManager font key), applied
/// only at the start, as OpenRocket says it is ("You must restart ...", the UI page).
class ApplicationTheme final : public QObject, public ThemeController
{
    Q_OBJECT

public:
    /// How the theme in force looks.
    enum class Look
    {
        /// The start's style and palette (AUTO).
        START,
        /// The start's style with the platform's palette of the requested scheme.
        PLATFORM,
        /// Fusion with a ThemePalettes palette.
        FALLBACK,
    };

    /// Notes the running QApplication's look as the start's (see the class comment) and follows
    /// the platform's colour scheme from now on. Needs the QApplication.
    explicit ApplicationTheme(QObject* parent = nullptr);
    /// Gives back the start's look, font and colour scheme (applyTheme(AUTO), applyFontSize()).
    ~ApplicationTheme() override;
    ApplicationTheme(const ApplicationTheme&)            = delete;
    ApplicationTheme& operator=(const ApplicationTheme&) = delete;
    ApplicationTheme(ApplicationTheme&&)                 = delete;
    ApplicationTheme& operator=(ApplicationTheme&&)      = delete;

    /// Applies @p theme to the whole application at once (see the class comment).
    void applyTheme(Theme theme) override;
    /// The theme applied last; AUTO before the first.
    [[nodiscard]] Theme currentTheme() const override { return m_theme; }
    /// How currentTheme() looks.
    [[nodiscard]] Look look() const noexcept { return m_look; }

    /// The start (ApplicationSession, before its first window; OpenRocket's postApplyTheme()):
    /// the theme stored in @p preferences (UiPreferences::theme()), then its font size
    /// (UiPreferences::storedFontSize(), as UiPreferences::appliedFontSize(): no font when none is
    /// stored).
    void applyStoredPreferences(const Preferences& preferences);
    /// Sets the application font to the start's with the point size @p pointSize (positive);
    /// nullopt gives back the start's font.
    /// @throws BugError for a size that is not positive
    void applyFontSize(std::optional<int> pointSize);
    /// The point size applyFontSize() set, nullopt while the font is the start's.
    [[nodiscard]] std::optional<int> fontSize() const noexcept { return m_fontSize; }

    /// What a change of the platform's colour scheme does (QStyleHints::colorSchemeChanged() is
    /// connected to it): under an explicit theme whose look no longer matches the platform's
    /// scheme (PLATFORM while the scheme is no longer the requested one, FALLBACK while it is), the
    /// theme is applied anew; otherwise nothing. Public for the tests, as the offscreen platform
    /// never changes its scheme.
    void platformColorSchemeChanged();

private:
    /// Applies m_theme (applyTheme()'s work, also for platformColorSchemeChanged()).
    void applyCurrentTheme();
    /// Asks the platform for @p scheme (Unknown: withdraws the request), unless it is the one
    /// asked for already.
    static void requestColorScheme(Qt::ColorScheme scheme);
    /// Puts the start's style and palette back where the fallback replaced them.
    void restoreStartLook();
    /// Shows @p theme (LIGHT or DARK) as the fallback: Fusion and its ThemePalettes palette.
    void showFallback(Theme theme);

    Theme m_theme = Theme::AUTO;
    Look  m_look  = Look::START;
    /// Whether applyCurrentTheme() runs (a colour scheme change it causes is not acted on).
    bool m_applying = false;
    /// The start's style (kept as a child of this object while the fallback shows Fusion) and
    /// its name (for a start style destroyed by someone else meanwhile).
    QPointer<QStyle> m_startStyle;
    QString          m_startStyleName;
    /// The Fusion style of the fallback, while it is the application's.
    QPointer<QStyle> m_fallbackStyle;
    /// The start's palette and whether it was set explicitly (Qt::AA_SetPalette).
    QPalette m_startPalette;
    bool     m_startPaletteExplicit = false;
    /// Whether the application palette is a ThemePalettes one.
    bool m_paletteReplaced = false;
    /// The start's font, and the size applyFontSize() set.
    QFont              m_startFont;
    std::optional<int> m_fontSize;
};

}  // namespace QtRocket::Gui
