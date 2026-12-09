// The design view (RocketPanel) in its design window, as the WindowManager puts one below the
// tabs of every window: its clicks select in the component tree's selection and the tree's
// changes show in its figure (the design panel's highlight), its double-click asks the window for
// the configuration dialog, its right-click shows the design panel's popup menu, its view combo box
// switches it to the window's 3D view and back (Milestone 6), and every one of OpenRocket's
// example designs opens in a window with it without a Qt warning.

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QImage>
#include <QMenu>
#include <QObject>
#include <QPainter>
#include <QPoint>
#include <QPushButton>
#include <QSignalSpy>
#include <QSplitter>
#include <QStackedWidget>
#include <QString>
#include <QTest>
#include <QToolButton>
#include <QWidget>
#include <Qt>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "GuiTestSupport.h"
#include "HeadlessView3DSurface.h"
#include "ImageReadback.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/figure3d/View3DClick.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/RocketActions.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/tree/ComponentTreeView.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "figure/FigureMouse.h"
#include "figure/RocketPanel3DTestSupport.h"
#include "goldens/GoldenExamples.h"
#include "tree/ProbeDesign.h"

namespace QtRocket::Gui
{

namespace
{

using LastWindowBehaviour = WindowManager::LastWindowBehaviour;
using Gui::Test::ProbeDesign;

/// Delivers the posted events until the window, its layouts and its figure are done.
void settle()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QApplication::processEvents();
    }
}

/// Whether @p ids holds @p id.
[[nodiscard]] bool holdsId(const std::vector<Uuid>& ids, const Uuid& id)
{
    return std::ranges::find(ids, id) != ids.end();
}

/// The ids of @p components, in their order.
[[nodiscard]] std::vector<Uuid> idsOf(const std::vector<RocketComponent*>& components)
{
    std::vector<Uuid> ids;
    ids.reserve(components.size());
    for (const RocketComponent* component : components)
    {
        ids.push_back(component->getId());
    }
    return ids;
}

