#pragma once

// What the caliper elements (CaliperLine, HorizontalCaliperLine, SnapModeInfo) share, internal to
// the figure area: Java's DPI-scaled sizes and UI fonts, its string bounds, its rectangle hit
// test, and the drawing of a handle, a drag label and an out-of-view arrow, which OpenRocket's
// CaliperLine and HorizontalCaliperLine each write out in the same lines.

#include <QColor>
#include <QFont>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>

#include "QtRocket/gui/util/CaliperColors.h"

class QPaintDevice;
class QPainter;
class QPainterPath;

namespace QtRocket::Gui::Detail
{

/// The resolution at which the caliper elements' sizes are given (BASE_DPI).
inline constexpr double kCaliperBaseDotsPerInch = 96.0;

/// A size of @p base pixels at 96 dots per inch, at @p dotsPerInch: (float) (base * (dpi /
/// 96.0)), as CaliperLine.updateSizes() rounds it to a float.
[[nodiscard]] double caliperSize(double base, double dotsPerInch) noexcept;

/// The UI font @p uiFont (the painter's) at @p pixelSize pixels, rounded and at least 1, bold or
/// regular (GUIUtil.createUIFont(style, size, 0), whose sizes are Java2D pixels).
[[nodiscard]] QFont caliperFont(const QFont& uiFont, double pixelSize, bool bold);

/// The size of Font.getStringBounds(@p text): its advance and the line height (ascent, descent
/// and leading) of @p font on @p device (nullptr: the screen).
[[nodiscard]] QSizeF caliperStringBounds(const QFont& font, const QPaintDevice* device,
                                         const QString& text);

/// @p color with the alpha @p alpha (new Color(r, g, b, alpha)).
[[nodiscard]] QColor caliperColorWithAlpha(const QColor& color, int alpha);

/// Java's Rectangle2D.contains(x, y): the left and top edges inside, the right and bottom edges
/// outside (QRectF::contains() takes all four).
[[nodiscard]] bool caliperRectangleContains(const QRectF& rectangle, QPointF point) noexcept;

/// Whether @p value is a pixel coordinate that may be handed to Qt: finite and at most
/// RocketFigurePainter::kMaxDeviceCoordinate from 0 (Java draws any finite one).
[[nodiscard]] bool isCaliperDeviceCoordinate(double value) noexcept;

/// The handle @p marker filled in @p fill, then its border drawn 2 pixels wide (not scaled: Java's
/// BasicStroke(2.0f)) with round caps and joins in @p border.
void drawCaliperHandle(QPainter& painter, const QPainterPath& marker, const QColor& fill,
                       const QColor& border);

/// The drag label: the rounded box @p box (arcs of 6 pixels) filled in the handle's fill, its
/// border 1 pixel wide in the handle's border colour at the alpha 120, and @p text at (box x + 4,
/// box y + 0.8 @p textHeight) in the handle's text colour, in the painter's font.
void drawCaliperDragLabel(QPainter& painter, const QRectF& box, const QString& text,
                          double textHeight, const CaliperColors::HandleColors& colours);

/// The out-of-view arrow @p arrow filled, then stroked @p strokeWidth pixels wide with round caps
/// and joins, both in @p colour.
void drawCaliperArrow(QPainter& painter, const QPainterPath& arrow, const QColor& colour,
                      double strokeWidth);

}  // namespace QtRocket::Gui::Detail
