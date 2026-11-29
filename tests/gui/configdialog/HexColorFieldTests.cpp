// The hexadecimal text field of the Appearance tab's colours (AppearancePanel's
// PlaceholderTextField with its HexColorListener, AppearancePanel.java:195-228): what it shows,
// and what a commit gives (OpenRocket bug 58, fixed: nothing for an unchanged text, the alpha
// kept; nothing either while it is disabled).

#include "QtRocket/gui/configdialog/HexColorField.h"

#include <memory>
#include <optional>
#include <vector>

#include <QLineEdit>
#include <QObject>
#include <QString>
#include <QTest>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/Color.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using HexColorFieldTest = Test::GuiTest;

/// The colours a HexColorField gave (colorTyped()), in order; held apart, so that a const
/// collector may record them.
struct TypedColors
{
    explicit TypedColors(HexColorField& field)
    {
        QObject::connect(&field, &HexColorField::colorTyped, &field,
                         [recorded = colors](const Color& color) { recorded->push_back(color); });
    }

    std::shared_ptr<std::vector<Color>> colors = std::make_shared<std::vector<Color>>();
};

TEST_F(HexColorFieldTest, ShowsJavasTextsAndPlaceholder)
{
    HexColorField field(nullptr);
    EXPECT_EQ(field.placeholderText(), QStringLiteral("Hex color"));
    EXPECT_EQ(field.toolTip(), QStringLiteral("Hexadecimal representation of the color"));
    EXPECT_EQ(field.text(), QString());
    field.showColor(Color(0x33, 0x33, 0x33));
    EXPECT_EQ(field.text(), QStringLiteral("#333"));
    EXPECT_EQ(field.shownText(), QStringLiteral("#333"));
    field.showColor(Color(0x12, 0x34, 0x56, 7));
    EXPECT_EQ(field.text(), QStringLiteral("#123456"));
    EXPECT_EQ(field.shownColor(), std::optional<Color>(Color(0x12, 0x34, 0x56, 7)));
    // No colour: nothing (Java's toHexColor(null)).
    field.showColor(std::nullopt);
    EXPECT_EQ(field.text(), QString());
}

TEST_F(HexColorFieldTest, ACommitGivesOnlyAChangedColorWithItsAlpha)
{
    HexColorField     field(nullptr);
    const TypedColors typed(field);
    field.showColor(Color(200, 100, 50, 128));

    // Unchanged: nothing (Java writes the opaque colour on every Enter and focus loss).
    EXPECT_FALSE(field.commit());
    EXPECT_TRUE(typed.colors->empty());

    // "#RGB", "RRGGBB": the colour with the alpha shown.
    field.setText(QStringLiteral("#abc"));
    EXPECT_TRUE(field.commit());
    field.setText(QStringLiteral("0a1b2c"));
    EXPECT_TRUE(field.commit());
    EXPECT_EQ(*typed.colors,
              (std::vector<Color>{Color(0xAA, 0xBB, 0xCC, 128), Color(0x0A, 0x1B, 0x2C, 128)}));

    // Anything else: the text shown comes back, nothing given.
    field.setText(QStringLiteral("orange"));
    EXPECT_FALSE(field.commit());
    EXPECT_EQ(field.text(), QStringLiteral("#C86432"));
    field.setText(QString());
    EXPECT_FALSE(field.commit());
    EXPECT_EQ(field.text(), QStringLiteral("#C86432"));
    EXPECT_EQ(typed.colors->size(), 2U);
}

TEST_F(HexColorFieldTest, ADisabledFieldCommitsNothing)
{
    // Disabled while it has the focus (its box ticked): the loss of the focus commits nothing and
    // the text shown comes back; nor does a commit of the disabled field.
    QWidget     window;
    auto* const field = makeChild<HexColorField>(&window);
    auto* const other = makeChild<QLineEdit>(&window);
    ASSERT_TRUE(Gui::Test::showActiveWith(window, {field, other}));
    const TypedColors typed(*field);
    field->showColor(Color(1, 2, 3));
    field->setFocus();
    field->selectAll();
    QTest::keyClicks(field, QStringLiteral("FFF"));
    ASSERT_EQ(field->text(), QStringLiteral("FFF"));
    field->setEnabled(false);
    EXPECT_FALSE(field->hasFocus());
    EXPECT_TRUE(typed.colors->empty());
    EXPECT_EQ(field->text(), QStringLiteral("#010203"));
    field->setText(QStringLiteral("#FFF"));
    EXPECT_FALSE(field->commit());
    EXPECT_EQ(field->text(), QStringLiteral("#010203"));
    EXPECT_TRUE(typed.colors->empty());

    // Enabled again: a commit writes.
    field->setEnabled(true);
    field->setText(QStringLiteral("#FFF"));
    EXPECT_TRUE(field->commit());
    EXPECT_EQ(*typed.colors, (std::vector<Color>{Color(255, 255, 255)}));
}

TEST_F(HexColorFieldTest, EnterCommits)
{
    HexColorField     field(nullptr);
    const TypedColors typed(field);
    field.showColor(Color(1, 2, 3));
    field.setText(QStringLiteral("#FFF"));
    Q_EMIT field.editingFinished();
    EXPECT_EQ(*typed.colors, (std::vector<Color>{Color(255, 255, 255)}));
}

}  // namespace

}  // namespace QtRocket::Gui
