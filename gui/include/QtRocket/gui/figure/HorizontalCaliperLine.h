#pragma once

#include <optional>

#include <QCoreApplication>
#include <QFont>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QString>

#include "QtRocket/gui/figure/FigureElement.h"

class QPaintDevice;
class QPainter;
class QTransform;

namespace QtRocket::Gui
{

/// A horizontal line of the design view's calipers, with its handle at the left edge of the
/// visible area (OpenRocket's HorizontalCaliperLine): CaliperLine turned a quarter, at y() metres
/// on the figure's vertical axis. It maps its position with the painter's world transform (the
/// figure's projection) and draws in the widget's pixels, the world transform reset:
///
/// - the line from the left to the right of the visible rectangle, 2 pixels wide (4 when
///   hovered), round caps, in the caliper colour (CaliperColors::Key::CALIPER), at the alpha 128
///   in snap mode;
/// - the handle: a diamond with its left tip at the visible left edge and its right tip 2 x 22
///   pixels to the right, 2 x 14 pixels high, filled in the handle's fill (hovered: the hovered
///   fill; alpha 128 in snap mode), with a border 2 pixels wide (its alpha halved in snap mode) and
///   the handle label ("1" or "2", bold, 16 pixels) centred in it;
/// - while the line is dragged (setDragPositionLabel()), the position in a rounded box 5 pixels
///   below the diamond's bottom point, centred on the diamond but kept 2 pixels inside the visible
///   rectangle's left and right edges (dragTooltipBounds());
/// - when the line is more than 5 pixels above or below the visible rectangle, the out-of-view
///   indicator at that edge: a triangle of 20 pixels pointing outwards, at mid width, or at a third
///   (label "1") or two thirds of the width when the sibling line is off the same edge, with the
///   handle label (bold, 16 pixels) and the hint "click" (regular, 16 pixels; the alpha 180, 100 in
///   snap mode) inside the view beyond the arrow; in the caliper colour, brightened by 60 when
///   hovered, at the alpha 128 in snap mode.
///
/// The sizes, the fonts, the colours and the hit tests are CaliperLine's, turned (the hit bounds
/// padded by 0.3 of the diamond's half height, its smaller half size, as Java does).
///
/// Deviations from OpenRocket (as CaliperLine's): the handle and the lines follow the visible
/// rectangle, not the painter's clip; the sizes follow the figure's dots per inch; nothing but
/// the indicator is drawn when the line's pixel coordinate is beyond
/// RocketFigurePainter::kMaxDeviceCoordinate; the visible rectangle is always given; the texts
/// are in the figure's font (not Java's bundled Inter) at whole pixel sizes; the colours are read
/// at each paint.
class HorizontalCaliperLine final : public FigureElement
{
    Q_DECLARE_TR_FUNCTIONS(HorizontalCaliperLine)

public:
    /// The resolution of the base sizes (BASE_DPI).
    static constexpr double kBaseDotsPerInch = 96.0;
    /// The base sizes in pixels at kBaseDotsPerInch (BASE_*): the diamond is 2 x 22 wide and 2 x
    /// 14 high.
    static constexpr double kBaseDiamondHalfWidth       = 22.0;
    static constexpr double kBaseDiamondHalfHeight      = 14.0;
    static constexpr double kBaseLineWidthNormal        = 2.0;
    static constexpr double kBaseLineWidthHover         = 4.0;
    static constexpr double kBaseHandleLabelFontSize    = 16.0;
    static constexpr double kBaseIndicatorLabelFontSize = 16.0;
    static constexpr double kBaseArrowSize              = 20.0;
    static constexpr double kBaseArrowStrokeWidth       = 3.0;
    static constexpr double kBaseLabelOffset            = 8.0;
    static constexpr double kBaseLineHitTolerance       = 10.0;
    /// The pixels the line may be beyond the visible rectangle before it counts as out of view.
    static constexpr double kOutOfViewMargin = 5.0;
    /// The padding of the handle's hit bounds, in the diamond's half heights.
    static constexpr double kHandlePaddingFactor = 0.3;
    /// The alpha of the line, the handle and the indicator in snap mode.
    static constexpr int kSnapModeAlpha = 128;
    /// The pixels the drag label keeps inside the visible rectangle's left and right edges.
    static constexpr double kDragLabelViewportPadding = 2.0;

    /// A line at @p y metres, drawn at @p dotsPerInch (BugError when it is not a positive finite
    /// number), not hovered, not in snap mode, without a label, a sibling or a drag label.
    explicit HorizontalCaliperLine(double y, double dotsPerInch = kBaseDotsPerInch);

    /// The line's position in metres (getY(), setY()).
    [[nodiscard]] double y() const noexcept { return m_y; }
    void                 setY(double y) noexcept { m_y = y; }

    /// The resolution the sizes are scaled to; setDotsPerInch() refuses (BugError) what the
    /// constructor refuses.
    [[nodiscard]] double dotsPerInch() const noexcept { return m_dotsPerInch; }
    void                 setDotsPerInch(double dotsPerInch);

    /// Whether this line is the active snap caliper (setSnapMode()).
    [[nodiscard]] bool isSnapMode() const noexcept { return m_snapMode; }
    void               setSnapMode(bool snapMode) noexcept { m_snapMode = snapMode; }

    /// Whether the mouse is over the line or its handle (setHovered()).
    [[nodiscard]] bool isHovered() const noexcept { return m_hovered; }
    void               setHovered(bool hovered) noexcept { m_hovered = hovered; }

    /// Whether the mouse is over the out-of-view indicator (setIndicatorHovered()).
    [[nodiscard]] bool isIndicatorHovered() const noexcept { return m_indicatorHovered; }
    void               setIndicatorHovered(bool hovered) noexcept { m_indicatorHovered = hovered; }

