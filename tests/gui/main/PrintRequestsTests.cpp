// File > Print design info as the application answers it (PrintRequests over a WindowManager): the
// item enabled in every window, those open before it and those opened after, the dialog of the
// window's own design one turn of the event loop after the item was chosen, over no window that was
// closed meanwhile, and the default paper decided at each request. What the dialog's outputs do is
// PrintDesignInfoTests'.

#include "QtRocket/gui/main/PrintRequests.h"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QUrl>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/print/PrintDialog.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/PrintSettingsPreferences.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "TestGuiServices.h"
#include "main/PrintDialogWatch.h"
#include "print/PdfReadback.h"
#include "tree/ProbeDesign.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::NextModalDialog;
using Gui::Test::PrintDialogWatch;
using Gui::Test::ProbeDesign;

/// The windows of a window manager, with or without the requests, over an environment of the
/// test's, whose questions are counted, and an observer that keeps the plans.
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

    /// Serves the windows; the default paper is the one PAPERSIZE names, setPaper().
    void makeRequests()
    {
        m_requests = std::make_unique<PrintRequests>(
            *m_manager,
            [this] {
                ++m_environmentQuestions;
                return PrintSettingsPreferences::PaperEnvironment{.papersize = m_paper};
            },
            [this](const std::shared_ptr<const TemplatePrintPlan>& plan) {
                m_plans.push_back(plan);
            });
    }

    void forgetRequests() { m_requests = nullptr; }

    /// The paper PAPERSIZE names from now on.
    void setPaper(std::string paper) { m_paper = std::move(paper); }

    /// Opens a window on the probes' design (ProbeDesign), its rocket named @p rocketName.
    [[nodiscard]] MainWindow& open(std::string_view rocketName = "Probe")
    {
        MainWindow& window =
            m_manager->addDocument(ProbeDesign::makeDocument(ProbeDesign::Booster::NONE));
        window.document().getRocket().setName(rocketName);
        return window;
    }

    /// Closes @p window as its close button does (its design saved, so that nothing is asked):
    /// hidden and to be deleted.
    void close(MainWindow& window)
    {
        window.document().setSaved(true);
        EXPECT_TRUE(m_manager->close(window));
    }

    /// Chooses File > Print design info of @p window and lets one turn of the event loop go by,
    /// in which a user presses "Preview & Print".
    static void previewThroughTheItem(const MainWindow& window)
    {
        window.menus().printAction()->trigger();
        const NextModalDialog user([](QWidget& widget) {
            auto* const dialog = qobject_cast<PrintDialog*>(&widget);
            ASSERT_NE(dialog, nullptr);
            dialog->previewButton().click();
            // Closed, unless the preview failed.
            dialog->cancelButton().click();
        });
        QCoreApplication::processEvents();
        EXPECT_TRUE(user.acted());
    }

    [[nodiscard]] int environmentQuestions() const noexcept { return m_environmentQuestions; }
    /// The plans of the outputs so far.
    [[nodiscard]] const std::vector<std::shared_ptr<const TemplatePrintPlan>>& plans()
        const noexcept
    {
        return m_plans;
    }
    [[nodiscard]] Gui::Test::TestGuiServices& services() noexcept { return m_services; }

private:
    Gui::Test::TestGuiServices                            m_services;
    OpenRocketClipboard                                   m_clipboard;
    std::string                                           m_paper{"a5"};
    int                                                   m_environmentQuestions{0};
    std::vector<std::shared_ptr<const TemplatePrintPlan>> m_plans;
    std::unique_ptr<WindowManager>                        m_manager{std::make_unique<WindowManager>(
        m_services.services(), m_clipboard, WindowManager::LastWindowBehaviour::EXIT)};
    std::unique_ptr<PrintRequests>                        m_requests;
};

TEST_F(PrintRequestsTest, WithoutItTheItemIsDisabledAndNoRequestIsAnswered)
{
    // MainMenus makes the item disabled.
    MainWindow&            window = open();
    const PrintDialogWatch watch;
    EXPECT_FALSE(window.menus().printAction()->isEnabled());
    Q_EMIT window.printRequested();
    QCoreApplication::processEvents();
    EXPECT_TRUE(watch.windows().empty());
}

TEST_F(PrintRequestsTest, EnablesTheItemInEveryWindow)
{
    const MainWindow& before = manager().newDesign();
    makeRequests();
    const MainWindow& after = manager().newDesign();
    EXPECT_TRUE(before.menus().printAction()->isEnabled());
    EXPECT_TRUE(after.menus().printAction()->isEnabled());
}

TEST_F(PrintRequestsTest, TheItemOpensTheDialogOneTurnLater)
{
    const MainWindow& window = open();
    makeRequests();
    const PrintDialogWatch watch;
    window.menus().printAction()->trigger();
    // Nothing yet: the dialog is modal, and the menu that held the item is still closing.
    EXPECT_TRUE(watch.windows().empty());
    QCoreApplication::processEvents();
    ASSERT_EQ(watch.windows().size(), 1U);
    EXPECT_EQ(watch.windows().front(), &window);
    // Once: another turn opens no other.
    QCoreApplication::processEvents();
    EXPECT_EQ(watch.windows().size(), 1U);
}

