# Differences from OpenRocket's GUI

QtRocket's GUI follows OpenRocket's Swing GUI (its development version at commit 5f164fd0e): its windows, menus,
dialogs, texts and rules. This page lists every difference a user can notice. Each one is also documented in the
source where it is made; the header named in parentheses says more (under `gui/include/QtRocket/gui/`, or
`include/QtRocket/` for the core). What OpenRocket has and QtRocket does not have is at the end.

## OpenRocket bugs that QtRocket fixes

### The Design tab, files and preferences

1. **Dragging several components in the tree.** OpenRocket moves them one at a time and can stop half way,
   move nothing or change their order. QtRocket checks the whole drop first, then moves them together in tree
   order (`tree/ComponentDrop.h`).
2. **Cut or Delete of every stage, of a stage that holds a booster set, or with the Rocket selected.** OpenRocket
   fails with an internal error, sometimes after deleting part of the selection. QtRocket keeps the last stage
   (as Delete does), cuts or deletes the stage with its boosters, and leaves the Rocket out
   (`main/ComponentEditing.h`).
3. **The default deployment, separation and ignition.** In OpenRocket, editing a recovery device's default
   deployment (event, delay, altitude), a stage's separation (event, delay) or a motor mount's default ignition
   (event, delay) does not mark the design as changed, and Cancel does not undo it. In QtRocket the design is
   marked as changed and Cancel undoes it (`configdialog/RecoveryDeviceConfig.h`, `AxialStageConfig.h`,
   `MotorConfig.h`).
4. **Cancel with nothing changed.** OpenRocket counts what a dialog changes while it opens (an automatic radius
   switched off when no neighbour gives one), so its Cancel undoes the step before the dialog, such as adding
   the component. QtRocket counts only what changes after the dialog opened
   (`configdialog/ComponentConfigDialog.h`).
5. **An inner tube's "Relative" separation.** OpenRocket stores "absolute" for both choices, so its cluster tab
   always opens on the absolute separation. QtRocket remembers "Relative" (`configdialog/InnerTubeConfig.h`).
6. **Names with `<` or `&`.** OpenRocket puts names into its tooltips and labels as HTML, so "My <nose>" shows
   as "My ". QtRocket shows the texts of a design as typed, and loads no picture that one names: the names of
   components, simulations, configurations and custom expressions, the warnings and the aborts of its flights,
   the files it names (`tree/ComponentToolTip.h`, `configdialog/ComponentConfigDialog.h`,
   `simulation/SimulationColumns.h`, `util/QtStrings.h`; `plot/PlotToolTip.h` and `SimulationPlotModel.h` in the
   core). The Flight simulations tab's Copy, which leaves out the HTML around the status of an aborted
   simulation, keeps such a name whole too (`simulation/SimulationTableCsvExport.h`). One place is still as in
   OpenRocket: the lists of stages in the simulation plot dialog and in the Export data tab leave out what
   stands between `<` and `>` in a stage's name (`plot/PlotUtil.h` in the core).
7. **Right-click on overlapping components in the figure.** OpenRocket selects the last one under the mouse (the
   one drawn below, such as the body tube under an engine block). QtRocket selects the topmost
   (`figure/RocketPanel.h`).
8. **The deployment charge's symbol.** OpenRocket draws its rays at random on every paint, so they flicker.
   QtRocket draws them from the component's id: the same on every paint and every platform
   (`figure/MassComponentShapes.h` in the core).
9. **Shapes at the same depth.** OpenRocket draws them in an order that changes from run to run. QtRocket's
   order is stable (`figure/RocketFigureGeometry.h` in the core).
10. **Opening a file that is already open.** OpenRocket opens a second window on it, and the two windows then
    overwrite each other's saves. QtRocket brings the open window to the front (`main/DocumentFileOperations.h`).
11. **The Examples menu.** OpenRocket compares the example names with its ordered list exactly, so "3D printable
    nose cone and fins" ends up last, after a separator. QtRocket also matches names that differ only in case
    (`main/ExampleDesigns.h`).
12. **Warnings while saving an `.ork` file.** OpenRocket shows none. QtRocket shows them with OpenRocket's own
    "Warnings while saving file" dialog; the file is saved all the same (`main/DocumentFileOperations.h`).
13. **An infinite number in a field.** OpenRocket stores the field's bound or Infinity for "1/0" or "2^2000".
    QtRocket refuses it, like invalid text (`binding/DoubleBinding.h`).
14. **Cancel in the Preferences.** OpenRocket can leave a unit changed on the Units page in force. QtRocket
    restores the units, and every other preference, as they were when the dialog opened: a preference stored
    for the first time while it was open, such as the Graphics page's choice of a graphics editor, is removed
    again. The user-defined materials, which the Materials page changes at once, stay as the page left them
    (bug 82) (`dialogs/PreferencesDialog.h`).
