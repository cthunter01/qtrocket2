#include "HookedUserPrompts.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include <QColor>
#include <QString>
#include <QStringList>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"

// The prompts that run a test's hook before the next message they show, once; the questions go
// to their scripted prompts.

namespace QtRocket::Gui::Test
{

namespace
{

using HookedUserPromptsTest = GuiTest;
using Kind                  = ScriptedUserPrompts::Kind;

/// The test's hook: counts its calls and how many prompts were recorded at the first.
struct CountingHook
{
    const HookedUserPrompts* prompts;
    int*                     calls;
    std::size_t*             recorded;

    void operator()() const
    {
        ++*calls;
        *recorded = prompts->scripted().prompts().size();
    }
};

/// The kinds of what @p prompts recorded, in order.
[[nodiscard]] std::vector<Kind> recordedKinds(const ScriptedUserPrompts& prompts)
{
    std::vector<Kind> kinds;
    kinds.reserve(prompts.prompts().size());
    for (const ScriptedUserPrompts::Prompt& prompt : prompts.prompts())
    {
        kinds.push_back(prompt.kind);
    }
    return kinds;
}

TEST_F(HookedUserPromptsTest, RunsTheHookOnceBeforeTheNextMessage)
{
    HookedUserPrompts prompts;
    int               hooked   = 0;
    std::size_t       recorded = 0;
    prompts.beforeNextMessage(
        CountingHook{.prompts = &prompts, .calls = &hooked, .recorded = &recorded});
    prompts.scripted().answerIgnition(std::nullopt);
    EXPECT_FALSE(
        prompts.askIgnition(nullptr, {.configurationName = QStringLiteral("A"), .initial = {}})
            .has_value());
    EXPECT_EQ(hooked, 0);
    const std::vector<UserPrompts::DatabaseProblem> problems{
        {.database = UserPrompts::DatabaseKind::COMPONENT_PRESETS,
         .file     = "a.orc",
         .message  = QStringLiteral("broken")}};
    prompts.showDatabaseProblems(nullptr, problems);
    EXPECT_EQ(hooked, 1);
    // Before the message: only the question before it was recorded.
    EXPECT_EQ(recorded, 1U);
    prompts.showMessage(nullptr, {.severity = UserPrompts::Severity::INFORMATION,
                                  .title    = QStringLiteral("Save as default"),
                                  .lines    = {QStringLiteral("only new configurations")}});
    EXPECT_EQ(hooked, 1);
    ASSERT_EQ(prompts.scripted().prompts().size(), 3U);
    EXPECT_EQ(prompts.scripted().prompts().at(1).kind, Kind::DATABASE_PROBLEMS);
    EXPECT_EQ(prompts.scripted().prompts().at(2).kind, Kind::MESSAGE);
}

TEST_F(HookedUserPromptsTest, AsksTheMilestoneFourQuestionsWithoutTheHook)
{
    HookedUserPrompts prompts;
    int               hooked   = 0;
    std::size_t       recorded = 0;
    prompts.beforeNextMessage(
        CountingHook{.prompts = &prompts, .calls = &hooked, .recorded = &recorded});
    prompts.scripted().answerDeleteSimulations({.confirmed = false, .doNotAskAgain = true});
    prompts.scripted().answerRunSimulations({.cancelled = true, .allSuccessful = false});
    prompts.scripted().answerWindCsvImportSettings(std::nullopt);
    prompts.scripted().answerColor(std::nullopt);
    EXPECT_TRUE(prompts.askDeleteSimulations(nullptr, 1).doNotAskAgain);
    EXPECT_TRUE(prompts.runSimulations(nullptr, {}).cancelled);
    EXPECT_FALSE(prompts.askWindCsvImportSettings(nullptr, {}).has_value());
    EXPECT_FALSE(prompts.askColor(nullptr, QColor(), QString()).has_value());
    EXPECT_EQ(hooked, 0);
    ASSERT_EQ(prompts.scripted().prompts().size(), 4U);
    EXPECT_EQ(prompts.scripted().prompts().at(1).kind, Kind::RUN_SIMULATIONS);
    EXPECT_EQ(prompts.scripted().prompts().at(3).kind, Kind::COLOR);
}

TEST_F(HookedUserPromptsTest, AsksTheMilestoneFiveQuestionsWithoutTheHook)
{
    HookedUserPrompts prompts;
    int               hooked   = 0;
    std::size_t       recorded = 0;
    prompts.beforeNextMessage(
        CountingHook{.prompts = &prompts, .calls = &hooked, .recorded = &recorded});
    ScriptedUserPrompts& scripted = prompts.scripted();
    scripted.answerScale(std::nullopt);
    scripted.answerCustomMaterial(std::nullopt);
    scripted.answerEditDecal(std::nullopt);
    scripted.answerTextureCreation(std::nullopt);
    scripted.answerExportDecals(std::nullopt);
    scripted.answerOverwriteAll(UserPrompts::OverwriteChoice::OVERWRITE);
    scripted.answerCaptureDestination(UserPrompts::CaptureDestination::SAVE_TO_FILE);
    scripted.answerOkCancel(true);

    EXPECT_FALSE(prompts.askScale(nullptr, {}).has_value());
    EXPECT_FALSE(prompts.askCustomMaterial(nullptr, {}).has_value());
    EXPECT_FALSE(prompts.askEditDecal(nullptr, {}).has_value());
    EXPECT_FALSE(prompts.askTextureCreation(nullptr, {}).has_value());
    EXPECT_FALSE(prompts.askExportDecals(nullptr, {}).has_value());
    EXPECT_EQ(prompts.askOverwriteAll(nullptr, QStringLiteral("a.png")),
              UserPrompts::OverwriteChoice::OVERWRITE);
    EXPECT_EQ(prompts.askCaptureDestination(nullptr),
              std::optional(UserPrompts::CaptureDestination::SAVE_TO_FILE));
    EXPECT_TRUE(prompts.askOkCancel(nullptr, {}));
    EXPECT_EQ(hooked, 0);
    EXPECT_EQ(recordedKinds(scripted),
              (std::vector<Kind>{Kind::SCALE, Kind::CUSTOM_MATERIAL, Kind::EDIT_DECAL,
                                 Kind::TEXTURE_CREATION, Kind::EXPORT_DECALS, Kind::OVERWRITE_ALL,
                                 Kind::CAPTURE_DESTINATION, Kind::OK_CANCEL}));
}

TEST_F(HookedUserPromptsTest, AsksTheMilestoneEightQuestionWithoutTheHook)
{
    HookedUserPrompts prompts;
    int               hooked   = 0;
    std::size_t       recorded = 0;
    prompts.beforeNextMessage(
        CountingHook{.prompts = &prompts, .calls = &hooked, .recorded = &recorded});
    ScriptedUserPrompts&                      scripted = prompts.scripted();
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const InMemoryPreferences preferences;
    const Uuid                rocket = document->getRocket().getId();
    const SvgExportOptions    options{Color{0, 0, 0}, 0.1, false, Color{128, 128, 128}, 2.0, true,
                                      Color{0, 0, 0}, 0.01};
    const UserPrompts::SvgExportOptionsRequest request{.document         = document.get(),
                                                       .preferences      = &preferences,
                                                       .offered          = {rocket},
                                                       .initialSelection = {},
                                                       .options          = options};
    const UserPrompts::SvgExportChoice         choice{.options = options.withPartSpacing(0.025),
                                                      .componentIds = {rocket}};
    scripted.answerSvgExportOptions(choice);
    scripted.answerSvgExportOptions(std::nullopt);

    EXPECT_EQ(prompts.askSvgExportOptions(nullptr, request), std::optional(choice));
    EXPECT_FALSE(prompts.askSvgExportOptions(nullptr, request).has_value());
    EXPECT_EQ(hooked, 0);
    EXPECT_EQ(recordedKinds(scripted),
              (std::vector<Kind>{Kind::SVG_EXPORT_OPTIONS, Kind::SVG_EXPORT_OPTIONS}));
    ASSERT_EQ(scripted.svgExportOptionsQuestions().size(), 2U);
    EXPECT_EQ(scripted.svgExportOptionsQuestions().front().offered, std::vector<Uuid>{rocket});
}

TEST_F(HookedUserPromptsTest, AsksTheRockSimExportsWarningWithoutTheHook)
{
    HookedUserPrompts prompts;
    int               hooked   = 0;
    std::size_t       recorded = 0;
    prompts.beforeNextMessage(
        CountingHook{.prompts = &prompts, .calls = &hooked, .recorded = &recorded});
    prompts.scripted().answerRockSimExport(true, true);
    EXPECT_EQ(prompts.askRockSimExport(nullptr),
              (UserPrompts::RockSimExportAnswer{.exportDesign = true, .doNotAskAgain = true}));
    EXPECT_EQ(hooked, 0);
    EXPECT_EQ(recordedKinds(prompts.scripted()), std::vector<Kind>{Kind::ROCKSIM_EXPORT});
}

TEST_F(HookedUserPromptsTest, AsksForTheMonteCarloRunsWithoutTheHook)
{
    HookedUserPrompts prompts;
    int               hooked   = 0;
    std::size_t       recorded = 0;
    prompts.beforeNextMessage(
        CountingHook{.prompts = &prompts, .calls = &hooked, .recorded = &recorded});
    prompts.scripted().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::RUN);
    const UserPrompts::MonteCarloRunsRequest request{.simulations   = {QStringLiteral("One")},
                                                     .dispersedRuns = 500};
    EXPECT_EQ(prompts.askMonteCarloRuns(nullptr, request), UserPrompts::MonteCarloRunsChoice::RUN);
    EXPECT_EQ(hooked, 0);
    EXPECT_EQ(recordedKinds(prompts.scripted()), std::vector<Kind>{Kind::MONTE_CARLO_RUNS});
    EXPECT_EQ(prompts.scripted().monteCarloRunsRequests(), std::vector{request});
}

}  // namespace

}  // namespace QtRocket::Gui::Test
