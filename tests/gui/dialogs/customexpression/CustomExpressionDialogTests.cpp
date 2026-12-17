// The custom expressions dialog (OpenRocket's CustomExpressionDialog, which has no JUnit test) over
// a design window, as main/CustomExpressionRequests makes it: modeless, its panel, and closed for
// good (deleted) by the panel's Close, Escape and the window's close button
// (GUIUtil.setDisposableDialogOptions()).

#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"

#include <memory>
#include <vector>

#include <QCoreApplication>
#include <QEvent>
#include <QPushButton>
#include <QString>
#include <QTest>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionPanel.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using CustomExpressionDialogTest = Gui::Test::GuiTest;
using Gui::Test::CustomExpressionsWindow;

/// A design window with one expression of this file's own, and its custom expressions dialog.
[[nodiscard]] std::unique_ptr<CustomExpressionsWindow> expressionsWindow()
{
    return std::make_unique<CustomExpressionsWindow>(Gui::Test::designWithExpressions(
        std::vector{CustomExpression("Dialog doubled", "qtrDialogTwiceH", "m", "h*2")}));
}

/// How the test closes the dialog.
enum class Closing
{
    CLOSE_BUTTON,
    ESCAPE,
    WINDOW_CLOSE,
};

/// Whether the shown dialog of @p design, closed as @p closing says, is hidden at once and deleted
/// later, its design unchanged.
[[nodiscard]] testing::AssertionResult closesForGood(const CustomExpressionsWindow& design,
                                                     Closing                        closing)
{
    CustomExpressionDialog* const dialog = design.dialog();
    if (dialog == nullptr)
    {
        return testing::AssertionFailure() << "no dialog";
    }
    dialog->show();
    switch (closing)
    {
        case Closing::CLOSE_BUTTON:
            dialog->panel().closeButton().click();
            break;
        case Closing::ESCAPE:
            QTest::keyClick(dialog, Qt::Key_Escape);
            break;
        case Closing::WINDOW_CLOSE:
            static_cast<void>(dialog->close());
            break;
    }
    if (dialog->isVisible())
    {
        return testing::AssertionFailure() << "the dialog still shows";
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    if (design.dialog() != nullptr)
    {
        return testing::AssertionFailure() << "the dialog was not deleted";
    }
    if (design.events() != 0 || design.document().getCustomExpressions().size() != 1)
    {
        return testing::AssertionFailure() << "the design changed";
    }
    return testing::AssertionSuccess();
}

TEST_F(CustomExpressionDialogTest, TheDialogIsOpenRockets)
{
    const auto                    design = expressionsWindow();
    const CustomExpressionDialog& dialog = *design->dialog();
    EXPECT_EQ(dialog.objectName(), QStringLiteral("customExpressionDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Custom Expressions"));
    // JDialog(owner, title): modeless, over its window; DISPOSE_ON_CLOSE.
    EXPECT_FALSE(dialog.isModal());
    EXPECT_EQ(dialog.windowModality(), Qt::NonModal);
    EXPECT_TRUE(dialog.testAttribute(Qt::WA_DeleteOnClose));
    EXPECT_EQ(dialog.parentWidget(), design->window());
    EXPECT_EQ(&dialog.document(), &design->document());
    EXPECT_EQ(dialog.panel().objectName(), QStringLiteral("customExpressionPanel"));
    EXPECT_EQ(&dialog.panel().document(), &design->document());
    EXPECT_EQ(dialog.panel().rowCount(), 1U);
    // Java's pack(): the contents' size, the scroll area's least width included.
    EXPECT_GE(dialog.width(), CustomExpressionPanel::kScrollMinimumWidth);
}

TEST_F(CustomExpressionDialogTest, CloseClosesTheDialogForGood)
{
    EXPECT_TRUE(closesForGood(*expressionsWindow(), Closing::CLOSE_BUTTON));
}

TEST_F(CustomExpressionDialogTest, EscapeClosesTheDialogForGood)
{
    // GUIUtil.installEscapeCloseOperation().
    EXPECT_TRUE(closesForGood(*expressionsWindow(), Closing::ESCAPE));
}

TEST_F(CustomExpressionDialogTest, TheCloseButtonOfItsWindowClosesTheDialogForGood)
{
    EXPECT_TRUE(closesForGood(*expressionsWindow(), Closing::WINDOW_CLOSE));
}

}  // namespace

}  // namespace QtRocket::Gui
