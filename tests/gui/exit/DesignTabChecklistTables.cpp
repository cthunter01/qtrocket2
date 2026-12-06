#include "exit/DesignTabChecklistTables.h"

#include <array>
#include <string_view>

#include "exit/DesignTabChecklist.h"

namespace QtRocket::Gui::Test
{

namespace
{

using F = ChecklistField;

// The rows' reasons name the plan's milestones (Milestone 6: the 3D views; 7: the analysis tools;
// 8: RockSim, SVG and printing; 9: the releases and the bug report) and docs/gui-differences.md
// ("Not in QtRocket yet" lists what is not planned: "out").

// What QtRocket does not have: until a later milestone, or for good ("out"). A row's entry takes
// the entries inside it along (a menu's items, a tab's widgets), unless they have rows of their
// own.
constexpr std::array kAbsent{
    // The File menu.
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.file/menu:main.menu.file.import",
                     .milestone = "M8",
                     .reason    = "Import: RockSim import comes with Milestone 8"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.file/menu:main.menu.file.import/"
                                  "item:main.menu.file.import.RASAero",
                     .milestone = "out",
                     .reason    = "RASAero import is not planned"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.file/menu:main.menu.file.exportAs",
                     .milestone = "M8",
                     .reason    = "Export as: RockSim and SVG export come with Milestone 8"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.file/menu:main.menu.file.exportAs/"
                                  "item:main.menu.file.exportAs.RASAero",
                     .milestone = "out",
                     .reason    = "RASAero export is not planned"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.file/menu:main.menu.file.exportAs/"
                                  "item:main.menu.file.exportAs.WavefrontOBJ",
                     .milestone = "out",
                     .reason    = "Wavefront OBJ export is not planned"},
    ChecklistAbsence{.pattern   = "*/menubar/menu:main.menu.file/item:main.menu.file.print",
                     .milestone = "M8",
                     .reason    = "Print design info: printing comes with Milestone 8"},
    ChecklistAbsence{
        .pattern   = "*/menubar/menu:main.menu.file/menu:main.menu.file.openExample/separator:#3",
        .milestone = "out",
        .reason =
            "OpenRocket bug 11 (decision U4 of Milestone 2): \"3D printable nose cone and fins\" "
            "is with the basic rockets, where OpenRocket's exact match of its order list puts it "
            "last, after a separator of its own (main/ExampleDesigns.h)"},
    // The Tools menu.
    ChecklistAbsence{
        .pattern   = "*/menubar/menu:main.menu.tools",
        .milestone = "M7",
        .reason    = "the Tools menu: component analysis, optimization and custom expressions come "
                     "with Milestone 7"},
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
    // The tree's popup and the configuration dialog's header menu (O-M5-18).
    ChecklistAbsence{
        .pattern   = "*/popup/separator:#3",
        .milestone = "M8",
        .reason    = "the separator before the exports comes with Export as SVG (Milestone 8)"},
    ChecklistAbsence{.pattern   = "*/popup/item:RocketActions.ExportOBJAct.ExportOBJ",
                     .milestone = "out",
                     .reason    = "Wavefront OBJ export is not planned"},
    ChecklistAbsence{.pattern   = "*/popup/item:RocketActions.ExportSVGAct.ExportSVG",
                     .milestone = "M8",
                     .reason    = "SVG export comes with Milestone 8"},
    ChecklistAbsence{
        .pattern   = "*/config/*/kebab:/separator:",
        .milestone = "M8",
        .reason    = "the separator before the exports comes with Export as SVG (Milestone 8)"},
    ChecklistAbsence{.pattern   = "*/config/*/kebab:/item:RocketActions.ExportOBJAct.ExportOBJ",
                     .milestone = "out",
                     .reason    = "Wavefront OBJ export is not planned"},
    ChecklistAbsence{.pattern   = "*/config/*/kebab:/item:RocketActions.ExportSVGAct.ExportSVG",
                     .milestone = "M8",
                     .reason    = "SVG export comes with Milestone 8"},
    // The design view. Milestone 6's rows say which part of its plan (section 13.7) deletes them
    // once QtRocket has what they label: run 3's S1 and S3 (View settings' 3D colours, "3D
    // Rendering" and the Advanced tab), S2 (the Graphics page's "3D Graphics"), run 4's V1 (the
    // view combo's 3D views, the pan mode toggle, the design view in 3D) and E3 (the checks of the
    // surfaces of a live 3D view below, design_tab_checklist_exit_tests.cpp, and the view combo's
    // items, O-M6-24).
    // Run 4's V1 (the pan mode toggle) deletes this row.
    ChecklistAbsence{
        .pattern   = "new/rocket-panel/toggle:RocketPanel.btn.panView.disabled2D.ttip",
        .milestone = "M6",
        .reason    = "the pan mode toggle, disabled in 2D, comes with the 3D views (Milestone 6)"},
    // The design view of a window made while "Enable 3D Graphics" is off (its view combo offers
    // the 2D views alone): run 4's V1 (the pan mode toggle) deletes this row.
    ChecklistAbsence{.pattern   = "new/rocket-panel-3d-disabled/toggle:RocketPanel.btn.panView."
                                  "disabled2D.ttip",
                     .milestone = "M6",
                     .reason    = "the pan mode toggle, disabled in 2D, comes with the 3D views "
                                  "(Milestone 6)"},
    // The design view in 3D, and with the pan mode on (a live 3D view): run 4's V1 makes the 3D
    // view, and its E3 checks these surfaces in a window switched to "3D Figure" (their walks are
    // empty until then) and deletes these rows.
    ChecklistAbsence{.pattern   = "new/rocket-panel-3d/*",
                     .milestone = "M6",
                     .reason    = "the design view in 3D comes with the 3D views (Milestone 6)"},
    ChecklistAbsence{.pattern   = "new/rocket-panel-3d-pan/*",
                     .milestone = "M6",
                     .reason    = "the 3D view's pan mode comes with the 3D views (Milestone 6)"},
    // View settings: its 3D rows, "3D Rendering" and the Advanced tab. Run 3's S3 (with S1's 3D
    // colours) deletes these five rows.
    ChecklistAbsence{.pattern =
                         "new/dialog/display-settings/tabs:/tab:RocketPanel.dlg.displaySettings."
                         "generalTab/*:RocketPanel.dlg.displaySettings.3D*",
                     .milestone = "M6",
                     .reason    = "the 3D view's colours come with the 3D views (Milestone 6)"},
    ChecklistAbsence{
        .pattern   = "new/dialog/display-settings/tabs:/tab:RocketPanel.dlg.displaySettings."
                     "generalTab/button:RocketPanel.btn.reset.ttip#3",
        .milestone = "M6",
        .reason    = "the 3D background's reset button comes with the 3D views (Milestone 6)"},
    ChecklistAbsence{
        .pattern   = "new/dialog/display-settings/tabs:/tab:RocketPanel.dlg.displaySettings."
                     "generalTab/button:RocketPanel.btn.reset.ttip#4",
        .milestone = "M6",
        .reason    = "the 3D text colour's reset button comes with the 3D views (Milestone 6)"},
    ChecklistAbsence{.pattern =
                         "new/dialog/display-settings/tabs:/tab:RocketPanel.dlg.displaySettings."
                         "generalTab/border:RocketPanel.dlg.displaySettings.rendering.title",
                     .milestone = "M6",
                     .reason    = "\"3D Rendering\" comes with the 3D views (Milestone 6)"},
    ChecklistAbsence{.pattern =
                         "new/dialog/display-settings/tabs:/tab:RocketPanel.dlg.displaySettings."
                         "advancedTab",
                     .milestone = "M6",
                     .reason = "the Advanced tab (3D only) comes with the 3D views (Milestone 6)"},
    // View settings with a live 3D view (its "3D Rendering" and Advanced controls enabled, no
    // hint), a state QtRocket's dialog reaches once the window's 3D view exists (run 3's H1 and
    // S3): run 4's E3 checks it over a window whose 3D view exists (its walk is empty until then)
    // and deletes this row.
    ChecklistAbsence{.pattern   = "new/dialog/display-settings-3d/*",
                     .milestone = "M6",
                     .reason    = "View settings with a live 3D view comes with the 3D views "
                                  "(Milestone 6)"},
    // The preferences: the UI page's font style and spacing (U-M5-4), the Graphics page's 3D group.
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
    // Run 3's S2 (the Graphics page's "3D Graphics") deletes this row.
    ChecklistAbsence{.pattern   = "new/preferences/tabs:/tab:pref.dlg.tab.Graphics/"
                                  "border:pref.dlg.opengl.lbl.title",
                     .milestone = "M6",
                     .reason    = "\"3D Graphics\" comes with the 3D views (Milestone 6)"},
    // About: OpenRocket's address line.
    ChecklistAbsence{
        .pattern   = "new/dialog/about/field:http://openrocket.info/",
        .milestone = "out",
        .reason = "QtRocket publishes no address; About shows OpenRocket's credit without a link "
                  "(the open point of run 3's I4 for the user)"},
};

// What QtRocket shows otherwise.
constexpr std::array kChanged{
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
