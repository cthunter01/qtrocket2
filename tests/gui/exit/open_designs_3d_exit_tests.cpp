// The exit suite of Milestone 6's 3D view on the tests' headless backend (plan section 13.6's exit
// E2, OpenDesigns3DExitGolden; the tests-exit scout's section 2, E3; Milestone 6 run 4, part E1):
// the 66 designs of OpenDesignsExitGolden (exit/OpenDesigns.h: OpenRocket's sixteen examples, the
// 49 re-saves of its golden harness and the design its GUI built from scratch), each opened through
// File > Open of a New design's window (exit/OpenDesignWindows.h), as a user opens it, in a window
// whose design view's figure holder is the pins' window of 800 x 400 (the window resized and its
// divider moved as a user drags them), its view combo box switched as a user switches it to
// "3D Figure", "3D Unfinished" and "3D Finished" in turn, the 3D view on the tests' 3D backend
// (HeadlessView3DBackend: no OpenGL; its surface records the frame plans the application's
// renderer would draw, with the objects they were made from):
// - in each mode: the design view shows its 3D view, live and rendering, on a surface of 800 x 400
//   (window and framebuffer); the last frame is of the mode chosen, of that size, of the scene's
//   objects, whose meshes hold finite positions (a scene built from a settled design: the 2D
//   figure, shown first, read the design); the camera and the scene are the pins' after the scene
//   was made (figure3d-scene's step "initial", ScenePinsProbe: the camera fitted to the rocket at
//   800 x 400, its settings the preferences' defaults; sceneCameraDifferences(), O-M6-12's
//   tolerances), unchanged by the switches; the ribbon is the 3D view's (the pan button enabled,
//   the rotation control disabled, the calipers off with their toggle disabled and their ribbon
//   hidden, the zoom on the 3D camera, fitting); the overlay (View3DOverlay, OpenRocket bug 118's
//   fix) shows over the live scene and paints the texts the 2D figure's overlay paints (the design
//   view's RocketInfo as over the 2D figure, the same size and font), in the 3D text colour
//   (DesignViewColors' TEXT_3D: the design's, the application's default, else the theme's), not
//   the 2D one (the windows' preferences set the application's default 2D text colour apart from
//   it: an overlay painted in the 2D colour, OpenRocket bug 118, would show);
// - the frame plans of the three modes, with the objects they were made from, are the
//   figure3d-materials pins of the design (figure3DMaterialRecordOf(): the objects grouped per
//   component and material role with their instances, materials, bindings and draws in each mode,
//   the motors' identities; materialObjectsDifferences() and figure3DMaterialMotorDifferences()
//   after figure3DMaterialPinsWithoutIgnoredDecals(), the M notes' recipe), in the design's
//   selected flight configuration;
// - the scene's pick at the window point of every robust pick sample of the pins (the component
//   and the hit's distance, scenePickSampleDifferences()) is the pinned one, and a click there on
//   the 3D view's surface, for a few of them (kClickedSamples: the first, the middle and the last),
//   selects that component alone in the component tree (RocketPanel's click rules with the picked
//   component, O-M6-20, OpenRocket bugs 119 and 120) and the next frame outlines it;
// - back in the side view: the 2D figure, the ribbon as in 2D;
// - nothing is asked after File > Open, no Qt warning, no error report (GuiTest).
// A difference from the pins that is one of QtRocket's fixes of OpenRocket's bugs (104-121, 125) is
// already in the pins (their toolFixes); any other is a defect.
//
// The environment of the windows is that of OpenDesignsExitGolden (DesignFileEnvironment with the
// six component presets of the example designs over the bundled motors, TestRockets' seven for a
// test rocket's re-save; OpenRocket's built-in materials; the scripted questions; the simulations'
// executor that never runs a job and the design view's estimate off), with the tests' 3D backend
// and a default 2D text colour of the application's own (kTwoDTextColour): the pins' preferences
// are those defaults (no pin depends on a text colour). One test per design (its three modes in one
// process, the design opened once): 66 tests, which compare 1049 objects, 329 pick samples and 195
// clicks. They took 36 s of processes in a debug build (16 s in one process) and 160 s in the asan
// preset's run of every test (1.0 to 5.7 s a design): a process per test costs little.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QComboBox>
#include <QGuiApplication>
#include <QList>
#include <QPainter>
#include <QPoint>
#include <QSize>
#include <QSplitter>
#include <QStackedWidget>
#include <QString>
#include <QToolButton>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "HeadlessView3DSurface.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/ScenePicker.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/figure/CaliperManager.h"
#include "QtRocket/gui/figure/CaliperRibbonPanel.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/DesignViewZoomModel.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketInfo.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"  // IWYU pragma: keep (to QWidget*)
#include "QtRocket/gui/figure/ScopedRocketInfoView.h"
#include "QtRocket/gui/figure/View3DOverlay.h"
#include "QtRocket/gui/figure/ViewRotationControl.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/gui/widgets/ThemedToggleButton.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "exit/OpenDesignWindows.h"
#include "exit/OpenDesigns.h"
#include "figure/FigureMouse.h"
#include "figure/RecordingPaintDevice.h"
#include "figure/RocketPanel3DTestSupport.h"
#include "figure3d/Figure3DMaterialPinChecks.h"
#include "figure3d/Figure3DMaterialPins.h"
#include "figure3d/Figure3DMaterialSupport.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "figure3d/Figure3DScenePins.h"
#include "figure3d/Figure3DSceneSupport.h"
#include "file/DesignFileEnvironment.h"

