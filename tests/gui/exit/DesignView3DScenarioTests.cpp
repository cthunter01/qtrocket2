// The driver of the scenario of the design view's 3D view (DesignView3DScenario) on short
// scenarios of its own: its steps recorded as OpenRocket's tool records them (the design view's
// view, ribbon, 3D view's size and camera, the selection a click on the 3D view leaves, the
// configuration dialog of a double click, the Graphics page's question and the view combo box of
// a new window); a step the GUI does not allow or the tool refuses (tools/openrocket-gui-reference,
// DesignView3D.java, DesignTab.java: a view or a state shown already, a component no point of the
// 3D view picks, a key held for a click on nothing or a double click, Escape with the pan mode
// off, Preferences' Cancel, OpenRocket bug 123, a drag sensitivity outside 0.05 to 5, bug 124)
// ends the run with a failure that names the step, also where the reader of the scenario refuses
// it already (the steps made by hand here). DesignView3DExitGolden runs the scenario of
// tests/data/goldens/gui/design-view-3d/.

#include "exit/DesignView3DScenario.h"

#include <array>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QSize>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/util/Error.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "goldens/GoldenGuiReference.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::DesignView3DScenario;
using QtRocket::Test::GuiClick3D;
using QtRocket::Test::GuiComponentPath;
using QtRocket::Test::GuiDesignViewState;
using QtRocket::Test::GuiGraphicsAnswer;
using QtRocket::Test::GuiGraphicsEdit;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiScenario;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiStepKind;
using QtRocket::Test::GuiStepRecord;

/// The size the tests give the figure holder (the figure3d pins' window).
constexpr QSize kTestCanvas{800, 400};

/// A scenario of version 5 that opens the design-tab-edits reference's design and does @p steps
/// (JSON text of the array's elements).
[[nodiscard]] Result<GuiScenario> designView3DTestScenario(std::string_view steps)
{
    return QtRocket::Test::parseGuiScenario(
        std::string(R"({"schema": "gui-scenario", "schemaVersion": 5, "title": "t", "steps": [)") +
        R"({"step": "open", "file": "tests/data/goldens/gui/design-tab-edits/rocket.ork"})" +
        (steps.empty() ? std::string() : ", " + std::string(steps)) + "]}");
}

/// The component path of @p names, each the first child of its name.
[[nodiscard]] GuiComponentPath componentPath(std::initializer_list<std::string_view> names)
{
    GuiComponentPath path;
    for (const std::string_view name : names)
    {
        path.push_back({.name = std::string(name), .occurrence = 1});
    }
    return path;
}

/// A step of the kind @p kind made by hand, numbered @p index (the reader refuses some of them).
[[nodiscard]] GuiScenarioStep handStep(std::size_t index, GuiStepKind kind)
{
    GuiScenarioStep step;
    step.index = index;
    step.kind  = kind;
    return step;
}

/// A click on the 3D view at @p path (nothing for nullopt) made by hand.
[[nodiscard]] GuiScenarioStep clickStep(std::size_t index, std::optional<GuiComponentPath> path,
                                        std::string with = {}, bool doubleClick = false)
{
    GuiScenarioStep step = handStep(index, GuiStepKind::CLICK_3D);
    step.click3D         = GuiClick3D{.path         = std::move(path),
                                      .with         = std::move(with),
                                      .doubleClick  = doubleClick,
                                      .dialogButton = doubleClick ? "ok" : ""};
    return step;
}

/// The Graphics page's answer of @p edit made by hand, closed with @p button.
[[nodiscard]] GuiScenarioStep graphicsStep(std::size_t index, GuiGraphicsEdit edit,
                                           std::string button = "ok")
{
    GuiScenarioStep step = handStep(index, GuiStepKind::GRAPHICS);
    step.graphics = GuiGraphicsAnswer{.edits = {std::move(edit)}, .button = std::move(button)};
    return step;
}

/// The design view of @p record, or an empty one.
[[nodiscard]] GuiDesignViewState designViewOf(const GuiStepRecord& record)
{
    return record.designView.value_or(GuiDesignViewState{});
}

