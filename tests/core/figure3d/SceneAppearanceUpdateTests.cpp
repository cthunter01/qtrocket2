#include "QtRocket/figure3d/SceneAppearanceUpdate.h"

#include <cstddef>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "rocket/TestRockets.h"

// SceneAppearanceUpdate: an appearance-only change applied to the scene's objects in place
// (RocketSceneSynchronizer.java:292-330), with the subjects captured again so that a mount's
// figure colour reaches its motors, which Java reads live.

namespace QtRocket
{
namespace
{

/// The objects of a scene: two instances of a body tube's outside, one of its inside, a nose
/// cone, an inner tube (a mount) and its motor, and an origin axis.
class AppearanceScene
{
public:
    static constexpr std::size_t kTubeOutside1 = 0;
    static constexpr std::size_t kTubeInside   = 1;
    static constexpr std::size_t kTubeOutside2 = 2;
    static constexpr std::size_t kNose         = 3;
    static constexpr std::size_t kMount        = 4;
    static constexpr std::size_t kMotor        = 5;
    static constexpr std::size_t kAxis         = 6;

    AppearanceScene()
    {
        m_tube.getInsideColorComponentHandler().setSeparateInsideOutside(true);
        m_tube.getInsideColorComponentHandler().setInsideAppearance(
            Appearance(Color{0, 128, 0}, 0.2));
        const ComponentAppearancesSnapshot tubeAppearances =
            Material3DFactory::captureComponentAppearances(m_tube);
        const Material3D outside = Material3DFactory::createFrom(
            tubeAppearances.forRole(ComponentAppearanceRole::PRIMARY));
        const Material3D inside = Material3DFactory::createFrom(
            tubeAppearances.forRole(ComponentAppearanceRole::SECONDARY));

        m_objects.push_back(part(m_tube, ComponentAppearanceRole::PRIMARY, outside));
        m_objects.push_back(part(m_tube, ComponentAppearanceRole::SECONDARY, inside));
        m_objects.push_back(part(m_tube, ComponentAppearanceRole::PRIMARY, outside));
        m_objects.push_back(
            part(m_nose, ComponentAppearanceRole::PRIMARY, Material3DFactory::createFrom(m_nose)));
        m_objects.push_back(part(m_mount, ComponentAppearanceRole::PRIMARY,
                                 Material3DFactory::createFrom(m_mount)));
        m_objects.push_back(SceneObject::motorInstance(m_mount, m_motor, m_mesh, Matrix4f{},
                                                       Material3DFactory::createFrom(*m_motor)));
        m_objects.push_back(SceneObject::originAxis(m_mesh, Material3D{}, true));
    }

    [[nodiscard]] BodyTube&                 tube() noexcept { return m_tube; }
    [[nodiscard]] NoseCone&                 nose() noexcept { return m_nose; }
    [[nodiscard]] InnerTube&                mount() noexcept { return m_mount; }
    [[nodiscard]] const Motor&              motor() const noexcept { return *m_motor; }
    [[nodiscard]] std::vector<SceneObject>& objects() noexcept { return m_objects; }
    [[nodiscard]] const SceneObject& at(std::size_t index) const { return m_objects.at(index); }

private:
    [[nodiscard]] SceneObject part(const RocketComponent& component, ComponentAppearanceRole role,
                                   const Material3D& material) const
    {
        return SceneObject::componentPart(component, role, m_mesh, Matrix4f{}, material);
    }

    std::shared_ptr<const Mesh>  m_mesh{std::make_shared<const Mesh>()};
    BodyTube                     m_tube;
    NoseCone                     m_nose;
    InnerTube                    m_mount;
    std::shared_ptr<const Motor> m_motor{Test::motorA8()};
    std::vector<SceneObject>     m_objects;
};

/// A texture check that counts its calls and loads every image.
class CountingTextureCheck
{
public:
    [[nodiscard]] Material3DFactory::TextureLoadCheck check()
    {
        return [this](const TextureSource&) {
            ++m_calls;
            return true;
        };
    }

