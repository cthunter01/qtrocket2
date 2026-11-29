#pragma once

#include <optional>

#include <QCoreApplication>
#include <QFont>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QString>

#include "QtRocket/gui/figure/FigureElement.h"

class QPainter;
class QTransform;

namespace QtRocket::Gui
{

/// A vertical line of the design view's calipers, with its handle at the top of the visible area
/// (OpenRocket's CaliperLine): a relative top extra of RocketFigure, at x() metres along the
/// figure's horizontal axis (the rocket's x in the side and top views, z in the back view). It
/// maps its position with the painter's world transform (the figure's projection) and draws in
/// the widget's pixels, the world transform reset, as Caret does:
///
/// - the line from the top to the bottom of the visible rectangle, 2 pixels wide (4 when
///   hovered), round caps, in the caliper colour (CaliperColors::Key::CALIPER), at the alpha 128
///   in snap mode (setSnapMode(): this line is the active snap caliper);
/// - the handle: a diamond with its top tip at the visible top and its bottom tip 2 x 22 pixels
///   below, 2 x 14 pixels wide, filled in the handle's fill (CaliperColors::handleColors(); the
///   hovered fill when hovered; alpha 128 in snap mode), with a border 2 pixels wide in the
///   handle's border colour (its alpha halved in snap mode), and the handle label ("1" or "2",
///   bold, 16 pixels) centred in it in the handle's text colour;
/// - while the line is dragged (setDragPositionLabel()), the position ("10 cm") in a rounded box
///   5 pixels below the diamond's bottom tip, regular, 1.2 x 16 pixels;
/// - when the line is more than 5 pixels left or right of the visible rectangle, the out-of-view
///   indicator at that edge: a triangle of 20 pixels pointing outwards (filled and stroked 3
///   pixels wide), at mid height, or at a third (label "1") or two thirds (any other label) of the
///   height when the sibling line (setSiblingLine()) is off the same edge, with the handle label
///   (bold, 16 pixels) beside it and the hint "click" (regular, 16 pixels) under the label, at the
///   alpha 180 (100 in snap mode); in the caliper colour, brightened by 60 when hovered
///   (setIndicatorHovered()), at the alpha 128 in snap mode.
///
/// Every size but the handle's border is given at 96 dots per inch and scaled by dotsPerInch() /
/// 96 (Java rounds each to a float, kept); the text is the painter's font (the figure's UI font)
/// at those sizes in pixels. The colours are read at paint time from the application palette's
/// theme (CaliperColors::color()).
///
/// The hit tests (Java's, for CaliperManager): handleBounds() (the diamond's bounds padded by 0.3
/// of its half width on every side), isPointNearLine() (within 10 pixels x dotsPerInch() / 96 of
/// the line, inside the visible rectangle's height), indicatorBounds(), and their Java
/// Rectangle2D.contains() (half-open) through isHandleOrLineHit() and isIndicatorHit().
///
/// Deviations from OpenRocket:
/// - The handle and the line follow the visible rectangle given to paint() (the figure's
///   visibleRect()), where Java's follow the painter's clip bounds when it has a clip (always, in a
///   Swing paint), so that a partial repaint drew the handle at the top of the repainted region
///   (U-M5-7 (10)).
/// - The sizes follow the figure's dots per inch, given to each line (the preference DPI or the
///   screen's: ScaleFigure::dotsPerInch()); Java computes them once per process from
///   GUIUtil.getDPI().
/// - The line, the handle and the drag label are not drawn when the line's pixel coordinate is
///   beyond RocketFigurePainter::kMaxDeviceCoordinate (an absurd zoom; nothing of them would be
///   seen), so that no such coordinate reaches Qt; the out-of-view indicator still is.
/// - The visible rectangle is always given (FigureElement::paint()): Java's fallbacks for none
///   (the handle at 0, the line down to 20000 pixels, no indicator, no near-line hit) are not
///   ported.
/// - The texts are in the figure's font (the platform's UI font) at Java's sizes in pixels, where
///   Java's are its bundled Inter font (GUIUtil.createUIFont()); the pixel sizes are whole pixels
///   (QFont::setPixelSize()): 1.2 x 16 is 19, where Java's is 19.2.
/// - The colours are read from the application palette's theme at each paint, where Java keeps
///   them in statics that a theme listener updates (the same colours are drawn).
class CaliperLine final : public FigureElement
{
    Q_DECLARE_TR_FUNCTIONS(CaliperLine)

public:
    /// The resolution of the base sizes (BASE_DPI).
    static constexpr double kBaseDotsPerInch = 96.0;
    /// The base sizes in pixels at kBaseDotsPerInch (BASE_*).
    static constexpr double kBaseDiamondHalfWidth       = 14.0;
    static constexpr double kBaseDiamondHalfHeight      = 22.0;
    static constexpr double kBaseLineWidthNormal        = 2.0;
    static constexpr double kBaseLineWidthHover         = 4.0;
    static constexpr double kBaseHandleLabelFontSize    = 16.0;
    static constexpr double kBaseIndicatorLabelFontSize = 16.0;
    static constexpr double kBaseArrowSize              = 20.0;
    static constexpr double kBaseArrowStrokeWidth       = 3.0;
    static constexpr double kBaseLabelOffset            = 8.0;
    static constexpr double kBaseLineHitTolerance       = 10.0;
    /// The pixels the line may be beyond the visible rectangle before it counts as out of view
    /// (margin).
    static constexpr double kOutOfViewMargin = 5.0;
    /// The padding of the handle's hit bounds, in its half widths.
    static constexpr double kHandlePaddingFactor = 0.3;
    /// The alpha of the line, the handle and the indicator in snap mode.
    static constexpr int kSnapModeAlpha = 128;

