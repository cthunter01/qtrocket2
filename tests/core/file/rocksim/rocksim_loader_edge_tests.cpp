// The RockSim import of malformed and hostile files, through GeneralRocketLoader as File > Open
// reads them: OpenRocket's test files mutated as the M8 scout's probe mutated them
// (scripts/mkedge.py: E01-E23, whose OpenRocket outcomes are in its edge-output-clean.txt), the
// OpenRocket bugs 173-175, 177 and 179 among them (each test fails on Java's behaviour, which
// crashes, loses a save or gives a NaN mass), the load failures OpenRocket has too, and the
// loader's bounds, which OpenRocket does not have.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/openrocket/OpenRocketSaver.h"
#include "QtRocket/logging/ErrorSet.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "TestPaths.h"
#include "file/RawZip.h"
#include "file/RocketLoaderTestSupport.h"
#include "file/openrocket/HandlerTestSupport.h"

namespace
{

using QtRocket::ComponentKind;
using QtRocket::DocumentConfig;
using QtRocket::FinSet;
using QtRocket::GeneralRocketLoader;
using QtRocket::LoadedDocument;
using QtRocket::LoaderWarnings;
using QtRocket::Result;
using QtRocket::RocketComponent;
using QtRocket::Test::LoaderEnvironment;
using QtRocket::Test::warningTexts;
using Texts = std::vector<std::string>;

/// The text of OpenRocket's RockSim test file @p name (tests/data/rkt/).
[[nodiscard]] std::string rockSimTestFile(std::string_view name)
{
    const Result<std::vector<std::byte>> bytes =
        QtRocket::readFile(QtRocket::Test::testDataDir() / "rkt" / name);
    if (!bytes)
    {
        QtRocket::bug("cannot read the RockSim test file " + std::string(name));
    }
    return QtRocket::bytesToString(*bytes);
}

/// @p text with the text of the first element <@p element> at or after the first @p marker
/// replaced by @p value.
[[nodiscard]] std::string withRockSimElement(std::string text, std::string_view marker,
                                             std::string_view element, std::string_view value)
{
    const std::string open  = std::format("<{}>", element);
    const std::string close = std::format("</{}>", element);
    const std::size_t start = text.find(marker);
    const std::size_t begin = start == std::string::npos ? start : text.find(open, start);
    const std::size_t end   = begin == std::string::npos ? begin : text.find(close, begin);
    if (end == std::string::npos)
    {
        QtRocket::bug(std::format("no <{}> in the test file after '{}'", element, marker));
    }
    return text.replace(begin + open.size(), end - begin - open.size(), value);
}

/// @p text without the first element <@p element> at or after the first @p marker.
[[nodiscard]] std::string withoutRockSimElement(std::string text, std::string_view marker,
                                                std::string_view element)
{
    const std::string open  = std::format("<{}>", element);
    const std::string close = std::format("</{}>", element);
    const std::size_t begin = text.find(open, text.find(marker));
    const std::size_t end   = begin == std::string::npos ? begin : text.find(close, begin);
    if (end == std::string::npos)
    {
        QtRocket::bug(std::format("no <{}> in the test file after '{}'", element, marker));
    }
    return text.erase(begin, end + close.size() - begin);
}

/// What GeneralRocketLoader gives the bytes of @p text, a whole design file.
class RockSimEdgeLoad
{
public:
    explicit RockSimEdgeLoad(std::string_view text)
      : m_loaded(GeneralRocketLoader(m_environment.context()).load(QtRocket::stringToBytes(text)))
    {
    }

    [[nodiscard]] bool loaded() const noexcept { return m_loaded.has_value(); }
    /// The message of the failure, or "" when it loaded.
    [[nodiscard]] std::string failure() const
    {
        return m_loaded.has_value() ? std::string() : m_loaded.error().message;
    }
    /// The warnings of the load (none when it failed).
    [[nodiscard]] Texts warnings() const
    {
        return m_loaded.has_value() ? warningTexts(m_loaded->warnings) : Texts{};
    }
    [[nodiscard]] QtRocket::Rocket& rocket() { return m_loaded->document->getRocket(); }

    /// The design saved as an .ork document (OpenRocketSaver: the XML), or the failure's message.
    [[nodiscard]] std::string savedAsOrk()
    {
        QtRocket::StorageOptions options;
        options.setFileType(QtRocket::StorageOptions::FileType::OPENROCKET);
        QtRocket::WarningSet      warnings;
        QtRocket::ErrorSet        errors;
        const Result<std::string> xml = QtRocket::OpenRocketSaver::save(
            *m_loaded->document, options, m_environment.preferences(), warnings, errors);
        return xml.has_value() ? *xml : "save failed: " + xml.error().message;
    }

