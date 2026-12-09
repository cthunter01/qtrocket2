// The design view's hook for the window's 3D view (RocketPanel.getFigure3d(), Milestone 6 run 3):
// the window hands its services over once, when it is made (WindowManager::installRocketPanel()),
// the panel asks their 3D backend then whether it offers the 3D views (RocketFigure3d.
// is3dEnabled(), read once per window, O-M6-22) and keeps the answer, and makes the window's 3D
// host (View3D) on request: a hidden child, in no layout, until the first switch to 3D takes it
// into the figure holder (rocket_panel_3d_views_tests.cpp). A panel without services offers no 3D
// view.

#include <memory>

#include <QCoreApplication>
#include <QEvent>
#include <QLayout>
#include <QObject>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/util/BugError.h"
#include "TestGuiServices.h"

namespace QtRocket::Gui
{

namespace
{

using RocketPanelView3DTest = Test::GuiTest;

TEST_F(RocketPanelView3DTest, APanelWithoutServicesOffersNo3DView)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    InMemoryPreferences preferences;
    RocketPanel         panel(*document, preferences, nullptr);
    EXPECT_FALSE(panel.views3DOffered());
    EXPECT_EQ(panel.view3D(), nullptr);
    EXPECT_THROW(static_cast<void>(panel.makeView3D()), BugError);
    EXPECT_EQ(panel.view3D(), nullptr);
}

TEST_F(RocketPanelView3DTest, TheBackendIsAskedOnceWhenTheServicesAreHandedOver)
{
    // Read once, when the window is made: a preference changed later reaches the windows made
    // afterwards only ("The effects will take place the next time you open a window.").
    Gui::Test::TestGuiServices                services;
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    RocketPanel panel(*document, services.preferences(), nullptr);
    panel.setView3DServices(services.services());
    EXPECT_TRUE(panel.views3DOffered());
    EXPECT_EQ(services.view3DBackend().viewsOfferedCalls(), 1);
    services.preferences().putBoolean(PreferenceKeys::kOpenglEnabled, false);
    EXPECT_TRUE(panel.views3DOffered());
    EXPECT_EQ(services.view3DBackend().viewsOfferedCalls(), 1);
    // Handed over once.
    EXPECT_THROW(panel.setView3DServices(services.services()), BugError);
    EXPECT_EQ(services.view3DBackend().viewsOfferedCalls(), 1);

    RocketPanel later(*document, services.preferences(), nullptr);
    later.setView3DServices(services.services());
    EXPECT_FALSE(later.views3DOffered());
    EXPECT_THROW(static_cast<void>(later.makeView3D()), BugError);
}

TEST_F(RocketPanelView3DTest, MakeView3DMakesTheWindowsHostOnceAsAHiddenChildInNoLayout)
{
    // RocketPanel's figure3d: made over the panel's document; nothing of 3D asked of the backend
    // until the view switches to 3D.
    Gui::Test::TestGuiServices                services;
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    RocketPanel panel(*document, services.preferences(), nullptr);
    panel.setView3DServices(services.services());
    EXPECT_EQ(panel.view3D(), nullptr);
    View3D& view = panel.makeView3D();
    EXPECT_EQ(panel.view3D(), &view);
    EXPECT_EQ(view.parentWidget(), &panel);
    EXPECT_EQ(view.objectName(), QStringLiteral("figure3d"));
    EXPECT_TRUE(view.isHidden());
    ASSERT_NE(panel.layout(), nullptr);
    EXPECT_EQ(panel.layout()->indexOf(&view), -1);
    EXPECT_EQ(&panel.makeView3D(), &view);
    EXPECT_EQ(services.view3DBackend().availabilityCalls(), 0);
    EXPECT_EQ(services.view3DBackend().makeSurfaceCalls(), 0);
    EXPECT_FALSE(view.isLive());
}

TEST_F(RocketPanelView3DTest, EveryDesignWindowHandsItsServicesToItsDesignView)
{
    // WindowManager::installRocketPanel(): the window's services, beside the simulation executor.
    Gui::Test::TestGuiServices services;
    OpenRocketClipboard        clipboard;
    {
        WindowManager     manager(services.services(), clipboard,
                                  WindowManager::LastWindowBehaviour::EXIT);
        const MainWindow& offering =
            manager.addDocument(OpenRocketDocumentFactory::createNewRocket());
        ASSERT_NE(offering.componentRocketPanel(), nullptr);
        EXPECT_TRUE(offering.componentRocketPanel()->views3DOffered());
        EXPECT_EQ(services.view3DBackend().viewsOfferedCalls(), 1);
        EXPECT_EQ(offering.componentRocketPanel()->view3D(), nullptr);

        services.preferences().putBoolean(PreferenceKeys::kOpenglEnabled, false);
        const MainWindow& plain = manager.addDocument(OpenRocketDocumentFactory::createNewRocket());
        ASSERT_NE(plain.componentRocketPanel(), nullptr);
        EXPECT_FALSE(plain.componentRocketPanel()->views3DOffered());
        EXPECT_TRUE(offering.componentRocketPanel()->views3DOffered());
        EXPECT_EQ(services.view3DBackend().viewsOfferedCalls(), 2);
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

}  // namespace

}  // namespace QtRocket::Gui