namespace QtRocket::Gui
{

namespace
{

using Differences = std::vector<std::string>;
using Gui::Test::OpenDesign;
using Gui::Test::settleWindows;
using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::MaterialPinMode;
using RecordedFrame = Gui::Test::HeadlessView3DSurface::RecordedFrame;

/// The pins' window and framebuffer (figure3d-scene's ScenePinsProbe and figure3d-materials'
/// frames: 800 x 400): the size of the figure holder, where the 3D view shows.
constexpr QSize kSceneSize{QtRocket::Test::kSceneRunWindowWidth,
                           QtRocket::Test::kSceneRunWindowHeight};

/// The step of figure3d-scene after which the scene is made and fitted, and its picks.
constexpr std::string_view kInitialStep = "initial";

/// How many of the pinned pick samples a test clicks: the first, the middle and the last.
constexpr std::size_t kClickedSamples = 3;

/// The application's default 2D text colour of the windows (GuiPreferenceKeys::kDefault2dTextColor,
/// "R,G,B"): another than the 3D text colour the overlay paints in (the theme's text colour, as no
/// design stores a text colour and the 3D default is unset), so that the 2D one is told from it.
constexpr std::string_view kTwoDTextColour = "20,40,200";

/// A 3D view of the view combo box with its mode and the pins' name of it.
struct ThreeDView
{
    DesignViewType  type;
    RenderMode      mode;
    MaterialPinMode pinMode;
};

/// The 3D views in the order the tests choose them (the combo box's).
constexpr std::array kThreeDViews{
    ThreeDView{.type    = DesignViewType::FIGURE_3D,
               .mode    = RenderMode::XRAY,
               .pinMode = MaterialPinMode::XRAY},
    ThreeDView{.type    = DesignViewType::UNFINISHED,
               .mode    = RenderMode::UNFINISHED,
               .pinMode = MaterialPinMode::UNFINISHED},
    ThreeDView{.type    = DesignViewType::FINISHED,
               .mode    = RenderMode::FINISHED,
               .pinMode = MaterialPinMode::FINISHED},
};

void appendAll(Differences& out, const Differences& differences)
{
    out.insert(out.end(), differences.begin(), differences.end());
}

/// The services of the windows (OpenDesignsExitGolden's DesignServices, with the tests' 3D
/// backend): a DesignFileEnvironment with the six component presets of the example designs over
/// @p motors, OpenRocket's built-in materials, the environment's presets, the scripted questions,
/// the simulations' executor that never runs a job, the design view's estimate off, the
/// application's default 2D text colour kTwoDTextColour, and a HeadlessView3DBackend over the
/// environment's preferences (whose "Enable 3D Graphics" is unset: the 3D views offered).
class Design3DServices
{
public:
    explicit Design3DServices(const ThrustCurveMotorSetDatabase& motors)
      : m_environment(DesignFileEnvironment::Presets::EXAMPLES, motors),
        m_backend(m_environment.preferences()),
        m_services(m_environment.preferences(), m_materials, motors, m_environment.presets(),
                   m_environment.context(), m_prompts)
    {
        addBuiltinMaterials(m_materials);
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        m_environment.preferences().putString(GuiPreferenceKeys::kDefault2dTextColor,
                                              kTwoDTextColour);
        m_services.setSimulationExecutor(&m_executor);
        m_services.setView3DBackend(&m_backend);
    }

