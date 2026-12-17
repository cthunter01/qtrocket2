// OptimizationText: the texts of the rocket optimizer's modifiers and parameters, which the core
// keeps in English with their keys of OpenRocket's messages.properties (O2's "TEXT KEYS FOR RUN 3's
// util/OptimizationText"). The table must hold every key the core's modifiers and parameters can
// name, with the core's English text (the tests run without a translator, so a tr() gives its
// source text), and no other.

#include "QtRocket/gui/util/OptimizationText.h"

#include <array>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/optimization/ComponentModifier.h"
#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/optimization/DefaultOptimizableParameterService.h"
#include "QtRocket/optimization/FlightConfigurationModifier.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/SimulationModifierDefinitions.h"
#include "QtRocket/optimization/StabilityParameter.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Uuid.h"
#include "unit/DefaultUnitsGuard.h"

namespace QtRocket::Gui
{

namespace
{

using OptimizationTextTest = Gui::Test::GuiTest;

namespace Definitions = SimulationModifierDefinitions;

/// The texts of every modifier the core can make: the definitions of every kind
/// (SimulationModifierDefinitions::forKind()), the conditional ones (the shape parameter of both
/// kinds that have one) and the three flight configuration modifiers.
[[nodiscard]] std::vector<SimulationModifier::Texts> coreModifierTexts()
{
    std::vector<SimulationModifier::Texts> texts;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        for (const ComponentModifierDefinition& definition : Definitions::forKind(kind))
        {
            texts.push_back(definition.texts);
        }
    }
    const std::array conditional{
        Definitions::overrideMass(ComponentKind::BODY_TUBE),
        Definitions::overrideCg(ComponentKind::BODY_TUBE),
        Definitions::motorOverhang(ComponentKind::INNER_TUBE),
        Definitions::internalComponentPosition(ComponentKind::INNER_TUBE),
        Definitions::finSetPosition(ComponentKind::TRAPEZOID_FIN_SET),
        Definitions::launchLugPosition(ComponentKind::LAUNCH_LUG),
        Definitions::shapeParameter(ComponentKind::NOSE_CONE),
        Definitions::shapeParameter(ComponentKind::TRANSITION),
    };
    for (const ComponentModifierDefinition& definition : conditional)
    {
        texts.push_back(definition.texts);
    }
    using Parameter = FlightConfigurationModifier::Parameter;
    const std::array<std::pair<Parameter, ComponentKind>, 3> flight{
        std::pair{Parameter::IGNITION_DELAY, ComponentKind::INNER_TUBE},
        std::pair{Parameter::DEPLOYMENT_DELAY, ComponentKind::PARACHUTE},
        std::pair{Parameter::DEPLOYMENT_ALTITUDE, ComponentKind::STREAMER},
    };
    for (const auto& [parameter, kind] : flight)
    {
        const FlightConfigurationModifier modifier(parameter, kind, Uuid::random());
        texts.push_back(SimulationModifier::Texts{.nameKey        = modifier.getNameKey(),
                                                  .name           = modifier.getName(),
                                                  .descriptionKey = modifier.getDescriptionKey(),
                                                  .description    = modifier.getDescription()});
    }
    return texts;
}

/// Whether the table gives @p english for @p key.
[[nodiscard]] testing::AssertionResult showsTheEnglishText(const std::string& key,
                                                           const std::string& english)
{
    if (!OptimizationText::hasText(key))
    {
        return testing::AssertionFailure() << "no text for " << key;
    }
    const QString shown = OptimizationText::text(key, "<not the table's>");
    if (shown != QtStrings::fromUtf8(english))
    {
        return testing::AssertionFailure()
               << key << " shows '" << QtStrings::toUtf8(shown) << "', not '" << english << "'";
    }
    return testing::AssertionSuccess();
}

/// Whether the table gives every text of @p texts as the core has it in English.
[[nodiscard]] testing::AssertionResult showsEveryText(
    const std::vector<SimulationModifier::Texts>& texts)
{
    for (const SimulationModifier::Texts& text : texts)
    {
        const testing::AssertionResult name = showsTheEnglishText(text.nameKey, text.name);
        if (!name)
        {
            return testing::AssertionFailure() << name.message();
        }
        const testing::AssertionResult description =
            showsTheEnglishText(text.descriptionKey, text.description);
        if (!description)
        {
            return testing::AssertionFailure() << description.message();
        }
        if (text.descriptionKey != text.nameKey + ".desc")
        {
            return testing::AssertionFailure() << text.descriptionKey << " is no description key";
        }
    }
    return testing::AssertionSuccess();
}

/// The keys of the table.
[[nodiscard]] std::vector<std::string> tableKeys()
{
    std::vector<std::string> keys;
    for (const OptimizationText::Entry& entry : OptimizationText::entries())
    {
        keys.emplace_back(entry.key);
    }
    return keys;
}

/// The keys the core can name: every modifier's name and description key and every parameter's
/// name key.
[[nodiscard]] std::set<std::string> coreKeys()
{
    std::set<std::string> keys;
    for (const SimulationModifier::Texts& text : coreModifierTexts())
    {
        keys.insert(text.nameKey);
        keys.insert(text.descriptionKey);
    }
    for (const std::shared_ptr<const OptimizableParameter>& parameter :
         DefaultOptimizableParameterService::getParameters(0.3))
    {
        keys.emplace(parameter->getNameKey());
    }
    return keys;
}

/// The names the services' parameters show, in the services' order; a test failure for one that
/// is not the core's English name (the tests have no translator).
[[nodiscard]] std::vector<QString> shownParameterNames()
{
    std::vector<QString> names;
    for (const std::shared_ptr<const OptimizableParameter>& parameter :
         DefaultOptimizableParameterService::getParameters(0.3))
    {
        names.push_back(OptimizationText::parameterName(*parameter));
        if (names.back() != QtStrings::fromUtf8(parameter->getName()))
        {
            ADD_FAILURE() << parameter->getName() << " shows " << QtStrings::toUtf8(names.back());
        }
    }
    return names;
}

}  // namespace