    /// The text in the handle and beside the indicator, "1" or "2" (setHandleLabel(); empty at
    /// first: none).
    [[nodiscard]] const QString& handleLabel() const noexcept { return m_handleLabel; }
    void                         setHandleLabel(const QString& label) { m_handleLabel = label; }

    /// The other line of the pair (setSiblingLine()); nullptr (the default) for none. An
    /// observer: the sibling must outlive the line or be replaced first.
    [[nodiscard]] const HorizontalCaliperLine* siblingLine() const noexcept { return m_sibling; }
    void setSiblingLine(const HorizontalCaliperLine* sibling) noexcept { m_sibling = sibling; }

    /// The position shown below the handle while the line is dragged (setDragPositionLabel());
    /// nullopt (Java's null, the default) for none.
    [[nodiscard]] const std::optional<QString>& dragPositionLabel() const noexcept
    {
        return m_dragPositionLabel;
    }
    void setDragPositionLabel(const std::optional<QString>& label) { m_dragPositionLabel = label; }

    /// The line's pixel y under @p transform (getScreenY()): NaN for a NaN position.
    [[nodiscard]] double screenY(const QTransform& transform) const;

    /// The bounds of the handle in the widget's pixels for hit testing (getHandleBounds()): the
    /// diamond's, its left tip at @p visible's left edge, padded by kHandlePaddingFactor x its half
    /// height; nullopt when screenY() is not finite.
    [[nodiscard]] std::optional<QRectF> handleBounds(const QTransform& transform,
                                                     const QRect&      visible) const;

    /// Whether the pixel (@p pointX, @p pointY) is within kBaseLineHitTolerance x dotsPerInch() /
    /// 96 pixels of the line and inside @p visible's width, its edges included (isPointNearLine());
    /// false when screenY() is not finite.
    [[nodiscard]] bool isPointNearLine(double pointX, double pointY, const QTransform& transform,
                                       const QRect& visible) const;

    /// The bounds of the drag label of a handle centred at the pixel x @p cx with its bottom
    /// point at @p topY (getDragTooltipBounds()): the label's advance plus 2 x 4 pixels wide, its
    /// line height plus 4 high, 5 pixels below @p topY, centred on @p cx but moved to stay
    /// kDragLabelViewportPadding inside @p visible's left edge, then its right edge (the left wins
    /// when the view is too narrow); measured in the drag label's font made from @p uiFont on
    /// @p device (nullptr: the screen). The label is dragPositionLabel() (none: an empty text).
    [[nodiscard]] QRectF dragTooltipBounds(const QFont& uiFont, const QPaintDevice* device,
                                           double cx, double topY, const QRect& visible) const;

    /// The bounds of the out-of-view indicator of a line at the pixel y @p caliperYScreen in
    /// @p visible, its sibling at @p siblingYScreen (NaN: none), in the widget's pixels
    /// (getIndicatorBounds()): 20 pixels wide about the arrow and 10 more on each side (30 more
    /// with a label), from the edge 20 + 8 pixels into the view (30 more with a label); nullopt
    /// when the line is in view.
    [[nodiscard]] std::optional<QRectF> indicatorBounds(double caliperYScreen, const QRect& visible,
                                                        double siblingYScreen) const;

    /// Whether @p point (the widget's pixels) hits the handle's bounds (Java's half-open
    /// Rectangle2D.contains()) or isPointNearLine() (CaliperManager.isHandleOrLineHit()).
    [[nodiscard]] bool isHandleOrLineHit(QPointF point, const QTransform& transform,
                                         const QRect& visible) const;

    /// Whether @p point hits the out-of-view indicator's bounds (half-open), the sibling's
    /// position taken from siblingLine(); false when the line is in view.
    [[nodiscard]] bool isIndicatorHit(QPointF point, const QTransform& transform,
                                      const QRect& visible) const;

    /// The hint beside the out-of-view indicator: "click" (HorizontalCaliperLine.java:586, not in
    /// messages.properties).
    [[nodiscard]] static QString clickHint();

    /// Draws the line, its handle, the drag label and the out-of-view indicator in @p visible;
    /// @p scale is not used. The painter's state is restored.
    void paint(QPainter& painter, double scale, const QRect& visible) override;

private:
    [[nodiscard]] double      scaled(double base) const noexcept;
    [[nodiscard]] static bool isOutOfView(double lineY, const QRect& visible) noexcept;
    /// The x of the indicator's arrow on the top edge (@p isTop) or the bottom one
    /// (computeIndicatorX()).
    [[nodiscard]] double indicatorX(bool isTop, const QRect& visible, double siblingY) const;
    [[nodiscard]] QFont  handleLabelFont(const QFont& uiFont) const;
    [[nodiscard]] QFont  indicatorLabelFont(const QFont& uiFont) const;
    [[nodiscard]] QFont  indicatorHintFont(const QFont& uiFont) const;
    [[nodiscard]] QFont  dragLabelFont(const QFont& uiFont) const;
    void                 paintLineAndHandle(QPainter& painter, const QFont& uiFont, double handleY,
                                            const QRect& visible) const;
    void paintOutOfViewIndicator(QPainter& painter, const QFont& uiFont, double caliperY,
                                 const QRect& visible, double siblingY) const;

    double                       m_y;
    double                       m_dotsPerInch;
    bool                         m_hovered{false};
    bool                         m_indicatorHovered{false};
    bool                         m_snapMode{false};
    QString                      m_handleLabel;
    const HorizontalCaliperLine* m_sibling{nullptr};
    std::optional<QString>       m_dragPositionLabel;
};

}  // namespace QtRocket::Gui