    [[nodiscard]] const GuiServices&              services() const noexcept { return m_services; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return m_prompts; }
    [[nodiscard]] const Preferences&              preferences() const noexcept
    {
        return m_environment.preferences();
    }
    [[nodiscard]] const Gui::Test::HeadlessView3DBackend& backend() const noexcept
    {
        return m_backend;
    }

private:
    DesignFileEnvironment               m_environment;
    MaterialStorage                     m_materials;
    Gui::Test::ScriptedUserPrompts      m_prompts;
    Gui::Test::ManualSimulationExecutor m_executor{
        Gui::Test::ManualSimulationExecutor::Mode::NEVER};
    Gui::Test::HeadlessView3DBackend m_backend;
    GuiServices                      m_services;
};

/// The pins of a design: figure3d-materials' and figure3d-scene's (each family's index and the
/// design's own document, its example's for an example's re-save).
struct DesignPins
{
    Result<QtRocket::Test::Figure3DMaterialPins> materials;
    Result<QtRocket::Test::Figure3DScenePins>    scene;
};

[[nodiscard]] DesignPins designPinsOf(std::string_view design)
{
    return {.materials = QtRocket::Test::loadFigure3DMaterialDesignPins(
                QtRocket::Test::figure3DMaterialPinsDirectory(), design),
            .scene = QtRocket::Test::loadFigure3DSceneDesignPins(
                QtRocket::Test::figure3DScenePinsDirectory(), design)};
}

/// A design's components in tree order (the pins' "tree" indices: the rocket 0, then depth-first
/// pre-order) and each one's index by its id.
class TreeOrder
{
public:
    explicit TreeOrder(const Rocket& rocket)
    {
        for (const RocketComponent& component : rocket.subtree(true))
        {
            m_indices.emplace(component.getId(), m_components.size());
            m_components.push_back(&component);
        }
    }

    [[nodiscard]] std::span<const RocketComponent* const> components() const noexcept
    {
        return m_components;
    }

    /// The tree index of the component @p id, or nullopt for none of the tree's.
    [[nodiscard]] std::optional<std::size_t> indexOf(const Uuid& id) const
    {
        const auto found = m_indices.find(id);
        return found == m_indices.end() ? std::nullopt : std::optional(found->second);
    }

