#pragma once

#include <QCoreApplication>
#include <QString>

#include "QtRocket/gui/figure/FigureElement.h"

class QPainter;
class QRect;

namespace QtRocket::Gui
{

/// The instruction over the design view while the calipers' snap mode waits for a click
/// (OpenRocket's SnapModeInfo): an absolute extra of RocketFigure (in the widget's pixels), which
/// replaces the information overlay (RocketInfo) in snap mode. In the snap highlight colour
/// (CaliperColors::Key::SNAP_HIGHLIGHT, read at paint time) it writes message(), "Select the edge
/// or point to snap caliper 1 to", in the UI font (the painter's) at 14 pixels, centred at the top
/// of the visible rectangle with its baseline kMargin pixels plus its visual height below the
/// top, and under it escapeHint(), "Press Escape or click empty space to exit", at 11 pixels and
/// 0.65 of the colour's alpha, centred, its baseline its visual height plus 2 pixels below the
/// message's. A text is centred by its visual (ink) width (Java: GlyphVector.getVisualBounds()).
///
/// The sizes are Java's, which do not follow the screen's dots per inch (unlike CaliperLine's).
///
/// Deviations from OpenRocket: the visible rectangle is always given (FigureElement::paint()), so
/// Java's "nothing without one" is not ported; the texts are in the figure's font (the
/// platform's UI font, where Java's is its bundled Inter) at whole pixel sizes.
class SnapModeInfo final : public FigureElement
{
    Q_DECLARE_TR_FUNCTIONS(SnapModeInfo)

public:
    /// MARGIN: the pixels between the visible top and the message's ink.
    static constexpr int kMargin = 8;
    /// The pixel sizes of the message and of the hint (FONT, HINT_FONT).
    static constexpr double kFontSize     = 14.0;
    static constexpr double kHintFontSize = 11.0;
    /// The pixels between the message's baseline and the hint's ink.
    static constexpr double kHintGap = 2.0;
    /// The hint's alpha, in the colour's alpha.
    static constexpr double kHintAlphaFactor = 0.65;

    /// The instruction for the caliper @p caliperNumber (1 or 2).
    explicit SnapModeInfo(int caliperNumber) noexcept : m_caliperNumber(caliperNumber) { }

    /// The caliper the snap mode is for.
    [[nodiscard]] int caliperNumber() const noexcept { return m_caliperNumber; }
    void setCaliperNumber(int caliperNumber) noexcept { m_caliperNumber = caliperNumber; }

    /// "Select the edge or point to snap caliper <caliperNumber()> to"
    /// (CaliperManager.snapModeMessage).
    [[nodiscard]] QString message() const;
    /// "Press Escape or click empty space to exit" (CaliperManager.snapModeEscapeHint).
    [[nodiscard]] static QString escapeHint();

    /// Draws the message and the hint at the top of @p visible; @p scale is not used. The
    /// painter's state is restored.
    void paint(QPainter& painter, double scale, const QRect& visible) override;

private:
    int m_caliperNumber;
};

}  // namespace QtRocket::Gui
