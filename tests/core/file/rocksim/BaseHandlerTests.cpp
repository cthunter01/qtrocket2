#include "QtRocket/file/rocksim/BaseHandler.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/RockSimDensityType.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialPreferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// BaseHandler: what every part of a RockSim design has. No JUnit test of OpenRocket covers it on
// its own (the component handlers' tests do, through their classes); the cases are small parts
// read by a component handler of the tests' own, and the numbers of RockSim's test files
// (rocksimTestRocket1.rkt's nose cone: KnownMass 24.1, KnownCG 65.3999, Polystyrene PS
// 1049.21, which OpenRocket's import gives as an override of 0.0241 kg at 0.0653999 m).

namespace
{

using QtRocket::BaseHandler;
using QtRocket::BodyTube;
using QtRocket::Color;
using QtRocket::ComponentKind;
using QtRocket::DocumentConfig;
using QtRocket::ErrorCode;
using QtRocket::InnerTube;
using QtRocket::LaunchLug;
using QtRocket::LoaderWarnings;
using QtRocket::MassComponent;
using QtRocket::Material;
using QtRocket::Parachute;
using QtRocket::Result;
using QtRocket::RockSimDensityType;
using QtRocket::ShockCord;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;
using QtRocket::Test::TestPartHandler;

using Texts = std::vector<std::string>;

/// OpenRocket's warning for a number of @p element that cannot be read, whose text is
/// @p content: "Could not convert <element> value of <content>.  It is expected to be a number."
/// (spelled out here as Java spells it, with its two spaces).
[[nodiscard]] std::string notANumber(std::string_view element, std::string_view content)
{
    return std::format("Could not convert {} value of {}.  It is expected to be a number.", element,
                       content);
}

/// The message of the failure of @p result, or "" when there is none.
template <class T>
[[nodiscard]] std::string failureMessage(const Result<T>& result)
{
    return result.has_value() ? std::string() : result.error().message;
}

// ------------------------------------------------------------------------ the name

TEST(BaseHandler, NameIsTheComponentsName)
{
    HandlerFixture            fixture;
    TestPartHandler<BodyTube> handler(fixture.context());
    const HandlerRun run = runHandler(handler, "<BodyTube><Name>Fore tube</Name></BodyTube>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(handler.getComponent().getName(), "Fore tube");
    // A blank name is the component's default.
    const HandlerRun blank = runHandler(handler, "<BodyTube><Name> </Name></BodyTube>");
    EXPECT_EQ(handler.getComponent().getName(), "Body Tube");
    EXPECT_TRUE(run.texts().empty());
    EXPECT_TRUE(blank.texts().empty());
}

// ----------------------------------------------------------------- the known mass and CG

TEST(BaseHandler, UseKnownCGOverridesTheMassAndTheCentreOfGravity)
{
    HandlerFixture                 fixture;
    TestPartHandler<MassComponent> handler(fixture.context());
    const HandlerRun run = runHandler(handler,
                                      "<MassObject><KnownMass>24.1</KnownMass><KnownCG>65.3999"
                                      "</KnownCG><UseKnownCG>1</UseKnownCG></MassObject>");
    EXPECT_TRUE(run.texts().empty());
    const MassComponent& component = handler.getComponent();
    EXPECT_TRUE(component.isMassOverridden());
    EXPECT_TRUE(component.isCGOverridden());
    EXPECT_FALSE(component.isSubcomponentsOverriddenMass());
    EXPECT_FALSE(component.isSubcomponentsOverriddenCG());
    EXPECT_EQ(component.getOverrideMass(), 24.1 / 1000);
    EXPECT_EQ(component.getOverrideCGX(), 65.3999 / 1000);
    EXPECT_EQ(component.getOverrideMass(), 0.0241);
    EXPECT_EQ(component.getOverrideCGX(), 0.0653999);
}

// The numbers are read when their elements close: RockSim writes them before <UseKnownCG>.
TEST(BaseHandler, UseKnownCGTakesTheNumbersReadBeforeIt)
{
    HandlerFixture                 fixture;
    TestPartHandler<MassComponent> handler(fixture.context());
    const HandlerRun run = runHandler(handler,
                                      "<MassObject><UseKnownCG>1</UseKnownCG><KnownMass>24.1"
                                      "</KnownMass><KnownCG>65</KnownCG></MassObject>");
    EXPECT_TRUE(handler.getComponent().isMassOverridden());
    EXPECT_EQ(handler.getComponent().getOverrideMass(), 0.0);
    EXPECT_EQ(handler.getComponent().getOverrideCGX(), 0.0);
    EXPECT_TRUE(run.texts().empty());
}

TEST(BaseHandler, AnythingButOneOverridesNothing)
{
    HandlerFixture                 fixture;
    TestPartHandler<MassComponent> handler(fixture.context());
    const HandlerRun run = runHandler(handler,
                                      "<MassObject><KnownMass>24.1</KnownMass><UseKnownCG>0"
                                      "</UseKnownCG><UseKnownCG>true</UseKnownCG>"
                                      "<UseKnownCG> 1</UseKnownCG></MassObject>");
    EXPECT_FALSE(handler.getComponent().isMassOverridden());
    EXPECT_FALSE(handler.getComponent().isCGOverridden());
    EXPECT_TRUE(run.texts().empty());
}

TEST(BaseHandler, AMassOrCentreOfGravityBelowZeroIsZero)
{
    HandlerFixture                 fixture;
    TestPartHandler<MassComponent> handler(fixture.context());
    const HandlerRun run = runHandler(handler,
                                      "<MassObject><KnownMass>-5</KnownMass><KnownCG>-0"
                                      "</KnownCG><UseKnownCG>1</UseKnownCG></MassObject>");
    EXPECT_EQ(handler.getComponent().getOverrideMass(), 0.0);
    // Java's Math.max(0.0, -0.0) is 0.0.
    EXPECT_FALSE(std::signbit(handler.getComponent().getOverrideCGX()));
    EXPECT_TRUE(run.texts().empty());
}

// OpenRocket's warning for E10-knownmass-abc.rkt, with its two spaces.
TEST(BaseHandler, ANumberThatCannotBeReadGivesJavasWarning)
{
    HandlerFixture                 fixture;
    TestPartHandler<MassComponent> handler(fixture.context());
    const HandlerRun               run =
        runHandler(handler,
                   "<MassObject><KnownMass>abc</KnownMass><KnownCG></KnownCG><Density>1,5</Density>"
                   "<DensityType>1.0</DensityType><DensityType> 1</DensityType></MassObject>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(), (Texts{notANumber("KnownMass", "abc"), notANumber("KnownCG", ""),
                                  notANumber("Density", "1,5"), notANumber("DensityType", "1.0"),
                                  notANumber("DensityType", " 1")}));
}