    [[nodiscard]] int calls() const noexcept { return m_calls; }

private:
    int m_calls{0};
};

/// The update of a body tube that is gone by the time it is applied.
[[nodiscard]] SceneAppearanceUpdate updateOfAGoneTube()
{
    BodyTube gone;
    gone.setColor(Color{9, 9, 9});
    return SceneAppearanceUpdate::capture(gone);
}

/// The colour "3D Figure" binds for @p object at the default preferences.
[[nodiscard]] Vector3f figureColourOf(const SceneObject& object)
{
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::XRAY);
    const InMemoryPreferences preferences;
    return MaterialBinding::compute(object.getMaterialSubject(), object.getMaterial(), config,
                                    preferences)
        .objectColor;
}

// capture(): the component's id, both roles' appearances and the subjects of its own objects and
// of the motors grouped with it, as they are now.
TEST(SceneAppearanceUpdate, CaptureHoldsTheComponentsValues)
{
    AppearanceScene scene;
    scene.mount().setColor(Color{1, 2, 3});
    const SceneAppearanceUpdate update = SceneAppearanceUpdate::capture(scene.mount());
    EXPECT_EQ(scene.mount().getId(), update.componentId);
    EXPECT_EQ(Material3DFactory::captureComponentAppearances(scene.mount()), update.appearances);
    EXPECT_EQ(MaterialSubject::ofComponent(scene.mount()), update.componentSubject);
    EXPECT_EQ(MaterialSubject::ofMotor(scene.mount()), update.motorSubject);
}

// Each role's material is updated once and given to every object of the role (Java's shared
// Appearance3D); the texture check is asked once per role, not per object.
TEST(SceneAppearanceUpdate, UpdatesEachRoleOnce)
{
    AppearanceScene scene;
    scene.tube().setAppearance(
        Appearance(Color{200, 10, 10}, 0.7,
                   Decal(Coordinate(0.0, 0.0), Coordinate(0.0, 0.0), Coordinate(1.0, 1.0), 0.0,
                         "decals/stripe.png", Decal::EdgeMode::REPEAT)));
    scene.tube().getInsideColorComponentHandler().setInsideAppearance(
        Appearance(Color{10, 10, 200}, 0.4));
    const SceneAppearanceUpdate update = SceneAppearanceUpdate::capture(scene.tube());

    Material3D expectedOutside = scene.at(AppearanceScene::kTubeOutside1).getMaterial();
    Material3DFactory::updateFrom(expectedOutside,
                                  update.appearances.forRole(ComponentAppearanceRole::PRIMARY));
    Material3D expectedInside = scene.at(AppearanceScene::kTubeInside).getMaterial();
    Material3DFactory::updateFrom(expectedInside,
                                  update.appearances.forRole(ComponentAppearanceRole::SECONDARY));

    CountingTextureCheck loads;
    update.applyTo(scene.objects(), loads.check());

    EXPECT_EQ(1, loads.calls());  // the outside's decal, once for its two instances
    EXPECT_EQ(expectedOutside, scene.at(AppearanceScene::kTubeOutside1).getMaterial());
    EXPECT_EQ(expectedOutside, scene.at(AppearanceScene::kTubeOutside2).getMaterial());
    EXPECT_EQ(Material3D::RenderStyle::TEXTURED,
              scene.at(AppearanceScene::kTubeOutside2).getMaterial().getStyle());
    EXPECT_EQ(expectedInside, scene.at(AppearanceScene::kTubeInside).getMaterial());
    EXPECT_EQ(Material3D(Vector3f(10.0F / 255.0F, 10.0F / 255.0F, 200.0F / 255.0F)).getColor(),
              scene.at(AppearanceScene::kTubeInside).getMaterial().getColor());
}

// The objects of other components and of no component stay as they are; the update's component
// keeps its objects' ids.
TEST(SceneAppearanceUpdate, LeavesOtherObjectsAlone)
{
    AppearanceScene                scene;
    const std::vector<SceneObject> before = scene.objects();
    scene.nose().setAppearance(Appearance(Color{50, 60, 70}, 0.9));
    SceneAppearanceUpdate::capture(scene.nose()).applyTo(scene.objects());

    EXPECT_EQ(before[AppearanceScene::kTubeOutside1], scene.at(AppearanceScene::kTubeOutside1));
    EXPECT_EQ(before[AppearanceScene::kTubeInside], scene.at(AppearanceScene::kTubeInside));
    EXPECT_EQ(before[AppearanceScene::kMount], scene.at(AppearanceScene::kMount));
    EXPECT_EQ(before[AppearanceScene::kMotor], scene.at(AppearanceScene::kMotor));
    EXPECT_EQ(before[AppearanceScene::kAxis], scene.at(AppearanceScene::kAxis));
    EXPECT_EQ(before[AppearanceScene::kNose].getId(), scene.at(AppearanceScene::kNose).getId());
    EXPECT_NE(before[AppearanceScene::kNose].getMaterial(),
              scene.at(AppearanceScene::kNose).getMaterial());
}

// A mount's new figure colour (setColor(), a NONFUNCTIONAL change: no rebuild) reaches its motor's
// subject, and "3D Figure" draws the motor in it at once, as Java, which reads the mount's colour
// at every bind. The motor's material stays its own (it has no appearance source).
TEST(SceneAppearanceUpdate, AMountsColourReachesItsMotor)
{
    AppearanceScene  scene;
    const Material3D motorMaterial = scene.at(AppearanceScene::kMotor).getMaterial();
    const Vector3f   oldColour     = figureColourOf(scene.at(AppearanceScene::kMotor));

    scene.mount().setColor(Color{200, 0, 0});
    SceneAppearanceUpdate::capture(scene.mount()).applyTo(scene.objects());

    EXPECT_EQ(MaterialSubject::ofMotor(scene.mount()),
              scene.at(AppearanceScene::kMotor).getMaterialSubject());
    EXPECT_EQ(MaterialSubject::ofComponent(scene.mount()),
              scene.at(AppearanceScene::kMount).getMaterialSubject());
    EXPECT_EQ(motorMaterial, scene.at(AppearanceScene::kMotor).getMaterial());
    EXPECT_EQ(Material3DFactory::createFrom(scene.motor()),
              scene.at(AppearanceScene::kMotor).getMaterial());
    const Vector3f newColour = MaterialBinding::figureXrayBaseColor(Color{200, 0, 0});
    EXPECT_NE(oldColour, newColour);
    EXPECT_EQ(newColour, figureColourOf(scene.at(AppearanceScene::kMotor)));
    EXPECT_EQ(newColour, figureColourOf(scene.at(AppearanceScene::kMount)));
}

// An update holds values and an id: it applies after its component is gone, and an update of a
// component without objects changes nothing.
TEST(SceneAppearanceUpdate, OutlivesItsComponent)
{
    AppearanceScene                scene;
    const std::vector<SceneObject> before = scene.objects();
    updateOfAGoneTube().applyTo(scene.objects());
    EXPECT_EQ(before, scene.objects());
}

}  // namespace
}  // namespace QtRocket
