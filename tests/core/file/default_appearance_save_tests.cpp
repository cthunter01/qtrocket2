#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/Attachment.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/DefaultAppearance.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "file/RocketLoaderTestSupport.h"

// The invariant of DefaultAppearance (rocket/DefaultAppearance.h): a built-in texture never
// reaches a component. OpenRocket's default appearance carries its texture as a
// ResourceDecalImage, whose bytes OpenRocket's saver writes from the program's resources; a
// QtRocket decal names an image of the document, and the saver refuses a decal of an image the
// document lacks (GeneralRocketSaver.cpp:286-292). So a design whose components hold their
// defaults as the GUI gives them (DefaultAppearance::withoutTexture(), the outside and the
// inside appearance alike, as the Appearance tab's builders start from them) saves and loads
// back as it was, while a component given Java's default with its texture could not be saved.

namespace
{

using QtRocket::Appearance;
using QtRocket::ComponentFactory;
using QtRocket::ComponentKind;
using QtRocket::Decal;
using QtRocket::DefaultAppearance;
using QtRocket::GeneralRocketLoader;
using QtRocket::GeneralRocketSaver;
using QtRocket::InMemoryPreferences;
using QtRocket::InsideColorComponent;
using QtRocket::LoadedDocument;
using QtRocket::OpenRocketDocument;
using QtRocket::Result;
using QtRocket::RocketComponent;
using QtRocket::ZipArchive;

/// A new design holding a component of each of the 18 massive kinds (the kinds with an
/// Appearance tab): a nose cone, a body tube and a transition in the stage, the fin sets, the
/// tube fin set, the lug, the rail button and the internal components on the body tube, and an
/// engine block in the inner tube.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> designOfEveryMassiveKind()
{
    std::unique_ptr<OpenRocketDocument> document =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    RocketComponent& stage = document->getRocket().getChild(0);
    std::ignore =
        stage.addChild(ComponentFactory::createWithBuiltinMaterials(ComponentKind::NOSE_CONE));
    RocketComponent& body =
        stage.addChild(ComponentFactory::createWithBuiltinMaterials(ComponentKind::BODY_TUBE));
    std::ignore =
        stage.addChild(ComponentFactory::createWithBuiltinMaterials(ComponentKind::TRANSITION));
    for (const ComponentKind kind :
         {ComponentKind::TRAPEZOID_FIN_SET, ComponentKind::ELLIPTICAL_FIN_SET,
          ComponentKind::FREEFORM_FIN_SET, ComponentKind::TUBE_FIN_SET, ComponentKind::LAUNCH_LUG,
          ComponentKind::RAIL_BUTTON, ComponentKind::TUBE_COUPLER, ComponentKind::CENTERING_RING,
          ComponentKind::BULKHEAD, ComponentKind::MASS_COMPONENT, ComponentKind::SHOCK_CORD,
          ComponentKind::PARACHUTE, ComponentKind::STREAMER})
    {
        std::ignore = body.addChild(ComponentFactory::createWithBuiltinMaterials(kind));
    }
    RocketComponent& innerTube =
        body.addChild(ComponentFactory::createWithBuiltinMaterials(ComponentKind::INNER_TUBE));
    std::ignore = innerTube.addChild(
        ComponentFactory::createWithBuiltinMaterials(ComponentKind::ENGINE_BLOCK));
    return document;
}

/// Gives every massive component of @p rocket its default as the GUI gives it, also as the
/// inside appearance of an InsideColorComponent.
void giveEveryMassiveComponentItsDefault(RocketComponent& rocket)
{
    for (RocketComponent& component : rocket.subtree())
    {
        if (!component.isMassive())
        {
            continue;
        }
        const Appearance& appearance = DefaultAppearance::of(component).withoutTexture();
        component.setAppearance(appearance);
        if (auto* inside = dynamic_cast<InsideColorComponent*>(&component))
        {
            inside->getInsideColorComponentHandler().setInsideAppearance(appearance);
        }
    }
}

/// "<class>: <appearance> / inside <inside appearance>" for every component of @p rocket in
/// pre-order, "null" for none, "-" for a component without an inside appearance.
[[nodiscard]] std::vector<std::string> appearancesOf(const RocketComponent& rocket)
{
    const auto text = [](const std::optional<Appearance>& appearance) {
        return appearance.has_value() ? appearance->toString() : std::string{"null"};
    };
    std::vector<std::string> lines;
    for (const RocketComponent& component : rocket.subtree())
    {
        const auto* inside = dynamic_cast<const InsideColorComponent*>(&component);
        lines.push_back(std::string{QtRocket::className(component.kind())} + ": " +
                        text(component.getAppearance()) + " / inside " +
                        (inside != nullptr
                             ? text(inside->getInsideColorComponentHandler().getInsideAppearance())
                             : std::string{"-"}));
    }
    return lines;
}

/// The names of the entries of @p bytes, an archive.
[[nodiscard]] std::vector<std::string> entryNamesOf(const std::vector<std::byte>& bytes)
{
    const Result<ZipArchive> archive = ZipArchive::fromBytes(bytes);
    EXPECT_TRUE(archive.has_value()) << archive.error().toString();
    std::vector<std::string> names;
    if (archive.has_value())
    {
        for (const ZipArchive::Entry& entry : archive->entries())
        {
            names.push_back(entry.name);
        }
    }
    return names;
}

// Every massive kind's default, as the GUI gives it, saves without a decal image and loads back
// as it was saved: no component names an image.
TEST(DefaultAppearanceSave, EveryKindsDefaultWithoutItsTextureSavesAndLoadsBack)
{
    std::unique_ptr<OpenRocketDocument> design = designOfEveryMassiveKind();
    giveEveryMassiveComponentItsDefault(design->getRocket());
    const std::vector<std::string> saved = appearancesOf(design->getRocket());
    ASSERT_EQ(saved.size(), 20U);  // the rocket, the stage and the 18 massive components

    const InMemoryPreferences            preferences;
    GeneralRocketSaver                   saver(preferences);
    const Result<std::vector<std::byte>> bytes =
        saver.saveToBytes(*design, design->getDefaultStorageOptions());
    ASSERT_TRUE(bytes.has_value()) << bytes.error().toString();
    EXPECT_EQ(entryNamesOf(*bytes), (std::vector<std::string>{"rocket.ork"}));

    QtRocket::Test::LoaderEnvironment environment;
    const Result<LoadedDocument> loaded = GeneralRocketLoader(environment.context()).load(*bytes);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    EXPECT_TRUE(loaded->warnings.empty());
    EXPECT_EQ(appearancesOf(loaded->document->getRocket()), saved);
}

// Java's default with its texture, the ResourceDecalImage's name as a decal's image, names an
// image that no document holds: a component given it fails the save as a missing decal. This is
// why DefaultAppearance gives the texture apart from any Appearance.
TEST(DefaultAppearanceSave, ABuiltInTextureAsADecalFailsTheSave)
{
    std::unique_ptr<OpenRocketDocument> design   = designOfEveryMassiveKind();
    RocketComponent&                    body     = design->getRocket().getChild(0).getChild(1);
    const DefaultAppearance&            defaults = DefaultAppearance::of(body);
    ASSERT_TRUE(defaults.getTexture().has_value());
    const DefaultAppearance::Texture texture =
        defaults.getTexture().value_or(DefaultAppearance::Texture{});
    const std::string image{texture.resourceName};
    EXPECT_EQ(image, "/datafiles/textures/spiral-wound-alpha.png");
    body.setAppearance(Appearance{defaults.getPaint(), defaults.getShine(),
                                  Decal{texture.offset, texture.center, texture.scale,
                                        texture.rotation, image, texture.edgeMode}});
    EXPECT_EQ(design->findDecalImage(image), nullptr);

    const InMemoryPreferences            preferences;
    GeneralRocketSaver                   saver(preferences);
    const Result<std::vector<std::byte>> bytes =
        saver.saveToBytes(*design, design->getDefaultStorageOptions());
    ASSERT_FALSE(bytes.has_value());
    EXPECT_EQ(bytes.error().code, QtRocket::ErrorCode::NOT_FOUND);
    EXPECT_EQ(bytes.error().message, QtRocket::decalNotFound(image).error().message);
}

}  // namespace