    /// The component at the tree index @p index, or null.
    [[nodiscard]] const RocketComponent* at(std::size_t index) const
    {
        return index < m_components.size() ? m_components.at(index) : nullptr;
    }

private:
    std::vector<const RocketComponent*> m_components;
    std::map<Uuid, std::size_t>         m_indices;
};

/// The design view of @p window (every design window has one).
[[nodiscard]] RocketPanel& rocketPanelOf(const MainWindow& window)
{
    RocketPanel* const panel = window.componentRocketPanel();
    QTROCKET_ASSERT(panel != nullptr);
    return *panel;
}

/// The size of the figure holder's contents of @p panel, where the 3D view shows (go3D: the 3D
/// view at the holder's contents rectangle).
[[nodiscard]] QSize figureSizeOf(const RocketPanel& panel)
{
    return panel.figureHolder().contentsRect().size();
}

/// Sizes @p window as a user does, so that the figure holder of its design view @p panel is
/// @p size: the window resized by the difference (twice the height's, of which the window's split
/// pane gives the design view half, MainWindow::kResizeWeight), then the split pane's divider
/// moved by what remains of the height; whether the holder has the size then.
[[nodiscard]] bool sizeFigureHolder(MainWindow& window, const RocketPanel& panel, QSize size)
{
    constexpr int kRounds = 3;
    for (int round = 0; round < kRounds && figureSizeOf(panel) != size; ++round)
    {
        const QSize missing = size - figureSizeOf(panel);
        window.resize(window.width() + missing.width(),
                      window.height() + (2 * std::max(missing.height(), 0)));
        settleWindows();
        QSplitter* const splitter = window.splitter();
        QTROCKET_ASSERT(splitter != nullptr && splitter->count() == 2);
        const int  height = size.height() - figureSizeOf(panel).height();
        QList<int> sizes  = splitter->sizes();
        sizes[0] -= height;
        sizes[1] += height;
        splitter->setSizes(sizes);
        settleWindows();
    }
    return figureSizeOf(panel) == size;
}

/// Chooses @p type in the view combo box of @p panel as a user does, then settles.
void chooseView(const RocketPanel& panel, DesignViewType type)
{
    const int index = panel.viewSelector().findText(RocketPanel::viewTypeText(type));
    ASSERT_GE(index, 0) << QtStrings::toUtf8(RocketPanel::viewTypeText(type));
    Gui::Test::chooseItem(panel.viewSelector(), index);
    settleWindows();
}

/// The headless surface of @p view, or null.
[[nodiscard]] const Gui::Test::HeadlessView3DSurface* headlessSurfaceOf(const View3D& view)
{
    return dynamic_cast<const Gui::Test::HeadlessView3DSurface*>(view.surface());
}

/// The differences of the views of @p panel from a 3D view shown in @p mode: shown, live and
/// rendering in the figure holder, its surface of the pins' size, its last frame of @p mode and of
/// that size, its zoom the design view's (fitting).
void appendShownViewMismatches(const RocketPanel& panel, RenderMode mode, std::string_view what,
                               Differences& out)
{
    const View3D* const view = panel.view3D();
    if (!panel.is3D() || view == nullptr || panel.figureHolder().currentWidget() != view)
    {
        out.push_back(std::format("{}: the 3D view is not shown", what));
        return;
    }
    if (!view->isLive() || !view->isRendering() || view->renderMode() != mode)
    {
        out.push_back(std::format("{}: the 3D view is not live, rendering in its mode", what));
    }
    const Gui::Test::HeadlessView3DSurface* const surface = headlessSurfaceOf(*view);
    if (surface == nullptr || surface->size() != kSceneSize)
    {
        out.push_back(std::format("{}: no surface of 800 x 400", what));
        return;
    }
    const RecordedFrame* const frame = surface->lastFrame();
    if (frame == nullptr || frame->plan.mode() != mode ||
        frame->plan.frame().framebufferWidth != kSceneSize.width() ||
        frame->plan.frame().framebufferHeight != kSceneSize.height())
    {
        out.push_back(std::format("{}: no frame of 800 x 400 in the mode", what));
    }
    if (!panel.zoomModel().shows3D() || !view->isZoomFitting())
    {
        out.push_back(std::format("{}: the zoom is not the 3D view's, fitting", what));
    }
}

/// The differences of @p panel's ribbon from the 3D view's (go3D(): the pan button enabled, the
/// rotation control disabled, the calipers off, their toggle disabled and up, their ribbon hidden)
/// or, with @p threeD false, the 2D figure's as opened (the pan button disabled, the rotation and
/// the calipers' toggle enabled, the calipers off).
void appendRibbonMismatches(const RocketPanel& panel, bool threeD, std::string_view what,
                            Differences& out)
{
    if (panel.panViewButton().isEnabled() != threeD ||
        panel.rotationControl().isEnabled() == threeD ||
        panel.showCalipersButton().isEnabled() == threeD)
    {
        out.push_back(
            std::format("{}: the pan button, the rotation or the calipers' toggle is "
                        "not as in {}",
                        what, threeD ? "3D" : "2D"));
    }
    if (panel.showCalipersButton().isChecked() || panel.calipers().isEnabled() ||
        !panel.caliperRibbonPanel().isHidden())
    {
        out.push_back(std::format("{}: the calipers are on", what));
    }
}

/// The texts @p info paints over the 2D figure (the 2D overlay's) in @p overlay's rectangle with
/// its font.
[[nodiscard]] std::vector<QString> twoDimensionalTextsOf(RocketInfo&          info,
                                                         const View3DOverlay& overlay)
{
    Gui::Test::RecordingPaintDevice device(overlay.size());
    {
        const ScopedRocketInfoView twoD(info, false);
        QPainter                   painter(&device);
        painter.setFont(overlay.font());
        info.paint(painter, 1.0, overlay.rect());
    }
    return Gui::Test::paintedTextsOf(Gui::Test::joinTextRuns(device.records()));
}

/// The colour of the first text of @p records (the rocket's name), invalid without one.
[[nodiscard]] QColor firstTextColourOf(const std::vector<Gui::Test::RecordedPaint>& records)
{
    const auto text = std::ranges::find(records, Gui::Test::RecordedPaint::Kind::TEXT,
                                        &Gui::Test::RecordedPaint::kind);
    return text == records.end() ? QColor() : text->pen.color();
}

/// The differences of @p panel's 3D overlay from the 2D figure's: shown over the live scene,
/// painting the texts the 2D overlay paints, in the 3D text colour (DesignViewColors' TEXT_3D),
/// not in the 2D one (TEXT_2D, which the windows' preferences set apart: kTwoDTextColour).
void appendOverlayMismatches(const RocketPanel& panel, const Preferences& preferences,
                             std::string_view what, Differences& out)
{
    View3DOverlay* const overlay = panel.view3DOverlay();
    if (overlay == nullptr || !overlay->isVisible() || !overlay->showsScene())
    {
        out.push_back(std::format("{}: the overlay does not show the scene", what));
        return;
    }
    RocketInfo& info = panel.physics().info();
    if (!info.is3DView())
    {
        out.push_back(std::format("{}: the overlay's information is not the 3D view's", what));
    }
    const std::vector<Gui::Test::RecordedPaint> painted = Gui::Test::overlayPaintOf(*overlay);
    const std::vector<QString>                  texts   = Gui::Test::paintedTextsOf(painted);
    if (texts.empty() || texts != twoDimensionalTextsOf(info, *overlay))
    {
        out.push_back(std::format("{}: the overlay paints {} texts, not the 2D overlay's", what,
                                  texts.size()));
    }
    const QColor colour =
        DesignViewColors::shownColor(panel.document().getDocumentPreferences(), preferences,
                                     DesignViewColors::Item::TEXT_3D, QGuiApplication::palette());
    if (firstTextColourOf(painted) != colour)
    {
        out.push_back(std::format("{}: the overlay's text is not in the 3D text colour {}", what,
                                  QtStrings::toUtf8(colour.name(QColor::HexArgb))));
    }
    const QColor twoDColour =
        DesignViewColors::shownColor(panel.document().getDocumentPreferences(), preferences,
                                     DesignViewColors::Item::TEXT_2D, QGuiApplication::palette());
    if (firstTextColourOf(painted) == twoDColour)
    {
        out.push_back(std::format("{}: the overlay's text is in the 2D text colour {}", what,
                                  QtStrings::toUtf8(twoDColour.name(QColor::HexArgb))));
    }
}

/// The differences of the 3D settings of @p scene from @p run's (the preferences' defaults: the
/// quality, "Rotate rocket when dragging" and the drag sensitivity).
void appendSettingsMismatches(const Scene3DOrchestrator&         scene,
                              const QtRocket::Test::SceneRunPin& run, std::string_view what,
                              Differences& out)
{
    const RenderingConfiguration&      configuration = scene.getRenderingConfiguration();
    const std::optional<RenderQuality> quality =
        QtRocket::Test::renderQualityNamed(run.settings.quality);
    if (!quality.has_value() || configuration.getQuality().getQuality() != *quality)
    {
        out.push_back(std::format("{}: the quality is not {}", what, run.settings.quality));
    }
    const VisualEffectsSettings& effects = configuration.getVisualEffects();
    if (effects.isRotateRocketOnDrag() != run.settings.rotateRocketOnDrag ||
        effects.getDragRotationSensitivity() != static_cast<float>(run.settings.dragSensitivity))
    {
        out.push_back(std::format("{}: another drag rotation", what));
    }
}

/// The differences of @p view's camera and scene from @p run's after the step "initial" (the
/// scene made at 800 x 400 and fitted, then a frame).
void appendCameraMismatches(const View3D& view, const QtRocket::Test::SceneRunPin& run,
                            std::string_view what, Differences& out)
{
    const Scene3DOrchestrator* const            scene   = view.orchestrator();
    const QtRocket::Test::SceneCameraPin* const initial = run.step(kInitialStep);
    if (scene == nullptr || initial == nullptr)
    {
        out.push_back(std::format("{}: no scene or no initial step", what));
        return;
    }
    appendAll(out, QtRocket::Test::sceneCameraDifferences(
                       *initial, QtRocket::Test::sceneCameraValuesOf(*scene), what));
}

/// The objects of @p objects whose meshes hold a position that is not finite ("<index>").
void appendNonFiniteMeshes(std::span<const SceneObject> objects, std::string_view what,
                           Differences& out)
{
    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        const std::shared_ptr<const Mesh>& mesh = objects[index].getMesh();
        if (mesh != nullptr && !std::ranges::all_of(mesh->vertices(), [](const MeshVertex& vertex) {
                return std::isfinite(vertex.position.x) && std::isfinite(vertex.position.y) &&
                       std::isfinite(vertex.position.z);
            }))
        {
            out.push_back(std::format("{}: the mesh of object {} is not finite", what, index));
        }
    }
}

/// The picks of a design's scene at the robust pick samples of the pins (figure3d-scene's step
/// "initial").
class SamplePicks
{
public:
    SamplePicks(const View3D& view, const TreeOrder& tree) : m_view(&view), m_tree(&tree) { }

