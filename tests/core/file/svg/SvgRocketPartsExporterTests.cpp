#include "QtRocket/file/svg/SvgRocketPartsExporter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/svg/FinSvgExporter.h"
#include "QtRocket/file/svg/RailButtonSvgExporter.h"
#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ClusterConfiguration.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"
#include "TestTempDir.h"
#include "file/svg/SvgExporterTestSupport.h"
#include "goldens/GoldenExamples.h"
#include "rocket/TestRockets.h"

// SvgRocketPartsExporter: OpenRocket has no JUnit test of its SVGRocketPartsExporter (Swing's
// gui/export). These tests pin the rules of SVGRocketPartsExporter.java read line by line: the
// components offered (collectExportableComponents(), lines 135-172), the parts drawn
// (collectRecursive(), lines 174-213), the layout (calculateRowWidth() and layoutParts(), lines
// 67-106) and the factories of Part (lines 232-283), with QtRocket's fixes of OpenRocket bugs 188
// (a fore shoulder kept inside its part's tile) and 189 (the part spacing after every part), each
// in a test that fails on Java's layout. The examples' sheets are compared with OpenRocket's byte
// for byte by SvgExportGolden; here they are checked for their structure.

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::ClusterConfiguration;
using QtRocket::Color;
using QtRocket::ComponentFactory;
using QtRocket::ComponentKind;
using QtRocket::ErrorCode;
using QtRocket::FinSvgExporter;
using QtRocket::LoadedDocument;
using QtRocket::MassComponent;
using QtRocket::NoseCone;
using QtRocket::Parachute;
using QtRocket::PodSet;
using QtRocket::RailButton;
using QtRocket::RailButtonSvgExporter;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::SvgBuilder;
using QtRocket::SvgExportOptions;
using QtRocket::SvgRocketPartsExporter;
using QtRocket::Transition;
using QtRocket::TransitionShape;
using QtRocket::TrapezoidFinSet;
using QtRocket::Uuid;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::SvgPathPoint;

using Part      = SvgRocketPartsExporter::Part;
using PartShape = SvgRocketPartsExporter::PartShape;

constexpr Color kBlack{0, 0, 0};
constexpr Color kGray{128, 128, 128};
constexpr Color kGreen{0, 128, 0};

/// Millimetres per metre: the sheet's coordinates are the parts' metres times 1000.
constexpr double kMm = 1000.0;
/// The padding around a part, in mm.
constexpr double kPaddingMm = SvgRocketPartsExporter::kPartPadding * kMm;
/// The room a label takes below its part, in mm (2 mm of spacing and 3 mm of text).
constexpr double kLabelRoomMm = 5.0;
/// How far a number of the sheet (written with three decimals) and a value computed from other
/// numbers of it may be apart, in mm.
constexpr double kSheetTolerance = 0.002;

/// The SVG options dialog's defaults (the preferences' defaults): black outlines of 0.1 mm, no
/// crosshair, black labels, the parts 10 mm apart.
[[nodiscard]] SvgExportOptions dialogDefaults()
{
    return {kBlack, 0.1, false, kGray, 2.0, true, kBlack, 0.01};
}

/// What the export does with a component of one kind (SVGRocketPartsExporter.java): whether it
/// offers it (collectExportableRecursive()'s instanceof tests) and how it draws it
/// (collectRecursive()'s chain of factories).
struct KindRule
{
    ComponentKind            kind{ComponentKind::ROCKET};
    bool                     offered{false};
    std::optional<PartShape> shape;
};

/// The rule of every kind, read from SVGRocketPartsExporter.java.
constexpr std::array<KindRule, 22> kKindRules{{
    {.kind = ComponentKind::ROCKET, .offered = true, .shape = std::nullopt},
    {.kind = ComponentKind::AXIAL_STAGE, .offered = true, .shape = std::nullopt},
    {.kind = ComponentKind::PARALLEL_STAGE, .offered = true, .shape = std::nullopt},
    {.kind = ComponentKind::POD_SET, .offered = true, .shape = std::nullopt},
    {.kind = ComponentKind::BODY_TUBE, .offered = true, .shape = PartShape::TUBE},
    {.kind = ComponentKind::TRANSITION, .offered = true, .shape = PartShape::PROFILE},
    {.kind = ComponentKind::NOSE_CONE, .offered = true, .shape = PartShape::PROFILE},
    {.kind = ComponentKind::TRAPEZOID_FIN_SET, .offered = true, .shape = PartShape::FIN_SET},
    {.kind = ComponentKind::ELLIPTICAL_FIN_SET, .offered = true, .shape = PartShape::FIN_SET},
    {.kind = ComponentKind::FREEFORM_FIN_SET, .offered = true, .shape = PartShape::FIN_SET},
    {.kind = ComponentKind::TUBE_FIN_SET, .offered = true, .shape = PartShape::TUBE},
    {.kind = ComponentKind::LAUNCH_LUG, .offered = true, .shape = PartShape::TUBE},
    {.kind = ComponentKind::RAIL_BUTTON, .offered = true, .shape = PartShape::RAIL_BUTTON},
    {.kind = ComponentKind::INNER_TUBE, .offered = true, .shape = PartShape::TUBE},
    {.kind = ComponentKind::TUBE_COUPLER, .offered = true, .shape = PartShape::TUBE},
    {.kind = ComponentKind::ENGINE_BLOCK, .offered = true, .shape = PartShape::TUBE},
    {.kind = ComponentKind::CENTERING_RING, .offered = true, .shape = PartShape::TUBE},
    {.kind = ComponentKind::BULKHEAD, .offered = true, .shape = PartShape::TUBE},
    {.kind = ComponentKind::MASS_COMPONENT, .offered = false, .shape = std::nullopt},
    {.kind = ComponentKind::SHOCK_CORD, .offered = false, .shape = std::nullopt},
    {.kind = ComponentKind::PARACHUTE, .offered = false, .shape = std::nullopt},
    {.kind = ComponentKind::STREAMER, .offered = false, .shape = std::nullopt},
}};

/// The rule of @p kind (kKindRules).
[[nodiscard]] const KindRule& kindRuleOf(ComponentKind kind)
{
    for (const KindRule& rule : kKindRules)
    {
        if (rule.kind == kind)
        {
            return rule;
        }
    }
    ADD_FAILURE() << "no rule for " << QtRocket::xmlName(kind);
    return kKindRules.front();
}

