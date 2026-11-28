#include "QtRocket/gui/widgets/StyledLabel.h"

#include <optional>

#include <QColor>
#include <QCoreApplication>
#include <QFont>
#include <QPalette>
#include <QString>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "ScopedApplicationPalette.h"

namespace QtRocket::Gui
{

namespace
{

using StyledLabelTest = Test::GuiTest;
using Style           = StyledLabel::Style;

/// The point size of the labels' default font.
double defaultPointSize()
{
    const StyledLabel plain(nullptr);
    return plain.font().pointSizeF();
}

TEST_F(StyledLabelTest, ResizesTheFontByPoints)
{
    const StyledLabel small(QStringLiteral("Note"), -2.0, nullptr);
    EXPECT_EQ(small.text(), QStringLiteral("Note"));
    EXPECT_DOUBLE_EQ(small.font().pointSizeF(), defaultPointSize() - 2.0);

    StyledLabel label(QStringLiteral("Note"), nullptr);
    label.resizeFont(1.5);
    label.resizeFont(1.5);
    EXPECT_DOUBLE_EQ(label.font().pointSizeF(), defaultPointSize() + 3.0);
}

TEST_F(StyledLabelTest, SetsTheFontStyle)
{
    const StyledLabel bold(QStringLiteral("Title"), Style::BOLD, nullptr);
    EXPECT_TRUE(bold.font().bold());
    EXPECT_FALSE(bold.font().italic());
    EXPECT_DOUBLE_EQ(bold.font().pointSizeF(), defaultPointSize());

    StyledLabel label(QStringLiteral("Title"), 1.0, Style::BOLD_ITALIC, nullptr);
    EXPECT_TRUE(label.font().bold());
    EXPECT_TRUE(label.font().italic());
    label.setFontStyle(Style::PLAIN);
    EXPECT_FALSE(label.font().bold());
    EXPECT_FALSE(label.font().italic());
    label.setFontStyle(Style::ITALIC);
    EXPECT_FALSE(label.font().bold());
    EXPECT_TRUE(label.font().italic());
}

TEST_F(StyledLabelTest, AlignsAndColoursItsText)
{
    StyledLabel label(QStringLiteral("Right"), Qt::AlignRight, -1.0, Style::PLAIN, nullptr);
    EXPECT_EQ(label.alignment(), Qt::Alignment(Qt::AlignRight));
    label.setFontColor(QColor(200, 0, 0));
    EXPECT_EQ(label.palette().color(QPalette::WindowText), QColor(200, 0, 0));
    EXPECT_EQ(label.fontColorKey(), std::nullopt);
}

/// The window text colour of @p label.
[[nodiscard]] QColor textColor(const StyledLabel& label)
{
    return label.palette().color(QPalette::WindowText);
}

TEST_F(StyledLabelTest, AThemeColourFollowsThePalette)
{
    // OpenRocket's dialogs set their theme colours again on a theme change (UITheme's listeners);
    // a key's colour is resolved again on every palette change.
    using Gui::Test::ScopedApplicationPalette;
    const ScopedApplicationPalette light(ScopedApplicationPalette::light());
    QWidget                        window;
    StyledLabel&                   label = *makeChild<StyledLabel>(&window, QStringLiteral("Note"));
    label.setFontColor(ThemeColors::Key::DARK_ERROR);
    EXPECT_EQ(label.fontColorKey(), ThemeColors::Key::DARK_ERROR);
    EXPECT_EQ(textColor(label),
              ThemeColors::themeColor(ThemeColors::Key::DARK_ERROR, ThemeColors::Theme::LIGHT));
    {
        const ScopedApplicationPalette dark(ScopedApplicationPalette::dark());
        // Qt hands a new application palette to the widgets through posted events.
        QCoreApplication::sendPostedEvents();
        EXPECT_EQ(textColor(label),
                  ThemeColors::themeColor(ThemeColors::Key::DARK_ERROR, ThemeColors::Theme::DARK));
    }
    QCoreApplication::sendPostedEvents();
    EXPECT_EQ(textColor(label),
              ThemeColors::themeColor(ThemeColors::Key::DARK_ERROR, ThemeColors::Theme::LIGHT));

    // A fixed colour ends the key's: it stays.
    label.setFontColor(QColor(1, 2, 3));
    EXPECT_EQ(label.fontColorKey(), std::nullopt);
    const ScopedApplicationPalette dark(ScopedApplicationPalette::dark());
    QCoreApplication::sendPostedEvents();
    EXPECT_EQ(textColor(label), QColor(1, 2, 3));
}

TEST_F(StyledLabelTest, AThemeColourIsTheParentsThemes)
{
    // The colour of the label's surroundings: its parent's palette (the label's own holds the
    // key's colour as its text), the application's without a parent; a new parent resolves it
    // again.
    using Gui::Test::ScopedApplicationPalette;
    const ScopedApplicationPalette light(ScopedApplicationPalette::light());
    QWidget                        darkPanel;
    darkPanel.setPalette(ScopedApplicationPalette::dark());
    StyledLabel orphan(QStringLiteral("Dim"), nullptr);
    orphan.setFontColor(ThemeColors::Key::TEXT_DIM);
    EXPECT_EQ(textColor(orphan),
              ThemeColors::themeColor(ThemeColors::Key::TEXT_DIM, ThemeColors::Theme::LIGHT));
    StyledLabel& child = *makeChild<StyledLabel>(&darkPanel, QStringLiteral("Dim"));
    child.setFontColor(ThemeColors::Key::TEXT_DIM);
    EXPECT_EQ(textColor(child),
              ThemeColors::themeColor(ThemeColors::Key::TEXT_DIM, ThemeColors::Theme::DARK));
    // Keys whose colour is the palette's own: the surroundings' window text.
    child.setFontColor(ThemeColors::Key::ICONS_DEFAULT);
    EXPECT_EQ(textColor(child), darkPanel.palette().color(QPalette::WindowText));
    // Into a light window.
    QWidget lightWindow;
    child.setFontColor(ThemeColors::Key::TEXT_DIM);
    child.setParent(&lightWindow);
    QCoreApplication::sendPostedEvents();
    EXPECT_EQ(textColor(child),
              ThemeColors::themeColor(ThemeColors::Key::TEXT_DIM, ThemeColors::Theme::LIGHT));
}

}  // namespace

}  // namespace QtRocket::Gui