    /// The window point of the centre of @p sample's cell.
    [[nodiscard]] static QPoint pointOf(const QtRocket::Test::ScenePickSamplePin& sample)
    {
        const auto [x, y] = QtRocket::Test::scenePickCellCentre(sample.row, sample.column);
        return {x, y};
    }

    /// The differences of the view's picks at the samples of @p pick from the pinned ones (the
    /// component, the hit's distance); the number of samples.
    std::size_t appendMismatches(const QtRocket::Test::ScenePickPin& pick, std::string_view what,
                                 Differences& out) const
    {
        const Scene3DOrchestrator* const scene = m_view->orchestrator();
        if (scene == nullptr)
        {
            out.push_back(std::format("{}: no scene", what));
            return 0;
        }
        const ScenePicker picker(scene->getObjects());
        for (const QtRocket::Test::ScenePickSamplePin& sample : pick.samples)
        {
            const QPoint                           point = pointOf(sample);
            const std::optional<ScenePicker::Pick> picked =
                picker.pickAt(point.x(), point.y(), scene->getViewport(), scene->getCamera());
            const std::optional<std::size_t> tree =
                picked.has_value() && picked->componentId.has_value()
                    ? m_tree->indexOf(*picked->componentId)
                    : std::nullopt;
            appendAll(out, QtRocket::Test::scenePickSampleDifferences(
                               sample, tree, picked.has_value() ? picked->distance : 0.0F, what));
        }
        return pick.samples.size();
    }

private:
    const View3D*    m_view;
    const TreeOrder* m_tree;
};

/// The samples of @p samples a test clicks: the first, the middle and the last (each once).
[[nodiscard]] std::vector<QtRocket::Test::ScenePickSamplePin> clickedSamplesOf(
    std::span<const QtRocket::Test::ScenePickSamplePin> samples)
{
    std::vector<QtRocket::Test::ScenePickSamplePin> clicked;
    if (samples.empty())
    {
        return clicked;
    }
    for (const std::size_t index : {std::size_t{0}, samples.size() / 2, samples.size() - 1})
    {
        if (clicked.size() < kClickedSamples &&
            std::ranges::none_of(clicked, [&samples, index](const auto& sample) {
                return sample.tree == samples[index].tree;
            }))
        {
            clicked.push_back(samples[index]);
        }
    }
    return clicked;
}

/// The ids of @p components, in their order.
[[nodiscard]] std::vector<Uuid> idsOf(const std::vector<RocketComponent*>& components)
{
    std::vector<Uuid> ids;
    ids.reserve(components.size());
    for (const RocketComponent* const component : components)
    {
        ids.push_back(component->getId());
    }
    return ids;
}

/// Whether the outline pass of @p frame runs and draws exactly the objects of the component @p id,
/// in the scene's order (its own objects and, for a mount, its motors': SceneObject::
/// getComponentId()).
[[nodiscard]] bool outlinesOnly(const RecordedFrame& frame, const Uuid& id)
{
    std::vector<std::size_t> objects;
    for (std::size_t index = 0; index < frame.objects.size(); ++index)
    {
        if (frame.objects[index].getComponentId() == id)
        {
            objects.push_back(index);
        }
    }
    const FramePlan::Pass&   outline = frame.plan.pass(FramePlan::PassKind::OUTLINE);
    std::vector<std::size_t> drawn;
    drawn.reserve(outline.draws.size());
    for (const FramePlan::Draw& draw : outline.draws)
    {
        drawn.push_back(draw.object);
    }
    return outline.runs && !objects.empty() && drawn == objects;
}

/// The differences after a click on @p panel's 3D view at @p sample's window point: the tree
/// selects its component alone, and the next frame outlines it alone (the selected objects, which
/// the outline pass draws).
void appendClickMismatches(const RocketPanel& panel, const DesignPanel& design,
                           const TreeOrder& tree, const QtRocket::Test::ScenePickSamplePin& sample,
                           std::string_view what, Differences& out)
{
    const RocketComponent* const component = tree.at(sample.tree);
    const View3D* const          view      = panel.view3D();
    View3DSurface* const         surface   = view != nullptr ? view->surface() : nullptr;
    if (component == nullptr || surface == nullptr)
    {
        out.push_back(std::format("{}: no component {} or no surface", what, sample.tree));
        return;
    }
    const std::string where =
        std::format("{} click on {} '{}'", what, sample.tree, component->getName());
    Gui::Test::clickAt(surface->widget(), SamplePicks::pointOf(sample));
    const std::vector<Uuid> expected{component->getId()};
    if (idsOf(design.selection().selectedComponents()) != expected)
    {
        out.push_back(std::format("{}: the tree does not select it alone", where));
    }
    settleWindows();
    // The frame taken once (GCC's -Wnull-dereference cannot tell that two calls give one pointer).
    const Gui::Test::HeadlessView3DSurface* const headless = headlessSurfaceOf(*view);
    const RecordedFrame* const frame = headless != nullptr ? headless->lastFrame() : nullptr;
    if (frame == nullptr || Gui::Test::outlinedComponentsOf(*frame) != expected ||
        !outlinesOnly(*frame, component->getId()))
    {
        out.push_back(std::format("{}: the next frame does not outline it alone", where));
    }
}

/// The frame plans of the three modes, with the objects they were made from.
using ModeFrames = std::map<MaterialPinMode, RecordedFrame>;

/// The differences of @p frames (each mode's last frame of the scene of @p tree's design) from the
/// design's figure3d-materials pins @p pin (the M notes' recipe: the record of the objects of the
/// first mode's frame with every mode's plan, against the pins without the decals QtRocket's
/// loader ignores). The number of objects of the record.
std::size_t appendMaterialMismatches(const ModeFrames& frames, const TreeOrder& tree,
                                     const QtRocket::Test::MaterialDesignPin& pin,
                                     std::string_view design, Differences& out)
{
    if (frames.size() != kThreeDViews.size())
    {
        out.push_back(std::format("{}: {} modes recorded", design, frames.size()));
        return 0;
    }
    std::map<MaterialPinMode, FramePlan> plans;
    for (const auto& [mode, frame] : frames)
    {
        plans.emplace(mode, frame.plan);
    }
    const std::vector<SceneObject>& objects = frames.at(kThreeDViews.front().pinMode).objects;
    const QtRocket::Test::Figure3DMaterialRecord record =
        QtRocket::Test::figure3DMaterialRecordOf(objects, plans, tree.components());
    for (const std::string& problem : record.problems)
    {
        out.push_back(std::format("{}: {}", design, problem));
    }
    const std::vector<QtRocket::Test::MaterialObjectPin> expected =
        QtRocket::Test::figure3DMaterialPinsWithoutIgnoredDecals(pin.objects, design, out);
    appendAll(out, QtRocket::Test::materialObjectsDifferences(expected, record.objects, design));
    appendAll(out, QtRocket::Test::figure3DMaterialMotorDifferences(expected, record, design));
    return record.objects.size();
}

/// The fixture: the windows of the application over Design3DServices, the design of the test's
/// parameter opened through File > Open of a New design's window (open()).
class OpenDesigns3DExitGolden : public Gui::Test::GuiTest,
                                public ::testing::WithParamInterface<OpenDesign>
{
protected:
    void TearDown() override
    {
        // The windows (with the documents) go before the services.
        m_windows  = nullptr;
        m_services = nullptr;
        GuiTest::TearDown();
    }

    /// Opens the design of the test through File > Open of a New design's window and returns
    /// the window it opened in; null (with a test failure) when none opened.
    MainWindow* open()
    {
        const OpenDesign& design = GetParam();
        m_services = std::make_unique<Design3DServices>(Gui::Test::openDesignMotors(design));
        m_windows  = std::make_unique<Gui::Test::OpenDesignWindows>(m_services->services());
        return m_windows->openThroughFileOpen(design.file, m_services->prompts());
    }

    [[nodiscard]] const Gui::Test::ScriptedUserPrompts& prompts() const
    {
        return m_services->prompts();
    }
    [[nodiscard]] const Preferences& preferences() const { return m_services->preferences(); }
    [[nodiscard]] const Gui::Test::HeadlessView3DBackend& backend() const
    {
        return m_services->backend();
    }

private:
    std::unique_ptr<Design3DServices>             m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
};

/// What a test compares a design's window with, and what it found.
class ThreeDViewsCheck
{
public:
    ThreeDViewsCheck(const OpenDesign& design, const MainWindow& window,
                     const QtRocket::Test::MaterialDesignPin& materials,
                     const QtRocket::Test::SceneRunPin& run, const Preferences& preferences)
      : m_design(&design),
        m_panel(&rocketPanelOf(window)),
        m_designPanel(window.componentDesignPanel()),
        m_materials(&materials),
        m_run(&run),
        m_preferences(&preferences),
        m_tree(window.document().getRocket())
    {
        QTROCKET_ASSERT(m_designPanel != nullptr);
    }