/// The ids of @p parts, in order.
[[nodiscard]] std::vector<Uuid> partIds(std::span<const Part> parts)
{
    std::vector<Uuid> ids;
    ids.reserve(parts.size());
    for (const Part& part : parts)
    {
        ids.push_back(part.componentId);
    }
    return ids;
}

/// The shapes of @p parts, in order.
[[nodiscard]] std::vector<PartShape> partShapes(std::span<const Part> parts)
{
    std::vector<PartShape> shapes;
    shapes.reserve(parts.size());
    for (const Part& part : parts)
    {
        shapes.push_back(part.shape);
    }
    return shapes;
}

/// The ids of @p components, in order.
[[nodiscard]] std::vector<Uuid> idsOf(std::initializer_list<const RocketComponent*> components)
{
    std::vector<Uuid> ids;
    ids.reserve(components.size());
    for (const RocketComponent* const component : components)
    {
        ids.push_back(component->getId());
    }
    return ids;
}

/// The ids of the subtree of @p component (in tree order) whose kind's rule @p wanted accepts.
template <class Predicate>
void collectIdsByRule(const RocketComponent& component, const Predicate& wanted,
                      std::vector<Uuid>& ids)
{
    if (wanted(kindRuleOf(component.kind())))
    {
        ids.push_back(component.getId());
    }
    for (const RocketComponent* const child : component.getChildren())
    {
        collectIdsByRule(*child, wanted, ids);
    }
}

/// The components of the subtree of @p root the export offers, by kKindRules, in tree order.
[[nodiscard]] std::vector<Uuid> offeredByTheRules(const RocketComponent& root)
{
    std::vector<Uuid> ids;
    collectIdsByRule(root, [](const KindRule& rule) { return rule.offered; }, ids);
    return ids;
}

/// The components of the subtree of @p root the export draws, by kKindRules, in tree order.
[[nodiscard]] std::vector<Uuid> drawnByTheRules(const RocketComponent& root)
{
    std::vector<Uuid> ids;
    collectIdsByRule(root, [](const KindRule& rule) { return rule.shape.has_value(); }, ids);
    return ids;
}

/// buildSheet() of @p componentIds of @p root with @p options, finalized; an empty sheet after a
/// failure (which fails the test).
[[nodiscard]] SvgBuilder sheetOf(const RocketComponent& root, std::span<const Uuid> componentIds,
                                 const SvgExportOptions& options)
{
    Result<SvgBuilder> sheet = SvgRocketPartsExporter::buildSheet(root, componentIds, options);
    if (!sheet)
    {
        ADD_FAILURE() << sheet.error().toString();
        return {};
    }
    sheet->finalizeSvg();
    return std::move(*sheet);
}

/// The sheet of the whole subtree of @p root with @p options.
[[nodiscard]] SvgBuilder sheetOfAll(const RocketComponent& root, const SvgExportOptions& options)
{
    const std::array<Uuid, 1> rootId{root.getId()};
    return sheetOf(root, rootId, options);
}

/// The elements of @p sheet named @p name, in order.
[[nodiscard]] std::vector<SvgBuilder::Element> sheetElementsNamed(const SvgBuilder& sheet,
                                                                  std::string_view  name)
{
    std::vector<SvgBuilder::Element> elements;
    for (const SvgBuilder::Element& element : sheet.elements())
    {
        if (element.name == name)
        {
            elements.push_back(element);
        }
    }
    return elements;
}

/// The value of the attribute @p name of @p element, empty when it has none.
[[nodiscard]] std::string sheetAttribute(const SvgBuilder::Element& element, std::string_view name)
{
    return std::string(element.attribute(name).value_or(std::string_view{}));
}

/// The number the attribute @p name of @p element holds, NaN when it holds none.
[[nodiscard]] double sheetNumber(const SvgBuilder::Element& element, std::string_view name)
{
    return QtRocket::Strings::javaParseDouble(element.attribute(name).value_or(std::string_view{}))
        .value_or(std::numeric_limits<double>::quiet_NaN());
}

/// The first point of the path @p index of @p sheet (in the order of its paths), in mm; NaN when
/// there is no such path.
[[nodiscard]] SvgPathPoint firstPointOfPath(const SvgBuilder& sheet, std::size_t index)
{
    const std::vector<SvgBuilder::Element> paths = sheetElementsNamed(sheet, "path");
    if (index >= paths.size())
    {
        ADD_FAILURE() << "no path " << index << " among " << paths.size();
        return {.x = std::numeric_limits<double>::quiet_NaN(),
                .y = std::numeric_limits<double>::quiet_NaN()};
    }
    const std::vector<SvgPathPoint> points =
        QtRocket::Test::svgPathPoints(sheetAttribute(paths[index], "d"));
    if (points.empty())
    {
        ADD_FAILURE() << "path " << index << " has no point";
        return {.x = std::numeric_limits<double>::quiet_NaN(),
                .y = std::numeric_limits<double>::quiet_NaN()};
    }
    return points.front();
}

/// The texts of the labels of @p sheet, in order.
[[nodiscard]] std::vector<std::string> labelTexts(const SvgBuilder& sheet)
{
    std::vector<std::string> texts;
    for (const SvgBuilder::Element& label : sheetElementsNamed(sheet, "text"))
    {
        texts.push_back(label.text);
    }
    return texts;
}

/// The label @p index of @p sheet (in the order of its texts); an empty element after a failure
/// when there is none.
[[nodiscard]] SvgBuilder::Element labelAt(const SvgBuilder& sheet, std::size_t index)
{
    const std::vector<SvgBuilder::Element> labels = sheetElementsNamed(sheet, "text");
    if (index >= labels.size())
    {
        ADD_FAILURE() << "no label " << index << " among " << labels.size();
        return {};
    }
    return labels[index];
}

/// The part @p index of @p parts; an empty part after a failure when there is none.
[[nodiscard]] Part partAt(std::span<const Part> parts, std::size_t index)
{
    if (index >= parts.size())
    {
        ADD_FAILURE() << "no part " << index << " among " << parts.size();
        return {};
    }
    return parts[index];
}