/// The fixture: the configuration dialog's state forgotten before and after, the application's
/// clipboard left empty; a scenario's application in a directory of the test's own.
class DesignView3DScenarioTest : public Gui::Test::GuiTest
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
    [[nodiscard]] DesignView3DScenario& application()
    {
        if (m_application == nullptr)
        {
            m_application = std::make_unique<DesignView3DScenario>(m_directory.path(), kTestCanvas);
        }
        return *m_application;
    }

    /// The run of the scenario of @p steps (designView3DTestScenario()) in the application, the
    /// records of its steps in m_records: the failure, or "".
    [[nodiscard]] std::string runSteps(std::string_view steps)
    {
        const Result<GuiScenario> scenario = designView3DTestScenario(steps);
        if (!scenario)
        {
            return "the scenario does not parse: " + scenario.error().toString();
        }
        return runScenario(*scenario);
    }

    /// The run of the step @p step alone in the application (whose window is open): the failure,
    /// or "".
    [[nodiscard]] std::string runStep(const GuiScenarioStep& step)
    {
        GuiScenario scenario;
        scenario.schemaVersion = 5;
        scenario.steps.push_back(step);
        return runScenario(scenario);
    }

    std::vector<GuiStepRecord> m_records;

private:
    [[nodiscard]] std::string runScenario(const GuiScenario& scenario)
    {
        return application().run(scenario,
                                 [this](const GuiScenarioStep&, const GuiStepRecord& record) {
                                     m_records.push_back(record);
                                 });
    }

    QtRocket::Test::TempDir               m_directory;
    std::unique_ptr<DesignView3DScenario> m_application;
};

TEST_F(DesignView3DScenarioTest, TheStepsOfTheDesignViewAreRecordedAsTheyShowed)
{
    ASSERT_EQ(
        runSteps(R"({"step": "selectView", "item": "3D Figure"}, )"
                 R"({"step": "click3D", "path": ["Sustainer", "Nose Cone"]}, )"
                 R"({"step": "click3D", "path": ["Sustainer", "Body Tube"], "with": "shift"}, )"
                 R"({"step": "zoomLevel", "item": "150%"}, )"
                 R"({"step": "key", "key": "F"}, )"
                 R"({"step": "panView", "checked": true}, )"
                 R"({"step": "key", "key": "Escape"}, )"
                 R"({"step": "click3D", "path": ["Sustainer", "Body Tube"], "double": true, )"
                 R"("answer": {"button": "ok"}}, )"
                 R"({"step": "graphics", "answer": {"edits": [)"
                 R"({"field": "enableGL", "checked": false}], "button": "ok"}}, )"
                 R"({"step": "newWindow"})"),
        "");
    ASSERT_EQ(m_records.size(), 11U);
    // The window opens on the side view, its figure holder of the size given; the camera is
    // recorded after the 3D view chosen, the zoom level and F only.
    EXPECT_EQ(designViewOf(m_records[0]).view, "Side view");
    EXPECT_EQ(designViewOf(m_records[0]).views,
              (std::vector<std::string>{"Top view", "Side view", "Back view", "__SEPARATOR__",
                                        "3D Figure", "3D Unfinished", "3D Finished"}));
    EXPECT_EQ(designViewOf(m_records[0]).canvas, (std::array<int, 2>{800, 400}));
    EXPECT_FALSE(designViewOf(m_records[0]).ribbon.panEnabled);
    const GuiDesignViewState shown = designViewOf(m_records[1]);
    EXPECT_EQ(shown.view, "3D Figure");
    EXPECT_EQ(shown.canvas, (std::array<int, 2>{800, 400}));
    EXPECT_TRUE(shown.ribbon.panEnabled);
    EXPECT_FALSE(shown.ribbon.calipersEnabled);
    ASSERT_TRUE(shown.camera.has_value());
    EXPECT_EQ(shown.camera.value_or(QtRocket::Test::GuiDesignViewCamera{}).viewport,
              (std::array<int, 4>{800, 400, 800, 400}));
    EXPECT_TRUE(shown.camera.value_or(QtRocket::Test::GuiDesignViewCamera{}).fitting);
    EXPECT_FALSE(designViewOf(m_records[2]).camera.has_value());
    // The clicks select as QtRocket's rules say (the order of the selection kept).
    EXPECT_EQ(m_records[2].selection,
              (std::vector<GuiComponentPath>{componentPath({"Sustainer", "Nose Cone"})}));
    EXPECT_EQ(m_records[3].selection,
              (std::vector<GuiComponentPath>{componentPath({"Sustainer", "Nose Cone"}),
                                             componentPath({"Sustainer", "Body Tube"})}));
    // 150 %, then F: fitted again.
    const GuiDesignViewState zoomed = designViewOf(m_records[4]);
    EXPECT_EQ(zoomed.ribbon.zoom, "150%");
    EXPECT_EQ(zoomed.camera.value_or(QtRocket::Test::GuiDesignViewCamera{}).zoomScale, 1.5);
    EXPECT_FALSE(zoomed.camera.value_or(QtRocket::Test::GuiDesignViewCamera{}).fitting);
    EXPECT_EQ(designViewOf(m_records[5]).ribbon.zoom, "100%(fit)");
    EXPECT_TRUE(
        designViewOf(m_records[5]).camera.value_or(QtRocket::Test::GuiDesignViewCamera{}).fitting);
    // The pan toggle, and Escape.
    EXPECT_TRUE(designViewOf(m_records[6]).ribbon.panSelected);
    EXPECT_FALSE(designViewOf(m_records[7]).ribbon.panSelected);
    // The double click selects the body tube alone and opens its dialog, which OK closed.
    EXPECT_EQ(m_records[8].selection,
              (std::vector<GuiComponentPath>{componentPath({"Sustainer", "Body Tube"})}));
    EXPECT_EQ(designViewOf(m_records[8]).doubleClickWindow,
              std::optional<std::string>("BodyTubeConfig"));
    EXPECT_EQ(designViewOf(m_records[8]).doubleClickComponent,
              std::optional<GuiComponentPath>(componentPath({"Sustainer", "Body Tube"})));
    EXPECT_FALSE(m_records[8].window.has_value());
    EXPECT_FALSE(designViewOf(m_records[9]).doubleClickWindow.has_value());
    // The Graphics page: "Enable 3D Graphics" off disables the rest of the group; the window
    // File > New made offers the 2D views alone.
    ASSERT_EQ(m_records[9].questions.size(), 1U);
    const QtRocket::Test::GuiQuestion& graphics = m_records[9].questions.front();
    EXPECT_EQ(graphics.kind, GuiQuestionKind::GRAPHICS);
    EXPECT_EQ(graphics.title, "Preferences");
    EXPECT_EQ(graphics.graphicsShown.boxes.size(), QtRocket::Test::kGuiGraphicsBoxes.size());
    EXPECT_EQ(graphics.graphicsShown.sensitivity, "1.0");
    EXPECT_TRUE(graphics.graphicsShown.qualityEnabled);
    EXPECT_FALSE(graphics.graphicsAnswered.qualityEnabled);
    EXPECT_EQ(designViewOf(m_records[9]).applicationPreferences.at("OpenGLIsEnabled"), "false");
    EXPECT_EQ(designViewOf(m_records[10]).newWindowViews,
              std::optional<std::vector<std::string>>(
                  std::vector<std::string>{"Top view", "Side view", "Back view"}));
    EXPECT_FALSE(designViewOf(m_records[9]).newWindowViews.has_value());
    // No step changed the design or its 3D settings; the script answered the file to open alone.
    EXPECT_TRUE(m_records.back().saved);
    EXPECT_TRUE(designViewOf(m_records.back()).documentPreferences.empty());
    EXPECT_EQ(application().prompts().prompts().size(), 1U);
}