    /// The whole check: each 3D view chosen in turn and compared, the materials of their frames,
    /// the picks and the clicks in the last, then the side view again.
    void run()
    {
        for (const ThreeDView& view : kThreeDViews)
        {
            show(view);
        }
        compareMaterials();
        comparePicksAndClicks();
        returnToTwoD();
    }

    [[nodiscard]] const Differences& differences() const noexcept { return m_out; }
    /// How many objects of the materials' record, pick samples and clicks were compared.
    [[nodiscard]] std::size_t objects() const noexcept { return m_objects; }
    [[nodiscard]] std::size_t samples() const noexcept { return m_samples; }
    [[nodiscard]] std::size_t clicks() const noexcept { return m_clicks; }

private:
    /// Chooses @p view in the view combo box and compares the 3D view shown; its last frame is
    /// kept for the materials.
    void show(const ThreeDView& view)
    {
        const std::string what = std::format(
            "{} in {}", m_design->name, QtStrings::toUtf8(RocketPanel::viewTypeText(view.type)));
        chooseView(*m_panel, view.type);
        appendShownViewMismatches(*m_panel, view.mode, what, m_out);
        appendRibbonMismatches(*m_panel, true, what, m_out);
        appendOverlayMismatches(*m_panel, *m_preferences, what, m_out);
        const View3D* const view3D = m_panel->view3D();
        if (view3D == nullptr || view3D->orchestrator() == nullptr)
        {
            return;
        }
        appendSettingsMismatches(*view3D->orchestrator(), *m_run, what, m_out);
        appendCameraMismatches(*view3D, *m_run, what, m_out);
        const Gui::Test::HeadlessView3DSurface* const surface = headlessSurfaceOf(*view3D);
        const RecordedFrame* const frame = surface != nullptr ? surface->lastFrame() : nullptr;
        if (frame != nullptr)
        {
            appendNonFiniteMeshes(frame->objects, what, m_out);
            m_frames.insert_or_assign(view.pinMode, *frame);
        }
    }