    /// A line at @p x metres, drawn at @p dotsPerInch (BugError when it is not a positive finite
    /// number), not hovered, not in snap mode, without a label, a sibling or a drag label.
    explicit CaliperLine(double x, double dotsPerInch = kBaseDotsPerInch);

    /// The line's position in metres (getX(), setX()).
    [[nodiscard]] double x() const noexcept { return m_x; }
    void                 setX(double x) noexcept { m_x = x; }

    /// The resolution the sizes are scaled to (see the class comment); setDotsPerInch() refuses
    /// (BugError) what the constructor refuses.
    [[nodiscard]] double dotsPerInch() const noexcept { return m_dotsPerInch; }
    void                 setDotsPerInch(double dotsPerInch);

    /// Whether this line is the active snap caliper (setSnapMode()): drawn at the alpha 128.
    [[nodiscard]] bool isSnapMode() const noexcept { return m_snapMode; }
    void               setSnapMode(bool snapMode) noexcept { m_snapMode = snapMode; }

    /// Whether the mouse is over the line or its handle (setHovered()): a wider line, a brighter
    /// handle.
    [[nodiscard]] bool isHovered() const noexcept { return m_hovered; }
    void               setHovered(bool hovered) noexcept { m_hovered = hovered; }

    /// Whether the mouse is over the out-of-view indicator (setIndicatorHovered()).
    [[nodiscard]] bool isIndicatorHovered() const noexcept { return m_indicatorHovered; }
    void               setIndicatorHovered(bool hovered) noexcept { m_indicatorHovered = hovered; }

    /// The text in the handle and beside the indicator, "1" or "2" (setHandleLabel(); empty at
    /// first: none).
    [[nodiscard]] const QString& handleLabel() const noexcept { return m_handleLabel; }
    void                         setHandleLabel(const QString& label) { m_handleLabel = label; }

    /// The other line of the pair (setSiblingLine()), whose position moves this line's indicator
    /// off the middle when both are off the same edge; nullptr (the default) for none. An
    /// observer: the sibling must outlive the line or be replaced first.
    [[nodiscard]] const CaliperLine* siblingLine() const noexcept { return m_sibling; }
    void setSiblingLine(const CaliperLine* sibling) noexcept { m_sibling = sibling; }

    /// The position shown below the handle while the line is dragged (setDragPositionLabel());
    /// nullopt (Java's null, the default) for none.
    [[nodiscard]] const std::optional<QString>& dragPositionLabel() const noexcept
    {
        return m_dragPositionLabel;
    }
    void setDragPositionLabel(const std::optional<QString>& label) { m_dragPositionLabel = label; }

    /// The line's pixel x under @p transform (metres to the widget's pixels; getScreenX()):
    /// NaN for a NaN position.
    [[nodiscard]] double screenX(const QTransform& transform) const;

