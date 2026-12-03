// QtRocket's Appearance tab against OpenRocket's (the appearance-panel pins,
// goldens/AppearancePanelPins.h, through configdialog/AppearancePanelPinChecks.h): every
// configuration dialog the pins hold of a representative set of the 66 designs of
// OpenDesignsExitGolden, opened as OpenRocket's probe opened it (the tree's Edit of one massive
// component, and the design's mixed multi-component edit), shows OpenRocket's title, tabs,
// selected tab and Appearance tab, widget by widget, with QtRocket's differences by design; and
// opening it writes nothing. The set holds every massive kind, sections that use the default and
// that do not, a separate inside and outside, a mixed edit in every design, designs with decal
// images and the design whose decal images QtRocket refuses. OpenDesignsExitGolden's
// TheAppearanceTabShowsOpenRocketsFields runs the same check over all 66 designs (E2).

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <QCoreApplication>
#include <QEvent>
#include <QWidget>

#include <gtest/gtest.h>

#include "ConfigDialogTestSupport.h"
#include "GuiTestSupport.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "configdialog/AppearancePanelPinChecks.h"
#include "exit/OpenDesigns.h"
#include "figure/DesignPinSupport.h"
#include "goldens/AppearancePanelPins.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::AppearancePanelDesignPin;
using QtRocket::Test::AppearancePanelDialogPin;
using QtRocket::Test::AppearancePanelPins;
using Test::AppearancePinExpectations;
using Test::ConfigDialogServices;

/// The designs of the check (see the file comment), each with what it adds.
constexpr std::array<std::string_view, 11> kDesigns{
    // Eleven kinds, decal images, a separate inside and outside (the body tube).
    "example_3d_printable_nose_cone_and_fins",
    // The body tube's and the fin set's decals.
    "example_a_simple_model_rocket",
    // The bulkhead.
    "example_arc_payload_rocket",
    // The rail button.
    "example_chute_release",
    // The elliptical fin set.
    "example_clustered_motors",
    // The freeform fin set.
    "example_pods_airframes_and_winglets",
    // The streamer; a 2D colour of its own.
    "example_pods_powered_with_recovery_deployment",
    // The tube fin set, separate.
    "example_tube_fin_rocket",
    // The transition.
    "testrocket_beta",
    // The refused decal images.
    Test::kAppearanceRefusedDecalDesigns.front(),
    // 2D colours of their own.
    "legacy_v1_6_boosted_dart",
};

[[nodiscard]] std::vector<Test::OpenDesign> designsOfTheCheck()
{
    std::vector<Test::OpenDesign> designs;
    for (const std::string_view name : kDesigns)
    {
        if (const Test::OpenDesign* design = Test::findOpenDesign(name); design != nullptr)
        {
            designs.push_back(*design);
        }
    }
    return designs;
}

/// What QtRocket's tab differs in by design for @p design of @p document.
[[nodiscard]] AppearancePinExpectations expectationsOf(const AppearancePanelDesignPin& design,
                                                       const OpenRocketDocument&       document)
{
    AppearancePinExpectations expectations;
    expectations.refusedDecals =
        std::ranges::find(Test::kAppearanceRefusedDecalDesigns, design.name) !=
        Test::kAppearanceRefusedDecalDesigns.end();
    expectations.qtRocketTextureItems.emplace_back("<none>");
    for (const std::shared_ptr<DecalImage>& pointer : document.getDecalList())
    {
        const DecalImage& image = *pointer;
        expectations.qtRocketTextureItems.push_back(image.getName());
    }
    return expectations;
}

/// The differences of the dialog of @p pin, opened for @p window over @p document's rocket in tree
/// order @p order, from OpenRocket's.
[[nodiscard]] std::string dialogDifferences(QWidget& window, const ConfigDialogServices& services,
                                            OpenRocketDocument&                        document,
                                            const std::vector<const RocketComponent*>& order,
                                            const AppearancePanelPins&                 pins,
                                            const AppearancePanelDialogPin&            pin,
                                            const AppearancePinExpectations&           expectations)
{
    Rocket&          rocket = document.getRocket();
    RocketComponent* main   = rocket.findComponent(order.at(pin.component)->getId());
    if (main == nullptr)
    {
        return std::format("#{}: no component\n", pin.component);
    }
    std::vector<RocketComponent*> others;
    others.reserve(pin.with.size());
    for (const std::size_t other : pin.with)
    {
        others.push_back(rocket.findComponent(order.at(other)->getId()));
    }
    const auto modId = rocket.getModId();
    // OpenRocket's probe: ComponentConfigDialog.showDialog(owner, document, c, false).
    ComponentConfigDialog::showDialog(window, services.services(), document, *main, others, false,
                                      false);
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    std::string                        differences;
    if (dialog == nullptr)
    {
        differences = "no dialog\n";
    }
    else
    {
        differences = Test::appearanceDialogDifferences(*dialog, pins, pin, expectations,
                                                        rocket.getModId() != modId);
    }
    ComponentConfigDialog::disposeDialog();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return differences.empty()
               ? std::string()
               : std::format("#{} {}{}:\n{}", pin.component, main->getName(),
                             pin.with.empty() ? "" : " (multi-component edit)", differences);
}

/// The differences of every dialog of @p design, the pins of @p document's design, from
/// OpenRocket's.
[[nodiscard]] std::string designDifferences(const AppearancePanelPins&      pins,
                                            const AppearancePanelDesignPin& design,
                                            OpenRocketDocument&             document)
{
    const std::vector<const RocketComponent*> order =
        QtRocket::Test::treeOrder(document.getRocket());
    if (order.size() != design.components.size())
    {
        return std::format("{} components, OpenRocket's tree {}\n", order.size(),
                           design.components.size());
    }
    const ConfigDialogServices      services;
    const AppearancePinExpectations expectations = expectationsOf(design, document);
    QWidget                         window;
    std::string                     differences;
    for (const AppearancePanelDialogPin& pin : design.dialogs)
    {
        differences +=
            dialogDifferences(window, services, document, order, pins, pin, expectations);
    }
    return differences;
}

class AppearancePanelGolden : public Test::ConfigDialogTest,
                              public ::testing::WithParamInterface<Test::OpenDesign>
{ };

TEST_P(AppearancePanelGolden, ShowsWhatOpenRocketsTabShows)
{
    const Result<AppearancePanelPins>& pins = QtRocket::Test::appearancePanelPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const AppearancePanelDesignPin* design = pins->find(GetParam().name);
    ASSERT_NE(design, nullptr) << GetParam().name;
    Result<Gui::Test::LoadedOpenDesign> loaded = Gui::Test::loadOpenDesign(GetParam());
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    EXPECT_EQ(designDifferences(*pins, *design, *loaded->document), "");
    EXPECT_FALSE(design->dialogs.empty());
}

using AppearancePanelGoldenDesigns = Test::GuiTest;

TEST_F(AppearancePanelGoldenDesigns, AreAllInTheSuite)
{
    EXPECT_EQ(designsOfTheCheck().size(), kDesigns.size());
}

INSTANTIATE_TEST_SUITE_P(Designs, AppearancePanelGolden, ::testing::ValuesIn(designsOfTheCheck()),
                         Test::openDesignTestName);

}  // namespace

}  // namespace QtRocket::Gui