/// A rocket with one stage, for the hand-made designs of the tests.
struct PartsRocket
{
    std::unique_ptr<Rocket> rocket = std::make_unique<Rocket>();
    AxialStage*             stage{nullptr};

    PartsRocket() { stage = &rocket->addChild(std::make_unique<AxialStage>()); }
};

/// A body tube of @p length and @p radius with a 1 mm wall, added at the end of @p stage.
BodyTube& addBodyTube(AxialStage& stage, double length, double radius)
{
    return stage.addChild(std::make_unique<BodyTube>(length, radius, 0.001));
}

/// Where a component of @p kind goes in @p host, beside @p body: into the body tube when it fits
/// there, else into the stage, else into the rocket.
[[nodiscard]] RocketComponent& hostOf(const PartsRocket& host, BodyTube& body, ComponentKind kind)
{
    if (body.isCompatible(kind))
    {
        return body;
    }
    if (host.stage->isCompatible(kind))
    {
        return *host.stage;
    }
    return *host.rocket;
}

// ---- What the export offers and draws

/// Checks @p rule on a component of its kind: added where it fits to a rocket with a stage and a
/// body tube (the rocket itself, empty, for ROCKET).
void expectKindRule(const KindRule& rule)
{
    SCOPED_TRACE(std::string(QtRocket::xmlName(rule.kind)));
    const PartsRocket                host;
    BodyTube&                        body = addBodyTube(*host.stage, 0.3, 0.025);
    const RocketComponent*           component{nullptr};
    std::unique_ptr<RocketComponent> emptyRocket;
    if (rule.kind == ComponentKind::ROCKET)
    {
        emptyRocket = std::make_unique<Rocket>();
        component   = emptyRocket.get();
    }
    else
    {
        component = &hostOf(host, body, rule.kind)
                         .addChild(ComponentFactory::createWithBuiltinMaterials(rule.kind));
    }

    const std::vector<Uuid> offered =
        SvgRocketPartsExporter::collectExportableComponents(*component);
    EXPECT_EQ(offered, rule.offered ? std::vector<Uuid>{component->getId()} : std::vector<Uuid>{});

    const std::vector<Part> parts = SvgRocketPartsExporter::collectParts(*component);
    EXPECT_EQ(partIds(parts),
              rule.shape ? std::vector<Uuid>{component->getId()} : std::vector<Uuid>{});
    EXPECT_EQ(partShapes(parts),
              rule.shape ? std::vector<PartShape>{*rule.shape} : std::vector<PartShape>{});
    EXPECT_EQ(SvgRocketPartsExporter::exportsAnyPart(*component), rule.shape.has_value());
}

/// Checks every rule of kKindRules.
void expectEveryKindRule()
{
    for (const KindRule& rule : kKindRules)
    {
        expectKindRule(rule);
    }
}

}  // namespace

// Each kind alone: the export offers the kinds it draws and every assembly (the dialog's tree),
// and draws a ring component, a body tube, a launch lug and a tube fin set as tubes, a fin set as
// a fin, a nose cone and a transition as profiles, a rail button as a rail button, and nothing of
// the assemblies, mass components and recovery parts.
TEST(SvgRocketPartsExporter, OffersAndDrawsEachKindAsJavaDoes)
{
    expectEveryKindRule();
}

// The Estes Alpha III (TestRockets.makeEstesAlphaIII()): the rocket, its stage, the nose cone, the
// body tube and the body tube's fins, launch lug, motor mount with its engine block and centering
// rings, in tree order; its parachute is not offered.
TEST(SvgRocketPartsExporter, OffersTheComponentsInTreeOrder)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    EXPECT_EQ(SvgRocketPartsExporter::collectExportableComponents(*alpha.rocket),
              idsOf({alpha.rocket.get(), alpha.stage, alpha.nose, alpha.body, alpha.fins, alpha.lug,
                     alpha.inner, alpha.block, alpha.rings}));
    EXPECT_EQ(SvgRocketPartsExporter::collectExportableComponents(*alpha.inner),
              idsOf({alpha.inner, alpha.block}));
    EXPECT_EQ(SvgRocketPartsExporter::collectExportableComponents(*alpha.chute),
              std::vector<Uuid>{});
}

// A selected component brings the parts of its subtree, depth first (Java recurses into the
// children of every component it processes).
TEST(SvgRocketPartsExporter, DrawsTheSubtreeOfEverySelectedComponent)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    const std::vector<Uuid>                 body = idsOf({alpha.body});
    const std::vector<Part> parts = SvgRocketPartsExporter::collectParts(*alpha.rocket, body);
    EXPECT_EQ(partIds(parts),
              idsOf({alpha.body, alpha.fins, alpha.lug, alpha.inner, alpha.block, alpha.rings}));
    EXPECT_EQ(partShapes(parts),
              (std::vector<PartShape>{PartShape::TUBE, PartShape::FIN_SET, PartShape::TUBE,
                                      PartShape::TUBE, PartShape::TUBE, PartShape::TUBE}));

    const std::vector<Uuid> stage = idsOf({alpha.stage});
    EXPECT_EQ(partIds(SvgRocketPartsExporter::collectParts(*alpha.rocket, stage)),
              idsOf({alpha.nose, alpha.body, alpha.fins, alpha.lug, alpha.inner, alpha.block,
                     alpha.rings}));
}

// The selection's order is the parts' order, and a component comes where it comes first: the
// lug, then the body tube with the rest of its subtree, then the fins (already drawn) and the
// rocket, which brings only the nose cone.
TEST(SvgRocketPartsExporter, TakesTheSelectionInItsOrderAndEachComponentOnce)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    const std::vector<Uuid>                 selection =
        idsOf({alpha.lug, alpha.body, alpha.fins, alpha.rocket.get()});
    EXPECT_EQ(partIds(SvgRocketPartsExporter::collectParts(*alpha.rocket, selection)),
              idsOf({alpha.lug, alpha.body, alpha.fins, alpha.inner, alpha.block, alpha.rings,
                     alpha.nose}));

    const std::vector<Uuid> twice = idsOf({alpha.fins, alpha.fins, alpha.block, alpha.inner});
    EXPECT_EQ(partIds(SvgRocketPartsExporter::collectParts(*alpha.rocket, twice)),
              idsOf({alpha.fins, alpha.block, alpha.inner}));
}