/// The windows of a window manager over test services and a clipboard of the test's own; the
/// configuration dialog requests of the test's window recorded as "dialog <name> [<others>]".
class RocketPanelWindowTest : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        m_manager = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    /// Opens a window on @p document and makes it the test's.
    MainWindow& open(std::unique_ptr<OpenRocketDocument> document)
    {
        if (m_manager == nullptr)
        {
            m_manager = std::make_unique<WindowManager>(m_services.services(), m_clipboard,
                                                        LastWindowBehaviour::EXIT);
        }
        m_window = &m_manager->addDocument(std::move(document));
        QObject::connect(m_window, &MainWindow::configDialogRequested, m_window,
                         [this](RocketComponent*                     component,
                                const std::vector<RocketComponent*>& others, bool, bool) {
                             std::string text = "dialog " + component->getName() + " [";
                             for (const RocketComponent* other : others)
                             {
                                 text += (text.back() == '[' ? "" : ", ") + other->getName();
                             }
                             m_requests.push_back(text + "]");
                         });
        settle();
        return *m_window;
    }

    /// Opens a window on the probes' design (ProbeDesign, one stage).
    MainWindow& openProbeDesign()
    {
        return open(ProbeDesign::makeDocument(ProbeDesign::Booster::NONE));
    }

    [[nodiscard]] MainWindow&   window() const { return *m_window; }
    [[nodiscard]] DesignPanel&  design() const { return *window().componentDesignPanel(); }
    [[nodiscard]] RocketPanel&  panel() const { return *window().componentRocketPanel(); }
    [[nodiscard]] RocketFigure& figure() const { return panel().figure(); }
    [[nodiscard]] Rocket&       rocket() const { return window().document().getRocket(); }
    [[nodiscard]] DocumentSelectionModel&         selection() const { return design().selection(); }
    [[nodiscard]] std::vector<std::string>&       requests() noexcept { return m_requests; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept
    {
        return m_services.prompts();
    }

    [[nodiscard]] RocketComponent& find(std::string_view name) const
    {
        return ProbeDesign::find(rocket(), name);
    }
    [[nodiscard]] Uuid idOf(std::string_view name) const { return find(name).getId(); }

    /// The design view of the window shows "3D Figure" (Milestone 6).
    void show3D() const
    {
        panel().setDesignViewType(DesignViewType::FIGURE_3D);
        settle();
    }
    /// The window's 3D view (a BugError without one).
    [[nodiscard]] View3D& view() const
    {
        View3D* const view = panel().view3D();
        QTROCKET_ASSERT(view != nullptr);
        return *view;
    }
    /// The widget of the 3D view's surface (a BugError without one).
    [[nodiscard]] QWidget& surface() const
    {
        View3DSurface* const surface = view().surface();
        QTROCKET_ASSERT(surface != nullptr);
        return surface->widget();
    }
    /// A point of the 3D view's surface where a click picks @p name.
    [[nodiscard]] QPoint scenePointOf(std::string_view name) const
    {
        const std::optional<QPoint> point = Gui::Test::scenePointOf(view(), idOf(name));
        if (!point.has_value())
        {
            ADD_FAILURE() << "no point of the 3D view picks " << name;
            return {};
        }
        return *point;
    }
    /// A point of the 3D view's surface where a click picks nothing.
    [[nodiscard]] QPoint emptyScenePoint() const
    {
        const std::optional<QPoint> point = Gui::Test::emptyScenePointOf(view());
        if (!point.has_value())
        {
            ADD_FAILURE() << "every corner of the 3D view picks something";
            return {};
        }
        return *point;
    }
    /// A click on the 3D view where it picks the component @p name (of the window's design: its
    /// first in tree order) selects it alone in the tree and the next frame outlines it.
    void selectByThreeDClick(std::string_view name) const
    {
        const Uuid                  id    = Gui::Test::componentNamed(rocket(), name).getId();
        const std::optional<QPoint> point = Gui::Test::scenePointOf(view(), id);
        ASSERT_TRUE(point.has_value()) << "no point of the 3D view picks " << name;
        Gui::Test::clickAt(surface(), point.value_or(QPoint()));
        EXPECT_EQ(idsOf(selection().selectedComponents()), (std::vector<Uuid>{id})) << name;
        settle();
        EXPECT_EQ(outlined(), (std::vector<Uuid>{id})) << name;
    }
    /// The components the 3D view's last frame outlines.
    [[nodiscard]] std::vector<Uuid> outlined() const
    {
        const auto* const surface =
            dynamic_cast<const Gui::Test::HeadlessView3DSurface*>(view().surface());
        if (surface == nullptr || surface->lastFrame() == nullptr)
        {
            ADD_FAILURE() << "no frame recorded";
            return {};
        }
        return Gui::Test::outlinedComponentsOf(*surface->lastFrame());
    }
    /// A pixel of the figure where @p name is the topmost component.
    [[nodiscard]] QPoint pixelOf(std::string_view name) const
    {
        const std::optional<QPoint> pixel = Gui::Test::figurePixelOf(figure(), find(name));
        if (!pixel.has_value())
        {
            ADD_FAILURE() << "no pixel of " << name;
            return {};
        }
        return *pixel;
    }

private:
    Gui::Test::TestGuiServices     m_services;
    OpenRocketClipboard            m_clipboard;
    std::unique_ptr<WindowManager> m_manager;
    MainWindow*                    m_window = nullptr;
    std::vector<std::string>       m_requests;
};

TEST_F(RocketPanelWindowTest, EveryWindowHasADesignViewBelowItsTabs)
{
    openProbeDesign();
    RocketPanel* const panel = window().componentRocketPanel();
    ASSERT_NE(panel, nullptr);
    EXPECT_EQ(window().rocketPanel(), panel);
    EXPECT_EQ(window().splitter()->indexOf(panel), 1);
    EXPECT_EQ(&panel->document(), &window().document());
    EXPECT_EQ(panel->selectionModel(), &design().selection());
    EXPECT_TRUE(panel->isVisible());
}

TEST_F(RocketPanelWindowTest, TheViewComboSwitchesTheDesignViewToTheWindows3DViewAndBack)
{
    // Milestone 6: the window's services offer the 3D views ("Enable 3D Graphics" on, as the
    // tests' services leave it, O-M6-22), so the view combo box lists them; a 3D view shows the
    // window's 3D view in the figure holder; Escape from another part of the window (the component
    // tree) leaves the pan mode.
    openProbeDesign();
    RocketPanel& shown = panel();
    ASSERT_TRUE(shown.views3DOffered());
    EXPECT_EQ(shown.viewSelector().count(), 7);
    shown.setDesignViewType(DesignViewType::FIGURE_3D);
    settle();
    ASSERT_NE(shown.view3D(), nullptr);
    EXPECT_EQ(shown.viewSelector().currentText(), QStringLiteral("3D Figure"));
    EXPECT_EQ(shown.figureHolder().currentWidget(), shown.view3D());
    EXPECT_TRUE(shown.view3D()->isVisible());
    EXPECT_TRUE(shown.view3D()->isRendering());
    EXPECT_TRUE(shown.view3D()->isLive());
    EXPECT_FALSE(figure().isVisible());

    shown.panViewButton().click();
    ASSERT_TRUE(shown.isPanViewModeActive());
    window().activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&window()));
    design().tree().setFocus();
    QTest::keyClick(&design().tree(), Qt::Key_Escape);
    EXPECT_FALSE(shown.isPanViewModeActive());

    shown.setViewType(FigureView::SIDE);
    settle();
    EXPECT_EQ(shown.figureHolder().currentWidget(), &shown.scrollArea());
    EXPECT_TRUE(figure().isVisible());
    EXPECT_FALSE(shown.view3D()->isRendering());
}

