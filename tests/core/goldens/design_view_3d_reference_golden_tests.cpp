// The reference of the GUI's scenario of the design view's 3D view (schema version 5:
// tests/data/goldens/gui/design-view-3d/, kGuiDesignView3DScenario), written by
// tools/openrocket-gui-reference: OpenRocket's own live 3D view in its design view (RocketFigure3d
// with its GLScenePanel, LWJGL on the virtual display's GLX) runs scenario.json after OpenRocket's
// start-up with the bundled motors and component presets: the view combo's 3D views, clicks on the
// 3D view (with Shift or Ctrl, a double click whose configuration dialog OK closes, a click on
// nothing), the zoom selector, Zoom to fit, F, the pan toggle and Escape, View settings' 3D rows,
// "3D Rendering" box and Advanced tab with Save as Default and a Cancel, the Graphics preference
// page's 3D group, the view combo of the window File > New makes, and Save as; see
// GoldenGuiReference.h. The GUI's exit test DesignView3DExitGolden drives the same scenario through
// QtRocket's GUI (on the tests' headless 3D surface) and compares with the reference; this file
// checks, without a GUI, that the reference stays usable, as design_tab_reference_golden_tests.cpp
// does for version 4:
//
// - the scenario is well formed, opens the design-tab-edits reference's save, covers the user's
//   list U-M6-9 (each item named; what the tool cannot record is refused by the reader as by the
//   tool), and state.json is the record of exactly this scenario and this input, made with the
//   OpenRocket, the preset database and the start-up of the other references; every record holds
//   its tree and the design view, the 3D view of one size;
// - every step of the 3D view changes what it is for (a view, a zoom level, the camera after a
//   discrete action and only there, the pan toggle and Escape, a click's selection by QtRocket's
//   rules and a double click's dialog, the Graphics page's preferences, a new window's view
//   combo), none changes the component tree, the undo history or the simulations; View settings'
//   OK sets all eleven 3D document preferences away from their defaults, Save as Default makes them
//   the application's, its Cancel leaves the design's as they were; every question of a step is
//   one its answer answers, in the order they open;
// - QtRocket loads the input into the tree, the simulations and the settings the open step
//   recorded, and the saved design (rocket.ork) without warnings into the state OpenRocket's own
//   load gives (with the tool's fix of bug 126: the level of detail kept), with OpenRocket's
//   masses and length, the last record's simulations and all eleven 3D document preferences; the
//   records' preferences are values QtRocket stores in the same text;
// - the records of the tool's fixes of OpenRocket's bugs 122 and 126 are those
//   kGuiDesignView3DToolFixes lists, each naming the preferences its rule gives.
// The reader of version 5 is checked on small scenarios (GuiScenarioReaderV5), and the comparison
// of another GUI's records with these (guiRecordDifferences()) on the records
// (GuiRecordComparisonV5).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <iterator>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <pugixml.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialDatabase.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"
#include "TestPaths.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "file/RocketLoaderTestSupport.h"
#include "file/openrocket/ComponentHandlerTestSupport.h"
#include "file/openrocket/DesignFileState.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GuiReferenceEnvironment.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::DocumentPreferences;
using QtRocket::GeneralRocketLoader;
using QtRocket::LoadedDocument;
using QtRocket::Result;
using QtRocket::Test::DefaultUnitsGuard;
using QtRocket::Test::GuiClick3D;
using QtRocket::Test::GuiComponentPath;
using QtRocket::Test::GuiDesignTabState;
using QtRocket::Test::GuiDesignViewState;
using QtRocket::Test::GuiQuestion;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiReference;
using QtRocket::Test::GuiReferenceEnvironment;
using QtRocket::Test::GuiScenario;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiSimulationState;
using QtRocket::Test::GuiStepKind;
using QtRocket::Test::GuiStepRecord;
using QtRocket::Test::kGuiDesignView3DScenario;

/// Preferences by key, each value as text (GuiDesignViewState).
using View3DValues = std::map<std::string, std::string, std::less<>>;

/// The bytes of @p file; a test failure and none when it cannot be read.
[[nodiscard]] std::vector<std::byte> view3DFileBytes(const std::filesystem::path& file)
{
    Result<std::vector<std::byte>> bytes = QtRocket::readFile(file);
    if (!bytes)
    {
        ADD_FAILURE() << bytes.error().toString();
        return {};
    }
    return std::move(*bytes);
}

/// The SHA-256 of the bytes of @p file.
[[nodiscard]] std::string view3DFileSha256(const std::filesystem::path& file)
{
    return QtRocket::sha256Hex(view3DFileBytes(file));
}

[[nodiscard]] std::filesystem::path view3DScenarioDir()
{
    return QtRocket::Test::guiScenarioDir(kGuiDesignView3DScenario);
}

[[nodiscard]] Result<GuiScenario> loadView3DScenario()
{
    return QtRocket::Test::parseGuiScenario(
        QtRocket::bytesToString(view3DFileBytes(view3DScenarioDir() / "scenario.json")));
}

[[nodiscard]] Result<GuiReference> loadView3DReferenceOf(std::string_view scenario)
{
    return QtRocket::Test::parseGuiReference(QtRocket::bytesToString(
        view3DFileBytes(QtRocket::Test::guiScenarioDir(scenario) / "state.json")));
}

/// The scenario; a test failure and an empty one when it cannot be read.
[[nodiscard]] GuiScenario view3DScenario()
{
    Result<GuiScenario> scenario = loadView3DScenario();
    if (!scenario)
    {
        ADD_FAILURE() << scenario.error().toString();
        return {};
    }
    return std::move(*scenario);
}

/// The reference; a test failure and an empty one when it cannot be read.
[[nodiscard]] GuiReference view3DReference()
{
    Result<GuiReference> reference = loadView3DReferenceOf(kGuiDesignView3DScenario);
    if (!reference)
    {
        ADD_FAILURE() << reference.error().toString();
        return {};
    }
    return std::move(*reference);
}

[[nodiscard]] std::filesystem::path view3DSavedFile()
{
    return view3DScenarioDir() / "rocket.ork";
}

/// The design file the scenario's open step names; a test failure and "" when it names none.
[[nodiscard]] std::filesystem::path view3DOpenedFile(const GuiScenario& scenario)
{
    if (scenario.steps.empty() || scenario.steps.front().kind != GuiStepKind::OPEN)
    {
        ADD_FAILURE() << "the scenario opens no file";
        return {};
    }
    const Result<std::filesystem::path> file =
        QtRocket::Test::guiRepositoryFile(scenario.steps.front().file);
    if (!file)
    {
        ADD_FAILURE() << file.error().toString();
        return {};
    }
    return *file;
}

/// A design loaded by QtRocket in the environment of the references of versions 2 to 5.
struct View3DLoad
{
    GuiReferenceEnvironment environment{GuiReferenceEnvironment::Databases::BUNDLED};
    DefaultUnitsGuard       units;
    Result<LoadedDocument>  loaded;
    explicit View3DLoad(const std::filesystem::path& file)
      : loaded(GeneralRocketLoader(environment.get().context()).load(file))
    {
    }
    ~View3DLoad() = default;

    View3DLoad(const View3DLoad&)            = delete;
    View3DLoad& operator=(const View3DLoad&) = delete;
    View3DLoad(View3DLoad&&)                 = delete;
    View3DLoad& operator=(View3DLoad&&)      = delete;

    /// describeRocket() with no known id, as the records print the tree.
    [[nodiscard]] std::vector<std::string> tree()
    {
        return QtRocket::Test::describeRocket(loaded->document->getRocket(),
                                              environment.get().preferences(),
                                              std::set<QtRocket::Uuid>{});
    }
    /// The simulations as the records have them.
    [[nodiscard]] std::vector<GuiSimulationState> simulations()
    {
        return QtRocket::Test::guiSimulationStates(*loaded->document);
    }
    /// The document's materials as storable strings, in their order.
    [[nodiscard]] std::vector<std::string> documentMaterials() const
    {
        std::vector<std::string>         materials;
        const QtRocket::MaterialDatabase all =
            loaded->document->getDocumentMaterials().allMaterials();
        for (const QtRocket::Material& material : all)
        {
            materials.push_back(material.toStorableString());
        }
        return materials;
    }
    /// The document's 2D background as stored ("r,g,b"), nullopt when absent.
    [[nodiscard]] std::optional<std::string> background2D() const
    {
        const DocumentPreferences& preferences = loaded->document->getDocumentPreferences();
        if (!preferences.contains(DocumentPreferences::kPref2DBackgroundColor))
        {
            return std::nullopt;
        }
        return preferences.getString(DocumentPreferences::kPref2DBackgroundColor, "");
    }
    /// The design's 3D document preferences as the records hold them.
    [[nodiscard]] View3DValues documentPreferences() const
    {
        return QtRocket::Test::guiDesignViewDocumentPreferences(
            loaded->document->getDocumentPreferences());
    }
};

/// The kinds of the scenario's steps by name.
[[nodiscard]] std::vector<std::string_view> view3DStepNames(const GuiScenario& scenario)
{
    std::vector<std::string_view> names;
    names.reserve(scenario.steps.size());
    for (const GuiScenarioStep& step : scenario.steps)
    {
        names.push_back(QtRocket::Test::guiStepName(step.kind));
    }
    return names;
}

/// The kinds of the records by name.
[[nodiscard]] std::vector<std::string_view> view3DRecordNames(const GuiReference& reference)
{
    std::vector<std::string_view> names;
    names.reserve(reference.steps.size());
    for (const GuiStepRecord& record : reference.steps)
    {
        names.push_back(QtRocket::Test::guiStepName(record.kind));
    }
    return names;
}

/// The design view of @p record; an empty state when it has none (the records of version 5 all
/// have it: EveryRecordHoldsItsTreeAndTheDesignView).
[[nodiscard]] GuiDesignViewState designViewOf(const GuiStepRecord& record)
{
    return record.designView.value_or(GuiDesignViewState{});
}

/// The Design tab's state of @p record; an empty state when it has none.
[[nodiscard]] GuiDesignTabState view3DDesignTabOf(const GuiStepRecord& record)
{
    return record.designTab.value_or(GuiDesignTabState{});
}

/// The records whose index is not their place, that hold no tree or another digest, no design view,
/// or a 3D view of another size than the first record's (or of no size), as "<index> <what>".
[[nodiscard]] std::vector<std::string> recordsWithoutTreeOrView(const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::array<int, 2> canvas =
        reference.steps.empty() ? std::array<int, 2>{} : designViewOf(reference.steps[0]).canvas;
    for (std::size_t at = 0; at < reference.steps.size(); ++at)
    {
        const GuiStepRecord& record = reference.steps[at];
        if (record.index != at)
        {
            wrong.push_back(std::format("{} misplaced", at));
        }
        if (!record.tree || QtRocket::Test::guiTreeSha256(*record.tree) != record.treeSha256)
        {
            wrong.push_back(std::format("{} tree", at));
        }
        if (!record.designView || record.designView->canvas != canvas || canvas[0] <= 0 ||
            canvas[1] <= 0)
        {
            wrong.push_back(std::format("{} design view", at));
        }
    }
    return wrong;
}

// ======================================================================== what the scenario covers

/// The kind of what the click @p click of step @p at does after the record before it: "click3D:
/// nothing", "click3D:double", a plain click "click3D:select" or inside the selection "click3D:
/// inside" (bug 120's case), a modifier click "click3D:<with>:select" or "click3D:<with>:deselect".
[[nodiscard]] std::string clickKind(const GuiClick3D& click, const GuiStepRecord& before)
{
    if (!click.path)
    {
        return "click3D:nothing";
    }
    if (click.doubleClick)
    {
        return "click3D:double";
    }
    const bool selected =
        std::ranges::find(before.selection, *click.path) != before.selection.end();
    if (click.with.empty())
    {
        return selected && before.selection.size() > 1 ? "click3D:inside" : "click3D:select";
    }
    return std::format("click3D:{}:{}", click.with, selected ? "deselect" : "select");
}

/// The kinds of the step @p step of the 3D view, after the record @p before: "selectView:<item>",
/// "selectView:2D" (a 2D view after a 3D one), the click's kind, "zoomLevel", "zoomToFit",
/// "key:<key>", "panView:on" or "off", "graphics:<field>" (and ":on" or ":off" for a check box),
/// "newWindow:<number of views>".
void addViewStepKinds(const GuiScenarioStep& step, const GuiStepRecord& before,
                      std::set<std::string>& kinds)
{
    switch (step.kind)
    {
        case GuiStepKind::SELECT_VIEW:
            kinds.insert("selectView:" + step.item);
            if (!QtRocket::Test::isGuiView3D(step.item) &&
                QtRocket::Test::isGuiView3D(designViewOf(before).view))
            {
                kinds.insert("selectView:2D");
            }
            return;
        case GuiStepKind::CLICK_3D:
            kinds.insert(clickKind(step.click3D.value_or(GuiClick3D{}), before));
            return;
        case GuiStepKind::KEY:
            kinds.insert("key:" + step.key);
            return;
        case GuiStepKind::PAN_VIEW:
            kinds.insert(step.checked ? "panView:on" : "panView:off");
            return;
        case GuiStepKind::GRAPHICS:
            for (const QtRocket::Test::GuiGraphicsEdit& edit :
                 step.graphics.value_or(QtRocket::Test::GuiGraphicsAnswer{}).edits)
            {
                kinds.insert("graphics:" + edit.field);
                kinds.insert(
                    std::format("graphics:{}:{}", edit.field, edit.checked ? "on" : "off"));
            }
            return;
        default:
            kinds.insert(std::string(QtRocket::Test::guiStepName(step.kind)));
            return;
    }
}