// Not OpenRocket's (decision L3 of the .ork loader): Java takes a known mass of NaN, and the
// rocket's mass is a NaN.
TEST(BaseHandler, ANumberThatIsNotFiniteIsANumberThatCannotBeRead)
{
    HandlerFixture                 fixture;
    TestPartHandler<MassComponent> handler(fixture.context());
    const HandlerRun               run =
        runHandler(handler,
                   "<MassObject><KnownMass>NaN</KnownMass><KnownCG>Infinity</KnownCG><Density>"
                   "-Infinity</Density><UseKnownCG>1</UseKnownCG></MassObject>");
    EXPECT_EQ(run.texts(), (Texts{notANumber("KnownMass", "NaN"), notANumber("KnownCG", "Infinity"),
                                  notANumber("Density", "-Infinity")}));
    EXPECT_EQ(handler.getComponent().getOverrideMass(), 0.0);
    EXPECT_EQ(handler.getComponent().getOverrideCGX(), 0.0);
}

// ---------------------------------------------------------------------------- the colour

TEST(BaseHandler, ColorIsTheColourOfTheFigure)
{
    HandlerFixture            fixture;
    TestPartHandler<BodyTube> handler(fixture.context());
    WarningSet                warnings;
    EXPECT_TRUE(handler.closeElement("Color", {}, "blue", warnings).has_value());
    EXPECT_EQ(handler.getComponent().getColor(), std::optional<Color>(Color{0, 0, 255}));
    // Trimmed.
    EXPECT_TRUE(handler.closeElement("Color", {}, " rgb(54,250,21)\n", warnings).has_value());
    EXPECT_EQ(handler.getComponent().getColor(), std::optional<Color>(Color{54, 250, 21}));
    // Blank: nothing.
    EXPECT_TRUE(handler.closeElement("Color", {}, "  ", warnings).has_value());
    EXPECT_EQ(handler.getComponent().getColor(), std::optional<Color>(Color{54, 250, 21}));
    EXPECT_EQ(warnings.size(), 0U);
}