15. **"Design name" in Save Design Info** (the user's decision R3-1). OpenRocket's field starts empty, and
    leaving it renames the rocket to its default name. QtRocket's field shows the rocket's name
    (`dialogs/SaveDesignInfoDialog.h`).
16. **Undo and redo of the design information** (the user's decision R3-2). OpenRocket's undo and redo keep the
    rocket's current designer, revision, kit name and design type, so a Cancel in the Rocket's dialog undoes its
    name and comment but not those four. QtRocket restores them too (`rocket/Rocket.h` in the core).

More OpenRocket bugs, found while porting, that QtRocket fixes the same way:

- **Several components selected for a structural edit.** With several fin sets selected, OpenRocket's "Convert to
  freeform" and "Split fins" act on only the first two. With four or more selected, they fail with an internal
  error. "Split pods" and "Split boosters" do the same with several pod sets or booster sets, and can leave an
  undo step open. QtRocket converts or splits every selected component (`configdialog/FinSetConfig.h`,
  `ComponentAssemblyConfig.h`).
- **Opening a nose cone or transition dialog for several components.** OpenRocket silently gives every other
  selected nose cone or transition the main one's shape, and this cannot be undone. QtRocket changes nothing
  (`binding/TransitionShapeBinding.h`).
- **The freeform fin editor with several fin sets selected.** After the editor's own undo or redo, OpenRocket's
  fin sets share one point list, so the next edit moves their points twice. QtRocket keeps each fin set's
  points apart (`figure/FinPointSelection.h`).
- **The freeform fin editor during a drag.** A drag whose mouse release never comes (the dialog closed, an undo)
  leaves OpenRocket's design frozen. A second mouse button pressed during a drag freezes it twice. QtRocket ends
  the drag (`figure/FinPointScrollArea.h`).
- **Import from image.** An image whose outline never comes back to the bottom row makes OpenRocket run until it
  is out of memory. QtRocket reports "Could not deduce fin shape from image.". An indexed-colour image without
  pure black imports as a single point in OpenRocket; QtRocket imports its outline (`util/CustomFinImporter.h`).
- **A stored preference choice out of range.** OpenRocket's preferences page fails with an internal error.
  QtRocket shows the first choice (`dialogs/PrefChoiceSelector.h`).
- **A `$` or `\` in a file name.** OpenRocket's overwrite question fails or drops characters. QtRocket shows the
  name as it is (`main/WidgetUserPrompts.h`).
- **A paste that fits nowhere.** OpenRocket adds an empty undo step, whose name then labels the next change.
  QtRocket adds none (`main/ComponentEditing.h`).

Found while porting, and numbered later:

225. **Save as sets the file type to OPENROCKET before a save that can fail.** OpenRocket marks a design as an
     OpenRocket file before it writes it. When the Save as of a design opened from a RockSim file then fails ("Saving
     failed"), the next Save no longer asks for a file: it writes `<name>.rkt.ork` beside the RockSim file. In
     QtRocket the design becomes an OpenRocket file only once it is written, so after a failed save Save asks for the
     file again (`main/DocumentFileOperations.h`).

### Motors, flight configurations and component presets

These have the numbers the source's comments give them ("bug 6"). Bugs 20, 21 and 265, and the second
halves of 3 and 4, are the user's later decisions.

The "Motors & Configuration" tab:

1. **Cells that use the default.** OpenRocket compares configurations by identity, so it never shows a recovery
   device's or a stage's cell in the dim italics of a default value, and its deployment and separation dialogs
   always start on "Override for the ... flight configuration only". QtRocket dims every such cell that has no
   value of its own, and starts these dialogs on "Change all configurations ..." for it: in the 66 designs the
   exit suite opens (the examples, the re-saves and the GUI reference), 271 of the 294 recovery and stage cells are
   dimmed, where OpenRocket dims none
   (`flightconfig/FlightConfigurationCellText.h`, `FlightConfigurationEditing.h`).
2. **Where the ignition dialog starts.** OpenRocket's starts on "Change all configurations ..." exactly when the
   cell has no motor. QtRocket's starts there when the cell has no ignition of its own, and then shows the
   default ignition the cell shows, so that OK without a change keeps the default
   (`flightconfig/FlightConfigurationEditing.h`).
3. **Cancel in the ignition, separation and deployment dialogs.** OpenRocket's ignition Cancel still marks the
   ignition as overridden (on a cell without a motor, the mount's default ignition), its close button keeps the
   edits, and its separation dialog keeps its edits on Cancel. With several cells selected, the other cells
   then take the first cell's values, also after a Cancel of the deployment dialog. In QtRocket, Cancel and the
   close button change nothing, in any of the three (`flightconfig/FlightConfigurationEditing.h`).
4. **The ignition of a cell without a motor.** OpenRocket's "Override for the ... flight configuration only"
   writes the values into the mount's default ignition, which every configuration without an ignition of its
   own uses, and its "Reset ignition" resets that default. QtRocket gives the cell an ignition of its own, and
   its "Reset ignition" leaves such a cell alone (`flightconfig/FlightConfigurationEditing.h`).
5. **New Configuration, Duplicate Configuration and the motor mount check box.** OpenRocket adds no undo step for
   them, so Undo takes them back together with the change before. QtRocket gives each an undo step of its own:
   "New Configuration", "Duplicate Configuration", "Modify motor mount"
   (`flightconfig/FlightConfigurationEditing.h`).
6. **A motor mount's default ignition.** OpenRocket loses it on undo, redo, copy and paste, duplicate, when a cluster is
   split and at Tools > Rocket optimization's "Apply optimization": it comes back as "Automatic" with no delay. QtRocket
   keeps it (`rocket/MotorConfigurationSet.h` in the core). So a motor mount pasted into another design shows its kept
   default in the configurations it has no motor for: "None" / "Automatic", not dimmed. OpenRocket's copy starts from a
   fresh default and shows "Default (Automatic)", dimmed. After saving and reopening, both show the cell alike
   (`tests/gui/exit/pasted_motor_mount_tests.cpp`).

The motor chooser and its plot:

7. **The close button after an earlier OK.** OpenRocket's chooser remembers the OK of its last use, so closing
   its window takes the motor as chosen. QtRocket's close button cancels, as Cancel and Escape do
   (`dialogs/motor/MotorChooserDialog.h`).
8. **A delay that is not one of the motor's standard delays.** Opened for such a motor, OpenRocket's chooser
   shows the closest standard delay instead, and OK writes it: a C6 set to 6 s comes back with 7 s. QtRocket
   keeps the delay that was set (`motor/chooser/ThrustCurveMotorSelection.h` in the core).
9. **"Hide motors already used in the mount".** OpenRocket's box also hides the motors of every mount the
   chooser was opened for before. QtRocket's hides those of the current mount only
   (`motor/chooser/MotorRowFilter.h` in the core).
10. **Switching the motor name column.** With the table sorted by its Name column, OpenRocket selects another
    motor when the column switches between common names and designations: the one that comes into the same
    row. QtRocket keeps the selected motor and scrolls to it (`dialogs/motor/ThrustCurveMotorSelectionPanel.h`).
11. **"NaN" as a delay.** OpenRocket takes it, shows it and writes it into the design. QtRocket keeps the delay as
    it was (`motor/chooser/ThrustCurveMotorSelection.h` in the core).
12. **The units of the thrust curve plot.** OpenRocket's "Motor thrust curves" dialog labels its axes in the
    default units, such as lbf, but plots seconds and newtons. QtRocket plots in the units the axes name
    (`plot/ThrustCurvePlot.h`).

Three more in the chooser, found later:

20. **The chosen thrust curve.** With "Hide very similar thrust curves" on, OpenRocket's curve list can end on
    another curve when it fills again, for seven curves of six motors (the AeroTech E15W's among them): when the
    chooser opens for that curve, when it is the motor's preferred curve, and when the box is ticked while it is
    chosen. QtRocket keeps the chosen curve (`dialogs/motor/ThrustCurveMotorSelectionPanel.h`).
21. **The configured motor when the mount's limits hide it.** After the chooser was used for another mount,
    OpenRocket keeps that motor selected when "Limit motor length to mount length" or "Limit motor diameter to
    mount diameter" hides the configured one, and OK then writes the other motor (in "Airstart timing", the
    K550W of its 54 mm mount becomes the I211W of its 38 mm mount). QtRocket starts from the configured motor
    (`dialogs/motor/ThrustCurveMotorSelectionPanel.h`).
<!-- A gap in the numbers: a new list, so that the next one is shown as it is written. -->
265. **A double click on a motor at the table's edge.** OpenRocket's table scrolls at the first click on a row near
     its upper or lower edge, so that the second click meets another row, and the chooser closes with that row's
     motor. QtRocket's table shows such a row in full only once the time for a double click has passed
     (`dialogs/motor/ThrustCurveMotorSelectionPanel.h`).

The parts library:

13. **Sort in the column header's menu.** With the Legacy column hidden, OpenRocket's "Sort Ascending" and "Sort
    Descending" sort by another column: Manufacturer sorts by Legacy. QtRocket sorts by the column clicked
    (`dialogs/preset/ComponentPresetTable.h`).
14. **Showing or hiding the Legacy column.** OpenRocket's header menu ticks or unticks "Show Legacy Database"
    but leaves the legacy parts as they were, and hiding whatever column is second unticks the box and hides the
    legacy parts. In QtRocket the column, the box and the legacy parts always agree
    (`dialogs/preset/ComponentPresetTable.h`).
15. **Cancel after a preset for a new component.** The question says that the new component will be removed,
    but OpenRocket's Cancel takes back the preset and leaves the component. QtRocket removes it
    (`configdialog/ComponentConfigDialog.h`).
16. **"Match fore diameter" for a flipped nose cone.** OpenRocket compares with the previous component's fore
    diameter, which is right only behind a tube. QtRocket compares with its aft diameter, where the cone meets
    it (`binding/PresetDiameterFilters.h`).
17. **"Filter by text" and the check box columns.** OpenRocket's filter also searches the "true" and "false" of
    the Favorite, Legacy and Filled columns, so "e" matches every part and "true" every legacy or filled one.
    QtRocket searches the text columns only (`dialogs/preset/ComponentPresetFilterModel.h`).

The component preset files:

18. **A broken component preset file.** A user's preset file with certain errors (a required element missing,
    an unknown shape or unit) ends OpenRocket's whole preset load with an internal error, so the files after it,
    the user's included, are left out. QtRocket leaves out that file alone and names it in the message after
    start-up (`file/preset/ComponentPresetDatabaseLoader.h` in the core).
19. **A number that is not finite** (NaN, INF, 1e999) in a preset file. OpenRocket gives it to the part.
    QtRocket leaves the part out (`file/preset/OpenRocketComponentLoader.h` in the core).

More OpenRocket bugs, found while porting, that QtRocket fixes the same way:

- **Changes the tab does not record.** Some answers of OpenRocket's ignition, deployment and separation dialogs
  change the design unseen: "Change all configurations ..." for a deployment on a cell with its own deployment,
  a separation whose altitude alone changes, and a few more. Its tables and its undo history miss them. QtRocket
  records every change (`flightconfig/FlightConfigurationEditing.h`).
- **Tab and the arrow keys in the parts library's table.** OpenRocket moves the selection without scrolling, so
  the selected part can leave the visible rows; and in a table that the filter emptied, Tab and then Close fail
  with an internal error. QtRocket scrolls to the new row and does nothing in an empty table
  (`widgets/TableRowTraversal.h`).
- **A stored column order below zero.** OpenRocket's parts library fails with an internal error. QtRocket
  ignores it (`settings/TableUiPreferences.h`).
- **`<` or `&` in a motor's cases or a file's name.** OpenRocket's "Compatible Cases" and its warnings about
  files it cannot import read them as HTML. QtRocket shows them as they are
  (`dialogs/motor/MotorInformationPanel.h`, `main/WidgetUserPrompts.h`).
- **Presets that cannot work.** A parachute without a line count, or a recovery device whose material is of the
  wrong kind, loads in OpenRocket and fails with an internal error when it is chosen, and a part without a part
  number stops OpenRocket's load as in bug 18. QtRocket leaves out the part, or the file without a part number
  (`file/preset/OpenRocketComponentLoader.h` in the core).
- **A special file among the preset or thrust-curve files.** A named pipe in a directory of preset or
  thrust-curve files makes OpenRocket's load wait forever, and a link to a device such as `/dev/zero` makes it
  read without an end. QtRocket reads regular files only, so its start, which reads these files before the first
  window, cannot hang on them (`file/preset/ComponentPresetDatabaseLoader.h` and
  `file/motor/MotorDatabaseLoader.h` in the core).

### Simulations, plots and CSV files

These go on from the numbers of the list above, as the source's comments give them ("OpenRocket bug 23"). The
user decided to fix them (U-M4-4).

The "Flight simulations" tab:

22. **A simulation pasted into another design.** OpenRocket's pasted simulation still reports its changes to the
    design it was copied from: renaming it or changing its settings marks that design as changed and leaves its
    own design saved, so closing its own design does not ask to save the change. In QtRocket it belongs to the
    design it was pasted into (`simulation/SimulationEditing.h`; `document/SimulationCopy.h` in the core).
23. **Sorting by the Warnings column.** A click on its header leaves OpenRocket's order as it was. QtRocket sorts
    by the number of critical warnings, then of normal ones, then of informational ones; a simulation without
    results comes first in the ascending order (`simulation/SimulationColumns.h`).
24. **New, Duplicate, Paste and Plot / Export in a sorted table.** With the table sorted, OpenRocket's Paste puts
    the simulations elsewhere in the list than after the selected one, and New, Duplicate, Paste and Plot / Export
    then select other simulations than the new or the plotted ones. QtRocket pastes after the simulation of the
    topmost selected row and selects the new or the plotted simulations themselves
    (`simulation/SimulationEditing.h`, `SimulationPanel.h`).
25. **The statuses that Copy puts on the clipboard.** Copy also puts the selected simulations on the system
    clipboard as text, with a Status column. A simulation without results has no line there, and OpenRocket then
    gives every later line the status of the simulation before it and leaves out the last statuses. In QtRocket
    each line has its own simulation's status (`simulation/SimulationTableCsvExport.h`).
26. **Clicks after columns were hidden or moved.** OpenRocket goes by the place of the column clicked: after the
    Status or the Warnings column is hidden or moved, a click in whatever column comes first runs an out-of-date
    simulation, and a double click in the second column opens the Warnings tab. QtRocket goes by the column
    itself, wherever it is (`simulation/SimulationTableView.h`).
27. **Paste without a selected simulation.** OpenRocket pastes simulations only while one is selected, so never
    into a design without simulations. QtRocket's Paste needs only simulations on the clipboard: without a
    selected one, they go to the end of the list (while the tab shows its table, which it hides while no flight
    configuration has motors). The Edit menu's Paste does the same while the Flight simulations tab is shown
    (`simulation/SimulationPanel.h`, `main/RocketActions.h`).
28. **The selection in a sorted table.** When a change reorders a sorted table, such as a run that changes the
    statuses or the values the table is sorted by, OpenRocket selects the same row numbers again, which then show
    other simulations; and when the tab is shown again with nothing selected, it selects the row numbers that
    were selected when the tab was left. QtRocket keeps the selection on its simulations, and selects them again
    when the tab is shown again. Only after an undo or a redo that adds or removes simulations, which replaces
    them all, does it select the same row numbers, as OpenRocket does (`simulation/SimulationTableModel.h`,
    `SimulationTableView.h`, `SimulationPanel.h`).

The simulation's settings:

29. **An edit of the launch into the wind, the standard atmosphere or the geodetic calculations.** OpenRocket
    does not count an edit of only "Always launch directly up-wind or down-wind", "Use International Standard
    Atmosphere" or "Geodetic calculations" as a change: the simulation stays "Up to date" with results that no
    longer match, and the dialog's Cancel undoes the design change made before the dialog opened instead of the
    edit. QtRocket counts these edits, so the results are out of date and Cancel undoes the edit
    (`simulation/SimulationOptions.h` in the core). Nor does QtRocket's Cancel undo a change made before the
    dialog opened, other than New simulation's addition (bug 30): OpenRocket's also undoes that earlier change
    after an edit taken back by hand, such as a rod length changed and changed back
    (`dialogs/simulation/SimulationConfigDialog.h`).
30. **Cancel of a new simulation after an edit.** For a simulation that New simulation has just added, Cancel asks
    whether to undo adding it, but after an edit in the dialog OpenRocket's Yes only undoes the edit, and the new
    simulation stays. QtRocket's Yes removes it (`dialogs/simulation/SimulationConfigDialog.h`).

The launch conditions and the wind editor:

31. **Two wind levels at one altitude.** OpenRocket's wind profile editor takes an altitude that another level
    already has. Deleting one of the two then deletes both, and a design saved with the two cannot be opened again
    ("Wind level already exists for altitude"). QtRocket's editor refuses that altitude, and a row's Delete
    removes that row's level alone (`dialogs/simulation/MultiLevelWindTableModel.h`).
32. **The order of the wind levels.** After an altitude edit, OpenRocket's wind profile editor sorts its rows but
    not the levels themselves, so the wind is interpolated between the wrong levels until the design is saved and
    opened again. QtRocket sorts the levels themselves, and the launch conditions (the rod's direction when the
    rocket is launched into a multi-level wind) follow the new order at once
    (`dialogs/simulation/MultiLevelWindTableModel.h`).
33. **"Delete level" with the mouse.** OpenRocket's wind profile editor deselects the row when the button takes the
    focus, which disables the button before the mouse button is released, so "Delete level" never deletes with
    the mouse. QtRocket's table keeps its selection when it loses the focus, so the button deletes the selected
    level; the profile keeps that level highlighted meanwhile (`dialogs/simulation/MultiLevelWindTableView.h`).
34. **Wind levels imported with the separator SPACE or TAB.** OpenRocket splits the lines at the word "SPACE" or
    "TAB" itself, so the import fails ('altitude column "altitude" not found in header row.'), and it stores the
    word as the CSV export's separator, which the export then shows as "S" or "T". QtRocket splits at the space or
    the tab, and stores that (`dialogs/simulation/CsvImportSettingsDialog.h`, `MultiLevelWindEditDialog.h`).
35. **An extremely low temperature.** For a launch temperature of -80 degrees Celsius or less, with "Use
    International Standard Atmosphere" unticked, OpenRocket reports an internal error the first time, and the
    field's message is the key "simedtdlg.error.temperatureTooLow", a text missing from its translations.
    QtRocket shows "Extremely low temperature" (`dialogs/simulation/SimulationConditionsPanel.h`).
36. **The summary of the multi-level wind.** OpenRocket's launch conditions write the summary of the wind levels
    again only when the wind profile editor closes, so "Reset to default" leaves it out of date, and the highest
    altitude it shows is never below 0 m ("Altitude range: -50 m - 0 m" for levels at -50 m and -10 m).
    QtRocket's summary follows every change of the levels, and shows "-50 m - -10 m"
    (`dialogs/simulation/WindLevelSummary.h`).
37. **Importing wind levels from a file whose name does not end in ".csv".** OpenRocket adds ".csv" to the name of
    the file chosen ("wind.txt" becomes "wind.txt.csv") and then cannot load it. QtRocket imports the file chosen
    (`dialogs/simulation/MultiLevelWindEditDialog.h`).

New simulations and runs:

38. **The Simulation page's "Geodetic calculations" and the Warnings page's three thresholds.** The Simulation
    page says that its settings apply to newly created simulations, but OpenRocket's new simulations start with
    fixed values for these four (the spherical approximation, 20, 30.48 and 15.24 m/s); only the "Reset to
    default" buttons of the Simulation options and Warnings tabs read the preferences. QtRocket's new simulations
    take them, and so does the Launch conditions tab's "Reset to default", which also resets these four:
    OpenRocket's resets them to the fixed values (`simulation/DefaultSimulationOptionFactory.h` in the core).
39. **The launch rod's direction into a multi-level wind above ground level.** With "Always launch directly
    up-wind or down-wind" and a multi-level wind whose altitudes are above ground level (AGL), OpenRocket points
    the rod into the wind at the launch site's altitude above sea level, counted from the ground: at a site 1000 m
    above sea level, the wind 1000 m up. QtRocket points it into the wind at the ground, where the rocket leaves
    the rod. A design saved so stores that direction as the rod's, and so does "Save as default" (OpenRocket stores
    the other one); the stored direction matters only once the box is unticked (`simulation/SimulationOptions.h`
    in the core).
40. **Cancel in the run dialog.** OpenRocket keeps the part of the flight simulated before the Cancel as the
    simulation's results, marked up to date, and its earlier results are lost. QtRocket keeps the earlier results
    and status (`dialogs/simulation/SimulationRunDialog.h`; `simulation/SimulationRun.h` in the core).

Plots:

41. **Events drawn together.** OpenRocket's plot draws the events within 0.05 s of the first of them as one line
    (or one icon) with one label: at the time of one of them taken at random, with their names in a random order,
    both of which change from one run of OpenRocket to the next. QtRocket draws them at the first event's time,
    with the names in time order (`plot/SimulationPlotModel.h` in the core).
42. **The colours of a plot of several stages.** OpenRocket draws every quantity of an axis, and its legend entry,
    in the colour of the axis's first quantity, while the Plot data tab shows each quantity in its own colour.
    QtRocket draws each in the colour the tab shows (`plot/SimulationPlotModel.h` in the core).
43. **The label of the x axis.** When the last event lies within 1 % of the end of the x axis, as in the time
    plots of every flight longer than 49.5 s, OpenRocket's plot loses the label of its x axis, and each stage
    chosen and each "Show events" widens the axis again. QtRocket keeps the label and widens the axis once
    (`plot/SimulationPlot.h`; `plot/SimulationPlotModel.h` in the core).
44. **The box of an aborted simulation.** OpenRocket's plot dialog hides the "Simulation Abort" box when it opens,
    though "Show errors" is ticked; the box appears once "Show errors" is unticked and ticked again, or a stage is
    chosen. QtRocket shows it from the start (`plot/SimulationPlot.h`).
45. **A right axis of infinite range.** When a plot's left axis starts or ends at exactly zero and the data of its
    right axis span zero, OpenRocket gives the right axis an infinite range. QtRocket keeps the right axis's
    range, so its automatic choice of the axes can differ from OpenRocket's. Of the plots of the examples' stored
    simulations, one differs: "Dual parachute deployment"'s first simulation with the preset "Simulation time step
    and computation time", where QtRocket puts the time step on the right (`plot/PlotConfiguration.h` in the core).
46. **A stage without a quantity of the plot.** When one stage's flight data lack a quantity that the plot shows,
    OpenRocket's plot fails with an internal error, and its automatic ranges leave that quantity out. QtRocket
    plots the quantity for the stages that have it, in the range of their data (`plot/PlotConfiguration.h` and
    `plot/SimulationPlotModel.h` in the core).
47. **Ctrl and the mouse wheel.** OpenRocket's plot dialog says "ctrl-mouse wheel to zoom x axis only" but zooms
    both axes. QtRocket zooms the x axis alone, as its own help text says ("cmd" on macOS, where Ctrl is the
    Command key) (`plot/PlotInputBindings.h`).
48. **A stage without data points.** OpenRocket matches the legend entries, the colours, the point shapes and the
    stages to the curves by counting, so a stage without points gives the curves after it the entries, colours,
    shapes and stages of others. QtRocket gives each curve those of its own quantity and stage
    (`plot/SimulationPlotModel.h` in the core).

The CSV export:

49. **Exporting a simulation that is not up to date.** The Export data tab's Export first runs the simulation
    again when it is out of date, but OpenRocket then writes the flight data the dialog opened with, under the
    description of the new run (its status, its warnings). QtRocket writes the new run's flight data
    (`dialogs/simulation/SimulationExportPanel.h`).
50. **A field separator of several characters.** OpenRocket's CSV dialogs show a stored separator by its first
    character only, so the next export writes another one: "<->" comes back as "<", and "SPACE", which bug 34
    stores, as "S". QtRocket shows the whole separator, and a stored "SPACE" or "TAB" as that item, the space or
    the tab (`widgets/FieldSeparatorComboBox.h`, `settings/CsvOptionPreferences.h`).
51. **A stored number of decimal places outside 0 to 15.** OpenRocket's simulation dialog then fails with an
    internal error for a simulation with results, and so do "Export simulation table as CSV file" and "Export
    simulation(s) as CSV file", before their file dialog opens. QtRocket's CSV options take 0 or 15, whichever
    is nearer (`settings/CsvOptionPreferences.h`).
52. **A quantity whose name is longer than 80 characters.** OpenRocket's preferences refuse a key that long, and
    the CSV export stores whether each quantity is ticked under its name, so exporting a simulation that has such
    a quantity (a custom expression's, or one a file brought) fails with an internal error after the file was
    chosen, before anything is written. QtRocket's preferences take keys of any length
    (`settings/CsvOptionPreferences.h`).
53. **An export that cannot be written.** When the Export data tab's file cannot be opened, OpenRocket shows its
    internal error dialog; when a write fails, it says nothing; and the Cancel of its progress dialog deletes the
    file while the export goes on writing it. QtRocket says "Error writing file" ("An error occurred while
    writing to the file:" and the reason) in both cases, and its export has no Cancel
    (`dialogs/simulation/SimulationExportPanel.h`).

The design view's flight estimate:

54. **Turning the estimate off and on.** After "Update estimated flight parameters in design window" (Preferences,
    Design) is unticked and ticked again, OpenRocket's design view shows no flight estimate until the design
    changes. QtRocket shows it again when the Preferences dialog refreshes the design windows
    (`figure/BackgroundSimulation.h`).
55. **A flight configuration without a simulation.** When the selected flight configuration has no simulation,
    OpenRocket's design view shows N/A, but keeps the line "Simulation Aborted: ..." of the simulation it showed
    before, one of another configuration (and, with "Run out-dated simulations when you open the simulation tab"
    while that tab is shown, that simulation's values too). QtRocket shows N/A alone
    (`figure/BackgroundSimulation.h`).

More OpenRocket bugs, found while porting, that QtRocket fixes the same way:

- **The columns of the simulations table, all shown.** OpenRocket reads a stored empty list of hidden columns as
  no choice. So a design saved with every column shown (the "Sim. Stepper" column too) opens with that column
  hidden again, or with the columns that "Save as default" hid; and "Save as default" with every column shown
  makes new designs hide the stepper column all the same. A design whose stored choice is not a text (a file
  edited by hand) makes OpenRocket fail with an internal error. QtRocket keeps the choice as it was stored, and
  ignores one that is not a text (`simulation/SimulationColumnVisibility.h`).
- **Removing the last plot of the Plot data tab.** OpenRocket fails with an internal error when the last row of
  "Y axis types" is removed. QtRocket removes it (`dialogs/plot/PlotPanel.h`; `plot/PlotConfiguration.h` in the
  core).
- **Stage names such as "A", "A(1)" and "A".** OpenRocket numbers repeated stage names for its plot dialog and
  its Export data tab, and fails with an internal error for such names. QtRocket's plot dialog numbers them
  "A(1)", "A(1)(1)" and "A(2)" (`plot/PlotUtil.h` in the core).
- **A value below about 5.6e-309 in a plot's tool tip.** OpenRocket's tool tip fails with an internal error.
  QtRocket shows the value's first digits (`util/DecimalFormatter.h` in the core).
- **"Load from file...", the reload button and "Clear" of the aerodynamic lookup tables.** Each of them shows
  both of OpenRocket's tables again, which throws away an edit of the other table's text: its "(modified)" goes,
  and OK keeps the old rows. QtRocket leaves the other table alone while it holds an edit
  (`dialogs/simulation/AerodynamicLookupDialog.h`).
- **A stored column index below zero for the wind import.** OpenRocket's "Wind Data Import Settings" dialog, and
  with it the import, fails with an internal error until the preferences are reset. QtRocket starts that index
  at 0 (`dialogs/simulation/CsvImportSettingsDialog.h`).
- **A ticked quantity that the exported stage does not have.** The Export data tab lists the quantities of the
  first stage's flight data. When the stage chosen in "Stage to export" lacks one that is ticked, OpenRocket's
  export fails with an internal error after writing the file's comments. QtRocket says "Error writing file"
  with the quantity's name and writes nothing, as it also does when the flight data of a run the Export made
  lacks one (data that only QtRocket writes: bug 49) (`dialogs/simulation/SimulationExportPanel.h`).

### Appearance, decals, scale, materials, the design view and the theme

These go on from the numbers of the list above, as the source's comments give them ("OpenRocket bug 56"). The
user decided to fix them (U-M5-5, U-M5-6, and for 100-103 the decisions of 2026-11-29). Bugs 97 and 98 do not
apply (the user's decision U-M5-4): 98 is in OpenRocket's "Character Spacing:", which QtRocket leaves out with
"Font Style:", and 97 in the UI page's tooltips that name wrong defaults, of which QtRocket keeps only that of
"Font Size:", as OpenRocket's text (see Preferences).

The Appearance tab, its decals and "Save decal images":

56. **"Use default style".** Ticking it leaves OpenRocket's component with a colour of its own all the same: the
    colour button writes back the default colour it shows, so the design saves that colour, and the component no
    longer follows a later change of the default. QtRocket's component is left without a colour of its own: the
    tab's colour buttons write only a colour chosen in their colour dialog (`configdialog/AppearancePanel.h`).
57. **The line style's "Default style".** The first item of OpenRocket's "Component line style:" list is blank,
    and choosing it does nothing. QtRocket's reads "Default style", and choosing it leaves the component without
    a line style of its own, so that it takes the default (`configdialog/AppearancePanel.h`).
58. **The hex colour fields.** OpenRocket writes a hex field's colour on every Enter and every loss of the focus,
    and writes it opaque: a translucent paint becomes opaque when its field is only clicked into and left, and
    for several components the write gives every one of them the main component's colour. QtRocket's field
    writes only a text that was changed, and keeps the colour's opacity (`configdialog/HexColorField.h`).
59. **"Use default appearance" for several components.** OpenRocket gives the other selected components the
    main component's default appearance as an appearance of their own, which the design then saves: a body
    tube's spiral-wound paint and texture on a fin set, say. QtRocket leaves every selected component without an
    appearance of its own, so that each takes its own default (`binding/AppearanceEditing.h`).
60. **"Use default appearance" on the Inside tab** (Right Side for fin sets). OpenRocket's also removes the
    outside appearance of every selected component, which unticking the box does not bring back, and gives the
    inside an explicit copy of the default. QtRocket's leaves the inside without an appearance of its own and
    the outside as it was (`binding/AppearanceEditing.h`).
61. **The "Use default" boxes.** OpenRocket's "Use default style" and "Use default appearance" keep the state they
    had when the tab opened, so after "Save as default style" the box stays unticked although the component has
    no colour of its own any more. QtRocket's boxes always show the component's state
    (`configdialog/AppearancePanel.h`).
62. **Escape and the close button of "Edit decal".** OpenRocket's act as OK: the graphics editor starts.
    QtRocket's cancel, as Cancel does (`dialogs/EditDecalDialog.h`).
63. **A "Command Line" graphics editor.** OpenRocket waits two seconds for the program, with its window frozen,
    reports an exit code other than 0, and then ends the program, so that the editor closes after two seconds.
    QtRocket starts the program and leaves it running; it reports only a program that cannot be started
    (`util/DecalEditor.h`).
64. **When "Save decal images..." is enabled.** OpenRocket sets the File menu item's state when the window
    opens, so a design that gets its first decal image cannot save it until it is opened again, and one whose
    last image was deleted keeps the item enabled. QtRocket's item follows every change of the design: it is
    enabled whenever the design has decal images (`main/DecalExport.h`).
65. **A decal image whose file is missing, during "Save decal images...".** OpenRocket asks for the file, as
    QtRocket does, but then saves nothing: the export has to be chosen again. QtRocket saves the decal from the
    file chosen; answering No to looking for it still ends the export (`main/DecalExport.h`).
66. **Two decal images of the same file name saved to one folder,** such as a design's `decals/balsa.jpg` and the
    built-in `/datafiles/textures/balsa.jpg`. OpenRocket writes both to one file, the second over the first,
    silently after "Overwrite all" or after asking whether to overwrite the file it has just written. QtRocket
    numbers the later one, `balsa (1).jpg` (or the next free number), comparing the names without regard to
    case, so that an export gives the same files on every platform (`main/DecalExport.h`).

Scale:

67. **A trapezoidal fin's tab.** For a tab placed from the middle of the root chord (the default) or from its
    bottom, OpenRocket's scale moves the tab along the fin, by half the change of the root chord (from the
    bottom, by all of it): scaled by 200 %, a tab as long as its fin's 5 cm root chord ends 2.5 cm behind the
    fin. QtRocket scales the tab in place, and a tab position of 0 stays 0. The tab of an elliptical or freeform
    fin is in place in both, but OpenRocket keeps, hidden, the tab's offset for the fin's old length, so that the
    next change of the tab's length moves the tab; QtRocket's offset is that of the scaled fin
    (`rocket/ComponentScaler.h` in the core).
68. **The undo step of a scale.** After a scale, OpenRocket's Undo item names no action ("Undo") or the action
    before the scale ("Undo (Modify Body Tube)"). QtRocket's names the scale: "Undo (Scale rocket)" for the
    entire rocket, "Undo (Scale components)" for the selection with its subcomponents, and "Undo (Scale
    component)" for the selected components alone, however many, and for Scale Fin (`util/DesignScaling.h`).
69. **A scale by 100 %.** OpenRocket's changes nothing, but adds an undo step and marks the design as changed.
    QtRocket's does nothing at all (`util/DesignScaling.h`).
70. **Override masses and CG overrides.** OpenRocket's scale changes an overridden CG, and with "Update explicit
    mass values" an overridden mass, only while "Scale component offsets" is ticked too, which it is not at
    first for "Only selected component(s)". QtRocket scales them whatever "Scale component offsets" says
    (`rocket/ComponentScaler.h` in the core).
71. **"Scale from" with no component or several selected.** OpenRocket's scale dialog starts "Scale from" and
    "to" at the diameter of the last symmetric component in the tree, or at 10 cm when that one is below 1 mm:
    "Parallel booster staging" opens at its booster's 3.37 cm, and "Pods--airframes and winglets" at 10 cm.
    QtRocket starts at the largest diameter, as OpenRocket's own comment intends: 5.74 cm and 3.37 cm
    (`util/DesignScaling.h`).
72. **Tube fin sets.** OpenRocket's scale leaves tube fins at their length, outer radius and wall thickness.
    QtRocket scales them, the outer radius unless it is automatic (`rocket/ComponentScaler.h` in the core).

Materials (the Materials page of the Preferences; 75, 78 and 79 also through a material box's "Add custom
material"):

73. **Editing a design's own material in a design opened from a file.** OpenRocket's Materials page changes one
    of the components that use it: the others keep the old values, which then show in no list. QtRocket changes
    every component of the design that holds the material (as in OpenRocket, the edit cannot be undone)
    (`dialogs/MaterialEditPanel.h`; `document/OpenRocketDocument.h` in the core).
74. **Edit of a built-in material.** The page says "The built-in materials cannot be modified.", but after OK,
    even with nothing changed, OpenRocket removes the built-in material for the rest of the session (from every
    material box and the table), stores a user-defined copy of it, and makes it a material of every open design
    that uses it. QtRocket keeps the built-in material and adds only the dialog's: a changed material becomes a
    new user-defined one. An unchanged one changes nothing while "Add material to application database" is
    ticked; unticked, it gives the window's design a copy of the built-in as its own material, and marks the
    design as changed. That copy is not user-defined (OpenRocket's is), so that Delete and Revert all leave it, as
    they leave every material that is not user-defined, and Edit changes it as any of the design's materials
    (`dialogs/MaterialEditPanel.h`).
75. **A new material equal to an application material.** When "Add custom material" or the page's New makes a
    material with the name and values of an application material (Balsa, say), "Add material to application
    database" unticked, OpenRocket marks the application's material itself as the design's: the page then shows
    Balsa's scope as "Document" among the application's materials, and every design that takes Balsa afterwards
    saves it as its own material. QtRocket gives the design a copy, and the application's material stays as it
    was (`binding/MaterialBinding.h`, `dialogs/MaterialEditPanel.h`).
76. **Delete of an application material that several designs use.** OpenRocket's warning "Material used by
    component(s)" lists every design that uses it, but only the design whose window opened the Preferences gets
    it as its own material, whether it uses it or not; in the other designs, components then hold a material that
    no list shows. QtRocket makes it a material of every open design that uses it, as Edit does
    (`dialogs/MaterialEditPanel.h`).
77. **The grey rows of the Materials page.** OpenRocket greys a row when the material at its place in the
    unsorted table is built-in, so once the table is sorted it greys rows of user-defined materials and draws
    built-in ones normally. QtRocket greys the row of each built-in material (`dialogs/MaterialTableModel.h`).
78. **A material without a name.** OpenRocket's custom material dialog takes an empty or blank name, and a design
    saved with that material opens again with the component's default material and the warning "Illegal
    material specification, ignoring.". QtRocket's OK stays disabled while the name is empty or blank
    (`dialogs/CustomMaterialDialog.h`).
79. **A shear modulus of 0.** OpenRocket's "In-Plane Shear Modulus (G):" goes no lower than 1 Pa, so 0 is stored
    as 1 Pa: the material then differs from the same material without a shear modulus, and the Materials page
    shows it as "0 GPa". QtRocket's field goes down to 0 (`dialogs/CustomMaterialDialog.h`).
80. **A material that only fin fillets use.** OpenRocket's Materials page does not count a fin set's fillet
    material as in use: Delete removes such an application material without its warning, and neither Delete nor
    Edit keeps it as the design's material, so that the fillets hold a material that no list shows. QtRocket
    counts the fillets (`rocket/MaterialUse.h` in the core).
81. **Revert all.** OpenRocket removes every user-defined material, also those that components of open designs
    use, which then hold materials that no list shows. QtRocket applies Delete's rules without their messages:
    an application material in use becomes a material of every open design that uses it, a design's own
    material in use stays, and the others go (`dialogs/MaterialEditPanel.h`).
82. **Cancel in the Preferences after the Materials page.** The page changes the materials at once, and no
    Cancel takes that back in OpenRocket either, but OpenRocket's Cancel puts the user-defined materials of the
    dialog's opening back into the stored preferences: a material deleted on the page comes back at the next
    start, and one added there can be lost then. QtRocket's Cancel keeps the user-defined materials as the page
    left them (`dialogs/PreferencesDialog.h`).
83. **"Reset all preferences" and the user-defined materials.** OpenRocket removes them from the stored
    preferences only, so its material boxes and its new Materials page list them until the next start. QtRocket
    removes them from its lists at once; components that use one keep it, and a design's own materials stay, so
    the page still lists a user-defined material that the design holds (`dialogs/PreferencesDialog.h`).
84. **`<` or `&` in the messages about materials in use.** "Cannot remove material" and "Material used by
    component(s)" list the designs and their components. OpenRocket puts their names in as HTML, so that a name
    with `<` or `&` garbles the message or hides part of it. QtRocket shows the names as they are
    (`dialogs/MaterialEditPanel.h`).
85. **What marks the design as changed.** OpenRocket marks the window's design as changed after every action of
    the Materials page, also one that changes only the application's materials. QtRocket does so only when the
    design's components or its own materials change: an action on the application's materials alone, an Edit
    that changes nothing of the design and a refused Delete leave a saved design saved. An Edit of a
    user-defined application material that the design uses, changed or not, gives the design a copy of it and
    marks it as changed, as in OpenRocket. For a built-in material, see 74 (`dialogs/MaterialEditPanel.h`).

The calipers:

86. **Snapping to a nose cone or transition seen at an angle.** OpenRocket puts the snap targets at the ends and
    shoulders of a nose cone or transition at the radius times the cosine of the component's turn from the axis,
    where the outline is drawn at the radius itself: in a turned figure (at 30 degrees, at 87 % of the radius),
    in a pod or booster set placed at an angle around the body (at 90 degrees on the pod's axis, at 180 degrees
    top and bottom swapped), and in the top view, where they all lie on the axis, so that the horizontal
    calipers snapped to a nose cone's two aft corners measure 0 instead of its diameter. QtRocket's targets lie
    on the outline (`figure/TransitionSnapProvider.h` in the core).
87. **The tip of an elliptical fin.** OpenRocket's snap target for an elliptical fin's tip is the fin's highest
    point as drawn, which is the tip only for a fin that points upward: for a fin that points downward in the
    figure (the lower two of a set of three, say) it is a point of the root, and the tip is no target.
    QtRocket's target is the tip (`figure/FinSetSnapProvider.h` in the core).
88. **Turning the calipers off while snap mode waits for a click.** OpenRocket stays in snap mode: the design view
    goes on showing "Select the edge or point to snap caliper 1 to" instead of the rocket's information, ignores
    presses, and takes the next click for the snap. QtRocket leaves snap mode (`figure/CaliperManager.h`).
89. **"Show CG/CP" and the calipers.** Unticking "Show CG/CP" hides OpenRocket's calipers, which can still be
    dragged meanwhile. QtRocket goes on showing them (`figure/RocketFigure.h`).

The design view's images and View settings:

90. **The CG and CP in the design view's images.** The image of "Capture design view" and the preview image of a
    saved design show the design unturned, but OpenRocket draws the CG and CP marks where the live view has them,
    placed for its view and its turn: a design saved while the back view shows has no CG and CP in its preview,
    and from the top view or a turned figure the CG mark is in the wrong place. QtRocket places the marks for
    the image's own view in both (`figure/DesignViewImage.h`; see Files).
91. **"Reset to factory default" in View settings, once a default is saved.** After "Save as Default" has saved
    a colour for new designs, OpenRocket's reset button is enabled also for a design without a colour of its
    own; it shows the theme's colour until the dialog closes and the saved default after that, and it is still
    enabled when the dialog opens again. QtRocket's reset button is enabled only while the design has a colour of
    its own; it removes that colour and shows at once the one the design then has, the saved default or else the
    theme's (`dialogs/DisplaySettingsDialog.h`).
92. **The theme's colour in View settings, once a default is saved.** With a colour saved for new designs,
    OpenRocket stores no colour chosen that is the theme's own, so that the view goes on showing the saved
    default. QtRocket stores every colour chosen but the one the design shows without a colour of its own (the
    saved default, else the theme's), which removes the design's own (`dialogs/DisplaySettingsDialog.h`).
93. **Cancel in View settings.** For a design that was saved when the dialog opened, OpenRocket's Cancel, Escape
    and close button mark the design as saved again, but the window's title keeps its `*`. QtRocket's title
    loses it (`dialogs/DisplaySettingsDialog.h`, `main/WindowManager.h`).
94. **A decal image named `preview.png`.** Only a design file written by another program can name a decal image
    so (QtRocket and OpenRocket store theirs under `decals/`). OpenRocket cannot save such a design: its save
    fails with "duplicate entry: preview.png", as it also writes its preview image under that name. QtRocket
    saves the design without a preview image (`main/DocumentFileOperations.h`).

The theme:

95. **Cancel in the Preferences after a theme was chosen.** OpenRocket's UI page applies the theme chosen at once,
    and its Cancel puts the old theme back into the preferences but leaves the chosen one on screen. QtRocket's
    Cancel applies the restored theme again (`dialogs/PreferencesDialog.h`).
96. **"Reset all preferences" and the theme.** OpenRocket keeps the old theme on screen until it is started
    again. QtRocket applies the default theme, "Auto (detect)", at once, and the reopened UI page shows it
    (`dialogs/PreferencesDialog.h`).

Units:

99. **kg/cm^3.** OpenRocket's kg/cm^3, a unit of bulk density (the Units page's "Bulk density:", a mass
    component's density, a bulk material's), is 1,000,999 kg/m^3: a density typed in it is stored 0.1 % too high
    and one shown in it is 0.1 % too low, and a component preset file whose material gives its density in kg/cm^3
    loads it 0.1 % too dense. QtRocket's kg/cm^3 is 1,000,000 kg/m^3 (`unit/UnitGroup.h` in the core).

Texts OpenRocket means to show, and the graphics editor's path (the user's decisions of 2026-11-29). OpenRocket
looks the first three texts up with the name or message where its key belongs, finds nothing and shows the name
or message alone:

100. **The texture preview's "Used by" lines.** OpenRocket lists each component by its name alone. QtRocket's
     lines read `- <component> (outside)` and `- <component> (inside)`, as OpenRocket's texts say
     (`widgets/DecalListModel.h`).
101. **The question of the Appearance tab's Delete.** OpenRocket asks with the image's name alone. QtRocket asks
     `Delete texture '<name>'?`, with "This removes it from all components." on a second line
     (`configdialog/DecalFileActions.h`).
102. **The errors of "Create texture".** OpenRocket shows the reason alone. QtRocket shows
     `Unable to create texture: <reason>` when the texture cannot be made, and
     `Failed to write texture data: <reason>` when its file (or the temporary folder for it) cannot be written
     (`configdialog/DecalFileActions.h`).
103. **A graphics editor whose path holds a backslash.** "Select Graphics Editor Program" (in "Edit decal" and on
     the Graphics page) puts the program into the command line in double quotes only when its path holds a
     space or a tab, and in the command line a backslash outside quotes escapes the next character: on Windows,
     an editor in `C:\GIMP\gimp.exe` becomes `C:GIMPgimp.exe` and does not start. QtRocket also quotes a path
     that holds a backslash. A path typed into the command line by hand without quotes still loses its
     backslashes, as in OpenRocket (`util/EditorCommandLine.h`).

More OpenRocket bugs, found while porting, that QtRocket fixes the same way:

- **Cancel in View settings while something else changed.** OpenRocket's Cancel, Escape and close button mark a
  design that was saved when the dialog opened as saved again, whatever else changed while it was open: a decal
  image saved in the graphics editor, a flight estimate that finished, another of the design's settings.
  Closing the window then asks nothing, and that change is lost. QtRocket puts the dialog's colours and 3D
  settings back and marks the design as saved only when they were the only change; otherwise it stays unsaved,
  with the `*` in its title (`dialogs/DisplaySettingsDialog.h`).
- **A texture too large to make.** OpenRocket's "Create texture" makes an image of any size: at 2000 DPI a body
  tube 0.5 m long and 10 cm across takes about 3.9 GB, so that OpenRocket runs out of memory or freezes its window
  while it writes the file. QtRocket refuses a texture of more than 67,108,864 pixels (the most its image reader
  reads back) and asks for a lower resolution; at the default 300 DPI that is a texture of more than about
  0.48 m^2: a tube's surface, a nose cone's or transition's largest circumference times its length, or the
  rectangle around a fin (`util/TextureCreationService.h`).
- **A stored resolution or outline width out of range.** A resolution below 10 or above 2000 DPI, or for a fin
  set an outline width above 50, stored in the preferences (a file edited by hand) makes "Create texture" fail
  with an internal error in OpenRocket, before its dialog opens. QtRocket's dialog shows the nearest value it
  allows (`dialogs/TextureCreationDialog.h`).
- **A texture whose image file has gone.** Pointing at such a texture in the Appearance tab's texture box makes
  OpenRocket's preview fail with an internal error, again at every move of the pointer over it, so that the
  window cannot be used while the pointer rests there. QtRocket's preview says "Preview not available"
  (`widgets/DecalListModel.h`).

### The 3D view

These go on from the numbers of the lists above, as the source's comments give them ("OpenRocket bug 104"). The
user decided to fix them (U-M6-2, and for 125 and 126 the decisions of 2026-12-08 and 2026-12-09). The 3D views
themselves, and QtRocket's other differences there, are in the section The design view's 3D views.

The shapes the 3D views draw:

104. **Tube fins.** OpenRocket's 3D views draw a tube fin set's tubes half inside the body tube, their axes on its
     surface ("Tube fin rocket"). QtRocket's tubes touch the body tube, as in the 2D figure
     (`figure3d/RocketMeshBuilder.h` in the core).
105. **A fin set of height 0.** A trapezoidal fin set's Height field takes 0, and such a fin set makes
     OpenRocket's whole 3D view fail with an internal error. QtRocket draws the design, that fin set without its
     faces, which have no area (`figure3d/FinSetGenerator.h` in the core).
106. **A mass component placed off the axis.** A parachute, streamer, shock cord or mass component placed away
     from the axis is drawn mirrored in OpenRocket's 3D views, at the opposite radial direction: one at 90
     degrees shows at 270 degrees. QtRocket draws it where the 2D figure has it (`figure3d/MassObjectGenerator.h`
     in the core).
107. **A motor in a tube that is no motor mount.** After "This component is a motor mount" is unticked, the
     flight configurations keep the tube's motors, and OpenRocket's 3D views still draw them. QtRocket draws a
     motor only in a motor mount, as the 2D figure does (`figure3d/RocketMeshBuilder.h` in the core).
108. **Canted fins.** OpenRocket's 3D views draw fins without their cant. QtRocket turns each fin by its cant
     angle, as the 2D figure does (`figure3d/RocketMeshBuilder.h` in the core).
109. **The light on nose cones and transitions.** OpenRocket lights the slanted side of a nose cone or transition
     as if it sloped the other way, front to back. QtRocket lights it as it slopes (`figure3d/TubeGenerator.h` in
     the core).
110. **The aft end of a filled part.** The flat aft end of a nose cone, transition or body tube with "Filled"
     ticked faces forward in OpenRocket's 3D views, so that seen from behind the part has no end. QtRocket's
     faces aft (`figure3d/TubeGenerator.h` in the core).
111. **The light at a fin's root.** OpenRocket lights the part of a fin's root that follows the body tube's curve
     as if it faced into the fin. QtRocket lights it as facing out of the fin (`figure3d/FinSetGenerator.h` in the
     core).
112. **The step inside a hollow part at its shoulder.** When the shoulder of a hollow nose cone or transition is
     wider inside than the part's end, OpenRocket lights the ring between their inner walls as if it faced the
     other way. QtRocket lights it as it faces (`figure3d/TubeGenerator.h` in the core).
113. **A motor's nozzle.** OpenRocket lights the cone of a motor's nozzle as if it faced forward. QtRocket lights
     it as the cone it is (`figure3d/MotorGenerator.h` in the core).
114. **A rail button's flange.** OpenRocket lights the underside of a rail button's flange as if it faced up.
     QtRocket lights it as facing down (`figure3d/RailButtonGenerator.h` in the core).

Their colours, textures and transparency:

115. **Decals whose edges are "Repeat & Mirror" or "Sticker".** OpenRocket's "3D Finished" draws both as "Clamp
     Edge Pixels": the image's edge pixels stretched over the rest of the component. QtRocket repeats a "Repeat &
     Mirror" decal mirrored, and shows a "Sticker" once, with the component's paint around it, as the
     Appearance tab names them (`figure3d/TextureWrap.h` and `figure3d/MaterialBinding.h` in the core).
116. **Motors in "3D Unfinished" and "3D Figure".** OpenRocket draws a motor with its mount's look: in "3D
     Unfinished" with the default appearance of its mount's kind (the motor's own texture lost), and
     see-through as its mount is: a motor whose mount is a body tube at 20 % opacity in "3D Unfinished" and at
     10 % in "3D Figure". QtRocket draws a motor in its own appearance in "3D Unfinished", and opaque in both;
     in "3D Figure" it keeps its mount's colour, as in OpenRocket (`figure3d/MaterialBinding.h` and
     `figure3d/TransparencyPolicy.h` in the core).
117. **"3D Figure" after a new default colour.** OpenRocket's "3D Figure" keeps each kind of component's default
     colour as it first read it, until OpenRocket is started again: after "Save as default style" or "Reset all
     preferences", the 2D figure shows the new default and "3D Figure" the old one. QtRocket's shows the new one
     at once (`figure3d/MaterialBinding.h` in the core, `figure3d/View3D.h`).

Clicks, the overlay and the background:

118. **The overlay over the 3D views.** OpenRocket's 3D views paint an overlay of their own, which takes the
     flight figures only from a stored simulation that is up to date: when the selected flight configuration has
     motors but no such simulation, it shows "Calculating..." for good, where the 2D views show the design view's
     flight estimate. QtRocket's 3D views show the 2D views' overlay, its figures, warnings and flight estimate,
     in the 3D text colour (`figure/View3DOverlay.h`, `figure/RocketPanel.h`).
119. **Shift+click in a multi-selection in 3D.** With several components selected, a Shift+click on one of them
     in OpenRocket's 3D view takes another one out of the selection, and the one clicked stays. QtRocket's takes
     out the one clicked, as in 2D (`figure/RocketPanel.h`).
120. **A click inside a multi-selection in 3D.** A plain click on one of several selected components reduces
     OpenRocket's 3D outline to that component, while the component tree keeps them all selected. QtRocket's
     outline follows the tree (`figure/RocketPanel.h`).
121. **The 3D background after a change of theme.** When the theme changes (the platform's light or dark scheme,
     or the UI page's theme), OpenRocket's 3D view takes the new theme's background even when the design, or the
     default saved for new designs, has a "3D View Background" of its own (View settings), until the view comes
     back from 2D or View settings applies the colour again. QtRocket's view keeps that colour; only a view
     without one takes the theme's (`figure3d/View3D.h`, `figure/DesignViewColors.h`).

View settings, the Graphics page and the design file:

122. **Cancel in View settings and the design's 3D settings.** OpenRocket's Cancel, Escape and close button write
     the design's own 3D settings ("3D Rendering" and the Advanced tab) back so that each one equal to this
     computer's default is dropped, also when nothing was changed, and then mark a design that was saved as
     saved. The settings are gone from the open design without its being marked modified: it follows this
     computer's defaults from then on, and the next save, made for any other change, writes it without them, so
     that on another computer, or after the defaults have changed, it shows other 3D settings than before.
     QtRocket's Cancel puts back the settings as the design held them (`dialogs/DisplaySettingsDialog.h`).
123. **Cancel and "Reset all preferences" with open 3D views.** The Graphics page's "Enable multisample
     anti-aliasing (MSAA)", "Disable shadows and post-processing during 3D interaction" and "3D drag
     sensitivity:" reach the open 3D views at once. OpenRocket's Cancel and "Reset all preferences" put the
     preferences back, but the open 3D views keep the discarded drag sensitivity until they are made again, and
     the discarded MSAA and "Disable shadows and post-processing during 3D interaction" until another
     preference is changed. QtRocket's views take the settings put back or reset (`dialogs/PreferencesDialog.h`,
     `figure3d/View3D.h`).
124. **A stored 3D drag sensitivity above 5.** One stored in the preferences (by OpenRocket's Import preferences,
     or in a file edited by hand) keeps OpenRocket's preferences dialog from opening. QtRocket's Graphics page
     shows 5, and the value stored stays until the spinner is changed (`dialogs/GraphicsPreferencesPanel.h`).
125. **"3D Figure" after a change of the anti-aliasing.** When "Enable multisample anti-aliasing (MSAA)"
     (Preferences, Graphics) is ticked or unticked with a 3D view open, or, while it is ticked, the "Level of
     detail:" of View settings' "3D Rendering" box is changed (each level takes another number of samples),
     OpenRocket's view can go on drawing its see-through parts (those of "3D Figure", say) against an old depth
     buffer, which the change deleted: they are hidden where they should show, or show where they should be
     hidden. QtRocket's view makes its transparency's buffers again whenever it makes its scene's again
     (`figure3d/WeightedBlendedTransparency.h`).
126. **A design's 3D level of detail after reopening.** OpenRocket's loader drops every document preference of
     type "integer" or "double", the types its own saves give a design's numbers: a design's 3D level of detail
     ("Level of detail:" in View settings' "3D Rendering" box) is lost when the file is opened again, and the
     next save drops it. QtRocket keeps them (`file/openrocket/DocumentPreferencesHandler.h` in the core).

More OpenRocket bugs, found while porting, that QtRocket fixes the same way:

- **The origin axes and the light visualizers in "3D Unfinished".** With "Show origin axes" or "Show light
  visualizers" (View settings, Advanced) ticked, OpenRocket's "3D Unfinished" fails with an internal error, and
  its 3D view stops drawing. QtRocket draws them in their own colours there (`figure3d/MaterialBinding.h` in the
  core).

### Component analysis

These go on from the numbers of the lists above, as the source's comments give them ("OpenRocket bug 127"). The
user decided to fix them (U-M7-4; 171, found while porting, the user numbered later). The dialog itself (Tools >
Component analysis), and QtRocket's other differences there, are in the section Component analysis.

127. **"No components selected" at every export.** OpenRocket's check of the Export tab's variables is the wrong
     way round: every export with a ticked variable asks "No components selected" and lists every ticked
     variable as having none. QtRocket asks only about ticked variables left without components, which does not
     happen, as the rocket takes the place of a choice left empty (bug 132)
     (`dialogs/componentanalysis/CAExportPanel.h`).
128. **The conditions of a sweep.** QtRocket's Plot / Export tab sweeps at the conditions the General tab shows
     now. OpenRocket sweeps at the General tab's conditions of when the dialog was opened, except that each sweep
     leaves its swept condition at the General tab's value of that moment, which later sweeps of the other
     conditions use (while the CSV file's header prints the current conditions); and its design view turns and
     recomputes at every point of a sweep (`componentanalysis/CAParameterSweep.h` in the core,
     `dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h`).
129. **Total Cl in plots and exports.** The Total Cl that a component analysis plot or export shows is the roll
     forcing coefficient less the roll damping coefficient, as the Roll dynamics table shows it. OpenRocket's
     plots and exports add the damping (`componentanalysis/CAParameterSweep.h` in the core).
130. **A narrowed sweep range.** A sweep range narrowed in the Plot / Export tab can be widened again, up to the
     condition's default range. In OpenRocket the narrowed range bounds every later range until OpenRocket is
     started again (`dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h`;
     `componentanalysis/CADomainRange.h` in the core).
131. **An axis of negative values.** The axis of a component analysis plot whose values are all negative spans
     those values. OpenRocket stretches it up to zero (`plot/CAPlotConfiguration.h` in the core).
132. **A component removed or made inactive after it was chosen.** When a plot or an export is made, a component
     chosen for it that has been removed since, or that is in a stage turned off, is dropped, and the rocket takes
     the place of a choice left empty; the row shows the change. OpenRocket's Plot fails with its internal error
     dialog, and so does its export, after writing the file's comments. The plot rows' "Select components" offers
     the components there are now; OpenRocket's offers those there were when the row was made or its quantity
     last chosen (`dialogs/componentanalysis/CAComponentChooser.h`, `CAPlotPanel.h`, `CAExportPanel.h`;
     `file/CsvExport.h` and `plot/CAPlotModel.h` in the core).
133. **Closing another window.** Closing a design window closes OpenRocket's component analysis dialog also when
     it shows another window's design, and forgets the settings kept for another design. QtRocket closes the
     dialog, and forgets the settings kept for a design, only with that design's own window
     (`main/ComponentAnalysisRequests.h`).
134. **Dragging in "Select Components".** A drag in OpenRocket's component chooser moves the design's
     components, as in the design window's tree. QtRocket's chooser takes no drag or drop
     (`tree/SelectableComponentTreeView.h`).
135. **A stage selection the force analysis cannot handle.** With such a selection (an active stage below two
     inactive ones), QtRocket's General tab shows the masses and CGs with empty CP and CNa cells, no drag or roll
     rows, and the reason among the warnings; a plot or an export shows the reason and stops. OpenRocket shows its
     internal error dialog when the dialog opens and at every change, and at every plot or export
     (`componentanalysis/ComponentAnalysisTables.h` in the core,
     `dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h`, `ComponentAnalysisPlotExportPanel.h`).

Found while porting, and numbered later by the user:

171. **A component analysis plot that reaches infinity.** Some values of a sweep can be infinite (the roll damping
     coefficient at Mach 0 of a design with tube fins, "Tube fin rocket"); OpenRocket's plot then gets an infinite
     axis, refuses to draw and fails with an internal error. QtRocket draws the plot: a curve breaks where its
     value is infinite, and the axis spans the finite values (`plot/CAPlotConfiguration.h` in the core,
     `plot/CAPlot.h`).

### Simulation extensions

These go on from the numbers of the lists above, as the source's comments give them ("OpenRocket bug 136"). The
user decided to fix them (U-M7-4; 170, found while porting, the user numbered later). The extensions of the
simulation settings' Simulation options tab, their "Add extension" menu and configuration dialogs, and QtRocket's
other differences there, are in the section Simulation extensions.

136. **Adding, copying, configuring or deleting an extension.** In OpenRocket none of these is a change of the
     simulation: its results stay "Up to date", so that OK runs nothing, the design is not marked as changed, so
     that closing its window loses the change without a question, and the settings dialog's Cancel keeps it. In
     QtRocket each of them is a change: the simulation's results are out of date, so that OK runs it again, the
     design is marked as changed, and Cancel takes the change back. A configuration dialog closed without a change
     changes nothing (`dialogs/simulation/SimulationExtensionList.h`; `simulation/Simulation.h` in the core).
137. **An extension's settings after an undo.** After an undo or a redo, OpenRocket's simulation holds the very
     extension objects of its undo history, so that configuring an extension then changes the history too: a
     redo and an undo bring back the new settings, not those the undo step held (an Air-start set to 777 m after
     an undo comes back as 777 m where the step held 100 m). QtRocket's simulation takes copies, and the history
     keeps what it held (`simulation/Simulation.h` in the core).
138. **A Report Rate of 0 in Stop Simulation.** Its configuration dialog takes 0, but OpenRocket's run then ends
     at its first step with an internal error ("An exception occurred during the simulation": a division by
     zero). QtRocket's Stop Simulation never reports its progress with a Report Rate of 0 or less, and the
     simulation runs to its stop (`simulation/extension/example/StopSimulation.h` in the core).
139. **Roll Control's sliders.** Every slider of OpenRocket's Roll Control dialog spans 0 to 1000 in SI units,
     whatever its field's range: the Start Time's ends at 1000 s, short of the field's 1200 s, the others set their
     field's maximum from their first steps on and then stand near their start, and none reaches a negative roll
     rate. QtRocket's sliders each span their field's range: Start Time 0 to 1200 s, Desired Roll Rate -10 to
     10 rad/s, Max Fin Turn Rate 0 to 10 rad/s, Max Fin Angle 0 to 15 degrees, KP 0 to 0.02 and KI 0 to 1
     (`dialogs/extension/RollControlConfigurator.h`).
140. **Roll Control's Max Fin Angle.** OpenRocket's field ends at 14.3 degrees (0.25 rad), below the extension's
     default of 15 degrees, which it shows beyond its maximum, and its up arrow lowers the angle to 14.3 degrees.
     QtRocket's goes up to 15 degrees, the default and the largest cant a fin set takes
     (`dialogs/extension/RollControlConfigurator.h`).
141. **CSV Save without its file.** When CSV Save cannot create its file (in a folder that cannot be written to,
     say), OpenRocket shows an error dialog from the running simulation, which waits until it is closed. QtRocket
     adds the warning "Error Opening File: <the file>: <the reason>" to the flight, which goes on without the file
     (`simulation/extension/example/CSVSave.h` in the core).

Found while porting, and numbered later by the user:

170. **Stop Simulation's dialog with a value beyond its slider.** A design file can hold a Report Rate, Stop Step
     or Stop Time outside the range of its slider (a Report Rate of 1001, a Stop Step of 60000, a Stop Time of
     -1). OpenRocket's dialog then cannot be opened: Configure fails with an internal error. QtRocket's opens, its
     field showing the value and its slider at the end the value passed; a move of the slider brings the value
     into the range (`dialogs/extension/StopSimulationConfigurator.h`, `widgets/IntSlider.h`).

### Custom expressions

These go on from the numbers of the lists above, as the source's comments give them ("OpenRocket bug 142"). The
user decided to fix them (U-M7-4); 142, 143, 145 and 156 change the values some expressions give. The dialogs
themselves (Tools > Custom expressions), and QtRocket's other differences there, are in the section Custom
expressions.

142. **An operator after a function of the custom expressions.** In OpenRocket, an operator after one of their
     eleven functions of their own (mean, min, max, var, stdev, rms, lclip, uclip, binf, trapz and tnear) acts on
     the function's last argument: "stdev(h[0:1])^2" is the stdev of the squared altitudes, and "lclip(Vz,0)+1"
     clips Vz at 1. QtRocket applies the function first: the square of the stdev, and 1 added to the clipped Vz
     (`util/Exp4jExpressionBuilder.h` in the core).
143. **A minus sign after a comma.** OpenRocket reads "lclip(Vz,-1)" as lclip(Vz-1), with an argument too few,
     which gives no value (NaN). QtRocket reads a minus or a plus after a comma as a sign, as after "(": it clips
     Vz at -1 (`util/Exp4jExpressionBuilder.h` in the core).
144. **A symbol already in use.** The Expression Builder's light says "Symbol must not have already been used",
     but OpenRocket accepts the symbol of another quantity of the design ("h", or another expression's). QtRocket
     refuses it (`simulation/customexpression/CustomExpression.h` in the core).
145. **A name already in use.** OpenRocket refuses no name: an expression named like a built-in quantity
     ("Altitude", "mass") writes its values into that quantity's column, so that an "Altitude" of h*2 doubles the
     apogee shown. QtRocket refuses a name another quantity of the design has, ignoring case, and an expression
     named like a built-in quantity that a design file holds gets no values, leaving that quantity's alone. As in
     OpenRocket, one named like an extension's quantity (Roll Control's "Control fin cant") or like another
     expression shares its column (`simulation/customexpression/CustomExpression.h`,
     `CustomExpressionSimulationListener.h` in the core).
146. **A symbol named like a function.** OpenRocket compares a symbol with the functions' names exactly, so that it
     accepts "Sin", "LOG", "MEAN" or "lclip", and such a symbol keeps the design's expressions from working.
     QtRocket refuses the name of a function in any case
     (`simulation/customexpression/CustomExpression.h` in the core).
147. **A symbol that is not one name.** OpenRocket accepts such a symbol ("?", "a+" or "a-b"), which no
     expression can use ("a-b" reads as a minus b). One that its search for symbols cannot read, such as "?",
     keeps every expression added after it from being made, and the design, once saved, cannot be opened again
     ("Dangling meta character"). QtRocket refuses such a symbol, and one that a design file holds breaks nothing
     (`simulation/customexpression/CustomExpression.h` and `CompiledCustomExpression.h` in the core).
148. **Insert Operator or Insert Variable, then OK.** OpenRocket's OK saves the expression as it was before the
     insertion (the field "h * ", the expression saved "h"), even where the field's text fails the checks.
     QtRocket keeps what was inserted (`dialogs/customexpression/ExpressionBuilderDialog.h`).
149. **The Expression Builder's close button.** OpenRocket's builder changes the design's own expression while it
     is edited and keeps those changes when its window is closed, also those its checks refuse (an emptied name,
     the expression "h)("), which then fail the runs. QtRocket's close button keeps no change, as Cancel
     (`dialogs/customexpression/ExpressionBuilderDialog.h`).
150. **Cancel after editing an expression with an index or a range.** After the Expression Builder's Cancel,
     OpenRocket's expression gives no value while it holds an index ("h[0.5]") or a range ("h[0:t]"), until the
     design is opened again. QtRocket's keeps working (`dialogs/customexpression/ExpressionBuilderDialog.h`;
     `simulation/customexpression/CustomExpression.h` in the core).
151. **Changes of the custom expressions.** In OpenRocket, adding, editing, deleting, moving or importing an
     expression does not mark the design as changed, so that closing its window loses the change without a
     question. QtRocket marks it as changed. As in OpenRocket, these changes cannot be undone
     (`document/OpenRocketDocument.h` in the core).
152. **An expression that cannot be computed.** Some such expressions (an index of a quantity the flight has no
     values of, "1.5.2" in a design file) end OpenRocket's simulation with an internal error ("An exception
     occurred during the simulation"), and its design view's flight estimate then shows N/A. In QtRocket such an
     expression has no value (NaN), and the simulation goes on
     (`simulation/customexpression/CompiledCustomExpression.h` in the core).
153. **"&" or "<" in a name or a unit.** OpenRocket's save writes a name with "&" or a unit with "<" or "&", which
     its Expression Builder accepts, as it is, so that neither program can open the file ("Malformed XML in
     input."). QtRocket's save writes them so that both programs open it (`file/openrocket/OpenRocketSaver.h` in the
     core).
154. **Import.** OpenRocket's Import adds every expression of the other design, also those the design already has,
     which then stand twice, and when the chosen file cannot be opened nothing happens. QtRocket adds only those the
     design does not have, and says "Error opening file" as File > Open does
     (`dialogs/customexpression/CustomExpressionPanel.h`; `document/OpenRocketDocument.h` in the core).
155. **Enter in a selector without a selected row.** In the Operator Selector and the Variable Selector, Enter
     while no row is selected, as when they open, makes OpenRocket fail with an internal error. QtRocket inserts
     nothing, and the selector stays open (`dialogs/customexpression/ExpressionSelectorDialog.h`).
156. **trapz() and tnear() of a transformed range.** OpenRocket's operators and functions drop the start and the
     step of a range they transform, so that trapz() and tnear() of it ("trapz(abs(Vz[0:t]))") give no value.
     QtRocket's keep them (`util/Exp4jExpressionBuilder.h` and `util/Exp4jCalculable.h` in the core).

One more OpenRocket bug is gone by QtRocket's design, without a number
(`simulation/customexpression/CompiledCustomExpression.h` in the core):

- **An expression edited during a run.** OpenRocket's running simulations, the design view's flight estimate
  among them, compute the design's own expressions, which the Expression Builder changes while they run. A
  QtRocket run computes the expressions as they were when it started, and an edit takes effect at the next run.

### Monte Carlo

These go on from the numbers of the lists above, as the source's comments give them ("OpenRocket bug 157"). The
user decided to fix them too (U-M7-4). The Monte Carlo dialogs themselves, and QtRocket's other differences there,
are in the section Monte Carlo analysis.

157. **Sorting the runs.** A click on the East, North, Range, Max altitude or Flight time header of the results'
     "Trajectory outcomes" table sorts the runs by value: 9.2 before 10.5, -3 before 2. OpenRocket sorts these
     columns as text, so that 10.5 comes before 9.2. As in OpenRocket, the runs without a value come first in
     ascending order (`dialogs/simulation/LandingDispersionRunTableModel.h`).
158. **"Ignition timing" and delayed ignitions.** The spread of "Ignition timing" also shifts the motors set to
     ignite a delay after the launch, such as the air starts of the "Airstart timing" example, as its help says
     it shifts air-started motors. OpenRocket shifts only the ignitions it handles after lift-off, but it queues
     such an ignition at the launch, before lift-off, so that it always ignites at its nominal time there. A motor
     that ignites first, or alone, a delay after the launch is shifted too, and with it the lift-off, the time to
     apogee and the flight time. With an "Ignition timing" spread, such designs get other results than in
     OpenRocket (`simulation/montecarlo/MonteCarloVariationListener.h` in the core).
159. **The nominal value in the metric charts.** The histogram and the box plot of a flight metric always show
     the Nominal line: their value axis is widened to hold the nominal value when it lies outside the dispersed
     values (few runs, a skewed metric, a spread of zero). In OpenRocket the line is then off the chart, while
     the legend still lists "Nominal". As in OpenRocket, the box plot's axis spans the whiskers, so that the Mean
     line can lie off it when outliers pull the mean beyond them (`plot/MonteCarloMetricPlotModel.h` in the core). The
     charts of the printed Monte Carlo analysis report have the same fix (`print/MonteCarloReportCharts.h` in the
     core).

### Rocket optimization

These go on from the numbers of the lists above, as the source's comments give them ("OpenRocket bug 160"). The
user decided to fix them too (U-M7-4; 172, found while porting, the user numbered later). The dialog itself (Tools >
Rocket optimization), and QtRocket's other differences there, are in the section Rocket optimization.

160. **Closing the dialog during a run.** Closing the Rocket optimization dialog in any way (Close, Escape, the
     window's close button) or closing its design window stops a running optimization. OpenRocket stops it only
     with Close: otherwise its bug report dialog appears, and the optimization goes on
     (`dialogs/optimization/GeneralOptimizationDialog.h`, `main/OptimizationRequests.h`).
161. **Stop before the first value.** Stopping an optimization before the value of its first point is known (with
     a flight goal, while its first flights still fly) ends it quietly. OpenRocket's optimizer reads that value
     all the same, and its bug report dialog appears ("... is not in function cache")
     (`dialogs/optimization/OptimizationWorker.h`; `optimization/FunctionOptimizer.h` in the core).
162. **The design marked modified.** Opening the dialog, its Reset and a run never mark the design as modified or
     tell it of a change. Opening OpenRocket's dialog can mark an unchanged design as modified, so that closing
     its window asks to save it, and the run's flights tell the design of changes from their own thread
     (`document/OpenRocketDocument.h` and `optimization/RocketOptimizationFunction.h` in the core).
163. **The design each evaluation starts from.** Every evaluation of a run starts from the design as it was at
     Start. OpenRocket's evaluations copy the simulation into which its dialog writes each step at the same time,
     so that, where one value is clamped or changes another, an evaluation can start from a design a later step
     has already changed (`dialogs/optimization/OptimizationWorker.h`; `optimization/RocketOptimizationFunction.h`
     in the core).
164. **The results after a change of a limit or a range.** Ticking or unticking "Minimum stability:" or "Maximum
     stability:", or changing a Minimum or a Maximum of the table, clears the results (Best value, Step count,
     Evaluations, Plot path and Save path), as the dialog's other settings do. In OpenRocket the results stay: the
     plot then shows ranges the run did not use, and once a stability limit has been ticked after a run without
     one, Save path fails with an internal error (`dialogs/optimization/GeneralOptimizationDialog.h`).
165. **The figure after Reset.** After Reset, the dialog's figure shows the design as it is now and follows the
     next runs. OpenRocket's figure keeps showing the rocket of the last run, and no later run moves it
     (`dialogs/optimization/GeneralOptimizationDialog.h`).
166. **The tool tips of the one-parameter plot.** In Plot path's plot of one parameter, the tool tip of each point
     describes that point. OpenRocket sorts the points along the x axis but not their tool tips, so that a
     point's tool tip describes another evaluation (`plot/OptimizationPlotModel.h` in the core).
167. **The range of a negative value.** A parameter whose current value is negative (a negative fin cant, a
     negative motor overhang) gets the range from twice the value to half of it, so that optimizing it can change
     the design. OpenRocket's range is the one value twice the current one, which changes nothing. As in
     OpenRocket, a current value of zero gets the range 0 to 0, for the user to set
     (`optimization/DefaultSimulationModifierService.h` in the core).
168. **The tool tip of "Optimization goal:".** It reads "Select the goal of the optimization", the text
     OpenRocket's messages hold for it. OpenRocket's tool tip repeats the label
     (`dialogs/optimization/GeneralOptimizationDialog.h`).
169. **Plot path without an evaluated path.** When no point of a two-parameter optimization's path was evaluated
     (its current values lie outside the ranges, and the search never comes inside them), Plot path shows its
     plot without an "Optimum" label. OpenRocket's Plot path fails with an internal error
     (`plot/OptimizationPlotModel.h` in the core).

Found while porting, and numbered later by the user:

172. **The colours of nearly equal large values.** Plot path's plot of two parameters colours the evaluations by
     their value. When those values are more than 0.0001 apart but within a hundred-millionth of their size (so
     above 10,000), OpenRocket's plot fails with an internal error while it is drawn. QtRocket colours them
     (`plot/OptimizationPlotModel.h` in the core).

Two more OpenRocket bugs are gone by QtRocket's design, without a number (`optimization/FunctionOptimizer.h` in the
core, `dialogs/optimization/OptimizationWorker.h`):

- **The count of evaluations.** An optimization evaluates only the points its search waits for, so that the same
  design and settings always give the same "Evaluations:" count: 14 for a run of one parameter, where OpenRocket's
  count can be 15 or 16, as its threads go. The path is the same in both.
- **Evaluations after the end.** Each run of OpenRocket's optimizer leaves a thread behind, which can go on
  evaluating points its search no longer needs after the optimization has ended or been stopped. QtRocket's runs
  leave nothing behind.

### RockSim import

These go on from the numbers of the lists above, as the source's comments give them ("OpenRocket bug 173"). All are
about what a RockSim design (`.rkt`) becomes when it is read, and the user decided to fix them. How such a design
is opened and saved (File > Import > RockSim), and QtRocket's other differences there, are in the section Files.

173. **A fin set of an unknown shape.** A RockSim fin set whose shape code is none of RockSim's three (trapezoidal,
     elliptical, free form) keeps the whole design from opening: OpenRocket fails with an internal error. QtRocket
     opens the design without that fin set, with the warning "A RockSim fin set has the unknown shape code ...;
     ignoring the fin set." (`file/rocksim/FinSetHandler.h` in the core).
174. **A fin set without a location mode.** A fin set whose file gives it no `<LocationMode>` keeps the design from
     opening in OpenRocket, with an internal error. QtRocket places such a fin set from the front of its parent, as
     it and OpenRocket place every other part without one (`file/rocksim/FinSetHandler.h` in the core).
175. **A free form fin set without points.** A free form fin set whose point list is missing, or holds no point
     that can be read, keeps the design from opening in OpenRocket, with an internal error. In QtRocket the fin set
     keeps the outline of a new free form fin set, with the warning "Illegal fin points specification, ignoring."
     (`file/rocksim/FinSetHandler.h` in the core).
176. **A colour with too few or too large numbers.** A part's colour with fewer than three numbers keeps the design
     from opening in OpenRocket, with an internal error, and a colour with a number outside 0 to 255 is kept as it
     is. QtRocket warns of both as of a number it cannot read, and the part keeps the colour it had; so for the
     colour of a part's appearance (`file/rocksim/BaseHandler.h` and `file/rocksim/RockSimAppearanceBuilder.h` in
     the core).
177. **A fin set without a finish.** A fin set whose file gives it no `<FinishCode>` opens in OpenRocket without a
     finish, and the design can then not be saved: the save fails with an internal error. In QtRocket the fin set
     has the finish "Regular paint", that of a new fin set (`file/rocksim/FinSetHandler.h` in the core).
178. **The image of a texture.** When a part's texture names an image file, OpenRocket looks for a file of that
     name from the folder the program was started in, not from the design's, and then gives the part a decal named
     "file", whatever the image's name: an image that is not there. QtRocket reads the image the texture names by
     the rule of a plain design file's decals (see Files): a relative path inside the folder of the RockSim file is
     that file, which becomes the part's decal and is saved with the design; an absolute path (as RockSim writes
     them) or a path that leaves the folder is not read, and the design opens with a warning for it; a file that is
     not there is passed over without a word, as in OpenRocket. The images of a RockSim design inside a zip archive
     are the archive's entries (`file/rocksim/RockSimAppearanceBuilder.h`,
     `file/rocksim/RockSimAttachmentFactory.h` and `file/openrocket/AppearanceHandler.h` in the core).
179. **A streamer without an area.** For a recovery device whose file gives the density 0, OpenRocket computes the
     density from the device's mass and area. A streamer whose width or length is 0 has no area, so its density,
     its mass and with it the mass of the whole rocket are no numbers. QtRocket gives such a material the density
     0, with the warning "The density of the material of ... cannot be computed from the RockSim file; using 0."
     (`file/rocksim/RecoveryDeviceHandler.h` and `file/rocksim/StreamerHandler.h` in the core).

Found while porting, and numbered later:

204. **A position that is no number.** A part whose distance along its parent (`<Xb>`) is written "NaN" keeps the
     design from opening in OpenRocket, with the internal error "setAxialOffset is broken -- attempted to update as
     NaN". QtRocket takes "NaN" there as it and OpenRocket take any text that is no number: the design does not
     open, and the message says why ("Unable to open file '...': Exception loading stream: For input string:
     "NaN"") (`file/rocksim/PositionDependentHandler.h` in the core).
205. **A removed pod inside a pod that could not be attached.** A pod marked as removed takes its stage out of the
     active stages. When the part it belongs to is in no rocket (a pod inside a pod that its own parent could not
     take), OpenRocket fails there with an internal error, and the design does not open. QtRocket opens the design,
     with the warnings of the parts that could not be attached, and changes no stage for such a pod
     (`file/rocksim/PodHandler.h` in the core).
206. **A removed pod that its parent cannot hold.** The same for a removed pod whose parent is in the rocket but takes
     no pod, as a nose cone: OpenRocket ignores the pod, with a warning, and then makes the first stage of the rocket
     inactive, so that the design opens without its top stage in the active stages. QtRocket ignores the pod with the
     same warning and changes no stage (`file/rocksim/PodHandler.h` in the core).
207. **A negative parachute diameter or shroud line mass.** OpenRocket keeps a negative diameter of a parachute and a
     negative mass of its shroud lines as they are in the file, so that the lines take their mass off the rocket's.
     QtRocket reads both as 0, as both programs read most other negative sizes
     (`file/rocksim/ParachuteHandler.h` in the core).
<!-- A gap in the numbers: a new list, so that the next one is shown as it is written. -->
221. **The outer diameter of a launch lug.** OpenRocket gives a launch lug the inner diameter of the file and the wall
     of a new lug, 1 mm, whatever its outer diameter is: a lug of 15 by 10 mm opens as one of 12 by 10 mm, nearer to
     the body and of another mass and drag. QtRocket reads both diameters (`file/rocksim/LaunchLugHandler.h` in the
     core).
<!-- A gap in the numbers: a new list, so that the next one is shown as it is written. -->
261. **A launch lug on a pod can come back at half a turn.** RockSim counts the angle of a part on a pod from the
     rocket, QtRocket and OpenRocket from the pod. When the angle left after the pod's is taken off is more than half
     a turn, OpenRocket puts a launch lug at half a turn: a lug at 57 degrees on a pod at 143 degrees, exported by
     QtRocket and opened in OpenRocket, is on the other side of its tube. QtRocket puts the lug where the file says,
     at the same angle counted the other way round (`file/rocksim/PodHandler.h` in the core).
262. **A transition's shoulder that comes before its end.** A shoulder cannot be wider than its end of the transition.
     OpenRocket holds a shoulder to the width the end has when it reads the shoulder, and in a RockSim file that
     OpenRocket or QtRocket exported, the shoulders come before the ends: a shoulder wider than 50 mm, or than the
     part beside it, opens that narrow, although its end is wider. QtRocket holds it to the end's width in the file,
     whichever comes first (`file/rocksim/TransitionHandler.h` in the core).
<!-- A gap in the numbers: a new list, so that the next one is shown as it is written. -->
264. **A launch lug whose angle is more than half a turn.** OpenRocket puts such a lug at half a turn, but a fin set
     of the same angle where the file says: a lug at 270 degrees opens at 180 degrees. QtRocket puts the lug where the
     file says too, at the same angle counted the other way round, -90 degrees (`file/rocksim/LaunchLugHandler.h` in
     the core).

### RockSim export

These go on from the numbers of the lists above, as the source's comments give them ("OpenRocket bug" and the
number). All are about the RockSim file (`.rkt`) a design is exported to, and about what the user is told of it. The
user decided to fix them, or, where the format itself has no place for something, to say so in the save's warnings.
The headers named without a directory are those of `file/rocksim/export/` in the core. The export itself (File >
Export as > RockSim) is in the section Files.

183. **The computed CG is written as Stage3CG, which the import takes as a stage override.** OpenRocket writes the
     centre of gravity it computes for the whole structure into the file as that of the design's stages. Both programs
     read the one of the top stage as an override that covers the stage: a design of one stage comes back with its
     stage's CG overridden. QtRocket writes a stage's CG only from the stage's own CG override (`RockSimSaver.h`).

Found while porting, and numbered later:

210. **Rail buttons are left out of the RockSim export without a word.** The format has no place for a rail button on
     a body tube, and OpenRocket leaves it out silently. QtRocket leaves it out too, and the save warns: "The
     component '...' was left out of the RockSim file: the format has no place for it there."
     (`RockSimExportContext.h`).
211. **A mass object is exported without its LocationMode.** OpenRocket writes every mass component and shock cord as
     placed from the front of its parent, although for one placed from the bottom or from the tip of the nose the
     distance beside it is the one from there: such a part, and every one inside a tube coupler, comes back
     elsewhere. QtRocket writes how the part is placed, as for the other parts (`MassObjectDto.h`).
212. **A shock cord is exported as a plain mass object.** OpenRocket writes a shock cord as a mass object with its
     packed length and no material, and it comes back a mass component. QtRocket writes it as RockSim's shock cord,
     with the cord's length and its material (`MassObjectDto.h`).
213. **A design of more than three stages is exported with its real StageCount but three stages.** RockSim's file
     holds three stages. For a design of four OpenRocket writes the first three with the stage count 4, and says
     nothing. QtRocket writes the count of the stages the file holds and warns of each stage beyond the third: "The
     stage '...' was left out of the RockSim file: the format holds three stages." (`RockSimSaver.h`).
214. **A character XML 1.0 forbids in a name makes an export no reader opens.** OpenRocket writes a control character
     of a name into the file as it is, and no program opens the file. QtRocket leaves such characters out, with one
     warning, as its save of an `.ork` file does (`RockSimXmlWriter.h`).
215. **A simulation's engines are filed by a stage number that counts parallel stages.** OpenRocket files a
     simulation's motors by a stage number that counts the boosters too, while the file's stages are those of the
     rocket alone: a booster's motors stand under the second stage, or under a stage the file does not hold. QtRocket
     files them as OpenRocket does (the user's decision) and warns of each: "The motor ... of '...' in the simulation
     '...' is filed under Stage2Engines, a RockSim stage that does not hold its mount." (`SimulationResultsDto.h`).
216. **The export leaves motors out without telling (a fourth stage, a motor that never ignites).** A motor that never
     ignites, one whose mount is not in the file and one of a stage beyond the third are missing from the file's
     simulations. OpenRocket says nothing; QtRocket warns of each with the reason: "The motor ... of '...' in the
     simulation '...' was left out of the RockSim file: it never ignites." (`SimulationResultsDto.h`).
217. **A streamer's Len is its packed length, not its strip's.** OpenRocket writes the packed length of a streamer
     where both programs read the length of its strip, so that the strip, and with it the streamer's area, mass and
     drag, come back wrong. QtRocket writes the strip's length (`StreamerDto.h`).
218. **An override that covers subcomponents is lost in the export.** RockSim has an override of a part, but none that
     stands for the parts inside it: the parts are exported with their own masses, and the file's rocket is heavier
     than the design. OpenRocket says nothing; QtRocket warns: "The override of '...' covers its subcomponents, which
     the RockSim file cannot say: they are exported with their own masses." (`RockSimExportContext.h`).
219. **Numbers that are no numbers are written as INF and NaN, and a failed export is a bug report.** A value of the
     design that is not finite is written as "NaN", "INF" or "-INF", which RockSim cannot read. QtRocket writes it
     too, and warns: "The RockSim file holds numbers that are not finite (NaN, INF or -INF); RockSim and QtRocket may
     not open it." An export that cannot be made is a bug report in OpenRocket; in QtRocket it would be an ordinary
     error (`RockSimSaver.h`).
220. **A launch lug of several instances is exported as one.** RockSim's launch lug has no instances, and OpenRocket
     writes one lug without a word. QtRocket writes one too, and warns: "The launch lug '...' has 2 instances; the
     RockSim file holds one." (`LaunchLugDto.h`).
<!-- A gap in the numbers: a new list, so that the next one is shown as it is written. -->
222. **Cancel on the RockSim format warning does not cancel the export.** Before it writes the file, OpenRocket warns
     that the format does not support all of its features, with OK and Cancel. Cancel, and closing the dialog, write
     the file all the same. In QtRocket only OK does (`main/RockSimExport.h`).
223. **'Do not show this dialog again' is stored at the click, not with the answer.** Ticking the box of that warning
     turns it off at once in OpenRocket, also for a user who then cancels. QtRocket stores the box with OK only
     (`main/RockSimExport.h`). The preferences' General page has the box that turns the warning on again.
224. **A failed RockSim export says nothing, and the saver's warnings are never shown.** An export of OpenRocket's
     that cannot write its file ends without a word, as if the file had been written, and what its export warns of is
     never shown. QtRocket shows both, as after a save: "Saving failed", and "Warnings while saving file"
     (`main/RockSimExport.h`).
<!-- A gap in the numbers: a new list, so that the next one is shown as it is written. -->
255. **The components inside a mass component are left out of the RockSim export without a word.** A mass component
     can hold other components, and RockSim's mass object none. OpenRocket leaves them out silently; QtRocket warns of
     each, as of a rail button (`MassObjectDto.h`).
256. **A mass override of the rocket itself is lost in the export.** A mass set for the rocket itself (its Override
     tab), beside its parts' masses, has no place in the file. OpenRocket leaves it out silently; QtRocket warns: "The
     mass override of the rocket '...' was left out of the RockSim file: the format has no place for it."
     (`RockSimSaver.h`).
257. **A stage's override that does not cover its subcomponents is exported as that of the whole stage.** OpenRocket
     writes such an override as the mass or CG of the whole stage, which is what RockSim and the import of both
     programs take it for: the masses of the stage's parts, to which the design adds it, no longer count. The format
     cannot say it otherwise, so QtRocket writes the same and warns: "The override of the stage '...' does not cover
     its subcomponents; the RockSim file holds it as that of the whole stage." (`StageDto.h`).
258. **A cluster in a pod or a booster is exported with the pod's distance from the axis counted twice.** OpenRocket
     counts the distance of the pod or booster from the rocket's axis twice for the tubes of a cluster in it: two
     tubes 6 mm to either side of the axis of a booster at 60 mm are exported at 54 and 66 mm from that axis. The same
     goes for a cluster in an inner tube beside the axis of its body tube. QtRocket exports each tube where it is,
     here at 6 mm (`InnerBodyTubeDto.h`).
259. **The parts in a tube coupler of a clustered tube are exported at a wrong place along the rocket.** OpenRocket
     exports them too far forward, by the distance of the clustered tube from the tip of the nose. QtRocket exports
     them where they are (`TubeCouplerDto.h`).
260. **A launch lug whose angle and its pod's exceed half a turn is exported at half a turn.** OpenRocket puts such a
     lug at half a turn whatever the sum of the two angles. QtRocket exports the lug at its own place, the same angle
     counted the other way round. A sum that is half a turn but for rounding is exported at half a turn, on the side
     of its sign, as in OpenRocket (`PodSetDto.h`).

After these, a RockSim export warns, as the save of an `.ork` file does, when QtRocket itself would not read the whole
file back: more components, stages and pods, levels or shroud lines than its import takes, or a larger file. A cluster
and the instances of a pod set are exported as parts of their own, so that a design QtRocket opens can go beyond those
bounds. The file is written all the same (`RockSimSaver.h`).

### SVG export

These go on from the numbers of the lists above, as the source's comments give them ("OpenRocket bug" and the
number). All are about the sheet of parts the SVG export writes, its options and its menu items, and the user
decided to fix them. The export itself (File > Export as > SVG, and "Export as SVG (.svg)" of the components' popup
menu and of the configuration dialog's menu), and QtRocket's other differences there, are in the section SVG
export.

187. **A fin tab ahead of its fin or behind it.** A fin tab that lies entirely ahead of its fin, or behind it, is
     drawn as an outline of its own. OpenRocket draws it too far to the right by the fin's distance from the front
     of the part it sits on, and too low by that part's radius (for a fin 0.25 m down a tube of 25 mm radius, 250
     mm and 25 mm), and the fin takes that much more room on the sheet. QtRocket draws the tab in line with the
     fin's root, where the fin set has it (`file/svg/FinSvgExporter.h` in the core).
188. **A fore shoulder.** OpenRocket draws a transition, or a flipped nose cone (a tail cone), that has a fore
     shoulder with the shoulder left of the room the part has on the sheet: the shoulder lies in the margin or over
     the part before it, and the part's name is not centred under what is drawn. QtRocket moves the part right by
     the shoulder's length, so that it fills its room and its name is centred under it
     (`file/svg/SvgRocketPartsExporter.h` in the core).
189. **The part spacing after the first part of a row.** OpenRocket leaves the "Part spacing:" out between the
     first two parts of every row, which stand closer together than the others by that spacing. QtRocket leaves the
     same distance between all the parts of a row (`file/svg/SvgRocketPartsExporter.h` in the core).
190. **The stroke width in micrometres.** Among the units of "Stroke width:", OpenRocket takes the micrometre for a
     tenth of a millimetre: the default stroke of 0.1 mm shows as 1 micrometre, and 100 micrometres typed in give a
     stroke of 10 mm. In QtRocket a micrometre is 0.001 mm, and 0.1 mm shows as 100 micrometres (`unit/UnitGroup.h`
     in the core).
191. **"Export as SVG" disabled for a part the export draws.** In the components' popup menu and in the
     configuration dialog's menu, OpenRocket enables "Export as SVG (.svg)" by a list of kinds that is shorter than
     what the export draws: with an inner tube, a tube coupler, an engine block, a launch lug or a tube fin set
     selected alone the item is disabled, although the export draws the part, as File > Export as > SVG shows.
     QtRocket enables the item whenever a selected component, or one below it, is a part the export draws
     (`main/RocketActions.h`; `file/svg/SvgRocketPartsExporter.h` in the core).

Found while porting, and numbered later:

208. **A colour's numbers in the digits of the system's language.** OpenRocket writes the three numbers of a colour
     ("rgb(128,128,128)") in the digits of the language the system is set to. Where that language has digits of its
     own (Arabic as in Saudi Arabia), the sheet names colours that no SVG reader knows. QtRocket writes the digits
     0 to 9 in every language (`file/svg/SvgBuilder.h` in the core). The printed Monte Carlo analysis report has the
     same fix: its numbers have these digits and a decimal point in every language, where OpenRocket's follow the
     system's (`print/MonteCarloReportModel.h` in the core).
<!-- A gap in the numbers: a new list, so that the next one is shown as it is written. -->
226. **The SVG options are stored in two halves.** OpenRocket stores the part spacing and the crosshair size when the
     options dialog's OK is pressed, and the other six options only after the file was chosen and, for a file that
     exists, its overwrite confirmed: an export cancelled at the file keeps two of the options chosen and loses six.
     QtRocket stores all eight once the options dialog is accepted, and none when it is cancelled
     (`main/SvgExport.h`).
227. **An SVG export of nothing is refused only after the file was chosen and its overwrite confirmed.** When the
     components chosen draw no part (only a stage without components), OpenRocket says "This design does not contain
     components to export." only after the user chose a file and agreed to replace it. QtRocket says so right after
     the options dialog and asks for no file (`main/SvgExport.h`).
228. **The proposed SVG file name is the component's or rocket's name as it is.** OpenRocket proposes the component's
     or the rocket's name followed by "-profile.svg", whatever the name holds: for a name with a path separator ("Fins
     1/4") that is a file of a folder that does not exist, which its file chooser answers by going up to a folder that
     does and proposing the rest of the name. QtRocket proposes a name only when it holds none of `/ \ : * ? " < > |`,
     and otherwise what both propose for a blank name: the component's kind ("Trapezoidal Fin Set") or "rocket"
     (`main/SvgExport.h`).
229. **SvgOptionsDialog's title and buttons are hard-coded English; no Escape.** The title "SVG Export Options" and
     the buttons "Cancel" and "OK" of OpenRocket's options dialog are English in every language, where the dialog's
     other texts are translated, and Escape does nothing. In QtRocket the three texts can be translated as the others,
     and Escape closes the dialog as Cancel does (`dialogs/SvgOptionsDialog.h`).

### Printing

These go on from the numbers of the lists above, as the source's comments give them ("OpenRocket bug" and the number).
All are about File > Print design info: its dialogs, the templates, the reports and the PDF it makes, and the user
decided to fix them. The item itself, and QtRocket's other differences there, are in the section Print design info.

192. **Fins and lugs on another tube's marking guide.** The fin marking guide is a strip of paper for each body tube
     that carries fins. OpenRocket marks a fin set, a tube fin set, a launch lug or a rail button on the strip of the
     last body tube before it in the component tree, so that what follows a pod or a booster set inside a tube is on
     the pod's or the booster's strip: "Parallel booster staging" prints one strip, the booster's, with the
     sustainer's fins and rail button. QtRocket marks each on the strip of the tube that carries it; fins on a nose
     cone or a transition have none (`print/FinMarkingGuide.h` in the core).
193. **Marking guides printed over each other.** OpenRocket starts a row of strips below the second strip of the row
     before it: a longer first strip is overlapped, and every row runs over the "Front" tabs of the strips above it.
     It also takes the whole for smaller than it is, so that a guide on one page can lose its tab off the page. In
     QtRocket a row starts below the longest strip of the row before it and that strip's tab, and everything drawn is
     on the paper (`print/FinMarkingGuide.h` in the core).
194. **A blank page for a marking guide without fins.** For a design none of whose body tubes carries fins, OpenRocket
     prints a blank page as its fin marking guide. QtRocket prints no page for it (`print/FinMarkingGuideStrategy.h`
     in the core).
195. **A nose cone whose shoulder is wider than the cone.** OpenRocket draws the template of such a nose cone near the
     page's left edge, wherever its place on the page is: over the templates that stand there, unless its place is the
     first of its row. QtRocket draws it at its own place, moved right by as much as the shoulder stands out
     (`print/PrintableNoseCone.h` in the core).
196. **The shoulder of a tail cone.** A flipped nose cone (a tail cone) has its shoulder at its front end. OpenRocket
     leaves no room for it on the page and draws it above the template's place, over the template above or off the
     page. In QtRocket the shoulder counts in the template's size, and the drawing starts below it by the shoulder's
     length (`print/PrintableNoseCone.h` in the core).
197. **A centering ring round one motor tube beside the axis.** OpenRocket's template has the hole at the ring's
     centre, with the ring's inner diameter. QtRocket's has it where the tube is, with the tube's outer diameter
     (`print/PrintableCenteringRing.h` in the core).
198. **A centering ring longer than its motor tube.** OpenRocket finds a ring's motor tube only when an end of the
     ring lies within the tube. For a ring longer than the tube inside it, it finds none, and the template loses the
     tube's holes: those of a cluster become one hole at the centre. QtRocket draws the holes of every motor tube the
     ring overlaps (`print/CenteringRingStrategy.h` in the core).

Found while porting, and numbered later:

209. **The centre cross of a long canted fin is drawn off its marking guide.** OpenRocket draws the cross at the
     middle of a canted fin's root chord however long the chord is, although the strip is only 3 inches wide. The
     cross of a chord longer than about 152 mm (6 inches) lands on empty paper, past the page ("Simulation
     extensions", "Simulation scripting") or on the strip of the tube beside it, where it marks a fin that is not
     there. In QtRocket a canted fin whose middle is ahead of its strip has no cross, as OpenRocket itself leaves out
     the line of a front end that is not on the strip. The arrow and the dashed line of the rear end still place and
     turn the fin (`print/FinMarkingGuide.h` in the core).
<!-- A gap in the numbers: a new list, so that the next one is shown as it is written. -->
230. **The design report drops a configuration that has no simulation data.** OpenRocket prints neither the name nor
     the motors of a flight configuration without flight data. QtRocket prints every flight configuration: one without
     flight data has its name, its motors and an empty place for the flight data (`print/DesignReport.h` in the core).
231. **Printing the design report changes the design: every simulation out of date, the active stages reset.**
     OpenRocket makes every stage of every flight configuration active in the design itself. After a print, every
     simulation is out of date and the design view shows the stages that were switched off. QtRocket works on copies:
     a print leaves the design, its simulations and its active stages as they were (`print/DesignReport.h` in the
     core).
232. **The parts detail ignores the stage selection.** OpenRocket prints the parts of every stage, whatever is ticked.
     QtRocket prints only the ticked stages. A booster set goes by its own tick: ticked, it is printed even when the
     stage that carries it is not, with its line and its parts where the full report has them. Of a stage that is not
     ticked nothing is printed, no pod set either (`print/PartsDetail.h` in the core).
233. **The design report's mass, stability, CG and CP are of the stages active in the design view.** The report's
     figure shows every stage, but OpenRocket's numbers below it, and the CG and CP marks in it, are those of the
     stages that were active in the design view. QtRocket's are those of the whole rocket the figure shows
     (`print/DesignReportPhysics.h` in the core).
234. **A slim rocket's data lines are printed over the figure; a wide rocket pushes the text off the page.**
     OpenRocket sizes the report's figure by the rocket's length alone and does not look where the figure ends: the
     lines of a slim rocket run across its figure, and a rocket with a wide fin span gets a figure higher than the
     page. QtRocket's figure is at most half a page high, and the lines start below it (`print/DesignReportFigure.h`
     in the core).
235. **Printing switches the application to the light theme and can leave it there; the parts detail's icons follow
     the theme.** OpenRocket switches the whole program to the light theme while it prints the design report, and a
     print that fails leaves it there. The parts detail switches nothing: with a dark theme, that theme's pale icons
     are on the white paper. QtRocket prints the figure and the icons in the light theme's colours whatever theme it
     shows, and changes no theme; a colour the user gave a component is printed as it is (`print/PrintPagePainter.h`,
     `DesignReportFigurePainter.h`).
236. **An empty design's report has a figure that shows nothing.** A design without parts has nothing to draw.
     OpenRocket scales the report's figure all the same, as if the rocket were 1 m long, and puts an empty picture on
     the page. It also divides by the figure's width unchecked, although no design gives it a width of zero. QtRocket
     leaves the figure out in both cases. Both programs print "Stability: 0 cal / NaN %" for such a design: a stability
     of 0 is no percentage of a length of 0 (`print/DesignReportFigure.h`, `DesignReportPhysics.h` in the core).
237. **The first simulation of a configuration is taken even when it has no data.** When the first simulation of a
     flight configuration was never run, OpenRocket's design report has no flight data for the configuration, although
     a later simulation of it has some. QtRocket prints the data of the first simulation that has any
     (`print/DesignReportSimulations.h` in the core).
238. **Every bracket of a configuration's name is removed.** The report prints a default name such as "[A8-3]" without
     its brackets. OpenRocket removes the user's own brackets too: "Test [calm]" is printed as "Test calm". QtRocket
     removes only the pair of brackets around a whole name (`print/DesignReport.h` in the core).
239. **Characters DejaVu Serif lacks vanish from the reports.** The reports' font has no Chinese, Japanese or Korean
     characters, among others, and OpenRocket prints a name in them as nothing at all. QtRocket prints the font's box
     for each character its font lacks, in the templates' texts too, so that the page shows that something stands
     there. The text of the PDF still lacks the character: a search does not find it, and a copy does not hold it
     (`print/PdfFonts.h`, `PdfText.h`; `print/ReportTextMeasurer.h` in the core).
240. **The report's landing chart is not drawn to scale.** In OpenRocket's Monte Carlo analysis report, a metre to the
     east and a metre to the north have different lengths, so that a round landing pattern is printed flat, and the
     launch pad can sit on the chart's edge. QtRocket's printed chart is to scale and leaves room around every landing
     and the launch pad, as the one in the results dialog (`print/MonteCarloReportChartPainter.h`;
     `print/MonteCarloReportCharts.h` in the core).
241. **The report's charts have a fixed size and run off small or landscape pages.** On A5 and on a landscape page,
     OpenRocket's charts run over the page's edges and are cut off. QtRocket fits them between the page's margins. On
     A4 and Letter in portrait, and on every larger page, they have OpenRocket's size (`print/MonteCarloReportModel.h`
     in the core).
242. **A table without a body row is not printed.** When an analysis has no landing body and no flight branch, or a
     flight branch has no metric with a value, OpenRocket's report has the table's heading over nothing. QtRocket
     prints the table with one row that says why: "No landing body or flight branch was observed." or "No flight
     metric available" (`print/MonteCarloReportModel.h` in the core).
243. **Degrees are printed two ways in one report.** In the Monte Carlo analysis report, OpenRocket puts a blank
     between an angle's spread and its degree sign, and none between a bearing and its own. QtRocket prints both
     without one (`print/MonteCarloReportModel.h` in the core).
244. **One simulation that cannot be analysed aborts the whole print.** When the Monte Carlo analysis refuses one of
     the simulations chosen for the report (one with an extension it cannot run, such as Roll Control), OpenRocket's
     "Run analyses" ends there and prints nothing. QtRocket says which simulations it refuses, and why, before any
     analysis runs; the report is printed with the others and lists these among the omitted simulations. An analysis
     that fails while it runs ends the print, as in OpenRocket (`main/PrintDesignInfo.h`).
245. **The report's analyses run against the design's own simulation; Cancel leaves one running.** OpenRocket analyses
     the design's own simulation in the background, and Cancel closes "Running Monte Carlo analyses" at once, while
     the analysis goes on beside whatever the user does next. QtRocket analyses a copy of the simulation, and after
     Cancel the dialog closes when no trajectory flies any more. The analyses that had finished by then are kept for
     the next print (`dialogs/print/MonteCarloReportRunDialog.h`).
246. **The ticks to print are read from what was last drawn.** OpenRocket takes what to print from marks it sets only
     when it draws a row of the print dialog's tree: a row scrolled out of sight, whose box changed with that of the
     row it belongs to, is printed or left out as before. QtRocket prints exactly what is ticked
     (`dialogs/print/PrintTreeModel.h`).
247. **A tree by stage with one top-level stage starts with only the stage ticked.** For a rocket of one stage with
     boosters, OpenRocket's print dialog opens with only the stage's own rows ticked ("Parts detail" and "Fin
     templates"), and the design report and the other templates are left out until the user ticks them. In QtRocket
     everything but the Monte Carlo analysis report starts ticked, whatever the design
     (`dialogs/print/PrintTreeModel.h`).
248. **With "Show by stage" off only the first stage is chosen; parallel stages are in neither tree.** With "Show by
     stage" unticked, OpenRocket prints the fin templates of the first stage alone. (Its parts detail holds every
     stage only because it ignores the choice: bug 232.) With the box ticked a booster set has no row, so that its fin
     templates cannot be printed at all. QtRocket prints both for every stage while the box is unticked, and in the
     tree by stage every booster set has rows of its own (`dialogs/print/PrintTreeModel.h`).
249. **The print settings' Reset does not reset the two combo boxes.** OpenRocket's Reset sets the paper size and the
     orientation back, but the two boxes go on showing the old ones, and choosing what they show changes nothing.
     QtRocket's boxes show the settings after the reset (`dialogs/print/PrintSettingsDialog.h`).
250. **A failed print is silent and leaves an empty or truncated file.** OpenRocket empties the file before it makes
     the pages. When the pages cannot be made it says nothing, the dialog closes as if the PDF were written, and a PDF
     that was there before is lost. QtRocket writes the file only once the whole PDF is made. When a print fails, it
     says so with the reason, a file that was there stays as it was, and no empty file is left (`print/PdfDocument.h`,
     `main/PrintDesignInfo.h`).
251. **"Preview & Print" and "Save as PDF" do not follow the tree shown.** When "Show by stage" changes the tree,
     OpenRocket leaves the two buttons as they were: disabled over a tree with ticks, or enabled over a tree without
     any, which prints a blank page. In QtRocket they can be pressed exactly while something is ticked in the tree
     shown (`dialogs/print/PrintDialog.h`).
252. **Every preview leaves a temporary PDF until OpenRocket ends.** OpenRocket writes each preview into a file of its
     own in the system's temporary folder, one that fails among them, and removes them when it ends. QtRocket keeps
     the previews in its own temporary folder. It removes that of a preview that fails at once, and the folder with
     the others when it ends: a viewer may still show them, so they are not removed earlier (`main/PrintDesignInfo.h`,
     `util/TemporaryFiles.h`).
253. **The print tree's boxes cannot be toggled from the keyboard.** OpenRocket's boxes answer the mouse alone. In
     QtRocket, Space ticks or unticks the highlighted row (`dialogs/print/PrintTreeView.h`).
254. **A configuration's heading is left alone at a page's foot.** When the table of a flight configuration does not
     fit on what is left of a page, OpenRocket starts a new page for the table and leaves the configuration's name
     behind. QtRocket takes the name along to the new page; a table higher than a page starts below its name and goes
     on to the next page (`print/DesignReport.h` in the core).
<!-- A gap in the numbers: a new list, so that the next one is shown as it is written. -->
263. **The printed landing chart hides the mean, the nominal landing and the launch pad under the landings.**
     OpenRocket's Monte Carlo analysis report draws the landings over everything else in the chart. QtRocket's has the
     order of the results dialog: the ellipses, over them the landings, and on top the nominal landing, the mean and
     the launch pad (`print/MonteCarloReportChartPainter.h`).

### Bug report

266. **The bug report holds personal data.** OpenRocket's report lists the paths of the program and of the user's files
     and every Java property, the user's login name among them, under the line "(Do not modify anything below this
     line.)". QtRocket's facts give no name and no path, and every line can be changed or removed
     (`util/SystemInformation.h`, `util/BugReportText.h`).
