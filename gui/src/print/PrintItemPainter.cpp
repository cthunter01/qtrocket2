#include "QtRocket/gui/print/PrintItemPainter.h"

#include <cmath>
#include <span>
#include <vector>

#include <QList>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QString>
#include <QTransform>
#include <Qt>
#include <QtMath>
#include <QtTypes>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/FigureShape.h"
#include "QtRocket/gui/figure/RocketFigurePainter.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PdfText.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"

namespace QtRocket::Gui
{

namespace
{

[[nodiscard]] Qt::PenCapStyle capStyleOf(PrintStroke::Cap cap)
{
    switch (cap)
    {
        case PrintStroke::Cap::BUTT:
            return Qt::FlatCap;
        case PrintStroke::Cap::ROUND:
            return Qt::RoundCap;
        case PrintStroke::Cap::SQUARE:
            return Qt::SquareCap;
    }
    QTROCKET_UNREACHABLE();
}

[[nodiscard]] Qt::PenJoinStyle joinStyleOf(PrintStroke::Join join)
{
    switch (join)
    {
        case PrintStroke::Join::MITER:
            return Qt::SvgMiterJoin;
        case PrintStroke::Join::ROUND:
            return Qt::RoundJoin;
        case PrintStroke::Join::BEVEL:
            return Qt::BevelJoin;
    }
    QTROCKET_UNREACHABLE();
}

/// The dashes and gaps of @p stroke in units of @p unit points: an even number of them.
[[nodiscard]] QList<qreal> dashPatternOf(const PrintStroke& stroke, double unit)
{
    const std::vector<float>& lengths = stroke.getDashArray();
    QList<qreal>              pattern;
    // An odd array describes twice its length: the second time its dashes are gaps.
    const int rounds = lengths.size() % 2 == 0 ? 1 : 2;
    for (int round = 0; round < rounds; ++round)
    {
        for (const float length : lengths)
        {
            pattern.append(static_cast<double>(length) / unit);
        }
    }
    return pattern;
}

/// FontMetrics.stringWidth(): @p width rounded to an int as FontDesignMetrics rounds it,
/// (int) (0.5 + width).
[[nodiscard]] double javaStringWidth(float width)
{
    return std::floor(static_cast<double>(width) + 0.5);
}

/// FontMetrics.getHeight() / 2 of @p face at @p size points: the ascent and the descent rounded up
/// to ints, their sum halved as an int.
[[nodiscard]] int javaHalfLineHeight(const PdfFonts& fonts, PdfFonts::Face face, double size)
{
    const int ascent  = static_cast<int>(std::ceil(fonts.ascent(face) * size));
    const int descent = static_cast<int>(std::ceil(fonts.descent(face) * size));
    return (ascent + descent) / 2;
}

}  // namespace

PrintItemPainter::PrintItemPainter(const PdfFonts& fonts) noexcept : m_fonts(&fonts), m_text(fonts)
{
}

bool PrintItemPainter::draws(PrintItem::Kind kind) noexcept
{
    return kind == PrintItem::Kind::STROKE || kind == PrintItem::Kind::FILL ||
           kind == PrintItem::Kind::TEXT;
}

void PrintItemPainter::paint(QPainter& painter, const PrintItem& item) const
{
    if (!draws(item.kind()))
    {
        bug("PrintItemPainter draws no figure, chart or icon");
    }
    if (item.kind() == PrintItem::Kind::TEXT)
    {
        paintText(painter, item);
        return;
    }
    const QPainterPath path = pathOf(item.path());
    if (path.isEmpty())
    {
        return;
    }
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (item.kind() == PrintItem::Kind::STROKE)
    {
        painter.setPen(penOf(item.stroke(), item.color()));
        painter.setBrush(Qt::NoBrush);
    }
    else
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(ColorConversion::toQColor(item.color()));
    }
    painter.drawPath(path);
    painter.restore();
}

void PrintItemPainter::paint(QPainter& painter, std::span<const PrintItem> items) const
{
    for (const PrintItem& item : items)
    {
        paint(painter, item);
    }
}

QPainterPath PrintItemPainter::pathOf(const FigurePath& path)
{
    return RocketFigurePainter::devicePath(FigureShape(path), QTransform())
        .value_or(QPainterPath());
}

QPen PrintItemPainter::penOf(const PrintStroke& stroke, const Color& color)
{
    const auto width = static_cast<double>(stroke.getLineWidth());
    QPen pen(ColorConversion::toQColor(color), width, Qt::SolidLine, capStyleOf(stroke.getEndCap()),
             joinStyleOf(stroke.getLineJoin()));
    pen.setMiterLimit(static_cast<double>(stroke.getMiterLimit()));
    if (stroke.isDashed())
    {
        const double unit = width > 0 ? width : 1.0;
        pen.setDashPattern(dashPatternOf(stroke, unit));
        pen.setDashOffset(static_cast<double>(stroke.getDashPhase()) / unit);
    }
    return pen;
}

QString PrintItemPainter::textOf(const PrintItem& item)
{
    switch (item.text())
    {
        case PrintItem::Text::VERBATIM:
            return QtStrings::fromUtf8(item.textString());
        case PrintItem::Text::FIN_MARKING_GUIDE_FRONT:
            //: FinMarkingGuide.lbl.Front
            return tr("Front");
        case PrintItem::Text::RULE_IN_CM:
            //: (no key: Rule writes it itself, and OpenRocket does not translate it; two blanks)
            return tr("in  cm");
        case PrintItem::Text::RULE_CM:
            //: (no key: Rule writes it itself, and OpenRocket does not translate it)
            return tr("cm");
        case PrintItem::Text::RULE_IN:
            //: (no key: Rule writes it itself, and OpenRocket does not translate it)
            return tr("in");
    }
    QTROCKET_UNREACHABLE();
}

void PrintItemPainter::paintText(QPainter& painter, const PrintItem& item) const
{
    const QString        text = textOf(item);
    const PdfText::Style style{.face  = PdfFonts::faceOf(item.font()),
                               .size  = item.pointSize(),
                               .bold  = item.bold(),
                               .color = ColorConversion::toQColor(item.color())};
    // Where the text starts from the origin, in the frame that turns with it.
    QPointF shift(0, 0);
    if (item.horizontalAlignment() == PrintItem::HorizontalAlignment::RIGHT)
    {
        shift.setX(-javaStringWidth(m_text.width(text, style)));
    }
    if (item.verticalAlignment() == PrintItem::VerticalAlignment::HALF_LINE_BELOW)
    {
        shift.setY(javaHalfLineHeight(*m_fonts, style.face, static_cast<double>(style.size)));
    }
    const QPointF origin(item.origin().x, item.origin().y);
    const QPointF turned = QTransform().rotate(qRadiansToDegrees(item.rotation())).map(shift);
    m_text.draw(painter, origin + turned, item.rotation(), text, style);
}

}  // namespace QtRocket::Gui
