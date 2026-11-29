#include "QtRocket/gui/widgets/DecalPreviewPopup.h"

#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLatin1Char>
#include <QLayout>
#include <QPalette>
#include <QPixmap>
#include <QPoint>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// Java: BorderLayout(8, 8) of the content and the empty border of 8 px inside its line border.
constexpr int kGap = 8;
/// Java: BorderLayout(4, 4) of the usage panel.
constexpr int kUsageGap = 4;
/// Java: usageArea.setRows(6).
constexpr int kUsageRows = 6;

/// @p parent, which must not be null (checked before QFrame takes it).
[[nodiscard]] QWidget* checkedParent(QWidget* parent)
{
    QTROCKET_ASSERT(parent != nullptr);
    return parent;
}

}  // namespace

DecalPreviewPopup::DecalPreviewPopup(QWidget* parent)
  : QFrame(checkedParent(parent), Qt::ToolTip),
    m_titleLabel(makeChild<QLabel>(this)),
    m_imageWrapper(makeChild<QWidget>(this)),
    m_imageLabel(makeChild<QLabel>(m_imageWrapper)),
    m_usagePanel(makeChild<QWidget>(this)),
    m_usageLabel(makeChild<QLabel>(m_usagePanel)),
    m_usageArea(makeChild<QLabel>(m_usagePanel))
{
    setObjectName(QStringLiteral("previewPopup"));
    setAttribute(Qt::WA_ShowWithoutActivating);
    setFocusPolicy(Qt::NoFocus);
    // Java: a line border of ToolTip.foreground around an empty border of 8 px, on
    // ToolTip.background. The roles follow a change of the palette; the labels, whose background
    // role is inherited, write in ToolTipText.
    setBackgroundRole(QPalette::ToolTipBase);
    setAutoFillBackground(true);
    setFrameShape(QFrame::Box);
    setFrameShadow(QFrame::Plain);
    setLineWidth(1);

    m_titleLabel->setObjectName(QStringLiteral("titleLabel"));
    m_titleLabel->setTextFormat(Qt::PlainText);

    m_imageWrapper->setObjectName(QStringLiteral("imageWrapper"));
    m_imageLabel->setObjectName(QStringLiteral("imageLabel"));
    m_imageLabel->setTextFormat(Qt::PlainText);
    m_imageLabel->setAlignment(Qt::AlignCenter);
    m_imageLabel->setMinimumSize(kImageSize, kImageSize);
    auto* wrapperLayout = makeChild<QVBoxLayout>(m_imageWrapper);
    wrapperLayout->setContentsMargins(0, 0, 0, 0);
    wrapperLayout->addWidget(m_imageLabel);

    m_usageLabel->setObjectName(QStringLiteral("usageLabel"));
    m_usageLabel->setTextFormat(Qt::PlainText);
    //: DecalModel.preview.usedBy
    m_usageLabel->setText(tr("Used by"));
    m_usageArea->setObjectName(QStringLiteral("usageArea"));
    m_usageArea->setTextFormat(Qt::PlainText);
    m_usageArea->setWordWrap(true);
    m_usageArea->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_usageArea->setFocusPolicy(Qt::NoFocus);
    auto* usageLayout = makeChild<QVBoxLayout>(m_usagePanel);
    usageLayout->setContentsMargins(0, 0, 0, 0);
    usageLayout->setSpacing(kUsageGap);
    usageLayout->addWidget(m_usageLabel);
    usageLayout->addWidget(m_usageArea, 1);

    // Java's BorderLayout: the title NORTH, the picture WEST, the uses in the CENTER.
    auto* content = makeChild<QGridLayout>(this);
    content->setContentsMargins(kGap, kGap, kGap, kGap);
    content->setHorizontalSpacing(kGap);
    content->setVerticalSpacing(kGap);
    content->addWidget(m_titleLabel, 0, 0, 1, 2);
    content->addWidget(m_imageWrapper, 1, 0);
    content->addWidget(m_usagePanel, 1, 1);
    content->setColumnStretch(1, 1);
    content->setRowStretch(1, 1);
    content->setSizeConstraint(QLayout::SetFixedSize);
}

DecalPreviewPopup::~DecalPreviewPopup() = default;

void DecalPreviewPopup::showAt(const QPoint&                      globalPosition,
                               const DecalListModel::PreviewData& preview)
{
    // Java hides its popup and makes a new one at the position; a shown window is moved here.
    setContent(preview);
    // Laid out before it shows: a window shown with a layout yet to be activated makes the
    // offscreen platform warn, and its size is what it shows.
    layout()->activate();
    resize(sizeHint());
    move(globalPosition);
    if (!isVisible())
    {
        show();
    }
}

void DecalPreviewPopup::hidePopup()
{
    if (isVisible())
    {
        hide();
    }
}

void DecalPreviewPopup::setContent(const DecalListModel::PreviewData& preview)
{
    QFont bold = font();
    bold.setBold(true);
    m_titleLabel->setFont(bold);
    m_titleLabel->setText(preview.title);
    m_usageArea->setMinimumHeight(QFontMetrics(m_usageArea->font()).lineSpacing() * kUsageRows);
    if (preview.placeholder)
    {
        m_usageLabel->setVisible(false);
        m_imageLabel->setPixmap(QPixmap());
        m_imageLabel->clear();
        m_imageWrapper->setVisible(false);
        m_usageArea->setVisible(false);
        m_usageArea->clear();
        return;
    }

    m_imageWrapper->setVisible(true);
    m_usageLabel->setVisible(true);
    m_usageArea->setVisible(true);
    if (!preview.image.isNull())
    {
        m_imageLabel->setPixmap(QPixmap::fromImage(preview.image));
    }
    else
    {
        m_imageLabel->clear();
        //: DecalModel.preview.imageUnavailable
        m_imageLabel->setText(tr("Preview not available"));
    }
    if (preview.usage.isEmpty())
    {
        //: DecalModel.preview.none
        m_usageArea->setText(tr("Not used by any components"));
    }
    else
    {
        m_usageArea->setText(usageText(preview.usage));
    }
}

QString DecalPreviewPopup::usageText(const QStringList& usage)
{
    QString text;
    for (const QString& entry : usage)
    {
        if (!text.isEmpty())
        {
            text.append(QLatin1Char('\n'));
        }
        text.append(QStringLiteral("- ")).append(entry);
    }
    return text;
}

}  // namespace QtRocket::Gui
