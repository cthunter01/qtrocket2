#pragma once

#include <QIcon>
#include <QObject>
#include <QPushButton>
#include <QString>

class QWidget;

namespace QtRocket::Gui
{

/// A toggle button whose icon is shown in full colour while it is selected and greyed out while it
/// is not (OpenRocket's ThemedToggleButton, swing gui/widgets/ThemedToggleButton.java: a
/// JToggleButton whose setSelectedIcon() also makes the look and feel's disabled version of the
/// icon its unselected icon). The design view's ribbon has two (Milestone 5): "Calipers" with the
/// ruler and "Snap" with the magnet.
///
/// A checkable QPushButton (JToggleButton: a button that stays pressed while selected) with a
/// text and an icon. setSelectedIcon() gives it an icon of two states: QIcon::On, the selected
/// state, is the coloured icon as it is; QIcon::Off, the unselected one, is the coloured icon's
/// QIcon::Disabled version (the application style's greyed pixmap, QStyle::generatedIconPixmap(),
/// as Java takes LookAndFeel.getDisabledIcon()). The icon of a disabled button is the
/// QIcon::Disabled version in both states (Java derives the disabled icons from these two the same
/// way).
///
/// Deviations from OpenRocket:
/// - The greyed icon is drawn from the coloured one each time it is painted (an icon engine over
///   it), so it follows a change of the style or the palette; Java makes it once, in
///   setSelectedIcon().
/// - A plain QAbstractButton::setIcon() after setSelectedIcon() replaces the icon of both states,
///   so that the selected state shows it too and selectedIcon() names an icon no state shows any
///   more; Java's setIcon() replaces the unselected icon alone and keeps the selected one. No
///   caller does this: OpenRocket's two buttons (RocketPanel.java:938, 2494) take their icon in
///   the constructor and never set another.
class ThemedToggleButton final : public QPushButton
{
    Q_OBJECT

public:
    /// A button without text or icon (ThemedToggleButton()).
    explicit ThemedToggleButton(QWidget* parent);
    /// A button showing @p text (ThemedToggleButton(String)).
    ThemedToggleButton(const QString& text, QWidget* parent);
    /// A button showing @p text and @p coloredIcon, greyed while unselected
    /// (ThemedToggleButton(String, Icon)).
    ThemedToggleButton(const QString& text, const QIcon& coloredIcon, QWidget* parent);
    /// A button showing @p coloredIcon, greyed while unselected (ThemedToggleButton(Icon)).
    ThemedToggleButton(const QIcon& coloredIcon, QWidget* parent);

    ~ThemedToggleButton() override;
    ThemedToggleButton(const ThemedToggleButton&)            = delete;
    ThemedToggleButton& operator=(const ThemedToggleButton&) = delete;
    ThemedToggleButton(ThemedToggleButton&&)                 = delete;
    ThemedToggleButton& operator=(ThemedToggleButton&&)      = delete;

    /// Shows @p coloredIcon while the button is selected and its greyed version while it is not
    /// (setSelectedIcon(), see the class comment).
    void setSelectedIcon(const QIcon& coloredIcon);

    /// The icon given to setSelectedIcon(); null when none was given.
    [[nodiscard]] const QIcon& selectedIcon() const noexcept { return m_selectedIcon; }

    /// The icon of the two states (QIcon::On: @p coloredIcon; QIcon::Off: its QIcon::Disabled
    /// version) that setSelectedIcon() gives the button.
    [[nodiscard]] static QIcon toggleIcon(const QIcon& coloredIcon);

private:
    QIcon m_selectedIcon;
};

}  // namespace QtRocket::Gui