267. **Help > Bug report asks about an error that never was.** OpenRocket asks what the user did when the exception
     occurred, also when none did. QtRocket asks that only after an internal error (`util/BugReportText.h`).

## Editing several components at once

In OpenRocket, a dialog for several selected components forwards each edit to the other components. Values
derived from the edit, however, come from the main component (the one whose values the fields show). QtRocket
calls each component's own setter, the others first and the main component last, in one undo step (the user's
decision U3). The results differ for 13 setters, listed in `binding/ComponentSelection.h`. For example, an inner
diameter gives each tube a wall from its own outer diameter, a density gives each mass component its own mass,
and a sweep angle gives each fin set a sweep from its own height. In OpenRocket, the others get the main
component's wall, mass or sweep. Also:

- The placement field and slider move every selected component. OpenRocket moves the main component alone.
- A value the main component already has still reaches the others (but for the Appearance tab's colours,
  below). OpenRocket leaves them alone then, for example for a nose cone's or transition's length.
- Text that is not a number sets nothing. OpenRocket sets the main component's value again, on every selected
  component.
- A component keeps its preset unless its own value changed.
- Switching the CD override on gives each component its own calculated CD.
- Choosing the preset the main component already has still gives it to the others, in the undo step "Use
  Preset ...". OpenRocket gives it to them outside the undo history (`binding/PresetBinding.h`).