/// The kinds of the steps of @p scenario and of what they do (addViewStepKinds(),
/// "viewSettings:<field>", "cancelled viewSettings"), with "newWindow:<n>" the number of views of
/// the new window's combo in @p reference.
[[nodiscard]] std::set<std::string> coveredView3DKinds(const GuiScenario&  scenario,
                                                       const GuiReference& reference)
{
    std::set<std::string> kinds;
    const std::size_t     steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        const GuiScenarioStep& step = scenario.steps[at];
        addViewStepKinds(step, reference.steps[at - 1], kinds);
        const QtRocket::Test::GuiDisplaySettingsAnswer view =
            step.viewSettings.value_or(QtRocket::Test::GuiDisplaySettingsAnswer{});
        for (const QtRocket::Test::GuiDisplayEdit& edit : view.edits)
        {
            kinds.insert("viewSettings:" + edit.field);
        }
        if (view.button == "cancel")
        {
            kinds.insert("cancelled viewSettings");
        }
        if (const std::optional<std::vector<std::string>> views =
                designViewOf(reference.steps[at]).newWindowViews)
        {
            kinds.insert(std::format("newWindow:{}", views->size()));
        }
    }
    return kinds;
}

/// An item of the user's list U-M6-9 and the kind of step (coveredView3DKinds()) that does it.
struct View3DItem
{
    std::string_view item;
    std::string_view kind;
};

/// The user's list U-M6-9 (plan section 13.6 E7) item by item, each with the kind of the step that
/// does it. Every item is driven: the tool's version 5 drives OpenRocket's live 3D view for each
/// one (what it cannot drive is no item: kView3DLeftOut).
constexpr std::array kView3DItems{
    View3DItem{.item = "the 3D view 3D Figure chosen", .kind = "selectView:3D Figure"},
    View3DItem{.item = "the 3D view 3D Unfinished chosen", .kind = "selectView:3D Unfinished"},
    View3DItem{.item = "the 3D view 3D Finished chosen", .kind = "selectView:3D Finished"},
    View3DItem{.item = "back to a 2D view", .kind = "selectView:2D"},
    View3DItem{.item = "a click selecting a component", .kind = "click3D:select"},
    View3DItem{.item = "a Shift+click adding to the selection", .kind = "click3D:shift:select"},
    View3DItem{.item = "a Ctrl+click adding to the selection", .kind = "click3D:ctrl:select"},
    View3DItem{.item = "a modifier click taking one out", .kind = "click3D:ctrl:deselect"},
    View3DItem{.item = "a plain click inside the selection, which keeps it (bug 120's case)",
               .kind = "click3D:inside"},
    View3DItem{.item = "a double click opening the configuration dialog", .kind = "click3D:double"},
    View3DItem{.item = "a click on nothing clearing the selection", .kind = "click3D:nothing"},
    View3DItem{.item = "a zoom level", .kind = "zoomLevel"},
    View3DItem{.item = "Zoom to fit", .kind = "zoomToFit"},
    View3DItem{.item = "the key F", .kind = "key:F"},
    View3DItem{.item = "the pan toggle on", .kind = "panView:on"},
    View3DItem{.item = "the pan toggle off", .kind = "panView:off"},
    View3DItem{.item = "Escape leaving the pan mode", .kind = "key:Escape"},
    View3DItem{.item = "View settings: the 3D background colour",
               .kind = "viewSettings:color3DButton"},
    View3DItem{.item = "View settings: the 3D text colour",
               .kind = "viewSettings:textColor3DButton"},
    View3DItem{.item = "View settings: the level of detail",
               .kind = "viewSettings:renderQualityCombo"},
    View3DItem{.item = "View settings: shadows", .kind = "viewSettings:renderShadowsCheckBox"},
    View3DItem{.item = "View settings: ambient occlusion",
               .kind = "viewSettings:ambientOcclusionCheckBox"},
    View3DItem{.item = "View settings: roughness bump", .kind = "viewSettings:roughnessCheckBox"},
    View3DItem{.item = "View settings: the origin axes", .kind = "viewSettings:originAxesCheckBox"},
    View3DItem{.item = "View settings: the light visualizers",
               .kind = "viewSettings:lightVisualizersCheckBox"},
    View3DItem{.item = "View settings: the rotation pivot",
               .kind = "viewSettings:cameraPointOfInterestCheckBox"},
    View3DItem{.item = "View settings: rotate rocket on drag",
               .kind = "viewSettings:rotateRocketOnDragCheckBox"},
    View3DItem{.item = "View settings: scale carets with view",
               .kind = "viewSettings:scaleCaretsCheckBox"},
    View3DItem{.item = "View settings: Save as Default", .kind = "viewSettings:saveAsDefault"},
    View3DItem{.item = "View settings: a Cancel (bug 122)", .kind = "cancelled viewSettings"},
    View3DItem{.item = "Graphics: Enable 3D Graphics off", .kind = "graphics:enableGL:off"},
    View3DItem{.item = "Graphics: a new window without the 3D views", .kind = "newWindow:3"},
    View3DItem{.item = "Graphics: Enable 3D Graphics on again", .kind = "graphics:enableGL:on"},
    View3DItem{.item = "Graphics: a new window with the 3D views", .kind = "newWindow:7"},
    View3DItem{.item = "Graphics: MSAA", .kind = "graphics:enableMSAA"},
    View3DItem{.item = "Graphics: the reduce-effects box",
               .kind = "graphics:reduceEffectsDuringInteraction"},
    View3DItem{.item = "Graphics: a drag sensitivity", .kind = "graphics:dragSensitivitySpinner"},
    View3DItem{.item = "Save as", .kind = "saveAs"},
    View3DItem{.item = "its file chooser", .kind = "chooseFile"},
};

/// What the scenario leaves out (README.md of the scenario), each as a step the reader refuses as
/// the tool does: a Shift+click on nothing (OpenRocket's scene leaves its click pending, delivered
/// as a click at the next 3D selection change: an unnumbered OpenRocket bug), a Ctrl+click on
/// nothing (recordable, but OpenRocket's scene takes Ctrl as a plain click and clears the
/// selection, where QtRocket's multi-select click on nothing changes nothing: a documented
/// deviation, docs/gui-differences.md's entry on a click on a 3D view, which QtRocket's exit could
/// not match), a Shift+click on a selected component of a multi-selection (bug 119), the Graphics
/// page's Cancel (bug 123), a drag sensitivity above 5 (bug 124), and a drag (a drag's pixels are
/// the platform's: no step drags; the E key's silent export is not ported either).
constexpr std::array<std::string_view, 7> kView3DLeftOut{
    R"({"step": "click3D", "path": null, "with": "shift"})",
    R"({"step": "click3D", "path": null, "with": "ctrl"})",
    R"({"step": "click3D", "path": ["Sustainer", "Nose Cone"]},
       {"step": "click3D", "path": ["Sustainer", "Body Tube"], "with": "ctrl"},
       {"step": "click3D", "path": ["Sustainer", "Nose Cone"], "with": "shift"})",
    R"({"step": "graphics", "answer": {"button": "cancel"}})",
    R"({"step": "graphics", "answer": {"edits": [{"field": "dragSensitivitySpinner", "text": "6"}], "button": "ok"}})",
    R"({"step": "drag3D", "from": [10, 10], "to": [20, 20]})",
    R"({"step": "key", "key": "E"})",
};

/// A scenario of version 5 whose steps are @p steps (JSON text of the array's elements) after the
/// open step and the choice of the 3D view "3D Figure".
[[nodiscard]] std::string scenarioV5(std::string_view steps)
{
    return std::format(R"({{"schema": "gui-scenario", "schemaVersion": 5, "title": "t", "steps": [)"
                       R"({{"step": "open", "file": "tests/data/x.ork"}}, )"
                       R"({{"step": "selectView", "item": "3D Figure"}}{}{}]}})",
                       steps.empty() ? "" : ", ", steps);
}

/// The error of parsing @p text, "" when it parses.
[[nodiscard]] std::string scenarioErrorV5(const std::string& text)
{
    const Result<GuiScenario> parsed = QtRocket::Test::parseGuiScenario(text);
    return parsed ? std::string() : parsed.error().message;
}

/// The steps of @p steps that a scenario of version 5 takes (scenarioV5()).
[[nodiscard]] std::vector<std::string_view> acceptedView3DSteps(
    std::span<const std::string_view> steps)
{
    std::vector<std::string_view> accepted;
    for (const std::string_view step : steps)
    {
        if (scenarioErrorV5(scenarioV5(step)).empty())
        {
            accepted.push_back(step);
        }
    }
    return accepted;
}

// =========================================================================== the steps' changes

/// Whether the cancelled or confirmed View settings step @p step changed what it is for between
/// @p before and @p after: OK changes the design's or the application's 3D settings (or the 2D
/// display settings), Cancel leaves the design's 2D and 3D settings as they were (bug 122's fix).
[[nodiscard]] bool viewSettingsChanges(const GuiScenarioStep& step, const GuiStepRecord& before,
                                       const GuiStepRecord& after)
{
    const GuiDesignViewState was        = designViewOf(before);
    const GuiDesignViewState is         = designViewOf(after);
    const GuiDesignTabState  was2D      = view3DDesignTabOf(before);
    const GuiDesignTabState  is2D       = view3DDesignTabOf(after);
    const bool               document2D = was2D.documentBackground == is2D.documentBackground &&
                                          was2D.documentText == is2D.documentText;
    if (step.viewSettings && step.viewSettings->button == "cancel")
    {
        return document2D && was.documentPreferences == is.documentPreferences;
    }
    return !document2D || was.documentPreferences != is.documentPreferences ||
           was.applicationPreferences != is.applicationPreferences ||
           was2D.applicationBackground != is2D.applicationBackground ||
           was2D.applicationText != is2D.applicationText;
}

/// Whether the record @p after shows what the step @p step of the 3D view is for after @p before:
/// a view the entry chosen, a 3D one with its camera; a click the selection QtRocket's rules give
/// (guiSelectionAfterClick()), a double click the configuration dialog of its component; a zoom
/// level the selector's text and the camera; Zoom to fit and F the fitted camera; the pan toggle
/// its state, Escape the pan mode off; the Graphics page the application's 3D preferences; File >
/// New the new window's view combo.
[[nodiscard]] bool viewStepChanges(const GuiScenarioStep& step, const GuiStepRecord& before,
                                   const GuiStepRecord& after)
{
    const GuiDesignViewState was = designViewOf(before);
    const GuiDesignViewState is  = designViewOf(after);
    switch (step.kind)
    {
        case GuiStepKind::SELECT_VIEW:
            return is.view == step.item && was.view != is.view &&
                   is.camera.has_value() == QtRocket::Test::isGuiView3D(step.item);
        case GuiStepKind::CLICK_3D:
        {
            const GuiClick3D click = step.click3D.value_or(GuiClick3D{});
            const bool dialog = click.doubleClick
                                    ? is.doubleClickComponent == click.path && is.doubleClickWindow
                                    : !is.doubleClickWindow && !is.doubleClickComponent;
            return dialog && after.selection ==
                                 QtRocket::Test::guiSelectionAfterClick(before.selection, click);
        }
        case GuiStepKind::ZOOM_LEVEL:
            return is.ribbon.zoom == step.item && is.camera.has_value() &&
                   is.camera->fitting == (step.item == "100%(fit)");
        case GuiStepKind::ZOOM_TO_FIT:
        case GuiStepKind::KEY:
            if (step.key == "Escape")
            {
                return was.ribbon.panSelected && !is.ribbon.panSelected && !is.camera;
            }
            return is.camera.has_value() && is.camera->fitting && is.ribbon.zoom == "100%(fit)";
        case GuiStepKind::PAN_VIEW:
            return is.ribbon.panSelected == step.checked && was.ribbon.panSelected != step.checked;
        case GuiStepKind::GRAPHICS:
            return was.applicationPreferences != is.applicationPreferences;
        case GuiStepKind::NEW_WINDOW:
            return is.newWindowViews.has_value();
        default:
            return true;
    }
}

/// The steps of the 3D view and of View settings whose records do not show what the step is for
/// (viewStepChanges(), viewSettingsChanges()), as "step <n> (<kind>)".
[[nodiscard]] std::vector<std::string> wrongView3DSteps(const GuiScenario&  scenario,
                                                        const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        const GuiScenarioStep& step   = scenario.steps[at];
        const GuiStepRecord&   before = reference.steps[at - 1];
        const GuiStepRecord&   after  = reference.steps[at];
        const bool             right  = step.kind == GuiStepKind::VIEW_SETTINGS
                                            ? viewSettingsChanges(step, before, after)
                                            : viewStepChanges(step, before, after);
        if (!right)
        {
            wrong.push_back(
                std::format("step {} ({})", at, QtRocket::Test::guiStepName(step.kind)));
        }
    }
    return wrong;
}

