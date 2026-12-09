#include "QtRocket/gui/figure3d/SceneSynchronizer.h"

#include <span>
#include <unordered_set>
#include <utility>
#include <vector>

#include <QObject>
#include <QString>
#include <QTimer>

#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/RocketSceneSnapshot.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneAppearanceUpdate.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Uuid.h"

// Port of OpenRocket's swing/src/main/java/info/openrocket/swing/gui/figure3d/scene/orchestration/
// RocketSceneSynchronizer.java (commit 5f164fd0e), on the GUI thread (SceneSynchronizer.h).

namespace QtRocket::Gui
{

namespace
{

/// The context of the synchronizer's reports (Guard).
[[nodiscard]] QString context()
{
    return QStringLiteral("3D scene synchronizer");
}

/// CameraUpdateBehavior.merge(current, requested): the stronger of the two.
[[nodiscard]] SceneSynchronizer::CameraUpdate merged(SceneSynchronizer::CameraUpdate current,
                                                     SceneSynchronizer::CameraUpdate requested)
{
    return current >= requested ? current : requested;
}

/// The ids of the components @p objects draw (a motor's: its mount's).
[[nodiscard]] std::unordered_set<Uuid> drawnComponentsOf(std::span<const SceneObject> objects)
{
    std::unordered_set<Uuid> ids;
    for (const SceneObject& object : objects)
    {
        if (object.getComponentId().has_value())
        {
            ids.insert(*object.getComponentId());
        }
    }
    return ids;
}

}  // namespace

SceneSynchronizer::SceneSynchronizer(Rocket& rocket, Scene3DOrchestrator& orchestrator,
                                     SceneSelection& selection, Host& host)
  : m_rocket(&rocket),
    m_orchestrator(&orchestrator),
    m_selection(&selection),
    m_host(&host),
    m_lastSelectedConfigurationId(rocket.getSelectedConfiguration().getId())
{
    m_rocketConnection = rocket.addComponentChangeListener(
        guarded([this](const ComponentChangeEvent& event) { componentChanged(event); }, context()));
}

SceneSynchronizer::~SceneSynchronizer() = default;

// -------------------------------------------------------------------------------- the events

void SceneSynchronizer::componentChanged(const ComponentChangeEvent& event)
{
    const CameraUpdate cameraUpdate = cameraUpdateOf(event);
    if (selectedConfigurationChanged())
    {
        requestRebuild(cameraUpdate);
        return;
    }
    // Changes that only affect how the objects look are updated in place, without moving the
    // camera.
    if (isAppearanceOnlySceneChange(event))
    {
        updateAppearances(*event.getSource());
    }
    else
    {
        requestRebuild(cameraUpdate);
    }
}

bool SceneSynchronizer::isAppearanceOnlySceneChange(const ComponentChangeEvent& event)
{
    // Visibility toggles are pure GRAPHIC changes and need a rebuild, so that hidden components
    // leave the scene. A finish change (AERODYNAMIC|GRAPHIC from an external component) changes
    // the roughness alone.
    constexpr int kFinishChange =
        ComponentChangeEvent::kAerodynamicChange | ComponentChangeEvent::kGraphicChange;
    const bool finishChange = event.getType() == kFinishChange &&
                              dynamic_cast<const ExternalComponent*>(event.getSource()) != nullptr;
    return (event.isNonFunctionalChange() &&
            event.getType() != ComponentChangeEvent::kGraphicChange) ||
           finishChange;
}

SceneSynchronizer::CameraUpdate SceneSynchronizer::cameraUpdateOf(
    const ComponentChangeEvent& event) noexcept
{
    // Undo and redo replace the whole tree (Rocket::loadFrom() reports a tree change) but restore
    // a design the user was just looking at: the camera stays exactly where it is.
    if (event.isUndoChange())
    {
        return CameraUpdate::NONE;
    }
    if (event.isTreeChange())
    {
        // Additions and removals carry the mass and aerodynamic flags of what they moved; a pure
        // tree change (a stage renamed) does not change the rendered bounds.
        return event.isMassChange() || event.isAerodynamicChange() ? CameraUpdate::REFIT_IF_FIT
                                                                   : CameraUpdate::NONE;
    }
    if (event.isTreeChildrenChange() || event.isMassChange())
    {
        return CameraUpdate::REFIT_IF_FIT;
    }
    return CameraUpdate::NONE;
}

bool SceneSynchronizer::selectedConfigurationChanged()
{
    const FlightConfigurationId& current = m_rocket->getSelectedConfiguration().getId();
    if (current == m_lastSelectedConfigurationId)
    {
        return false;
    }
    m_lastSelectedConfigurationId = current;
    return true;
}

void SceneSynchronizer::updateAppearances(const RocketComponent& source)
{
    // Java's queueAppearanceUpdate(): nothing while a rebuild waits, which captures everything
    // again.
    if (m_rebuildPending)
    {
        return;
    }
    const Material3DFactory::TextureLoadCheck* const loads = m_host->sceneTextureLoadCheck();
    if (loads == nullptr)
    {
        // No surface (after a failure): the objects are made again with the next one's lookup.
        requestRebuild(CameraUpdate::NONE);
        return;
    }

    // The event's source, then every other component the scene draws: QtRocket's stand-in for
    // Java's config listeners (the class comment), each captured now and applied at once
    // (SceneAppearanceUpdate).
    const std::span<SceneObject>   objects = m_orchestrator->getObjects();
    const std::unordered_set<Uuid> drawn   = drawnComponentsOf(objects);
    if (drawn.contains(source.getId()))
    {
        SceneAppearanceUpdate::capture(source).applyTo(objects, *loads);
    }
    for (const RocketComponent& component : std::as_const(*m_rocket).subtree())
    {
        if (&component != &source && drawn.contains(component.getId()))
        {
            SceneAppearanceUpdate::capture(component).applyTo(objects, *loads);
        }
    }
    ++m_appearanceUpdateCount;
    m_host->sceneChanged(false);
}

// ------------------------------------------------------------------------------- the rebuilds

void SceneSynchronizer::requestRebuild(CameraUpdate cameraUpdate)
{
    // queueRebuild() and queueSnapshotBuild(): one rebuild at the next turn of the event loop for
    // every change until then (SwingUtilities.invokeLater()), only while the view renders.
    m_pendingCamera  = merged(m_pendingCamera, cameraUpdate);
    m_rebuildPending = true;
    if (!m_rebuildQueued && m_host->rendersScene())
    {
        m_rebuildQueued = true;
        QTimer::singleShot(0, this, guarded([this] { flushRebuild(); }, context()));
    }
}

void SceneSynchronizer::flushRebuild()
{
    m_rebuildQueued = false;
    // Java's GL task runs at the next frame: while the view does not render, the rebuild waits
    // for runPendingRebuild().
    if (m_rebuildPending && m_host->rendersScene())
    {
        rebuild(CameraUpdate::NONE);
    }
}

void SceneSynchronizer::runPendingRebuild()
{
    if (m_rebuildPending)
    {
        rebuild(CameraUpdate::NONE);
    }
}

void SceneSynchronizer::rebuildRocketScene(bool refocusCamera)
{
    rebuild(refocusCamera ? CameraUpdate::REFIT_IF_FIT : CameraUpdate::NONE);
}

void SceneSynchronizer::rebuildOriginAxes()
{
    // DisplaySettingsDialog.applyVisualEffectsChange()'s GL task: RocketMeshBuilder.
    // rebuildOriginAxes(scene, config, true, true), the rest of the scene kept.
    RocketMeshBuilder::rebuildOriginAxes(*m_orchestrator,
                                         m_orchestrator->getRenderingConfiguration(), true, true);
    ++m_originAxesRebuildCount;
    m_host->sceneChanged(false);
}

void SceneSynchronizer::rebuild(CameraUpdate cameraUpdate)
{
    const Material3DFactory::TextureLoadCheck* const loads = m_host->sceneTextureLoadCheck();
    if (loads == nullptr)
    {
        // No surface: the rebuild waits for the next one's lookup.
        m_pendingCamera  = merged(m_pendingCamera, cameraUpdate);
        m_rebuildPending = true;
        return;
    }
    const CameraUpdate camera = merged(m_pendingCamera, cameraUpdate);
    m_pendingCamera           = CameraUpdate::NONE;
    m_rebuildPending          = false;

    // applyRebuildSnapshot(): the snapshot and its objects first, so that a failure leaves the
    // scene as it was.
    const RenderingConfiguration& config   = m_orchestrator->getRenderingConfiguration();
    const RocketSceneSnapshot     snapshot = RocketMeshBuilder::buildSnapshot(*m_rocket, config);
    std::vector<SceneObject> objects = RocketMeshBuilder::prepareSnapshot(snapshot, config, *loads);

    // commitPreparedSnapshot(): the new objects turned with the rocket, the selection restored,
    // the camera fitted again when asked for and fitting (without changing its angles or the
    // rocket's rotation).
    m_lastSelectedConfigurationId = snapshot.getFlightConfigurationId();
    m_orchestrator->replaceRocketObjects(std::move(objects));
    m_selection->restoreAfterRebuild(m_orchestrator->getObjects());
    if (camera == CameraUpdate::REFIT_IF_FIT &&
        m_orchestrator->getCameraController().isZoomFitting())
    {
        m_orchestrator->refitOnRocketBoundsChange();
    }
    m_sceneQuality = config.getQuality().getQuality();
    ++m_rebuildCount;
    m_host->sceneChanged(true);
}

}  // namespace QtRocket::Gui