- In the Appearance tab, each component keeps its own values (`binding/AppearanceEditing.h`,
  `configdialog/AppearancePanel.h`):
  - Unticking "Use default style" gives each component its own class's default colour and line style, and
    unticking "Use default appearance" gives each the appearance it had before (the plain grey default for one
    that had none). OpenRocket gives the others the main component's default colour and line style, or its
    earlier appearance.
  - A colour typed into a hex field ("Component color:" or a section's "Color:") that is the main component's
    own colour written another way (`#FF0000` or `#f00` where the field shows `#F00`) changes nothing, for the
    other components either. OpenRocket gives that colour to every selected component
    (`binding/ColorBinding.h`).
  - The opacity changes only each component's opacity. OpenRocket also gives every one the main component's
    paint colour.
  - An edit in the Inside (Right Side) section keeps each component's other inside values. OpenRocket gives
    every one the main component's whole inside appearance.
  - Opening the tab changes nothing. OpenRocket gives the other components the main component's "Use
    separate appearance for outside and inside" (for left and right side(s)) and "Appearance for edges:" as the
    tab opens.

## Windows, menus and keys

- QtRocket uses the platform's own widget style and its light or dark scheme (the theme "Auto (detect)", see
  Preferences), not OpenRocket's FlatLaf look. OpenRocket's icons are recoloured to match. A change of the
  platform's scheme while QtRocket runs reaches every window at once, their coloured texts, design views and
  plots included (`app/ApplicationTheme.h`).
