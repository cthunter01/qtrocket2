#include "QtRocket/gui/figure3d/View3DFailurePanel.h"

#include <QColor>
#include <QFont>
#include <QLabel>
#include <QPalette>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/util/MakeChild.h"

namespace QtRocket::Gui
{

namespace
{

/// @p font bold and View3DFailurePanel::kTitleFontIncrease points larger (or as many pixels, for a
/// font sized in pixels): font.deriveFont(Font.BOLD, font.getSize2D() + 2.0f).
[[nodiscard]] QFont titleFont(QFont font)
{
    font.setBold(true);
    if (font.pointSizeF() > 0)
    {
        font.setPointSizeF(font.pointSizeF() + View3DFailurePanel::kTitleFontIncrease);
    }
    else if (font.pixelSize() > 0)
    {
        font.setPixelSize(font.pixelSize() +
                          static_cast<int>(View3DFailurePanel::kTitleFontIncrease));
    }
    return font;
}

}  // namespace

View3DFailurePanel::View3DFailurePanel(QWidget* parent)
  : QWidget(parent),
    m_title(makeChild<QLabel>(this, titleText())),
    m_detail(makeChild<QLabel>(this, detailText({})))
{
    setObjectName(QStringLiteral("glFailurePanel"));
    m_title->setObjectName(QStringLiteral("title"));
    m_title->setAlignment(Qt::AlignCenter);
    m_title->setFont(titleFont(m_title->font()));
    m_detail->setObjectName(QStringLiteral("detail"));
    m_detail->setAlignment(Qt::AlignCenter);
    m_detail->setWordWrap(true);

    // GridBagLayout: the two lines one above the other, filling the width less 16 pixels a side,
    // the block centred vertically (the weights of its rows are 0); 8 pixels below the title.
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(kSideInset, 0, kSideInset, 0);
    layout->setSpacing(0);
    layout->addStretch(1);
    layout->addWidget(m_title);
    layout->addSpacing(kTitleGap);
    layout->addWidget(m_detail);
    layout->addStretch(1);
}

QString View3DFailurePanel::titleText()
{
    //: RocketFigure3d.glInitFailed.title
    return tr("3D view unavailable");
}

QString View3DFailurePanel::detailText(const QString& reason)
{
    // The first sentence of RocketFigure3d.glInitFailed.detail (U-M6-7); its second, "Check the
    // debug log for details.", sends the user to a log QtRocket does not keep: the reason follows
    // instead.
    //: RocketFigure3d.glInitFailed.detail
    QString text = tr("The OpenGL context could not be initialized.");
    if (!reason.isEmpty())
    {
        text += QStringLiteral(" ") + reason;
    }
    return text;
}

void View3DFailurePanel::setReason(const QString& reason)
{
    m_reason = reason;
    m_detail->setText(detailText(reason));
}

void View3DFailurePanel::setBackgroundColor(const QColor& color)
{
    if (!color.isValid())
    {
        setAutoFillBackground(false);
        setPalette(QPalette());
        return;
    }
    QPalette background = palette();
    if (background.color(QPalette::Window) == color && autoFillBackground())
    {
        return;
    }
    background.setColor(QPalette::Window, color);
    setPalette(background);
    setAutoFillBackground(true);
}

}  // namespace QtRocket::Gui
