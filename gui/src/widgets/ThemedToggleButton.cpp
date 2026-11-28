#include "QtRocket/gui/widgets/ThemedToggleButton.h"

#include <utility>

#include <QIcon>
#include <QIconEngine>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QRect>
#include <QSize>
#include <QString>
#include <QWidget>
#include <Qt>
#include <QtTypes>

#include "QtRocket/gui/util/MakeChild.h"

namespace QtRocket::Gui
{

namespace
{

/// The icon of a ThemedToggleButton: the coloured icon in the On state, its QIcon::Disabled
/// version in the Off state (and in the Disabled mode of both).
class ToggleIconEngine final : public QIconEngine
{
public:
    explicit ToggleIconEngine(QIcon colored) : m_colored(std::move(colored)) { }

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override
    {
        m_colored.paint(painter, rect, Qt::AlignCenter, shownMode(mode, state), state);
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    // Qt hands the logical size and the device pixel ratio (QIcon::pixmap(size, ratio) asks the
    // coloured icon's engine the same).
    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state,
                         qreal scale) override
    {
        return m_colored.pixmap(size, scale, shownMode(mode, state), state);
    }

    QSize actualSize(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        return m_colored.actualSize(size, shownMode(mode, state), state);
    }

    [[nodiscard]] QIconEngine* clone() const override
    {
        return makeQtOwned<ToggleIconEngine>(m_colored);
    }

    [[nodiscard]] QString key() const override { return QStringLiteral("QtRocketToggleIcon"); }

    bool isNull() override { return m_colored.isNull(); }

private:
    /// The mode of the coloured icon shown for @p mode in @p state: greyed while unselected.
    [[nodiscard]] static QIcon::Mode shownMode(QIcon::Mode mode, QIcon::State state) noexcept
    {
        return state == QIcon::Off ? QIcon::Disabled : mode;
    }

    QIcon m_colored;
};

}  // namespace

ThemedToggleButton::ThemedToggleButton(QWidget* parent) : QPushButton(parent)
{
    setCheckable(true);
}

ThemedToggleButton::ThemedToggleButton(const QString& text, QWidget* parent)
  : QPushButton(text, parent)
{
    setCheckable(true);
}

ThemedToggleButton::ThemedToggleButton(const QString& text, const QIcon& coloredIcon,
                                       QWidget* parent)
  : ThemedToggleButton(text, parent)
{
    setSelectedIcon(coloredIcon);
}

ThemedToggleButton::ThemedToggleButton(const QIcon& coloredIcon, QWidget* parent)
  : ThemedToggleButton(parent)
{
    setSelectedIcon(coloredIcon);
}

ThemedToggleButton::~ThemedToggleButton() = default;

void ThemedToggleButton::setSelectedIcon(const QIcon& coloredIcon)
{
    m_selectedIcon = coloredIcon;
    setIcon(toggleIcon(coloredIcon));
}

QIcon ThemedToggleButton::toggleIcon(const QIcon& coloredIcon)
{
    if (coloredIcon.isNull())
    {
        return {};
    }
    return QIcon(makeQtOwned<ToggleIconEngine>(coloredIcon));
}

}  // namespace QtRocket::Gui
