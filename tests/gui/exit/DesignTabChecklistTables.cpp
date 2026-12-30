#include "exit/DesignTabChecklistTables.h"

#include <array>
#include <string_view>

#include "exit/DesignTabChecklist.h"

namespace QtRocket::Gui::Test
{

namespace
{

using F = ChecklistField;

// The rows' reasons name the plan's milestone still to come (Milestone 9: the releases and the bug
// report) and docs/gui-differences.md ("Not in QtRocket yet" lists what is not planned: "out").
// The rows of the milestones done are gone. Milestone 6's: QtRocket has its 3D views, whose
// surfaces DesignTabChecklistGolden walks in a window switched to "3D Figure"
// (design_tab_checklist_exit_tests.cpp, run 4's E3). Milestone 7's: it has its analysis tools, and
// the Tools menu's Component analysis, Rocket optimization and Custom expressions are served.
// Milestone 8's: the File menu has every item, and each is served, Import > RockSim, Export as >
// RockSim, Export as > SVG and Print design info; the components' popup and the configuration
// dialog's menu have their Export as SVG with its separator, and only Export as OBJ stays out.

// What QtRocket does not have: until a later milestone, or for good ("out"). A row's entry takes
// the entries inside it along (a menu's items, a tab's widgets), unless they have rows of their
// own.
constexpr std::array kAbsent{
    // The File menu: Import and Export as without the formats that are not planned.
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.file/menu:main.menu.file.import/"
                                  "item:main.menu.file.import.RASAero",
                     .milestone = "out",
                     .reason    = "RASAero import is not planned"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.file/menu:main.menu.file.exportAs/"
                                  "item:main.menu.file.exportAs.RASAero",
                     .milestone = "out",
                     .reason    = "RASAero export is not planned"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.file/menu:main.menu.file.exportAs/"
                                  "item:main.menu.file.exportAs.WavefrontOBJ",
                     .milestone = "out",
                     .reason    = "Wavefront OBJ export is not planned"},
    ChecklistAbsence{
        .pattern   = "*/menubar/menu:main.menu.file/menu:main.menu.file.openExample/separator:#3",
        .milestone = "out",
        .reason =
            "OpenRocket bug 11 (decision U4 of Milestone 2): \"3D printable nose cone and fins\" "
            "is with the basic rockets, where OpenRocket's exact match of its order list puts it "
            "last, after a separator of its own (main/ExampleDesigns.h)"},
    // The Tools menu: Component analysis, Rocket optimization and Custom expressions are served.
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.tools/item:PhotoFrame.title",
                     .milestone = "out",
                     .reason    = "Photo Studio is not planned"},
    // The Help menu: License and About alone, without separators.
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.help/item:main.menu.help.tours",
                     .milestone = "out",
                     .reason    = "guided tours are not planned"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.help/item:main.menu.help.documentation",
                     .milestone = "out",
                     .reason    = "the online documentation is not planned"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.help/item:main.menu.help.bugReport",
                     .milestone = "M9",
                     .reason    = "Bug report comes with Milestone 9"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.help/item:main.menu.help.debugLog",
                     .milestone = "out",
                     .reason    = "the debug log is not planned"},
    ChecklistAbsence{.pattern = "*/menubar/menu:main.menu.help/item:main.menu.help.checkForUpdates",
                     .milestone = "out",
                     .reason    = "update checks are not planned"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.help/separator:",
                     .milestone = "out",
                     .reason    = "the separator between the online documentation and Bug report, "
                                  "which QtRocket leaves out"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.help/separator:#2",
                     .milestone = "M9",
                     .reason    = "the separator before License comes back with Bug report "
                                  "(Milestone 9), which it then follows"},
    // The tree's popup and the configuration dialog's header menu (O-M5-18): the separator before
    // the exports is followed by Export as SVG alone.
    ChecklistAbsence{.pattern   = "*/popup/item:RocketActions.ExportOBJAct.ExportOBJ",
                     .milestone = "out",
                     .reason    = "Wavefront OBJ export is not planned"},
    ChecklistAbsence{.pattern   = "*/config/*/kebab:/item:RocketActions.ExportOBJAct.ExportOBJ",
                     .milestone = "out",
                     .reason    = "Wavefront OBJ export is not planned"},
    // The preferences: the UI page's font style and spacing (U-M5-4).
    ChecklistAbsence{
        .pattern   = "new/preferences/tabs:/tab:pref.dlg.tab.UI/label:generalprefs.lbl.FontStyle",
        .milestone = "out",
        .reason    = "the user's decision U-M5-4: no font style"},
    ChecklistAbsence{.pattern   = "new/preferences/tabs:/tab:pref.dlg.tab.UI/combo:Regular",
                     .milestone = "out",
                     .reason    = "the user's decision U-M5-4: no font style"},
    ChecklistAbsence{.pattern   = "new/preferences/tabs:/tab:pref.dlg.tab.UI/"
                                  "label:generalprefs.lbl.CharacterSpacing",
                     .milestone = "out",
                     .reason    = "the user's decision U-M5-4: no character spacing"},
    ChecklistAbsence{.pattern = "new/preferences/tabs:/tab:pref.dlg.tab.UI/spinner:UIFontTracking",
                     .milestone = "out",
                     .reason    = "the user's decision U-M5-4: no character spacing"},
    // About: OpenRocket's address line.
    ChecklistAbsence{
        .pattern   = "new/dialog/about/field:http://openrocket.info/",
        .milestone = "out",
        .reason = "QtRocket publishes no address; About shows OpenRocket's credit without a link "
                  "(the open point of run 3's I4 for the user)"},
};