- On macOS, unsaved changes show as the dot in the window's close button, not as a `*` before the title.
- Redo uses the platform's standard keys: Ctrl+Shift+Z on Linux, Cmd+Shift+Z on macOS, Ctrl+Y on Windows.
  OpenRocket binds Ctrl+Y (Cmd+Y) everywhere. The other items with standard keys (Close design, Cut, Copy, ...)
  also answer the platform's alternatives, such as Ctrl+F4 on Windows.
- Paste and Delete have no menu mnemonic: their mnemonic letters (V, and the Delete key) are not in their texts.
- Undo, Redo, Save, Save as, the RockSim export, Print design info and Close design (also through Quit) first commit
  the number or text still being typed in the configuration dialog. OpenRocket loses it on an undo or redo, and when
  it closes a saved design; QtRocket then asks whether to save the change. A commit that is itself a change ends the
  redo history, so Redo then does nothing more (`main/UndoRedoActions.h`, `main/DocumentFileOperations.h`,
  `main/RockSimExport.h`, `main/PrintDesignInfo.h`, `main/WindowManager.h`).
- The component tree has the keyboard focus when a window opens.
- On macOS, Preferences is in the application menu only while a design window is open.
- The Help menu holds Bug report, License and About; on macOS, About is in the application menu alone, where
  OpenRocket shows it in both menus (the user's decision U-M5-7).
- The Tools menu holds Component analysis, Rocket optimization and Custom expressions, without OpenRocket's Photo
  Studio and the "Banana for scale" that Alt shows (neither is planned).
- The File menu holds Import and "Export as" without their RASAero II items and without "Wavefront OBJ (.obj)" (none
  is planned): Import holds "RockSim (.rkt)", and "Export as" holds "RockSim (.rkt)" and "SVG (.svg)" with
  OpenRocket's separator between them.
- Import's and "Export as"'s RockSim items and "Export as"'s SVG item show the generic import and export icons
  of their menus, where OpenRocket shows the logos of RockSim and of SVG (the user's decision: QtRocket ships no
  logo of another program).
- Left out for good: the menu items listed in the last section, with the separators that would then stand between
  nothing (Help's first). The components' popup menu and the configuration dialog's menu end with OpenRocket's
  separator and "Export as SVG (.svg)", without the "Export as OBJ (.obj)" between the two.
- Scale, "Save decal images...", Print design info, the SVG export and the RockSim export begin once their menu has
  closed. If the window is closed before that, or while one of their dialogs is open, nothing more is asked, stored,
  written or scaled. OpenRocket runs them inside the menu item.

## Files

- Saved designs hold a preview image as OpenRocket's do: `preview.png`, right after `rocket.ork`, the design
  view's 2D figure from the side, 1000 pixels wide (OpenRocket bugs 90 and 94). Neither program shows it
  anywhere, OpenRocket's file chooser included.
- The storage options ("Save options") are asked only for a design that holds simulated data, as a question
  after the file dialog. OpenRocket's Save as dialog always shows them beside the files.
- File > Open offers the filters "All Files (*)", "All rocket designs (*.ork *.ork.gz *.rkt *.rkt.gz)" and
  "OpenRocket designs (*.ork *.ork.gz)", the last chosen. File > Import > RockSim offers "All Files (*)", "All
  rocket designs (*.ork *.ork.gz *.rkt *.rkt.gz)" and "RockSim designs (*.rkt *.rkt.gz)", the last chosen. A
  filter's text spells out every pattern it takes, where OpenRocket's are "All rocket designs (*.ork; *.rkt,
  *.CDX1)", "OpenRocket designs (*.ork)" and "RockSim designs (*.rkt)", which take the `.gz` names too. "All
  rocket designs" is without RASAero's `*.CDX1`, which QtRocket does not read. As in OpenRocket, either item
  opens a design of either program: what a file holds decides how it is read, not the item it was chosen from.
- A RockSim design (`.rkt`, also gzipped) opens as in OpenRocket, through File > Import > RockSim, File > Open, the
  command line, File > Open recent and, with "Open last design file on startup", at the start: its window has the
  title of any opened design, the design counts as saved and has no undo history, the import's warnings are shown
  once, before the window ("Warnings while opening file"), and the file goes to the top of the recent files. A
  RockSim file that is already open brings its window to the front, as an `.ork` does (bug 10). File > Save of an
  imported design is Save as, as in OpenRocket: "Save Design Info", then the file, for which the RockSim file's
  name with `.ork` is proposed, then the overwrite question for a file that exists. Only then is the design an
  OpenRocket design of that `.ork` file, which the next Save writes; a Save as that is cancelled or fails leaves it
  the RockSim design it was (see the bugs of the Design tab, files and preferences above). Closing an imported
  design asks nothing until it is changed. What QtRocket reads differently from a RockSim file is in the list
  "RockSim import" of the bugs above.
- File > Export as > RockSim asks as OpenRocket does, in its order: for the file ("Export as RockSim rkt file", with
  the name of the design's file and `.rkt` proposed when that file is in the default directory), then the overwrite
  question for a file that exists, then, while the preferences say so, OK or Cancel to the warning that the format
  does not support all features of QtRocket. As in OpenRocket the design keeps its file and its unsaved state, and
  the exported file is no recent file. What the RockSim file cannot hold is told once it is written, with the texts
  of a save's warnings ("Warnings while saving file"). What differs is in the list "RockSim export" of the bugs above
  (`main/RockSimExport.h`).
- The platform's native file dialogs are used, but for two kinds that are Qt's own: on macOS every question for a
  file to save (Save as, the exports), as the native panel would ask whether to overwrite before QtRocket forces the
  extension (`.ork`, `.rkt`, `.svg`, ...), and Import from image (it shows OpenRocket's description of the import
  beside the files).
- Designs open and save without OpenRocket's progress dialog and its Cancel. Even the largest example takes a
  fraction of a second.
- A failed save shows QtRocket's error text after "An I/O error occurred while saving:", where OpenRocket shows
  the Java exception.
- Components pasted or dropped into another design take their decal images along. A name that design already
  uses gets a number (`a (1).png`), and both images are saved. OpenRocket's paste leaves the images out of the
  target's decal list, and its save writes only one image of each name (`document/DecalRegistry.h` in the core).
- A plain or gzipped design file reads a decal image only from a relative path inside its own folder. An image
  named by an absolute path (as OpenRocket's plain saves name its built-in textures,
  "/datafiles/textures/balsa.jpg"), by a path that leaves the folder ("../x.png") or, on Windows, by a path
  that holds a device's name is not read: the design opens with a warning for each such image, and its decals
  are gone from the components, the Appearance tab's texture box, Save decal images and the design's next save.
  OpenRocket reads any path. The images inside an `.ork` archive are not affected
  (`file/openrocket/AppearanceHandler.h` and `file/openrocket/DesignFiles.h` in the core).
- The aerodynamic lookup tables of a simulation's options follow the same rule (the user's decision of
  2026-10-08). A table stored with its rows is taken from them, as in OpenRocket. Without rows, QtRocket reads the
  table's CSV file only by a relative path, against the design's own folder, and only inside it. A file named by
  an absolute path, by a path that leaves the folder or, on Windows, by a device's name is not read: the design
  opens with a warning and without the table. OpenRocket reads any path, a relative one against its current
  directory (`file/openrocket/CsvLookupHandler.h` in the core).
- Each file of a macOS open-files request opens. OpenRocket opens only the first.

## Component tree and editing

- A click to the right of a name, in the indentation or on the expand handle selects the row. OpenRocket
  treats these as clicks on empty space and clears the selection.
- Shift+click keeps the rows picked before with Ctrl.
- The keyboard's menu key opens the component menu.
- The selection highlight covers the whole row, and a name that does not fit is shortened with "...". OpenRocket's
  tree grows sideways instead.
- Dropping onto the lower edge of an expanded row with children puts the components after that row.
  OpenRocket makes them its first children.
- Paste, Duplicate, a copying drop and the add buttons refuse, with a message, to make a design of more than 1000
  components or with more decal images than a design may hold (`tree/ComponentLimits.h`).
- The add buttons wrap where the panel ends, with the platform's spacing.

## Configuration dialogs and fields

- The dialog remembers its position, not its size. It takes its size from its contents and has no scroll bars.
- Choosing the design type the Rocket's combo box already shows changes nothing. OpenRocket marks the dialog as
  changed.
- A stage's separation fields always show the flight configuration selected at the moment. OpenRocket's keep the
  one selected when the dialog opened.
- Number fields:
  - Enter commits the value and keeps the focus. OpenRocket moves the focus away.
  - PageUp and PageDown step ten times.
  - The mouse wheel steps a field only while it has the focus. OpenRocket's fields ignore the wheel.
  - Any focus loss commits the text being typed, also when a menu opens, such as the unit selector's.
    OpenRocket keeps the edit pending then.
  - After a step with the arrows, the text is selected.
- Count fields refuse a key that cannot make a number in their range.
- A unit selector opens on the press of any mouse button.
- The slider beside a number or a count, here and in the other dialogs, puts its knob where the left button is
  pressed beside it and drags it from there, as in OpenRocket. Its middle and right buttons do what the
  platform's style does with them (with Fusion the middle button does the same, the right one nothing), where
  OpenRocket's sliders do it with any button (`widgets/BasicSlider.h`).
- Combo boxes, the quantity and line style boxes of the simulation's Plot data tab and the Appearance tab's
  texture box too, choose with the wheel only while they have the focus. The keys on a closed combo box follow
  the platform, also on the quantity box, whose Down opens a plain list of the quantities in OpenRocket
  (`widgets/EnumComboBox.h`, `DataTypeComboBox.h`, `TextureComboBox.h`).
- The name field and the comment area show changes made elsewhere, unless they hold an edit. OpenRocket
  overwrites the name field even while it is edited, and never refreshes the comment area.
- The material combo box's search lists every material that matches, including two whose names differ only in
  case. The check mark goes to the material equal to the component's.
- Texts in which OpenRocket names itself (a tube fin set's and a mass component's notes, "Reload QtRocket"
  after resetting the preferences, the preferences' note on thrust curve files) name QtRocket.

## Freeform fin editor

- In the point table, Enter commits the cell and closes its editor. OpenRocket moves on to the cell below. The
  arrow keys move without starting an edit. The column headers follow the default length unit.
- A press on a point in the figure selects its row also when the editor did not have the focus.
- A click is a press and release at the same pixel. A double click counts as two clicks.
- "Ctrl" (Ctrl+click to delete a point, Ctrl+Shift to snap) is the Command key on macOS.
- Export CSV ends its lines with `\n` on every platform. A failed write shows a message; OpenRocket only logs it.
- Import from image reads the formats Qt reads. A greyscale image with alpha, and an image with a colour profile,
  keep their stored grey levels: OpenRocket converts them first, so a pixel near the threshold can fall on the
  other side.

## The Appearance tab and decals

- The colour buttons choose in Qt's colour dialog, as those of the Plot data tab do (see Plots).
- A line style saved with "Save as default style" is the one the design view draws the class's components in
  when they have none of their own, and the one unticking "Use default style" gives. OpenRocket saves it but
  draws, and gives, its look's own default all the same: solid, dashed for mass components
  (`figure/RocketFigurePainter.h`, `configdialog/AppearancePanel.h`).
- While a section uses the default appearance, its Rotation unit selector is disabled with the section's other
  fields. OpenRocket leaves that one enabled (`configdialog/AppearancePanel.h`).
- The texture box lists at once an image that is added to the design or removed from it in any way: by "Select
  file", "Create texture", Edit or Delete in the other section, by a paste or by an undo. OpenRocket's list shows
  such a change only after the next edit in its own section (`widgets/DecalListModel.h`).
- The file dialog of "Select file" lists its image filter first, chosen, then All Files. OpenRocket's lists All
  Files first and chooses the image filter. The filter has OpenRocket's formats that Qt reads too, so it lacks
  TIFF and WBMP where Qt has no plugin for them (`util/FileNames.h`). The dialog has the platform's title for
  opening a file; OpenRocket's is titled "Open" (`configdialog/DecalFileActions.h`).
- "Select file" and "Create texture" refuse, with a warning, an image file of more than 32 MiB, which QtRocket
  could neither show nor save, and an image that would be a design's 1001st, beyond what QtRocket opens, which
  Edit also refuses for the copy "just this one" makes. OpenRocket refuses neither
  (`configdialog/DecalFileActions.h`, `util/DecalEditor.h`).
- "Use Default Editor" is offered on every platform, in "Edit decal" and on the Graphics page of the
  Preferences, and opens the image with the desktop's program for its type (the user's decision U-M5-1).
  OpenRocket offers it only where Java can ask the desktop to edit a file, which it cannot on Linux, and there
  asks the desktop to edit the image, opening it only when that fails. Where the desktop has one program that
  edits an image and another that opens it, as Windows can, OpenRocket starts the first and QtRocket the second,
  a viewer, say (`util/DecalEditor.h`, `dialogs/EditDecalDialog.h`).
- "Edit decal" opens over the configuration dialog and does not remember its size and place, which OpenRocket's
  does. Its "Select Graphics Editor Program" dialog opens over it; OpenRocket's opens over the configuration
  dialog (`dialogs/EditDecalDialog.h`).
- The copies of decal images that a graphics editor edits, and the textures "Create texture" makes, are files
  in a temporary folder of QtRocket's own, which goes with them when QtRocket ends (the user's decision
  U-M5-1). OpenRocket leaves the editor's copies in the system's temporary folder for good, and the textures'
  folders too (`util/TemporaryFiles.h`).