/// The steps of the 3D view, of View settings and of the Graphics page whose record changes the
/// component tree, the simulations or the Undo and Redo items, as "step <n>".
[[nodiscard]] std::vector<std::string> view3DStepsChangingTheDesign(const GuiScenario&  scenario,
                                                                    const GuiReference& reference)
{
    std::vector<std::string> changing;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        const GuiStepRecord& before = reference.steps[at - 1];
        const GuiStepRecord& after  = reference.steps[at];
        const GuiStepKind    kind   = scenario.steps[at].kind;
        if ((QtRocket::Test::isGuiViewStep(kind) || kind == GuiStepKind::VIEW_SETTINGS) &&
            (before.treeSha256 != after.treeSha256 || before.simulations != after.simulations ||
             before.undo != after.undo || before.redo != after.redo))
        {
            changing.push_back(std::format("step {}", at));
        }
    }
    return changing;
}

/// Whether the step @p step may change the application's 3D preferences: the Graphics page, and
/// View settings with Save as Default among its edits (its OK or Cancel alike).
[[nodiscard]] bool setsApplication3D(const GuiScenarioStep& step)
{
    if (step.kind == GuiStepKind::GRAPHICS)
    {
        return true;
    }
    return step.kind == GuiStepKind::VIEW_SETTINGS && step.viewSettings &&
           std::ranges::any_of(
               step.viewSettings->edits, [](const QtRocket::Test::GuiDisplayEdit& edit) {
                   return edit.kind == QtRocket::Test::GuiDisplayEditKind::SAVE_AS_DEFAULT;
               });
}

/// What the record @p after changes from @p before that its step @p step is not for, as the
/// members' names: the design view's item (a 3D or 2D view chosen only), the zoom selector's text
/// (a view chosen, a zoom level, Zoom to fit, F), the selection (a click on the 3D view, a
/// selection in the tree, Save as, whose design information dialog selects the rocket first), the
/// design's 3D document preferences (View settings) and the application's 3D preferences
/// (setsApplication3D()).
[[nodiscard]] std::vector<std::string_view> view3DChangesNotFor(const GuiScenarioStep& step,
                                                                const GuiStepRecord&   before,
                                                                const GuiStepRecord&   after)
{
    const GuiDesignViewState      was  = designViewOf(before);
    const GuiDesignViewState      is   = designViewOf(after);
    const GuiStepKind             kind = step.kind;
    std::vector<std::string_view> changes;
    if (was.view != is.view && kind != GuiStepKind::SELECT_VIEW)
    {
        changes.emplace_back("view");
    }
    const bool zooms = kind == GuiStepKind::SELECT_VIEW || kind == GuiStepKind::ZOOM_LEVEL ||
                       kind == GuiStepKind::ZOOM_TO_FIT ||
                       (kind == GuiStepKind::KEY && step.key == "F");
    if (was.ribbon.zoom != is.ribbon.zoom && !zooms)
    {
        changes.emplace_back("ribbon.zoom");
    }
    if (before.selection != after.selection && kind != GuiStepKind::CLICK_3D &&
        kind != GuiStepKind::SELECT && kind != GuiStepKind::SAVE_AS)
    {
        changes.emplace_back("selection");
    }
    if (was.documentPreferences != is.documentPreferences && kind != GuiStepKind::VIEW_SETTINGS)
    {
        changes.emplace_back("documentPreferences");
    }
    if (was.applicationPreferences != is.applicationPreferences && !setsApplication3D(step))
    {
        changes.emplace_back("applicationPreferences");
    }
    return changes;
}

/// The steps whose record changes what the step is not for (view3DChangesNotFor()), as "step <n>
/// (<kind>) <member>": a reference whose record of one step shows another step's effect (a
/// preference lost or set out of turn, a selection or zoom changed by a step that does not change
/// them) would otherwise pass the checks of what each step changes.
[[nodiscard]] std::vector<std::string> view3DStepsChangingWhatTheyAreNotFor(
    const GuiScenario& scenario, const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        const GuiScenarioStep& step = scenario.steps[at];
        for (const std::string_view member :
             view3DChangesNotFor(step, reference.steps[at - 1], reference.steps[at]))
        {
            wrong.push_back(
                std::format("step {} ({}) {}", at, QtRocket::Test::guiStepName(step.kind), member));
        }
    }
    return wrong;
}

/// The records with a camera whose step is no discrete action that moves it (a 3D view chosen, a
/// zoom level, Zoom to fit, F), those of such a step without one, and those whose camera's viewport
/// is not the 3D view's size (window and framebuffer), as "step <n>".
[[nodiscard]] std::vector<std::string> misplacedCameras(const GuiScenario&  scenario,
                                                        const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 0; at < steps; ++at)
    {
        const GuiScenarioStep&   step = scenario.steps[at];
        const GuiDesignViewState view = designViewOf(reference.steps[at]);
        const bool               moves =
            (step.kind == GuiStepKind::SELECT_VIEW && QtRocket::Test::isGuiView3D(step.item)) ||
            step.kind == GuiStepKind::ZOOM_LEVEL || step.kind == GuiStepKind::ZOOM_TO_FIT ||
            (step.kind == GuiStepKind::KEY && step.key == "F");
        const std::array<int, 4> size{view.canvas[0], view.canvas[1], view.canvas[0],
                                      view.canvas[1]};
        if (moves != view.camera.has_value() || (view.camera && view.camera->viewport != size))
        {
            wrong.push_back(std::format("step {}", at));
        }
    }
    return wrong;
}

/// Whether @p found is @p expected within kSceneValueTolerance max(1, |expected|) (the
/// figure3d-scene family's tolerance of a camera's float).
[[nodiscard]] bool sameCameraValue(double expected, double found)
{
    return std::abs(found - expected) <=
           QtRocket::Test::kSceneValueTolerance * std::max(1.0, std::abs(expected));
}

/// The records whose camera does not follow the zoom as OpenRocket's camera controller does
/// (CameraController.setZoomScale(): the fitted distance divided by the scale): the scenario turns
/// the view nowhere (it has no drag), so every fitted camera (a 3D view chosen, Zoom to fit, F) is
/// the first one, and a zoom level's camera has its level's scale and the first one's distance
/// divided by it, its angles, field of view and look-at; as "step <n>".
[[nodiscard]] std::vector<std::string> camerasNotFollowingTheZoom(const GuiScenario&  scenario,
                                                                  const GuiReference& reference)
{
    std::vector<std::string>                           wrong;
    std::optional<QtRocket::Test::GuiDesignViewCamera> fitted;
    const std::size_t steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 0; at < steps; ++at)
    {
        const std::optional<QtRocket::Test::GuiDesignViewCamera> camera =
            designViewOf(reference.steps[at]).camera;
        if (!camera)
        {
            continue;
        }
        fitted                      = fitted.value_or(*camera);
        const GuiScenarioStep& step = scenario.steps[at];
        const double           scale =
            step.kind == GuiStepKind::ZOOM_LEVEL
                ? QtRocket::Strings::javaParseDouble(step.item.substr(0, step.item.find('%')))
                          .value_or(0.0) /
                      100.0
                : 1.0;
        const bool same = sameCameraValue(scale, camera->zoomScale) &&
                          sameCameraValue(fitted->distance / scale, camera->distance) &&
                          sameCameraValue(fitted->angleX, camera->angleX) &&
                          sameCameraValue(fitted->angleY, camera->angleY) &&
                          sameCameraValue(fitted->fov, camera->fov) &&
                          camera->lookAt == fitted->lookAt && camera->fitting == (scale == 1.0);
        if (!same)
        {
            wrong.push_back(std::format("step {}", at));
        }
    }
    return wrong;
}

/// The records whose ribbon does not follow their view: in a 3D view the pan toggle enabled, the
/// rotation control and the calipers' toggle disabled; in a 2D view the pan toggle disabled and
/// off, the rotation control and the calipers' toggle enabled; the calipers' toggle always shown.
[[nodiscard]] std::vector<std::size_t> ribbonsNotFollowingTheirView(const GuiReference& reference)
{
    std::vector<std::size_t> wrong;
    for (const GuiStepRecord& record : reference.steps)
    {
        const GuiDesignViewState                   view   = designViewOf(record);
        const QtRocket::Test::GuiDesignViewRibbon& ribbon = view.ribbon;
        const bool                                 view3D = QtRocket::Test::isGuiView3D(view.view);
        const bool right = ribbon.panEnabled == view3D && ribbon.rotationEnabled != view3D &&
                           ribbon.calipersEnabled != view3D && ribbon.calipersVisible &&
                           (view3D || !ribbon.panSelected);
        if (!right)
        {
            wrong.push_back(record.index);
        }
    }
    return wrong;
}

/// The kinds of @p questions by name.
[[nodiscard]] std::vector<std::string_view> view3DQuestionNames(
    std::span<const GuiQuestion> questions)
{
    std::vector<std::string_view> names;
    names.reserve(questions.size());
    for (const GuiQuestion& question : questions)
    {
        names.push_back(QtRocket::Test::guiQuestionName(question.kind));
    }
    return names;
}

/// The names of @p kinds.
[[nodiscard]] std::vector<std::string_view> view3DQuestionKindNames(
    std::span<const GuiQuestionKind> kinds)
{
    std::vector<std::string_view> names;
    names.reserve(kinds.size());
    for (const GuiQuestionKind kind : kinds)
    {
        names.push_back(QtRocket::Test::guiQuestionName(kind));
    }
    return names;
}

/// The records whose questions are not those the answer of their step asks, in the order they
/// open (guiDesignStepQuestions(): the Design tab's and the Graphics page's; none for another
/// step), as "step <n>".
[[nodiscard]] std::vector<std::string> wrongView3DQuestionOrders(const GuiScenario&  scenario,
                                                                 const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 0; at < steps; ++at)
    {
        const std::vector<GuiQuestionKind> answered =
            QtRocket::Test::guiDesignStepQuestions(scenario.steps[at]);
        if (view3DQuestionKindNames(answered) != view3DQuestionNames(reference.steps[at].questions))
        {
            wrong.push_back(std::format("step {}", at));
        }
    }
    return wrong;
}

// ================================================================================ the settings

/// The document preferences the View settings answer @p answer stores (its edits of the eleven 3D
/// controls): a colour "r,g,b", the level of detail its ordinal, a check box's flag
/// (kGuiDisplay3DCheckBoxes[i] stores kGuiDesignView3DDocumentKeys[i + 3]).
[[nodiscard]] View3DValues documentPreferencesSetBy(
    const QtRocket::Test::GuiDisplaySettingsAnswer& answer)
{
    View3DValues values;
    for (const QtRocket::Test::GuiDisplayEdit& edit : answer.edits)
    {
        if ((edit.field == "color3DButton" || edit.field == "textColor3DButton") && edit.color.rgb)
        {
            const std::array<int, 3>& rgb = *edit.color.rgb;
            values.emplace(edit.field == "color3DButton"
                               ? DocumentPreferences::kPref3DBackgroundColor
                               : DocumentPreferences::kPref3DTextColor,
                           std::format("{},{},{}", rgb[0], rgb[1], rgb[2]));
        }
        const std::span<const std::string_view> qualities(QtRocket::Test::kGuiRenderQualities);
        const auto                              quality = std::ranges::find(qualities, edit.item);
        if (edit.field == "renderQualityCombo" && quality != qualities.end())
        {
            values.emplace(DocumentPreferences::kPref3DRenderQuality,
                           std::to_string(std::distance(qualities.begin(), quality)));
        }
        const std::span<const std::string_view> boxes(QtRocket::Test::kGuiDisplay3DCheckBoxes);
        const auto                              box = std::ranges::find(boxes, edit.field);
        if (box != boxes.end())
        {
            const auto index = std::distance(boxes.begin(), box);
            values.emplace(QtRocket::Test::kGuiDesignView3DDocumentKeys.at(
                               static_cast<std::size_t>(index) + 3),
                           edit.checked ? "true" : "false");
        }
    }
    return values;
}

/// The application's preference that stores the default of the 3D document preference @p key
/// (Figure3DPreferences.save(), SwingPreferences' default 3D colours).
[[nodiscard]] std::string_view applicationKeyOf(std::string_view key)
{
    namespace Keys = QtRocket::PreferenceKeys;
    constexpr std::array<std::pair<std::string_view, std::string_view>, 11> kKeys{{
        {DocumentPreferences::kPref3DBackgroundColor,
         QtRocket::Test::kGuiDefault3DBackgroundColorKey},
        {DocumentPreferences::kPref3DTextColor, QtRocket::Test::kGuiDefault3DTextColorKey},
        {DocumentPreferences::kPref3DRenderQuality, Keys::kOpenglRenderQuality},
        {DocumentPreferences::kPref3DShadowsEnabled, Keys::kOpenglEnableShadows},
        {DocumentPreferences::kPref3DAmbientOcclusionEnabled, Keys::kOpenglEnableAmbientOcclusion},
        {DocumentPreferences::kPref3DRoughnessBumpEnabled, Keys::kOpenglEnableRoughnessBump},
        {DocumentPreferences::kPref3DOriginAxesVisible, Keys::kOpenglShowOriginAxes},
        {DocumentPreferences::kPref3DLightVisualizersVisible, Keys::kOpenglShowLightVisualizers},
        {DocumentPreferences::kPref3DCameraPointOfInterestVisible,
         Keys::kOpenglShowCameraPointOfInterest},
        {DocumentPreferences::kPref3DRotateRocketOnDrag, Keys::kOpenglRotateRocketOnDrag},
        {DocumentPreferences::kPref3DCaretScaleWithView, Keys::kOpenglScaleCaretsWithView},
    }};
    const std::span<const std::pair<std::string_view, std::string_view>>    keys(kKeys);
    const auto                                                              found =
        std::ranges::find(keys, key, &std::pair<std::string_view, std::string_view>::first);
    return found == keys.end() ? std::string_view() : found->second;
}

