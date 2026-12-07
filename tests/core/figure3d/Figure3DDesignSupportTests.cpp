// The test support of the 3D pin families' designs (figure3d/Figure3DDesignSupport.h, Milestone 6,
// run 2, part G1): its unit tests, and the golden check that every design of the families and
// every case of figure3d-meshes and figure3d-scene loads or replays, settles and has the pinned
// components, of the pinned classes and names, at their tree indices.

#include "figure3d/Figure3DDesignSupport.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"
#include "figure3d/Figure3DScenePins.h"
#include "rocket/TestRockets.h"

namespace QtRocket::Test
{
namespace
{

/// A component line of a case.
[[nodiscard]] MeshCaseComponentPin caseLine(
    std::size_t stage, std::size_t depth, std::string className,
    std::vector<std::pair<std::string, std::string>> properties)
{
    return MeshCaseComponentPin{.stage      = stage,
                                .depth      = depth,
                                .className  = std::move(className),
                                .properties = std::move(properties),
                                .recorded   = true,
                                .dumped     = false};
}

/// A pinned component of the tree index @p tree, the class @p className and the name @p name.
[[nodiscard]] MeshComponentPin componentPin(std::size_t tree, std::string className,
                                            std::string name)
{
    MeshComponentPin pin;
    pin.tree      = tree;
    pin.className = std::move(className);
    pin.name      = std::move(name);
    return pin;
}

/// replayFigure3DPinCase() of the one line @p line in one active stage.
[[nodiscard]] Result<Figure3DPinCase> replayLine(MeshCaseComponentPin line)
{
    const std::vector<MeshCaseComponentPin> lines{std::move(line)};
    return replayFigure3DPinCase(lines, {true});
}

TEST(Figure3DDesignSupport, GivesTheMeshAsTheChecksValues)
{
    const Mesh       mesh({MeshVertex{.position  = Vector3f(1.0F, 2.0F, 3.0F),
                                      .normal    = Vector3f(0.0F, 1.0F, 0.0F),
                                      .uv        = Vector2f(0.25F, 0.75F),
                                      .surfaceId = surfaceIdValue(SurfaceId::AFT)},
                           MeshVertex{.position  = Vector3f(-1.0F, 0.5F, 0.0F),
                                      .normal    = Vector3f(1.0F, 0.0F, 0.0F),
                                      .uv        = Vector2f(1.0F, 0.0F),
                                      .surfaceId = surfaceIdValue(SurfaceId::EDGE)}},
                          {0, 1, 1});
    const MeshValues values = meshValuesOf(mesh);
    ASSERT_EQ(values.vertices.size(), 2U);
    EXPECT_EQ(values.vertices[0].position, (std::array<float, 3>{1.0F, 2.0F, 3.0F}));
    EXPECT_EQ(values.vertices[0].normal, (std::array<float, 3>{0.0F, 1.0F, 0.0F}));
    EXPECT_EQ(values.vertices[0].uv, (std::array<float, 2>{0.25F, 0.75F}));
    EXPECT_EQ(values.vertices[0].surface, 3);
    EXPECT_EQ(values.vertices[1].position, (std::array<float, 3>{-1.0F, 0.5F, 0.0F}));
    EXPECT_EQ(values.vertices[1].surface, 5);
    EXPECT_EQ(values.indices, (std::vector<std::uint32_t>{0, 1, 1}));
}

TEST(Figure3DDesignSupport, GivesTheRenderQualityOfAPinsQuality)
{
    EXPECT_EQ(renderQualityOf(MeshPinQuality::LOW), RenderQuality::LOW);
    EXPECT_EQ(renderQualityOf(MeshPinQuality::MEDIUM), RenderQuality::MEDIUM);
    EXPECT_EQ(renderQualityOf(MeshPinQuality::HIGH), RenderQuality::HIGH);
}

TEST(Figure3DDesignSupport, ReplaysACaseWithTheSettersOfItsLines)
{
    const std::vector<MeshCaseComponentPin> lines{
        caseLine(0, 1, "NoseCone",
                 {{"shapeType", "OGIVE"},
                  {"shapeParameter", "1"},
                  {"baseRadiusAutomatic", "false"},
                  {"baseRadius", "0.025"},
                  {"length", "0.1"}}),
        caseLine(0, 1, "BodyTube",
                 {{"outerRadiusAutomatic", "false"},
                  {"outerRadius", "0.025"},
                  {"length", "0.3"},
                  {"thickness", "0.001"},
                  {"insideColorComponentHandler.separateInsideOutside", "true"}}),
        caseLine(0, 2, "InnerTube",
                 {{"outerRadius", "0.0095"},
                  {"thickness", "0.0005"},
                  {"length", "0.07"},
                  {"axialMethod", "BOTTOM"},
                  {"motorMount", "true"},
                  {"motor", "C6_18mm"},
                  {"visible", "false"}}),
        caseLine(1, 1, "BodyTube", {{"length", "0.15"}}),
        caseLine(1, 2, "FreeformFinSet",
                 {{"finCount", "3"}, {"points", "0:0,0.004:0.02,0.01:0.016,0.01:0"}}),
    };
    const Result<Figure3DPinCase> replayed = replayFigure3DPinCase(lines, {true, false});
    ASSERT_TRUE(replayed.has_value()) << replayed.error().message;

    ASSERT_EQ(replayed->stages.size(), 2U);
    ASSERT_EQ(replayed->components.size(), 5U);
    const std::vector<const RocketComponent*> tree = replayed->treeComponents();
    // The rocket, the stage, the nose cone, the body tube and its inner tube, the second stage,
    // its body tube and its fin set.
    ASSERT_EQ(tree.size(), 8U);
    EXPECT_EQ(tree[2], replayed->components[0]);
    EXPECT_EQ(tree[4], replayed->components[2]);
    EXPECT_EQ(tree[5], replayed->stages[1]);
    EXPECT_EQ(tree[7], replayed->components[4]);

    const auto& nose = dynamic_cast<const NoseCone&>(*replayed->components[0]);
    EXPECT_EQ(nose.getShapeType(), TransitionShape::OGIVE);
    EXPECT_DOUBLE_EQ(nose.getBaseRadius(), 0.025);
    EXPECT_DOUBLE_EQ(nose.getLength(), 0.1);
    const auto& body = dynamic_cast<const BodyTube&>(*replayed->components[1]);
    EXPECT_FALSE(body.isOuterRadiusAutomatic());
    EXPECT_DOUBLE_EQ(body.getOuterRadius(), 0.025);
    EXPECT_DOUBLE_EQ(body.getThickness(), 0.001);
    EXPECT_TRUE(body.getInsideColorComponentHandler().isSeparateInsideOutside());
    const auto& inner = dynamic_cast<const InnerTube&>(*replayed->components[2]);
    EXPECT_EQ(inner.getAxialMethod(), AxialMethod::BOTTOM);
    EXPECT_TRUE(inner.isMotorMount());
    EXPECT_FALSE(inner.isVisible());
    ASSERT_NE(inner.getMotorConfig(replayed->configuration).getMotor(), nullptr);
    EXPECT_EQ(inner.getMotorConfig(replayed->configuration).getMotor()->getDesignation(),
              motorC6()->getDesignation());
    const auto& fins = dynamic_cast<const FreeformFinSet&>(*replayed->components[4]);
    EXPECT_EQ(fins.getFinCount(), 3);
    EXPECT_EQ(fins.getPointCount(), 4U);

    EXPECT_EQ(replayed->rocket->getSelectedConfiguration().getId(), replayed->configuration);
    EXPECT_TRUE(replayed->rocket->getSelectedConfiguration().isStageActive(
        replayed->stages[0]->getStageNumber()));
    EXPECT_FALSE(replayed->rocket->getSelectedConfiguration().isStageActive(
        replayed->stages[1]->getStageNumber()));
}

TEST(Figure3DDesignSupport, RefusesALineItCannotReplay)
{
    EXPECT_FALSE(replayLine(caseLine(0, 1, "Sleeve", {})).has_value());
    EXPECT_FALSE(replayLine(caseLine(0, 1, "BodyTube", {{"wingspan", "1"}})).has_value());
    EXPECT_FALSE(replayLine(caseLine(0, 1, "BodyTube", {{"length", "long"}})).has_value());
    EXPECT_FALSE(replayLine(caseLine(0, 1, "BodyTube", {{"tipChord", "0.1"}})).has_value());
    EXPECT_FALSE(replayLine(caseLine(0, 1, "BodyTube", {{"motor", "Z99"}})).has_value());
    EXPECT_FALSE(replayLine(caseLine(0, 1, "NoseCone", {{"motor", "C6_18mm"}})).has_value());
    EXPECT_FALSE(replayLine(caseLine(0, 2, "BodyTube", {})).has_value());
    // A stage holds no inner tube.
    EXPECT_FALSE(replayLine(caseLine(0, 1, "InnerTube", {})).has_value());
}

TEST(Figure3DDesignSupport, ListsThePinnedComponentsThatDiffer)
{
    const std::vector<MeshCaseComponentPin> lines{caseLine(0, 1, "BodyTube", {}),
                                                  caseLine(0, 2, "InnerTube", {})};
    const Result<Figure3DPinCase>           replayed = replayFigure3DPinCase(lines, {true});
    ASSERT_TRUE(replayed.has_value()) << replayed.error().message;
    const std::vector<const RocketComponent*> tree      = replayed->treeComponents();
    const std::string                         bodyName  = tree[2]->getName();
    const std::string                         innerName = tree[3]->getName();

    const std::vector<MeshComponentPin> same{componentPin(2, "BodyTube", bodyName),
                                             componentPin(3, "InnerTube", innerName)};
    EXPECT_TRUE(pinnedComponentDifferences(same, tree).empty());

    const std::vector<MeshComponentPin> other{componentPin(2, "Transition", bodyName),
                                              componentPin(3, "InnerTube", "Another"),
                                              componentPin(4, "InnerTube", innerName)};
    EXPECT_EQ(pinnedComponentDifferences(other, tree).size(), 3U);
}

// ----------------------------------------------------------------------------- the goldens

/// The differences between a replayed case and its scene run's components (tree, class, name).
[[nodiscard]] std::vector<std::string> sceneCaseDifferences(const SceneCasePin&    pin,
                                                            const Figure3DPinCase& replayed)
{
    if (!pin.run.has_value())
    {
        return {pin.name + ": no run"};
    }
    std::vector<MeshComponentPin> components;
    for (const SceneComponentPin& component : pin.run->components)
    {
        components.push_back(componentPin(component.tree, component.className, component.name));
    }
    return pinnedComponentDifferences(components, replayed.treeComponents());
}

/// The cases of @p kind "case" of the mesh family that replay with their recorded components at
/// their tree indices; each other one is a failure.
[[nodiscard]] std::size_t meshCasesReplayed(const Figure3DMeshPins& pins)
{
    std::size_t replayedCount = 0;
    for (const MeshCasePin& pin : pins.cases)
    {
        if (pin.kind != "case")
        {
            continue;
        }
        const Result<Figure3DPinCase> replayed = replayFigure3DPinCase(pin);
        if (!replayed.has_value())
        {
            ADD_FAILURE() << pin.name << ": " << replayed.error().message;
            continue;
        }
        // The rocket, the stages and one component per line.
        EXPECT_EQ(replayed->treeComponents().size(),
                  1 + pin.stagesActive.size() + pin.components.size())
            << pin.name;
        const std::vector<std::string> differences =
            pinnedComponentDifferences(pin.recorded, replayed->treeComponents());
        EXPECT_TRUE(differences.empty()) << pin.name << ": " << differences.front();
        ++replayedCount;
    }
    return replayedCount;
}

/// The cases of the scene family that are designs of cases.txt, replayed as the mesh family's;
/// each other one is a failure.
[[nodiscard]] std::size_t sceneCasesReplayed(const Figure3DScenePins& pins)
{
    std::size_t replayedCount = 0;
    for (const SceneCasePin& pin : pins.cases)
    {
        if (pin.kind != "case")
        {
            continue;
        }
        const Result<Figure3DPinCase> replayed =
            replayFigure3DPinCase(pin.components, pin.stagesActive);
        if (!replayed.has_value() || !pin.run.has_value())
        {
            ADD_FAILURE() << pin.name << ": not replayed";
            continue;
        }
        const std::vector<std::string> differences = sceneCaseDifferences(pin, *replayed);
        EXPECT_TRUE(differences.empty()) << pin.name << ": " << differences.front();
        ++replayedCount;
    }
    return replayedCount;
}

TEST(Figure3DDesignSupportGolden, LoadsEveryPinnedDesignAndCaseWithItsComponents)
{
    const Result<Figure3DMeshPins>& meshes = figure3DMeshPins();
    ASSERT_TRUE(meshes.has_value()) << meshes.error().message;
    const Result<std::vector<std::pair<std::string, std::string>>> designs = figure3DPinDesigns();
    ASSERT_TRUE(designs.has_value()) << designs.error().message;
    ASSERT_EQ(meshes->index.size(), designs->size());

    // Every design of the exit suite loads and settles with its pinned components at every
    // quality, its selected configuration the pinned one (the visitor fails a design that does
    // not).
    std::vector<std::string> visited;
    const std::size_t        count =
        visitFigure3DPinDesigns(*meshes, [&visited](const Figure3DPinDesignVisit& visit) {
            visited.push_back(visit.listed->design);
        });
    EXPECT_EQ(count, designs->size());
    ASSERT_EQ(visited.size(), designs->size());
    for (std::size_t i = 0; i < visited.size(); ++i)
    {
        EXPECT_EQ(visited[i], designs->at(i).first);
    }

    // Every pinned component of every quality, once.
    std::size_t pinnedComponents = 0;
    for (const MeshIndexDesignPin& listed : meshes->index)
    {
        for (const MeshPinQuality quality : listed.qualities)
        {
            pinnedComponents += meshes->design(listed.design)->at(quality)->components.size();
        }
    }
    EXPECT_EQ(visitFigure3DPinComponents(*meshes, [](const Figure3DPinComponentVisit&) { }),
              pinnedComponents);

    // Every case of both families replays with its recorded components.
    EXPECT_EQ(meshCasesReplayed(*meshes), 32U);
    const Result<Figure3DScenePins>& scenes = figure3DScenePins();
    ASSERT_TRUE(scenes.has_value()) << scenes.error().message;
    EXPECT_EQ(sceneCasesReplayed(*scenes), 6U);
}

TEST(Figure3DDesignSupportGolden, LoadsTheDocumentOfOneDesignAlone)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshDesignPins(
        figure3DMeshPinsDirectory(), "resave_example_a_simple_model_rocket");
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    EXPECT_EQ(pins->documents.size(), 1U);
    EXPECT_TRUE(pins->cases.empty());
    ASSERT_NE(pins->design("resave_example_a_simple_model_rocket"), nullptr);
    EXPECT_EQ(pins->design("resave_example_a_simple_model_rocket"),
              pins->design("example_a_simple_model_rocket"));
    EXPECT_EQ(pins->design("example_tube_fin_rocket"), nullptr);

