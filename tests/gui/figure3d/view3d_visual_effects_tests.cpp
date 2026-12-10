// The 3D view's visual effects in a design window (Milestone 6 run 4, O2): View settings' Advanced
// tab ("Show origin axes", "Show light visualizers", "Show rotation pivot") over the window's live
// 3D view on the tests' headless backend, and what the frames its surface records draw: the
// origin axes in the frame plan's ORIGIN_AXES pass, the light's visualizer in its ON_TOP_* passes,
// the pivot marker in POINT_OF_INTEREST. The dialog only sets the view's configuration and
// notifies it (DisplaySettingsDialog); the view's configuration listener makes the scene follow
// (View3D::followVisualEffects()), as Java's dialog does it itself. The tests are about a live
// view's effects, not the switch: a RocketPanel alone, without a design window, makes its 3D view
// live as go3D() does, through RocketPanel::makeView3D() and View3D::startRendering() (the switch
// through the view combo is figure/rocket_panel_3d_views_tests.cpp's).

#include <algorithm>
#include <vector>

#include <QCheckBox>
#include <QSize>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DSurface.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/LightVisualizer.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneObjectKind.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure3d/SceneSynchronizer.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"
#include "SceneSynchronizerTestSupport.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"

namespace QtRocket::Gui
{

namespace
{

using View3DVisualEffectsTest = Gui::Test::GuiTest;
using Gui::Test::ExampleDesign;
using Gui::Test::HeadlessView3DSurface;
using Gui::Test::settleSceneEvents;
using Check    = DisplaySettingsDialog::Check;
using PassKind = FramePlan::PassKind;

/// The size of the live 3D view (a few hundred pixels: the recorder's plans are cheap).
constexpr QSize kViewSize{400, 200};

/// The last frame the surface of @p view recorded (a test failure, and null, without one).
[[nodiscard]] const HeadlessView3DSurface::RecordedFrame* lastFrameOf(const View3D& view)
{
    const auto* const surface = dynamic_cast<const HeadlessView3DSurface*>(view.surface());
    if (surface == nullptr || surface->lastFrame() == nullptr)
    {
        ADD_FAILURE() << "no frame recorded";
        return nullptr;
    }
    return surface->lastFrame();
}

/// "A simple model rocket" in a design view whose 3D view is live on the headless backend, for
/// View settings over it (made, not shown: its check boxes are clicked as a user does).
class VisualEffectsWindow
{
public:
    VisualEffectsWindow()
    {
        m_panel.setView3DServices(m_services.services());
        View3D& view = m_panel.makeView3D();
        view.resize(kViewSize);
        view.startRendering();
        settleSceneEvents();
    }