/// The design's 3D document preference @p key with the value @p value as the application's
/// default would hold it: the level of detail's ordinal as its RenderQuality name, the rest as it
/// is.
[[nodiscard]] std::string asApplicationValue(std::string_view key, const std::string& value)
{
    if (key != DocumentPreferences::kPref3DRenderQuality)
    {
        return value;
    }
    const std::optional<double> ordinal = QtRocket::Strings::javaParseDouble(value);
    const std::size_t           index   = ordinal ? static_cast<std::size_t>(*ordinal) : 99;
    return index < QtRocket::Test::kGuiRenderQualities.size()
               ? std::string(QtRocket::Test::kGuiRenderQualities.at(index))
               : value;
}

/// The design's 3D document preferences of @p view whose value is not the application's default
/// of @p view, as "<key>=<value> (<default>)".
[[nodiscard]] std::vector<std::string> documentValuesNotTheDefaults(const GuiDesignViewState& view)
{
    std::vector<std::string> wrong;
    for (const auto& [key, value] : view.documentPreferences)
    {
        const auto        stored   = view.applicationPreferences.find(applicationKeyOf(key));
        const std::string expected = asApplicationValue(key, value);
        if (stored == view.applicationPreferences.end() || stored->second != expected)
        {
            wrong.push_back(
                std::format("{}={} ({})", key, expected,
                            stored == view.applicationPreferences.end() ? "none" : stored->second));
        }
    }
    return wrong;
}

/// The application's 3D preferences the Graphics page's answer @p answer sets, by key, as the
/// records hold them.
[[nodiscard]] View3DValues applicationPreferencesSetBy(
    const QtRocket::Test::GuiGraphicsAnswer& answer)
{
    namespace Keys = QtRocket::PreferenceKeys;
    constexpr std::array<std::pair<std::string_view, std::string_view>, 7> kBoxes{{
        {"enableGL", Keys::kOpenglEnabled},
        {"enableMSAA", Keys::kOpenglEnableMsaa},
        {"enableFXAA", Keys::kOpenglEnableAa},
        {"enableShadows", Keys::kOpenglEnableShadows},
        {"enableAmbientOcclusion", Keys::kOpenglEnableAmbientOcclusion},
        {"reduceEffectsDuringInteraction", Keys::kOpenglReduceEffectsDuringInteraction},
        {"enableRoughness", Keys::kOpenglEnableRoughnessBump},
    }};
    View3DValues                                                           values;
    for (const QtRocket::Test::GuiGraphicsEdit& edit : answer.edits)
    {
        const std::span<const std::pair<std::string_view, std::string_view>> boxes(kBoxes);
        const auto box = std::ranges::find(boxes, edit.field,
                                           &std::pair<std::string_view, std::string_view>::first);
        if (box != boxes.end())
        {
            values.insert_or_assign(std::string(box->second), edit.checked ? "true" : "false");
        }
        else if (edit.field == "renderQualityCombo")
        {
            values.insert_or_assign(std::string(Keys::kOpenglRenderQuality), edit.item);
        }
        else if (edit.field == "dragSensitivitySpinner")
        {
            const std::optional<double> typed = QtRocket::Strings::javaParseDouble(edit.text);
            values.insert_or_assign(
                std::string(Keys::kOpenglDragRotationSensitivity),
                QtRocket::Test::guiFloatText(static_cast<float>(typed.value_or(0.0))));
        }
    }
    return values;
}

/// The Graphics page steps whose record's application preferences do not hold what their answer
/// set, or whose question's page as answered does not show it, as "step <n> <key>".
[[nodiscard]] std::vector<std::string> graphicsStepsNotSetting(const GuiScenario&  scenario,
                                                               const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 0; at < steps; ++at)
    {
        const GuiScenarioStep& step = scenario.steps[at];
        if (!step.graphics)
        {
            continue;
        }
        const View3DValues recorded = designViewOf(reference.steps[at]).applicationPreferences;
        for (const auto& [key, value] : applicationPreferencesSetBy(*step.graphics))
        {
            const auto found = recorded.find(key);
            if (found == recorded.end() || found->second != value)
            {
                wrong.push_back(std::format("step {} {}", at, key));
            }
        }
        const std::vector<GuiQuestion>& questions = reference.steps[at].questions;
        if (questions.empty())
        {
            wrong.push_back(std::format("step {} no page", at));
            continue;
        }
        for (const QtRocket::Test::GuiGraphicsEdit& edit : step.graphics->edits)
        {
            const auto box = questions.front().graphicsAnswered.boxes.find(edit.field);
            if (box != questions.front().graphicsAnswered.boxes.end() &&
                box->second.checked != edit.checked)
            {
                wrong.push_back(std::format("step {} page {}", at, edit.field));
            }
        }
    }
    return wrong;
}

/// The view combo's items with the 3D views ("Enable 3D Graphics" on) and without them.
[[nodiscard]] std::vector<std::string> viewComboItems(bool with3D)
{
    std::vector<std::string> items;
    for (std::size_t at = 0; at < QtRocket::Test::kGuiViewTypes.size(); ++at)
    {
        const std::string_view view = QtRocket::Test::kGuiViewTypes.at(at);
        if (QtRocket::Test::isGuiView3D(view) && !with3D)
        {
            break;
        }
        if (at == 3)
        {
            items.emplace_back(QtRocket::Test::kGuiViewSeparator);
        }
        items.emplace_back(view);
    }
    return items;
}

/// The records whose view combo does not list the seven items with the 3D views (the scenario's
/// window is made with "Enable 3D Graphics" on), and the new windows whose combo does not list
/// them as the application's "Enable 3D Graphics" says, as "step <n>".
[[nodiscard]] std::vector<std::string> wrongViewCombos(const GuiReference& reference)
{
    std::vector<std::string> wrong;
    for (const GuiStepRecord& record : reference.steps)
    {
        const GuiDesignViewState view = designViewOf(record);
        if (view.views != viewComboItems(true))
        {
            wrong.push_back(std::format("step {}", record.index));
        }
        const auto enabled =
            view.applicationPreferences.find(QtRocket::PreferenceKeys::kOpenglEnabled);
        if (view.newWindowViews &&
            (enabled == view.applicationPreferences.end() ||
             *view.newWindowViews != viewComboItems(enabled->second == "true")))
        {
            wrong.push_back(std::format("step {} new window", record.index));
        }
    }
    return wrong;
}

/// @p values (document preferences as a record holds them) put into a QtRocket
/// DocumentPreferences as View settings stores them (a colour through putColor() after
/// parseColor(), the level of detail as an int, a flag as a boolean), as
/// guiDesignViewDocumentPreferences() then reads them; "?" for a value its key's kind cannot have.
[[nodiscard]] View3DValues documentPreferencesAsQtRocketStores(const View3DValues& values)
{
    DocumentPreferences preferences;
    View3DValues        unreadable;
    for (const auto& [key, value] : values)
    {
        if (key == DocumentPreferences::kPref3DBackgroundColor ||
            key == DocumentPreferences::kPref3DTextColor)
        {
            preferences.putColor(key, DocumentPreferences::parseColor(value));
        }
        else if (key == DocumentPreferences::kPref3DRenderQuality)
        {
            const std::optional<double> ordinal = QtRocket::Strings::javaParseDouble(value);
            if (ordinal && *ordinal >= 0 && *ordinal < QtRocket::kRenderQualityCount)
            {
                preferences.putInt(key, static_cast<int>(*ordinal));
            }
        }
        else if (value == "true" || value == "false")
        {
            preferences.putBoolean(key, value == "true");
        }
        if (!preferences.contains(key))
        {
            unreadable.emplace(key, "?");
        }
    }
    View3DValues stored = QtRocket::Test::guiDesignViewDocumentPreferences(preferences);
    stored.merge(unreadable);
    return stored;
}

/// @p values (application preferences as a record holds them) stored into QtRocket's preferences
/// as the Graphics page and View settings' Save as Default store them (View3DPreferences::save(),
/// its reduce-effects and "Enable 3D Graphics" flags, the default 3D colours "r,g,b" after
/// parseColor()), and read back as a record holds them.
[[nodiscard]] View3DValues applicationPreferencesAsQtRocketStores(const View3DValues& values)
{
    namespace Keys  = QtRocket::PreferenceKeys;
    namespace V3D   = QtRocket::View3DPreferences;
    const auto text = [&values](std::string_view key) {
        const auto found = values.find(key);
        return found == values.end() ? std::string_view() : std::string_view(found->second);
    };
    const auto flag = [&text](std::string_view key) { return text(key) == "true"; };
    const std::span<const std::string_view> qualities(QtRocket::Test::kGuiRenderQualities);
    const auto        quality = std::ranges::find(qualities, text(Keys::kOpenglRenderQuality));
    const V3D::Values saved{
        .renderQuality =
            static_cast<QtRocket::RenderQuality>(std::distance(qualities.begin(), quality)),
        .antiAliasingEnabled          = flag(Keys::kOpenglEnableAa),
        .msaaEnabled                  = flag(Keys::kOpenglEnableMsaa),
        .shadowsEnabled               = flag(Keys::kOpenglEnableShadows),
        .ambientOcclusionEnabled      = flag(Keys::kOpenglEnableAmbientOcclusion),
        .roughnessBumpEnabled         = flag(Keys::kOpenglEnableRoughnessBump),
        .originAxesVisible            = flag(Keys::kOpenglShowOriginAxes),
        .lightVisualizersVisible      = flag(Keys::kOpenglShowLightVisualizers),
        .cameraPointOfInterestVisible = flag(Keys::kOpenglShowCameraPointOfInterest),
        .rotateRocketOnDrag           = flag(Keys::kOpenglRotateRocketOnDrag),
        .dragRotationSensitivity      = static_cast<float>(
            QtRocket::Strings::javaParseDouble(text(Keys::kOpenglDragRotationSensitivity))
                .value_or(0.0)),
        .caretScaleWithView = flag(Keys::kOpenglScaleCaretsWithView)};
    QtRocket::InMemoryPreferences preferences;
    V3D::save(preferences, saved);
    V3D::setReduceEffectsDuringInteraction(preferences,
                                           flag(Keys::kOpenglReduceEffectsDuringInteraction));
    preferences.putBoolean(Keys::kOpenglEnabled, flag(Keys::kOpenglEnabled));
    const V3D::Values read = V3D::load(preferences);
    // A flag as std::format() writes a bool: "true" or "false", as a record holds it.
    View3DValues stored{
        {std::string(Keys::kOpenglEnabled),
         std::format("{}", preferences.getBoolean(Keys::kOpenglEnabled, true))},
        {std::string(Keys::kOpenglRenderQuality),
         std::string(
             QtRocket::Test::kGuiRenderQualities.at(static_cast<std::size_t>(read.renderQuality)))},
        {std::string(Keys::kOpenglEnableAa), std::format("{}", read.antiAliasingEnabled)},
        {std::string(Keys::kOpenglEnableMsaa), std::format("{}", read.msaaEnabled)},
        {std::string(Keys::kOpenglEnableShadows), std::format("{}", read.shadowsEnabled)},
        {std::string(Keys::kOpenglEnableAmbientOcclusion),
         std::format("{}", read.ambientOcclusionEnabled)},
        {std::string(Keys::kOpenglReduceEffectsDuringInteraction),
         std::format("{}", V3D::shouldReduceEffectsDuringInteraction(preferences))},
        {std::string(Keys::kOpenglEnableRoughnessBump),
         std::format("{}", read.roughnessBumpEnabled)},
        {std::string(Keys::kOpenglShowOriginAxes), std::format("{}", read.originAxesVisible)},
        {std::string(Keys::kOpenglShowLightVisualizers),
         std::format("{}", read.lightVisualizersVisible)},
        {std::string(Keys::kOpenglShowCameraPointOfInterest),
         std::format("{}", read.cameraPointOfInterestVisible)},
        {std::string(Keys::kOpenglDragRotationSensitivity),
         QtRocket::Test::guiFloatText(read.dragRotationSensitivity)},
        {std::string(Keys::kOpenglRotateRocketOnDrag), std::format("{}", read.rotateRocketOnDrag)},
        {std::string(Keys::kOpenglScaleCaretsWithView), std::format("{}", read.caretScaleWithView)},
    };
    for (const std::string_view key : {QtRocket::Test::kGuiDefault3DBackgroundColorKey,
                                       QtRocket::Test::kGuiDefault3DTextColorKey})
    {
        const std::optional<QtRocket::Color> color = DocumentPreferences::parseColor(text(key));
        if (values.contains(key))
        {
            stored.emplace(key, color ? DocumentPreferences::stringifyColor(*color) : "?");
        }
    }
    return stored;
}

