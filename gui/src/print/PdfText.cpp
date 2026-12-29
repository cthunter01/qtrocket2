#include "QtRocket/gui/print/PdfText.h"

#include <cmath>

#include <QChar>
#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QString>
#include <Qt>
#include <QtMath>

#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PrintItem.h"

namespace QtRocket::Gui
{

namespace
{

/// The miter limit of a PDF graphics state nobody changed.
constexpr double kPdfMiterLimit = 10.0;

/// The characters of @p text that are drawn: without its control characters below U+0020, and with
/// a hyphen for each soft hyphen.
[[nodiscard]] QString drawnCharacters(QString text)
{
    constexpr char16_t kFirstPrintedCharacter = 0x20;
    text.removeIf([](QChar character) { return character.unicode() < kFirstPrintedCharacter; });
    return text.replace(QChar(QChar::SoftHyphen), QChar(u'-'));
}

/// The outlines of @p text in @p font, its baseline starting at the origin, each letter where
/// QPainter::drawText() draws it when the text runs from left to right. addText() has no
/// direction to set: it lets a text whose first letter is of a right-to-left script run from
/// right to left, which the left-to-right mark, a character without a shape, prevents.
[[nodiscard]] QPainterPath outlinesOf(const QString& text, const QFont& font)
{
    constexpr QChar kLeftToRightMark(0x200E);
    QPainterPath    outlines;
    outlines.addText(QPointF(0, 0), font, text.isRightToLeft() ? kLeftToRightMark + text : text);
    return outlines;
}

}  // namespace

void PdfText::draw(QPainter& painter, QPointF baselineStart, double rotation, const QString& text,
                   const Style& style) const
{
    const auto    size  = static_cast<double>(style.size);
    const QString shown = drawnCharacters(text);
    if (shown.isEmpty() || !std::isfinite(size) || size <= 0 || !std::isfinite(rotation) ||
        !std::isfinite(baselineStart.x()) || !std::isfinite(baselineStart.y()))
    {
        return;
    }
    const double scale = size / PdfFonts::kEmPixels;
    const QFont  font  = m_fonts->font(style.face);

    painter.save();
    painter.translate(baselineStart);
    painter.rotate(qRadiansToDegrees(rotation));
    painter.scale(scale, scale);
    painter.setLayoutDirection(Qt::LeftToRight);
    painter.setFont(font);
    painter.setPen(style.color);
    painter.drawText(QPointF(0, 0), shown);
    if (style.bold)
    {
        const auto width = static_cast<double>(PrintItem::reportBoldStrokeWidth(style.size));
        QPen       pen(style.color, width / scale, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
        pen.setMiterLimit(kPdfMiterLimit);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(outlinesOf(shown, font));
    }
    painter.restore();
}

float PdfText::width(const QString& text, const Style& style) const
{
    return m_fonts->textWidth(style.face, QtStrings::toUtf8(text), style.size);
}

}  // namespace QtRocket::Gui