- A component whose decal image is open in a graphics editor can be copied into another design. Its image
  there reads the file the editor saves into, but only the first design is told of the editor's saves: its
  components are refreshed and it is marked as changed, the other design is not (its next save writes the
  edited image all the same). In OpenRocket the copied component holds the first design's image itself and is
  refreshed too (`document/ComponentCopy.h` in the core).
- In "Create texture", "Resolution (DPI):" holds a whole number. A fraction cannot be typed ("155.5" gives 155,
  where OpenRocket's field rounds it to 156), and a stored resolution halfway between two whole numbers shows
  rounded away from zero, where OpenRocket rounds it to even (a stored 154.5 shows 155, in OpenRocket 154);
  both take the number shown. A key that cannot give a number in range is refused (typing 5000 leaves 500), and
  Enter takes the text, or puts the last valid value back, and presses OK at once; OpenRocket's first Enter
  only takes a changed text that is valid, and keeps one that is not. OK and Cancel are in the platform's order
  (`dialogs/TextureCreationDialog.h`).

## Save decal images

- "Select decals" ticks or unticks a row by a click on its check box, where the platform's list draws it, or by
  Space for the selected row; OpenRocket's by a press within 24 pixels of the row's left edge. As in OpenRocket,
  every press on a row selects it and shows its preview (`dialogs/ExportDecalSelectionDialog.h`).
- Escape closes "Select decals" as Cancel does; OpenRocket's dialog has no key for it. Return presses no button,
  as in OpenRocket.
- The file and folder dialogs are the platform's, with its titles; OpenRocket's are titled "Save" or "Open". The
  folder dialog for several images opens in the default directory, OpenRocket's in its parent with the default
  directory selected; accepted as it opens, both save into the default directory (`main/DecalExport.h`).

## SVG export

File > Export as > SVG, and "Export as SVG (.svg)" of the components' popup menu and of the configuration dialog's
menu (the three dots beside the preset), write OpenRocket's sheet of parts: "SVG Export Options" asks with
OpenRocket's options and its tree of the components to draw, in which the components selected in the window are
selected at first, and then the file is asked for. The OpenRocket bugs QtRocket fixes there, in the sheet as in the
dialogs, are in the list SVG export of the bugs above.

- The popup's and the configuration dialog's "Export as SVG (.svg)" show the generic export icon, as the File
  menu's item does (see Windows, menus and keys), where OpenRocket shows the SVG logo (`main/RocketActions.h`).
- Escape closes "SVG Export Options" as Cancel does; OpenRocket's dialog has no key for it. Return presses no
  button, as in OpenRocket (`dialogs/SvgOptionsDialog.h`).
- The options chosen are stored once "SVG Export Options" is accepted, an export that would draw nothing is refused
  before a file is asked for, and a name that cannot be a file's is not proposed for the file: each is one of the
  bugs above (`main/SvgExport.h`).
- In "SVG Export Options", the component tree is that of the component analysis' "Select Components", with its
  differences from OpenRocket's (see Component analysis): a click anywhere in a row, Shift with a click, the arrow
  keys and Space, and Ctrl+A (Cmd+A), which selects the components offered. The parts are drawn in the order their
  components were selected in, as in OpenRocket, and keep that order after a component is unselected, where
  OpenRocket's order then is that of a hash table. A drag moves no component of the design (bug 134)
  (`tree/SelectableComponentTreeView.h`).
- Widening "SVG Export Options" widens its two sides in proportion to their widths, about half each as the dialog
  opens; OpenRocket gives the options 40 % of the added width (`dialogs/SvgOptionsDialog.h`).
- "Stroke width:" shows the stroke the export draws. For a stored stroke width outside the field's 0.001 to 10 mm
  (a preference edited by hand), OpenRocket's field shows the nearest bound while its export draws the stored
  width; QtRocket's shows the stored width until the field is edited (in millimetres a width up to 0.0005 reads 0, as
  so small a number does in every field; `dialogs/SvgOptionPanel.h`).
- The file dialog is the platform's, with its title; OpenRocket's is titled "Save" (`main/SvgExport.h`).
- A sheet that cannot be written shows QtRocket's reason in "Could not export SVG profiles: ...", where OpenRocket
  shows the Java exception's message (`main/SvgExport.h`).