// collectParts(root) is Java's collectParts(document): the whole subtree, as the root's id alone.
TEST(SvgRocketPartsExporter, DrawsTheWholeSubtreeOfTheRoot)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    const std::vector<Uuid>                 rocket = idsOf({alpha.rocket.get()});
    EXPECT_EQ(partIds(SvgRocketPartsExporter::collectParts(*alpha.rocket)),
              idsOf({alpha.nose, alpha.body, alpha.fins, alpha.lug, alpha.inner, alpha.block,
                     alpha.rings}));
    EXPECT_EQ(partIds(SvgRocketPartsExporter::collectParts(*alpha.rocket)),
              partIds(SvgRocketPartsExporter::collectParts(*alpha.rocket, rocket)));
    EXPECT_EQ(partIds(SvgRocketPartsExporter::collectParts(*alpha.rocket, {})),
              std::vector<Uuid>{});
}

// An id that is not in the subtree of the root is skipped, as Java skips a null component.
TEST(SvgRocketPartsExporter, SkipsAnIdOutsideTheRootsSubtree)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    const std::vector<Uuid> selection{alpha.nose->getId(), Uuid::random(), alpha.lug->getId()};
    EXPECT_EQ(partIds(SvgRocketPartsExporter::collectParts(*alpha.body, selection)),
              idsOf({alpha.lug}));
}

// Hidden components and the components of an inactive stage are drawn as the others (Java asks
// for neither).
TEST(SvgRocketPartsExporter, DrawsHiddenComponentsAndInactiveStages)
{
    const QtRocket::Test::TestBeta beta;
    beta.body->setVisible(false);
    beta.rocket->getSelectedConfiguration().setStageActive(1, false);
    ASSERT_FALSE(beta.rocket->getSelectedConfiguration().isStageActive(1));

    const std::vector<Uuid> drawn = partIds(SvgRocketPartsExporter::collectParts(*beta.rocket));
    EXPECT_EQ(drawn, drawnByTheRules(*beta.rocket));
    EXPECT_NE(std::ranges::find(drawn, beta.body->getId()), drawn.end());
    EXPECT_NE(std::ranges::find(drawn, beta.boosterBody->getId()), drawn.end());
    EXPECT_NE(std::ranges::find(drawn, beta.boosterTail->getId()), drawn.end());
}

// One part per component, whatever its instances: a fin set of three fins, a cluster of three
// motor tubes and a pod set of three pods each draw one profile, and a ring has no holes.
TEST(SvgRocketPartsExporter, DrawsOnePartOfAComponentWhateverItsInstances)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    ASSERT_EQ(alpha.fins->getFinCount(), 3);
    alpha.inner->setClusterConfiguration(ClusterConfiguration::configurations()[2]);
    ASSERT_EQ(alpha.inner->getInstanceCount(), 3);
    auto&           pods    = alpha.body->addChild(std::make_unique<PodSet>());
    const BodyTube& podTube = pods.addChild(std::make_unique<BodyTube>(0.05, 0.005, 0.0005));
    pods.setInstanceCount(3);

    EXPECT_EQ(partIds(SvgRocketPartsExporter::collectParts(*alpha.body)),
              idsOf({alpha.body, alpha.fins, alpha.lug, alpha.inner, alpha.block, alpha.rings,
                     &podTube}));

    const std::vector<Uuid> inner = idsOf({alpha.inner});
    const SvgBuilder        sheet = sheetOf(*alpha.rocket, inner, dialogDefaults());
    // The motor tube: its side view and its two circles; the engine block: the same.
    EXPECT_EQ(sheetElementsNamed(sheet, "path").size(), 2U);
    EXPECT_EQ(sheetElementsNamed(sheet, "circle").size(), 4U);
}

// QtRocket's rule for the "Export as SVG" action (OpenRocket bug 191, fixed in the GUI): a
// component that makes a part or has one in its subtree.
TEST(SvgRocketPartsExporter, ExportsAnyPartOfTheSubtree)
{
    const PartsRocket parts;
    EXPECT_FALSE(SvgRocketPartsExporter::exportsAnyPart(*parts.rocket));
    EXPECT_FALSE(SvgRocketPartsExporter::exportsAnyPart(*parts.stage));

    BodyTube&   body  = addBodyTube(*parts.stage, 0.3, 0.025);
    const auto& mass  = body.addChild(std::make_unique<MassComponent>());
    const auto& chute = body.addChild(std::make_unique<Parachute>());
    auto&       pods  = body.addChild(std::make_unique<PodSet>());
    EXPECT_TRUE(SvgRocketPartsExporter::exportsAnyPart(*parts.rocket));
    EXPECT_TRUE(SvgRocketPartsExporter::exportsAnyPart(*parts.stage));
    EXPECT_FALSE(SvgRocketPartsExporter::exportsAnyPart(mass));
    EXPECT_FALSE(SvgRocketPartsExporter::exportsAnyPart(chute));
    EXPECT_FALSE(SvgRocketPartsExporter::exportsAnyPart(pods));
    pods.addChild(std::make_unique<BodyTube>(0.05, 0.005, 0.0005));
    EXPECT_TRUE(SvgRocketPartsExporter::exportsAnyPart(pods));
}

// ---- The parts' values

