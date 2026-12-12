#include "QtRocket/gui/widgets/RichTextHeaderView.h"

#include <algorithm>
#include <cmath>

#include <QAbstractItemModel>
#include <QAbstractTextDocumentLayout>
#include <QFont>
#include <QFontMetrics>
#include <QHeaderView>
#include <QPainter>
#include <QPalette>
#include <QPoint>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QStyle>
#include <QStyleOptionHeader>
#include <QTextDocument>
#include <QVariant>
#include <QWidget>
#include <Qt>

namespace QtRocket::Gui
{

namespace
{

/// The prefix of an HTML text (Swing's BasicHTML: "<html>", ignoring case).
[[nodiscard]] QString htmlPrefix()
{
    return QStringLiteral("<html>");
}

/// The whole pixels @p size takes.
[[nodiscard]] QSize ceiled(const QSizeF& size)
{
    return {static_cast<int>(std::ceil(size.width())), static_cast<int>(std::ceil(size.height()))};
}

}  // namespace

RichTextHeaderView::RichTextHeaderView(Qt::Orientation orientation, QWidget* parent)
  : QHeaderView(orientation, parent)
{
}

RichTextHeaderView::~RichTextHeaderView() = default;

bool RichTextHeaderView::isRichText(const QString& text)
{
    return text.startsWith(htmlPrefix(), Qt::CaseInsensitive);
}

QString RichTextHeaderView::shownText(const QString& text)
{
    if (!isRichText(text))
    {
        return text;
    }
    QTextDocument document;
    document.setHtml(text);
    return document.toPlainText();
}

QString RichTextHeaderView::sectionText(int logicalIndex) const
{
    const QAbstractItemModel* const itemModel = model();
    if (itemModel == nullptr)
    {
        return {};
    }
    return itemModel->headerData(logicalIndex, orientation(), Qt::DisplayRole).toString();
}

void RichTextHeaderView::layOut(QTextDocument& document, const QString& text, const QFont& font)
{
    document.setDocumentMargin(0);
    document.setDefaultFont(font);
    document.setHtml(text);
}

void RichTextHeaderView::paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const
{
    const QString text = sectionText(logicalIndex);
    if (!rect.isValid() || !isRichText(text))
    {
        QHeaderView::paintSection(painter, rect, logicalIndex);
        return;
    }

    // The style's section without its label (QHeaderView::paintSection() with no text) ...
    QStyleOptionHeader option;
    initStyleOption(&option);
    initStyleOptionForIndex(&option, logicalIndex);
    option.rect = rect;
    option.text.clear();
    const QPoint brushOrigin = painter->brushOrigin();
    painter->setBrushOrigin(rect.topLeft());
    style()->drawControl(QStyle::CE_Header, &option, painter, this);
    painter->setBrushOrigin(brushOrigin);

    // ... and the text laid out in the label's place, aligned as the style aligns a label.
    QTextDocument document;
    layOut(document, text, font());
    const QRect label = style()->subElementRect(QStyle::SE_HeaderLabel, &option, this);
    const QSize size  = ceiled(document.size());
    const QRect place = QStyle::alignedRect(layoutDirection(), option.textAlignment,
                                            size.boundedTo(label.size()), label);
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette = option.palette;
    context.palette.setColor(QPalette::Text, option.palette.color(QPalette::ButtonText));
    context.clip = QRectF(0, 0, place.width(), place.height());
    painter->save();
    painter->translate(place.topLeft());
    painter->setClipRect(context.clip, Qt::IntersectClip);
    document.documentLayout()->draw(painter, context);
    painter->restore();
}

QSize RichTextHeaderView::sectionSizeFromContents(int logicalIndex) const
{
    const QString text = sectionText(logicalIndex);
    if (!isRichText(text))
    {
        return QHeaderView::sectionSizeFromContents(logicalIndex);
    }
    // The style's size of the section for the text without its tags, then the difference the
    // laid-out text makes, both in the font QHeaderView::sectionSizeFromContents() measures with:
    // the model's or the header's, in bold, with the sort indicator's room while indicators show.
    QStyleOptionHeader option;
    initStyleOption(&option);
    initStyleOptionForIndex(&option, logicalIndex);
    const QVariant fontData = model()->headerData(logicalIndex, orientation(), Qt::FontRole);
    QFont          measuringFont =
        fontData.isValid() && fontData.canConvert<QFont>() ? fontData.value<QFont>() : font();
    measuringFont.setBold(true);
    option.fontMetrics = QFontMetrics(measuringFont);
    option.sortIndicator =
        isSortIndicatorShown() ? QStyleOptionHeader::SortDown : QStyleOptionHeader::None;
    QTextDocument document;
    layOut(document, text, measuringFont);
    option.text       = document.toPlainText();
    QSize       size  = style()->sizeFromContents(QStyle::CT_HeaderSection, &option, QSize(), this);
    const QSize plain = option.fontMetrics.size(Qt::TextSingleLine, option.text);
    const QSize rich  = ceiled(document.size());
    size.rwidth() += std::max(0, rich.width() - plain.width());
    size.rheight() += std::max(0, rich.height() - plain.height());
    return size;
}

}  // namespace QtRocket::Gui