TEST_F(DesignView3DScenarioTest, AStepTheGuiRefusesEndsTheRunWithItsName)
{
    // In the side view: a click, a zoom level and a key need a live 3D view; a view shown already.
    ASSERT_EQ(runSteps(""), "");
    EXPECT_EQ(runStep(clickStep(1, componentPath({"Sustainer", "Nose Cone"}))),
              "step 1 (click3D Sustainer/Nose Cone): the design view shows no live 3D view");
    GuiScenarioStep fit = handStep(2, GuiStepKind::ZOOM_TO_FIT);
    EXPECT_EQ(runStep(fit), "step 2 (zoomToFit): the design view shows no live 3D view");
    GuiScenarioStep side = handStep(3, GuiStepKind::SELECT_VIEW);
    side.item            = "Side view";
    EXPECT_EQ(runStep(side),
              "step 3 (selectView Side view): the view combo box shows Side view "
              "already");
    GuiScenarioStep figure = side;
    figure.item            = "3D Figure";
    ASSERT_EQ(runStep(figure), "");

    // A zoom level shown already, a component hidden inside another one, a click on nothing with
    // a key held (OpenRocket's Shift+click there stays pending), a double click with a key held.
    GuiScenarioStep fitted = handStep(4, GuiStepKind::ZOOM_LEVEL);
    fitted.item            = "100%(fit)";
    EXPECT_EQ(runStep(fitted),
              "step 4 (zoomLevel 100%(fit)): the zoom selector shows 100%(fit) already");
    EXPECT_EQ(runStep(clickStep(5, componentPath({"Sustainer", "Body Tube", "Inner Tube"}))),
              "step 5 (click3D Sustainer/Body Tube/Inner Tube): no point of the 3D view picks "
              "Sustainer/Body Tube/Inner Tube");
    EXPECT_EQ(runStep(clickStep(6, std::nullopt, "shift")),
              "step 6 (click3D nothing with shift): a click on nothing holds no key (OpenRocket's "
              "Shift+click on nothing stays pending, its Ctrl+click on nothing clears the "
              "selection)");
    EXPECT_EQ(runStep(clickStep(7, componentPath({"Sustainer", "Nose Cone"}), "ctrl", true)),
              "step 7 (click3D Sustainer/Nose Cone with ctrl double): a double click is made on a "
              "component without a key held");
    // Escape while the pan mode is off, the pan toggle in its state already, a key of none of
    // QtRocket's steps (OpenRocket's E: its PNG export, not ported).
    GuiScenarioStep escape = handStep(8, GuiStepKind::KEY);
    escape.key             = "Escape";
    EXPECT_EQ(runStep(escape), "step 8 (key Escape): Escape changes nothing: the pan mode is off");
    GuiScenarioStep pan = handStep(9, GuiStepKind::PAN_VIEW);
    EXPECT_EQ(runStep(pan), "step 9 (panView unchecked): the pan toggle is off already");
    GuiScenarioStep exportKey = handStep(10, GuiStepKind::KEY);
    exportKey.key             = "E";
    EXPECT_EQ(runStep(exportKey), "step 10 (key E): no key E of the 3D view");
    // Nothing of them changed the selection or the design.
    EXPECT_TRUE(m_records.size() >= 2U && m_records.back().selection.size() == 1U &&
                m_records.back().saved);
}