- The lines of the SVG file end with a line feed on every platform; OpenRocket's end as the platform's text files
  do, on Windows with a carriage return and a line feed. Characters that XML allows in no document (the control
  characters a component's name can hold) are left out of the file, where OpenRocket writes them as references,
  which make viewers refuse the whole file (`file/svg/SvgBuilder.h` in the core).

## Print design info

File > Print design info (Ctrl+P, on macOS Cmd+P) opens OpenRocket's "Print or export", which asks what to print and
makes a PDF of it: the full-size templates (nose cones, transitions, centering rings, fins and the fin marking guide),
the design report, the parts detail and the Monte Carlo analysis report. "Preview & Print" opens a temporary PDF in
the system's PDF viewer, from which it is printed, and "Save as PDF" writes a file; there is no printer dialog. The
PDF asks the viewer to print it unscaled, so that the templates have their true size. When nothing of what is ticked
is in the design ("Transition templates" alone for a design without a transition), the PDF is one blank page. All of
this is as in OpenRocket (`dialogs/print/PrintDialog.h`, `print/PdfDocument.h`). The OpenRocket bugs QtRocket fixes
there are 192 to 198, 209, 230 to 254 and 263 (see Printing among the bugs above).

- When a preview or a PDF cannot be made, a message says so, and "Print or export" stays open with its ticks (see bug
  250). The message gives QtRocket's reason, where OpenRocket's gives the Java exception's or none; when no PDF viewer
  starts, there is none to give. On Linux QtRocket learns only whether the system's opener (xdg-open) could be
  started: when that finds no program for PDF files, no message comes and "Print or export" closes, where OpenRocket
  shows its message (`util/ExternalLauncher.h`). Whenever OpenRocket tells of a preview that failed, it advises
  'Please use the "Save as PDF" option instead.'; QtRocket does so only where that would help: not when the pages
  themselves could not be made (`main/PrintDesignInfo.h`).
- The file dialog of "Save as PDF" is the platform's, with its title; OpenRocket's is titled "Save". It proposes the
  design's name for the file ("A simple model rocket.pdf"), or "rocket.pdf" when the name holds one of
  `/ \ : * ? " < > |`; OpenRocket proposes no name (the user's decision; `main/PrintDesignInfo.h`).
- "Save as PDF" writes the PDF beside the chosen file and gives it the file's name once it is whole (see bug 250);
  OpenRocket writes into the file itself. So a file in a folder that takes no new file is refused, although the file
  itself could be written, and a link is replaced by the PDF, while the file it leads to stays as it was. A file marked
  read-only is replaced too and stays read-only, and a warning says so, as when a design is saved; OpenRocket cannot
  write it (`print/PdfDocument.h`, `main/PrintDesignInfo.h`).
- In the tree of what to print, a click of the left button on a row's box ticks or unticks it; OpenRocket takes any
  button, and the strip above and below the box too. One row is highlighted at a time, where Shift+click in OpenRocket
  highlights several. A Ctrl+click on a row's text highlights the row, as a click does; in OpenRocket it ticks the row
  (`dialogs/print/PrintTreeView.h`).
- While no paper size was chosen in "Print settings", it follows from the system's own paper setting or its country,
  which QtRocket looks up at each Print design info; OpenRocket does so once and keeps the answer until it ends. On
  Linux in the locale C or POSIX, or with no locale set, it is A4, where OpenRocket takes Letter; and a language
  chosen with the variable LANGUAGE gives the country too, where OpenRocket does not read that variable
  (`settings/PrintSettingsPreferences.h`).
- A template colour in "Print settings" changes when its colour dialog is closed with OK. OpenRocket's changes with
  every colour tried in the dialog, and Cancel puts the first one back (`dialogs/print/PrintSettingsDialog.h`).
- A template or a marking guide larger than a page is cut into the same pages as in OpenRocket (a marking guide by its
  own height, see bug 193), but drawn on each of them as lines and texts, sharp at any size, where OpenRocket prints
  pieces of a picture of 72 dots per inch (the user's decision U-M8-4). A design whose templates would need more than
  10,000 such pages (its parts are kilometres long) is refused with the message "The templates are too large to print:
  they would need more than 10000 pages."; OpenRocket runs out of memory, or prints nothing
  (`print/TemplatePrintPlan.h` in the core).
- The texts of the templates and of the Monte Carlo charts are in DejaVu Sans, which QtRocket brings along, so that a
  page looks the same on every computer. OpenRocket has Helvetica in the templates, and in the charts the sans-serif
  font of the computer it runs on. The reports' own texts are in DejaVu Serif in both (`print/PdfFonts.h`).
- "Update simulation data" first runs the simulations that are out of date or were never run, as in OpenRocket, when
  the design report is printed. When that run is cancelled, QtRocket ends the print: nothing is written, "Print or
  export" stays open, the simulations that had finished keep their new results, and the next try runs the rest.
  OpenRocket goes on after the Cancel and prints whatever data there is: for the simulation that was running, the part
  of the flight flown so far, which it keeps as the simulation's results (see bug 40). After a flight that fails, both
  programs print the report with what there is, once the run dialog has shown the error; only when an internal error
  leaves a simulation out of date does QtRocket's print end as after the Cancel. Without the tick, the report is
  printed with the results there are (`main/PrintDesignInfo.h`).
- "Update simulation data" also runs an aborted simulation again, in place, as the "Flight simulations" tab does (the
  user's decision U-M8-4). OpenRocket runs a copy of it for the report, and the design keeps the earlier run
  (`main/PrintDesignInfo.h`; `print/DesignReportSimulations.h` in the core).
- When several simulations have the same flight configuration, the design report shows the first of them, in the order
  of the "Flight simulations" tab's list, that has data. With "Update simulation data" ticked, OpenRocket prefers one
  that was up to date before the print to one it has just run (`print/DesignReportSimulations.h` in the core).
- The labels of the design report and of the parts detail can be translated as QtRocket's other texts; OpenRocket's
  are English in every language (`dialogs/print/PrintedReportTexts.h`).
- "Monte Carlo report simulations", which asks for the simulations of the Monte Carlo analysis report, can be resized.
  A Ctrl+click on the tick of the selected row leaves the row selected; in OpenRocket it is then no longer selected,
  and "Configure..." is disabled (`dialogs/print/MonteCarloReportOptionsDialog.h`).
- As in OpenRocket, OK with no simulation ticked is answered by "No simulations selected", and when a simulation has
  no results for its settings, "Monte Carlo results required" offers to run the analyses ("Run analyses"), to print
  without them ("Skip missing"; the report lists them as omitted) or to cancel. QtRocket tells which simulations
  cannot be analysed before that question, which then counts only the runs of the others (bug 244), and shows an
  internal error during an analysis in its internal error dialog, where OpenRocket shows the error's text under "Monte
  Carlo analysis failed" (`main/PrintDesignInfo.h`, `dialogs/print/MonteCarloReportRunDialog.h`).
- The charts of the Monte Carlo analysis report are drawn as lines and texts, where OpenRocket prints pictures of them
  (the user's decision U-M8-4). A chart too small for its texts has no plot, and a stage's name too long for the box
  plot is shortened with "..."; OpenRocket's can still run over the box (`print/MonteCarloReportChartPainter.h`). A
  metric whose values are too large to show (beyond about 10^305, which no flight gives) has the "No flight metric
  available" chart, where OpenRocket fails to print the report (`print/MonteCarloReportCharts.h` in the core).
- The PDF names the design as its title and QtRocket as its creator; OpenRocket's names neither (`print/PdfDocument.h`).
  The texts of its Monte Carlo charts can be selected and searched as its other texts, where OpenRocket's charts are
  pictures (`print/PdfText.h`).
- Four things in the reports look like errors and are as OpenRocket prints them. In the design report, the "Total:" of
  the thrust-to-weight ratio is that of the last stage's motors alone, also for boosters that burn together with the
  stage that carries them, and the label is "Mass (with motor):" for every rocket of one stage that has motors,
  however many. In the Monte Carlo analysis report, a metric without a unit has empty parentheses after its name
  ("Maximum Mach number ()"), and the box plot of a metric with the same value in every run has so narrow an axis that
  all its labels are the same (`print/DesignReport.h`, `MonteCarloReportModel.h`, `MonteCarloReportCharts.h` in the
  core).

## The scale dialog

- Edit > Scale, the Scale of the component tree's and the design view's popup menus and that of the
  configuration dialog's menu open the dialog over its design window (the user's decision U-M5-7). OpenRocket's
  opens in the middle of the screen. Scale Fin's opens over the configuration dialog, as in OpenRocket
  (`dialogs/ScaleDialog.h`).
- The configuration dialog's menu (the three dots beside the preset) holds Scale, OpenRocket's separator and
  "Export as SVG (.svg)" (see SVG export): only "Export as OBJ (.obj)", which QtRocket does not have, is left out.
  As in OpenRocket, the two items act on the components selected in the window, and the Rocket's dialog has no such
  menu (`configdialog/ConfigDialogHeaderActions.h`).
- Scale Fin with several freeform fin sets selected scales each by its own values (the user's decision U-M5-7).
  OpenRocket scales the main fin set and gives the others its scaled values (`util/DesignScaling.h`).

## Design view

- A double click follows the platform's interval and distance. In OpenRocket, a third quick click counts as a
  double click again.
- The view and zoom combo boxes ignore the mouse wheel. The zoom box completes nothing as it is typed.
- After an undo, the selected components stay highlighted, and outlined in a 3D view
  (`figure3d/SceneSelection.h` in the core). OpenRocket highlights nothing until the next selection.
- The information overlay's text sizes follow the platform's font, also over the 3D views, and so does the box
  of the pan mode's hint there.
- When the selected flight configuration has several simulations, the flight estimate is always the first
  one's. OpenRocket's can be another of them, the last whose results changed (`figure/BackgroundSimulation.h`).
- While a simulation settings dialog, a Monte Carlo dialog or a run dialog of the window is open, also one that a
  print opened, the flight estimate waits: it starts no run and takes in no result until the dialog closes, and a run
  it had started is dropped and starts again then. In OpenRocket the estimate can change the simulation the settings
  dialog edits, and so what its Cancel undoes (`figure/BackgroundSimulation.h`).
- The simulations a run dialog runs leave the flight estimate: it does not run them again, and the run dialog's
  results are the ones kept. In OpenRocket the estimate and the run dialog can run the same simulation at once,
  and the run that ends last gives the results, which can be the estimate's flight, cut off where it hits the
  ground (`figure/BackgroundSimulation.h`).
- A colour saved for new designs with "Save as Default" in the View settings of one design reaches the view of
  another design without a colour of its own at that design's next change of its own preferences ("Show
  warnings", say) or of the theme. OpenRocket's view keeps the colours it had until its own View settings dialog
  closes or it comes back from 3D (`figure/RocketPanel.h`).

## The calipers

- Of two snap targets equally near, as where two components meet, the calipers take and highlight the first
  in the component tree: in "A simple model rocket", the nose cone's aft end rather than the body tube's front
  edge. OpenRocket's choice follows the order of a hash table and may highlight the other component (the
  user's decision U-M5-7). The caliper ends up in the same place (`figure/CaliperManager.h`).
- A drag of a caliper line never also selects the component under it, however short the drag; a click on a
  line without moving still selects, as in OpenRocket. On X11, where OpenRocket's toolkit ignores a move of
  less than 4 pixels, such a small drag leaves OpenRocket's line in place and selects the component
  (`figure/RocketPanel.h`).
- The handles stay at the top (for horizontal calipers, at the left) of the part of the design view that shows.
  OpenRocket places them by the part being repainted, so that a partial repaint can draw a handle at the top of
  that part (`figure/CaliperLine.h`, `HorizontalCaliperLine.h`).
- The calipers' texts are in the platform's font, at OpenRocket's sizes in pixels. OpenRocket's are in its own
  Inter font.
- The ribbon's icons of the calipers (the two modes, the arrows, the diamond buttons 1 and 2) are drawn at the
  screen's pixel density, sharp on a HiDPI screen, where OpenRocket scales small images up. The diamond
  buttons are exactly the size of their diamond; OpenRocket's are a little larger
  (`figure/CaliperRibbonPanel.h`).

## The design view's 3D views

- The view box lists "3D Figure", "3D Unfinished" and "3D Finished" after a separator when "Enable 3D Graphics"
  (Preferences, Graphics) is on as the design window opens, as in OpenRocket. The separator is the platform's
  separator line, which cannot be chosen; OpenRocket draws a separator entry of its own (`figure/RocketPanel.h`).
- The pan mode's toggle, beside the zoom buttons, is a tool button like them: pressed, it has the platform
  style's look, where OpenRocket's theme outlines and tints it in purple (`figure/RocketPanel.h`).
- When OpenGL cannot show the 3D view (no OpenGL 3.2 with the core profile, a shader the driver refuses, macOS 26
  or newer without a graphics processor, as in a virtual machine, where Qt refuses Apple's software OpenGL), the
  view shows OpenRocket's "3D view unavailable" with the first sentence of its detail followed by the reason,
  where OpenRocket sends the user to its debug log. It shows it also when OpenGL fails while the view draws,
  where OpenRocket reports an internal error and its view stops without the panel, and an OpenGL error left over
  between two frames fails the next frame; OpenRocket checks for one when it builds its scene again. The next
  switch to a 3D view tries once more, also after OpenGL failed while the view was being set up (its context, its
  shaders), which OpenRocket makes final, and keeps the camera, the rocket's rotation and the selection, where
  OpenRocket's new view restores the camera alone; after a second failure the panel stays for the window, where
  OpenRocket makes a new view of one that failed while drawing at every switch to 3D, as often as it fails. A
  design whose 3D scene cannot be made keeps the panel for the window at once, as in OpenRocket
  (`figure3d/View3D.h`, `figure3d/View3DFailurePanel.h`, `figure3d/GlSceneWidget.h`).
- On Windows, OpenRocket's 3D view asks the graphics driver for a robust OpenGL context and makes itself again
  when the driver resets that context (after a draw the driver stopped for taking too long, a driver update or a
  resume from sleep). QtRocket's asks for none and does not watch for a reset (the user's decision U-M6-2), so
  what its 3D view shows after one is up to the driver; an OpenGL error reported then shows the failure panel, as
  above (`util/DefaultSurfaceFormat.h`, `figure3d/GlSceneWidget.h`).
- The 3D views need OpenGL 3.2 with the core profile (the user's decision U-M6-6), where OpenRocket asks for
  OpenGL 3.1: a graphics driver of OpenGL 3.1 alone shows OpenRocket's 3D views and QtRocket's failure panel
  (`util/DefaultSurfaceFormat.h`).
- The 3D view's shadow map (made, as in OpenRocket, also while "Render shadows" is off) is never larger than the
  graphics driver's largest texture; OpenRocket asks for its size (up to 4096 by 4096 pixels) whatever the driver
  takes. A shadow map the driver refuses shows the failure panel, as any OpenGL failure does (above); OpenRocket's
  view fails with an internal error when that happens while it draws, after a change of its size or of the level
  of detail (`figure3d/ShadowPass.h`).
- A decal image the graphics driver cannot take (too large for it, say) is drawn as the component's colour; in
  OpenRocket the frame fails (`figure3d/DecalTextureCache.h`). The 3D views read decal images with Qt's image
  readers, where OpenRocket's decodes them itself: an image in TGA, PSD, HDR or PIC, which OpenRocket's 3D views
  show, is drawn as the component's colour too, unless a Qt image plugin on the computer reads that format
  (`figure3d/TextureImage.h`).
- An SVG picture among a design's decal images, a compressed one (`.svgz`) too, is never shown, whatever its file
  is called: the 3D views draw the component's colour, and the texture list and "Save decal images" show no preview.
  OpenRocket shows none in these places either; QtRocket refuses it also where Qt could read it
  (`util/DesignImageReader.h`). The picture stays in the design and can be saved with "Save decal images". A name
  that holds a picture as HTML shows as its text (bug 6 of the Design tab, above).
- A click on a 3D view goes through the design view's click rules with the component under the mouse (a motor
  picks its mount), as in 2D: a double click opens its configuration dialog, a right click its popup menu, and
  Shift or Ctrl (Cmd on macOS) selects several components. Its double click follows the platform's interval (see
  Design view); OpenRocket counts two selections of its 3D view within 600 ms. A click with Shift or Ctrl (Cmd)
  on no component keeps the selection, and any other click on nothing clears it; OpenRocket's 3D view takes Shift
  or Meta there, so that on Linux and Windows a Ctrl+click on nothing clears its selection, and a Meta+click keeps
  it. In OpenRocket such a Shift or Meta click on nothing also stays pending: the next change of the selection
  made outside the 3D view, such as a component chosen in the component tree, is taken as that click on the
  components then selected; with Shift (Cmd on macOS) it takes one of them out of the selection again at once
  (one chosen alone is deselected). QtRocket's click on nothing is done with when it is made
  (`figure/RocketPanel.h`).
- A component added or pasted, and so selected, is outlined in a 3D view at once. OpenRocket's 3D view leaves it
  without its outline until the selection changes again (`figure/RocketPanel.h`).
- A click on a light visualizer's sun (View settings, Advanced) clears the selection whatever the keys held, as a
  click on nothing in a 2D view does, and the sun is never outlined. In OpenRocket, a click on the sun with Shift
  (Cmd on macOS) takes a selected component out of the selection when several are selected, and one with the Meta
  key on Linux and Windows keeps the selection; the sun is outlined after a click on it that leaves the
  selection of components as it was (any click while no component is selected, and on Linux and Windows a
  Meta+click), beside the components kept, until the selection next changes (`figure/RocketPanel.h`).
- On macOS a drag with the Command key held pans, as one with Ctrl does on Linux and Windows (Qt takes Command
  for Ctrl there, as the design view's clicks do), and a Ctrl+drag turns the light, as a right drag does.
  OpenRocket pans with the Ctrl key (`figure3d/SceneInteraction.h`).
- The wheel zooms with Alt held too, on every platform: Qt on Linux and Windows reports a wheel turned with Alt
  as a sideways scroll, which QtRocket takes as the wheel. A sideways scroll without Alt does nothing
  (`figure3d/SceneInteraction.h`).
- A switch to a 2D view in the middle of a drag ends the drag. OpenRocket's 3D view stays in its drag (with its
  shadows and post-processing off, when "Disable shadows and post-processing during 3D interaction" is on) until
  its next press or release of a button (`figure3d/SceneInteraction.h`).
- The 3D views take no E or Shift+E (the user's decision U-M6-2). In OpenRocket's 3D view these keys save an
  image of the view, without a word, as `export_<time>_<number>.png` in the folder OpenRocket was started from
  (Shift+E with a transparent background). Capture saves the view in both (see View settings and Capture).

## View settings and Capture

- View settings has OpenRocket's General tab, with the 2D and the 3D colours and the "3D Rendering" box, and its
  Advanced tab. As in OpenRocket, the 3D settings of the box and the tab can be changed only once the design
  window has shown a 3D view (which keeps them live after a return to 2D); until then they show the design's
  values, disabled, with "Open a 3D view to adjust live rendering settings.". They are disabled so, with their
  hints, also while the 3D view shows its failure panel after its OpenGL failed while drawing, until a switch to
  3D makes it live again; OpenRocket's stay enabled then and change a view that is not drawn. The 3D colours
  follow the 2D colours' rules, with QtRocket's fixes 91 and 92 (`dialogs/DisplaySettingsDialog.h`).
- A colour is chosen in Qt's colour dialog, as on the Plot data tab (see Plots), and the design view shows it
  when that dialog closes with OK. OpenRocket's chooser shows and stores each colour as soon as it is picked.
- Colours are compared without their transparency, as the design keeps only their red, green and blue: a
  translucent copy of the theme's colour counts as the theme's colour and stores nothing. OpenRocket stores it,
  so that the design gets a colour of its own, the theme's (`dialogs/DisplaySettingsDialog.h`).
- The question of Capture, "Capture Design View", closes with Escape, as with its close button; OpenRocket's
  has no key for it. It opens centred over the design window, OpenRocket's over the design view
  (`dialogs/CaptureDesignViewDialog.h`).
- The file dialog of "Save to file" lists "PNG image (*.png)" first, chosen, then All Files. OpenRocket's lists
  All Files first and chooses PNG (`figure/DesignViewCapture.h`).
- "Copy to clipboard" puts the image on the clipboard through Qt on every platform, in the platform's own image
  formats. On macOS, OpenRocket writes a temporary PNG file and runs osascript to put it on the clipboard.
- When the image cannot be saved, "Failed to save image:" gives QtRocket's own reason, where OpenRocket gives
  the text of Java's exception.
- In a 3D view, Capture takes the view as it shows (its camera, the selection's outline, the carets) with the
  information overlay, at the view's size, as OpenRocket does, and a save's preview image is that 3D view's only
  while the window shows the view the preference FilePreviewViewType names (it has no page in the preferences,
  as in OpenRocket). The image is drawn at once; OpenRocket waits for its 3D view's next frame, up to a time
  limit after which it says "Failed to capture design view image.", as both do when OpenGL cannot show the view
  (`figure/View3DImage.h`, `figure/RocketPanel.h`).

## The "Motors & Configuration" tab

- The items of the tables' popup menus are disabled whenever their buttons are (the user's decision U-M3-6d).
  OpenRocket's items always act.
- A sub-tab that is disabled while it is shown gives way to Motors (U-M3-6f). OpenRocket stays on Recovery or
  Stages when they are disabled because no motor mount is active.
- In the ignition, deployment and separation dialogs, Escape (which answers OK there, as in OpenRocket) takes
  the number still being typed. OpenRocket's loses it (`dialogs/FlightConfigurationValueDialog.h`).
- When "Change all configurations using the default separation event" also changes other selected cells that
  use a default (of another stage, say), each gets a copy of the new default as its own separation. In
  OpenRocket each gets the default itself, so a later change of the default still reaches it
  (`flightconfig/FlightConfigurationEditing.h`).
- A column resized by hand takes its width from the last column. OpenRocket's takes it from all the columns after
  it.
- Cut, Copy and Paste in a table also answer the platform's other keys for them, such as Ctrl+Insert on Linux
  and Windows, as the Edit menu does (`flightconfig/TableTransferKeys.h`).
- After "Save as default" with an empty name, the configurations made since follow the next default name that
  is saved. OpenRocket's keep the empty name (`document/OpenRocketDocument.h` in the core).

## The motor chooser

- OK and Cancel are in the platform's order. The chooser opens at the size its contents ask for, but at most two
  thirds of the screen; OpenRocket's ignores the screen's size.
- The range sliders are the platform's sliders with two thumbs. A thumb dragged onto the other takes exactly its
  value, where OpenRocket's can stop one step short or pass it (`widgets/RangeSlider.h`).
- The length fields refuse an infinite value, as every number field does.
- Opening the delay list commits the delay being typed. OpenRocket keeps the edit until an item is chosen.
- The search ignores case by Unicode's rules, and the text columns of the motor table and the parts library sort
  in English order, whatever the system's language. OpenRocket follows the language (in Turkish, `I` is not the
  upper case of `i`) (`motor/chooser/MotorRowFilter.h`, `util/JavaCollator.h` in the core).
- "Motor DB version" is always the version of the motor database QtRocket ships, which it does not update
  (`app/MotorDatabaseMetadataIO.h`).

## Plots

The thrust curve preview of the motor chooser, its "Motor thrust curves" dialog and the simulation plot dialog
are drawn by [rocketplot](https://github.com/cthunter01/rocketplot), not JFreeChart, and so is the wind editor's
profile, which OpenRocket draws itself (the user's decisions U-M3-6a and b, and U-M4-6):

- They follow the platform's light or dark scheme, with rocketplot's fonts and grid lines. OpenRocket's plot
  dialogs and its wind profile are always light; its motor chooser's preview follows its theme
  (`plot/ThrustCurvePlot.h`, `DataPlot.h`, `WindProfilePlot.h`).
- The motor chooser's preview and the wind profile take no zoom or pan gesture and have no menu or crosshair,
  as in OpenRocket (the profile's dots have tool tips in both) (`plot/PlotInputBindings.h`).
- The mouse in the two plot dialogs: a left drag zooms to the box dragged out, Shift and a left drag pans, a
  double click resets the view, the wheel zooms about the pointer (over an axis that axis only; Ctrl and the
  wheel the time only, Shift and the wheel the thrust only), a trackpad scrolls and, with Ctrl, zooms, a pinch
  zooms, and the back and forward mouse buttons go through the views. JFreeChart restores the view after a drag
  up and to the left and zooms with the wheel only over the data (`plot/PlotInputBindings.h`).
- In the two plot dialogs, the right button opens rocketplot's menu (Back, Forward, Reset view, the crosshair,
  Copy image, Export...) in place of JFreeChart's. Export... writes PNG, JPEG, SVG, PDF or CSV files, adds the
  suffix of the chosen kind when the name has none of them, asks before replacing a file and says when the file
  cannot be written (`plot/PlotExport.h`).
- A legend entry of the two plot dialogs has a menu (the line width and markers, Visible, Show only this, Show
  all, Remove, Theme color), which OpenRocket's legends do not have. A curve recoloured there keeps its colour
  when the scheme changes.
- In the simulation plot dialog, a click on a legend entry hides or shows the curves of its quantity, a double
  click shows only them, pointing at it brings them forward, and it has the menu above. While a stage is chosen,
  all of these act on that stage's curves only. OpenRocket's legend only highlights the curves, drawn wider,
  while the mouse is over an entry or after a click on it (`plot/SimulationPlot.h`, `DataPlot.h`). The event
  icons of a curve hidden or removed there stay on the plot.
- The simulation plot dialog's mouse is the one above, and Ctrl with a left drag pans too, as in OpenRocket;
  Ctrl and the wheel zoom the x axis only, Shift and the wheel the y axes only. OpenRocket's right drag, a zoom
  that follows the pointer, is not there: the right button opens the menu. The view can be panned and zoomed
  beyond the ranges OpenRocket's axes keep to, so the zoom-out button acts from the start, where OpenRocket's
  does nothing until the plot was zoomed in; the zoom reset button and a double click come back to them. The
  help text below the plot is QtRocket's own, as the gestures differ ("cmd" for "ctrl" on macOS), and wraps at
  the dialog's width, where OpenRocket's one line sets the dialog's least width (`plot/PlotInputBindings.h`,
  `dialogs/plot/PlotDialog.h`).
- The readout is on from the start: the crosshair snaps to the data point nearest the pointer, and a tool tip
  shows OpenRocket's text for that point. OpenRocket shows the tool tip while the pointer is over a point
  (`plot/DataPlot.h`).
- The labels of the flight events are flags, boxes in a band above the plot area, each with its event's icon.
  OpenRocket writes them upright beside the event lines, inside the plot area, without icons. With a dark
  scheme the events' colours are lighter. The "Simulation Abort" box has rocketplot's font and background
  and a hairline frame, its text and its frame in the error colour; OpenRocket's is bold on white, in a frame
  one pixel wide of the error colour. An event icon is placed against the axis of its own curve; OpenRocket
  maps it onto the left axis, which puts it in the same place until the axes are zoomed apart
  (`plot/SimulationPlot.h`, `PlotEventGraphics.h`).
- The data points of each stage have a shape of their own, JFreeChart's ten in its order (an eleventh stage
  takes the first again, as in OpenRocket), but the four triangles are rocketplot's: equilateral, their
  corners on the circle of the shape's size, where JFreeChart's fill its 6 by 6 pixel square
  (`plot/DataPlot.h`).
- A colour of the Plot data tab is chosen in Qt's colour dialog (with an alpha channel, as OpenRocket's), made
  anew at each click, and reaches the button when the dialog closes with OK. OpenRocket's chooser shows each
  colour picked in the button at once, puts the first back on Cancel, and keeps its recent colours from one
  click to the next (`widgets/ColorChooserButton.h`).
- "Export Image" says "Error writing file" when the PNG cannot be written. OpenRocket's says nothing
  (`dialogs/plot/PlotDialog.h`).
- The plot dialog belongs to the simulation's settings dialog, which cannot be closed while the plot is open;
  OpenRocket's belongs to the design window. In both, the plot keeps the settings dialog and the design window
  waiting (`dialogs/plot/SimulationPlotDialog.h`).

## The parts library

- "Filter by text" takes a Qt regular expression, ignoring case by Unicode's rules (the user's decision
  U-M3-6e). A pattern that is not valid matches nothing, where OpenRocket shows every part
  (`dialogs/preset/ComponentPresetFilterModel.h`).
- The columns keep their widths, and the table scrolls sideways when they do not fit. OpenRocket's table fits
  them to its width. The Favorite check boxes sit where the platform's style puts them.
- Choosing a unit in a column header's menu keeps the selected part. OpenRocket clears the selection.
- A part whose manufacturer and part number together are longer than about 80 characters can be a favourite.
  OpenRocket refuses to store it, with an error (`rocket/preset/ComponentPresetFavorites.h` in the core).
- The keypad's Left and Right arrows move to the previous or next part, as the other Left and Right arrows do.
  In OpenRocket they move between the columns (`widgets/TableRowTraversal.h`).
- In the open list of a configuration dialog's preset box, the arrow keys only move the highlight; Enter or a
  click chooses. OpenRocket's list chooses at every arrow key, each choice a preset in an undo step of its own
  (`widgets/PresetComboBox.h`).

## Component preset files

- QtRocket refuses a preset file over 64 MiB or with more than 1,000,000 XML elements or 10,000 materials, reads
  the first 100,000 parts of a larger file, takes at most 10,000 files and 100 levels of a directory, and at
  most 1,000,000 presets in all. OpenRocket reads any amount (`file/preset/OpenRocketComponentLoader.h`,
  `ComponentPresetDatabaseLoader.h` in the core).
- A file whose document type declares anything (an XML entity) is refused, as design files are.
- A directory's files are read in the order of their names. OpenRocket's order is the system's.

## The "Flight simulations" tab

- The table shows a change of the default units when the Preferences dialog refreshes the design windows, and a
  change of the motor chooser's name column (designations or common names, which the Configuration column shows
  too) when the chooser closes. OpenRocket's table shows both at its next repaint, a unit changed on the Units
  page even before Apply (`simulation/SimulationTableModel.h`, `main/MainWindow.h`).
- A press of the right button on a row selects it, and the menu opens. In OpenRocket a right click while no row
  is selected does nothing. The keyboard's menu key opens the menu too, at the current row, while a row is
  selected (`simulation/SimulationTableView.h`).
- New, Duplicate, Paste and Plot / Export scroll the table to the simulations they select. OpenRocket's table
  stays where it is (`simulation/SimulationTableView.h`).
- A third quick click in the table counts as a new click. OpenRocket ignores it
  (`simulation/SimulationTableView.h`).
- The tab's buttons have no mnemonic, as the design tab's have none: OpenRocket's New simulation, Edit
  simulation and Delete simulations answer Alt+N, Alt+E (the Edit menu's key too) and Alt+Delete. The popup
  menu's Edit, Copy and Duplicate have theirs (`simulation/SimulationPanel.h`).
- The tab's actions are enabled or disabled as soon as what they depend on changes. OpenRocket updates them
  when the selection changes, the motors come or go, or the Edit menu is updated, so that its "Export
  simulation table as CSV file" can stay disabled for a while after the first simulation came
  (`simulation/SimulationPanel.h`).
- When the run that Plot / Export starts leaves the simulation without results (a Cancel keeps the results it
  had: bug 40), the settings dialog opens on its Launch conditions tab. OpenRocket's opens on Plot data, with
  the part of the flight run before the Cancel (`simulation/SimulationPanel.h`).
- Paste gives the simulations the plot colours and line styles they had at Copy. OpenRocket's gives them those
  the copied simulations have at the paste (`document/SimulationCopy.h` in the core).
- "Export simulation table as CSV file" (in the File menu) and the table menu's "Export simulation(s) as CSV
  file" ask for the CSV options after the file is chosen, in a dialog of their own, "Save as CSV file", with
  the format settings and the comment character; its Cancel ends the export (the user's decision U-M4-6).
  OpenRocket shows the options beside the files in its file dialog (`dialogs/simulation/CsvOptionsDialog.h`,
  `simulation/SimulationPanel.h`).
- When the table's CSV file cannot be written, QtRocket says "Error writing file" ("An error occurred while
  writing to the file:" and the reason). OpenRocket shows a message titled "Message" with the error's text alone
  (`simulation/SimulationPanel.h`).
- The Undo item after New simulation, when the last settings dialog edited a simulation that an undo or a redo
  had replaced. An undo or a redo that adds or removes simulations replaces them all with copies whose launch
  conditions and options no longer tell the design of a change, in both programs, so the Undo item does not
  show the edits of such a copy and keeps the text it had. OpenRocket's new simulation tells the design of its
  name before it is added, and that names the undo step of those edits after their settings dialog. So once the
  new simulation is cancelled or undone, OpenRocket's Undo item names that dialog ("Undo (Edit Simulation 2)"),
  where QtRocket's reads "Undo": its design hears a simulation only once it is in the list
  (`simulation/Simulation.h` in the core).

## The simulation settings dialog

- Number fields that OpenRocket leaves without a maximum stop at the largest value a run accepts (the user's
  decision U-M4-7): the wind speed at 1000 m/s, the temperature at 1000 K, the pressure at 1000000 Pa, the
  relative humidity at 100 %, the launch rod's length at 1000 m, the constant gravity at 100 m/s^2, the
  maximum simulation time at 1000000 s, the recovery warnings' thresholds at 10000 m/s, and in the wind
  editor's table an altitude at 1000000 m (above which "Add new level" adds none) and a speed at 1000 m/s.
  So 150 % typed as the humidity gives 100 %, where OpenRocket takes 150 %. The Simulation, Warnings and Launch
  pages of the Preferences have the same maxima (`dialogs/simulation/SimulationConditionsPanel.h`,
  `SimulationOptionsPanel.h`, `RecoveryWarningsPanel.h`, `MultiLevelWindTableModel.h`;
  `simulation/SimulationInputRanges.h` in the core).
- A field whose value is doubtful or wrong (the wind speed, the temperature, the pressure and the rod angle of
  the launch conditions, the random seed, the columns of the wind import) gets an outline in the warning or
  error colour, drawn over the platform's frame; OpenRocket colours the field's own border. The message that
  shows for a while below the field stays inside the window, above the field when there is no room below,
  where OpenRocket's can reach beyond the window (`widgets/FieldValidator.h`).
- After "Reset to default" on the Simulation options tab, its "Geodetic calculations" shows the method
  restored. OpenRocket's box keeps showing the one chosen before, and choosing that one then changes nothing.
  The random seed follows the Launch conditions tab's "Reset to default", which resets the seed too:
  OpenRocket's field keeps the seed it showed, and its OK puts that seed back
  (`dialogs/simulation/SimulationOptionsPanel.h`, `RandomSeedControls.h`).
- The tool tip of the aerodynamic lookup's summary icon comes after the platform's usual delay. OpenRocket's
  comes at once (`dialogs/simulation/SimulationOptionsPanel.h`).
- The wind editor's levels are a table: a cell opens a field when it is clicked, double-clicked or typed into,
  or with F2; Enter, the arrow keys or a click elsewhere take the value, and Escape drops it. The unit
  selectors sit in the column headers, below the names. OpenRocket shows a row of fields for each level, with
  the unit selectors in a header above them. The Delete key deletes the selected level too, and the selection
  stays when the popup menu closes (OpenRocket's popup clears it). The Delete column is enabled whenever there
  is more than one level; OpenRocket's stays enabled for a lone level after "Reset levels" or an import, and
  does nothing (`dialogs/simulation/MultiLevelWindTableView.h`, `MultiLevelWindTableModel.h`).
- A row the wind editor changes flashes as in OpenRocket, but the selected row keeps its highlight afterwards.
  OpenRocket's flash ends in the row's plain colour, on the selected row too.
- The wind editor's profile has rocketplot's ticks, labels and grid. OpenRocket's has one labelled tick at the
  highest speed and altitude, and arrow heads at the ends of its axes. Levels below sea level lie within the
  profile's axes, where OpenRocket draws them below its altitude axis, or the profile upside down when every
  level is below sea level. An axis that would have no range (no wind, or every level at 0 m) goes from 0 to 1,
  where OpenRocket draws the dots on the axis (`plot/WindProfilePlot.h`).
- In the wind import's settings, the preview and the outlines of repeated columns follow each key typed in the
  column fields and the separator. OpenRocket's follow once Enter is pressed or the field is left. An empty
  separator fails before the file is read, with "The field separator is empty."; OpenRocket's fails with
  'altitude column "altitude" not found in header row.' (`dialogs/simulation/CsvImportSettingsDialog.h`).
- The file dialogs of the wind import and of the lookup tables' "Load from file..." list their CSV filter
  first, then All Files. OpenRocket's list All Files first.
- The aerodynamic lookup dialog closes with Escape, as Cancel; OpenRocket's has no key for it. Its text areas
  grow with the dialog. Its summary lists the stability table's columns in the table's order, "CN, CM, CP",
  where OpenRocket's order changes from one start to the next. A field separator that is not an ASCII
  character is refused: "The field separator must be an ASCII character."
  (`dialogs/simulation/AerodynamicLookupDialog.h`).
- Escape and the window's close button act as Cancel: on the first three tabs, the question whether to discard
  the changes comes while the dialog is still open, and No keeps it open. OpenRocket closes the dialog first and
  asks afterwards, so its No keeps the edits of a dialog already closed, and in a multi-simulation edit they are
  not copied to the other simulations (`dialogs/simulation/SimulationConfigDialog.h`).
- The run dialog that OK, Plot or Export starts belongs to the settings dialog, as the plot dialog does (see
  Plots), and stays above it. OpenRocket's belongs to the design window
  (`dialogs/simulation/SimulationConfigDialog.h`).
- When the run that Plot or Export starts leaves the simulation without results (a run refused before it
  starts), nothing is plotted or exported, and the dialog stays open. OpenRocket's plot dialog fails on the
  missing data, and its export writes the old results (`dialogs/simulation/SimulationConfigDialog.h`,
  `SimulationExportPanel.h`).
- The Export data tab's export writes the file at once, under a wait cursor, with no progress dialog and no
  Cancel. OpenRocket's shows "Exporting flight data" with a Cancel when an export takes two seconds or more
  (`dialogs/simulation/SimulationExportPanel.h`).
- The dialog's size is kept within its own screen, less 80 pixels; OpenRocket keeps it within the default
  screen. It cannot be made smaller than its top rows and buttons need (about 360 by 110 pixels), where
  OpenRocket's can (`dialogs/simulation/SimulationConfigDialog.h`).

## Running simulations

- The run dialog's Cancel, Escape and close button close the dialog once every run has stopped, at the end of
  the step it is taking. OpenRocket's dialog closes at once, while its runs go on to their next step
  (`dialogs/simulation/SimulationRunDialog.h`).
- The errors of several failed runs are shown one at a time. OpenRocket's messages can open over each other
  (`util/SimulationBatch.h`).
- A run that QtRocket refuses or stops fails with an ordinary error over the run dialog ("An error occurred
  during the simulation:" and the reason), where OpenRocket shows its internal error dialog. The cases: launch
  air of no positive density, with "Use International Standard Atmosphere" unticked (288.15 K at 50 % and 300 Pa,
  or 400 K at 100 % and sea level pressure: OpenRocket's flight ends in a NaN); launch conditions that the
  atmosphere model refuses (50 K at a site 10,000 m high: "Temperature must be positive (Kelvin)" in both); a
  value outside the range a run takes, refused before the run starts (a launch temperature below 1 K, which the
  field takes; OpenRocket fails at 0 K); and a flight whose numbers become NaN. A flight that needs more than
  1,000,000 steps in one stage fails too ("Simulation needs more than 1000000 steps for one flight data
  branch. ..."), where OpenRocket has no limit (`util/SimulationBatch.h`; `simulation/Simulation.h` and
  `SimulationInputRanges.h` in the core).
- While a simulation runs, the "Flight simulations" tab keeps showing its earlier results, until the run ends
  (the user's decision U-M4-6). OpenRocket drops them when the run starts (`simulation/SimulationRun.h` in the
  core).

## Component analysis

Tools > Component analysis shows OpenRocket's component analysis dialog for the window's design: the General tab
(the conditions, the warnings, and the Stability, Drag characteristics and Roll dynamics tables) and the Plot /
Export tab (a sweep of one condition, plotted or written to a CSV file). The OpenRocket bugs QtRocket fixes there
are 127 to 135 and 171 (see Component analysis among the bugs above).

- The application has one component analysis dialog, as OpenRocket has. Choosing the item in another window
  closes it and shows it for that window's design. The settings a dialog closed with (its conditions with their
  units, Worst, its tabs, the plot and export choices) come back in the next dialog of the same design, and its
  sweep ranges in the next dialog of any design, as in OpenRocket. The settings are kept for one design at a
  time: a dialog of another design that closes in between keeps its own in their place, unless its window's
  close closed it (bug 133) or choosing the item for the first design did. Choosing the item again in the
  dialog's own window closes it and shows it anew with the settings it had. OpenRocket's new dialog starts from
  the settings kept at an earlier close (or the defaults) instead, and OpenRocket then loses track of it: the
  next choice of the item leaves it open beside the dialog that choice shows, and only its own window's close
  closes it (`main/ComponentAnalysisRequests.h`).
- As in OpenRocket, the design view keeps the General tab's last conditions after the dialog closes: the figure
  stays turned to the wind direction, and the CP and the overlay's Mach number stay those of the conditions.
- For a design whose CP is the same in every wind direction, down to the last digits of the arithmetic, Worst can
  choose another of those equally bad directions than OpenRocket does, and the design view turns there: on Linux,
  10 of the 16 examples open at another direction, "A simple model rocket" at 57 degrees where OpenRocket shows 6.
  The CP, and so the stability, are OpenRocket's. Each program takes the first direction whose CP lies farthest
  forward, which the last bits of its sines and cosines decide (`tests/gui/exit/component_analysis_exit_tests.cpp`).
- The tables' Component column keeps its width (200 pixels in Stability and Drag characteristics), and the other
  columns share the rest equally. OpenRocket widens all the columns in proportion
  (`dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h`).
- The Plot tab's preset list shows "Total CD vs. Mach number" without the subscript, as its rows' quantity
  lists show their names in both programs; OpenRocket draws the subscript in the preset list. The tables'
  headers and the Export tab's names keep their subscripts, as in OpenRocket
  (`dialogs/componentanalysis/CAPlotPanel.h`).
- In "Select Components" (the rows' "Select components"), a click on a component selects or unselects it, as in
  OpenRocket, anywhere in its row (OpenRocket counts a click on its name only), and Shift with a click does the
  same: OpenRocket's selects the rows from the last one clicked. The arrow keys move without selecting, and Space
  selects or unselects; OpenRocket's arrow keys select the row they reach in place of the others. Ctrl+A (Cmd+A)
  selects the components offered; OpenRocket's selects every row but the Rocket's, of which the analysis then
  drops those not offered. The components chosen keep the order they were selected in, also after one is
  unselected, which orders their names in the row, the plot's curves and the export's columns; after an
  unselection, OpenRocket's order is that of a hash table, which can change from one start of OpenRocket to the
  next (`tree/SelectableComponentTreeView.h`). Escape closes "Select Components" as Cancel
  does; OpenRocket's has no key for it (`dialogs/componentanalysis/ComponentSelectionDialog.h`).
- The export writes its file at once, under a wait cursor, without the progress dialog OpenRocket shows when an
  export takes a while ("Exporting component analysis data", with a Cancel). It says "Error writing file" ("An
  error occurred while writing to the file:" and the reason) when the file cannot be written, where OpenRocket
  shows its internal error dialog, as for the simulation's Export data tab (bug 53)
  (`dialogs/componentanalysis/CAExportPanel.h`). As in OpenRocket, the file's first column, the condition
  swept, is in SI units (radians for the angles, rad/s for the roll rate) without a unit in its header
  (`file/CsvExport.h` in the core).
- The plot dialog is drawn by rocketplot and works as the simulation plot dialog does (see Plots): its mouse,
  its menu, its readout, its zoom buttons and Export Image. Each curve has a legend entry of its own, also two
  components of the same name: a click on an entry hides or shows its curve, and pointing at it brings the curve
  forward, where OpenRocket draws the curve three times as wide while the pointer is over its entry or after a
  click on it. As in OpenRocket, "Show events" does nothing there, and the plot keeps the component analysis
  dialog and the design window waiting (`plot/CAPlot.h`, `dialogs/componentanalysis/CAPlotDialog.h`).

## Simulation extensions

The Simulation options tab of a simulation's settings lists its extensions with OpenRocket's Configure, Help and
Delete, and adds them through "Add extension": OpenRocket's menu of the extensions (Air-start, CSV Save, Print
Simulation, the damping moment coefficient, Roll Control and Stop Simulation), with "Copy extension", which copies
an extension of any simulation of the design. Air-start, Roll Control and Stop Simulation have configuration
dialogs, which open when they are added too, as in OpenRocket. The OpenRocket bugs QtRocket fixes there are 136 to
141 and 170 (see Simulation extensions among the bugs above).

- The menu has no "Scripts" submenu ("Java listeners" and "JavaScript"), and a scripting or Java code extension has
  no Configure button, where OpenRocket's edits the script or the class name: QtRocket keeps and saves these
  extensions but never runs them (see the last section). As in OpenRocket, "Copy extension" lists and copies them
  too (`dialogs/simulation/SimulationExtensionMenu.h`, `SimulationExtensionList.h`).
- In the configuration dialogs, a number or a name still being typed is kept however the dialog closes. OpenRocket
  keeps it only when Close is clicked, which takes the focus from the field first: the window's close button loses
  it, and so does Escape in Roll Control's "Control FinSet Name:" (in a number field, Escape puts the field's value
  back, and the dialog stays open, in both programs). Enter in a number field or in "Control FinSet Name:" takes
  what was typed, and the dialog stays open; OpenRocket's Enter also presses Close, the default button: the dialog
  closes, keeping a number but losing a name typed there
  (`dialogs/extension/SimulationExtensionConfiguratorDialog.h`, `RollControlConfigurator.h`).
- Air-start's "Launch altitude:" goes up to 1,000,000 m and its "Launch velocity:" up to 10,000 m/s, the largest
  values a run takes (as for the simulation settings' fields, the user's decision U-M4-7). OpenRocket's have no
  maximum (`dialogs/extension/AirStartConfigurator.h`).
- As in OpenRocket, OK in the settings of several simulations at once gives each of the others copies of the first
  one's extensions, though the dialog shows the first one's alone. Those whose extensions change are then out of
  date (bug 136) (`dialogs/simulation/SimulationConfigDialog.h`).
- As in OpenRocket, Print Simulation and Stop Simulation write their reports to the standard output, and CSV Save
  its files (`simulation-001.csv`, ...) into the folder QtRocket was started from. CSV Save's lines end with a line
  feed on every platform; OpenRocket ends them with CR LF on Windows (`simulation/extension/example/CSVSave.h` in the
  core).

## Custom expressions

Tools > Custom expressions shows OpenRocket's Custom Expressions dialog for the window's design: its expressions in
the order they are calculated, each with Up, Down, Edit and Delete, and New expression and Import (the expressions
of another design). New and Edit open the Expression Builder, whose Insert Operator and Insert Variable open the
Operator Selector and the Variable Selector. The expressions are computed in every run, the design view's flight
estimate's too, and their quantities are offered in the plots and the CSV exports. The OpenRocket bugs QtRocket
fixes there are 142 to 156 (see Custom expressions among the bugs above).

- A design window has one Custom Expressions dialog: choosing the item again brings it to the front. OpenRocket
  opens another dialog at every choice (`main/CustomExpressionRequests.h`).
- The tool tip "Expressions will be calculated in the order shown." also shows over a row's labels; OpenRocket
  shows it only over the list's empty part. A name or a symbol too long for its row is cut off at its end, where
  OpenRocket ends it with "..." (`dialogs/customexpression/CustomExpressionPanel.h`).
- The Expression Builder's lights and its OK follow every key typed in any of its fields. OpenRocket's take the
  name, the symbol and the unit when their field loses the focus (`dialogs/customexpression/ExpressionBuilderDialog.h`).
- The Expression Builder refuses an expression that uses its own symbol. OpenRocket's accepts it for an
  expression the design already holds (`simulation/customexpression/CustomExpression.h` in the core).
- Escape closes the Expression Builder and the selectors, as Cancel does; OpenRocket's have no key for it.
- The Expression Builder opens centred over the Custom Expressions dialog, and the selectors over the builder;
  OpenRocket lets the platform place them (`dialogs/customexpression/ExpressionBuilderDialog.h`,
  `ExpressionSelectorDialog.h`).
- In the Operator Selector and the Variable Selector, a double click inserts only on a row; OpenRocket's inserts the
  selected row wherever the table is double-clicked. The columns start at OpenRocket's shares of the table's width,
  and a change of the width goes to the last column, where OpenRocket shares it among them all. The columns cannot
  be dragged into another order: OpenRocket's can, and its Insert then inserts the text of whatever column was
  dragged into the operator's or the symbol's place (a description, a name or a unit)
  (`dialogs/customexpression/ExpressionSelectorDialog.h`).
- Two index or range expressions whose texts OpenRocket names alike, such as "h[0:11]" and "h[01:1]" in one
  expression, each have their own value; OpenRocket gives both the value of the last one
  (`simulation/customexpression/CompiledCustomExpression.h` in the core).
- A range expression that needs more than 16,777,216 samples (a range over about 28 minutes of a flight at the
  time step of 0.1 ms) has no value. OpenRocket makes the samples while its memory lasts (`util/ArrayUtils.h` in
  the core).

## Monte Carlo analysis

The "Flight simulations" tab's Monte Carlo button and its table menu's "Monte Carlo analysis..." open OpenRocket's
Monte Carlo setup dialog for the one simulation selected: the number of dispersed runs, the master seed, and the
distribution and spread of each of the 13 uncertain inputs, which the simulation keeps (and its design file, as
OpenRocket writes them). "Run analysis" flies the nominal trajectory and the dispersed ones, and the results dialog
shows, for each landing body, its landing points on a chart with a summary of their dispersion and the table of the
runs ("Landing dispersion"), and for each flight branch its flight metrics in a table, with a histogram or a box
plot of each ("Flight metrics"). "Export plot..." saves the chart shown as a PNG image, "Export all runs as CSV..."
the runs as a CSV file, and "Plot cached analysis" shows the last analysis of the simulation with the settings
shown, without running it again, while nothing it flew with has changed. File > Print design info prints an analysis
as its Monte Carlo analysis report (see Print design info). The OpenRocket bugs QtRocket fixes there are 157 to 159
(see Monte Carlo among the bugs above).

- The random variations come from QtRocket's own random number generator, which gives the same numbers on Linux,
  macOS and Windows (the user's decision U-M7-2). A master seed therefore draws other samples than OpenRocket's, and
  so gives other landing points and metrics: the results are statistically alike. A seed draws the same samples on
  every platform and repeats an analysis exactly on the same platform; the flights themselves can differ slightly
  between platforms, as their arithmetic does in its last bits (`simulation/montecarlo/MonteCarloSampler.h` in the
  core).
- The trajectories fly on the threads that fly the simulations, which the runs of the other windows share, where
  OpenRocket's analysis makes threads of its own (as many: one per processor core); the settings have no thread
  count (`dialogs/simulation/LandingDispersionDialog.h`, `simulation/montecarlo/MonteCarloSettings.h` in the
  core).
- In the table of the input spreads, the columns start at OpenRocket's widths, the last one filling the table,
  where OpenRocket shares the table's width among them all. A spread that is not a number is dropped when its editor
  closes; OpenRocket keeps the editor open, with a red border (`dialogs/simulation/LandingDispersionDialog.h`).
- After the setup dialog or the results dialog opens, the first Right arrow in the table of the input spreads or in
  the flight metrics' table moves to the row's second cell, where OpenRocket's moves to its first; the other arrow
  keys and Enter move as in OpenRocket (`dialogs/simulation/MonteCarloTableView.h`).
- "Run analysis" refuses a simulation with an extension the analysis cannot run, with OpenRocket's message under
  "Monte Carlo analysis failed", before the progress shows; OpenRocket shows the progress first
  (`dialogs/simulation/LandingDispersionDialog.h`).
- When the atmosphere model refuses the launch conditions of one trajectory, that trajectory alone fails and the
  analysis goes on. OpenRocket's whole analysis fails (`simulation/montecarlo/MonteCarloAnalysis.h` in the core).
- When an internal error (of QtRocket or of an extension) stops the analysis, QtRocket shows its internal error
  dialog and returns to the setup. OpenRocket shows the error's text under "Monte Carlo analysis failed"
  (`dialogs/simulation/LandingDispersionDialog.h`).
- Cancel (and Escape or the window's close button while the analysis runs) shows "Cancelling after the
  current simulation step..." and closes the dialog once the trajectories that were flying have stopped. OpenRocket
  closes it at once, while its trajectories go on (`dialogs/simulation/LandingDispersionDialog.h`).
- In the results, the columns of "Trajectory outcomes" start at a default width and those of the flight metrics'
  table at their preferred widths, the last one filling each table, where OpenRocket shares a table's width among
  its columns; they can be resized and moved as in OpenRocket. The split between the flight metrics' table and
  their chart starts at Qt's sizes (`dialogs/simulation/LandingDispersionResultsDialog.h`,
  `MonteCarloMetricsPanel.h`).
- Choosing the landing body or the flight branch already shown does nothing. OpenRocket fits the landing chart
  again, or selects the table's first metric again (`dialogs/simulation/LandingDispersionResultsDialog.h`,
  `MonteCarloMetricsPanel.h`).
- The charts are drawn by rocketplot (see Plots): they follow the light or dark theme with rocketplot's fonts,
  background, grid and legend frame, without a border, where OpenRocket's have their own Monte Carlo background
  and grid colours. The points, ellipses, bars, boxes and lines keep OpenRocket's Monte Carlo colours in both themes
  (`plot/LandingDispersionPlot.h`, `plot/MonteCarloMetricPlot.h`).
- The landing chart pans with a drag, and its Zoom in, Fit all landings and Zoom out buttons work, as in
  OpenRocket; resizing the window keeps its scale, as in OpenRocket. The mouse wheel zooms about the pointer, by
  about 19 % a notch, where OpenRocket zooms about the middle of the view by 15 %; a drag over an axis pans along
  that axis alone, where OpenRocket's gestures act only over the data; a trackpad scrolls the chart (with Ctrl, or
  a pinch, it zooms); a double click fits all landings; the back and forward mouse buttons step through the views.
  A click on a legend entry hides or shows its points, and pointing at it brings them forward, where OpenRocket
  enlarges the points, or widens the ellipse, of the entry under the pointer. A crosshair with axis tags follows
  the nearest point, with its tool tip; OpenRocket shows the tool tip alone (`plot/LandingDispersionPlot.h`,
  `plot/PlotInputBindings.h`).
- The flight metrics' charts cannot be zoomed or panned and have no menu, as in OpenRocket. Their legend sits
  inside the top right corner of the plot, as in OpenRocket, but at rocketplot's margin from it. The box plot's
  whiskers are as thick as the box's outline; OpenRocket's are thinner. Over a bar or the box, a crosshair with
  axis tags marks the nearest bar or value of the box, and the tool tip shows, but none at the whiskers' ends;
  OpenRocket shows the tool tip alone, over a bar or the box (`plot/MonteCarloMetricPlot.h`).
- A metric whose values are too large to show in the chosen unit (beyond about 10^305, which no flight gives) gets
  the "No flight metric available" chart, where OpenRocket fails to draw (`plot/MonteCarloMetricPlotModel.h` in
  the core).
- When "Export plot..." cannot write the image, its message names the file but not the system's reason, and when
  "Export all runs as CSV..." cannot write the file, its message gives QtRocket's reason; OpenRocket's give the
  system's (`dialogs/simulation/LandingDispersionResultsDialog.h`).
- The lines of "Export all runs as CSV..." end with a line feed on every platform; OpenRocket ends them with
  CR LF on Windows (`file/LandingDispersionCsvExport.h` in the core).

## Rocket optimization

Tools > Rocket optimization shows OpenRocket's Rocket optimization dialog for the window's design, over a copy of
it: the parameters to optimize, chosen from the components' values with their ranges, the simulation, the value to
optimize with its goal (maximize, minimize or seek a value) and the stability limits; the run, started and
stopped with one button, which changes the copy step by step; then Plot path, Save path, Apply optimization (the
copy's values given to the design, in one undo step) and Reset. The OpenRocket bugs QtRocket fixes there are 160
to 169 and 172 (see Rocket optimization among the bugs above), and Apply optimization keeps the motor mounts'
default ignitions (bug 6: see Motors, flight configurations and component presets among the bugs above).

- The dialog opens centred over the design window, sized to its contents (at most the screen); OpenRocket places
  it near the top of the screen. The "No simulations" message opens over the design window, where OpenRocket's
  is centred on the screen (`dialogs/optimization/GeneralOptimizationDialog.h`).
- The "Optimization Parameters" rows of "Available parameters:" have no tool tip. OpenRocket's can show the tool
  tip of the row drawn before them (`dialogs/optimization/SimulationModifierTreeModel.h`).
- The Minimum and Maximum of "Parameters to optimize:" are edited in a spin box of the parameter's unit, whose
  arrows step by that unit's steps; OpenRocket's spinner steps as a plain number
  (`dialogs/optimization/ParameterSelectionTableModel.h`).
- The stability, as the value to optimize, is computed at the "Default Mach Number for C.P. Estimate:"
  (Preferences, Design) of when the dialog opened or was last Reset, and the stability limits at that of Start.
  OpenRocket reads the preference at every evaluation (`dialogs/optimization/GeneralOptimizationDialog.h`).
- With a flight goal (the apogee, the velocity and the others), the flights of each step fly at the same time on
  the threads that fly the simulations; OpenRocket flies them one after another. The path and the results are
  OpenRocket's, and the count of evaluations is the same as if the flights flew one after another, whatever order
  they end in (see The count of evaluations among the Rocket optimization bugs above)
  (`dialogs/optimization/OptimizationWorker.h`).
- A flight that fails ends the run with "The optimization failed to run:" and the simulation's own message (one
  that fails in a calculation gives its point no value instead, as in OpenRocket). OpenRocket's message also
  names the Java exception, and a flight whose numbers become NaN makes its dialog end as if the run had finished
  and show its bug report dialog (`optimization/SimulationBasedParameter.h` in the core).
- An internal error in a flight stops the run, and QtRocket's internal error dialog shows once the run has
  stopped. OpenRocket's dialog ends as if the run had finished, and its bug report dialog shows
  (`dialogs/optimization/OptimizationWorker.h`).
- When a stopped optimization ends only after a new one was started, what it hands over at its end stays out of
  the new run. OpenRocket adds it to the new run's evaluations, path and counts, and then loses track of the new
  run, which Stop no longer reaches (`dialogs/optimization/GeneralOptimizationDialog.h`).
- Save path asks for its CSV options, "Include header line" among them, after the file is chosen, as the export
  of the simulation table does (see The "Flight simulations" tab), in a window titled as the file dialog ("Save
  As"). OpenRocket shows them beside the files in its file dialog, titled "Save". As in OpenRocket, the file's
  numbers keep at most three decimals, in exponential notation below 0.001 and from 10,000 on, whatever the
  decimal places and the notation chosen (`dialogs/optimization/GeneralOptimizationDialog.h`,
  `dialogs/simulation/CsvOptionsDialog.h`).
- Plot path's plot is drawn by rocketplot and works as the two plot dialogs of Plots do: its mouse, its menu and
  its readout. It follows the light or dark theme: its limit lines, the domain's rectangle and the evaluations
  outside the domain are black on a light plot and light on a dark one, where OpenRocket's chart is always white
  with black lines. The help text under it is QtRocket's own, as the gestures are rocketplot's: a drag zooms, also
  up and to the left, where OpenRocket's restores the view, and a double click resets the view. A click on a
  legend entry hides or shows its series, and the "Optimum" label's arrow runs from the label to the point. As in
  OpenRocket, the plot is modal to the whole application; it opens centred over the optimization dialog the first
  time (`dialogs/optimization/OptimizationPlotDialog.h`, `plot/OptimizationPlot.h`).
- As in OpenRocket: the search of one parameter starts at the ends of its range, whatever its current value
  (`optimization/GoldenSectionSearchOptimizer.h` in the core); the search of several parameters cannot move along
  the edge of their ranges, so that an optimum in a corner can be out of its reach
  (`optimization/MultidirectionalSearchOptimizer.h`); a position's range goes from 0 to the length of the
  component's parent, as if the component were placed from the top of its parent, so that the current value of one
  placed otherwise can lie outside it (`optimization/DefaultSimulationModifierService.h`); and optimizing a
  recovery device's deployment altitude first sets its deployment to "Apogee", where the altitude plays no part
  (`optimization/FlightConfigurationModifier.h`).

## Preferences

- The preferences are kept in an INI file of QtRocket's own (`~/.config/QtRocket/QtRocket.ini` on Linux and
  macOS, `%APPDATA%\QtRocket\QtRocket.ini` on Windows), with window positions and maximized states in its own
  form. OpenRocket's preferences are not read or imported.
- The dialog has OpenRocket's nine pages in its order, General, UI, Design, Simulation, Warnings, Launch, Units,
  Materials and Graphics. General has the user's thrust curves and component presets, "Open last design file on
  startup", "Show warning when saving in RockSim format", the confirmation for discarding preferences,
  "Automatically open the Parts Library dialog" and "Reset all preferences". Left out: the language selector, the
  update checks, the import and export of preferences, and the RASAero warning.
- "Add" beside the user's thrust curves or component presets first asks in a menu, "File..." or "Directory...",
  then shows the platform's dialog for a file or for a directory (the user's decision U-M3-6c). OpenRocket's
  dialog shows files and directories at once. The filters are OpenRocket's, followed by their patterns where
  OpenRocket's text holds more than patterns (`dialogs/GeneralPreferencesPanel.h`).
- While a list is unset it shows QtRocket's own directory (see Start-up), which "Reset" puts back. The page
  makes no directory: the start does. A change takes effect at the next start, as the page says.
- A list of the user's files longer than 8192 characters is stored. OpenRocket refuses it with an error.
- Apply, OK and Cancel refresh every design window. OpenRocket refreshes only the window the dialog came from.
- "Reset all preferences" keeps the dialog open with new pages.
- After "Reset all preferences", the Launch page shows the default wind. OpenRocket's shows the wind from
  before the reset until it is started again (`simulation/LaunchPreferences.h` in the core).
- After "Reset to default" on the Simulation page, the tool tips of its combo boxes and the "Gravity value" row
  follow the values restored (the row hidden for WGS). OpenRocket's keep what they showed before the reset, so
  that its "Gravity value" stays shown beside WGS (`dialogs/SimulationPreferencesPanel.h`).
- The UI page has "UI Theme:", "UI Scale:" and "Font Size:" (the user's decision U-M5-4): OpenRocket's "Font
  Style:" and "Character Spacing:" are left out, and the preview shows the platform's font in the size chosen,
  where OpenRocket's shows its own Inter font in the style and spacing chosen too
  (`dialogs/UIPreferencesPanel.h`).
- The themes are "Auto (detect)", the default, "Dark" and "Light" (the user's decisions U-M5-2 and U-M5-3).
  OpenRocket's are "Auto (detect)", "Dark", "Dark, high-contrast" and "Light (default)". "Auto (detect)" is the
  platform's own look and scheme (see Windows, menus and keys); OpenRocket's asks the system when it is applied, at
  start or when chosen, and then shows "Light (default)", or "Dark, high-contrast" for a dark system. "Light" and
  "Dark" ask the platform for that scheme and keep its style when it follows; where it does not, QtRocket shows
  Qt's Fusion style, with Fusion's light colours or dark ones taken from FlatLaf Dark. OpenRocket's are its FlatLaf
  Light and FlatLaf Darcula looks. A theme chosen applies at once, as in OpenRocket (`app/ApplicationTheme.h`).
- "UI Scale:" and "Font Size:" take effect at the next start, as the page's notice says, which names QtRocket.
  The scale is Qt's own (`QT_SCALE_FACTOR`, multiplied with a factor the environment sets already), which
  scales the text with everything else, so the font size is not multiplied by it: the preview shows the font
  size alone, and a change of the scale leaves it as it is (the notice still comes). OpenRocket multiplies its
  font size by the scale, in its preview too. When no size is stored, "Font Size:" shows the size of the
  platform's font, where OpenRocket shows its own font's, 14; its tooltip says "(default = 13)" in both
  (`settings/UiPreferences.h`, `dialogs/UIPreferencesPanel.h`).
- On the Materials page, an edit of a design's own material also reaches a component that holds an equal
  material that is not the design's (a built-in material of the same name and values), and leaves the
  components on the clipboard as they were. OpenRocket's edit reaches the components on the clipboard too
  (`document/OpenRocketDocument.h` in the core).
- The Materials page's Material column takes the width the other columns leave, which fit their contents.
  OpenRocket's columns share the table's width and can be resized by hand (`dialogs/MaterialEditPanel.h`).
- The Graphics page has OpenRocket's two groups, "Graphics Editor" and "3D Graphics". Its "Use Default Editor" is
  offered on every platform (see The Appearance tab and decals). The "3D drag sensitivity:" spinner's arrows are
  disabled where a step would pass a bound, 0.05 or 5 (from the default 1, the up arrow at 5 and the down arrow at
  0.1; OpenRocket's stay enabled and do nothing there), and it is edited as the number fields are (see
  Configuration dialogs and fields): Enter keeps the focus, PageUp and PageDown step ten times, and the mouse wheel
  steps it only while it has the focus (`dialogs/GraphicsPreferencesPanel.h`, `widgets/NumberSpinBox.h`).

## About and License

- About, titled "QtRocket" and its version, shows QtRocket's name, version and copyright, then credits that
  begin "QtRocket is a C++ re-implementation of OpenRocket, Copyright 2007-2026 Sampo Niskanen and others" and
  list OpenRocket's developers, the libraries QtRocket uses, its icons and its databases (the user's decision
  U-M5-8). OpenRocket's translators, its contributors' and sponsors' lines and its own libraries are not shown,
  nor is OpenRocket's web address below the copyright line. Below the credit to OpenRocket stands instead that
  QtRocket is not code-signed, so that Windows and macOS ask before a new version starts for the first time, and the
  page to get QtRocket from. Qt's line names the version of the Qt that runs, its copyright and its licence, the GNU
  LGPL version 3. The component database is credited with the address `NOTICE` gives it,
  https://github.com/openrocket/openrocket-database, where OpenRocket's About links dbcook's
  (`dialogs/AboutDialog.h`).
- License, titled "QtRocket license", shows word for word six files QtRocket ships: `NOTICE` (QtRocket's copyright
  and licence, OpenRocket's, and the notices of the libraries, icons, fonts and data QtRocket contains), `LICENSE`
  (the GNU GPL version 3), `packaging/licenses/LGPL-3.0.txt` (the GNU LGPL version 3, under which QtRocket uses Qt),
  the component database's `LICENSE` (the Apache License 2.0), the DejaVu fonts' licence
  (`data/fonts/dejavu/LICENSE`) and `packaging/licenses/QT-THIRD-PARTY-NOTICES.txt` (the software of other authors
  inside Qt). OpenRocket's states its licences in its own words, with links to the texts, and has
  sections for commonmark-java, LWJGL and lwjgl3-awt, which QtRocket does not use (the user's decision U-M5-7;
  `dialogs/LicenseDialog.h`).
- In both, a web address is text to select and copy (with the mouse, or Ctrl+A and Ctrl+C): a click opens
  nothing. OpenRocket opens its links in a browser (U-M5-7).
- The credits open 250 pixels high, and the licence texts 700 by 250 pixels, OpenRocket's sizes, but neither
  gets smaller when the dialog does; OpenRocket's do.

## Bug report

- Help > Bug report and "Bug report..." after an internal error show the text of a report, every line of which can be
  edited. QtRocket adds "Copy to clipboard" and "Save..." (a text file); in OpenRocket the user selects the text.
  QtRocket sends nothing by itself.
- The address of the issues page is text to select and copy, no link, and there is no e-mail address.
- When what was written is neither saved nor still on the clipboard, closing the window asks first. OpenRocket closes
  at once, and it is lost.
- A file dropped on the report or pasted into it leaves its name, not its path (`dialogs/BugReportEdit.h`).
- The report holds a short, fixed list of facts about the program and the computer, the internal error and up to ten
  earlier ones of the session, with how often each occurred. OpenRocket's holds every Java property and its log. None
  of the facts gives the login name or the path of the program or of the user's files. In an error message the home
  directory is written "~" and the temporary directory "<temporary directory>", but a message may still name a file or
  another directory: read the report before you post it (`dialogs/BugReportDialog.h`, `util/BugReportText.h`,
  `util/SystemInformation.h`, `util/PersonalPaths.h`).

## Start-up and errors

- The splash screen is QtRocket's own picture, with the version and the copyright. It stays for three seconds at least,
  while the program loads behind it; a click or a key ends it at once, closing it or Ctrl+Q (Cmd+Q) quits. It goes when
  the first window, or a message of the start, is on the screen. OpenRocket's goes as soon as its first window shows
  (`app/StartupSplash.h`).
- There is no welcome dialog or update check.
- The motor database, the component presets and the user's thrust curves and presets are read before the first
  window opens, in a fraction of a second. OpenRocket reads them in the background and shows "Loading motors"
  when a motor is wanted before they are read (`app/ApplicationContext.h`).
- The user's own files are in QtRocket's data directory: `~/.local/share/QtRocket` on Linux,
  `~/Library/Application Support/QtRocket` on macOS, `%LOCALAPPDATA%\QtRocket` on Windows (the user's decision
  U-M3-3), with the folders `ThrustCurves` and `Components`, made at start while their lists are unset.
  OpenRocket's are in `~/.openrocket`, `~/Library/Application Support/OpenRocket` or `%APPDATA%\OpenRocket`
  (`app/DataPaths.h`).
- The user's files that cannot be imported are listed together in one message after the first window opens,
  with OpenRocket's texts: "Error upon thrust curve import", "Error upon component preset import", or both
  titles; the message scrolls when the files are many. OpenRocket shows a warning for each file, always on top,
  while its window opens. Both name only the files that were refused. For a preset file, QtRocket's message
  adds the reason after OpenRocket's `Unable to parse component preset file: <name>`. The other problems (a
  listed file that is missing, say) OpenRocket writes to its log, which QtRocket does not have
  (`main/WidgetUserPrompts.h`).
- If the motor database QtRocket ships cannot be read, a warning says so after the first window opens, and the
  user's thrust curves are not read either. OpenRocket stops the same way, with an internal error.
- The internal error dialog has QtRocket's texts, the whole message and the buttons Continue, "Bug report..." and
  Quit QtRocket. The bug report opens over the dialog, which stays open for the other two; OpenRocket's dialog closes
  for the report. An error that occurs while the report is open goes into the next report and shows no second dialog
  (`dialogs/InternalErrorDialog.h`).
- On macOS, a new design opens whenever the application becomes active without a window, also through
  Cmd-Tab. OpenRocket does so only when the Dock icon is clicked.

## Expressions in number fields

- The minus sign is `-` in every language. OpenRocket also reads the locale's minus sign, such as U+2212 in
  Swedish.
- An expression longer than 1000 bytes, or with more than 100 brackets open at once, is refused.

(`util/ExpressionParser.h` in the core.)

## Not in QtRocket

Not planned for QtRocket: RASAero import and export, Wavefront OBJ export, Photo Studio (with the motors' flames
and smoke, the motion blur and the photo backgrounds, which only it shows; the user's decision U-M6-1), the 3D
views' image export with the keys E and Shift+E (U-M6-2; see The design view's 3D views), guided tours, the
online documentation (Help > Documentation), translations (the language selector), the UI page's "Font Style:"
and "Character Spacing:", the debug log, update checks, the motor search, download and database update of
thrustcurve.org, the component preset editor, the "banana for scale", and the scripting and Java code
extensions, with their configuration dialogs and the "Add extension" menu's "Scripts" submenu (see Simulation
extensions): a design's scripts are kept and saved but never run, and one that is enabled and holds code is
disabled, with a warning, when the design is opened (`simulation/extension/impl/ScriptingExtension.h` in the
core); a Java listener's class is never loaded, so a simulation whose Java code extension names a class (every
listener of an old design becomes one) fails with "Could not find class ..."
(`simulation/extension/impl/JavaCode.h` in the core).
