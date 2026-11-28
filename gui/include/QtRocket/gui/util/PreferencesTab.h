#pragma once

namespace QtRocket::Gui
{

/// The tabs of the preferences dialog (dialogs/PreferencesDialog), in Java's order and with its
/// values (PreferencesDialog.TAB_GENERAL ... TAB_GRAPHICS, 0 to 8), so that the areas below the
/// dialogs can name one (O-M5-9, C23: the material combo box's "Edit materials" opens MATERIALS
/// through util/PreferencesOpener). The dialog has no page for UI, MATERIALS and GRAPHICS yet
/// (plan 12.7, run 3): asked for one of them, it opens on GENERAL.
enum class PreferencesTab
{
    GENERAL,
    /// The UI page ("UI": the theme, UI scale and font size; Milestone 5).
    UI,
    DESIGN,
    SIMULATION,
    WARNINGS,
    LAUNCH,
    UNITS,
    /// The Materials page ("Materials": the custom materials; Milestone 5).
    MATERIALS,
    /// The Graphics page ("Graphics": the decal editor; Milestone 5; its 3D part Milestone 6).
    GRAPHICS,
};

}  // namespace QtRocket::Gui