// OpenRocket bug 176: a <Color> of fewer than three numbers is an
// ArrayIndexOutOfBoundsException that keeps the design from opening (E02-color-rgb2.rkt), and a
// channel outside 0 to 255 is stored as it is.
TEST(BaseHandler, AColourThatCannotBeReadGivesTheWarningOfANumber)
{
    HandlerFixture            fixture;
    TestPartHandler<BodyTube> handler(fixture.context());
    WarningSet                warnings;
    EXPECT_TRUE(handler.closeElement("Color", {}, "rgb(1,2)", warnings).has_value());
    EXPECT_TRUE(handler.closeElement("Color", {}, " rgb(300,0,0) ", warnings).has_value());
    EXPECT_TRUE(handler.closeElement("Color", {}, "rgb(0,-1,0)", warnings).has_value());
    // As Java: a channel that is no number.
    EXPECT_TRUE(handler.closeElement("Color", {}, "rgb(x,0,0)", warnings).has_value());
    EXPECT_EQ(QtRocket::Test::warningTexts(warnings),
              (Texts{notANumber("Color", "rgb(1,2)"), notANumber("Color", " rgb(300,0,0) "),
                     notANumber("Color", "rgb(0,-1,0)"), notANumber("Color", "rgb(x,0,0)")}));
    // The component keeps the colour it had: none.
    EXPECT_EQ(handler.getComponent().getColor(), std::nullopt);
}

// -------------------------------------------------------------------------- the material

TEST(BaseHandler, TheMaterialIsTheElementsAtTheEnd)
{
    HandlerFixture            fixture;
    TestPartHandler<BodyTube> handler(fixture.context());
    const HandlerRun          run =
        runHandler(handler,
                   "<BodyTube><Material>Paper</Material><Density>1121.29</Density><DensityType>0"
                   "</DensityType></BodyTube>");
    EXPECT_TRUE(run.texts().empty());
    // The test handler takes <Material> as plain text; the component handlers name it.
    handler.setMaterialName("Paper");
    WarningSet warnings;
    EXPECT_TRUE(handler.endHandler("BodyTube", {}, "", warnings).has_value());
    const Material& material = handler.getComponent().getMaterial();
    EXPECT_EQ(material.getType(), Material::Type::BULK);
    EXPECT_EQ(material.getName(), "Paper");
    EXPECT_EQ(material.getDensity(), 1121.29);
    // Not among the application's materials: the document's own.
    EXPECT_TRUE(material.isUserDefined());
}

TEST(BaseHandler, AnApplicationsMaterialOfTheNameAndDensityIsTaken)
{
    HandlerFixture fixture;
    static_cast<void>(QtRocket::addBuiltinMaterials(fixture.materials()));
    TestPartHandler<BodyTube> handler(fixture.context());
    handler.setMaterialName("cardboard");
    WarningSet       warnings;
    const HandlerRun run = runHandler(handler, "<BodyTube><Density>680</Density></BodyTube>");
    EXPECT_TRUE(run.texts().empty());
    const Material& material = handler.getComponent().getMaterial();
    EXPECT_EQ(material.getName(), "Cardboard");
    EXPECT_FALSE(material.isUserDefined());
}