TEST_F(OptimizationTextTest, EveryModifierOfTheCoreShowsItsNameAndDescription)
{
    const std::vector<SimulationModifier::Texts> texts = coreModifierTexts();
    // 29 rows of the table by kind (three of them the fin sets' cant angle), 8 conditional, 3 of
    // the flight configuration.
    EXPECT_EQ(texts.size(), 40U);
    EXPECT_TRUE(showsEveryText(texts));
}

TEST_F(OptimizationTextTest, TheTableHoldsTheKeysOfTheCoreOnceEachAndNoOther)
{
    // 38 modifier keys of messages.properties (some kinds share one: the fin sets' cant angle and
    // position), each with its description, and the 8 parameter names.
    const std::vector<std::string> keys = tableKeys();
    EXPECT_EQ(keys.size(), 84U);
    const std::set<std::string> unique(keys.begin(), keys.end());
    EXPECT_EQ(unique.size(), keys.size());
    EXPECT_EQ(unique, coreKeys());
    // messages.properties' order: the first and the last of each block.
    ASSERT_FALSE(keys.empty());
    EXPECT_EQ(keys.front(), "optimization.modifier.nosecone.length");
    EXPECT_EQ(keys.at(75), "optimization.modifier.motormount.delay.desc");
    EXPECT_EQ(keys.at(76), "MaximumAltitudeParameter.name");
    EXPECT_EQ(keys.back(), "DeploymentVelocityParameter.name");
}

TEST_F(OptimizationTextTest, AModifierShowsTheTextsOfItsKeys)
{
    const ComponentModifier length(Definitions::forKind(ComponentKind::NOSE_CONE)[0],
                                   Uuid::random());
    EXPECT_EQ(OptimizationText::modifierName(length), QStringLiteral("Length"));
    EXPECT_EQ(OptimizationText::modifierDescription(length),
              QStringLiteral("Optimize the nose cone length."));
    const ComponentModifier cd(Definitions::forKind(ComponentKind::PARACHUTE)[1], Uuid::random());
    EXPECT_EQ(OptimizationText::modifierName(cd), QStringLiteral("Drag coefficient"));
    // OpenRocket's text verbatim, its two spaces included.
    EXPECT_EQ(OptimizationText::modifierDescription(cd),
              QStringLiteral("Optimize the drag coefficient of the parachute.  Typical parachutes "
                             "have a drag coefficient of about 0.8."));
}

TEST_F(OptimizationTextTest, AParameterShowsTheTextOfItsKeyFollowedByItsSuffix)
{
    // The services' parameters with the default units, as OpenRocket names them.
    EXPECT_EQ(shownParameterNames(),
              (std::vector<QString>{
                  QStringLiteral("Apogee altitude"), QStringLiteral("Maximum velocity"),
                  QStringLiteral("Maximum acceleration"), QStringLiteral("Stability (cal)"),
                  QStringLiteral("Stability (cm)"), QStringLiteral("Ground hit speed"),
                  QStringLiteral("Landing distance"), QStringLiteral("Total flight time"),
                  QStringLiteral("Velocity at parachute deployment")}));

    // The stability's unit is the default one when the name is asked for.
    const QtRocket::Test::DefaultUnitsGuard units;
    ASSERT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit("mm"));
    EXPECT_EQ(OptimizationText::parameterName(StabilityParameter(true, 0.3)),
              QStringLiteral("Stability (mm)"));
    EXPECT_EQ(OptimizationText::parameterName(StabilityParameter(false, 0.3)),
              QStringLiteral("Stability (cal)"));
}

TEST_F(OptimizationTextTest, AKeyTheTableDoesNotHoldShowsItsEnglishTextAsItIs)
{
    EXPECT_FALSE(OptimizationText::hasText("optimization.modifier.nosecone.colour"));
    EXPECT_FALSE(OptimizationText::hasText(""));
    EXPECT_EQ(OptimizationText::text("optimization.modifier.nosecone.colour", "Colour <b>x</b>"),
              QStringLiteral("Colour <b>x</b>"));
    EXPECT_TRUE(OptimizationText::hasText("StabilityParameter.name"));
    EXPECT_EQ(OptimizationText::text("StabilityParameter.name", "Something else"),
              QStringLiteral("Stability"));
}

}  // namespace QtRocket::Gui
