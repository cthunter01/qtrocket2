#include "QtRocket/figure3d/SceneSelection.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"
#include "rocket/TestRockets.h"

// SceneSelection: the 3D view's selection by ids, with Scene.updateSelection()'s rules
// (Scene.java:277-359), the tree's selection shown (RocketFigure3d.setSelection()) and the
// restoration after a rebuild (RocketSceneSynchronizer.java:378-474).

namespace QtRocket
{
namespace
{

constexpr Uuid kTubeA{0, 1};
constexpr Uuid kTubeB{0, 2};
constexpr Uuid kMount{0, 3};
constexpr Uuid kGone{0, 4};

/// A scene's objects: two instances of tube A, tube B, a mount M and its motor, a light visualizer
/// and an origin axis.
class SelectionScene
{
public:
    static constexpr std::size_t kA1         = 0;
    static constexpr std::size_t kB          = 1;
    static constexpr std::size_t kA2         = 2;
    static constexpr std::size_t kMotor      = 3;
    static constexpr std::size_t kMountPart  = 4;
    static constexpr std::size_t kVisualizer = 5;
    static constexpr std::size_t kAxis       = 6;

    SelectionScene()
    {
        const std::shared_ptr<const Mesh> mesh = std::make_shared<const Mesh>();
        m_objects.push_back(part(kTubeA, mesh));
        m_objects.push_back(part(kTubeB, mesh));
        m_objects.push_back(part(kTubeA, mesh));
        m_objects.push_back(SceneObject::motorInstance(kMount, Test::motorA8(), mesh, Matrix4f{},
                                                       Material3D{}, MaterialSubject{}));
        m_objects.push_back(part(kMount, mesh));
        m_objects.push_back(
            SceneObject::lightVisualizer(mesh, Vector3f{1.0F, 2.0F, 3.0F}, Material3D{}, true));
        m_objects.push_back(SceneObject::originAxis(mesh, Material3D{}, true));
    }

    [[nodiscard]] const std::vector<SceneObject>& objects() const noexcept { return m_objects; }

    [[nodiscard]] const SceneObject& at(std::size_t index) const { return m_objects.at(index); }

    /// A plain click on object @p index (nullopt: on nothing).
    bool click(SceneSelection& selection, std::optional<std::size_t> index) const
    {
        return selection.applyPick(m_objects, index, false);
    }

    /// A Shift click.
    bool shiftClick(SceneSelection& selection, std::optional<std::size_t> index) const
    {
        return selection.applyPick(m_objects, index, true);
    }

private:
    [[nodiscard]] static SceneObject part(const Uuid& id, const std::shared_ptr<const Mesh>& mesh)
    {
        return SceneObject::componentPart(id, ComponentAppearanceRole::PRIMARY, mesh, Matrix4f{},
                                          Material3D{}, MaterialSubject{});
    }

