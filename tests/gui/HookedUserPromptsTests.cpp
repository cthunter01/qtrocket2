#include "HookedUserPrompts.h"

#include <cstddef>
#include <optional>
#include <vector>

#include <QColor>
#include <QString>
#include <QStringList>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/UserPrompts.h"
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

}  // namespace

}  // namespace QtRocket::Gui::Test
