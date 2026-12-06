#pragma once

// The design-tab pins: the inventory of OpenRocket's Design tab, which the gui-pins family
// "design-tab" (tools/openrocket-gui-pins/design-tab, DesignTabInventoryProbe; README.md,
// "design-tab") writes into tests/data/goldens/gui/design-tab/inventory.json from a real
// BasicFrame. Test-only, Qt-free: QtRocket_test_support, for the exit check
// DesignTabChecklistGolden (plan 12.6, E1: every entry present in QtRocket's window unless labelled
// M6, M7, M8, M9 or out, by its id) and the GUI tests that compare a surface with OpenRocket's.
//
// The inventory is a list of surfaces, each the walk of one part of the Design tab in one state:
// - "menubar", "popup", "design-panel": the window's menus, the component tree's popup (as it
//   becomes visible) and the design panel (the tree's buttons, "Add new component"), of the design
//   "new" (a new design with a component of every kind) with four selections ("stage", BasicFrame's
//   own at its start; "body-tube"; "nose-cone+body-tube"; "rocket"), and of the design "decals"
//   (the example "A simple model rocket", whose decals enable File > Save decal images...);
// - "rocket-panel": the design view's ribbon (with each widget's MigLayout cell), rotation
//   control and footer; "calipers": the ribbon's caliper panel with the calipers on;
//   "caliper-popup": the position popup of caliper 1; Milestone 6's design views, last: a window
//   made while "Enable 3D Graphics" is off ("new/rocket-panel-3d-disabled": its view combo offers
//   the 2D views alone), a window switched to "3D Figure" with OpenRocket's live 3D view
//   ("new/rocket-panel-3d") and with its pan mode on ("new/rocket-panel-3d-pan"), "opened" saying
//   which;
// - "config-dialog": a component's configuration dialog as the tree's Edit opens it, for every
//   kind of the new design (the Rocket's is RocketConfig, without tabs), a mixed selection
//   (NoseCone with BodyTube: tab index 1 selected) and the decal example's body tube: the header
//   (the name, the preset row, the kebab menu with its items), the tabs, the bottom row, the
//   Appearance tab in full; the other tabs' pages in summary (only the widgets that hold a menu
//   or extra entries: the material combos' "Add custom material" and "Edit materials", the
//   freeform fin set's "Point Actions" with "Scale Fin"), their contents being pinned by
//   tools/openrocket-panel-pins and the configuration dialog's tests;
// - "preferences": the preferences dialog's tabs with the pages Milestone 5 ports (UI, Materials,
//   Graphics) in full;
// - "dialog": a dialog the tab reaches (the scale dialog from Edit > Scale and from Scale Fin,
//   the custom material dialog, View settings, Capture, Edit decal, Create texture, About, License,
//   the decal export's selection; and, last, View settings with a live 3D view:
//   "new/dialog/display-settings-3d").
// Each entry is a SwingEntryPin with its id: the surface's id, then per level "/<kind>:<label>"
// (the label the entry's one key, else its text, else its tooltip's key or tooltip, else its
// property; for an entry that shows a value, a SPINNER, SLIDER, UNIT, FIELD, TEXTAREA or COMBO, its
// property first, then its tooltip's key or tooltip; "#2", "#3" for a sibling's repeat):
// "new/stage/menubar/menu:main.menu.file/item:main.menu.file.exportDecal". Ids are unique in the
// whole inventory.

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Test
{

/// The schema version of the design-tab pins (gen_design_tab_pins.py's SCHEMA_VERSION).
inline constexpr int kDesignTabPinsSchemaVersion = 1;

/// One surface: its walk and where it comes from.
struct DesignTabSurfacePin
{
    /// "new/stage/menubar", "new/config/BodyTube", "decals/dialog/export-decals".
    std::string id;
    /// "menubar", "popup", "design-panel", "rocket-panel", "calipers", "caliper-popup",
    /// "config-dialog", "preferences" or "dialog".
    std::string kind;
    /// "new" or "decals".
    std::string design;
    /// The window's selection ("stage", "body-tube", "nose-cone+body-tube", "rocket"), for the
    /// window's surfaces; empty for the others.
    std::string selection;
    /// A configuration dialog's component class ("BodyTube") and the classes of the components
    /// edited with it (a multi-component edit).
    std::string              component;
    std::vector<std::string> with;
    /// A dialog's title and modality.
    std::string         title;
    std::optional<bool> modal;
    /// How a dialog was opened ("from": "Edit > Scale...", "selection": "BodyTube", ...), or the
    /// state of a design view of Milestone 6 ("view": "3D Figure", "panMode": "true", "enable3D":
    /// "false"), each value as text.
    std::map<std::string, std::string, std::less<>> opened;
    /// The walk.
    std::vector<SwingEntryPin> entries;

    /// The entry with the id @p entryId, or null.
    [[nodiscard]] const SwingEntryPin* find(std::string_view entryId) const;
    /// The index of the entry with the id @p entryId, or nullopt.
    [[nodiscard]] std::optional<std::size_t> indexOf(std::string_view entryId) const;
};

/// inventory.json.
struct DesignTabPins
{
    int                              schemaVersion{};
    std::string                      openrocketCommit;
    std::vector<DesignTabSurfacePin> surfaces;

    /// The surface @p id, or null.
    [[nodiscard]] const DesignTabSurfacePin* find(std::string_view id) const;
    /// The surfaces of the kind @p kind, in the table's order.
    [[nodiscard]] std::vector<const DesignTabSurfacePin*> ofKind(std::string_view kind) const;
    /// The entry @p id of any surface (ids are unique in the inventory), or null.
    [[nodiscard]] const SwingEntryPin* findEntry(std::string_view id) const;
};

/// Interprets parsed inventory.json (ErrorCode::PARSE, with the place, when a member is missing,
/// unknown or of the wrong type, a parent is out of range, an id is repeated or the schema is
/// another).
[[nodiscard]] Result<DesignTabPins> parseDesignTabPins(const nlohmann::json& document);

/// parseDesignTabPins() of the JSON text @p text (ErrorCode::PARSE also when it is not JSON).
[[nodiscard]] Result<DesignTabPins> parseDesignTabPinsText(std::string_view text);

/// tests/data/goldens/gui/design-tab/inventory.json, read and interpreted once per test process.
[[nodiscard]] const Result<DesignTabPins>& designTabPins();

}  // namespace QtRocket::Test