// Java's factories: a tube's views for its length, a fin set's and a rail button's bounds with
// their smallest x and y, a profile's width and twice its largest |y|, and the name as the label.
TEST(SvgRocketPartsExporter, TakesThePartsValuesFromTheirExporters)
{
    const PartsRocket parts;
    BodyTube&         body = addBodyTube(*parts.stage, 0.1, 0.02);
    const auto& fins = body.addChild(std::make_unique<TrapezoidFinSet>(3, 0.05, 0.03, 0.02, 0.04));
    const auto& button     = body.addChild(std::make_unique<RailButton>());
    auto&       transition = parts.stage->addChild(std::make_unique<Transition>());
    transition.setLength(0.05);
    transition.setForeRadius(0.02);
    transition.setAftRadius(0.015);
    transition.setShapeType(TransitionShape::CONICAL);
    transition.setForeShoulderLength(0.03);
    transition.setForeShoulderRadius(0.019);
    body.setName("Main tube");

    const std::vector<Part> made = SvgRocketPartsExporter::collectParts(*parts.rocket);
    ASSERT_EQ(made.size(), 4U);

    const Part tube = partAt(made, 0);
    EXPECT_EQ(tube.shape, PartShape::TUBE);
    EXPECT_EQ(tube.width, 0.1 + 0.01 + 0.04);
    EXPECT_EQ(tube.height, 0.04);
    EXPECT_EQ(tube.length, 0.1);
    EXPECT_EQ(tube.label, "Main tube");

    const FinSvgExporter::Bounds finBounds = FinSvgExporter::calculateBounds(fins);
    const Part                   fin       = partAt(made, 1);
    EXPECT_EQ(fin.shape, PartShape::FIN_SET);
    EXPECT_EQ(fin.width, finBounds.getWidth());
    EXPECT_EQ(fin.height, finBounds.getHeight());
    EXPECT_EQ(fin.boundsMinX, finBounds.getMinX());
    EXPECT_EQ(fin.boundsMinY, finBounds.getMinY());
    EXPECT_EQ(fin.label, fins.getName());

    const RailButtonSvgExporter::Bounds buttonBounds =
        RailButtonSvgExporter::calculateBounds(button);
    const Part rail = partAt(made, 2);
    EXPECT_EQ(rail.shape, PartShape::RAIL_BUTTON);
    EXPECT_EQ(rail.width, buttonBounds.getWidth());
    EXPECT_EQ(rail.height, buttonBounds.getHeight());
    EXPECT_EQ(rail.boundsMinX, -button.getOuterDiameter() / 2);
    EXPECT_EQ(rail.boundsMinY, 0.0);

    const Part profile = partAt(made, 3);
    EXPECT_EQ(profile.shape, PartShape::PROFILE);
    EXPECT_DOUBLE_EQ(profile.width, 0.08);
    EXPECT_EQ(profile.height, 0.04);
    EXPECT_EQ(profile.boundsMinX, -0.03);
    EXPECT_EQ(profile.label, "Transition");
}

// ---- The layout

// One body tube (100 mm long, 20 mm radius, 1 mm wall) with the dialog's defaults: its side view
// at the padding, its back view 10 mm to the right, its label 2 mm and 3 mm below it, centred.
TEST(SvgRocketPartsExporter, DrawsAPartAtThePaddingWithItsLabelBelowIt)
{
    const PartsRocket parts;
    addBodyTube(*parts.stage, 0.1, 0.02);
    const std::array<Uuid, 1> rocket{parts.rocket->getId()};
    const Result<std::string> text =
        SvgRocketPartsExporter::exportText(*parts.rocket, rocket, dialogDefaults());
    ASSERT_TRUE(text.has_value()) << text.error().toString();
    EXPECT_EQ(*text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="46.000mm" version="1.1" viewBox="9.950 9.950 150.100 46.000" width="150.100mm">
    <path d="M10.000,50.000 L110.000,50.000 L110.000,10.000 L10.000,10.000 L10.000,50.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <circle cx="140.000" cy="30.000" fill="none" r="20.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="140.000" cy="30.000" fill="none" r="19.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <text fill="rgb(0,0,0)" font-size="3.000" text-anchor="middle" x="85.000" y="55.000">Body Tube</text>
</svg>
)svg");
}

// OpenRocket bug 189: three tubes 80 mm wide (50 mm long, 10 mm radius) in one row, 10 mm apart:
// their side views start at 10, 120 and 230 mm. Java leaves the spacing out after the first part
// of a row and draws them at 10, 110 and 220 mm.
TEST(SvgRocketPartsExporter, PutsThePartSpacingAfterEveryPartOfARow)
{
    const PartsRocket parts;
    addBodyTube(*parts.stage, 0.05, 0.01);
    addBodyTube(*parts.stage, 0.05, 0.01);
    addBodyTube(*parts.stage, 0.05, 0.01);
    const SvgBuilder sheet = sheetOfAll(*parts.rocket, dialogDefaults().withShowLabels(false));
    EXPECT_EQ(firstPointOfPath(sheet, 0).x, 10.0);
    EXPECT_EQ(firstPointOfPath(sheet, 1).x, 120.0);
    EXPECT_EQ(firstPointOfPath(sheet, 2).x, 230.0);
    EXPECT_EQ(firstPointOfPath(sheet, 2).y, 30.0);
}

// A part whose tile (here 200 mm) and one part spacing (40 mm) would reach beyond the row width
// (350 mm) starts a new row, although its tile alone would fit after the first one (140 + 200 =
// 340 mm): Java's test for a new row, which QtRocket keeps. The new row starts below the first
// row's tile (40 mm) and one part spacing: its part at 90 mm, its side view's top at 110 mm.
TEST(SvgRocketPartsExporter, StartsANewRowAsJavaDoes)
{
    const PartsRocket parts;
    addBodyTube(*parts.stage, 0.05, 0.01);
    addBodyTube(*parts.stage, 0.15, 0.01);
    const SvgBuilder sheet =
        sheetOfAll(*parts.rocket, dialogDefaults().withShowLabels(false).withPartSpacing(0.04));
    EXPECT_EQ(firstPointOfPath(sheet, 0).x, 10.0);
    EXPECT_EQ(firstPointOfPath(sheet, 0).y, 30.0);
    EXPECT_EQ(firstPointOfPath(sheet, 1).x, 10.0);
    EXPECT_EQ(firstPointOfPath(sheet, 1).y, 110.0);
}