    // That design is visited alone, at the quality the index lists for it.
    std::vector<MeshPinQuality> qualities;
    EXPECT_TRUE(visitFigure3DPinDesign(*pins, "resave_example_a_simple_model_rocket",
                                       [&qualities](const Figure3DPinDesignVisit& visit) {
                                           qualities = visit.listed->qualities;
                                       }));
    EXPECT_EQ(qualities, (std::vector<MeshPinQuality>{MeshPinQuality::HIGH}));
    EXPECT_EQ(visitFigure3DPinComponents(*pins, "resave_example_a_simple_model_rocket",
                                         [](const Figure3DPinComponentVisit&) { }),
              pins->design("resave_example_a_simple_model_rocket")
                  ->at(MeshPinQuality::HIGH)
                  ->components.size());

    // Every design of the index whose document it holds: the example and its re-save.
    std::vector<std::string> visited;
    EXPECT_EQ(visitFigure3DPinDesigns(*pins,
                                      [&visited](const Figure3DPinDesignVisit& visit) {
                                          visited.push_back(visit.listed->design);
                                      }),
              2U);
    EXPECT_EQ(visited, (std::vector<std::string>{"example_a_simple_model_rocket",
                                                 "resave_example_a_simple_model_rocket"}));

    const Result<Figure3DMeshPins> missing =
        loadFigure3DMeshDesignPins(figure3DMeshPinsDirectory(), "no such design");
    ASSERT_FALSE(missing.has_value());
    EXPECT_EQ(missing.error().code, ErrorCode::NOT_FOUND);
}

TEST(Figure3DDesignSupportGolden, LoadsTheCasesAlone)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshCasePins(figure3DMeshPinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    EXPECT_TRUE(pins->documents.empty());
    EXPECT_EQ(pins->cases.size(), 41U);
    EXPECT_FALSE(pins->caseToolFixes.empty());
    EXPECT_EQ(pins->index.size(), 66U);
}

}  // namespace
}  // namespace QtRocket::Test
