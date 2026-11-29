// The UI page's preview (UIPreviewPanel, OpenRocket's UIPreviewPanel): its samples and the font
// updatePreview() gives them. Its walk on the page is ui_preferences_panel_golden_tests.cpp's.

#include "QtRocket/gui/dialogs/UIPreviewPanel.h"

#include <array>

#include <QCheckBox>
#include <QComboBox>
#include <QFont>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

using UIPreviewPanelTest = Gui::Test::GuiTest;

/// Expects every widget of @p preview but the heading to be in the application font of the point
/// size @p pointSize, not bold, and the heading in it bold, two points larger.
void expectPreviewFont(const UIPreviewPanel& preview, int pointSize)
{
    QFont expected = QGuiApplication::font();
    expected.setPointSize(pointSize);
    for (const QWidget* const widget : std::array<const QWidget*, 6>{
             &preview.normalText(), &preview.button(), &preview.textField(), &preview.comboBox(),
             &preview.spinner(), &preview.checkBox()})
    {
        EXPECT_EQ(widget->font(), expected) << QtStrings::toUtf8(widget->objectName());
    }
    expected.setBold(true);
    expected.setPointSize(pointSize + UIPreviewPanel::kHeadingIncrease);
    EXPECT_EQ(preview.heading().font(), expected);
}

TEST_F(UIPreviewPanelTest, ShowsOpenRocketsSamples)
{
    const UIPreviewPanel preview;
    EXPECT_EQ(preview.title(), QStringLiteral("UI Preview"));
    EXPECT_EQ(preview.objectName(), QStringLiteral("previewPanel"));
    EXPECT_EQ(preview.heading().text(), QStringLiteral("Preview Heading"));
    EXPECT_EQ(preview.normalText().text(), QStringLiteral("This is how your text will look"));
    EXPECT_EQ(preview.button().text(), QStringLiteral("Sample Button"));
    EXPECT_EQ(preview.textField().text(), QStringLiteral("Sample Text Input"));
    ASSERT_EQ(preview.comboBox().count(), 2);
    EXPECT_EQ(preview.comboBox().itemText(0), QStringLiteral("Combo Box Item 1"));
    EXPECT_EQ(preview.comboBox().itemText(1), QStringLiteral("Combo Box Item 2"));
    EXPECT_EQ(preview.comboBox().currentIndex(), 0);
    EXPECT_EQ(preview.spinner().value(), 42);
    EXPECT_EQ(preview.spinner().minimum(), 0);
    EXPECT_EQ(preview.spinner().maximum(), 100);
    EXPECT_EQ(preview.checkBox().text(), QStringLiteral("Sample Checkbox"));
    EXPECT_TRUE(preview.checkBox().isChecked());
    // Return in the preferences dialog presses none of the samples.
    EXPECT_FALSE(preview.button().autoDefault());
    EXPECT_EQ(preview.previewFontSize(), 0);
}

TEST_F(UIPreviewPanelTest, TheWidgetsAreNamedAfterOpenRocketsFields)
{
    const UIPreviewPanel preview;
    EXPECT_EQ(preview.heading().objectName(), QStringLiteral("heading"));
    EXPECT_EQ(preview.normalText().objectName(), QStringLiteral("normalText"));
    EXPECT_EQ(preview.button().objectName(), QStringLiteral("button"));
    EXPECT_EQ(preview.textField().objectName(), QStringLiteral("textField"));
    EXPECT_EQ(preview.comboBox().objectName(), QStringLiteral("comboBox"));
    EXPECT_EQ(preview.spinner().objectName(), QStringLiteral("spinner"));
    EXPECT_EQ(preview.checkBox().objectName(), QStringLiteral("checkBox"));
}

TEST_F(UIPreviewPanelTest, UpdatePreviewShowsEveryWidgetInTheGivenSize)
{
    const QFont    application = QGuiApplication::font();
    UIPreviewPanel preview;
    preview.updatePreview(14);
    EXPECT_EQ(preview.previewFontSize(), 14);
    expectPreviewFont(preview, 14);
    preview.updatePreview(8);
    expectPreviewFont(preview, 8);
    EXPECT_EQ(QGuiApplication::font(), application);
}

TEST_F(UIPreviewPanelTest, RefusesASizeThatIsNotPositive)
{
    UIPreviewPanel preview;
    EXPECT_THROW(preview.updatePreview(0), BugError);
    EXPECT_THROW(preview.updatePreview(-3), BugError);
    EXPECT_EQ(preview.previewFontSize(), 0);
}

}  // namespace

}  // namespace QtRocket::Gui