/// The records whose 3D preferences QtRocket stores in another text, as "step <n> document" or
/// "step <n> application".
[[nodiscard]] std::vector<std::string> preferencesQtRocketStoresOtherwise(
    const GuiReference& reference)
{
    std::vector<std::string> wrong;
    for (const GuiStepRecord& record : reference.steps)
    {
        const GuiDesignViewState view = designViewOf(record);
        if (documentPreferencesAsQtRocketStores(view.documentPreferences) !=
            view.documentPreferences)
        {
            wrong.push_back(std::format("step {} document", record.index));
        }
        if (applicationPreferencesAsQtRocketStores(view.applicationPreferences) !=
            view.applicationPreferences)
        {
            wrong.push_back(std::format("step {} application", record.index));
        }
    }
    return wrong;
}

// ============================================================================= the tool's fixes

/// The keys a fix's text names: its list "[a, b, c]".
[[nodiscard]] std::string fixKeysOf(const std::string& fix)
{
    const std::size_t open  = fix.find('[');
    const std::size_t close = fix.find(']', open);
    if (open == std::string::npos || close == std::string::npos)
    {
        return "(no list)";
    }
    std::string keys = fix.substr(open + 1, close - open - 1);
    std::ranges::replace(keys, ',', ' ');
    std::string single;
    for (const std::string& key : QtRocket::Strings::split(keys, ' '))
    {
        if (!key.empty())
        {
            single += (single.empty() ? "" : " ") + key;
        }
    }
    return single;
}

/// The fixes the reference lists, as "<step> bug <n>: <keys>" ("loaded" for the load's).
[[nodiscard]] std::vector<std::string> view3DRecordedToolFixes(const GuiReference& reference)
{
    std::vector<std::string> fixes;
    for (const GuiStepRecord& record : reference.steps)
    {
        for (const QtRocket::Test::GuiRecordedToolFix& fix : record.toolFixes)
        {
            fixes.push_back(
                std::format("{} bug {}: {}", record.index, fix.bug, fixKeysOf(fix.fix)));
        }
    }
    for (const QtRocket::Test::GuiRecordedToolFix& fix : reference.loadedToolFixes)
    {
        fixes.push_back(std::format("loaded bug {}: {}", fix.bug, fixKeysOf(fix.fix)));
    }
    std::ranges::sort(fixes);
    return fixes;
}

/// The fixes kGuiDesignView3DToolFixes lists for the scenario, as view3DRecordedToolFixes().
[[nodiscard]] std::vector<std::string> listedView3DToolFixes()
{
    std::vector<std::string> fixes;
    for (const QtRocket::Test::GuiDesignView3DToolFix& fix :
         QtRocket::Test::kGuiDesignView3DToolFixes)
    {
        if (fix.scenario != kGuiDesignView3DScenario)
        {
            continue;
        }
        fixes.push_back(std::format("{} bug {}: {}",
                                    fix.loaded ? std::string("loaded") : std::to_string(fix.step),
                                    fix.bug, fix.keys));
    }
    std::ranges::sort(fixes);
    return fixes;
}

/// The keys of the 3D document preferences of @p view that equal the application's defaults of
/// @p view (OpenRocket's Cancel would remove them: Figure3DPreferences.saveToDocument()), but the
/// colours (its Cancel restores those itself), in the order of kGuiDesignView3DDocumentKeys.
[[nodiscard]] std::string documentKeysAtTheDefaults(const GuiDesignViewState& view)
{
    std::string keys;
    for (const std::string_view key : QtRocket::Test::kGuiDesignView3DDocumentKeys)
    {
        const auto value = view.documentPreferences.find(key);
        if (key == DocumentPreferences::kPref3DBackgroundColor ||
            key == DocumentPreferences::kPref3DTextColor || value == view.documentPreferences.end())
        {
            continue;
        }
        const auto stored = view.applicationPreferences.find(applicationKeyOf(key));
        if (stored != view.applicationPreferences.end() &&
            stored->second == asApplicationValue(key, value->second))
        {
            keys += std::format("{}{}", keys.empty() ? "" : " ", key);
        }
    }
    return keys;
}

/// The keys of @p file's document preferences of the types integer and double (those OpenRocket's
/// loader drops: bug 126), in the file's order, separated by blanks.
[[nodiscard]] std::string numberPreferencesOf(const std::filesystem::path& file)
{
    pugi::xml_document           document;
    const std::vector<std::byte> bytes = view3DFileBytes(file);
    if (!document.load_buffer(bytes.data(), bytes.size()))
    {
        ADD_FAILURE() << "cannot read " << QtRocket::pathToUtf8(file);
        return {};
    }
    std::string keys;
    for (const pugi::xml_node pref :
         document.child("openrocket").child("docprefs").children("pref"))
    {
        const std::string_view type = pref.attribute("type").as_string();
        if (type == "integer" || type == "double")
        {
            keys += std::format("{}{}", keys.empty() ? "" : " ", pref.attribute("key").as_string());
        }
    }
    return keys;
}

/// The items of kView3DItems whose kind @p kinds does not hold.
[[nodiscard]] std::vector<std::string_view> uncoveredView3DItems(const std::set<std::string>& kinds)
{
    std::vector<std::string_view> missing;
    for (const View3DItem& item : kView3DItems)
    {
        if (!kinds.contains(std::string(item.kind)))
        {
            missing.push_back(item.item);
        }
    }
    return missing;
}

/// The decal images of @p reference's archive ("decals/<name>") whose SHA-256 is not that of
/// their copy next to rocket.ork or that of the fixture of tests/data/decals of their name (the
/// files the design-tab-edits scenario chose), as "<entry> <what>".
[[nodiscard]] std::vector<std::string> view3DDecalsNotTheirFiles(const GuiReference& reference)
{
    std::vector<std::string> wrong;
    for (const auto& [entry, sha256] : reference.archiveSha256)
    {
        if (!entry.starts_with("decals/"))
        {
            continue;
        }
        const std::filesystem::path name = QtRocket::pathFromUtf8(entry).filename();
        if (view3DFileSha256(view3DScenarioDir() / "decals" / name) != sha256)
        {
            wrong.push_back(entry + " differs from its copy");
        }
        if (view3DFileSha256(QtRocket::Test::testDataDir() / "decals" / name) != sha256)
        {
            wrong.push_back(entry + " differs from the fixture");
        }
    }
    return wrong;
}

/// The entries of @p reference's archive that state.json gives a SHA-256 of.
[[nodiscard]] std::set<std::string> view3DDigestedEntries(const GuiReference& reference)
{
    std::set<std::string> digested;
    for (const auto& [entry, sha256] : reference.archiveSha256)
    {
        digested.insert(entry);
    }
    return digested;
}

/// The configuration dialogs the records' double clicks opened, as "<step> <panel> <path>".
[[nodiscard]] std::vector<std::string> doubleClickDialogs(const GuiReference& reference)
{
    std::vector<std::string> opened;
    for (const GuiStepRecord& record : reference.steps)
    {
        const GuiDesignViewState view = designViewOf(record);
        if (view.doubleClickWindow)
        {
            opened.push_back(
                std::format("{} {} {}", record.index, *view.doubleClickWindow,
                            QtRocket::Test::guiComponentPathText(
                                view.doubleClickComponent.value_or(GuiComponentPath{}))));
        }
    }
    return opened;
}

/// The keys of @p set whose values are the application's defaults of @p defaults (a record's
/// application preferences), where View settings would store nothing.
[[nodiscard]] std::vector<std::string> valuesAtTheDefaults(const View3DValues& set,
                                                           const View3DValues& defaults)
{
    std::vector<std::string> atDefaults;
    for (const auto& [key, value] : set)
    {
        const auto stored = defaults.find(applicationKeyOf(key));
        if (stored != defaults.end() && stored->second == asApplicationValue(key, value))
        {
            atDefaults.push_back(key);
        }
    }
    return atDefaults;
}

// ================================================================================== the files

TEST(DesignView3DReferenceGolden, TheScenarioIsWellFormed)
{
    const Result<GuiScenario> loaded = loadView3DScenario();
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    EXPECT_EQ(loaded->schemaVersion, 5);
    EXPECT_FALSE(loaded->title.empty());
    ASSERT_FALSE(loaded->steps.empty());
    EXPECT_EQ(loaded->steps.front().kind, GuiStepKind::OPEN);
    EXPECT_TRUE(std::filesystem::is_regular_file(view3DOpenedFile(*loaded)));
    // It ends with the save: the file chooser of Save as, after the design information dialog.
    EXPECT_EQ(loaded->steps.back().kind, GuiStepKind::CHOOSE_FILE);
    // No file chooser of the Design tab: the design it opens holds its decal images.
    EXPECT_EQ(QtRocket::Test::guiScenarioAnswerFiles(*loaded), std::vector<std::string>{});
}

TEST(DesignView3DReferenceGolden, TheScenarioCoversTheUsersList)
{
    // U-M6-9: each 3D view and back to 2D, the clicks (plain, Shift and Ctrl building and shrinking
    // a multi-selection around bug 119, a plain click inside it, a double click, a click on
    // nothing), the zoom (a level, Zoom to fit, F), the pan toggle on and off and Escape, View
    // settings' eleven 3D controls with Save as Default and a Cancel, the Graphics page's 3D group,
    // and Save as. Every item is driven (kView3DItems).
    EXPECT_EQ(uncoveredView3DItems(coveredView3DKinds(view3DScenario(), view3DReference())),
              std::vector<std::string_view>{});
}

TEST(DesignView3DReferenceGolden, TheReaderRefusesWhatTheScenarioLeavesOut)
{
    // What the tool cannot record (no step of the scenario does it, and the reader refuses it as
    // the tool does): kView3DLeftOut.
    EXPECT_EQ(acceptedView3DSteps(kView3DLeftOut), std::vector<std::string_view>{});
}

TEST(DesignView3DReferenceGolden, TheReferenceIsTheRecordOfThisScenario)
{
    const Result<GuiScenario>  loaded    = loadView3DScenario();
    const Result<GuiReference> reference = loadView3DReferenceOf(kGuiDesignView3DScenario);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    EXPECT_EQ(reference->schemaVersion, 5);
    EXPECT_EQ(reference->scenarioFile, "scenario.json");
    EXPECT_EQ(reference->scenarioSha256, view3DFileSha256(view3DScenarioDir() / "scenario.json"))
        << "scenario.json changed after the reference was made: run "
           "tools/openrocket-gui-reference/generate.sh design-view-3d";
    EXPECT_EQ(reference->scenarioTitle, loaded->title);
    EXPECT_EQ(reference->scenarioSteps, loaded->steps.size());
    EXPECT_EQ(view3DRecordNames(*reference), view3DStepNames(*loaded));
    ASSERT_FALSE(loaded->steps.empty());
    EXPECT_EQ(reference->inputFile, loaded->steps.front().file);
    EXPECT_EQ(reference->inputSha256, view3DFileSha256(view3DOpenedFile(*loaded)))
        << "the scenario's design file changed after the reference was made";
}

TEST(DesignView3DReferenceGolden, TheInputIsTheSaveOfTheDesignTabReference)
{
    // generate.sh runs the scenario after design-tab-edits, whose save it opens: the input is the
    // document of that reference's archive, byte for byte, with the same motors and decal images.
    const GuiReference         reference = view3DReference();
    const Result<GuiReference> input = loadView3DReferenceOf(QtRocket::Test::kGuiDesignTabScenario);
    ASSERT_TRUE(input.has_value()) << input.error().toString();
    EXPECT_EQ(reference.inputFile, "tests/data/goldens/gui/design-tab-edits/rocket.ork");
    const auto document = input->archiveSha256.find("rocket.ork");
    ASSERT_NE(document, input->archiveSha256.end());
    EXPECT_EQ(reference.inputSha256, document->second);
    // The archive's entries but the document: the decal images and the thrust curves.
    const auto withoutDocument = [](const GuiReference& of) {
        auto entries = of.archiveSha256;
        entries.erase("rocket.ork");
        return entries;
    };
    EXPECT_EQ(withoutDocument(reference), withoutDocument(*input));
}

TEST(DesignView3DReferenceGolden, TheReferenceComesFromTheOpenRocketOfTheGoldens)
{
    const GuiReference         reference = view3DReference();
    const Result<GuiReference> input = loadView3DReferenceOf(QtRocket::Test::kGuiDesignTabScenario);
    ASSERT_TRUE(input.has_value()) << input.error().toString();
    const auto manifest = QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(manifest.has_value()) << manifest.error().toString();
    EXPECT_EQ(reference.openRocketCommit, manifest->openrocketCommit);
    EXPECT_EQ(reference.openRocketVersion, manifest->openrocketVersion);
    EXPECT_EQ(reference.presetDatabaseCommit, input->presetDatabaseCommit);
    EXPECT_FALSE(reference.dirty);
    EXPECT_TRUE(reference.javaVersion.starts_with("17."));
    EXPECT_EQ(reference.startup.motorSets, input->startup.motorSets);
    EXPECT_EQ(reference.startup.motors, input->startup.motors);
    EXPECT_EQ(reference.startup.presets, input->startup.presets);
}

