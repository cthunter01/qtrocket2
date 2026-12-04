// The driver of the scenario of the Design tab (DesignTabScenario, with its questions
// DesignTabPrompts) on short scenarios of its own: an edit of the Appearance tab and its colour
// chooser recorded as OpenRocket's tool records them; a step the GUI does not allow (a disabled
// field, an item or a value a field shows already, a disabled button) and an answer no dialog
// takes end the run with a failure that names the step, as OpenRocket's tool refuses them
// (tools/openrocket-gui-reference, DesignTab.java, AppearanceSteps.java, DesignQuestions.java);
// a question without a queued answer goes to the script and is counted (which fails the step).
// DesignTabExitGolden runs the scenario of tests/data/goldens/gui/design-tab-edits/.

#include "exit/DesignTabScenario.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QObject>
#include <QPushButton>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/dialogs/ScaleDialog.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/Error.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "exit/DesignTabPrompts.h"
#include "goldens/GoldenGuiReference.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::DesignTabScenario;
using Gui::Test::ScriptedUserPrompts;
using QtRocket::Test::GuiDesignTabState;
using QtRocket::Test::GuiQuestion;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiScenario;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiStepRecord;

/// A scenario of version 4 that opens the simulations reference's design (no decal image, no
/// custom material) and does @p steps (JSON text of the array's elements).
[[nodiscard]] Result<GuiScenario> designTabTestScenario(std::string_view steps)
{
    return QtRocket::Test::parseGuiScenario(
        std::string(R"({"schema": "gui-scenario", "schemaVersion": 4, "title": "t", "steps": [)") +
        R"({"step": "open", "file": "tests/data/goldens/gui/simulations/rocket.ork"})" +
        (steps.empty() ? std::string() : ", " + std::string(steps)) + "]}");
}

/// The steps that open the body tube's configuration dialog.
constexpr std::string_view kEditBodyTube =
    R"({"step": "select", "paths": [["Sustainer", "Body Tube"]]}, {"step": "edit"}, )";

/// The Design tab's state of @p record, or an empty one.
[[nodiscard]] GuiDesignTabState designStateOf(const GuiStepRecord& record)
{
    return record.designTab.value_or(GuiDesignTabState{});
}

/// The kinds of @p prompts by name.
[[nodiscard]] std::vector<std::string_view> promptKindsOf(
    const std::vector<ScriptedUserPrompts::Prompt>& prompts)
{
    std::vector<std::string_view> kinds;
    kinds.reserve(prompts.size());
    for (const ScriptedUserPrompts::Prompt& prompt : prompts)
    {
        kinds.push_back(ScriptedUserPrompts::kindName(prompt.kind));
    }
    return kinds;
}

/// The fixture: the configuration dialog's state forgotten before and after, the application's
/// clipboard left empty; a scenario's application in a directory of the test's own.
class DesignTabScenarioTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        ComponentConfigDialog::forgetPreviousDialogs();
    }

    void TearDown() override
    {
        m_application = nullptr;
        OpenRocketClipboard::instance().clear();
        ComponentConfigDialog::forgetPreviousDialogs();
        GuiTest::TearDown();
    }

    /// The application (started once).
    [[nodiscard]] DesignTabScenario& application()
    {
        if (m_application == nullptr)
        {
            m_application = std::make_unique<DesignTabScenario>(m_directory.path());
        }
        return *m_application;
    }

    /// The run of the scenario of @p steps (designTabTestScenario()) in the application, the
    /// records of its steps in m_records: the failure, or "".
    [[nodiscard]] std::string runSteps(std::string_view steps)
    {
        const Result<GuiScenario> scenario = designTabTestScenario(steps);
        if (!scenario)
        {
            return "the scenario does not parse: " + scenario.error().toString();
        }
        return application().run(*scenario,
                                 [this](const GuiScenarioStep&, const GuiStepRecord& record) {
                                     m_records.push_back(record);
                                 });
    }

    /// The failure of the scenario of @p steps in an application of its own (the one of the test
    /// replaced).
    [[nodiscard]] std::string failureOf(std::string_view steps)
    {
        m_application = nullptr;
        m_records.clear();
        return runSteps(steps);
    }

    std::vector<GuiStepRecord> m_records;

private:
    QtRocket::Test::TempDir            m_directory;
    std::unique_ptr<DesignTabScenario> m_application;
};

TEST_F(DesignTabScenarioTest, AnAppearanceEditAndItsColourChooserAreRecordedAsTheyShowed)
{
    // "Use default appearance" of the outside unticked gives the body tube OpenRocket's empty
    // appearance (paint 187,187,187, shine 0.3), which the colour chooser starts with; the
    // chooser is the script's, answered with the step's colour.
    EXPECT_EQ(runSteps(std::string(kEditBodyTube) +
                       R"({"step": "appearance", "edit": {"field": "materialDefault", )"
                       R"("side": "outside", "checked": false}}, )"
                       R"({"step": "appearance", "edit": {"field": "colorButton", )"
                       R"("side": "outside", "color": {"rgb": [40, 90, 200], "button": "ok"}}}, )"
                       R"({"step": "ok"})"),
              "");
    ASSERT_EQ(m_records.size(), 6U);
    EXPECT_TRUE(m_records[3].questions.empty());
    ASSERT_EQ(m_records[4].questions.size(), 1U);
    const GuiQuestion& question = m_records[4].questions.front();
    EXPECT_EQ(question.kind, GuiQuestionKind::COLOR);
    EXPECT_EQ(question.title, "Select color");
    EXPECT_EQ(question.colorShown, (std::vector<int>{187, 187, 187, 255}));
    EXPECT_EQ(question.colorAnswered, (std::vector<int>{40, 90, 200, 255}));
    ASSERT_TRUE(m_records[4].tree.has_value());
    const std::string tree = m_records[4].tree.value_or(std::vector<std::string>{}).at(3);
    EXPECT_NE(tree.find("app=[paint=40,90,200,255 shine=0.3 opacity=false]"), std::string::npos)
        << tree;
    // Every record holds the Design tab's state: nothing of it changed, the item of Save decal
    // images is disabled without a decal image, and no file was exported.
    for (const GuiStepRecord& record : m_records)
    {
        EXPECT_EQ(designStateOf(record), GuiDesignTabState{}) << record.index;
    }
    EXPECT_EQ(promptKindsOf(application().prompts().prompts()),
              (std::vector<std::string_view>{"OPEN_FILES", "COLOR"}));
}

