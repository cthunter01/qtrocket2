// File > Print design info as the application answers it (PrintRequests over a WindowManager): a
// stub until Milestone 8 run 4's print dialog serves it, which keeps the item disabled in every
// window, those open before it and those opened after, and answers no request.

#include "QtRocket/gui/main/PrintRequests.h"

#include <memory>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"

namespace QtRocket::Gui
{

namespace
{

/// The windows of a window manager, with or without the requests.
class PrintRequestsTest : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        m_requests = nullptr;
        m_manager  = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    [[nodiscard]] WindowManager& manager() const noexcept { return *m_manager; }
    void makeRequests() { m_requests = std::make_unique<PrintRequests>(*m_manager); }
    [[nodiscard]] const Gui::Test::ScriptedUserPrompts& prompts() const noexcept
    {
        return m_services.prompts();
    }

private:
    Gui::Test::TestGuiServices     m_services;
    std::unique_ptr<WindowManager> m_manager{std::make_unique<WindowManager>(
        m_services.services(), WindowManager::LastWindowBehaviour::EXIT)};
    std::unique_ptr<PrintRequests> m_requests;
};

TEST_F(PrintRequestsTest, KeepsTheItemDisabledInEveryWindow)
{
    const MainWindow& before = manager().newDesign();
    makeRequests();
    const MainWindow& after = manager().newDesign();
    EXPECT_FALSE(before.menus().printAction()->isEnabled());
    EXPECT_FALSE(after.menus().printAction()->isEnabled());
}

TEST_F(PrintRequestsTest, AnswersNoRequestYet)
{
    MainWindow& window = manager().newDesign();
    makeRequests();
    const auto windows = QApplication::topLevelWidgets().size();
    Q_EMIT window.printRequested();
    QCoreApplication::processEvents();
    EXPECT_EQ(QApplication::topLevelWidgets().size(), windows);
    EXPECT_TRUE(prompts().prompts().empty());
}

}  // namespace

}  // namespace QtRocket::Gui
