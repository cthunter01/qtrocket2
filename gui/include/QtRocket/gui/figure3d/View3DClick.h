#pragma once

#include <optional>

#include <QPoint>
#include <Qt>

#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

/// A click on a window's 3D view (Milestone 6 run 3, part H3): what View3D::sceneClicked() hands
/// to the design view's click rules (Milestone 6 run 4's RocketPanel, which takes it through its 2D
/// rules with the component picked: O-M6-20, OpenRocket bugs 119 and 120). OpenRocket's
/// GLScenePanel records the release's MouseEvent (pendingSelectionClickEvent) and the press
/// point (InputState.clickPoint); its render thread picks there, Scene.updateSelection() changes
/// the scene's selection, and RocketFigure3d's selection bridge hands RocketPanel the selection's
/// components with the event (RocketFigure3d.java:297-328). QtRocket picks at once (the
/// orchestrator's pick(): ScenePicker, the nearest selectable hit, a motor's mount for a motor) and
/// changes no selection here: the click carries the one component it picked.
///
/// A click is a press and a release of the left or the right button without a drag (the release
/// came within 5 pixels of the press: SceneInteraction's class comment); the middle button's makes
/// none (GLScenePanel.CanvasMouseHandler.mouseReleased()).
struct View3DClick
{
    /// The button released: Qt::LeftButton or Qt::RightButton.
    Qt::MouseButton button{Qt::NoButton};
    /// 2 for the second click of a double click (its press was Qt's MouseButtonDblClick, as the 2D
    /// figure's clicks count: O-M6-20; Java counts the selection notifications within 600 ms,
    /// RocketPanel's CustomClickCountListener), else 1.
    int clickCount{1};
    /// The modifiers of the release (Java hands RocketPanel the release's MouseEvent).
    Qt::KeyboardModifiers modifiers;
    /// Where the click picked: the press's point in the surface's window (logical) pixels
    /// (QMouseEvent::position().toPoint(); Java's clickPoint is the press point).
    QPoint windowPosition;
    /// The release's global position (where a popup menu opens).
    QPoint globalPosition;
    /// The component the click picked (ScenePicker::Pick::componentId: a component's part picks
    /// its component, a motor its mount), or nullopt when it picked nothing or an object of no
    /// component (a light visualizer's sun). Never a component pointer: find it with
    /// Rocket::findComponent(), which may say none (the design may have changed since).
    std::optional<Uuid> componentId;
    /// The scene object the click picked (SceneObject::getId()), or nullopt when it picked nothing.
    std::optional<Uuid> objectId;

    [[nodiscard]] friend bool operator==(const View3DClick& a, const View3DClick& b) = default;
};

}  // namespace QtRocket::Gui