    std::vector<SceneObject> m_objects;
};

using Ids = std::vector<Uuid>;

// Nothing selected at first.
TEST(SceneSelection, StartsEmpty)
{
    const SelectionScene scene;
    const SceneSelection selection;
    EXPECT_TRUE(selection.isEmpty());
    EXPECT_FALSE(selection.isSelected(scene.at(SelectionScene::kA1)));
    EXPECT_FALSE(selection.isSelected(scene.at(SelectionScene::kVisualizer)));
}

// A plain click on a component's object selects the component: all its objects.
TEST(SceneSelection, ClickSelectsTheComponent)
{
    const SelectionScene scene;
    SceneSelection       selection;
    EXPECT_TRUE(scene.click(selection, SelectionScene::kA2));
    EXPECT_EQ(Ids{kTubeA}, selection.getComponentIds());
    EXPECT_TRUE(selection.containsComponent(kTubeA));
    EXPECT_TRUE(selection.isSelected(scene.at(SelectionScene::kA1)));
    EXPECT_TRUE(selection.isSelected(scene.at(SelectionScene::kA2)));
    EXPECT_FALSE(selection.isSelected(scene.at(SelectionScene::kB)));

    // Another plain click replaces it.
    EXPECT_TRUE(scene.click(selection, SelectionScene::kB));
    EXPECT_EQ(Ids{kTubeB}, selection.getComponentIds());
}

// A plain click on the selected component changes nothing but still notifies (Java clears and
// selects again).
TEST(SceneSelection, ClickOnTheSelectedComponentNotifies)
{
    const SelectionScene scene;
    SceneSelection       selection;
    EXPECT_TRUE(scene.click(selection, SelectionScene::kA1));
    EXPECT_TRUE(scene.click(selection, SelectionScene::kA1));
    EXPECT_EQ(Ids{kTubeA}, selection.getComponentIds());
}

// A Shift click adds an unselected component and removes a selected one.
TEST(SceneSelection, ShiftClickToggles)
{
    const SelectionScene scene;
    SceneSelection       selection;
    EXPECT_TRUE(scene.click(selection, SelectionScene::kB));
    EXPECT_TRUE(scene.shiftClick(selection, SelectionScene::kA1));
    EXPECT_EQ((Ids{kTubeB, kTubeA}), selection.getComponentIds());
    EXPECT_TRUE(scene.shiftClick(selection, SelectionScene::kA2));
    EXPECT_EQ(Ids{kTubeB}, selection.getComponentIds());
}

// A click on nothing: a plain one clears (and notifies, even when nothing was selected), a Shift
// one does nothing.
TEST(SceneSelection, ClickOnNothing)
{
    const SelectionScene scene;
    SceneSelection       selection;
    EXPECT_TRUE(scene.click(selection, std::nullopt));
    EXPECT_TRUE(scene.click(selection, SelectionScene::kB));
    EXPECT_FALSE(scene.shiftClick(selection, std::nullopt));
    EXPECT_EQ(Ids{kTubeB}, selection.getComponentIds());
    EXPECT_TRUE(scene.click(selection, std::nullopt));
    EXPECT_TRUE(selection.isEmpty());
}

// A motor selects its mount, and with it the mount's own objects.
TEST(SceneSelection, MotorSelectsItsMount)
{
    const SelectionScene scene;
    SceneSelection       selection;
    EXPECT_TRUE(scene.click(selection, SelectionScene::kMotor));
    EXPECT_EQ(Ids{kMount}, selection.getComponentIds());
    EXPECT_TRUE(selection.isSelected(scene.at(SelectionScene::kMountPart)));
    EXPECT_TRUE(selection.isSelected(scene.at(SelectionScene::kMotor)));
}

// An object of no component (a light visualizer) is selected alone, by its own id; a plain click
// on it deselects the components, a Shift click keeps them.
TEST(SceneSelection, ObjectOfNoComponentIsSelectedAlone)
{
    const SelectionScene scene;
    SceneSelection       selection;
    EXPECT_TRUE(scene.click(selection, SelectionScene::kA1));
    EXPECT_TRUE(scene.click(selection, SelectionScene::kVisualizer));
    EXPECT_TRUE(selection.getComponentIds().empty());
    EXPECT_EQ(Ids{scene.at(SelectionScene::kVisualizer).getId()}, selection.getObjectIds());
    EXPECT_TRUE(selection.isSelected(scene.at(SelectionScene::kVisualizer)));
    EXPECT_FALSE(selection.isSelected(scene.at(SelectionScene::kAxis)));

    EXPECT_TRUE(scene.shiftClick(selection, SelectionScene::kA1));
    EXPECT_EQ(Ids{kTubeA}, selection.getComponentIds());
    EXPECT_TRUE(scene.shiftClick(selection, SelectionScene::kVisualizer));
    EXPECT_TRUE(selection.getObjectIds().empty());
    EXPECT_EQ(Ids{kTubeA}, selection.getComponentIds());
}

// A hit index that is no object's is a programming error.
TEST(SceneSelection, HitOutOfRangeIsABug)
{
    const SelectionScene scene;
    SceneSelection       selection;
    EXPECT_THROW(static_cast<void>(scene.click(selection, scene.objects().size())), BugError);
}

// The tree's selection shown in the view: the components that have objects, in the scene's order;
// the objects of no component deselected.
TEST(SceneSelection, SetComponents)
{
    const SelectionScene scene;
    SceneSelection       selection;
    EXPECT_TRUE(scene.click(selection, SelectionScene::kVisualizer));
    selection.setComponents(scene.objects(), Ids{kMount, kGone, kTubeB, kTubeA});
    EXPECT_EQ((Ids{kTubeA, kTubeB, kMount}), selection.getComponentIds());
    EXPECT_TRUE(selection.getObjectIds().empty());
    selection.setComponents(scene.objects(), Ids{});
    EXPECT_TRUE(selection.isEmpty());
}

// After a rebuild: the components that still have objects, in the new scene's order, and the
// objects of no component still there; false (no notification) when nothing was selected.
TEST(SceneSelection, RestoreAfterRebuild)
{
    const SelectionScene scene;
    SceneSelection       selection;
    EXPECT_FALSE(selection.restoreAfterRebuild(scene.objects()));

    EXPECT_TRUE(scene.click(selection, SelectionScene::kMountPart));
    EXPECT_TRUE(scene.shiftClick(selection, SelectionScene::kB));
    EXPECT_TRUE(scene.shiftClick(selection, SelectionScene::kA1));
    EXPECT_TRUE(scene.shiftClick(selection, SelectionScene::kVisualizer));
    EXPECT_EQ((Ids{kMount, kTubeB, kTubeA}), selection.getComponentIds());

    // The new scene: tube A, B and the visualizer, the mount gone.
    const std::vector<SceneObject> rebuilt{scene.at(SelectionScene::kA1),
                                           scene.at(SelectionScene::kB),
                                           scene.at(SelectionScene::kVisualizer)};
    EXPECT_TRUE(selection.restoreAfterRebuild(rebuilt));
    EXPECT_EQ((Ids{kTubeA, kTubeB}), selection.getComponentIds());
    EXPECT_EQ(Ids{scene.at(SelectionScene::kVisualizer).getId()}, selection.getObjectIds());

    // Without the visualizer and the tubes, nothing is left, but Java notifies.
    const std::vector<SceneObject> empty;
    EXPECT_TRUE(selection.restoreAfterRebuild(empty));
    EXPECT_TRUE(selection.isEmpty());
}

// clear() and equality.
TEST(SceneSelection, ClearAndEquality)
{
    const SelectionScene scene;
    SceneSelection       selection;
    EXPECT_TRUE(scene.click(selection, SelectionScene::kA1));
    // (Never compared with an empty selection: GCC's -O3 -Wnull-dereference flags std::equal over
    // an empty vector, a false positive.)
    SceneSelection other;
    EXPECT_TRUE(scene.click(other, SelectionScene::kB));
    EXPECT_NE(selection, other);
    EXPECT_TRUE(scene.click(other, SelectionScene::kA2));
    EXPECT_EQ(selection, other);
    selection.clear();
    EXPECT_TRUE(selection.isEmpty());
    EXPECT_TRUE(selection.getComponentIds().empty());
    EXPECT_TRUE(selection.getObjectIds().empty());
}

// The component a click hit (the click path of the view, O-M6-20): the hit object's component, a
// motor's mount; nothing for no hit or an object of no component.
TEST(SceneSelection, ClickedComponentIsTheHitObjectsComponent)
{
    const SelectionScene scene;
    EXPECT_EQ(kTubeA, SceneSelection::clickedComponentId(scene.objects(), SelectionScene::kA2));
    EXPECT_EQ(kTubeB, SceneSelection::clickedComponentId(scene.objects(), SelectionScene::kB));
    EXPECT_EQ(kMount, SceneSelection::clickedComponentId(scene.objects(), SelectionScene::kMotor));
    EXPECT_EQ(std::nullopt, SceneSelection::clickedComponentId(scene.objects(), std::nullopt));
    EXPECT_EQ(std::nullopt,
              SceneSelection::clickedComponentId(scene.objects(), SelectionScene::kVisualizer));
    EXPECT_EQ(std::nullopt,
              SceneSelection::clickedComponentId(scene.objects(), SelectionScene::kAxis));
    EXPECT_THROW(static_cast<void>(SceneSelection::clickedComponentId(scene.objects(), 7)),
                 BugError);
}

// OpenRocket bug 119: a Shift+click on a selected component of a multi-selection (the tree's A, B
// and M) clicks that component, B. Java's bridge hands RocketPanel the scene's selection after
// updateSelection() as "clicked", A and M, and RocketPanel removes clicked[0], A, instead of B.
TEST(SceneSelection, ShiftClickInAMultiSelectionClicksTheHitComponent)
{
    const SelectionScene scene;
    SceneSelection       selection;
    selection.setComponents(scene.objects(), Ids{kTubeA, kTubeB, kMount});

    EXPECT_EQ(kTubeB, SceneSelection::clickedComponentId(scene.objects(), SelectionScene::kB));

    // Java's path, which the view must not take: the scene's own selection after the click.
    EXPECT_TRUE(scene.shiftClick(selection, SelectionScene::kB));
    EXPECT_EQ((Ids{kTubeA, kMount}), selection.getComponentIds());
}

// OpenRocket bug 120: a plain click on one component of a multi-selection leaves the tree's
// selection as it is (RocketPanel's rules), and the view, which follows the tree, keeps all three;
// Java's scene keeps only the clicked one.
TEST(SceneSelection, PlainClickInAMultiSelectionKeepsTheTreesSelection)
{
    const SelectionScene scene;
    const Ids            tree{kTubeA, kTubeB, kMount};
    SceneSelection       view;
    view.setComponents(scene.objects(), tree);

    EXPECT_EQ(kTubeA, SceneSelection::clickedComponentId(scene.objects(), SelectionScene::kA1));
    view.setComponents(scene.objects(), tree);
    EXPECT_EQ(tree, view.getComponentIds());

    // Java's path, which the view must not take.
    SceneSelection java;
    java.setComponents(scene.objects(), tree);
    EXPECT_TRUE(scene.click(java, SelectionScene::kA1));
    EXPECT_EQ(Ids{kTubeA}, java.getComponentIds());
}

}  // namespace
}  // namespace QtRocket