    /// Compares the recorded frames with the materials' pins and the configuration.
    void compareMaterials()
    {
        const std::string configuration =
            m_panel->document().getRocket().getSelectedConfiguration().getId().toString();
        if (configuration != m_materials->configuration)
        {
            m_out.push_back(std::format("{}: the configuration {}, not {}", m_design->name,
                                        configuration, m_materials->configuration));
        }
        m_objects = appendMaterialMismatches(m_frames, m_tree, *m_materials, m_design->name, m_out);
    }

    /// Compares the picks at the pinned samples, then clicks a few of them.
    void comparePicksAndClicks()
    {
        const QtRocket::Test::ScenePickPin* const pick = m_run->pick(kInitialStep);
        const View3D* const                       view = m_panel->view3D();
        if (pick == nullptr || view == nullptr)
        {
            m_out.push_back(std::format("{}: no initial picks or no 3D view", m_design->name));
            return;
        }
        m_samples = SamplePicks(*view, m_tree).appendMismatches(*pick, m_design->name, m_out);
        for (const QtRocket::Test::ScenePickSamplePin& sample : clickedSamplesOf(pick->samples))
        {
            appendClickMismatches(*m_panel, *m_designPanel, m_tree, sample, m_design->name, m_out);
            ++m_clicks;
        }
    }

