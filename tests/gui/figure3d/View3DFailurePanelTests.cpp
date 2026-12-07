#include "QtRocket/gui/figure3d/View3DFailurePanel.h"

#include <QColor>
#include <QFont>
#include <QLabel>
#include <QPalette>
#include <QString>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

// The failure panel of the 3D view (RocketFigure3d.createGLFailurePanel(), U-M6-7): OpenRocket's
// title and the first sentence of its detail followed by the reason, the title bold and 2 points
// larger, both centred, on the view's background. Its place in the view: View3DTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using View3DFailurePanelTest = Test::GuiTest;

TEST_F(View3DFailurePanelTest, ShowsOpenRocketsTitleAndTheFirstSentenceOfItsDetailWithTheReason)
{
    // RocketFigure3d.glInitFailed.title verbatim; the detail's first sentence, then the reason.
    EXPECT_EQ(View3DFailurePanel::titleText(), QStringLiteral("3D view unavailable"));
    EXPECT_EQ(View3DFailurePanel::detailText({}),
              QStringLiteral("The OpenGL context could not be initialized."));
    EXPECT_EQ(View3DFailurePanel::detailText(QStringLiteral("OpenGL 3.0 has no core profile")),
              QStringLiteral(
                  "The OpenGL context could not be initialized. OpenGL 3.0 has no core profile"));

    View3DFailurePanel panel(nullptr);
    EXPECT_EQ(panel.objectName(), QStringLiteral("glFailurePanel"));
    EXPECT_EQ(panel.titleLabel().objectName(), QStringLiteral("title"));
    EXPECT_EQ(panel.detailLabel().objectName(), QStringLiteral("detail"));
    EXPECT_EQ(panel.titleLabel().text(), View3DFailurePanel::titleText());
    EXPECT_EQ(panel.detailLabel().text(), View3DFailurePanel::detailText({}));
    EXPECT_TRUE(panel.reason().isEmpty());
    panel.setReason(QStringLiteral("the main program did not link"));
    EXPECT_EQ(panel.reason(), QStringLiteral("the main program did not link"));
    EXPECT_EQ(panel.detailLabel().text(),
              View3DFailurePanel::detailText(QStringLiteral("the main program did not link")));
}

TEST_F(View3DFailurePanelTest, TheTitleIsBoldAndTwoPointsLargerAndBothLinesAreCentred)
{
    // title.setFont(font.deriveFont(Font.BOLD, font.getSize2D() + 2.0f)); SwingConstants.CENTER.
    const View3DFailurePanel panel(nullptr);
    const QLabel             plain;
    const QFont              title = panel.titleLabel().font();
    EXPECT_TRUE(title.bold());
    ASSERT_GT(plain.font().pointSizeF(), 0.0);
    EXPECT_DOUBLE_EQ(title.pointSizeF(),
                     plain.font().pointSizeF() + View3DFailurePanel::kTitleFontIncrease);
    EXPECT_FALSE(panel.detailLabel().font().bold());
    EXPECT_EQ(panel.detailLabel().font().pointSizeF(), plain.font().pointSizeF());
    EXPECT_EQ(panel.titleLabel().alignment(), Qt::AlignCenter);
    EXPECT_EQ(panel.detailLabel().alignment(), Qt::AlignCenter);
    EXPECT_TRUE(panel.detailLabel().wordWrap());
}

TEST_F(View3DFailurePanelTest, IsOnTheViewsBackground)
{
    // fallback.setBackground(getBackgroundColor()); an invalid colour gives the palette's own.
    View3DFailurePanel panel(nullptr);
    const QColor       window = panel.palette().color(QPalette::Window);
    panel.setBackgroundColor(QColor(12, 34, 56));
    EXPECT_TRUE(panel.autoFillBackground());
    EXPECT_EQ(panel.palette().color(QPalette::Window), QColor(12, 34, 56));
    panel.setBackgroundColor(QColor());
    EXPECT_FALSE(panel.autoFillBackground());
    EXPECT_EQ(panel.palette().color(QPalette::Window), window);
}

}  // namespace

}  // namespace QtRocket::Gui
