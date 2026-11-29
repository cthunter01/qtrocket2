#include "QtRocket/gui/dialogs/CaptureDesignViewDialog.h"

#include <memory>
#include <optional>

#include <QLabel>
#include <QLayout>
#include <QMargins>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/util/UserPrompts.h"

namespace QtRocket::Gui
{

namespace
{

using CaptureDesignViewDialogTest = Gui::Test::GuiTest;
using Destination                 = UserPrompts::CaptureDestination;

/// What closes the question.
enum class Close
{
    SAVE_TO_FILE,
    COPY_TO_CLIPBOARD,
    ESCAPE,
    RETURN_THEN_CLOSE,
    CLOSE_BUTTON,
};

/// Closes the question as @p close says.
struct Answer
{
    Close close = Close::ESCAPE;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<CaptureDesignViewDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        switch (close)
        {
            case Close::SAVE_TO_FILE:
                dialog->saveToFileButton().click();
                return;
            case Close::COPY_TO_CLIPBOARD:
                dialog->copyToClipboardButton().click();
                return;
            case Close::ESCAPE:
                QTest::keyClick(dialog, Qt::Key_Escape);
                return;
            case Close::RETURN_THEN_CLOSE:
                // Return presses neither button: the question stays open.
                QTest::keyClick(dialog, Qt::Key_Return);
                EXPECT_TRUE(dialog->isVisible());
                dialog->close();
                return;
            case Close::CLOSE_BUTTON:
                dialog->close();
                return;
        }
    }
};

TEST_F(CaptureDesignViewDialogTest, ShowsJavasQuestion)
{
    // showCaptureDesignViewDialog(): the title, the label, the two buttons with their icons.
    const CaptureDesignViewDialog dialog;
    EXPECT_EQ(dialog.objectName(), QStringLiteral("captureDesignViewDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Capture Design View"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog.messageLabel().objectName(), QStringLiteral("messageLabel"));
    EXPECT_EQ(dialog.messageLabel().text(),
              QStringLiteral("Where would you like to save the design view screenshot to?"));
    EXPECT_EQ(dialog.saveToFileButton().objectName(), QStringLiteral("saveToFileButton"));
    EXPECT_EQ(dialog.saveToFileButton().text(), QStringLiteral("Save to file"));
    EXPECT_FALSE(dialog.saveToFileButton().icon().isNull());
    EXPECT_EQ(dialog.copyToClipboardButton().objectName(), QStringLiteral("copyToClipboardButton"));
    EXPECT_EQ(dialog.copyToClipboardButton().text(), QStringLiteral("Copy to clipboard"));
    EXPECT_FALSE(dialog.copyToClipboardButton().icon().isNull());
    EXPECT_FALSE(dialog.saveToFileButton().autoDefault());
    EXPECT_FALSE(dialog.copyToClipboardButton().autoDefault());
    EXPECT_FALSE(dialog.destination().has_value());
}

TEST_F(CaptureDesignViewDialogTest, LaysTheButtonsOutBelowTheLabel)
{
    // MigLayout("fill, ins 15", "[grow]", "[]15[]"); the buttons' row "[grow][grow]".
    const CaptureDesignViewDialog dialog;
    ASSERT_NE(dialog.layout(), nullptr);
    dialog.layout()->activate();
    EXPECT_EQ(dialog.layout()->contentsMargins(),
              QMargins(CaptureDesignViewDialog::kGap, CaptureDesignViewDialog::kGap,
                       CaptureDesignViewDialog::kGap, CaptureDesignViewDialog::kGap));
    EXPECT_EQ(dialog.layout()->spacing(), CaptureDesignViewDialog::kGap);
    const QWidget* const row = dialog.saveToFileButton().parentWidget();
    ASSERT_NE(row, nullptr);
    EXPECT_EQ(row, dialog.copyToClipboardButton().parentWidget());
    EXPECT_EQ(row->objectName(), QStringLiteral("buttonPanel"));
    ASSERT_NE(row->layout(), nullptr);
    row->layout()->activate();
    EXPECT_EQ(row->layout()->contentsMargins(), QMargins());
    EXPECT_EQ(row->geometry().top() - dialog.messageLabel().geometry().bottom() - 1,
              CaptureDesignViewDialog::kGap);
    EXPECT_LT(dialog.saveToFileButton().geometry().right(),
              dialog.copyToClipboardButton().geometry().left());
}

TEST_F(CaptureDesignViewDialogTest, EachButtonAnswersItsDestination)
{
    {
        const Gui::Test::NextModalDialog answer{Answer{.close = Close::SAVE_TO_FILE}};
        EXPECT_EQ(CaptureDesignViewDialog::ask(nullptr), std::optional(Destination::SAVE_TO_FILE));
    }
    const Gui::Test::NextModalDialog answer{Answer{.close = Close::COPY_TO_CLIPBOARD}};
    EXPECT_EQ(CaptureDesignViewDialog::ask(nullptr), std::optional(Destination::COPY_TO_CLIPBOARD));
}

TEST_F(CaptureDesignViewDialogTest, EscapeAndTheCloseButtonAnswerNone)
{
    // DISPOSE_ON_CLOSE: no destination; Escape closes too (a deviation: Java binds no key).
    {
        const Gui::Test::NextModalDialog answer{Answer{.close = Close::ESCAPE}};
        EXPECT_EQ(CaptureDesignViewDialog::ask(nullptr), std::nullopt);
    }
    {
        const Gui::Test::NextModalDialog answer{Answer{.close = Close::CLOSE_BUTTON}};
        EXPECT_EQ(CaptureDesignViewDialog::ask(nullptr), std::nullopt);
    }
    const Gui::Test::NextModalDialog answer{Answer{.close = Close::RETURN_THEN_CLOSE}};
    EXPECT_EQ(CaptureDesignViewDialog::ask(nullptr), std::nullopt);
}

TEST_F(CaptureDesignViewDialogTest, AQuestionWhoseParentGoesAnswersNone)
{
    // ModalDialog: the parent destroyed while the question is open.
    auto                             parent = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog answer{[&parent](QWidget& /*dialog*/) { parent.reset(); }};
    EXPECT_EQ(CaptureDesignViewDialog::ask(parent.get()), std::nullopt);
    EXPECT_EQ(parent, nullptr);
}

}  // namespace

}  // namespace QtRocket::Gui