TEST(BaseHandler, TheDensityIsQtRocketsForItsType)
{
    HandlerFixture             fixture;
    TestPartHandler<Parachute> handler(fixture.context(), Material::Type::SURFACE);
    handler.setMaterialName("Ripstop nylon");
    const HandlerRun run = runHandler(
        handler, "<Parachute><Density>0.006685</Density><DensityType>1</DensityType></Parachute>");
    EXPECT_TRUE(run.texts().empty());
    EXPECT_EQ(handler.getDensityType(), RockSimDensityType::ROCKSIM_SURFACE);
    EXPECT_EQ(handler.getComponent().getMaterial().getDensity(), 0.006685 / 0.1);
    EXPECT_EQ(handler.getDensity(), 0.006685 / 0.1);
}

// Java's endHandler() computes the density again from the one it computed (StreamerHandlerTest
// calls it three times, each after a new <Density>).
TEST(BaseHandler, EveryEndHandlerComputesTheDensityAgain)
{
    HandlerFixture             fixture;
    TestPartHandler<Parachute> handler(fixture.context(), Material::Type::SURFACE);
    WarningSet                 warnings;
    EXPECT_TRUE(handler.closeElement("Density", {}, "0.006685", warnings).has_value());
    EXPECT_TRUE(handler.closeElement("DensityType", {}, "1", warnings).has_value());
    EXPECT_TRUE(handler.endHandler("Parachute", {}, "", warnings).has_value());
    EXPECT_TRUE(handler.endHandler("Parachute", {}, "", warnings).has_value());
    EXPECT_EQ(handler.getDensity(), 0.006685 / 0.1 / 0.1);
    EXPECT_EQ(handler.computeDensity(RockSimDensityType::ROCKSIM_LINE, 2.5), 2.5);
    EXPECT_EQ(handler.computeDensity(RockSimDensityType::ROCKSIM_BULK, 2.5), 2.5);
    EXPECT_EQ(warnings.size(), 0U);
}

TEST(BaseHandler, AnUnknownDensityTypeIsBulk)
{
    HandlerFixture            fixture;
    TestPartHandler<BodyTube> handler(fixture.context());
    WarningSet                warnings;
    EXPECT_TRUE(handler.closeElement("DensityType", {}, "2", warnings).has_value());
    EXPECT_EQ(handler.getDensityType(), RockSimDensityType::ROCKSIM_LINE);
    EXPECT_TRUE(handler.closeElement("DensityType", {}, "7", warnings).has_value());
    EXPECT_EQ(handler.getDensityType(), RockSimDensityType::ROCKSIM_BULK);
}

// Java sets the material by reflection and swallows the exception of a material of another
// type than the class takes.
TEST(BaseHandler, AMaterialOfAnotherTypeIsPassedOverWithoutAWord)
{
    HandlerFixture            fixture;
    TestPartHandler<BodyTube> handler(fixture.context(), Material::Type::SURFACE);
    const Material            before = handler.getComponent().getMaterial();
    handler.setMaterialName("Silk");
    WarningSet warnings;
    EXPECT_TRUE(handler.endHandler("BodyTube", {}, "", warnings).has_value());
    EXPECT_EQ(handler.getComponent().getMaterial(), before);
    EXPECT_EQ(warnings.size(), 0U);
}

TEST(BaseHandler, TheFourClassesWithAMaterialGetOne)
{
    HandlerFixture fixture;
    WarningSet     warnings;

    TestPartHandler<InnerTube> inner(fixture.context());
    inner.setMaterialName("Inner");
    EXPECT_TRUE(inner.endHandler("BodyTube", {}, "", warnings).has_value());
    EXPECT_EQ(inner.getComponent().getMaterial().getName(), "Inner");

    TestPartHandler<ShockCord> cord(fixture.context(), Material::Type::LINE);
    cord.setMaterialName("Cord");
    EXPECT_TRUE(cord.endHandler("MassObject", {}, "", warnings).has_value());
    EXPECT_EQ(cord.getComponent().getMaterial().getName(), "Cord");
    EXPECT_EQ(cord.getComponent().getMaterial().getType(), Material::Type::LINE);

    // A mass component has none: nothing happens.
    TestPartHandler<MassComponent> mass(fixture.context());
    mass.setMaterialName("Mass");
    EXPECT_TRUE(mass.endHandler("MassObject", {}, "", warnings).has_value());
    EXPECT_EQ(warnings.size(), 0U);
}

