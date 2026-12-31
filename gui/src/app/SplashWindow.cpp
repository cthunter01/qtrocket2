#include "QtRocket/gui/app/SplashWindow.h"

#include <algorithm>
#include <utility>

#include <QCloseEvent>
#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QIcon>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QRgb>
#include <QScreen>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/Icons.h"

namespace QtRocket::Gui
{

namespace
{

// The colours: light text on a night sky.
constexpr QRgb kSkyTop    = 0xFF0E1B33;
constexpr QRgb kSkyBottom = 0xFF2A4A78;
constexpr QRgb kFrame     = 0xFF6C89B4;
constexpr QRgb kNameColor = 0xFFFFFFFF;
constexpr QRgb kTextColor = 0xFFD3DEEF;

// Where everything lies in a picture of SplashWindow::kSize, and the fonts' sizes.
constexpr QRect  kIconArea{36, 56, 128, 128};
constexpr QRectF kNameArea{192, 66, 256, 54};
constexpr QRectF kVersionArea{192, 124, 256, 24};
constexpr QRectF kCopyrightArea{192, 150, 256, 22};
constexpr int    kNameSize    = 42;
constexpr int    kVersionSize = 16;
constexpr int    kTextSize    = 13;

/// Draws the one line @p text in @p area with @p font, in a smaller size where it would not fit
/// (the fonts differ between the systems).
void drawLine(QPainter& painter, const QRectF& area, QFont font, QRgb color, const QString& text)
{
    const double width = QFontMetricsF(font, painter.device()).horizontalAdvance(text);
    if (width > area.width())
    {
        font.setPixelSize(std::max(1, static_cast<int>(font.pixelSize() * area.width() / width)));
    }
    painter.setFont(font);
    painter.setPen(QColor::fromRgb(color));
    painter.drawText(area, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, text);
}

/// The key of a press that @p event belongs to the desktop or to a shortcut.
[[nodiscard]] bool isForSomethingElse(const QKeyEvent& event)
{
    switch (event.key())
    {
        case Qt::Key_Shift:
        case Qt::Key_Control:
        case Qt::Key_Meta:
        case Qt::Key_Alt:
        case Qt::Key_AltGr:
        case Qt::Key_Super_L:
        case Qt::Key_Super_R:
        case Qt::Key_Hyper_L:
        case Qt::Key_Hyper_R:
        case Qt::Key_CapsLock:
        case Qt::Key_NumLock:
        case Qt::Key_ScrollLock:
            return true;
        default:
            return event.modifiers().testAnyFlags(Qt::ControlModifier | Qt::AltModifier |
                                                  Qt::MetaModifier);
    }
}

}  // namespace

SplashWindow::SplashWindow() : QWidget(nullptr, Qt::Dialog | Qt::FramelessWindowHint)
{
    setObjectName(QStringLiteral("splashWindow"));
    // For the task bar, where the desktop shows the window there.
    setWindowTitle(BuildInfo::applicationName());
    setAccessibleName(BuildInfo::versionText());
    // QtRocket's own text.
    setAccessibleDescription(
        tr("%1 is starting. Press a key to go on at once.").arg(BuildInfo::applicationName()));
    // paintEvent() covers every pixel.
    setAttribute(Qt::WA_OpaquePaintEvent);
    setFixedSize(kSize);
    if (const QScreen* const screen = QGuiApplication::primaryScreen(); screen != nullptr)
    {
        QRect place(QPoint(), kSize);
        place.moveCenter(screen->availableGeometry().center());
        move(place.topLeft());
    }
}

void SplashWindow::paintEvent(QPaintEvent* /*event*/)
{
    {
        QPainter painter(this);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing |
                               QPainter::SmoothPixmapTransform);
        QLinearGradient sky(QPointF(0, 0), QPointF(0, height()));
        sky.setColorAt(0, QColor::fromRgb(kSkyTop));
        sky.setColorAt(1, QColor::fromRgb(kSkyBottom));
        painter.fillRect(rect(), sky);
        painter.setPen(QPen(QColor::fromRgb(kFrame), 1));
        painter.drawRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5));

        // In the middle, should the desktop have given the window another size.
        QRect picture(QPoint(), kSize);
        picture.moveCenter(rect().center());
        painter.translate(picture.topLeft());
        Icons::windowIcon().paint(&painter, kIconArea);
        QFont font = this->font();
        font.setPixelSize(kNameSize);
        font.setBold(true);
        drawLine(painter, kNameArea, font, kNameColor, BuildInfo::applicationName());
        font.setBold(false);
        font.setPixelSize(kVersionSize);
        drawLine(painter, kVersionArea, font, kTextColor,
                 //: AboutDialog.lbl.version
                 tr("Version").trimmed() + QStringLiteral(" ") + BuildInfo::applicationVersion());
        font.setPixelSize(kTextSize);
        drawLine(painter, kCopyrightArea, font, kTextColor, BuildInfo::copyrightText());
    }
    if (!std::exchange(m_painted, true))
    {
        Q_EMIT painted();
    }
}

void SplashWindow::mousePressEvent(QMouseEvent* event)
{
    event->accept();
    Q_EMIT dismissed();
}

void SplashWindow::keyPressEvent(QKeyEvent* event)
{
    event->accept();
    if (event->keyCombination() == (Qt::ControlModifier | Qt::Key_Q))
    {
        Q_EMIT quitRequested();
    }
    else if (!event->isAutoRepeat() && !isForSomethingElse(*event))
    {
        Q_EMIT dismissed();
    }
}

void SplashWindow::closeEvent(QCloseEvent* event)
{
    event->accept();
    Q_EMIT quitRequested();
}

}  // namespace QtRocket::Gui