TEST(DesignView3DReferenceGolden, TheArchiveHoldsTheDesignItsDecalImagesAndItsThrustCurves)
{
    const GuiReference reference = view3DReference();
    EXPECT_EQ(reference.referenceFile, "rocket.ork");
    EXPECT_EQ(reference.savedAs, "rocket.ork");
    EXPECT_EQ(
        view3DDigestedEntries(reference),
        std::set<std::string>(reference.archiveEntries.begin(), reference.archiveEntries.end()));
    ASSERT_EQ(reference.archiveEntries.size(), 5U);
    EXPECT_EQ(reference.archiveEntries[0], "rocket.ork");
    EXPECT_EQ(reference.archiveEntries[1], "decals/pattern.gif");
    EXPECT_EQ(reference.archiveEntries[2], "decals/small.png");
    EXPECT_TRUE(reference.archiveEntries[3].starts_with("thrustcurves/"));
    EXPECT_TRUE(reference.archiveEntries[4].starts_with("thrustcurves/"));
    const auto document = reference.archiveSha256.find("rocket.ork");
    ASSERT_NE(document, reference.archiveSha256.end());
    EXPECT_EQ(document->second, view3DFileSha256(view3DSavedFile()));
    // The decal images are byte for byte the copies next to rocket.ork (which its loaders read) and
    // the fixtures of tests/data/decals the design-tab-edits scenario chose.
    EXPECT_EQ(view3DDecalsNotTheirFiles(reference), std::vector<std::string>{});
}

TEST(DesignView3DReferenceGolden, EveryRecordHoldsItsTreeAndTheDesignView)
{
    const GuiReference reference = view3DReference();
    ASSERT_FALSE(reference.steps.empty());
    EXPECT_TRUE(reference.steps.front().saved);
    EXPECT_TRUE(reference.steps.back().saved);
    EXPECT_EQ(recordsWithoutTreeOrView(reference), std::vector<std::string>{});
}

// ================================================================================ the steps

TEST(DesignView3DReferenceGolden, EveryStepOfTheViewChangesWhatItIsFor)
{
    // A step that changes nothing would also pass a GUI that does nothing (the tool refuses such a
    // scenario: a view, a zoom level or a pan state shown already, Escape with the pan mode off);
    // this guards the committed record. A click leaves the selection QtRocket's rules give
    // (guiSelectionAfterClick(): the tool checks OpenRocket's tree against them, bugs 119 and 120);
    // View settings' Cancel leaves the design's settings as they were (bug 122's fix).
    EXPECT_EQ(wrongView3DSteps(view3DScenario(), view3DReference()), std::vector<std::string>{});
}

TEST(DesignView3DReferenceGolden, NoStepOfTheViewChangesTheDesign)
{
    // The component tree, the simulations and the undo history: a double click's dialog is closed
    // with OK and nothing typed, View settings and the Graphics page change preferences only.
    EXPECT_EQ(view3DStepsChangingTheDesign(view3DScenario(), view3DReference()),
              std::vector<std::string>{});
}

TEST(DesignView3DReferenceGolden, NoStepChangesWhatItIsNotFor)
{
    // The design view's item, the zoom selector's text, the selection and the 3D preferences change
    // only at the steps that are for them; together with EveryStepOfTheViewChangesWhatItIsFor this
    // guards every record of those members against the one before it.
    EXPECT_EQ(view3DStepsChangingWhatTheyAreNotFor(view3DScenario(), view3DReference()),
              std::vector<std::string>{});
}

TEST(DesignView3DReferenceGolden, TheCameraIsRecordedAfterTheDiscreteActionsOnly)
{
    // A 3D view chosen, a zoom level, Zoom to fit and F: OpenRocket's camera depends there only on
    // the design, the action and the 3D view's size (no drag: a drag's pixels are the platform's).
    EXPECT_EQ(misplacedCameras(view3DScenario(), view3DReference()), std::vector<std::string>{});
}

TEST(DesignView3DReferenceGolden, TheCameraFollowsTheZoom)
{
    // The first camera: the rocket fitted in the default side view of the 1022 x 600 view, ten
    // degrees of field of view, looking at the middle of the rocket (half its length, 0.4937 m, at
    // the 3D view's 20 units per metre).
    const GuiScenario  scenario  = view3DScenario();
    const GuiReference reference = view3DReference();
    EXPECT_EQ(camerasNotFollowingTheZoom(scenario, reference), std::vector<std::string>{});
    ASSERT_GT(reference.steps.size(), 1U);
    ASSERT_TRUE(designViewOf(reference.steps[1]).camera.has_value());
    const QtRocket::Test::GuiDesignViewCamera first =
        designViewOf(reference.steps[1]).camera.value_or(QtRocket::Test::GuiDesignViewCamera{});
    EXPECT_NEAR(first.fov, 10.0 * std::numbers::pi / 180.0, 1e-6);
    EXPECT_NEAR(first.lookAt[0], 20.0 * 0.49371951219512206 / 2.0, 1e-5);
}

TEST(DesignView3DReferenceGolden, TheRibbonFollowsTheView)
{
    EXPECT_EQ(ribbonsNotFollowingTheirView(view3DReference()), std::vector<std::size_t>{});
}

TEST(DesignView3DReferenceGolden, TheViewCombosAreOpenRockets)
{
    // The scenario's window was made with "Enable 3D Graphics" on (seven items with the
    // separator); a window File > New makes reads the preference when it is made (O-M6-22).
    EXPECT_EQ(viewComboItems(false),
              (std::vector<std::string>{"Top view", "Side view", "Back view"}));
    EXPECT_EQ(viewComboItems(true).size(), 7U);
    EXPECT_EQ(wrongViewCombos(view3DReference()), std::vector<std::string>{});
}

TEST(DesignView3DReferenceGolden, EveryQuestionBelongsToItsStep)
{
    EXPECT_EQ(wrongView3DQuestionOrders(view3DScenario(), view3DReference()),
              std::vector<std::string>{});
}

TEST(DesignView3DReferenceGolden, TheDoubleClickOpenedTheBodyTubesDialog)
{
    EXPECT_EQ(doubleClickDialogs(view3DReference()),
              std::vector<std::string>{"9 BodyTubeConfig Sustainer/Body Tube"});
}

// ============================================================================= the settings

TEST(DesignView3DReferenceGolden, ViewSettingsSetsAllElevenDocumentPreferences)
{
    // Step 20 (View settings' OK in 3D Finished) sets each of the eleven 3D controls away from its
    // default (the input holds no 3D document preference), so that the design and its save hold
    // all eleven: those of run 4's GUI_DOCPREFS table (GuiInteropInputs.h).
    const GuiScenario  scenario  = view3DScenario();
    const GuiReference reference = view3DReference();
    ASSERT_GT(scenario.steps.size(), 21U);
    ASSERT_GT(reference.steps.size(), 21U);
    ASSERT_TRUE(scenario.steps[20].viewSettings.has_value());
    const QtRocket::Test::GuiDisplaySettingsAnswer answer =
        scenario.steps[20].viewSettings.value_or(QtRocket::Test::GuiDisplaySettingsAnswer{});
    EXPECT_EQ(answer.button, "ok");
    const View3DValues set = documentPreferencesSetBy(answer);
    EXPECT_EQ(set.size(), QtRocket::Test::kGuiDesignView3DDocumentKeys.size());
    EXPECT_EQ(designViewOf(reference.steps[19]).documentPreferences, View3DValues{});
    EXPECT_EQ(designViewOf(reference.steps[20]).documentPreferences, set);
    // None is the application's default when it is set (else View settings would store nothing).
    EXPECT_EQ(valuesAtTheDefaults(set, designViewOf(reference.steps[19]).applicationPreferences),
              std::vector<std::string>{});
}

TEST(DesignView3DReferenceGolden, SaveAsDefaultMakesTheDesignsSettingsTheApplicationsDefaults)
{
    // Step 21: Save as Default (its question Yes, its message OK) stores the design's 3D values as
    // this computer's defaults (with the 3D colours), then Cancel: the design keeps its eleven.
    const GuiReference reference = view3DReference();
    ASSERT_GT(reference.steps.size(), 21U);
    const GuiDesignViewState after = designViewOf(reference.steps[21]);
    EXPECT_EQ(after.documentPreferences, designViewOf(reference.steps[20]).documentPreferences);
    EXPECT_EQ(documentValuesNotTheDefaults(after), std::vector<std::string>{});
    EXPECT_NE(after.applicationPreferences,
              designViewOf(reference.steps[20]).applicationPreferences);
}

TEST(DesignView3DReferenceGolden, TheGraphicsPageSetsTheApplicationsPreferences)
{
    // Step 22 turns "Enable 3D Graphics" off (the new window of step 23 offers three views), step
    // 24 on again with MSAA off, the reduce-effects box on and a drag sensitivity of 2.5 (a float
    // holds it exactly: OpenRocket stores the float widened).
    const GuiScenario  scenario  = view3DScenario();
    const GuiReference reference = view3DReference();
    EXPECT_EQ(graphicsStepsNotSetting(scenario, reference), std::vector<std::string>{});
    ASSERT_GT(reference.steps.size(), 25U);
    const View3DValues last = designViewOf(reference.steps[25]).applicationPreferences;
    EXPECT_EQ(last.at(std::string(QtRocket::PreferenceKeys::kOpenglDragRotationSensitivity)),
              "2.5");
    EXPECT_EQ(last.at(std::string(QtRocket::PreferenceKeys::kOpenglEnableMsaa)), "false");
}

TEST(DesignView3DReferenceGolden, TheRecordedPreferencesAreQtRocketsStoredValues)
{
    // The records the exit test compares QtRocket's state with: QtRocket stores each 3D document
    // preference and each application preference in the text OpenRocket's records hold.
    EXPECT_EQ(preferencesQtRocketStoresOtherwise(view3DReference()), std::vector<std::string>{});
}

// ======================================================================== the input and the save

TEST(DesignView3DReferenceGolden, TheOpenStepGivesQtRocketsLoadOfTheInput)
{
    // The exit test opens the input through QtRocket's GUI: its tree, simulations, materials and
    // settings are those OpenRocket's open step recorded (no 3D document preference).
    const GuiScenario  scenario  = view3DScenario();
    const GuiReference reference = view3DReference();
    ASSERT_FALSE(reference.steps.empty());
    const GuiStepRecord& open = reference.steps.front();
    ASSERT_TRUE(open.tree.has_value());
    View3DLoad load(view3DOpenedFile(scenario));
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    EXPECT_EQ(QtRocket::Test::warningLines(load.loaded->warnings), "");
    EXPECT_EQ(load.tree(), open.tree.value_or(std::vector<std::string>{}));
    EXPECT_EQ(load.simulations(), open.simulations);
    EXPECT_EQ(load.documentMaterials(), view3DDesignTabOf(open).documentMaterials);
    EXPECT_EQ(load.background2D(), view3DDesignTabOf(open).documentBackground);
    EXPECT_EQ(load.documentPreferences(), designViewOf(open).documentPreferences);
    EXPECT_EQ(designViewOf(open).view, QtRocket::Test::kGuiInitialView);
}