// Java: `materialName = ""` when the part has no <Material>.
TEST(BaseHandler, APartWithoutAMaterialGetsOneWithoutAName)
{
    HandlerFixture            fixture;
    TestPartHandler<BodyTube> handler(fixture.context());
    WarningSet                warnings;
    EXPECT_TRUE(handler.closeElement("Density", {}, "500", warnings).has_value());
    EXPECT_TRUE(handler.endHandler("BodyTube", {}, "", warnings).has_value());
    EXPECT_EQ(handler.getComponent().getMaterial().getName(), "");
    EXPECT_EQ(handler.getComponent().getMaterial().getDensity(), 500.0);
}

// ------------------------------------------------------------------------ the appearance

TEST(BaseHandler, AnExternalComponentGetsTheAppearanceOfTheBuilder)
{
    HandlerFixture             fixture;
    TestPartHandler<LaunchLug> lug(fixture.context());
    const HandlerRun run = runHandler(lug,
                                      "<LaunchLug><DiffuseColor>rgb(255,102,0)</DiffuseColor>"
                                      "</LaunchLug>");
    EXPECT_TRUE(run.texts().empty());
    ASSERT_TRUE(lug.getComponent().getAppearance().has_value());
    EXPECT_EQ(
        lug.getComponent().getAppearance().value_or(QtRocket::Appearance::missing()).getPaint(),
        (Color{255, 102, 0}));

    // Also without any element of the appearance: the builder's defaults.
    TestPartHandler<BodyTube> tube(fixture.context());
    WarningSet                warnings;
    EXPECT_TRUE(tube.endHandler("BodyTube", {}, "", warnings).has_value());
    EXPECT_EQ(
        tube.getComponent().getAppearance().value_or(QtRocket::Appearance::missing()).getPaint(),
        (Color{187, 187, 187}));

    // Not an external component: none.
    TestPartHandler<InnerTube> inner(fixture.context());
    EXPECT_TRUE(inner.endHandler("BodyTube", {}, "", warnings).has_value());
    EXPECT_EQ(inner.getComponent().getAppearance(), std::nullopt);
}

/// The scale U of the decal of the appearance of @p component, or 0 when it has none.
[[nodiscard]] double decalScaleUOf(const QtRocket::RocketComponent& component)
{
    const std::optional<QtRocket::Appearance>& appearance = component.getAppearance();
    if (!appearance.has_value() || !appearance->getTexture().has_value())
    {
        return 0.0;
    }
    return appearance->getTexture()->getScale().x;
}

// A symmetric component's texture with "preventseam" is repeated twice as many times around the
// rocket: once more at every endHandler(), as in Java.
TEST(BaseHandler, ASymmetricComponentWithPreventSeamHasTwiceTheScale)
{
    HandlerFixture fixture;
    fixture.attachments().put("logo.png", "png");
    constexpr std::string_view kTexture =
        "<Texture>file=(logo.png)|scale=(1,1)|repeat=(1)|flipr(1)|flips(1)|preventseam=(1)"
        "</Texture>";
    TestPartHandler<BodyTube>  tube(fixture.context());
    TestPartHandler<LaunchLug> lug(fixture.context());
    const HandlerRun tubeRun = runHandler(tube, std::format("<BodyTube>{}</BodyTube>", kTexture));
    const HandlerRun lugRun  = runHandler(lug, std::format("<LaunchLug>{}</LaunchLug>", kTexture));
    EXPECT_TRUE(tubeRun.texts().empty());
    EXPECT_TRUE(lugRun.texts().empty());
    EXPECT_EQ(decalScaleUOf(tube.getComponent()), 2.0);
    EXPECT_EQ(decalScaleUOf(lug.getComponent()), 1.0);
    WarningSet warnings;
    EXPECT_TRUE(tube.endHandler("BodyTube", {}, "", warnings).has_value());
    EXPECT_EQ(decalScaleUOf(tube.getComponent()), 4.0);
}