// The row width is the larger of 350 mm and the largest width or height of a part plus 70 mm: a
// fin 400 mm high makes rows of 470 mm, so that the fourth tube still fits on the first row at
// 310 mm (it would not on one of 350 mm) and the fifth starts the second row.
TEST(SvgRocketPartsExporter, MakesTheRowsAsWideAsTheLargestPartWithItsMargin)
{
    const PartsRocket parts;
    BodyTube&         first = addBodyTube(*parts.stage, 0.05, 0.01);
    first.addChild(std::make_unique<TrapezoidFinSet>(3, 0.05, 0.05, 0.0, 0.4));
    addBodyTube(*parts.stage, 0.05, 0.01);
    addBodyTube(*parts.stage, 0.05, 0.01);
    addBodyTube(*parts.stage, 0.05, 0.01);
    const SvgBuilder sheet = sheetOfAll(*parts.rocket, dialogDefaults().withShowLabels(false));
    // The paths: the first tube, the fin, then the other tubes.
    EXPECT_EQ(firstPointOfPath(sheet, 0).x, 10.0);
    EXPECT_EQ(firstPointOfPath(sheet, 1).x, 120.0);
    EXPECT_EQ(firstPointOfPath(sheet, 2).x, 200.0);
    EXPECT_EQ(firstPointOfPath(sheet, 3).x, 310.0);
    EXPECT_EQ(firstPointOfPath(sheet, 4).x, 10.0);
    EXPECT_GT(firstPointOfPath(sheet, 4).y, 400.0);
}

// OpenRocket bug 188: a transition 50 mm long with a fore shoulder 30 mm long is a part 80 mm
// wide whose bounds start 30 mm left of the transition. Its shoulder is drawn from the padding
// (10 mm), the transition from 40 mm, and its label is centred under both, at 50 mm. Java draws
// the transition at the padding and the shoulder from -20 mm, out of its tile (over the part
// before it, when there is one), the label 30 mm right of the outline's middle.
TEST(SvgRocketPartsExporter, DrawsAForeShoulderInsideItsPartsTile)
{
    const PartsRocket parts;
    auto&             transition = parts.stage->addChild(std::make_unique<Transition>());
    transition.setLength(0.05);
    transition.setForeRadius(0.02);
    transition.setAftRadius(0.015);
    transition.setShapeType(TransitionShape::CONICAL);
    transition.setForeShoulderLength(0.03);
    transition.setForeShoulderRadius(0.019);

    const SvgBuilder sheet = sheetOfAll(*parts.rocket, dialogDefaults());
    ASSERT_EQ(sheetElementsNamed(sheet, "path").size(), 2U);
    // The profile, its fore end at the top: 20 mm radius around the middle of the 40 mm tile.
    EXPECT_EQ(firstPointOfPath(sheet, 0).x, 40.0);
    EXPECT_EQ(firstPointOfPath(sheet, 0).y, 50.0);
    // The fore shoulder, its top left corner: 19 mm radius.
    EXPECT_EQ(firstPointOfPath(sheet, 1).x, 10.0);
    EXPECT_EQ(firstPointOfPath(sheet, 1).y, 49.0);
    ASSERT_EQ(sheetElementsNamed(sheet, "text").size(), 1U);
    EXPECT_EQ(sheetAttribute(labelAt(sheet, 0), "x"), "50.000");
    EXPECT_EQ(sheetAttribute(sheet.root(), "viewBox").substr(0, 11), "9.950 9.950");
}

// OpenRocket bug 188 on a tail cone (a flipped nose cone), whose shoulder is a fore shoulder: the
// shoulder from the padding, the cone after it.
TEST(SvgRocketPartsExporter, DrawsATailConesShoulderInsideItsPartsTile)
{
    const PartsRocket parts;
    auto&             tailCone =
        parts.stage->addChild(std::make_unique<NoseCone>(TransitionShape::CONICAL, 0.05, 0.02));
    tailCone.setShoulderLength(0.03);
    tailCone.setShoulderRadius(0.018);
    tailCone.setFlipped(true);
    ASSERT_EQ(tailCone.getForeShoulderLength(), 0.03);

    const std::vector<Part> made = SvgRocketPartsExporter::collectParts(*parts.rocket);
    ASSERT_EQ(made.size(), 1U);
    EXPECT_EQ(partAt(made, 0).boundsMinX, -0.03);

    const SvgBuilder sheet = sheetOfAll(*parts.rocket, dialogDefaults());
    ASSERT_EQ(sheetElementsNamed(sheet, "path").size(), 2U);
    EXPECT_EQ(firstPointOfPath(sheet, 0).x, 40.0);
    EXPECT_EQ(firstPointOfPath(sheet, 1).x, 10.0);
}

// The labels: in the label colour, 3 mm, centred under their parts; with the labels off there are
// none, and their room below the rows is left out (the second row 5 mm higher).
TEST(SvgRocketPartsExporter, LeavesOutTheLabelsAndTheirRoomWhenTheyAreOff)
{
    const PartsRocket parts;
    addBodyTube(*parts.stage, 0.25, 0.01);
    addBodyTube(*parts.stage, 0.05, 0.01);

    const SvgBuilder labelled = sheetOfAll(*parts.rocket, dialogDefaults().withLabelColor(kGreen));
    ASSERT_EQ(sheetElementsNamed(labelled, "text").size(), 2U);
    const SvgBuilder::Element first = labelAt(labelled, 0);
    EXPECT_EQ(first.text, "Body Tube");
    EXPECT_EQ(sheetAttribute(first, "fill"), "rgb(0,128,0)");
    EXPECT_EQ(sheetAttribute(first, "font-size"), "3.000");
    EXPECT_EQ(sheetAttribute(first, "text-anchor"), "middle");
    EXPECT_EQ(sheetAttribute(first, "x"), "150.000");
    EXPECT_EQ(sheetAttribute(first, "y"), "35.000");
    const SvgBuilder::Element second = labelAt(labelled, 1);
    EXPECT_EQ(sheetAttribute(second, "x"), "50.000");
    EXPECT_EQ(sheetAttribute(second, "y"), "90.000");
    EXPECT_EQ(firstPointOfPath(labelled, 1).y, 85.0);

    const SvgBuilder unlabelled = sheetOfAll(*parts.rocket, dialogDefaults().withShowLabels(false));
    EXPECT_TRUE(sheetElementsNamed(unlabelled, "text").empty());
    EXPECT_EQ(firstPointOfPath(unlabelled, 1).y, 80.0);
}

// A label is the name as it is, when Java's String.trim() leaves something of it: a name of a
// control character alone (which RocketComponent::setName() keeps, as Java's) has none.
TEST(SvgRocketPartsExporter, WritesANameAsItIsWhenItTrimsToSomething)
{
    const PartsRocket parts;
    addBodyTube(*parts.stage, 0.05, 0.01).setName("  Main tube ");
    addBodyTube(*parts.stage, 0.05, 0.01).setName("\x01");
    const SvgBuilder sheet = sheetOfAll(*parts.rocket, dialogDefaults());
    EXPECT_EQ(labelTexts(sheet), std::vector<std::string>{"  Main tube "});
}