TEST_F(RocketPanelWindowTest, TheFigureDrawsTheDesignPanelsHighlight)
{
    openProbeDesign();
    // BasicFrame's start: the first stage alone.
    EXPECT_EQ(figure().selection(), (std::vector<Uuid>{find("Sustainer").getId()}));

    // The tree's selection, then a stage with everything below it.
    selection().setSelectedComponent(find("BT1"));
    EXPECT_EQ(figure().selection(), (std::vector<Uuid>{find("BT1").getId()}));
    selection().setSelectedComponent(find("Sustainer"));
    EXPECT_EQ(figure().selection(), idsOf(design().highlightedComponents()));
    EXPECT_GT(figure().selection().size(), 1U);
    selection().clearComponentSelection();
    EXPECT_TRUE(figure().selection().empty());
}

TEST_F(RocketPanelWindowTest, AClickInTheFigureSelectsInTheTree)
{
    openProbeDesign();
    Gui::Test::clickAt(figure(), pixelOf("BT2"));
    ASSERT_EQ(selection().selectedComponents().size(), 1U);
    EXPECT_EQ(selection().selectedComponent(), &find("BT2"));
    // And the figure shows it.
    EXPECT_EQ(figure().selection(), (std::vector<Uuid>{find("BT2").getId()}));

    Gui::Test::clickAt(figure(), pixelOf("NC"), Qt::LeftButton, Qt::ShiftModifier);
    EXPECT_EQ(idsOf(selection().selectedComponents()),
              (std::vector<Uuid>{find("BT2").getId(), find("NC").getId()}));
    Gui::Test::clickAt(figure(), QPoint(2, 2));
    EXPECT_TRUE(selection().selectedComponents().empty());
    EXPECT_TRUE(requests().empty());
}

TEST_F(RocketPanelWindowTest, ADoubleClickAsksTheWindowForTheDialog)
{
    openProbeDesign();
    const QPoint pixel = pixelOf("BT1");
    Gui::Test::clickAt(figure(), pixel);
    Gui::Test::secondClickAt(figure(), pixel);
    EXPECT_EQ(requests(), (std::vector<std::string>{"dialog BT1 []"}));

    // A multi-edit with Shift.
    requests().clear();
    Gui::Test::secondClickAt(figure(), pixelOf("NC"), Qt::LeftButton, Qt::ShiftModifier);
    EXPECT_EQ(requests(), (std::vector<std::string>{"dialog NC [BT1]"}));
}

TEST_F(RocketPanelWindowTest, ARightClickShowsTheComponentPopupMenu)
{
    openProbeDesign();
    QMenu&           menu = *design().rocketActions().contextMenu();
    const QSignalSpy shown(&menu, &QMenu::aboutToShow);
    {
        // The offscreen platform cannot raise the menu or grab the keyboard for it.
        const Gui::Test::ExpectedQtMessage noRaise(QStringLiteral("does not support raise"));
        const Gui::Test::ExpectedQtMessage noGrab(QStringLiteral("grabbing the keyboard"));
        Gui::Test::clickAt(figure(), pixelOf("IT"), Qt::RightButton);
        EXPECT_EQ(shown.count(), 1);
        EXPECT_TRUE(menu.isVisible());
        menu.hide();
    }
    // The topmost clicked component was selected first (decision U4).
    EXPECT_EQ(selection().selectedComponent(), &find("IT"));
    EXPECT_EQ(selection().selectedComponents().size(), 1U);
}