// ---------------------------------------------------------------- attaching a component

TEST(BaseHandler, IsCompatibleNamesTheJavaClassOfAComponentThatCannotBeAttached)
{
    const QtRocket::NoseCone noseCone;
    WarningSet               warnings;
    EXPECT_FALSE(BaseHandler::isCompatible(noseCone, ComponentKind::POD_SET, warnings));
    EXPECT_FALSE(BaseHandler::isCompatible(noseCone, ComponentKind::PARALLEL_STAGE, warnings));
    EXPECT_FALSE(BaseHandler::isCompatible(noseCone, ComponentKind::BODY_TUBE, warnings, true));
    EXPECT_TRUE(BaseHandler::isCompatible(noseCone, ComponentKind::MASS_COMPONENT, warnings));
    // OpenRocket's warnings for PodTest.rkt.
    EXPECT_EQ(QtRocket::Test::warningTexts(warnings),
              (Texts{"info.openrocket.core.rocketcomponent.PodSet can not be attached to Nose "
                     "Cone, ignoring component.",
                     "info.openrocket.core.rocketcomponent.ParallelStage can not be attached to "
                     "Nose Cone, ignoring component."}));
}

TEST(BaseHandler, AttachAddsACompatibleComponentAndKeepsAnyOtherWithTheCaller)
{
    QtRocket::NoseCone         noseCone;
    WarningSet                 warnings;
    auto                       mass = std::make_unique<MassComponent>();
    const MassComponent* const made = mass.get();
    EXPECT_TRUE(BaseHandler::attach(noseCone, mass, warnings));
    EXPECT_EQ(mass, nullptr);
    ASSERT_EQ(noseCone.getChildCount(), 1U);
    EXPECT_EQ(&noseCone.getChild(0), made);

    auto pod = std::make_unique<QtRocket::PodSet>();
    EXPECT_FALSE(BaseHandler::attach(noseCone, pod, warnings));
    EXPECT_NE(pod, nullptr);
    EXPECT_EQ(noseCone.getChildCount(), 1U);
    EXPECT_EQ(warnings.size(), 1U);
}

TEST(BaseHandler, AHandlerKeepsTheComponentItCannotAttach)
{
    HandlerFixture                    fixture;
    QtRocket::NoseCone                noseCone;
    WarningSet                        warnings;
    TestPartHandler<QtRocket::PodSet> pod(fixture.context(), noseCone, warnings);
    EXPECT_FALSE(pod.isAttached());
    EXPECT_EQ(noseCone.getChildCount(), 0U);
    EXPECT_EQ(pod.getComponent().getParent(), nullptr);
    // Its parts can be attached to it all the same (Java reads them, and drops them with it).
    const TestPartHandler<BodyTube> tube(fixture.context(), pod.getComponent(), warnings);
    EXPECT_TRUE(tube.isAttached());
    EXPECT_EQ(pod.getComponent().getChildCount(), 1U);
    // The kept component can be handed back.
    const std::unique_ptr<QtRocket::RocketComponent> released = pod.releaseKept(pod.getComponent());
    EXPECT_EQ(released.get(), &pod.getComponent());
    EXPECT_EQ(pod.releaseKept(*released), nullptr);
    EXPECT_EQ(QtRocket::Test::warningTexts(warnings),
              (Texts{"info.openrocket.core.rocketcomponent.PodSet can not be attached to Nose "
                     "Cone, ignoring component."}));
}