    [[nodiscard]] Gui::Test::TestGuiServices& services() noexcept { return m_services; }
    [[nodiscard]] RocketPanel&                panel() noexcept { return m_panel; }
    /// The panel's live 3D view.
    [[nodiscard]] View3D& view() const
    {
        View3D* const view = m_panel.view3D();
        QTROCKET_ASSERT(view != nullptr);
        return *view;
    }
    /// The scene's synchronizer (made with the scene).
    [[nodiscard]] const SceneSynchronizer& synchronizer() const
    {
        const SceneSynchronizer* const synchronizer = view().sceneSynchronizer();
        QTROCKET_ASSERT(synchronizer != nullptr);
        return *synchronizer;
    }
    /// The design's body tube made longer: a rebuild of the scene's rocket objects.
    void lengthenTheBodyTube() const
    {
        dynamic_cast<BodyTube&>(Gui::Test::componentNamed(m_design.document(), "Body tube"))
            .setLength(0.4);
        settleSceneEvents();
    }
    /// How many frames the view's surface recorded.
    [[nodiscard]] int frames() const
    {
        const auto* const surface = dynamic_cast<const HeadlessView3DSurface*>(view().surface());
        return surface != nullptr ? surface->frameCount() : 0;
    }

private:
    Gui::Test::TestGuiServices m_services;
    ExampleDesign              m_design{ExampleDesign::kSimpleModelRocket};
    RocketPanel                m_panel{m_design.document(), m_services.preferences(), nullptr};
};

/// The kinds of the objects pass @p kind of @p frame draws, in its order.
[[nodiscard]] std::vector<SceneObjectKind> drawnKinds(
    const HeadlessView3DSurface::RecordedFrame& frame, PassKind kind)
{
    std::vector<SceneObjectKind> kinds;
    for (const FramePlan::Draw& draw : frame.plan.pass(kind).draws)
    {
        kinds.push_back(frame.objects.at(draw.object).getKind());
    }
    return kinds;
}

/// Ticks or unticks the check box @p check of @p dialog as a user does (a click when it is not
/// as asked), then lets the view's frame come.
void setChecked(const DisplaySettingsDialog& dialog, Check check, bool checked)
{
    QCheckBox& box = dialog.checkBox(check);
    ASSERT_TRUE(box.isEnabled());
    if (box.isChecked() != checked)
    {
        box.click();
    }
    settleSceneEvents();
}

TEST_F(View3DVisualEffectsTest, ShowOriginAxesPutsTheAxesIntoTheFrames)
{
    VisualEffectsWindow         window;
    const DisplaySettingsDialog dialog(window.panel(), window.services().services());
    ASSERT_TRUE(dialog.isLive());
    const HeadlessView3DSurface::RecordedFrame* frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    EXPECT_FALSE(frame->plan.runs(PassKind::ORIGIN_AXES));
    const int rebuilds = window.synchronizer().rebuildCount();

    setChecked(dialog, Check::ORIGIN_AXES, true);
    frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    EXPECT_TRUE(frame->plan.runs(PassKind::ORIGIN_AXES));
    EXPECT_EQ(drawnKinds(*frame, PassKind::ORIGIN_AXES),
              std::vector<SceneObjectKind>(3, SceneObjectKind::ORIGIN_AXIS));
    // The axes alone were made again (RocketMeshBuilder::rebuildOriginAxes()), not the rocket.
    EXPECT_EQ(window.synchronizer().originAxesRebuildCount(), 1);
    EXPECT_EQ(window.synchronizer().rebuildCount(), rebuilds);

    // A rebuild of the rocket keeps them (prepareSnapshot()).
    window.lengthenTheBodyTube();
    frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    EXPECT_GT(window.synchronizer().rebuildCount(), rebuilds);
    EXPECT_EQ(drawnKinds(*frame, PassKind::ORIGIN_AXES).size(), 3U);

    setChecked(dialog, Check::ORIGIN_AXES, false);
    frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    EXPECT_FALSE(frame->plan.runs(PassKind::ORIGIN_AXES));
    EXPECT_EQ(std::ranges::count_if(
                  frame->objects, [](const SceneObject& object) { return object.isOriginAxis(); }),
              0);
}

TEST_F(View3DVisualEffectsTest, ShowLightVisualizersDrawsTheSunOnTop)
{
    VisualEffectsWindow         window;
    const DisplaySettingsDialog dialog(window.panel(), window.services().services());
    const HeadlessView3DSurface::RecordedFrame* frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    EXPECT_TRUE(drawnKinds(*frame, PassKind::ON_TOP_OPAQUE).empty());

    setChecked(dialog, Check::LIGHT_VISUALIZERS, true);
    frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    // The thirteen parts, opaque, on top, in their order.
    EXPECT_EQ(drawnKinds(*frame, PassKind::ON_TOP_OPAQUE),
              std::vector<SceneObjectKind>(LightVisualizer::kDirectionalParts,
                                           SceneObjectKind::LIGHT_VISUALIZER));
    const Scene3DOrchestrator* const scene = window.view().orchestrator();
    ASSERT_NE(scene, nullptr);
    const std::vector<Uuid> parts = scene->lightVisualizerParts(0);
    ASSERT_EQ(parts.size(), LightVisualizer::kDirectionalParts);

    // A rebuild of the rocket keeps them, with their ids.
    window.lengthenTheBodyTube();
    EXPECT_EQ(scene->lightVisualizerParts(0), parts);
    frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    EXPECT_EQ(drawnKinds(*frame, PassKind::ON_TOP_OPAQUE).size(),
              LightVisualizer::kDirectionalParts);

    setChecked(dialog, Check::LIGHT_VISUALIZERS, false);
    frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    EXPECT_TRUE(drawnKinds(*frame, PassKind::ON_TOP_OPAQUE).empty());
    EXPECT_TRUE(scene->lightVisualizerParts(0).empty());
}

TEST_F(View3DVisualEffectsTest, ShowRotationPivotRunsThePointOfInterest)
{
    VisualEffectsWindow         window;
    const DisplaySettingsDialog dialog(window.panel(), window.services().services());
    const HeadlessView3DSurface::RecordedFrame* frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    EXPECT_FALSE(frame->plan.runs(PassKind::POINT_OF_INTEREST));
    const int frames = window.frames();

    setChecked(dialog, Check::CAMERA_POINT_OF_INTEREST, true);
    frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    EXPECT_GT(window.frames(), frames);
    EXPECT_TRUE(frame->plan.runs(PassKind::POINT_OF_INTEREST));
    // Nothing else of the scene changed.
    EXPECT_FALSE(frame->plan.runs(PassKind::ORIGIN_AXES));
    EXPECT_TRUE(drawnKinds(*frame, PassKind::ON_TOP_OPAQUE).empty());

    setChecked(dialog, Check::CAMERA_POINT_OF_INTEREST, false);
    frame = lastFrameOf(window.view());
    ASSERT_NE(frame, nullptr);
    EXPECT_FALSE(frame->plan.runs(PassKind::POINT_OF_INTEREST));
}

TEST_F(View3DVisualEffectsTest, TheDesignsStoredSettingsShowFromTheFirstFrame)
{
    // A design whose 3D settings show the axes, the visualizer and the pivot (its document
    // preferences, as View settings stores them): the scene has them when it is made.
    Gui::Test::TestGuiServices services;
    const ExampleDesign        design(ExampleDesign::kSimpleModelRocket);
    View3DPreferences::Values  values   = View3DPreferences::load(services.preferences());
    values.originAxesVisible            = true;
    values.lightVisualizersVisible      = true;
    values.cameraPointOfInterestVisible = true;
    View3DPreferences::saveToDocument(design.document().getDocumentPreferences(),
                                      services.preferences(), values);
    View3D view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    settleSceneEvents();
    const HeadlessView3DSurface::RecordedFrame* const frame = lastFrameOf(view);
    ASSERT_NE(frame, nullptr);
    EXPECT_EQ(drawnKinds(*frame, PassKind::ORIGIN_AXES).size(), 3U);
    EXPECT_EQ(drawnKinds(*frame, PassKind::ON_TOP_OPAQUE).size(),
              LightVisualizer::kDirectionalParts);
    EXPECT_TRUE(frame->plan.runs(PassKind::POINT_OF_INTEREST));
    // The visualizer first (Scene's constructor), the axes after the rocket's objects.
    ASSERT_FALSE(frame->objects.empty());
    EXPECT_EQ(frame->objects.front().getKind(), SceneObjectKind::LIGHT_VISUALIZER);
    EXPECT_TRUE(frame->objects.back().isOriginAxis());
}

}  // namespace

}  // namespace QtRocket::Gui
