#pragma once

#include <QByteArray>

namespace QtRocket::Gui
{

/// QT_SCALE_FACTOR while the program makes its QApplication (gui/main.cpp; the UI page's "UI
/// Scale", UiPreferences::uiScale(), the user's decision U-M5-4): the constructor sets the variable
/// to UiPreferences::scaleFactorVariable() of the scale over the value the environment has
/// already, Qt reads it once, while the QGuiApplication makes its screens (it keeps the factor for
/// the program's life: a later screen and every window are scaled by it too), and restore(),
/// right after the QApplication exists, puts the environment's own value back (unsets the variable
/// when the environment had none).
///
/// So no program QtRocket starts inherits QtRocket's scale: ExternalLauncher's programs (the decal
/// editor's command line, QProcess::startDetached()) and links (QDesktopServices::openUrl(), which
/// on Linux runs xdg-open, and what it opens, through QProcess) see the environment QtRocket was
/// started with, as OpenRocket's are: its scale is FlatLaf's flatlaf.uiScale, a system property of
/// the Java VM that no child process sees.
///
/// At the scale 1 nothing is set, and restore() has nothing to put back. One object per start;
/// not copyable.
class ScaleFactorEnvironment final
{
public:
    /// The variable, QT_SCALE_FACTOR.
    static constexpr const char* kVariable = "QT_SCALE_FACTOR";

    /// Sets QT_SCALE_FACTOR for the UI scale @p uiScale (UiPreferences::scaleFactorVariable() over
    /// the variable's value now: the scale times the factor the environment asks for already; left
    /// alone at the scale 1) and notes the value it had.
    explicit ScaleFactorEnvironment(double uiScale);
    /// restore(): a start that fails before the QApplication exists leaves the environment as it
    /// found it too.
    ~ScaleFactorEnvironment();
    ScaleFactorEnvironment(const ScaleFactorEnvironment&)            = delete;
    ScaleFactorEnvironment& operator=(const ScaleFactorEnvironment&) = delete;
    ScaleFactorEnvironment(ScaleFactorEnvironment&&)                 = delete;
    ScaleFactorEnvironment& operator=(ScaleFactorEnvironment&&)      = delete;

    /// Whether QT_SCALE_FACTOR holds QtRocket's factor now: the constructor set it and restore()
    /// has not put the environment's value back yet.
    [[nodiscard]] bool isApplied() const noexcept { return m_applied; }

    /// Puts QT_SCALE_FACTOR back as it was before the constructor: the environment's own value, or
    /// unset when it had none. Called once the QApplication exists (Qt has read the factor then);
    /// a second call, or one at the scale 1, does nothing.
    void restore();

private:
    /// Whether the variable was set before the constructor (an empty value included).
    bool m_wasSet;
    /// Its value then.
    QByteArray m_original;
    /// isApplied().
    bool m_applied = false;
};

}  // namespace QtRocket::Gui