TEST_F(PrintRequestsTest, TwoRequestsInOneTurnOpenOneDialog)
{
    // Ctrl+P pressed twice, or held, while the program is busy: the presses are handled in one turn
    // of the event loop, before the first one's dialog is there. OpenRocket's frame gets no key
    // once its dialog is open.
    const MainWindow& window = open();
    makeRequests();
    const PrintDialogWatch watch;
    window.menus().printAction()->trigger();
    window.menus().printAction()->trigger();
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    EXPECT_EQ(watch.windows().size(), 1U);
    // Once it is closed, the next request opens one.
    window.menus().printAction()->trigger();
    QCoreApplication::processEvents();
    EXPECT_EQ(watch.windows().size(), 2U);
}

TEST_F(PrintRequestsTest, ADialogModalToAnotherWindowHoldsUpNoRequest)
{
    // As the simulation settings and the plots of another design are (Qt::WindowModal).
    MainWindow&       other  = open("Mars");
    const MainWindow& window = open("Venus");
    makeRequests();
    QDialog settings(&other);
    settings.setWindowModality(Qt::WindowModal);
    const Gui::Test::ExpectedQtMessage hints(
        QStringLiteral("This plugin does not support propagateSizeHints()"));
    settings.show();
    ASSERT_EQ(QApplication::activeModalWidget(), &settings);
    const PrintDialogWatch watch;
    window.menus().printAction()->trigger();
    QCoreApplication::processEvents();
    ASSERT_EQ(watch.windows().size(), 1U);
    EXPECT_EQ(watch.windows().front(), &window);
}

TEST_F(PrintRequestsTest, EachWindowPrintsItsOwnDesign)
{
    const MainWindow& first = open("Mars");
    makeRequests();
    const MainWindow& second = open("Venus");
    previewThroughTheItem(second);
    previewThroughTheItem(first);
    ASSERT_EQ(plans().size(), 2U);
    std::vector<std::string> titles;
    for (const QUrl& url : services().externalLauncher().openedUrls())
    {
        const Result<std::vector<std::byte>> bytes = readFile(QtStrings::toPath(url.toLocalFile()));
        ASSERT_TRUE(bytes.has_value());
        const Result<Gui::Test::PdfReadback> pdf = Gui::Test::PdfReadback::read(*bytes);
        ASSERT_TRUE(pdf.has_value());
        titles.push_back(QtStrings::toUtf8(pdf->title()));
    }
    EXPECT_EQ(titles, (std::vector<std::string>{"Venus", "Mars"}));
}

TEST_F(PrintRequestsTest, AWindowClosedBeforeTheDialogOpensHasNone)
{
    MainWindow& window = open();
    makeRequests();
    const PrintDialogWatch watch;
    window.menus().printAction()->trigger();
    close(window);
    QCoreApplication::processEvents();
    EXPECT_TRUE(watch.windows().empty());

    // Nor has one that is deleted before.
    MainWindow&                deleted = open();
    const QPointer<MainWindow> alive(&deleted);
    deleted.menus().printAction()->trigger();
    close(deleted);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    ASSERT_TRUE(alive.isNull());
    QCoreApplication::processEvents();
    EXPECT_TRUE(watch.windows().empty());
}

TEST_F(PrintRequestsTest, TheDefaultPaperIsDecidedAtEachRequest)
{
    // Not when the requests are made (the start of the program), and not for the next request.
    const MainWindow& window = open();
    makeRequests();
    const MainWindow& later = open();
    QCoreApplication::processEvents();
    EXPECT_EQ(environmentQuestions(), 0);

    previewThroughTheItem(window);
    EXPECT_EQ(environmentQuestions(), 1);
    setPaper("legal");
    previewThroughTheItem(later);
    EXPECT_EQ(environmentQuestions(), 2);
    ASSERT_EQ(plans().size(), 2U);
    EXPECT_EQ(plans().front()->getPageSize(), PrintSettings(PaperSize::A5).getPageSize());
    EXPECT_EQ(plans().back()->getPageSize(), PrintSettings(PaperSize::LEGAL).getPageSize());
}

TEST_F(PrintRequestsTest, ARequestIsAnsweredAfterTheRequestsWent)
{
    // The answer holds copies of what it needs.
    const MainWindow& window = open();
    makeRequests();
    const PrintDialogWatch watch;
    window.menus().printAction()->trigger();
    forgetRequests();
    QCoreApplication::processEvents();
    EXPECT_EQ(watch.windows().size(), 1U);
}

TEST_F(PrintRequestsTest, AnEnvironmentIsNeeded)
{
    EXPECT_THROW(PrintRequests(manager(), PrintRequests::PaperEnvironmentSource()), BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