TEST(BaseHandler, AHandlerAttachesItsComponentToACompatibleParent)
{
    HandlerFixture            fixture;
    QtRocket::AxialStage      stage;
    WarningSet                warnings;
    TestPartHandler<BodyTube> tube(fixture.context(), stage, warnings);
    EXPECT_TRUE(tube.isAttached());
    EXPECT_EQ(tube.getComponent().getParent(), &stage);
    EXPECT_EQ(tube.releaseKept(tube.getComponent()), nullptr);
    EXPECT_EQ(warnings.size(), 0U);
}

/// Gives @p parent @p count inner tubes.
void addInnerTubes(QtRocket::RocketComponent& parent, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        parent.addChild(std::make_unique<InnerTube>());
    }
}

// Not OpenRocket's: the .ork loader's bounds on a rocket.
TEST(BaseHandler, AComponentBeyondTheLoadersBoundsIsNotAttached)
{
    BodyTube root;
    addInnerTubes(root, DocumentConfig::kMaxComponents);
    WarningSet warnings;
    auto       mass = std::make_unique<MassComponent>();
    EXPECT_FALSE(BaseHandler::fitsLoaderBounds(root.getChild(0), *mass, warnings));
    EXPECT_FALSE(BaseHandler::attach(root.getChild(0), mass, warnings));
    EXPECT_NE(mass, nullptr);
    // Twice the same warning, which a WarningSet holds once.
    EXPECT_EQ(QtRocket::Test::warningTexts(warnings),
              (Texts{LoaderWarnings::tooManyComponents("Mass Component")}));
    // Below another parent of the tree as well: the tree has the components.
    WarningSet below;
    EXPECT_FALSE(BaseHandler::attach(root, mass, below));
    EXPECT_EQ(below.size(), 1U);
}

TEST(BaseHandler, AComponentOfTooManyInstancesIsNotAttached)
{
    constexpr int kPods = 30000;
    BodyTube      root;
    auto&         pods = root.addChild(std::make_unique<QtRocket::PodSet>());
    pods.setInstanceCount(kPods);
    auto&      tube = pods.addChild(std::make_unique<BodyTube>());
    WarningSet warnings;
    // 30000 more instances fit, 90000 do not.
    const auto lug = std::make_unique<LaunchLug>();
    EXPECT_TRUE(BaseHandler::fitsLoaderBounds(tube, *lug, warnings));
    auto fins = std::make_unique<QtRocket::TrapezoidFinSet>();
    EXPECT_FALSE(BaseHandler::attach(tube, fins, warnings));
    EXPECT_EQ(QtRocket::Test::warningTexts(warnings),
              (Texts{LoaderWarnings::tooManyInstances("Trapezoidal Fin Set")}));
}

TEST(BaseHandler, AStageBeyondTheBoundOnAssembliesIsNotAttached)
{
    QtRocket::Rocket rocket;
    for (std::size_t i = 0; i < DocumentConfig::kMaxAssemblies; ++i)
    {
        rocket.addChild(std::make_unique<QtRocket::AxialStage>());
    }
    WarningSet warnings;
    auto       stage = std::make_unique<QtRocket::AxialStage>();
    EXPECT_FALSE(BaseHandler::attach(rocket, stage, warnings));
    EXPECT_EQ(QtRocket::Test::warningTexts(warnings),
              (Texts{LoaderWarnings::tooManyAssemblies("Stage")}));
}

TEST(BaseHandler, CountsAreBoundedAsTheOrkLoadersAre)
{
    WarningSet warnings;
    EXPECT_TRUE(BaseHandler::countWithinBound(DocumentConfig::kMaxCount, warnings));
    EXPECT_FALSE(BaseHandler::countWithinBound(DocumentConfig::kMaxCount + 1, warnings));
    BodyTube    tube;
    const auto& fins = tube.addChild(std::make_unique<QtRocket::TrapezoidFinSet>());
    EXPECT_TRUE(BaseHandler::instanceCountFits(fins, 4, warnings));
    EXPECT_FALSE(BaseHandler::instanceCountFits(
        fins, static_cast<int>(DocumentConfig::kMaxInstances) + 1, warnings));
    EXPECT_EQ(QtRocket::Test::warningTexts(warnings),
              (Texts{LoaderWarnings::countAboveBound(DocumentConfig::kMaxCount),
                     std::string(LoaderWarnings::kCountBeyondInstances)}));
}

