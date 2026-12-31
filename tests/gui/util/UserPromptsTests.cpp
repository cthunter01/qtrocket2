#include "QtRocket/gui/util/UserPrompts.h"

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/SystemInformation.h"
#include "ScriptedUserPrompts.h"

// What the interface of the questions does itself: the facts for the bug report of an internal
// error. The questions are its implementations'.

namespace QtRocket::Gui
{

namespace
{

using UserPromptsTest = Test::GuiTest;

/// Numbers the facts it gives.
struct NumberedInformation
{
    int*                            calls;
    [[nodiscard]] SystemInformation operator()() const
    {
        SystemInformation information;
        information.version = QString::number(++*calls);
        return information;
    }
};

TEST_F(UserPromptsTest, TheFactsAreGatheredWhenTheyAreAskedFor)
{
    Gui::Test::ScriptedUserPrompts prompts;
    int                            calls = 0;
    prompts.setSystemInformationSource(NumberedInformation{.calls = &calls});
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(prompts.systemInformation().version, QStringLiteral("1"));
    EXPECT_EQ(prompts.systemInformation().version, QStringLiteral("2"));
}

TEST_F(UserPromptsTest, WithoutServicesTheProgramKnowsItsVersionAndTheSystem)
{
    // An error of the start (StartupGuard).
    const Gui::Test::ScriptedUserPrompts prompts;
    const SystemInformation              information = prompts.systemInformation();
    EXPECT_EQ(information.version, BuildInfo::applicationVersion());
    EXPECT_FALSE(information.operatingSystem.isEmpty());
    EXPECT_FALSE(information.theme.has_value());
}

}  // namespace

}  // namespace QtRocket::Gui