    /// The first component of @p kind in the rocket, in tree order, or null.
    [[nodiscard]] RocketComponent* firstOf(ComponentKind kind)
    {
        for (RocketComponent* const component : rocket().getAllChildren())
        {
            if (component->kind() == kind)
            {
                return component;
            }
        }
        return nullptr;
    }

private:
    LoaderEnvironment      m_environment;
    Result<LoadedDocument> m_loaded;
};

// OpenRocket bug 173 (the probe's E01): a fin set of the shape code 3 makes OpenRocket die of a
// NullPointerException. Here the design opens without the fin set, with a warning.
TEST(RockSimLoaderEdge, AFinSetOfAnUnknownShapeIsLeftOut)
{
    RockSimEdgeLoad design(withRockSimElement(rockSimTestFile("rocksimTestRocket1.rkt"), "<FinSet>",
                                              "ShapeCode", "3"));
    ASSERT_TRUE(design.loaded()) << design.failure();
    EXPECT_EQ(design.warnings(), (Texts{LoaderWarnings::rockSimUnknownFinShape(3)}));
    EXPECT_EQ(design.firstOf(ComponentKind::TRAPEZOID_FIN_SET), nullptr);
    EXPECT_NE(design.firstOf(ComponentKind::INNER_TUBE), nullptr);
}

// OpenRocket bug 174 (E04): a fin set without a <LocationMode> makes OpenRocket die of a
// NullPointerException. Here it is placed from the top of its parent.
TEST(RockSimLoaderEdge, AFinSetWithoutALocationModeIsPlacedFromTheTop)
{
    RockSimEdgeLoad design(withoutRockSimElement(rockSimTestFile("rocksimTestRocket1.rkt"),
                                                 "<FinSet>", "LocationMode"));
    ASSERT_TRUE(design.loaded()) << design.failure();
    EXPECT_EQ(design.warnings(), Texts{});
    const RocketComponent* const fins = design.firstOf(ComponentKind::TRAPEZOID_FIN_SET);
    ASSERT_NE(fins, nullptr);
    EXPECT_EQ(fins->getAxialMethod(), QtRocket::AxialMethod::TOP);
    EXPECT_EQ(fins->getAxialOffset(), 0.26035);
}

// OpenRocket bug 175 (E08): a free form fin set with an empty point list makes OpenRocket die of
// an IndexOutOfBoundsException. Here it keeps its default outline, with a warning.
TEST(RockSimLoaderEdge, AFreeFormFinSetWithoutPointsKeepsItsDefaultOutline)
{
    RockSimEdgeLoad design(withRockSimElement(rockSimTestFile("rocksimTestRocket2.rkt"),
                                              "<CustomFinSet>", "PointList", ""));
    ASSERT_TRUE(design.loaded()) << design.failure();
    EXPECT_EQ(design.warnings(), (Texts{"Illegal fin points specification, ignoring."}));
    const auto* const fins = dynamic_cast<const QtRocket::FreeformFinSet*>(
        design.firstOf(ComponentKind::FREEFORM_FIN_SET));
    ASSERT_NE(fins, nullptr);
    EXPECT_EQ(fins->getPointCount(), QtRocket::FreeformFinSet().getPointCount());
}

// OpenRocket bug 177 (E22a): a fin set without a <FinishCode> gets a null finish in OpenRocket,
// and saving the design then dies of a NullPointerException. Here the finish is NORMAL, and the
// design saves.
TEST(RockSimLoaderEdge, AFinSetWithoutAFinishCodeIsNormal)
{
    RockSimEdgeLoad design(
        withoutRockSimElement(rockSimTestFile("rocksimTestRocket1.rkt"), "<FinSet>", "FinishCode"));
    ASSERT_TRUE(design.loaded()) << design.failure();
    const auto* const fins =
        dynamic_cast<const FinSet*>(design.firstOf(ComponentKind::TRAPEZOID_FIN_SET));
    ASSERT_NE(fins, nullptr);
    EXPECT_EQ(fins->getFinish(), QtRocket::Finish::NORMAL);
    EXPECT_TRUE(design.savedAsOrk().contains("<finish>normal</finish>"));
}

// OpenRocket bug 179 (E15): a streamer of no width with a density of 0 gives OpenRocket a NaN
// density, and the streamer and the rocket a NaN mass. Here the density is 0, with a warning.
TEST(RockSimLoaderEdge, AStreamerWithoutAreaHasTheDensityZero)
{
    std::string text = rockSimTestFile("rocksimTestRocket3.rkt");
    text             = withRockSimElement(text, "<Streamer>", "Width", "0.");
    text             = withRockSimElement(text, "<Streamer>", "Density", "0.");
    text             = withRockSimElement(text, "<Streamer>", "CalcMass", "0.");
    RockSimEdgeLoad design(text);
    ASSERT_TRUE(design.loaded()) << design.failure();
    EXPECT_EQ(design.warnings(), (Texts{"Parachute spill holes are not supported. Ignoring.",
                                        "Ring tails are not currently supported. Ignoring.",
                                        LoaderWarnings::rockSimDensityNotComputable("Streamer")}));
    const auto* const streamer =
        dynamic_cast<const QtRocket::Streamer*>(design.firstOf(ComponentKind::STREAMER));
    ASSERT_NE(streamer, nullptr);
    EXPECT_EQ(streamer->getMaterial().getDensity(), 0.0);
    EXPECT_TRUE(std::isfinite(streamer->getComponentMass()));
}

// A removed pod (E17) is an inactive parallel stage: 3 of OpenRocket's 4 stages fly.
TEST(RockSimLoaderEdge, ARemovedPodIsAnInactiveStage)
{
    RockSimEdgeLoad design(withRockSimElement(rockSimTestFile("rocksimTestRocket3.rkt"),
                                              "<ExternalPod>", "Removed", "1"));
    ASSERT_TRUE(design.loaded()) << design.failure();
    EXPECT_EQ(design.rocket().getStageCount(), 4U);
    EXPECT_EQ(design.rocket().getSelectedConfiguration().getActiveStageCount(), 3);
}

/// The inner tube of rocksimTestRocket1.rkt, its <Xb> "abc" (the probe's E03).
[[nodiscard]] std::string innerTubeOfUnreadablePosition()
{
    const std::string rocket1 = rockSimTestFile("rocksimTestRocket1.rkt");
    const std::size_t inner   = rocket1.find("<IsInsideTube>1");
    const std::size_t tube    = rocket1.rfind("<BodyTube>", inner);
    return rocket1.substr(0, tube) + withRockSimElement(rocket1.substr(tube), "", "Xb", "abc");
}

// As in OpenRocket: a number of a part's position (E03) or of a pod (E12) that cannot be read
// fails the load, with Java's message.
TEST(RockSimLoaderEdge, APositionOrPodNumberThatCannotBeReadFailsTheLoad)
{
    EXPECT_EQ(RockSimEdgeLoad(innerTubeOfUnreadablePosition()).failure(),
              "Exception loading stream: For input string: \"abc\"");
    EXPECT_EQ(RockSimEdgeLoad(withRockSimElement(rockSimTestFile("PodTest.rkt"), "<ExternalPod>",
                                                 "RadialAngle", "abc"))
                  .failure(),
              "Exception loading stream: For input string: \"abc\"");
}

// A file cut short is no XML: "Malformed XML in input.", as in OpenRocket.
TEST(RockSimLoaderEdge, AFileCutShortIsMalformed)
{
    const std::string whole = rockSimTestFile("PodTest.rkt");
    EXPECT_EQ(RockSimEdgeLoad(whole.substr(0, whole.size() / 2)).failure(),
              "Malformed XML in input.");
}

// Not OpenRocket's: a fin count far beyond 8 gives 8 fins as in OpenRocket (E16), and a shroud
// line count beyond the .ork loader's bound is refused with its warning.
TEST(RockSimLoaderEdge, HugeCountsAreBounded)
{
    RockSimEdgeLoad fins(withRockSimElement(rockSimTestFile("rocksimTestRocket1.rkt"), "<FinSet>",
                                            "FinCount", "2147483647"));
    ASSERT_TRUE(fins.loaded()) << fins.failure();
    const auto* const finSet =
        dynamic_cast<const FinSet*>(fins.firstOf(ComponentKind::TRAPEZOID_FIN_SET));
    ASSERT_NE(finSet, nullptr);
    EXPECT_EQ(finSet->getFinCount(), 8);

    const RockSimEdgeLoad parachute(withRockSimElement(
        rockSimTestFile("rocksimTestRocket3.rkt"), "<Parachute>", "ShroudLineCount", "2147483647"));
    ASSERT_TRUE(parachute.loaded()) << parachute.failure();
    const Texts warnings = parachute.warnings();
    EXPECT_EQ(warnings.size(), 3U);
    EXPECT_EQ(
        std::ranges::count(warnings, LoaderWarnings::countAboveBound(DocumentConfig::kMaxCount)),
        1);
}

/// A RockSim design of one body tube with @p pods pods on it.
[[nodiscard]] std::string designOfPods(std::size_t pods)
{
    std::string text =
        "<RockSimDocument><DesignInformation><RocketDesign><Stage3Parts><BodyTube>"
        "<Name>Core</Name><Len>300</Len><OD>50</OD><AttachedParts>";
    for (std::size_t i = 0; i < pods; ++i)
    {
        text += "<ExternalPod></ExternalPod>";
    }
    return text +
           "</AttachedParts></BodyTube></Stage3Parts></RocketDesign></DesignInformation>"
           "</RockSimDocument>";
}

// Not OpenRocket's: the .ork loader's bound on the stages, booster sets and pod sets of a
// rocket. A pod's parallel stage is made beside its pod set and dropped at its end, so the 99th
// pod finds no room for its stage, and the 100th none for its pod set.
TEST(RockSimLoaderEdge, PodsAreBoundedAsAssemblies)
{
    RockSimEdgeLoad design(designOfPods(DocumentConfig::kMaxAssemblies + 1));
    ASSERT_TRUE(design.loaded()) << design.failure();
    EXPECT_EQ(design.warnings(), (Texts{LoaderWarnings::tooManyAssemblies("Booster Set"),
                                        LoaderWarnings::tooManyAssemblies("Pod Set")}));
    EXPECT_EQ(design.rocket().getChild(0).getChild(0).getChildCount(),
              DocumentConfig::kMaxAssemblies - 1);
}

/// A RockSim design of three body tubes whose textures name the images @p first, @p second and
/// @p third.
[[nodiscard]] std::string designOfTextures(std::string_view first, std::string_view second,
                                           std::string_view third)
{
    std::string tubes;
    for (const std::string_view image : {first, second, third})
    {
        tubes += std::format(
            "<BodyTube><Name>T</Name><OD>40</OD><Len>100</Len><Texture>file=({})|repeat=(1)"
            "</Texture></BodyTube>",
            image);
    }
    return "<RockSimDocument><DesignInformation><RocketDesign><Name>Textured</Name>"
           "<Stage3Parts>" +
           tubes + "</Stage3Parts></RocketDesign></DesignInformation></RockSimDocument>";
}

// OpenRocket bug 178 in an archive: a texture's image is the archive's entry of its name, taken
// only when the archive gives it. An image the archive does not have, as RockSim's absolute paths
// never are, is passed over without a word (OpenRocket, which looks for a file of the current
// directory, attaches none either), so the design saves at once: no save asks for an image that
// is not there.
TEST(RockSimLoaderEdge, ADesignInAnArchiveGetsTheImagesTheArchiveGives)
{
    LoaderEnvironment            environment;
    const std::vector<std::byte> zipped = QtRocket::Test::archive(
        {QtRocket::Test::stored("tex.rkt", designOfTextures(R"(C:\RockSim\Textures\wood.jpg)",
                                                            "wood2.jpg", "missing.jpg")),
         QtRocket::Test::stored("wood2.jpg", "jpg")});
    const Result<LoadedDocument> loaded = GeneralRocketLoader(environment.context()).load(zipped);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_EQ(warningTexts(loaded->warnings), Texts{});
    QtRocket::OpenRocketDocument& document = *loaded->document;
    EXPECT_EQ(document.getDecalImageCount(), 1U);
    EXPECT_NE(document.findDecalImage("wood2.jpg"), nullptr);

    QtRocket::StorageOptions options;
    options.setFileType(QtRocket::StorageOptions::FileType::OPENROCKET);
    QtRocket::GeneralRocketSaver         saver(environment.preferences());
    const Result<std::vector<std::byte>> saved = saver.saveToBytes(document, options);
    ASSERT_TRUE(saved.has_value()) << saved.error().message;
    EXPECT_EQ(saver.getMissingDecal(), nullptr);
}

/// @p levels inner tubes within each other, as the probe's E23 nests them.
[[nodiscard]] std::string nestedInnerTubes(int levels)
{
    std::string text;
    for (int i = 0; i < levels; ++i)
    {
        text +=
            "<BodyTube><Name>T</Name><OD>10</OD><ID>9</ID><Len>10</Len>"
            "<IsInsideTube>1</IsInsideTube><AttachedParts>";
    }
    for (int i = 0; i < levels; ++i)
    {
        text += "</AttachedParts></BodyTube>";
    }
    return text;
}

// Not OpenRocket's: parts nest no deeper than the .ork loader's components; OpenRocket loads the
// probe's 400 levels (E23).
TEST(RockSimLoaderEdge, PartsNestedTooDeeplyAreLeftOut)
{
    const std::string design =
        "<RockSimDocument><DesignInformation><RocketDesign><Stage3Parts><NoseCone>"
        "<AttachedParts>" +
        nestedInnerTubes(150) +
        "</AttachedParts></NoseCone></Stage3Parts></RocketDesign></DesignInformation>"
        "</RockSimDocument>";
    const RockSimEdgeLoad deep(design);
    ASSERT_TRUE(deep.loaded()) << deep.failure();
    EXPECT_EQ(deep.warnings(), (Texts{LoaderWarnings::rockSimElementNestedTooDeeply("BodyTube")}));
}

}  // namespace