// ---- Results

// No part to draw: Java's IllegalStateException, here ErrorCode::NOT_FOUND with its message, and
// no file.
TEST(SvgRocketPartsExporter, GivesNoSheetWithoutAPart)
{
    const PartsRocket       parts;
    BodyTube&               body  = addBodyTube(*parts.stage, 0.3, 0.025);
    const auto&             mass  = body.addChild(std::make_unique<MassComponent>());
    const auto&             chute = body.addChild(std::make_unique<Parachute>());
    const std::vector<Uuid> noParts{mass.getId(), chute.getId(), Uuid::random()};

    const Result<std::string> text =
        SvgRocketPartsExporter::exportText(*parts.rocket, noParts, dialogDefaults());
    ASSERT_FALSE(text.has_value());
    EXPECT_EQ(text.error().code, ErrorCode::NOT_FOUND);
    EXPECT_EQ(text.error().message, "No exportable components found.");

    const Result<SvgBuilder> none =
        SvgRocketPartsExporter::buildSheet(*parts.rocket, {}, dialogDefaults());
    ASSERT_FALSE(none.has_value());
    EXPECT_EQ(none.error().code, ErrorCode::NOT_FOUND);

    const QtRocket::Test::TempDir dir;
    const std::filesystem::path   file = dir.resolve("parts.svg");
    const Result<void>            written =
        SvgRocketPartsExporter::exportTo(*parts.rocket, noParts, file, dialogDefaults());
    ASSERT_FALSE(written.has_value());
    EXPECT_EQ(written.error().code, ErrorCode::NOT_FOUND);
    EXPECT_FALSE(std::filesystem::exists(file));
}

// exportTo() writes exportText()'s text: of the components given, or of the whole subtree of the
// root (Java's export(document)); a file that cannot be written is an ErrorCode::IO.
TEST(SvgRocketPartsExporter, WritesTheSheetToAFile)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    const QtRocket::Test::TempDir           dir;
    const SvgExportOptions                  options = dialogDefaults();

    const std::filesystem::path whole = dir.resolve("rocket-profile.svg");
    ASSERT_TRUE(SvgRocketPartsExporter::exportTo(*alpha.rocket, whole, options).has_value());
    const std::vector<Uuid> rocket = idsOf({alpha.rocket.get()});
    EXPECT_EQ(QtRocket::readTextFile(whole).value_or(std::string{}),
              SvgRocketPartsExporter::exportText(*alpha.rocket, rocket, options)
                  .value_or(std::string{"(no text)"}));

    const std::filesystem::path fins      = dir.resolve("fins-profile.svg");
    const std::vector<Uuid>     selection = idsOf({alpha.fins});
    ASSERT_TRUE(
        SvgRocketPartsExporter::exportTo(*alpha.rocket, selection, fins, options).has_value());
    EXPECT_EQ(QtRocket::readTextFile(fins).value_or(std::string{}),
              SvgRocketPartsExporter::exportText(*alpha.rocket, selection, options)
                  .value_or(std::string{"(no text)"}));

    const Result<void> intoADirectory =
        SvgRocketPartsExporter::exportTo(*alpha.rocket, dir.path(), options);
    ASSERT_FALSE(intoADirectory.has_value());
    EXPECT_EQ(intoADirectory.error().code, ErrorCode::IO);
}

// ---- The sixteen examples

namespace
{

/// The extent of what a part draws, in mm.
struct DrawnExtent
{
    double minX{std::numeric_limits<double>::infinity()};
    double maxX{-std::numeric_limits<double>::infinity()};
    double minY{std::numeric_limits<double>::infinity()};
    double maxY{-std::numeric_limits<double>::infinity()};

    void include(double x, double y)
    {
        minX = std::min(minX, x);
        maxX = std::max(maxX, x);
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);
    }

    [[nodiscard]] bool empty() const noexcept { return minX > maxX; }
};

/// Widens @p extent by @p element: a path's points, a circle's bounding square, a line's ends.
void includeDrawnElement(DrawnExtent& extent, const SvgBuilder::Element& element)
{
    if (element.name == "path")
    {
        for (const SvgPathPoint& point :
             QtRocket::Test::svgPathPoints(sheetAttribute(element, "d")))
        {
            extent.include(point.x, point.y);
        }
    }
    else if (element.name == "circle")
    {
        const double centerX = sheetNumber(element, "cx");
        const double centerY = sheetNumber(element, "cy");
        const double radius  = sheetNumber(element, "r");
        extent.include(centerX - radius, centerY - radius);
        extent.include(centerX + radius, centerY + radius);
    }
    else if (element.name == "line")
    {
        extent.include(sheetNumber(element, "x1"), sheetNumber(element, "y1"));
        extent.include(sheetNumber(element, "x2"), sheetNumber(element, "y2"));
    }
}

/// A part as a sheet shows it, in mm: the corner of its bounds (its tile's corner plus the
/// padding), found from its label, its size, and the extent of what is drawn before its label.
struct PlacedPart
{
    double      originX{0.0};
    double      originY{0.0};
    double      width{0.0};
    double      height{0.0};
    DrawnExtent drawn;
};

/// The parts of @p sheet placed by their labels: the elements before a label (after the label
/// before it) are what its part draws, and a label is centred at x on its part and 5 mm below it.
/// Every part of @p parts must have a label (their names are not blank) with its name.
[[nodiscard]] std::vector<PlacedPart> placedPartsOf(const SvgBuilder&     sheet,
                                                    std::span<const Part> parts)
{
    std::vector<PlacedPart> placed;
    DrawnExtent             drawn;
    for (const SvgBuilder::Element& element : sheet.elements())
    {
        if (element.name != "text")
        {
            includeDrawnElement(drawn, element);
            continue;
        }
        if (placed.size() >= parts.size())
        {
            ADD_FAILURE() << "more labels than parts: " << element.text;
            return placed;
        }
        const Part& part = parts[placed.size()];
        EXPECT_EQ(element.text, part.label);
        const double width  = part.width * kMm;
        const double height = part.height * kMm;
        placed.push_back({.originX = sheetNumber(element, "x") - (width / 2),
                          .originY = sheetNumber(element, "y") - height - kLabelRoomMm,
                          .width   = width,
                          .height  = height,
                          .drawn   = drawn});
        drawn = DrawnExtent{};
    }
    EXPECT_EQ(placed.size(), parts.size());
    EXPECT_TRUE(drawn.empty()) << "something is drawn after the last label";
    return placed;
}

