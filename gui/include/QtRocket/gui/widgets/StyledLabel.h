#pragma once

#include <optional>

#include <QLabel>
#include <QObject>
#include <QString>
#include <Qt>

#include "QtRocket/gui/util/ThemeColors.h"

class QColor;
class QEvent;
class QWidget;

namespace QtRocket::Gui
{

/// A label whose font is the default font resized by a number of points and given a style
/// (OpenRocket's StyledLabel): new StyledLabel(text, -2) is OpenRocket's small text. Java's
/// constructors without a text are these with an empty one. The size is relative to the label's
/// font when the change is made.
///
/// The text colour (setFontColor()) is a colour fixed by the caller or one of OpenRocket's theme
/// colours by its ThemeColors key. A key's colour is that of the label's surroundings (its
/// parent's palette; the application's without a parent), resolved when it is set and again on
/// every palette change and reparenting, so that a label coloured when its dialog is made follows
/// a later change between the light and the dark palette (OpenRocket: each dialog's
/// UITheme.Theme.addUIThemeChangeListener(), which sets the colours again).
///
/// Deviations from OpenRocket: the constructor with an icon (an icon scaled by the size) is
/// not ported, as nothing in the GUI uses it; nor is checkPreferredSize(), a Swing work-around
/// that has no effect.
class StyledLabel : public QLabel
{
    Q_OBJECT

public:
    /// The font style (Font.PLAIN, BOLD, ITALIC, BOLD | ITALIC).
    enum class Style
    {
        PLAIN,
        BOLD,
        ITALIC,
        BOLD_ITALIC,
    };

    explicit StyledLabel(QWidget* parent);
    StyledLabel(const QString& text, QWidget* parent);
    StyledLabel(const QString& text, double size, QWidget* parent);
    StyledLabel(const QString& text, Style style, QWidget* parent);
    StyledLabel(const QString& text, double size, Style style, QWidget* parent);
    /// With the horizontal alignment @p alignment (Java's horizontalAlignment; the default is
    /// leading).
    StyledLabel(const QString& text, Qt::Alignment alignment, double size, Style style,
                QWidget* parent);

    /// Changes the font size by @p size points (positive or negative), relative to the current
    /// size (resizeFont()).
    void resizeFont(double size);

    /// Sets the font's style (setFontStyle()): PLAIN clears bold and italic.
    void setFontStyle(Style style);

    /// The text colour (setFontColor()), fixed: no theme colour follows the palette any more.
    void setFontColor(const QColor& color);

    /// The text colour of @p key (ThemeColors::color() of the surroundings' palette), now and
    /// after every palette change (see the class comment).
    void setFontColor(ThemeColors::Key key);

    /// The key of the text colour, if setFontColor(ThemeColors::Key) gave it; nullopt for none or
    /// a fixed colour.
    [[nodiscard]] std::optional<ThemeColors::Key> fontColorKey() const noexcept
    {
        return m_fontColorKey;
    }

protected:
    /// Resolves the key's colour again on a palette change or a new parent.
    void changeEvent(QEvent* event) override;

private:
    /// Sets the text colour of m_fontColorKey's colour (nothing without a key).
    void applyFontColorKey();

    std::optional<ThemeColors::Key> m_fontColorKey;
};

}  // namespace QtRocket::Gui