TEST_F(RocketPanelWindowTest, CaptureAsksWhereTheCaptureOfTheDesignViewGoes)
{
    // The footer's "Capture" (RocketPanel.showCaptureDesignViewDialog()): DesignViewCapture over
    // the window's services; here to the clipboard, at the figure holder's size.
    openProbeDesign();
    prompts().answerCaptureDestination(UserPrompts::CaptureDestination::COPY_TO_CLIPBOARD);
    panel().screenshotButton().click();
    const Gui::Test::ImageReadback clipboard = Gui::Test::readClipboardImage();
    QGuiApplication::clipboard()->clear();
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(prompts().prompts().front().kind,
              Gui::Test::ScriptedUserPrompts::Kind::CAPTURE_DESTINATION);
    EXPECT_TRUE(clipboard.valid);
    EXPECT_EQ(clipboard.size, panel().scrollArea().size());
}

/// OpenRocket's sixteen example designs.
class RocketPanelWindowExample : public RocketPanelWindowTest,
                                 public ::testing::WithParamInterface<QtRocket::Test::GoldenExample>
{ };

TEST_P(RocketPanelWindowExample, OpensWithItsDesignViewWithoutAQtWarning)
{
    Result<LoadedDocument> loaded = QtRocket::Test::loadGoldenExample(GetParam());
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    open(std::move(loaded->document));
    // The figure shows the design, the overlay its numbers; every view is painted (any Qt
    // warning on the way fails the test: GuiTestMain.cpp).
    EXPECT_FALSE(figure().figureGeometry().shapes().empty());
    QImage image(panel().size(), QImage::Format_ARGB32_Premultiplied);
    for (const FigureView view : RocketPanel::kViewTypes)
    {
        panel().setViewType(view);
        settle();
        QPainter painter(&image);
        panel().render(&painter);
    }
    // A click on the first stage's first component selects it in the tree.
    panel().setViewType(FigureView::SIDE);
    settle();
    ASSERT_GT(rocket().getChild(0).getChildCount(), 0U);
    const RocketComponent&      first = rocket().getChild(0).getChild(0);
    const std::optional<QPoint> pixel = Gui::Test::figurePixelOf(figure(), first);
    ASSERT_TRUE(pixel.has_value());
    Gui::Test::clickAt(figure(), pixel.value_or(QPoint()));
    EXPECT_EQ(selection().selectedComponent(), &first);
}

// ================================================= the 3D view (Milestone 6 run 4, part V2)

TEST_F(RocketPanelWindowTest, TheThreeDViewOutlinesTheTreesSelection)
{
    // valueChanged() and DesignPanel.highlightAssemblyChildren(): figure3d.setSelection() of the
    // tree's selection with the components below a selected stage; again after the tree changes
    // (the scene made again keeps it by id).
    openProbeDesign();
    show3D();
    selection().setSelectedComponent(find("BT1"));
    settle();
    EXPECT_EQ(outlined(), (std::vector<Uuid>{idOf("BT1")}));

    selection().setSelectedComponent(find("Sustainer"));
    settle();
    const std::vector<Uuid> stage = outlined();
    EXPECT_TRUE(holdsId(stage, idOf("NC")));
    EXPECT_TRUE(holdsId(stage, idOf("BT1")));
    EXPECT_TRUE(holdsId(stage, idOf("Fins")));
    EXPECT_TRUE(holdsId(stage, idOf("BT2")));

    // A change of the design makes the scene again; an undo replaces every component.
    selection().setSelectedComponent(find("BT2"));
    window().document().addUndoPosition("Lengthen");
    auto* const tube = dynamic_cast<SymmetricComponent*>(&find("BT2"));
    ASSERT_NE(tube, nullptr);
    tube->setLength(tube->getLength() * 2.0);
    settle();
    EXPECT_EQ(outlined(), (std::vector<Uuid>{idOf("BT2")}));
    window().document().undo();
    settle();
    EXPECT_EQ(idsOf(selection().selectedComponents()), (std::vector<Uuid>{idOf("BT2")}));
    EXPECT_EQ(outlined(), (std::vector<Uuid>{idOf("BT2")}));

    selection().clearComponentSelection();
    settle();
    EXPECT_TRUE(outlined().empty());
}