/// Checks that @p part draws inside its own box and that its label is centred under it.
void expectDrawnInItsBox(const PlacedPart& part)
{
    if (part.drawn.empty())
    {
        return;  // a rail button without heights draws nothing
    }
    EXPECT_GE(part.drawn.minX, part.originX - kSheetTolerance);
    EXPECT_LE(part.drawn.maxX, part.originX + part.width + kSheetTolerance);
    EXPECT_GE(part.drawn.minY, part.originY - kSheetTolerance);
    EXPECT_LE(part.drawn.maxY, part.originY + part.height + kSheetTolerance);
    EXPECT_NEAR((part.drawn.minX + part.drawn.maxX) / 2, part.originX + (part.width / 2),
                kSheetTolerance);
}

/// Checks that the tile of @p part ends within the row width @p rowWidthMm.
void expectWithinTheRowWidth(const PlacedPart& part, double rowWidthMm)
{
    EXPECT_LE(part.originX + part.width + kPaddingMm, rowWidthMm + kSheetTolerance);
}

/// Checks that @p part, the first of its sheet, is at the padding.
void expectPlacedFirst(const PlacedPart& part)
{
    EXPECT_NEAR(part.originX, kPaddingMm, kSheetTolerance);
    EXPECT_NEAR(part.originY, kPaddingMm, kSheetTolerance);
}

/// Checks that @p part follows @p previous as the layout puts it: on the same row one tile edge
/// and one part spacing (@p spacingMm) after it, or at the start of a row below its row.
void expectPlacedAfter(const PlacedPart& part, const PlacedPart& previous, double spacingMm)
{
    if (std::abs(part.originY - previous.originY) <= kSheetTolerance)
    {
        EXPECT_NEAR(part.originX - (previous.originX + previous.width),
                    (2 * kPaddingMm) + spacingMm, kSheetTolerance);
        return;
    }
    EXPECT_NEAR(part.originX, kPaddingMm, kSheetTolerance);
    EXPECT_GE(part.originY, previous.originY + previous.height + (2 * kPaddingMm) + kLabelRoomMm +
                                spacingMm - kSheetTolerance);
}

/// The row width of @p parts, in mm: the larger of 350 mm and their largest width or height plus
/// 70 mm.
[[nodiscard]] double rowWidthMmOf(std::span<const Part> parts)
{
    double largest = 0;
    for (const Part& part : parts)
    {
        largest = std::max({largest, part.width, part.height});
    }
    return std::max(350.0, (largest * kMm) + 70.0);
}

/// Checks the layout of @p sheet, the sheet of @p parts with the dialog's defaults: each part
/// drawn in its own box with its label centred under it, the first at the padding, each next one
/// after the one before it, all within the row width.
void expectLaidOutInTiles(const SvgBuilder& sheet, std::span<const Part> parts)
{
    const std::vector<PlacedPart> placed    = placedPartsOf(sheet, parts);
    const double                  spacingMm = dialogDefaults().getPartSpacingM() * kMm;
    const double                  rowWidth  = rowWidthMmOf(parts);
    for (std::size_t i = 0; i < placed.size(); ++i)
    {
        SCOPED_TRACE(parts[i].label);
        expectDrawnInItsBox(placed[i]);
        expectWithinTheRowWidth(placed[i], rowWidth);
        if (i == 0)
        {
            expectPlacedFirst(placed[i]);
        }
        else
        {
            expectPlacedAfter(placed[i], placed[i - 1], spacingMm);
        }
    }
}

/// Checks that @p parts are labelled with the names of their components in @p root.
void expectLabelledWithTheirNames(std::span<const Part> parts, const RocketComponent& root)
{
    for (const Part& part : parts)
    {
        const RocketComponent* const component = root.findComponent(part.componentId);
        ASSERT_NE(component, nullptr);
        EXPECT_EQ(part.label, component->getName());
        EXPECT_FALSE(QtRocket::Strings::trim(part.label).empty());
    }
}

/// The components the export offers in @p rocket, checked against the rules (kKindRules): the
/// rocket first, then the rest of the tree in its order.
[[nodiscard]] std::vector<Uuid> checkedOfferedComponents(const Rocket& rocket)
{
    std::vector<Uuid> offered = SvgRocketPartsExporter::collectExportableComponents(rocket);
    EXPECT_EQ(offered, offeredByTheRules(rocket));
    EXPECT_TRUE(!offered.empty() && offered.front() == rocket.getId());
    return offered;
}

class SvgRocketPartsExporterExamples : public ::testing::TestWithParam<GoldenExample>
{ };

}  // namespace

// Each example, settled, with everything offered selected (the dialog's Select All): the rocket and
// the stages come first and bring every part, each once, in tree order, labelled with its name;
// every part is drawn in its own tile (a fore shoulder too, OpenRocket bug 188) with its label
// centred under it, the tiles one part spacing apart (OpenRocket bug 189) within the row width.
TEST_P(SvgRocketPartsExporterExamples, LaysOutEveryPartInATileOfItsOwn)
{
    const Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(GetParam());
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const Rocket& rocket = loaded->document->getRocket();

    const std::vector<Uuid> offered = checkedOfferedComponents(rocket);

    const std::vector<Part> parts = SvgRocketPartsExporter::collectParts(rocket, offered);
    EXPECT_EQ(partIds(parts), drawnByTheRules(rocket));
    expectLabelledWithTheirNames(parts, rocket);

    const SvgBuilder sheet = sheetOf(rocket, offered, dialogDefaults());
    expectLaidOutInTiles(sheet, parts);
}

INSTANTIATE_TEST_SUITE_P(Examples, SvgRocketPartsExporterExamples,
                         ::testing::ValuesIn(QtRocket::Test::goldenExamples()),
                         QtRocket::Test::goldenExampleTestName);