// ------------------------------------------------------------------- the numbers

TEST(BaseHandler, ParseDoubleIsJavasWithoutWhatIsNotFinite)
{
    EXPECT_EQ(BaseHandler::parseDouble(" 1.5 ").value_or(0.0), 1.5);
    EXPECT_EQ(BaseHandler::parseDouble("0.").value_or(1.0), 0.0);
    EXPECT_TRUE(std::signbit(BaseHandler::parseDouble("-0").value_or(1.0)));
    EXPECT_EQ(failureMessage(BaseHandler::parseDouble("abc")), "For input string: \"abc\"");
    EXPECT_EQ(failureMessage(BaseHandler::parseDouble(" ")), "empty String");
    EXPECT_EQ(failureMessage(BaseHandler::parseDouble("1..2")), "multiple points");
    EXPECT_EQ(failureMessage(BaseHandler::parseDouble("NaN")), "For input string: \"NaN\"");
    EXPECT_EQ(failureMessage(BaseHandler::parseDouble(" -Infinity ")),
              "For input string: \"-Infinity\"");
    EXPECT_EQ(failureMessage(BaseHandler::parseDouble("1e999")), "For input string: \"1e999\"");
    EXPECT_EQ(BaseHandler::parseDouble("NaN").error().code, ErrorCode::INVALID_ARGUMENT);
}

TEST(BaseHandler, ParseIntIsJavas)
{
    EXPECT_EQ(BaseHandler::parseInt("3").value_or(0), 3);
    EXPECT_EQ(BaseHandler::parseInt("-2").value_or(0), -2);
    EXPECT_EQ(failureMessage(BaseHandler::parseInt(" 3")), "For input string: \" 3\"");
    EXPECT_EQ(failureMessage(BaseHandler::parseInt("")), "For input string: \"\"");
}

TEST(BaseHandler, CouldNotConvertIsJavasTextWithItsTwoSpaces)
{
    EXPECT_EQ(BaseHandler::couldNotConvert("StageCount", "abc"),
              "Could not convert StageCount value of abc.  It is expected to be a number.");
}

// ---------------------------------------------------------- a new component, the depth

TEST(BaseHandler, ANewComponentHasTheDefaultMaterialsOfThePreferences)
{
    HandlerFixture fixture;
    static_cast<void>(QtRocket::addBuiltinMaterials(fixture.materials()));
    QtRocket::setDefaultComponentMaterial(
        fixture.preferences(), "BodyTube",
        fixture.materials().findMaterial(Material::Type::BULK, "Fiberglass"));
    const TestPartHandler<MassComponent> handler(fixture.context());
    EXPECT_EQ(handler.newComponent<BodyTube>()->getMaterial().getName(), "Fiberglass");
    EXPECT_EQ(handler.newComponent<BodyTube>()->getParent(), nullptr);
}

TEST(BaseHandler, ANewComponentWithoutPreferencesHasTheBuiltInDefaults)
{
    const QtRocket::DocumentLoadingContext context;
    const TestPartHandler<MassComponent>   handler(context);
    EXPECT_EQ(handler.newComponent<BodyTube>()->getMaterial(), BodyTube().getMaterial());
}

TEST(BaseHandler, TheAttachedPartsOfAComponentAreReadAtItsDepth)
{
    HandlerFixture            fixture;
    QtRocket::AxialStage      stage;
    WarningSet                warnings;
    TestPartHandler<BodyTube> tube(fixture.context(), stage, warnings);
    EXPECT_EQ(tube.getDepth(), 2);
    const HandlerRun run = runHandler(
        tube, "<BodyTube><AttachedParts><RingTail/><SubAssembly/></AttachedParts></BodyTube>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(), (Texts{"Ring tails are not currently supported. Ignoring."}));
}

}  // namespace