    /// Chooses the side view again: the 2D figure and its ribbon.
    void returnToTwoD()
    {
        const std::string what = std::format("{} back in the side view", m_design->name);
        chooseView(*m_panel, DesignViewType::SIDE_VIEW);
        if (m_panel->is3D() || m_panel->figureHolder().currentWidget() != &m_panel->scrollArea())
        {
            m_out.push_back(std::format("{}: the 2D figure is not shown", what));
        }
        appendRibbonMismatches(*m_panel, false, what, m_out);
    }

    const OpenDesign*                        m_design;
    RocketPanel*                             m_panel;
    const DesignPanel*                       m_designPanel;
    const QtRocket::Test::MaterialDesignPin* m_materials;
    const QtRocket::Test::SceneRunPin*       m_run;
    const Preferences*                       m_preferences;
    TreeOrder                                m_tree;
    ModeFrames                               m_frames;
    Differences                              m_out;
    std::size_t                              m_objects{0};
    std::size_t                              m_samples{0};
    std::size_t                              m_clicks{0};
};

TEST_P(OpenDesigns3DExitGolden, ShowsItsThreeDViewsAsTheyArePinned)
{
    const OpenDesign& design = GetParam();
    const DesignPins  pins   = designPinsOf(design.name);
    ASSERT_TRUE(pins.materials.has_value()) << pins.materials.error().message;
    ASSERT_TRUE(pins.scene.has_value()) << pins.scene.error().message;
    const QtRocket::Test::MaterialDesignPin* const materials = pins.materials->design(design.name);
    const QtRocket::Test::SceneDesignPin* const    scene     = pins.scene->design(design.name);
    ASSERT_NE(materials, nullptr);
    ASSERT_NE(scene, nullptr);

    MainWindow* const window = open();
    ASSERT_NE(window, nullptr);
    const RocketPanel& panel = rocketPanelOf(*window);
    ASSERT_TRUE(panel.views3DOffered());
    ASSERT_TRUE(sizeFigureHolder(*window, panel, kSceneSize))
        << figureSizeOf(panel).width() << " x " << figureSizeOf(panel).height();
    const std::size_t asked = prompts().prompts().size();

    ThreeDViewsCheck check(design, *window, *materials, scene->run, preferences());
    check.run();
    EXPECT_EQ(check.differences(), Differences{});
    EXPECT_GT(check.objects(), 0U);
    EXPECT_GT(check.samples(), 0U);
    EXPECT_GT(check.clicks(), 0U);
    RecordProperty("objects", std::to_string(check.objects()));
    RecordProperty("samples", std::to_string(check.samples()));
    RecordProperty("clicks", std::to_string(check.clicks()));
    // One scene, made once; nothing asked.
    EXPECT_EQ(backend().surfacesMade(), 1);
    EXPECT_EQ(prompts().prompts().size(), asked);
}

INSTANTIATE_TEST_SUITE_P(Designs, OpenDesigns3DExitGolden,
                         ::testing::ValuesIn(Gui::Test::openDesigns()),
                         Gui::Test::openDesignTestName);

}  // namespace

}  // namespace QtRocket::Gui