// What QtRocket shows otherwise.
constexpr std::array kChanged{
    // The configuration dialog's header menu: Export as SVG is enabled by the window's selection
    // (RocketActions' rule, as OpenRocket's ExportSVGAction), not by the dialog's component. The
    // pins' probe opened every dialog with the stage selected, whose subtree draws parts, so its
    // item is enabled in all of them; QtRocket's walk selects the dialog's component and then
    // chooses Edit, as a user does, so the item is disabled in the six dialogs whose component
    // draws no part itself or below it.
    ChecklistChange{
        .pattern = "new/config/Parachute/kebab:/item:RocketActions.ExportSVGAct.ExportSVG",
        .field   = F::ENABLED,
        .shown   = "false",
        .reason  = "Export as SVG follows the window's selection: OpenRocket's probe kept the "
                   "stage selected while it walked this dialog, and QtRocket's walk "
                   "(editSelection()) selects the dialog's own component, a parachute, which draws "
                   "no part of the SVG export (main/RocketActions.h)"},
    ChecklistChange{
        .pattern = "new/config/Streamer/kebab:/item:RocketActions.ExportSVGAct.ExportSVG",
        .field   = F::ENABLED,
        .shown   = "false",
        .reason  = "Export as SVG follows the window's selection: OpenRocket's probe kept the "
                   "stage selected while it walked this dialog, and QtRocket's walk "
                   "(editSelection()) selects the dialog's own component, a streamer, which draws "
                   "no part of the SVG export (main/RocketActions.h)"},
    ChecklistChange{
        .pattern = "new/config/ShockCord/kebab:/item:RocketActions.ExportSVGAct.ExportSVG",
        .field   = F::ENABLED,
        .shown   = "false",
        .reason  = "Export as SVG follows the window's selection: OpenRocket's probe kept the "
                   "stage selected while it walked this dialog, and QtRocket's walk "
                   "(editSelection()) selects the dialog's own component, a shock cord, which draws "
                   "no part of the SVG export (main/RocketActions.h)"},
    ChecklistChange{
        .pattern = "new/config/MassComponent/kebab:/item:RocketActions.ExportSVGAct.ExportSVG",
        .field   = F::ENABLED,
        .shown   = "false",
        .reason =
            "Export as SVG follows the window's selection: OpenRocket's probe kept the "
            "stage selected while it walked this dialog, and QtRocket's walk "
            "(editSelection()) selects the dialog's own component, a mass component, which draws "
            "no part of the SVG export (main/RocketActions.h)"},
    ChecklistChange{
        .pattern = "new/config/ParallelStage/kebab:/item:RocketActions.ExportSVGAct.ExportSVG",
        .field   = F::ENABLED,
        .shown   = "false",
        .reason  = "Export as SVG follows the window's selection: OpenRocket's probe kept the "
                   "stage selected while it walked this dialog, and QtRocket's walk "
                   "(editSelection()) selects the dialog's own component, an empty booster set, "
                   "which draws "
                   "no part of the SVG export (main/RocketActions.h)"},
    ChecklistChange{
        .pattern = "new/config/PodSet/kebab:/item:RocketActions.ExportSVGAct.ExportSVG",
        .field   = F::ENABLED,
        .shown   = "false",
        .reason =
            "Export as SVG follows the window's selection: OpenRocket's probe kept the "
            "stage selected while it walked this dialog, and QtRocket's walk "
            "(editSelection()) selects the dialog's own component, an empty pod set, which draws "
            "no part of the SVG export (main/RocketActions.h)"},
    // The Appearance tab (docs/gui-differences.md, "The Appearance tab and decals").
    ChecklistChange{
        .pattern = "new/config/*/border:AppearanceCfg.TitledBorder.3DAppearance/unit:Rotation",
        .field   = F::ENABLED,
        .shown   = "false",
        .reason  = "the Rotation unit selector is disabled with the section's other fields while "
                   "it uses the default appearance (configdialog/AppearancePanel.h)"},
    // Edit decal: "Use Default Editor" is offered, and chosen, on every platform (U-M5-1).
    ChecklistChange{
        .pattern = "new/dialog/edit-decal*/button:EditDecalDialog.btn.chooser",
        .field   = F::ENABLED,
        .shown   = "false",
        .reason  = "\"Use Default Editor\" is offered on every platform and chosen when the dialog "
                   "opens, so that the command line's fields wait for \"Command Line\" (U-M5-1; "
                   "OpenRocket on Linux offers the command line alone)"},
    ChecklistChange{
        .pattern = "new/dialog/edit-decal*/textarea:",
        .field   = F::ENABLED,
        .shown   = "false",
        .reason  = "\"Use Default Editor\" is offered on every platform and chosen when the dialog "
                   "opens (U-M5-1)"},
    // The custom material dialog: OK waits for a name (OpenRocket bug 78).
    ChecklistChange{.pattern = "new/dialog/custom-material/button:dlg.but.ok",
                    .field   = F::ENABLED,
                    .shown   = "false",
                    .reason  = "OpenRocket bug 78: OK is disabled while the trimmed name is empty"},
    // The UI page's theme (U-M5-2: Auto (detect), the default, Light and Dark).
    ChecklistChange{.pattern = "new/preferences/tabs:/tab:pref.dlg.tab.UI/combo:UITheme.Light",
                    .field   = F::TEXT,
                    .shown   = "Auto (detect)",
                    .reason = "the user's decision U-M5-2: \"Auto (detect)\" is the default theme"},
    // About and License: QtRocket's own name and copyright.
    ChecklistChange{.pattern = "new/dialog/about/label:OpenRocket",
                    .field   = F::TEXT,
                    .shown   = "QtRocket",
                    .reason  = "QtRocket's name"},
    ChecklistChange{
        .pattern = "new/dialog/about/label:Copyright *",
        .field   = F::TEXT,
        .shown   = "Copyright \u00A9 2026 Travis Hunter",
        .reason  = "QtRocket's copyright (util/BuildInfo.h); OpenRocket's credit is in the text "
                   "below it"},
    ChecklistChange{.pattern = "new/dialog/license",
                    .field   = F::TEXT,
                    .shown   = "QtRocket license",
                    .reason  = "QtRocket's name"},
};

