#include "QtRocket/gui/widgets/StyledLabel.h"

#include <algorithm>
#include <cmath>

#include <QColor>
#include <QEvent>
#include <QFont>
#include <QGuiApplication>
#include <QLabel>
#include <QPalette>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/util/ThemeColors.h"

namespace QtRocket::Gui
{

StyledLabel::StyledLabel(QWidget* parent) : QLabel(parent) { }

StyledLabel::StyledLabel(const QString& text, QWidget* parent) : QLabel(text, parent) { }

StyledLabel::StyledLabel(const QString& text, double size, QWidget* parent) : QLabel(text, parent)
{
    resizeFont(size);
}

StyledLabel::StyledLabel(const QString& text, Style style, QWidget* parent)
  : StyledLabel(text, 0.0, style, parent)
{
}

StyledLabel::StyledLabel(const QString& text, double size, Style style, QWidget* parent)
  : QLabel(text, parent)
{
    resizeFont(size);
    setFontStyle(style);
}

StyledLabel::StyledLabel(const QString& text, Qt::Alignment alignment, double size, Style style,
                         QWidget* parent)
  : StyledLabel(text, size, style, parent)
{
    setAlignment(alignment);
}

void StyledLabel::resizeFont(double size)
{
    if (size == 0.0)
    {
        // Java sets the same font again; leaving it alone keeps the label following its
        // parent's font.
        return;
    }
    QFont resized = font();
    if (resized.pointSizeF() > 0.0)
    {
        resized.setPointSizeF(std::max(1.0, resized.pointSizeF() + size));
    }
    else
    {
        // A font sized in pixels: as many pixels as points.
        resized.setPixelSize(
            std::max(1, resized.pixelSize() + static_cast<int>(std::lround(size))));
    }
    setFont(resized);
}

void StyledLabel::setFontStyle(Style style)
{
    QFont styled = font();
    styled.setBold(style == Style::BOLD || style == Style::BOLD_ITALIC);
    styled.setItalic(style == Style::ITALIC || style == Style::BOLD_ITALIC);
    setFont(styled);
}

void StyledLabel::setFontColor(const QColor& color)
{
    m_fontColorKey.reset();
    QPalette colored = palette();
    colored.setColor(QPalette::WindowText, color);
    setPalette(colored);
}

void StyledLabel::setFontColor(ThemeColors::Key key)
{
    m_fontColorKey = key;
    applyFontColorKey();
}

void StyledLabel::changeEvent(QEvent* event)
{
    QLabel::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::ParentChange)
    {
        applyFontColorKey();
    }
}

void StyledLabel::applyFontColorKey()
{
    if (!m_fontColorKey.has_value())
    {
        return;
    }
    // The surroundings' palette: the label's own has the key's colour as its window text, which
    // ThemeColors would read as the theme's text colour. Setting the same colour again changes
    // nothing and sends no further PaletteChange.
    const QWidget* surroundings = parentWidget();
    const QPalette theme =
        surroundings != nullptr ? surroundings->palette() : QGuiApplication::palette();
    QPalette colored = palette();
    colored.setColor(QPalette::WindowText, ThemeColors::color(*m_fontColorKey, theme));
    setPalette(colored);
}

}  // namespace QtRocket::Gui
