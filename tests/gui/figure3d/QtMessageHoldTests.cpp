#include "QtRocket/gui/figure3d/QtMessageHold.h"

#include <vector>

#include <QMessageLogContext>
#include <QString>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "GuiTestSupport.h"
#include "QtRocket/util/BugError.h"

// The hold of Qt's warnings that keeps the OpenGL probe silent: what it holds back (a warning
// that reached the tests' handler would fail the test), what it gives back, and the handler given
// back afterwards.

namespace QtRocket::Gui
{

namespace
{

using QtMessageHoldTest = Test::GuiTest;

/// Makes a hold and lets it go: a BugError while another lives.
void holdAndRelease()
{
    const QtMessageHold hold;
}

TEST_F(QtMessageHoldTest, HoldsWarningsAndCriticalMessagesUntilReleased)
{
    QtMessageHold hold;
    qWarning("a warning");
    qCritical("a critical message");
    QMessageLogger(nullptr, 0, nullptr, "qt.qpa.gl").warning().noquote()
        << "Unable to create a GL Context.";
    const std::vector<QString> expected{
        QStringLiteral("a warning"), QStringLiteral("a critical message"),
        QStringLiteral("qt.qpa.gl: Unable to create a GL Context.")};
    EXPECT_EQ(hold.release(), expected);
    EXPECT_TRUE(hold.release().empty());
}

TEST_F(QtMessageHoldTest, GivesTheMessageHandlerBack)
{
    {
        const QtMessageHold hold;
        qWarning("held and dropped with the hold");
    }
    {
        QtMessageHold hold;
        static_cast<void>(hold.release());
    }
    // The tests' handler again: this warning is the test's expected one.
    const Gui::Test::ExpectedQtMessage expected(QStringLiteral("^after the holds$"));
    qWarning("after the holds");
    EXPECT_EQ(expected.count(), 1);
}

TEST_F(QtMessageHoldTest, HoldsOneAtATime)
{
    QtMessageHold hold;
    EXPECT_THROW(holdAndRelease(), BugError);
    qWarning("still held");
    EXPECT_EQ(hold.release(), std::vector<QString>{QStringLiteral("still held")});
}

}  // namespace

}  // namespace QtRocket::Gui