// What Milestone 5 should have and QtRocket lacks (the orchestrator decides).
constexpr std::array<ChecklistAbsence, 0> kMilestoneFiveGaps{};

// Where an entry's counterpart is found by its object name.
constexpr std::array kLocators{
    // The component's description (Java's DescriptionArea below the tabs), not a page's.
    ChecklistLocator{.pattern = "*/config/*/description:", .objectName = "componentInfo"},
    // The distance, whose text is not compared (kTextNotCompared).
    ChecklistLocator{.pattern = "new/calipers/field:0", .objectName = "distanceField"},
    // About's version line, whose text is QtRocket's version.
    ChecklistLocator{.pattern = "new/dialog/about/label:Version *", .objectName = "versionLabel"},
};

// The entries whose text is not compared.
constexpr std::array kTextNotCompared{
    // Java's value before its listener ran (handoff m5-run2 join-run3-items, F's note): QtRocket
    // shows the distance at once.
    std::string_view("new/calipers/field:0"),
    // The size of the platform's UI font (the preferences family marks it "value").
    std::string_view("new/preferences/tabs:/tab:pref.dlg.tab.UI/spinner:UIFontSizeRaw"),
    // QtRocket's version, in About's title and version line (AboutDialogTests pins them).
    std::string_view("new/dialog/about"),
    std::string_view("new/dialog/about/label:Version *"),
};

}  // namespace

ChecklistTables designTabChecklistTables()
{
    return {.absent          = kAbsent,
            .changed         = kChanged,
            .gaps            = kMilestoneFiveGaps,
            .locators        = kLocators,
            .textNotCompared = kTextNotCompared};
}

}  // namespace QtRocket::Gui::Test
