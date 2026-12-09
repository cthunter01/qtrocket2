#pragma once

#include <QObject>

#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/FlightConfigurationId.h"

namespace QtRocket
{
class RocketComponent;
class Rocket;
class Scene3DOrchestrator;
class SceneSelection;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The 3D scene of a design window kept in step with its rocket (OpenRocket's
/// figure3d/scene/orchestration/RocketSceneSynchronizer; Milestone 6 run 3, part H2): it listens
/// to the rocket's change events and either updates the scene's objects in place (an appearance
/// change) or makes them again (any other change), on the GUI thread. The window's 3D view
/// (View3D) makes one with its scene, at its first switch to 3D, and keeps it for its life: the
/// synchronizer works on the view's Scene3DOrchestrator (its objects, its camera controller, its
/// rendering configuration) and the view's selection, and asks the view (Host) whether it renders,
/// for the texture lookup of its surface and for a frame.
///
/// The events (componentChanged(), RocketSceneSynchronizer.java:100-137):
/// - the rocket's selected flight configuration changed since the last event or rebuild: a
///   rebuild;
/// - an appearance-only change (isAppearanceOnlySceneChange(): a non-functional change other than
///   a pure GRAPHIC change, which is a visibility toggle, or a finish change, AERODYNAMIC|GRAPHIC
///   from an ExternalComponent; a decal image's change, which the document fires as TEXTURE_CHANGE
///   on the components that show it, is one): the scene's materials and subjects updated in place
///   (SceneAppearanceUpdate::capture(), then applyTo() with the surface's texture lookup), the
///   objects and their ids kept; dropped while a rebuild waits, as Java's flush drops them (the
///   rebuild captures everything again);
/// - anything else (geometry, the tree, a visibility, an undo or redo, a motor, the stages): a
///   rebuild.
///
/// A rebuild (applyRebuildSnapshot() and commitPreparedSnapshot(), :367-419) makes the scene's
/// rocket objects again from the rocket: RocketMeshBuilder::buildSnapshot() at the configuration's
/// quality, prepareSnapshot() with the surface's texture lookup, then
/// Scene3DOrchestrator::replaceRocketObjects() (the objects that stay, the light visualizers, are
/// kept, and the rocket's drag rotation is applied to the new ones), the selection restored
/// (SceneSelection::restoreAfterRebuild(): by component ids), and the camera fitted again
/// (Scene3DOrchestrator::refitOnRocketBoundsChange(), which fits only when the rocket's bounds
/// changed) when the events asked for it (cameraUpdateOf(): REFIT_IF_FIT) and the camera fits
/// (CameraController::isZoomFitting()): never after an undo or redo, which restores a design the
/// user was looking at, nor after a pure TREE change (a stage's new name). The new objects have
/// new ids; nothing of the old ones is kept.
///
/// The rebuilds wait and merge: the events of one turn of the event loop make one rebuild (a
/// slider's drag one tessellation), at the next turn, through a zero-time QTimer whose context is
/// the synchronizer (Java's SwingUtilities.invokeLater()); its camera update is the strongest the
/// events asked for (REFIT_IF_FIT over NONE). While the view does not render (in 2D, or after its
/// surface failed) the rebuild waits until the view renders again: View3D::startRendering() runs
/// it before its first frame (runPendingRebuild() with a kept surface; rebuildRocketScene(false),
/// which merges it, with a new surface after a failure), as Java's GL task waits for the next
/// frame.
/// No component pointer is kept while a rebuild waits (a TREE or UNDO event may delete
/// components before it runs): the rebuild reads the rocket as it is then. A synchronizer
/// destroyed with a rebuild waiting runs nothing (the timer's context goes with it).
///
/// Deviations from Java:
/// - QtRocket has no multi-edit config listeners (RocketComponent.h, ComponentSelection.h): an
///   edit of several selected components fires one merged event when the rocket thaws, from the
///   last component that fired (Rocket::thaw(): usually the main one, which
///   ComponentSelection::applyToEach() edits last, but another when the main one already held the
///   value and fired nothing; the rocket when that component left the tree). So an
///   appearance-only event updates every component of the rocket that the scene draws, the
///   event's source first, where Java updates the event's source and its config listeners
///   (:153-166). The scene ends as Java's: an update from an appearance that did not change
///   changes nothing (Material3DFactory::updateFrom()), and Java reads the figure colours, which
///   the subjects capture here, live at every bind.
/// - The appearance updates are applied at once, on the GUI thread, where Java queues them to the
///   render thread's next frame; the rebuild is built and committed in one step on the GUI thread
///   (no render thread, no GL task queue, no GPU upload: the renderer uploads a new mesh at its
///   next frame, O-M6-18), and waits while the view does not render (Java builds the snapshot in
///   2D too and commits it at the next frame).
/// - A rebuild asked for synchronously (rebuildRocketScene()) also does the rebuild that waits,
///   with its camera update, and the waiting one does not run again; Java's synchronous rebuild
///   leaves the waiting one to run afterwards (the scene ends the same).
/// - Not ported: the decal texture cache's reclaim (the surface's texture cache, part R1), the
///   particle emitters (U-M6-1), the rebuilt callback (Photo Studio's alone), the re-queue of a
///   change that another thread reports while the EDT builds a snapshot (QtRocket builds on the GUI
///   thread, which owns the rocket; a change reported during a build would queue the next rebuild,
///   as any change does).
///
/// A QObject only as the context of its timer (no signals); not copyable or movable. The rocket,
/// the orchestrator, the selection and the host must outlive it; it belongs to the GUI thread.
class SceneSynchronizer final : public QObject
{
public:
    /// What the synchronizer needs of the 3D view that owns it (View3D, privately). A plain
    /// interface; the view answers for its current surface.
    class Host
    {
    public:
        Host(const Host&)            = delete;
        Host& operator=(const Host&) = delete;
        Host(Host&&)                 = delete;
        Host& operator=(Host&&)      = delete;

        /// Whether the view renders frames (View3D::isRendering()): a rebuild that comes while it
        /// does not waits for runPendingRebuild().
        [[nodiscard]] virtual bool rendersScene() const noexcept = 0;

        /// The texture lookup of the view's surface (View3DSurface::textureLoadCheck()), valid
        /// during the call that asks for it; null while the view has no surface (after a
        /// failure, until the next one): the scene's objects then wait for the next surface (a
        /// rebuild waits; an appearance update becomes a waiting rebuild).
        [[nodiscard]] virtual const Material3DFactory::TextureLoadCheck* sceneTextureLoadCheck()
            const noexcept = 0;

        /// The scene's objects changed: made again (@p rebuilt, after the camera's refit) or
        /// updated in place. The view updates its zoom state and asks for a frame. Never called
        /// from inside a frame.
        virtual void sceneChanged(bool rebuilt) = 0;

    protected:
        Host()  = default;
        ~Host() = default;
    };

    /// What a rebuild does to the camera (Java's CameraUpdateBehavior), in the order of their
    /// strength: the events of one rebuild merge to the strongest.
    enum class CameraUpdate
    {
        /// The camera stays where it is.
        NONE,
        /// Fitted again to the rocket's new bounds when the camera fits
        /// (refitOnRocketBoundsChange() while CameraController::isZoomFitting()): the angles, the
        /// rocket's rotation and the zoom of 100 % are kept.
        REFIT_IF_FIT,
    };

    /// The synchronizer of @p orchestrator's scene (its objects of @p rocket, its camera, its
    /// configuration) and @p selection with the view @p host: it listens to @p rocket from now on
    /// (as Java's constructor, which also takes the selected configuration's id). It makes no
    /// object: the view calls rebuildRocketScene() for the first ones (GLScenePanel.createScene()).
    SceneSynchronizer(Rocket& rocket, Scene3DOrchestrator& orchestrator, SceneSelection& selection,
                      Host& host);
    /// dispose(): no event from now on, and the rebuild that waits never runs.
    ~SceneSynchronizer() override;
    SceneSynchronizer(const SceneSynchronizer&)            = delete;
    SceneSynchronizer& operator=(const SceneSynchronizer&) = delete;
    SceneSynchronizer(SceneSynchronizer&&)                 = delete;
    SceneSynchronizer& operator=(SceneSynchronizer&&)      = delete;

    /// componentChanged(e): an appearance update in place or a rebuild that waits for the next turn
    /// of the event loop (the class comment). The rocket's listener; @p event's source is used
    /// during the call only.
    /// @throws BugError as SceneAppearanceUpdate (a programming error).
    void componentChanged(const ComponentChangeEvent& event);

    /// rebuildRocketScene(refocusCamera): the rebuild at once, with the camera update
    /// REFIT_IF_FIT when @p refocusCamera, else NONE, merged with that of a rebuild that waits,
    /// which it does (View3D: the first objects, a new quality, a new surface). Without a surface
    /// (Host::sceneTextureLoadCheck() null) it waits instead.
    /// @throws BugError when the scene's objects cannot be made (RocketMeshBuilder's programming
    /// errors); the scene then stays as it was.
    void rebuildRocketScene(bool refocusCamera);

    /// The rebuild that waits, at once (View3D::startRendering(): the changes made while the view
    /// did not render); nothing when none waits.
    /// @throws BugError as rebuildRocketScene().
    void runPendingRebuild();

    /// A rebuild with @p cameraUpdate that waits (queueRebuild()): at the next turn of the event
    /// loop while the view renders, else until runPendingRebuild(). View3D asks for one when its
    /// quality changes in 2D.
    void requestRebuild(CameraUpdate cameraUpdate);

    /// rebuildOriginAxes(scene, config, true, true) (Milestone 6 run 4, O2): the scene's origin
    /// axes replaced by those of its configuration's "Show origin axes" at once
    /// (RocketMeshBuilder::rebuildOriginAxes(): none while it is off), the rocket's objects, the
    /// light visualizers and the selection kept; then the host's sceneChanged(false). What View
    /// settings' toggle does to a live view (Java's DisplaySettingsDialog.
    /// applyVisualEffectsChange(), whose GL task runs at the next frame; View3D's configuration
    /// listener calls this when the setting and the scene's axes differ). A rebuild that waits
    /// makes the axes again with the rocket's objects, as the configuration says then.
    void rebuildOriginAxes();

    /// Whether a rebuild waits.
    [[nodiscard]] bool isRebuildPending() const noexcept { return m_rebuildPending; }
    /// The camera update of the rebuild that waits (NONE when none waits).
    [[nodiscard]] CameraUpdate pendingCameraUpdate() const noexcept { return m_pendingCamera; }
    /// How many rebuilds were committed.
    [[nodiscard]] int rebuildCount() const noexcept { return m_rebuildCount; }
    /// How many appearance-only events updated the scene in place.
    [[nodiscard]] int appearanceUpdateCount() const noexcept { return m_appearanceUpdateCount; }
    /// How many times rebuildOriginAxes() replaced the origin axes.
    [[nodiscard]] int originAxesRebuildCount() const noexcept { return m_originAxesRebuildCount; }
    /// The quality the scene's objects were last made at (HIGH before the first rebuild).
    [[nodiscard]] RenderQuality sceneQuality() const noexcept { return m_sceneQuality; }
    /// The selected flight configuration the scene follows (Java's lastSelectedConfigurationId:
    /// the rocket's at construction, then each rebuild's snapshot's).
    [[nodiscard]] const FlightConfigurationId& selectedConfigurationId() const noexcept
    {
        return m_lastSelectedConfigurationId;
    }

    /// isAppearanceOnlySceneChange(e) (RocketSceneSynchronizer.java:118-128): whether @p event
    /// changes only how the scene's objects look (the class comment).
    [[nodiscard]] static bool isAppearanceOnlySceneChange(const ComponentChangeEvent& event);

    /// determineCameraUpdateBehavior(e) (:200-218): NONE for an undo or redo; for a TREE change,
    /// REFIT_IF_FIT when it is a mass or an aerodynamic change too (a component added or
    /// removed), else NONE (a stage renamed); REFIT_IF_FIT for a TREE_CHILDREN or a MASS change;
    /// NONE otherwise.
    [[nodiscard]] static CameraUpdate cameraUpdateOf(const ComponentChangeEvent& event) noexcept;

private:
    /// hasSelectedConfigurationChanged(): the rocket's selected configuration is not the one the
    /// scene follows (remembered from now on).
    [[nodiscard]] bool selectedConfigurationChanged();
    /// The appearance-only update of the scene for an event of @p source (the class comment).
    void updateAppearances(const RocketComponent& source);
    /// The rebuild with @p cameraUpdate merged with the waiting one's.
    void rebuild(CameraUpdate cameraUpdate);
    /// The zero-time timer's rebuild: while the view renders.
    void flushRebuild();

    Rocket*                                 m_rocket;
    Scene3DOrchestrator*                    m_orchestrator;
    SceneSelection*                         m_selection;
    Host*                                   m_host;
    FlightConfigurationId                   m_lastSelectedConfigurationId;
    bool                                    m_rebuildPending{false};
    bool                                    m_rebuildQueued{false};
    CameraUpdate                            m_pendingCamera{CameraUpdate::NONE};
    RenderQuality                           m_sceneQuality{RenderQuality::HIGH};
    int                                     m_rebuildCount{0};
    int                                     m_appearanceUpdateCount{0};
    int                                     m_originAxesRebuildCount{0};
    ComponentChangeSignal::ScopedConnection m_rocketConnection;
};

}  // namespace QtRocket::Gui