TEST_F(DesignView3DScenarioTest, TheGraphicsPageRefusesWhatTheToolRefuses)
{
    // Preferences' Cancel (OpenRocket bug 123), a box in its state already, a level of detail
    // shown already, a drag sensitivity shown already or outside 0.05 to 5 (bug 124: the spinner
    // refuses it).
    ASSERT_EQ(runSteps(""), "");
    EXPECT_EQ(runStep(graphicsStep(
                  1, GuiGraphicsEdit{.field = "enableGL", .checked = false, .item = {}, .text = {}},
                  "cancel")),
              "step 1 (graphics): the Preferences dialog is closed with ok (bug 123: OpenRocket's "
              "Cancel leaves the open 3D views with the discarded live settings)");
    EXPECT_EQ(
        runStep(graphicsStep(
            2, GuiGraphicsEdit{.field = "enableGL", .checked = true, .item = {}, .text = {}})),
        "step 2 (graphics): edit 0 of the Graphics page: the box enableGL is ticked already");
    EXPECT_EQ(runStep(graphicsStep(3, GuiGraphicsEdit{.field   = "renderQualityCombo",
                                                      .checked = false,
                                                      .item    = "HIGH",
                                                      .text    = {}})),
              "step 3 (graphics): edit 0 of the Graphics page: the combo box renderQualityCombo "
              "shows that item already");
    EXPECT_EQ(runStep(graphicsStep(4, GuiGraphicsEdit{.field   = "dragSensitivitySpinner",
                                                      .checked = false,
                                                      .item    = {},
                                                      .text    = "1"})),
              "step 4 (graphics): edit 0 of the Graphics page: the drag sensitivity shows 1 "
              "already");
    EXPECT_EQ(runStep(graphicsStep(5, GuiGraphicsEdit{.field   = "dragSensitivitySpinner",
                                                      .checked = false,
                                                      .item    = {},
                                                      .text    = "9"})),
              "step 5 (graphics): edit 0 of the Graphics page: the drag sensitivity takes 0.05 to "
              "5, not 9 (a stored value above 5 stops OpenRocket's Preferences from opening: bug "
              "124)");
    // The refused steps changed none of the application's 3D preferences.
    EXPECT_EQ(DesignView3DScenario::applicationPreferences(
                  application().session().context().services().preferences()),
              designViewOf(m_records.front()).applicationPreferences);
}

}  // namespace

}  // namespace QtRocket::Gui
