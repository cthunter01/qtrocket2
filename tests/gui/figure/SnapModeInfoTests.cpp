// Tests of figure/SnapModeInfo.h: its texts, and what it paints (no pixels: the records of a
// RecordingPaintDevice, the positions from the font's own metrics). No JUnit test covers
// SnapModeInfo.

#include "QtRocket/gui/figure/SnapModeInfo.h"

#include <vector>

#include <QColor>
#include <QFont>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QString>
#include <QTransform>

#include <gtest/gtest.h>

#include "FigureElementTestSupport.h"
#include "GuiTestSupport.h"
#include "RecordingPaintDevice.h"
#include "ScopedApplicationPalette.h"

namespace QtRocket::Gui
{

namespace
{

using SnapModeInfoTest = Test::GuiTest;
using Test::joinTextRuns;
using Test::kTextPositionTolerance;
using Test::paintFigureElement;
using Test::pointsNear;
using Test::RecordedPaint;
using Test::recordsOfKind;
using Test::ScopedApplicationPalette;
using Test::visualTextBounds;

/// The texts @p info paints in @p visible, as an absolute extra (the identity transform).
[[nodiscard]] std::vector<RecordedPaint> paintedSnapModeTexts(SnapModeInfo& info,
                                                              const QRect&  visible)
{
    const std::vector<RecordedPaint> records = paintFigureElement(info, QTransform(), visible);
    EXPECT_EQ(recordsOfKind(records, RecordedPaint::Kind::TEXT).size(), records.size());
    return joinTextRuns(recordsOfKind(records, RecordedPaint::Kind::TEXT));
}

TEST_F(SnapModeInfoTest, NamesTheCaliperToSnap)
{
    SnapModeInfo info(1);
    EXPECT_EQ(info.caliperNumber(), 1);
    EXPECT_EQ(info.message(), QStringLiteral("Select the edge or point to snap caliper 1 to"));
    info.setCaliperNumber(2);
    EXPECT_EQ(info.message(), QStringLiteral("Select the edge or point to snap caliper 2 to"));
    EXPECT_EQ(SnapModeInfo::escapeHint(),
              QStringLiteral("Press Escape or click empty space to exit"));
}

TEST_F(SnapModeInfoTest, CentresTheMessageAndTheHintAtTheVisibleTop)
{
    const ScopedApplicationPalette   palette(ScopedApplicationPalette::light());
    SnapModeInfo                     info(2);
    const QRect                      visible(100, 50, 800, 600);
    const std::vector<RecordedPaint> texts = paintedSnapModeTexts(info, visible);
    ASSERT_EQ(texts.size(), 2U);

    const RecordedPaint& message = texts.at(0);
    EXPECT_EQ(message.text, info.message());
    EXPECT_FALSE(message.font.bold());
    EXPECT_EQ(message.font.pixelSize(), 14);
    EXPECT_EQ(message.pen.color(), QColor(255, 41, 98));
    const QRectF messageBounds = visualTextBounds(message.font, message.text);
    const double messageY      = 50 + 8 + messageBounds.height();
    EXPECT_TRUE(pointsNear(message.position,
                           QPointF(100 + ((800 - messageBounds.width()) / 2), messageY),
                           kTextPositionTolerance));

    const RecordedPaint& hint = texts.at(1);
    EXPECT_EQ(hint.text, SnapModeInfo::escapeHint());
    EXPECT_EQ(hint.font.pixelSize(), 11);
    // The alpha 255 x 0.65, truncated.
    EXPECT_EQ(hint.pen.color(), QColor(255, 41, 98, 165));
    const QRectF hintBounds = visualTextBounds(hint.font, hint.text);
    EXPECT_TRUE(pointsNear(
        hint.position,
        QPointF(100 + ((800 - hintBounds.width()) / 2), messageY + hintBounds.height() + 2),
        kTextPositionTolerance));
}

TEST_F(SnapModeInfoTest, WritesInTheDarkThemesHighlightOnADarkPalette)
{
    const ScopedApplicationPalette   palette(ScopedApplicationPalette::dark());
    SnapModeInfo                     info(1);
    const std::vector<RecordedPaint> texts = paintedSnapModeTexts(info, QRect(0, 0, 1000, 700));
    ASSERT_EQ(texts.size(), 2U);
    EXPECT_EQ(texts.at(0).pen.color(), QColor(255, 85, 232));
    EXPECT_EQ(texts.at(1).pen.color(), QColor(255, 85, 232, 165));
}

}  // namespace

}  // namespace QtRocket::Gui