TEST(DesignView3DReferenceGolden, TheSavedDesignLoadsWithoutWarnings)
{
    View3DLoad load(view3DSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    EXPECT_EQ(QtRocket::Test::warningLines(load.loaded->warnings), "");
}

TEST(DesignView3DReferenceGolden, TheSavedDesignLoadsIntoOpenRocketsState)
{
    // designFileState() with the document preferences: their count ("docprefs=13") holds the level
    // of detail through the tool's fix of bug 126, as QtRocket's loader keeps it.
    const GuiReference             reference = view3DReference();
    GuiReferenceEnvironment        environment(GuiReferenceEnvironment::Databases::BUNDLED);
    const std::vector<std::string> state =
        QtRocket::Test::designFileState(environment.get(), view3DSavedFile(),
                                        QtRocket::Test::StateDetail::WITH_DOCUMENT_PREFERENCES);
    const std::vector<std::string_view> expected(reference.loadedLines.begin(),
                                                 reference.loadedLines.end());
    EXPECT_EQ(QtRocket::Test::firstDifference(expected, state), "");
    EXPECT_FALSE(std::ranges::any_of(
        reference.loadedLines, [](const std::string& line) { return line.starts_with("W "); }));
}

TEST(DesignView3DReferenceGolden, TheSavedDesignHasOpenRocketsMassesAndLength)
{
    const GuiReference reference = view3DReference();
    View3DLoad         load(view3DSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    const std::vector<std::string_view> expected(reference.loadedNumbers.begin(),
                                                 reference.loadedNumbers.end());
    EXPECT_EQ(QtRocket::Test::wrongNumbers(
                  expected, QtRocket::Test::massAndLength(load.loaded->document->getRocket())),
              "");
}

TEST(DesignView3DReferenceGolden, TheReloadIsTheSavedRocket)
{
    // kGuiDesignView3DReloadChanges: none (the input's reload took the fin set's root chord and tab
    // already, and no step changes the rocket).
    const GuiReference reference = view3DReference();
    ASSERT_FALSE(reference.steps.empty());
    ASSERT_TRUE(reference.steps.back().tree.has_value());
    EXPECT_TRUE(QtRocket::Test::guiReloadChanges(kGuiDesignView3DScenario).empty());
    View3DLoad load(view3DSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    std::string                    problems;
    const std::vector<std::string> reloaded = QtRocket::Test::guiReloadedTree(
        reference.steps.back().tree.value_or(std::vector<std::string>{}),
        QtRocket::Test::guiReloadChanges(kGuiDesignView3DScenario), problems);
    EXPECT_EQ(problems, "");
    EXPECT_EQ(load.tree(), reloaded);
    EXPECT_EQ(load.tree(), reference.steps.front().tree.value_or(std::vector<std::string>{}));
}

TEST(DesignView3DReferenceGolden, TheReloadHasTheSettingsOfTheLastRecord)
{
    // The simulations, the 2D background and all eleven 3D document preferences of the last record,
    // in QtRocket's load as in the load the reference recorded (with the tool's fix of bug 126:
    // OpenRocket's own drops the level of detail).
    const GuiReference reference = view3DReference();
    ASSERT_FALSE(reference.steps.empty());
    View3DLoad load(view3DSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    const GuiStepRecord&     last = reference.steps.back();
    const GuiDesignViewState view = designViewOf(last);
    EXPECT_EQ(load.simulations(), last.simulations);
    EXPECT_EQ(load.background2D(), view3DDesignTabOf(last).documentBackground);
    EXPECT_EQ(view.documentPreferences.size(), QtRocket::Test::kGuiDesignView3DDocumentKeys.size());
    EXPECT_EQ(load.documentPreferences(), view.documentPreferences);
    EXPECT_EQ(reference.loadedDocumentPreferences, view.documentPreferences);
}

// ============================================================================= the tool's fixes

TEST(DesignView3DReferenceGolden, TheToolsFixesAreThoseTheListNames)
{
    // The records are OpenRocket's with QtRocket's fixes of bugs 122 (View settings' Cancel) and
    // 126 (the reload's level of detail): kGuiDesignView3DToolFixes names every place where one
    // shows, and the keys each fix's text names.
    EXPECT_EQ(view3DRecordedToolFixes(view3DReference()), listedView3DToolFixes());
}

TEST(DesignView3DReferenceGolden, TheFixOfBug122NamesTheSettingsAtTheDefaults)
{
    // OpenRocket's Cancel of step 21 writes the design's 3D settings back through
    // saveToDocument(), which removes those equal to the defaults Save as Default had just stored:
    // the nine values (its Cancel puts the colours back itself). The fix names exactly those, and
    // the record keeps them all.
    const GuiScenario  scenario  = view3DScenario();
    const GuiReference reference = view3DReference();
    ASSERT_GT(reference.steps.size(), 21U);
    ASSERT_GT(scenario.steps.size(), 21U);
    EXPECT_EQ(
        scenario.steps[21].viewSettings.value_or(QtRocket::Test::GuiDisplaySettingsAnswer{}).button,
        "cancel");
    const GuiStepRecord& cancel = reference.steps[21];
    ASSERT_EQ(cancel.toolFixes.size(), 1U);
    EXPECT_EQ(cancel.toolFixes[0].bug, 122);
    EXPECT_EQ(fixKeysOf(cancel.toolFixes[0].fix), documentKeysAtTheDefaults(designViewOf(cancel)));
}

TEST(DesignView3DReferenceGolden, TheFixOfBug126NamesTheSavesNumberPreferences)
{
    // OpenRocket's saver writes the level of detail with type="integer", which its loader drops:
    // the fix of the load names the save's integer and double preferences.
    const GuiReference reference = view3DReference();
    ASSERT_EQ(reference.loadedToolFixes.size(), 1U);
    EXPECT_EQ(reference.loadedToolFixes[0].bug, 126);
    EXPECT_EQ(fixKeysOf(reference.loadedToolFixes[0].fix), numberPreferencesOf(view3DSavedFile()));
    EXPECT_EQ(numberPreferencesOf(view3DSavedFile()), DocumentPreferences::kPref3DRenderQuality);
}

// ================================================================================= the reader

/// The step @p at of @p scenario; a test failure and an empty step when it has none.
[[nodiscard]] GuiScenarioStep view3DStepAt(const Result<GuiScenario>& scenario, std::size_t at)
{
    if (!scenario || at >= scenario->steps.size())
    {
        ADD_FAILURE() << "no step " << at;
        return {};
    }
    return scenario->steps[at];
}

/// The click of @p step; a test failure and an empty click when it has none.
[[nodiscard]] GuiClick3D clickOf(const GuiScenarioStep& step)
{
    if (!step.click3D)
    {
        ADD_FAILURE() << "step " << step.index << " is no click";
        return {};
    }
    return *step.click3D;
}

TEST(GuiScenarioReaderV5, ReadsTheStepsOfTheDesignView)
{
    const Result<GuiScenario> parsed = QtRocket::Test::parseGuiScenario(scenarioV5(
        R"({"step": "click3D", "path": ["Sustainer", "Nose Cone"]},
           {"step": "click3D", "path": ["Sustainer", "Body Tube"], "with": "shift"},
           {"step": "click3D", "path": ["Sustainer", "Body Tube"], "with": "ctrl"},
           {"step": "click3D", "path": null},
           {"step": "click3D", "path": ["Sustainer", "Body Tube"], "double": true, "answer": {"button": "ok"}},
           {"step": "zoomLevel", "item": "150%"},
           {"step": "zoomToFit"},
           {"step": "key", "key": "F"},
           {"step": "panView", "checked": true},
           {"step": "key", "key": "Escape"},
           {"step": "graphics", "answer": {"edits": [
             {"field": "enableGL", "checked": false},
             {"field": "renderQualityCombo", "item": "LOW"},
             {"field": "dragSensitivitySpinner", "text": "5"}], "button": "ok"}},
           {"step": "newWindow"},
           {"step": "selectView", "item": "Top view"})"));
    ASSERT_TRUE(parsed.has_value()) << parsed.error().toString();
    EXPECT_EQ(parsed->schemaVersion, 5);
    EXPECT_EQ(view3DStepAt(parsed, 1).item, "3D Figure");
    EXPECT_EQ(clickOf(view3DStepAt(parsed, 2)).path,
              (GuiComponentPath{{.name = "Sustainer", .occurrence = 1},
                                {.name = "Nose Cone", .occurrence = 1}}));
    EXPECT_EQ(clickOf(view3DStepAt(parsed, 3)).with, "shift");
    EXPECT_EQ(clickOf(view3DStepAt(parsed, 4)).with, "ctrl");
    EXPECT_FALSE(clickOf(view3DStepAt(parsed, 5)).path.has_value());
    const GuiClick3D twice = clickOf(view3DStepAt(parsed, 6));
    EXPECT_TRUE(twice.doubleClick);
    EXPECT_EQ(twice.dialogButton, "ok");
    EXPECT_EQ(view3DStepAt(parsed, 7).item, "150%");
    EXPECT_EQ(view3DStepAt(parsed, 9).key, "F");
    EXPECT_TRUE(view3DStepAt(parsed, 10).checked);
    EXPECT_EQ(view3DStepAt(parsed, 11).key, "Escape");
    const GuiScenarioStep graphics = view3DStepAt(parsed, 12);
    ASSERT_TRUE(graphics.graphics.has_value());
    const std::vector<QtRocket::Test::GuiGraphicsEdit> edits =
        graphics.graphics.value_or(QtRocket::Test::GuiGraphicsAnswer{}).edits;
    ASSERT_EQ(edits.size(), 3U);
    EXPECT_FALSE(edits[0].checked);
    EXPECT_EQ(edits[1].item, "LOW");
    EXPECT_EQ(edits[2].text, "5");
    // The questions: the Graphics page alone; a double click's dialog is no question.
    EXPECT_EQ(view3DQuestionKindNames(QtRocket::Test::guiDesignStepQuestions(graphics)),
              std::vector<std::string_view>{"graphics"});
    EXPECT_EQ(
        view3DQuestionKindNames(QtRocket::Test::guiDesignStepQuestions(view3DStepAt(parsed, 6))),
        std::vector<std::string_view>{});
    EXPECT_TRUE(QtRocket::Test::isGuiViewStep(view3DStepAt(parsed, 14).kind));
}

TEST(GuiScenarioReaderV5, ReadsViewSettings3DControls)
{
    const Result<GuiScenario> parsed = QtRocket::Test::parseGuiScenario(scenarioV5(
        R"({"step": "viewSettings", "answer": {"edits": [
             {"field": "color3DButton", "color": {"rgb": [1, 2, 3], "button": "ok"}},
             {"field": "reset3DTextButton", "click": true},
             {"field": "renderQualityCombo", "item": "MEDIUM"},
             {"field": "scaleCaretsCheckBox", "checked": true}], "button": "ok"}})"));
    ASSERT_TRUE(parsed.has_value()) << parsed.error().toString();
    const GuiScenarioStep view = view3DStepAt(parsed, 2);
    ASSERT_TRUE(view.viewSettings.has_value());
    const std::vector<QtRocket::Test::GuiDisplayEdit> edits =
        view.viewSettings.value_or(QtRocket::Test::GuiDisplaySettingsAnswer{}).edits;
    ASSERT_EQ(edits.size(), 4U);
    EXPECT_EQ(edits[0].kind, QtRocket::Test::GuiDisplayEditKind::COLOR);
    EXPECT_EQ(edits[1].kind, QtRocket::Test::GuiDisplayEditKind::RESET);
    EXPECT_EQ(edits[2].kind, QtRocket::Test::GuiDisplayEditKind::ITEM);
    EXPECT_EQ(edits[2].item, "MEDIUM");
    EXPECT_EQ(edits[3].kind, QtRocket::Test::GuiDisplayEditKind::CHECK);
    EXPECT_TRUE(edits[3].checked);
    EXPECT_EQ(view3DQuestionKindNames(QtRocket::Test::guiDesignStepQuestions(view)),
              (std::vector<std::string_view>{"displaySettings", "color"}));
}

/// A click on @p path (nullopt: on nothing) with the key @p with held ("" for none), a double
/// click (closed with OK) when @p twice.
[[nodiscard]] GuiClick3D view3DClick(const std::optional<GuiComponentPath>& path,
                                     std::string_view with = "", bool twice = false)
{
    return {.path         = path,
            .with         = std::string(with),
            .doubleClick  = twice,
            .dialogButton = twice ? "ok" : ""};
}

TEST(GuiScenarioReaderV5, FollowsTheSelectionByQtRocketsRules)
{
    // guiSelectionAfterClick(): bugs 119 and 120 fixed.
    const GuiComponentPath nose{{.name = "Sustainer", .occurrence = 1},
                                {.name = "Nose Cone", .occurrence = 1}};
    const GuiComponentPath tube{{.name = "Sustainer", .occurrence = 1},
                                {.name = "Body Tube", .occurrence = 1}};
    using Selection = std::vector<GuiComponentPath>;
    using QtRocket::Test::guiSelectionAfterClick;
    EXPECT_EQ(guiSelectionAfterClick({}, view3DClick(nose)), Selection{nose});
    EXPECT_EQ(guiSelectionAfterClick({nose, tube}, view3DClick(tube)), (Selection{nose, tube}));
    EXPECT_EQ(guiSelectionAfterClick({tube}, view3DClick(nose)), Selection{nose});
    EXPECT_EQ(guiSelectionAfterClick({nose}, view3DClick(tube, "shift")), (Selection{nose, tube}));
    EXPECT_EQ(guiSelectionAfterClick({nose, tube}, view3DClick(nose, "ctrl")), Selection{tube});
    EXPECT_EQ(guiSelectionAfterClick({nose, tube}, view3DClick(std::nullopt)), Selection{});
    EXPECT_EQ(guiSelectionAfterClick({nose, tube}, view3DClick(tube, "", true)), Selection{tube});
}

/// Steps of version 5 that the tool refuses (after the open step and "3D Figure"): a form its
/// reader refuses (Scenario.click3D, the keys, the lists of the view combo and the zoom selector,
/// the Graphics page's edits), the rules of DesignView3D a scenario shows (a 3D view needed, a
/// view, pan state or Escape that changes nothing, bug 119), and bugs 123 and 124.
constexpr std::array<std::string_view, 22> kRefusedView3DSteps{
    R"({"step": "click3D", "path": ["Sustainer"], "with": "alt"})",
    R"({"step": "click3D", "path": ["Sustainer"], "with": ""})",
    R"({"step": "click3D", "path": ["Sustainer"], "double": false})",
    R"({"step": "click3D", "path": ["Sustainer"], "double": true})",
    R"({"step": "click3D", "path": ["Sustainer"], "answer": {"button": "ok"}})",
    R"({"step": "click3D", "path": ["Sustainer"], "with": "shift", "double": true, "answer": {"button": "ok"}})",
    R"({"step": "click3D", "path": null, "double": true, "answer": {"button": "ok"}})",
    R"({"step": "click3D", "path": ["Sustainer"], "double": true, "answer": {"button": "cancel"}})",
    R"({"step": "click3D", "with": "ctrl"})",
    R"({"step": "selectView", "item": "3D View"})",
    R"({"step": "selectView", "item": "3D Figure"})",
    R"({"step": "zoomLevel", "item": "120%"})",
    R"j({"step": "zoomLevel", "item": "100% (fit)"})j",
    R"({"step": "key", "key": "Escape"})",
    R"({"step": "panView", "checked": false})",
    R"({"step": "selectView", "item": "Side view"}, {"step": "zoomToFit"})",
    R"({"step": "selectView", "item": "Back view"}, {"step": "panView", "checked": true})",
    R"({"step": "panView", "checked": true}, {"step": "selectView", "item": "Side view"}, {"step": "selectView", "item": "3D Finished"}, {"step": "key", "key": "Escape"})",
    R"({"step": "graphics", "answer": {"edits": [{"field": "enableGL", "item": "x"}], "button": "ok"}})",
    R"({"step": "graphics", "answer": {"edits": [{"field": "dragSensitivitySpinner", "text": "0.01"}], "button": "ok"}})",
    R"({"step": "viewSettings", "answer": {"edits": [{"field": "renderQualityCombo", "item": "ULTRA"}], "button": "ok"}})",
    R"({"step": "edit"}, {"step": "click3D", "path": ["Sustainer"]}, {"step": "ok"})",
};

TEST(GuiScenarioReaderV5, RefusesWhatTheToolRefuses)
{
    EXPECT_EQ(acceptedView3DSteps(kRefusedView3DSteps), std::vector<std::string_view>{});
    // The steps of version 5 and View settings' 3D controls in version 4; an unknown version.
    EXPECT_NE(scenarioErrorV5(R"({"schema": "gui-scenario", "schemaVersion": 4, "title": "t",
        "steps": [{"step": "open", "file": "a.ork"}, {"step": "newWindow"}]})"),
              "");
    EXPECT_NE(scenarioErrorV5(R"({"schema": "gui-scenario", "schemaVersion": 4, "title": "t",
        "steps": [{"step": "open", "file": "a.ork"}, {"step": "viewSettings", "answer": {"edits":
        [{"field": "originAxesCheckBox", "checked": true}], "button": "ok"}}]})"),
              "");
    // An unknown version (7: this was version 6 until version 6, the analysis tools, became a
    // known version, analysis_tools_reference_golden_tests.cpp).
    EXPECT_NE(scenarioErrorV5(R"({"schema": "gui-scenario", "schemaVersion": 7, "title": "t",
        "steps": [{"step": "open", "file": "a.ork"}]})"),
              "");
    // A click needs a 3D view: the window opens on Side view.
    EXPECT_NE(scenarioErrorV5(R"({"schema": "gui-scenario", "schemaVersion": 5, "title": "t",
        "steps": [{"step": "open", "file": "a.ork"}, {"step": "click3D", "path": null}]})"),
              "");
}

