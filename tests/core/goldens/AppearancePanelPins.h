#pragma once

// The appearance-panel pins: OpenRocket's Appearance tab (AppearancePanel) of every massive
// component of each design of the exit suite OpenDesignsExitGolden, which the gui-pins family
// "appearance-panel" (tools/openrocket-gui-pins/appearance-panel, AppearancePanelProbe;
// README.md, "appearance-panel") writes into
// tests/data/goldens/gui/appearance-panel/appearance-panel.json. Test-only, Qt-free:
// QtRocket_test_support, for the GUI's Appearance tab (Milestone 5, run 2, A3) and the exit check
// E2 (OpenDesignsExitGolden's Appearance tab), and the core's AppearancePanelPinsGolden.
//
// For each design (by its OpenDesignsExitGolden name: "example_a_simple_model_rocket",
// "resave_example_...", "legacy_v1_6_apocd", "gui_from_scratch") the table holds its components in
// tree order (the rocket first, each component before its children: Java's class name, the name,
// whether massive) and the configuration dialogs the probe opened: one per massive component, as
// the tree's Edit opens it, and one mixed multi-component edit (the design's first massive
// component with the first massive component of another class) when the design has two classes
// of massive components. A dialog holds its title, its tabs, the tab it selected (0; 1 for the
// mixed edit), the Appearance tab's index (between Override and Comment), whether opening it
// changed the rocket (true only for the body tubes of TestRockets' makeClusterPods), and the walk
// of the Appearance tab: SwingEntryPins with every widget's text, value, state and visibility
// (the spinners and combo boxes bound to the AppearanceBuilder by their property: "ScaleX",
// "ScaleY", "Shine", "OffsetU", "OffsetV", "Opacity", "Rotation", "EdgeMode"; the 2D style's
// "LineStyle"; the check box "OpacityAffectsTexture"). The walks are shared (179 distinct walks
// of 371 distinct entries): a dialog names its walk (AppearancePanelPins::panelOf()).

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Test
{

/// The schema version of the appearance-panel pins (gen_appearance_panel_pins.py's).
inline constexpr int kAppearancePanelPinsSchemaVersion = 1;

/// A component of a design, in tree order.
struct AppearancePanelComponentPin
{
    /// Java's class name ("BodyTube"), QtRocket's className(kind()).
    std::string className;
    std::string name;
    bool        massive{false};
};

/// A configuration dialog of a design.
struct AppearancePanelDialogPin
{
    /// The tree index of the dialog's component.
    std::size_t component{};
    /// The tree indices of the components edited with it (a multi-component edit).
    std::vector<std::size_t> with;
    std::string              title;
    /// The dialog's tab titles.
    std::vector<std::string> tabs;
    /// The selected tab and the Appearance tab.
    std::size_t selected{};
    std::size_t appearance{};
    /// Whether opening the dialog changed the rocket (its modification id).
    bool changed{false};
    /// The index of its walk in AppearancePanelPins::panels.
    std::size_t panel{};
};

/// A design and its dialogs.
struct AppearancePanelDesignPin
{
    /// The design's name in OpenDesignsExitGolden (designs.py's).
    std::string name;
    /// "example", "example-resave", "testrocket", "legacy", "coverage" or "gui".
    std::string kind;
    /// The design file's name.
    std::string                              file;
    std::vector<AppearancePanelComponentPin> components;
    std::vector<AppearancePanelDialogPin>    dialogs;

    /// The dialog of the component @p component alone, or null.
    [[nodiscard]] const AppearancePanelDialogPin* dialogOf(std::size_t component) const;
    /// The mixed multi-component edit, or null.
    [[nodiscard]] const AppearancePanelDialogPin* multiEdit() const;
};

/// appearance-panel.json.
struct AppearancePanelPins
{
    int                                     schemaVersion{};
    std::string                             openrocketCommit;
    std::vector<std::vector<SwingEntryPin>> panels;
    std::vector<AppearancePanelDesignPin>   designs;

    /// The design @p name, or null.
    [[nodiscard]] const AppearancePanelDesignPin* find(std::string_view name) const;
    /// The walk of @p dialog's Appearance tab.
    [[nodiscard]] const std::vector<SwingEntryPin>& panelOf(
        const AppearancePanelDialogPin& dialog) const;
};

/// Interprets parsed appearance-panel.json (ErrorCode::PARSE, with the place, when a member is
/// missing, unknown or of the wrong type, an index is out of range or the schema is another).
[[nodiscard]] Result<AppearancePanelPins> parseAppearancePanelPins(const nlohmann::json& document);

/// parseAppearancePanelPins() of the JSON text @p text (ErrorCode::PARSE also when it is not JSON).
[[nodiscard]] Result<AppearancePanelPins> parseAppearancePanelPinsText(std::string_view text);

/// tests/data/goldens/gui/appearance-panel/appearance-panel.json, read and interpreted once per
/// test process.
[[nodiscard]] const Result<AppearancePanelPins>& appearancePanelPins();

}  // namespace QtRocket::Test