TEST_F(RocketPanelWindowTest, AComponentThatJoinsTheTreeAndTheSelectionIsOutlinedInThreeD)
{
    // The tree's highlight given again once the scene is made again after the change of the tree
    // (the view keeps only the selection of the components it drew): a component added and
    // selected at once is outlined as soon as the scene has it, while 3D shows and after a visit
    // to 2D.
    openProbeDesign();
    show3D();
    const RocketComponent& added = find("Sustainer").addChild(std::make_unique<BodyTube>());
    selection().setSelectedComponent(added);
    settle();
    EXPECT_EQ(outlined(), (std::vector<Uuid>{added.getId()}));

    panel().setViewType(FigureView::SIDE);
    settle();
    const RocketComponent& second = find("Sustainer").addChild(std::make_unique<BodyTube>());
    selection().setSelectedComponent(second);
    settle();
    show3D();
    EXPECT_EQ(outlined(), (std::vector<Uuid>{second.getId()}));
}

TEST_F(RocketPanelWindowTest, AClickOnTheThreeDViewSelectsInTheTree)
{
    // The 3D view's clicks through the design view's click rules with the component picked
    // (O-M6-20). The first one through the window, as the platform delivers it: the overlay above
    // the surface lets it through.
    openProbeDesign();
    show3D();
    const QPoint bt2 = scenePointOf("BT2");
    QTest::mouseClick(window().windowHandle(), Qt::LeftButton, {}, surface().mapTo(&window(), bt2));
    EXPECT_EQ(idsOf(selection().selectedComponents()), (std::vector<Uuid>{idOf("BT2")}));
    settle();
    EXPECT_EQ(outlined(), (std::vector<Uuid>{idOf("BT2")}));

    Gui::Test::clickAt(surface(), scenePointOf("NC"), Qt::LeftButton, Qt::ShiftModifier);
    EXPECT_EQ(idsOf(selection().selectedComponents()),
              (std::vector<Uuid>{idOf("BT2"), idOf("NC")}));
    Gui::Test::clickAt(surface(), bt2, Qt::LeftButton, Qt::ControlModifier);
    EXPECT_EQ(idsOf(selection().selectedComponents()), (std::vector<Uuid>{idOf("NC")}));

    // Nothing clicked: with Shift or Ctrl (Cmd) nothing changes (Java's Scene.updateSelection()
    // tells of no change; it takes Shift or Meta, QtRocket the 2D rules' modifiers); otherwise
    // the selection is cleared, whatever the button.
    const QPoint nothing = emptyScenePoint();
    Gui::Test::clickAt(surface(), nothing, Qt::LeftButton, Qt::ShiftModifier);
    EXPECT_EQ(idsOf(selection().selectedComponents()), (std::vector<Uuid>{idOf("NC")}));
    Gui::Test::clickAt(surface(), nothing, Qt::LeftButton, Qt::ControlModifier);
    EXPECT_EQ(idsOf(selection().selectedComponents()), (std::vector<Uuid>{idOf("NC")}));
    Gui::Test::clickAt(surface(), nothing, Qt::RightButton);
    EXPECT_TRUE(selection().selectedComponents().empty());
    selection().setSelectedComponent(find("NC"));
    Gui::Test::clickAt(surface(), nothing);
    EXPECT_TRUE(selection().selectedComponents().empty());
    settle();
    EXPECT_TRUE(outlined().empty());
    EXPECT_TRUE(requests().empty());
}

TEST_F(RocketPanelWindowTest, AClickOnAnExamplesComponentInThreeDFinishedSelectsIt)
{
    // OpenRocket's "A simple model rocket" in "3D Finished": a click on the nose cone, on the fin
    // set and on the body tube selects each in the tree (the CPU's pick of the view, ScenePicker).
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample("A simple model rocket.ork");
    ASSERT_NE(example, nullptr);
    Result<LoadedDocument> loaded = QtRocket::Test::loadGoldenExample(*example);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    open(std::move(loaded->document));
    panel().setDesignViewType(DesignViewType::FINISHED);
    settle();
    selectByThreeDClick("Nose cone");
    selectByThreeDClick("Trapezoidal fin set");
    selectByThreeDClick("Body tube");
}