    /// The bounds of the handle in the widget's pixels for hit testing (getHandleBounds()): the
    /// diamond's, its top tip at @p visible's top, padded by kHandlePaddingFactor x its half width;
    /// nullopt when screenX() is not finite.
    [[nodiscard]] std::optional<QRectF> handleBounds(const QTransform& transform,
                                                     const QRect&      visible) const;

    /// Whether the pixel (@p pointX, @p pointY) is within kBaseLineHitTolerance x dotsPerInch() /
    /// 96 pixels of the line and inside @p visible's height, its edges included
    /// (isPointNearLine()); false when screenX() is not finite.
    [[nodiscard]] bool isPointNearLine(double pointX, double pointY, const QTransform& transform,
                                       const QRect& visible) const;

    /// The bounds of the out-of-view indicator of a line at the pixel x @p caliperXScreen in
    /// @p visible, its sibling at @p siblingXScreen (NaN: none), in the widget's pixels
    /// (getIndicatorBounds()): from the edge 20 + 8 pixels into the view (30 more with a label),
    /// and from 20 pixels above the arrow's centre to 20 below it (30 more with a label); nullopt
    /// when the line is in view.
    [[nodiscard]] std::optional<QRectF> indicatorBounds(double caliperXScreen, const QRect& visible,
                                                        double siblingXScreen) const;

    /// Whether @p point (the widget's pixels) hits the handle's bounds (Java's half-open
    /// Rectangle2D.contains()) or isPointNearLine() (CaliperManager.isHandleOrLineHit()).
    [[nodiscard]] bool isHandleOrLineHit(QPointF point, const QTransform& transform,
                                         const QRect& visible) const;

    /// Whether @p point hits the out-of-view indicator's bounds (half-open), the sibling's
    /// position taken from siblingLine() (CaliperManager's isIndicatorHit(getIndicatorBounds(
    /// line.getScreenX(), visible, sibling.getScreenX()), point)); false when the line is in
    /// view.
    [[nodiscard]] bool isIndicatorHit(QPointF point, const QTransform& transform,
                                      const QRect& visible) const;

    /// The hint beside the out-of-view indicator: "click" (CaliperLine.java:568, not in
    /// messages.properties).
    [[nodiscard]] static QString clickHint();

    /// Draws the line, its handle, the drag label and the out-of-view indicator in @p visible (the
    /// figure's visible rectangle); @p scale is not used. The painter's state is restored.
    void paint(QPainter& painter, double scale, const QRect& visible) override;

private:
    /// A size of @p base pixels at 96 dots per inch, at dotsPerInch().
    [[nodiscard]] double scaled(double base) const noexcept;
    /// Whether a line at the pixel x @p lineX is out of view of @p visible.
    [[nodiscard]] static bool isOutOfView(double lineX, const QRect& visible) noexcept;
    /// The y of the indicator's arrow on the left edge (@p isLeft) or the right one
    /// (computeIndicatorY()).
    [[nodiscard]] double indicatorY(bool isLeft, const QRect& visible, double siblingX) const;
    /// The fonts of the handle label, the indicator's label and hint and the drag label, from
    /// the UI font @p uiFont.
    [[nodiscard]] QFont handleLabelFont(const QFont& uiFont) const;
    [[nodiscard]] QFont indicatorLabelFont(const QFont& uiFont) const;
    [[nodiscard]] QFont indicatorHintFont(const QFont& uiFont) const;
    [[nodiscard]] QFont dragLabelFont(const QFont& uiFont) const;
    /// The line, the handle and the drag label of a line at the pixel x @p handleX.
    void paintLineAndHandle(QPainter& painter, const QFont& uiFont, double handleX,
                            const QRect& visible) const;
    /// The out-of-view indicator (drawOutOfViewIndicator()).
    void paintOutOfViewIndicator(QPainter& painter, const QFont& uiFont, double caliperX,
                                 const QRect& visible, double siblingX) const;

    double                 m_x;
    double                 m_dotsPerInch;
    bool                   m_hovered{false};
    bool                   m_indicatorHovered{false};
    bool                   m_snapMode{false};
    QString                m_handleLabel;
    const CaliperLine*     m_sibling{nullptr};
    std::optional<QString> m_dragPositionLabel;
};

}  // namespace QtRocket::Gui