TEST_F(DesignTabScenarioTest, AStepTheGuiRefusesEndsTheRunWithItsName)
{
    // The 3D fields are disabled while "Use default appearance" is ticked.
    EXPECT_EQ(failureOf(std::string(kEditBodyTube) +
                        R"({"step": "appearance", "edit": {"field": "colorButton", )"
                        R"("side": "outside", "color": {"rgb": [1, 2, 3], "button": "ok"}}}, )"
                        R"({"step": "ok"})"),
              "step 3 (appearance): the field colorButton is not shown, or disabled");
    // Unticking "Use default style" gives the body tube the solid line style of its class.
    EXPECT_EQ(failureOf(std::string(kEditBodyTube) +
                        R"({"step": "appearance", "edit": {"field": "colorDefault", )"
                        R"("checked": false}}, )"
                        R"({"step": "appearance", "edit": {"field": "LineStyle", )"
                        R"("item": "SOLID"}}, {"step": "ok"})"),
              "step 4 (appearance): the combo box LineStyle shows that item already");
    EXPECT_EQ(m_records.size(), 4U);
    // OpenRocket's empty appearance has a shine of 30 %.
    EXPECT_EQ(failureOf(std::string(kEditBodyTube) +
                        R"({"step": "appearance", "edit": {"field": "materialDefault", )"
                        R"("side": "outside", "checked": false}}, )"
                        R"({"step": "appearance", "edit": {"field": "Shine", )"
                        R"("side": "outside", "text": "30", "unit": "%"}}, {"step": "ok"})"),
              "step 4 (appearance): the field Shine shows that value already");
    // Revert all is disabled without a user-defined material.
    EXPECT_EQ(failureOf(R"({"step": "materials", "answer": {"actions": [)"
                        R"({"revertAll": {"button": "yes"}}], "button": "ok"}})"),
              "step 1 (materials): action 0 of the Materials page: the button Revert all is "
              "disabled");
}

TEST_F(DesignTabScenarioTest, AnAnswerNoDialogTakesEndsTheRun)
{
    // A user-defined material no component uses is deleted without the in-use message.
    EXPECT_EQ(failureOf(R"({"step": "materials", "answer": {"actions": [)"
                        R"({"new": {"name": "Unused", "density": {"text": "1", )"
                        R"("unit": "g/cm)"
                        "\u00b3"
                        R"("}, "button": "ok"}}, )"
                        R"({"select": {"material": "Unused", "type": "BULK"}}, )"
                        R"({"delete": {"message": {"button": "ok"}}}], "button": "ok"}})"),
              "step 1 (materials): action 2 of the Materials page: no dialog took the answer to "
              "the material in use message");
    // The failed step is not recorded.
    EXPECT_EQ(m_records.size(), 1U);
}

TEST_F(DesignTabScenarioTest, AQuestionWithoutAQueuedAnswerGoesToTheScriptAndIsCounted)
{
    // DesignTabPrompts: the scale dialog asked while no answer is queued goes to the script and is
    // counted (DesignTabScenario then fails the step: the question came without an answer of the
    // step); with an answer queued QtRocket's own dialog shows, which the answer closes.
    ScriptedUserPrompts             script;
    Gui::Test::DesignTabPrompts     prompts(script);
    QWidget                         parent;
    const UserPrompts::ScaleRequest request{.scopes           = {UserPrompts::ScaleScope::ROCKET},
                                            .initialScope     = UserPrompts::ScaleScope::ROCKET,
                                            .initialSize      = 0.1,
                                            .scaleMassEnabled = false};
    script.answerScale(std::nullopt);
    EXPECT_FALSE(prompts.askScale(&parent, request).has_value());
    EXPECT_EQ(prompts.unansweredDesignQuestions(), 1U);
    std::string shown;
    prompts.queueDesignAnswer("the scale dialog's Cancel", [&shown](QWidget& dialog) {
        shown = QtStrings::toUtf8(dialog.windowTitle());
        if (const auto* const scale = qobject_cast<const ScaleDialog*>(&dialog); scale != nullptr)
        {
            scale->cancelButton().click();
        }
        else
        {
            ADD_FAILURE() << "another dialog than the scale dialog";
        }
    });
    EXPECT_FALSE(prompts.askScale(&parent, request).has_value());
    EXPECT_EQ(shown, "Scale design");
    EXPECT_EQ(prompts.unansweredDesignQuestions(), 1U);
    EXPECT_EQ(prompts.takeUnusedDesignAnswers(), std::vector<std::string>{});
    EXPECT_EQ(promptKindsOf(script.prompts()), std::vector<std::string_view>{"SCALE"});
}

}  // namespace

}  // namespace QtRocket::Gui