TEST_F(RocketPanelWindowTest, ThreeDClicksInAMultiSelectionFollowTheTree)
{
    // OpenRocket bugs 119 and 120: the click rules get the one component picked, and the outline
    // follows the tree after every click.
    openProbeDesign();
    show3D();
    const QPoint                        bt1 = scenePointOf("BT1");
    const QPoint                        bt2 = scenePointOf("BT2");
    const std::vector<RocketComponent*> both{&find("BT1"), &find("BT2")};
    selection().setSelectedComponents(both);
    settle();
    EXPECT_EQ(outlined(), (std::vector<Uuid>{idOf("BT1"), idOf("BT2")}));

    // Bug 120: a plain click on BT1 inside the selection; the tree keeps both, so does the outline
    // (Java's outline shrank to BT1).
    Gui::Test::clickAt(surface(), bt1);
    EXPECT_EQ(idsOf(selection().selectedComponents()),
              (std::vector<Uuid>{idOf("BT1"), idOf("BT2")}));
    settle();
    EXPECT_EQ(outlined(), (std::vector<Uuid>{idOf("BT1"), idOf("BT2")}));

    // Bug 119: Shift+click on the selected BT2 takes BT2 out (Java took BT1 out).
    Gui::Test::clickAt(surface(), bt2, Qt::LeftButton, Qt::ShiftModifier);
    EXPECT_EQ(idsOf(selection().selectedComponents()), (std::vector<Uuid>{idOf("BT1")}));
    settle();
    EXPECT_EQ(outlined(), (std::vector<Uuid>{idOf("BT1")}));
}

TEST_F(RocketPanelWindowTest, ADoubleClickOrARightClickOnTheThreeDView)
{
    // As in 2D: a double-click on a selected component asks for its dialog (with Shift a
    // multi-edit); a right click selects the component and shows the component popup menu.
    openProbeDesign();
    show3D();
    const QPoint bt1 = scenePointOf("BT1");
    Gui::Test::clickAt(surface(), bt1);
    Gui::Test::secondClickAt(surface(), bt1);
    EXPECT_EQ(requests(), (std::vector<std::string>{"dialog BT1 []"}));
    requests().clear();
    Gui::Test::secondClickAt(surface(), scenePointOf("NC"), Qt::LeftButton, Qt::ShiftModifier);
    EXPECT_EQ(requests(), (std::vector<std::string>{"dialog NC [BT1]"}));

    QMenu&           menu = *design().rocketActions().contextMenu();
    const QSignalSpy shown(&menu, &QMenu::aboutToShow);
    {
        // The offscreen platform cannot raise the menu or grab the keyboard for it.
        const Gui::Test::ExpectedQtMessage noRaise(QStringLiteral("does not support raise"));
        const Gui::Test::ExpectedQtMessage noGrab(QStringLiteral("grabbing the keyboard"));
        Gui::Test::clickAt(surface(), scenePointOf("BT2"), Qt::RightButton);
        EXPECT_EQ(shown.count(), 1);
        EXPECT_TRUE(menu.isVisible());
        menu.hide();
    }
    EXPECT_EQ(idsOf(selection().selectedComponents()), (std::vector<Uuid>{idOf("BT2")}));
}

TEST_F(RocketPanelWindowTest, AThreeDClickOnAGoneComponentOrOnAnObjectOfNoComponent)
{
    // A click hands on ids: a component gone since does nothing; an object of no component (a
    // light visualizer's sun) takes the 2D figure's rule for a click on nothing and clears the
    // selection, also with Shift (a deviation: Java's Shift+click on a sun takes the first
    // selected component out of the tree, the mechanism of bug 119).
    openProbeDesign();
    show3D();
    selection().setSelectedComponent(find("BT1"));
    const View3DClick gone{.button         = Qt::LeftButton,
                           .clickCount     = 1,
                           .modifiers      = {},
                           .windowPosition = QPoint(10, 10),
                           .globalPosition = QPoint(10, 10),
                           .componentId    = Uuid::fromSigned(1, 2),
                           .objectId       = Uuid::fromSigned(3, 4)};
    Q_EMIT view().sceneClicked(gone);
    EXPECT_EQ(idsOf(selection().selectedComponents()), (std::vector<Uuid>{idOf("BT1")}));

    const View3DClick sun{.button         = Qt::LeftButton,
                          .clickCount     = 1,
                          .modifiers      = Qt::ShiftModifier,
                          .windowPosition = QPoint(10, 10),
                          .globalPosition = QPoint(10, 10),
                          .componentId    = std::nullopt,
                          .objectId       = Uuid::fromSigned(5, 6)};
    Q_EMIT view().sceneClicked(sun);
    EXPECT_TRUE(selection().selectedComponents().empty());
    settle();
    EXPECT_TRUE(outlined().empty());
}

INSTANTIATE_TEST_SUITE_P(Examples, RocketPanelWindowExample,
                         ::testing::ValuesIn(QtRocket::Test::goldenExamples()),
                         QtRocket::Test::goldenExampleTestName);

}  // namespace

}  // namespace QtRocket::Gui
