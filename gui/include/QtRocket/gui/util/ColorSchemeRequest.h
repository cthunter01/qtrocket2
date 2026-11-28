#pragma once

#include <Qt>

namespace QtRocket::Gui
{

/// The colour scheme QtRocket asked the platform for (QStyleHints::setColorScheme(), Qt 6.8),
/// which Qt does not tell back: QStyleHints::colorScheme() is the platform's scheme, which a
/// platform that ignores the request (the offscreen one, X11 without a platform theme) leaves
/// as it was. So every request goes through request(), which remembers it: the theme seam
/// (app/ApplicationTheme, behind util/ThemeController) asks through it, and the tests' fixture
/// (GuiTest) fails a test that leaves a request behind (requested() not Unknown).
///
/// Process-wide state of the GUI thread, as the request itself is.
class ColorSchemeRequest
{
public:
    ColorSchemeRequest() = delete;

    /// Asks the platform for @p scheme (QStyleHints::setColorScheme()); Qt::ColorScheme::Unknown
    /// withdraws the request (QStyleHints::unsetColorScheme(): the platform's own scheme). Needs
    /// the QGuiApplication.
    static void request(Qt::ColorScheme scheme);

    /// The scheme asked for last; Unknown when none was, or it was withdrawn.
    [[nodiscard]] static Qt::ColorScheme requested() noexcept;
};

}  // namespace QtRocket::Gui
