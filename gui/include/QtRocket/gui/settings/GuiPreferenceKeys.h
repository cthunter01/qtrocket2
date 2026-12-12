#pragma once

#include <format>
#include <string>
#include <string_view>

#include "QtRocket/rocket/ComponentKind.h"

/// The preference keys only the GUI uses, with the same string values as OpenRocket's (most are
/// constants of SwingPreferences; the others are named where OpenRocket uses them), so that
/// QtRocket's preferences file reads like OpenRocket's store key for key. The keys of the core
/// (ApplicationPreferences) are in QtRocket/preferences/PreferenceKeys.h.
///
/// Naming as in PreferenceKeys.h: a Java constant `NAME_IN_UPPER_CASE` is `kNameInUpperCase`
/// (DEFAULT_2D_BACKGROUND_COLOR -> kDefault2dBackgroundColor); a key that Java writes as a string
/// literal, or a constant whose Java name says nothing outside its class, is named after its
/// text, with its Java origin in the comment. Each key's default is OpenRocket's, as a
/// k...Default constant beside it.
///
/// Not here, with the milestone of the code that would read them: SwingPreferences'
/// UI_FONT_STYLE and UI_FONT_TRACKING (the UI page's "Font Style" and "Character Spacing", which
/// QtRocket leaves out: the user's decision U-M5-4), UPDATE_PLATFORM (update checks, not ported);
/// never: getTableColumnWidth()'s "cw.<key>.<index>" in NODE_TABLES, which no code of OpenRocket
/// calls. The UI theme's key is the core's (PreferenceKeys::kUiTheme, "UITheme":
/// ApplicationPreferences.UI_THEME), as are the texture creation's
/// (PreferenceKeys::kTextureGenerationDpi, ...). SwingPreferences'
/// NODE_PLOT_DEFAULT_APPEARANCES ("PlotDefaultAppearances", the default colour and line style of
/// each flight data type's plot) is not here: the core's preferences read the default plot
/// appearances (Milestone 4), so its key is the core's.
///
/// Milestone 3's keys of the motor chooser and the preset favourites are the core's, since the
/// core reads them (QtRocket/preferences/PreferenceKeys.h: MotorHideSimilar,
/// MotorHideUnavailable, MotorNameColumn, PreferredThrustCurveMotors, MatchForeDiameter,
/// MatchAftDiameter; motor/MotorPreferences: "excludedMotorManufacturers",
/// "motorFilterLimitLength", "motorFilterLimitDiameter"; rocket/preset/ComponentPresetFavorites:
/// "favoritePresets"). Here are the parts library's.
namespace QtRocket::Gui::GuiPreferenceKeys
{

// ---------------------------------------------------------------- windows (SwingPreferences)

/// SwingPreferences.NODE_WINDOWS: the node of the windows' geometry (WindowGeometry).
inline constexpr std::string_view kNodeWindows = "windows";
/// The key of a window's geometry in kNodeWindows is this prefix and the window's name
/// ("geometry.MainWindow"), its value QWidget::saveGeometry() in Base64. QtRocket's own:
/// OpenRocket stores "position.<class>" ("x,y") and "size.<class>" ("w,h" or "max") instead.
inline constexpr std::string_view kWindowGeometryPrefix = "geometry.";

// --------------------------------------------------------------- the design view and figures

/// SwingPreferences.LOCK_CLICK_DRAG_ROTATION: whether a left drag in the figure no longer rotates
/// the rocket.
inline constexpr std::string_view kLockClickDragRotation        = "LockClickDragRotation";
inline constexpr bool             kLockClickDragRotationDefault = false;

/// SwingPreferences.UPDATE_ROCKET_WHILE_DRAGGING_POINT: whether the fin point editor changes the
/// rocket while a point is dragged (false: the rocket is frozen until the point is dropped).
inline constexpr std::string_view kUpdateRocketWhileDraggingPoint =
    "UpdateRocketWhileDraggingPoint";
inline constexpr bool kUpdateRocketWhileDraggingPointDefault = false;

/// SwingPreferences.DEFAULT_2D_BACKGROUND_COLOR, DEFAULT_3D_BACKGROUND_COLOR,
/// DEFAULT_2D_TEXT_COLOR, DEFAULT_3D_TEXT_COLOR: the design view's colours, "R,G,B"
/// (Preferences::getColor()). No default: an absent key means the theme's colour.
inline constexpr std::string_view kDefault2dBackgroundColor = "DesignView.default2DBackgroundColor";
inline constexpr std::string_view kDefault3dBackgroundColor = "DesignView.default3DBackgroundColor";
inline constexpr std::string_view kDefault2dTextColor       = "DesignView.default2DTextColor";
inline constexpr std::string_view kDefault3dTextColor       = "DesignView.default3DTextColor";

/// GUIUtil.getDPI()'s "DPI": the screen's resolution in tenths of a dot per inch for the figure's
/// absolute scale; a value below 10 (the default 0) means the screen's own resolution.
inline constexpr std::string_view kDpi        = "DPI";
inline constexpr int              kDpiDefault = 0;

// ------------------------------------------------------------------- component dialogs

/// InnerTubeConfig.PREF_SEPARATION_RELATIVE: whether the cluster separation of an inner tube is
/// entered relative to its outer diameter.
inline constexpr std::string_view kInnerTubeSeparationRelative = "InnerTubeSeparationRelative";
inline constexpr bool             kInnerTubeSeparationRelativeDefault = true;

// ------------------------------------------------------------------- the parts library

/// SwingPreferences.AUTO_OPEN_PARTS_LIBRARY: whether a new component's configuration dialog
/// opens the parts library at once (ComponentConfigDialog.showDialog(), for a component whose
/// kind takes presets and whose kind's kAlwaysOpenPresetSuffix preference is on too); the
/// General preferences page's "Automatically open the Parts Library dialog".
inline constexpr std::string_view kAutoOpenPartsLibrary        = "AutoOpenPartsLibrary";
inline constexpr bool             kAutoOpenPartsLibraryDefault = true;

/// The parts library's "Always open this dialog when creating a new %1", per kind of component:
/// the key is the component's English name and this suffix ("Body TubeAlwaysOpenPreset":
/// ComponentConfigDialog and ComponentPresetChooserDialog's getComponentName() +
/// "AlwaysOpenPreset"), alwaysOpenPresetKey().
inline constexpr std::string_view kAlwaysOpenPresetSuffix  = "AlwaysOpenPreset";
inline constexpr bool             kAlwaysOpenPresetDefault = true;

/// The key of kAlwaysOpenPresetSuffix's preference for a component of @p kind: its English name
/// (displayName(), as OpenRocket's getComponentName() with its English messages; never a
/// translated text, so that the key is the same in every language) and the suffix.
[[nodiscard]] inline std::string alwaysOpenPresetKey(ComponentKind kind)
{
    return std::format("{}{}", displayName(kind), kAlwaysOpenPresetSuffix);
}

/// SwingPreferences.NODE_TABLES: the node of the tables' column layouts (TableUIPreferences): for
/// a table named T, the keys T + kTableColumnWidthPrefix + the column (its width in pixels,
/// an int), T + kTableColumnOrderPrefix + the column (its view index) and T +
/// kTableColumnVisibilityPrefix + the column (whether it is shown, true by default), where the
/// column is its identifier (Swing's TableColumn.getIdentifier(): its header text).
inline constexpr std::string_view kNodeTables = "tables";
/// TableUIPreferences.TABLE_COLUMN_WIDTH_PREFIX, ..._ORDER_PREFIX, ..._VISIBILITY_PREFIX.
inline constexpr std::string_view kTableColumnWidthPrefix      = ".cw.";
inline constexpr std::string_view kTableColumnOrderPrefix      = ".co.";
inline constexpr std::string_view kTableColumnVisibilityPrefix = ".cv.";
/// The default of a column's kTableColumnVisibilityPrefix key.
inline constexpr bool kTableColumnVisibleDefault = true;

/// ComponentPresetChooserDialog.TABLE_ID: the parts library's table is named this prefix and the
/// component's English name, componentPresetTableName().
inline constexpr std::string_view kComponentPresetTableId = "CmpPrst.";

/// The name of the parts library's table for a component of @p kind: "CmpPrst.Body Tube"
/// (TABLE_ID + getComponentName(), the English name as alwaysOpenPresetKey()'s).
[[nodiscard]] inline std::string componentPresetTableName(ComponentKind kind)
{
    return std::format("{}{}", kComponentPresetTableId, displayName(kind));
}

/// The keys of the column @p column of the table @p table in kNodeTables: its width, its order
/// and its visibility ("CmpPrst.Body Tube.cw.Manufacturer").
[[nodiscard]] inline std::string tableColumnWidthKey(std::string_view table,
                                                     std::string_view column)
{
    return std::format("{}{}{}", table, kTableColumnWidthPrefix, column);
}
[[nodiscard]] inline std::string tableColumnOrderKey(std::string_view table,
                                                     std::string_view column)
{
    return std::format("{}{}{}", table, kTableColumnOrderPrefix, column);
}
[[nodiscard]] inline std::string tableColumnVisibilityKey(std::string_view table,
                                                          std::string_view column)
{
    return std::format("{}{}{}", table, kTableColumnVisibilityPrefix, column);
}

// ---------------------------------------------------------------------- simulations (M4)

/// SwingPreferences.computeFlightInBackground()'s "backgroundFlight": whether the design view
/// computes the flight of the selected configuration in the background and shows its apogee,
/// maximum velocity and acceleration (RocketPanel's estimate; the Design page's "Update estimated
/// flight parameters in design window"). The GUI's tests turn it off (TestGuiServices, the tests
/// of the application over a preferences file: GuiTestSupport.h).
inline constexpr std::string_view kBackgroundFlight        = "backgroundFlight";
inline constexpr bool             kBackgroundFlightDefault = true;

/// SimulationPanel.PREF_KEY_SIMULATION_TABLE_HIDDEN_COLUMNS: a key of the design's own
/// preferences (OpenRocketDocument::getDocumentPreferences(), saved in the design file's
/// <docprefs>), not of the application's: the ids of the simulation table's hidden columns,
/// joined by ',' in the order they were hidden ("" for none). Every change of the column chooser
/// writes it.
inline constexpr std::string_view kSimulationTableHiddenColumns = "simulation.table.hiddenColumns";
/// SimulationPanel.APP_PREF_KEY_SIMULATION_TABLE_HIDDEN_COLUMNS: the application's preference that
/// the column chooser's "Save as default" writes, with the same text; a design without its own
/// (kSimulationTableHiddenColumns, or an empty one) shows this one, and without either the
/// stepper column is hidden.
inline constexpr std::string_view kSimulationTableHiddenColumnsDefault =
    "simulation.table.hiddenColumns.default";

// --------------------------------------------------------------------- data export (M4)

/// SwingPreferences' node "exports" (isFlightDataTypeExportSelected(),
/// setFlightDataTypeExportSelected()): whether a flight data type is ticked in the simulation
/// dialog's export tab, under the key of the type's name (FlightDataType.getName(), its English
/// name), unticked by default.
inline constexpr std::string_view kExportsNode           = "exports";
inline constexpr bool             kExportSelectedDefault = false;

/// SwingPreferences' node "exportsComponentAnalysis" (isComponentAnalysisDataTypeExportSelected(),
/// setComponentAnalysisExportSelected(), Milestone 7): whether a data type of the component
/// analysis is ticked in its Plot / Export tab's export, under the key of the type's name
/// (CADataType.getName(): its English name with its HTML, "<html>Total C<sub>D</sub>"), unticked
/// by default (kExportSelectedDefault).
inline constexpr std::string_view kExportsComponentAnalysisNode = "exportsComponentAnalysis";

/// The comment options of OpenRocket's CSV option panel (CsvOptionPanel: "Include simulation
/// description", ...): each under "csvOptions." + the panel's class name (getSimpleName():
/// "SimulationExportPanel") + "." + its index, csvOptionKey(); ticked by default. The panel's
/// other values are the core's keys (PreferenceKeys::kExportFieldSeparator,
/// kExportDecimalPlaces, kExportExponentialNotation and kExportCommentCharacter), with the
/// defaults of the core's CsvExport::Options.
inline constexpr std::string_view kCsvOptionsPrefix = "csvOptions.";
inline constexpr bool             kCsvOptionDefault = true;

/// The key of the comment option @p index (from 0) of the CSV option panel of the class
/// @p baseClassName: "csvOptions.SimulationExportPanel.0".
[[nodiscard]] inline std::string csvOptionKey(std::string_view baseClassName, int index)
{
    return std::format("{}{}.{}", kCsvOptionsPrefix, baseClassName, index);
}

// ------------------------------------------------------------------- the UI page (M5)

/// SwingPreferences.UI_SCALE: the factor the whole user interface is scaled by (getUIScale(),
/// the UI page's "UI Scale:", 0.5 to 2.0; UIPreferencesPanel's DoubleModel), a double. QtRocket
/// applies it at the next start (QT_SCALE_FACTOR, set before the QApplication: gui/main.cpp).
inline constexpr std::string_view kUiScaling        = "UIScaling";
inline constexpr double           kUiScalingDefault = 1.0;
inline constexpr double           kUiScalingMinimum = 0.5;
inline constexpr double           kUiScalingMaximum = 2.0;

/// SwingPreferences.UI_FONT_SIZE: the user interface's font size in points before the UI scale
/// (getUIFontSizeRaw(), the UI page's "Font Size:", 5 to 25; UIPreferencesPanel's IntegerModel),
/// an int. Unset, OpenRocket's is its look and feel's font size (getDefaultFontSize(): the size of
/// the UIManager's "defaultFont", 14, from OpenRocket's themes/FlatLaf.properties, 'defaultFont =
/// 14 "Inter"'; the field's tooltip, generalprefs.lbl.FontSize.ttip, says 13, wrongly; 12 without
/// a "defaultFont", kUiFontSizeFallback); QtRocket's is the application font's at start.
/// OpenRocket's getUIFontSize() is it times the UI scale, truncated, and at least
/// kUiFontSizeScaledMinimum; QtRocket does not multiply it, as QT_SCALE_FACTOR scales the text with
/// everything else (plan 12.3, U-M5-4).
inline constexpr std::string_view kUiFontSize              = "UIFontSize";
inline constexpr int              kUiFontSizeFallback      = 12;
inline constexpr int              kUiFontSizeMinimum       = 5;
inline constexpr int              kUiFontSizeMaximum       = 25;
inline constexpr int              kUiFontSizeScaledMinimum = 8;

// ------------------------------------------------------------- the decal editor (M5)

/// SwingPreferences' DECAL_EDITOR_PREFERNCE_NODE (sic): the graphics editor the decal editor
/// starts without asking (the Graphics page's "Graphics Editor" group, EditDecalDialog's
/// "Always use these settings"), a string: kDecalEditorUseSystemDefault for "Use Default
/// Editor", any other text the command line ("%%" stands for the image's file); unset (the
/// default) for "Show Prompt": the decal editor asks (EditDecalDialog). OpenRocket stores a
/// command line also when it is empty, and removes the key (clearDecalEditorPreference()) for
/// "Show Prompt".
inline constexpr std::string_view kDecalEditorPreference = "decalEditorPreference";
/// SwingPreferences.DECAL_EDITOR_USE_SYSTEM_DEFAULT: kDecalEditorPreference's value for the
/// desktop's default editor.
inline constexpr std::string_view kDecalEditorUseSystemDefault = "<SYSTEM>";

// ---------------------------------------------------------------------- recent files

/// MRUDesignFile.MRU_FILE_LIST_PROPERTY: the recent design files are the keys "MRUFileList0"
/// (the newest) to "MRUFileList8" of the root node, each an absolute path (mruFileListKey()).
inline constexpr std::string_view kMruFileListProperty = "MRUFileList";
/// MRUDesignFile.MAX_SIZE: the number of recent files kept.
inline constexpr int kMruFileListMaxSize = 9;

/// The key of the recent file @p index (0 the newest): "MRUFileList<index>".
[[nodiscard]] inline std::string mruFileListKey(int index)
{
    return std::format("{}{}", kMruFileListProperty, index);
}

}  // namespace QtRocket::Gui::GuiPreferenceKeys
