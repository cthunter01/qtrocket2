// The material goldens' shared support (Figure3DMaterialSupport.h), on hand-made values: the
// decals QtRocket's loader ignores in the parallel booster's re-save (decision D8), taken away from
// that design's pinned objects alone, and a record that refuses a frame plan of other objects (the
// plan's entries name their objects by id).

#include "figure3d/Figure3DMaterialSupport.h"

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "figure3d/Figure3DMaterialPins.h"

namespace QtRocket::Test
{
namespace
{

using Problems = std::vector<std::string>;

/// A pinned object whose decal image @p missingImage did not load (none: no decal).
[[nodiscard]] MaterialObjectPin pinnedObjectMissing(std::optional<std::string> missingImage)
{
    MaterialObjectPin object;
    object.material.missingImage = std::move(missingImage);
    return object;
}

/// The six pinned images of the parallel booster's re-save, then an image of another name and an
/// object without one.
[[nodiscard]] std::vector<MaterialObjectPin> parallelBoosterObjects()
{
    constexpr std::array<std::string_view, 6> kImages{
        "decals/wadding.png", "decals/spiral-wound-alpha.png", "decals/balsa.jpg",
        "decals/wood.jpg",    "decals/hardboard.jpg",          "decals/chute.jpg"};
    std::vector<MaterialObjectPin> objects;
    objects.reserve(kImages.size() + 2);
    for (const std::string_view image : kImages)
    {
        objects.push_back(pinnedObjectMissing(std::string(image)));
    }
    objects.push_back(pinnedObjectMissing(std::string("decals/other.png")));
    objects.push_back(pinnedObjectMissing(std::nullopt));
    return objects;
}

/// The missing images of @p objects, in order ("" for none).
[[nodiscard]] std::vector<std::string> missingImagesOf(
    const std::vector<MaterialObjectPin>& objects)
{
    std::vector<std::string> images;
    images.reserve(objects.size());
    for (const MaterialObjectPin& object : objects)
    {
        images.push_back(object.material.missingImage.value_or(""));
    }
    return images;
}

TEST(Figure3DMaterialSupport, TakesAwayTheImagesOfTheDecalsTheLoaderIgnores)
{
    Problems                             problems;
    const std::vector<MaterialObjectPin> resave = figure3DMaterialPinsWithoutIgnoredDecals(
        parallelBoosterObjects(), kFigure3DMaterialIgnoredDecalsDesign, problems);
    EXPECT_EQ(problems, Problems{});
    EXPECT_EQ(missingImagesOf(resave),
              (std::vector<std::string>{"", "", "", "", "", "", "decals/other.png", ""}));
}

TEST(Figure3DMaterialSupport, LeavesEveryOtherDesignAsItIs)
{
    Problems                             problems;
    const std::vector<MaterialObjectPin> example = figure3DMaterialPinsWithoutIgnoredDecals(
        parallelBoosterObjects(), "example_parallel_booster_staging", problems);
    EXPECT_EQ(problems, Problems{});
    EXPECT_EQ(missingImagesOf(example), missingImagesOf(parallelBoosterObjects()));
}

TEST(Figure3DMaterialSupport, ReportsAnIgnoredDecalsImageItDoesNotMeet)
{
    std::vector<MaterialObjectPin> objects = parallelBoosterObjects();
    objects.erase(objects.begin() + 2);  // decals/balsa.jpg
    Problems                             problems;
    const std::vector<MaterialObjectPin> resave = figure3DMaterialPinsWithoutIgnoredDecals(
        objects, kFigure3DMaterialIgnoredDecalsDesign, problems);
    EXPECT_EQ(problems, (Problems{"resave_example_parallel_booster_staging: 5 of the 6 ignored "
                                  "decals' images pinned"}));
    EXPECT_EQ(missingImagesOf(resave),
              (std::vector<std::string>{"", "", "", "", "", "decals/other.png", ""}));
}

/// A body tube's PRIMARY part with its own material.
[[nodiscard]] SceneObject tubePartOf(const BodyTube& tube)
{
    return SceneObject::componentPart(tube, ComponentAppearanceRole::PRIMARY,
                                      std::make_shared<const Mesh>(), Matrix4f{},
                                      Material3DFactory::createFrom(tube));
}

/// What figure3DMaterialRecordOf() makes of @p objects with the plans of @p planned.
[[nodiscard]] Figure3DMaterialRecord recordWithPlansOf(const std::vector<SceneObject>& objects,
                                                       const std::vector<SceneObject>& planned,
                                                       const BodyTube&                 tube)
{
    constexpr std::array      kModes{MaterialPinMode::FINISHED, MaterialPinMode::XRAY};
    const InMemoryPreferences preferences;
    UnfinishedMaterialCache   unfinishedMaterials;
    const std::array<const RocketComponent*, 1> tree{&tube};
    const std::map<MaterialPinMode, FramePlan>  plans = figure3DMaterialPlansOf(
        planned, kModes, RenderQuality::HIGH, preferences, unfinishedMaterials);
    return figure3DMaterialRecordOf(objects, plans, tree);
}

TEST(Figure3DMaterialSupport, RecordsTheObjectsOfTheirOwnPlans)
{
    const BodyTube                 tube;
    const std::vector<SceneObject> scene{tubePartOf(tube), tubePartOf(tube)};
    const Figure3DMaterialRecord   record = recordWithPlansOf(scene, scene, tube);
    EXPECT_EQ(record.problems, Problems{});
    ASSERT_EQ(record.objects.size(), 1U);
    EXPECT_EQ(record.objects[0].instances, 2U);
    EXPECT_EQ(record.objects[0].modes.size(), 2U);
}

// A plan reads its objects by index: one of the same values but of other objects (a scene built
// again) is refused, and so is one of another count; their modes are left out.
TEST(Figure3DMaterialSupport, RefusesThePlansOfOtherObjects)
{
    const BodyTube                 tube;
    const std::vector<SceneObject> scene{tubePartOf(tube), tubePartOf(tube)};
    const std::vector<SceneObject> rebuilt{tubePartOf(tube), tubePartOf(tube)};
    const Figure3DMaterialRecord   other = recordWithPlansOf(scene, rebuilt, tube);
    EXPECT_EQ(other.problems, (Problems{"the plan in FINISHED: its object 0 is not the scene's",
                                        "the plan in XRAY: its object 0 is not the scene's"}));
    ASSERT_EQ(other.objects.size(), 1U);
    EXPECT_TRUE(other.objects[0].modes.empty());

    const std::vector<SceneObject> fewer{scene[0]};
    const Figure3DMaterialRecord   shorter = recordWithPlansOf(scene, fewer, tube);
    EXPECT_EQ(shorter.problems, (Problems{"the plan in FINISHED holds 1 objects, the scene 2",
                                          "the plan in XRAY holds 1 objects, the scene 2"}));
}

}  // namespace
}  // namespace QtRocket::Test