TEST(GuiScenarioReaderV5, TakesWhatTheToolTakes)
{
    // A Shift+click on the one selected component (no multi-selection: bug 119 needs several), a
    // Ctrl+click on a selected component of several, the pan mode on again after a 2D view turned
    // it off, a 3D view after another, the Graphics page's edits without a 3D view, and the save.
    EXPECT_EQ(scenarioErrorV5(scenarioV5(
                  R"({"step": "click3D", "path": ["Sustainer", "Nose Cone"]},
                     {"step": "click3D", "path": ["Sustainer", "Nose Cone"], "with": "shift"},
                     {"step": "click3D", "path": ["Sustainer", "Nose Cone"], "with": "shift"},
                     {"step": "click3D", "path": ["Sustainer", "Body Tube"], "with": "ctrl"},
                     {"step": "click3D", "path": ["Sustainer", "Body Tube"], "with": "ctrl"},
                     {"step": "panView", "checked": true},
                     {"step": "selectView", "item": "Side view"},
                     {"step": "graphics", "answer": {"edits": [{"field": "enableMSAA", "checked": false}], "button": "ok"}},
                     {"step": "selectView", "item": "3D Unfinished"},
                     {"step": "panView", "checked": true},
                     {"step": "selectView", "item": "3D Finished"},
                     {"step": "key", "key": "Escape"},
                     {"step": "saveAs"}, {"step": "ok"}, {"step": "chooseFile", "file": "rocket"})")),
              "");
}

// =================================================================== comparing a GUI's records

/// The record of step @p step of @p reference; a test failure and an empty record when it has
/// none.
[[nodiscard]] GuiStepRecord view3DRecordAt(const GuiReference& reference, std::size_t step)
{
    if (step >= reference.steps.size())
    {
        ADD_FAILURE() << "the reference has no step " << step;
        return {};
    }
    return reference.steps[step];
}

TEST(GuiRecordComparisonV5, ARecordAgreesWithItself)
{
    std::vector<std::size_t> differing;
    for (const GuiStepRecord& record : view3DReference().steps)
    {
        if (!QtRocket::Test::guiRecordDifferences(record, record).empty())
        {
            differing.push_back(record.index);
        }
    }
    EXPECT_EQ(differing, std::vector<std::size_t>{});
}

/// @p record with its design view changed by @p change.
[[nodiscard]] GuiStepRecord withDesignView(GuiStepRecord                                   record,
                                           const std::function<void(GuiDesignViewState&)>& change)
{
    GuiDesignViewState view = designViewOf(record);
    change(view);
    record.designView = std::move(view);
    return record;
}

// Changes of a record of version 5, each of one member.
[[nodiscard]] GuiStepRecord changeTheView(GuiStepRecord record)
{
    return withDesignView(std::move(record),
                          [](GuiDesignViewState& view) { view.view = "Top view"; });
}
[[nodiscard]] GuiStepRecord dropAViewItem(GuiStepRecord record)
{
    return withDesignView(std::move(record), [](GuiDesignViewState& view) {
        if (!view.views.empty())
        {
            view.views.pop_back();
        }
    });
}
[[nodiscard]] GuiStepRecord changeTheZoom(GuiStepRecord record)
{
    return withDesignView(std::move(record),
                          [](GuiDesignViewState& view) { view.ribbon.zoom = "75%"; });
}
[[nodiscard]] GuiStepRecord toggleThePan(GuiStepRecord record)
{
    return withDesignView(std::move(record), [](GuiDesignViewState& view) {
        view.ribbon.panSelected = !view.ribbon.panSelected;
    });
}
[[nodiscard]] GuiStepRecord resizeTheCanvas(GuiStepRecord record)
{
    return withDesignView(std::move(record),
                          [](GuiDesignViewState& view) { view.canvas[1] += 20; });
}
[[nodiscard]] GuiStepRecord dropTheCamera(GuiStepRecord record)
{
    return withDesignView(std::move(record), [](GuiDesignViewState& view) { view.camera.reset(); });
}
[[nodiscard]] GuiStepRecord moveTheCamera(GuiStepRecord record)
{
    return withDesignView(std::move(record), [](GuiDesignViewState& view) {
        if (view.camera)
        {
            view.camera->distance *= 1.0 + (2 * QtRocket::Test::kSceneValueTolerance);
        }
    });
}
[[nodiscard]] GuiStepRecord unfitTheCamera(GuiStepRecord record)
{
    return withDesignView(std::move(record), [](GuiDesignViewState& view) {
        if (view.camera)
        {
            view.camera->fitting = !view.camera->fitting;
        }
    });
}
[[nodiscard]] GuiStepRecord openADialog(GuiStepRecord record)
{
    return withDesignView(std::move(record), [](GuiDesignViewState& view) {
        view.doubleClickWindow = "NoseConeConfig";
    });
}
[[nodiscard]] GuiStepRecord makeANewWindow(GuiStepRecord record)
{
    return withDesignView(std::move(record), [](GuiDesignViewState& view) {
        view.newWindowViews = std::vector<std::string>{"Side view"};
    });
}
[[nodiscard]] GuiStepRecord changeADocumentPreference(GuiStepRecord record)
{
    return withDesignView(std::move(record), [](GuiDesignViewState& view) {
        view.documentPreferences[std::string(DocumentPreferences::kPref3DShadowsEnabled)] = "x";
    });
}
[[nodiscard]] GuiStepRecord changeAnApplicationPreference(GuiStepRecord record)
{
    return withDesignView(std::move(record), [](GuiDesignViewState& view) {
        view.applicationPreferences[std::string(QtRocket::PreferenceKeys::kOpenglEnableMsaa)] = "x";
    });
}

/// A change of a record.
using View3DRecordChange = GuiStepRecord (*)(GuiStepRecord);

/// The numbers of differences guiRecordDifferences() finds between @p record and its changes by
/// @p changes.
[[nodiscard]] std::vector<std::size_t> view3DDifferenceCounts(
    const GuiStepRecord& record, std::span<const View3DRecordChange> changes)
{
    std::vector<std::size_t> counts;
    counts.reserve(changes.size());
    for (const View3DRecordChange change : changes)
    {
        counts.push_back(QtRocket::Test::guiRecordDifferences(record, change(record)).size());
    }
    return counts;
}

TEST(GuiRecordComparisonV5, EveryMemberOfTheDesignViewIsCompared)
{
    // Step 11: the zoom level 150 % in 3D Unfinished, with its camera.
    const GuiStepRecord record = view3DRecordAt(view3DReference(), 11);
    ASSERT_TRUE(designViewOf(record).camera.has_value());
    constexpr std::array<View3DRecordChange, 12> kChanges{changeTheView,
                                                          dropAViewItem,
                                                          changeTheZoom,
                                                          toggleThePan,
                                                          resizeTheCanvas,
                                                          dropTheCamera,
                                                          moveTheCamera,
                                                          unfitTheCamera,
                                                          openADialog,
                                                          makeANewWindow,
                                                          changeADocumentPreference,
                                                          changeAnApplicationPreference};
    EXPECT_EQ(view3DDifferenceCounts(record, kChanges),
              std::vector<std::size_t>(kChanges.size(), 1U));
}

/// @p record with its camera's every float moved by @p relative of itself (at least @p relative).
[[nodiscard]] GuiStepRecord shiftTheCamera(GuiStepRecord record, double relative)
{
    return withDesignView(std::move(record), [relative](GuiDesignViewState& view) {
        if (!view.camera)
        {
            return;
        }
        QtRocket::Test::GuiDesignViewCamera& camera = *view.camera;
        const auto                           shift  = [relative](double& value) {
            value += relative * std::max(1.0, std::abs(value));
        };
        shift(camera.angleX);
        shift(camera.angleY);
        shift(camera.distance);
        shift(camera.fov);
        std::ranges::for_each(camera.lookAt, shift);
        shift(camera.zoomScale);
    });
}

TEST(GuiRecordComparisonV5, TheCameraIsComparedWithTheScenesTolerance)
{
    // The figure3d-scene family's tolerance (O-M6-12): within kSceneValueTolerance max(1, |v|) the
    // same; beyond it, each of the eight floats a difference of its own.
    const GuiStepRecord record = view3DRecordAt(view3DReference(), 1);
    ASSERT_TRUE(designViewOf(record).camera.has_value());
    EXPECT_EQ(QtRocket::Test::guiRecordDifferences(
                  record, shiftTheCamera(record, QtRocket::Test::kSceneValueTolerance / 2)),
              std::vector<std::string>{});
    EXPECT_EQ(QtRocket::Test::guiRecordDifferences(
                  record, shiftTheCamera(record, QtRocket::Test::kSceneValueTolerance * 2))
                  .size(),
              8U);
}

/// @p record with the first question's 3D controls of View settings or Graphics page as its
/// answer left them changed.
[[nodiscard]] GuiStepRecord changeThe3DDialog(GuiStepRecord record)
{
    if (record.questions.empty())
    {
        return record;
    }
    GuiQuestion& question = record.questions.front();
    if (question.displayAnswered.view3D)
    {
        question.displayAnswered.view3D->scaleCarets =
            !question.displayAnswered.view3D->scaleCarets;
    }
    question.graphicsAnswered.sensitivity += '0';
    return record;
}

TEST(GuiRecordComparisonV5, TheDialogsOfVersion5AreCompared)
{
    // Step 20: View settings with its 3D controls; step 24: the Graphics page.
    const GuiReference  reference = view3DReference();
    const GuiStepRecord view      = view3DRecordAt(reference, 20);
    const GuiStepRecord graphics  = view3DRecordAt(reference, 24);
    EXPECT_EQ(QtRocket::Test::guiRecordDifferences(view, changeThe3DDialog(view)).size(), 1U);
    EXPECT_EQ(QtRocket::Test::guiRecordDifferences(graphics, changeThe3DDialog(graphics)).size(),
              1U);
    // The tool's fixes are not compared: they tell where the record came from.
    GuiStepRecord fixed = view3DRecordAt(reference, 21);
    EXPECT_FALSE(fixed.toolFixes.empty());
    const GuiStepRecord original = fixed;
    fixed.toolFixes.clear();
    EXPECT_EQ(QtRocket::Test::guiRecordDifferences(original, fixed), std::vector<std::string>{});
}

}  // namespace
