# The analysis tools in the reference of the GUI

The analysis tools of Milestone 7 on the design of the design view scenario, in OpenRocket's GUI with
its own dialogs: the reference of QtRocket's GUI exit test of Milestone 7 (`AnalysisToolsExitGolden`,
plan section 14.6 "Interop", the user's decision U-M7-7), which does the same in QtRocket's GUI.

- `scenario.json`: the scenario (schema version 6), written by hand; both GUIs are driven by it.
  It opens `tests/data/goldens/gui/design-view-3d/rocket.ork` (OpenRocket's save of the design view
  scenario: the design of the Design tab scenario with its decal images `decals/small.png` and
  `decals/pattern.gif`, five simulations without extensions or Monte Carlo settings, no custom
  expression, and the eleven 3D document preferences of View settings, the level of detail an
  integer, which OpenRocket's File > Open drops: bug 126, the tool's fix) and then, in its 30 steps:
  - Tools > Custom expressions (step 1); New expression, its Expression Builder typed in full ("Exit
    kinetic energy", `qtrEk`, J, `.5*m*Vt^2`); New expression with Insert Variable (the Variable
    Selector's row `h`), Insert Operator (the Operator Selector's row `*`) and a typed `2` ("Exit
    doubled altitude", `qtrTwiceH`, m: ` h  * 2`, the selectors' texts padded with a space on each
    side); New expression with Insert Operator `abs()` and `Vz` typed between its brackets ("Exit
    vertical speed", `qtrSpeed`, m/s); Edit of the second row, renamed "Exit tripled altitude" with
    its whole expression typed over (`3*h`); an Edit and a New expression cancelled (nothing of them
    kept); Up of the third row, Down of the first, Delete of the second, and Close (steps 2 to 11);
    the first change of the expressions makes the saved design modified (bug 151, the tool's fix);
  - the Flight simulations tab (step 12); Edit of "Simulation 1 - wind levels" with, on its
    Simulation options tab, "Add extension" > Launch conditions > Air-start (its configurator: 250 m,
    30 m/s) and > Control Enhancements > Roll Control (its fin set name "Freeform Fin Set" typed
    first, then a start time of 1.5 s), OK and the run cancelled (step 13); "Simulation 2" selected
    and edited: Simulation Conditions > Stop Simulation (a stop time of 20 and a report rate of 100)
    and Copy extension > "Simulation 1 - wind levels" > "Air-start (250 m, 30 m/s)" (its
    configurator closed as it opened) (steps 14 and 15); its Stop Simulation configured again (a
    stop step of 4000) and the copied Air-start deleted (step 16); each edit of the extensions is a
    change of the simulation (bug 136, the tool's fix);
  - "Simulation 4 - new" selected (the first of the two of that name, without extensions) and its
    Monte Carlo button: 100 runs, the seed 20261222 typed over the random one the dialog shows, a
    log-normal axial drag of 15 %, a wind speed spread of 2 m/s and the deployment delay's spread set
    to zero (which leaves it out of the settings), Close without a run (steps 17 and 18); the Monte
    Carlo button again: the dialog opens with the settings (the seed too), 250 runs and a uniform
    wind direction, Close (step 19);
  - the Design tab (step 20) and Tools > Component analysis: Worst turned off, the wind direction
    45°, the angle of attack 5°, the Mach number 0.8 and the roll rate 60°/s typed, Close; the design
    view keeps the conditions and turns its figure to the wind direction (step 21);
  - Tools > Rocket optimization (step 22) over a working copy of the modified design; the nose
    cone's and the body tube's lengths chosen, their ranges 8 to 20 cm and 30 to 45 cm, the
    stability in calibers sought at 2.5 cal, at least 1 cal (as the dialog opens) and at most 4 cal
    (step 23); Start optimization, run to its end: a multidirectional search of 9 steps to 2.5 cal,
    the nose cone 18.48 cm and the body tube 38.46 cm long (step 24); Apply optimization, which
    gives the design those lengths under the undo item "Apply optimization" and keeps the inner
    tube's default ignition "Launch + 1 s" (bug 6, the tool's fix) (step 25); Close (step 26);
  - Save as, file `rocket` (steps 27 to 29): the save holds the two custom expressions, the
    extensions of two simulations with their configurations, the Monte Carlo settings of one, the
    optimized lengths, and the eleven 3D document preferences (the level of detail with
    `type="integer"`, which OpenRocket's own reload drops: bug 126, the tool's fix in the load).
- `decals/small.png`, `decals/pattern.gif`: the decal images the design holds, copies of the
  design-view-3d scenario's `decals/` (byte for byte `tests/data/decals/small.png` and
  `pattern.gif`), placed by hand: the save holds them as entries of those names, and the plain
  `rocket.ork` below reads them next to itself, in OpenRocket's loader as in QtRocket's.
- `rocket.ork`: the design OpenRocket's Save as wrote at the end of the scenario (the document of the
  archive, as plain XML; the archive also held the two decal images and the thrust curves of its two
  motors, which `state.json` lists with their SHA-256; no preview image: the tool's Save as writes
  none).
- `state.json`: what OpenRocket's GUI had after every step (the record of version 4, and in every
  record the custom expressions, every simulation's extensions and Monte Carlo settings as the saver
  writes them, the design view's conditions of the CP and its figure's rotation, the custom
  expressions dialog and the Rocket optimization dialog while they are open; the questions of the
  Expression Builder, its selectors, the configurators, the settings dialog's extensions, the Monte
  Carlo setup dialog and the component analysis dialog; the fixes the tool made) and `rocket.ork` as
  OpenRocket loads it, with its 3D document preferences.

`rocket.ork` and `state.json` are written by `tools/openrocket-gui-reference/generate.sh`, which runs
OpenRocket's real window of version 4 (its design view without the live 3D view), its custom
expressions dialog with the Expression Builder and the selectors, its simulation settings dialog with
the extensions' menu and configurators, its Monte Carlo setup dialog, its component analysis dialog and
its Rocket optimization dialog (whose run is OpenRocket's own, on its threads) on the scenario on a
virtual display, with OpenRocket 5f164fd0e (the commit of `tests/data/goldens/manifest.json`) and its
preset submodule at 1512874 on JDK 17, after a start-up with the bundled motors and component presets;
the tool's README describes the steps, how they run, and the format of `state.json`. Edit
`scenario.json` by hand and regenerate the other two (`generate.sh analysis-tools`, about half a
minute); edit those through the generator only. The input is the design-view-3d reference: a change of
that scenario (or of the ones before it) needs a regeneration of this one too. A change of the
optimizer's case (its design, modifiers, ranges, goal or limits) needs the near-tie check the tool's
README describes ("Determinism"): the case of this scenario is checked with OpenRocket's optimizer
replayed decision by decision as `tools/openrocket-analysis`' optimizer family checks its cases, by
`tools/openrocket-gui-reference/near-ties/check.sh` on its case file `near-ties/analysis-tools.json`
(the step 23's edits, which the script checks against `scenario.json`, in the probe's form), whose
output `near-ties/analysis-tools.txt` holds the result (9 steps, 27 lazy evaluations, the optimum; the
smallest margin of a decision 1.8e-4, at step 8 of 9, of a stability limit 0.25, against the family's
limit of 1e-7): change the case file with the scenario's case and run the script again (it fails on a
near tie; `--check` compares its output with the committed one).

`tests/core/goldens/analysis_tools_reference_golden_tests.cpp` (suite `AnalysisToolsReferenceGolden`,
label `golden`) checks that `state.json` is the record of the committed scenario and input, that the
reference comes from the OpenRocket of the other goldens, that the scenario covers plan 14.6's list
(each item named) and that the reader refuses what it leaves out, that every step of the analysis tools
changes what it is for (the custom expressions as the builder's answer left them, a cancelled builder
nothing, the selected simulation's extensions or Monte Carlo settings, the design view's conditions,
the optimization dialog, the design by Apply optimization) and none changes what it is not for, that
every question belongs to its step and shows what its answer typed (a number typed in a unit in SI
units as QtRocket's units convert it), that the Monte Carlo settings are those of the dialog as it
closed, that the optimization seeks a stability (no flight goal), that QtRocket loads the input and
`rocket.ork` without warnings into OpenRocket's state (the custom expressions, the extensions with
their configurations' texts, the Monte Carlo settings, the optimized lengths, the eleven 3D document
preferences), and that the records of the tool's fixes are those `kGuiAnalysisToolsToolFixes` of
`GoldenGuiReference.h` lists; `GoldenGuiReference.h` reads the files.

The interop check of the milestone's exit (plan section 14.6 "Interop"; `tools/openrocket-goldens/interop.sh`,
its README's "Interop check") has OpenRocket read QtRocket's save of the scenario (the input
`gui-analysis-tools`, written as `gui-analysis-tools.zip-nodata.ork` by the DISABLED_ test
`AnalysisToolsInteropSave` of `tests/gui/exit/analysis_tools_exit_tests.cpp`, run by hand) and compares it
with this `rocket.ork`, which OpenRocket loads with the decal images beside it: no load warning, the same
custom expressions, simulation extensions with their configurations and Monte Carlo settings, the same
re-save (the optimized lengths among its lines), dumps, decal bytes, document materials and document
preferences, the same `<pref>` lines (the level of detail among them, which OpenRocket's load of either file
drops: bug 126), the same archive entries but for QtRocket's preview image.

What the save and the reload change: nothing (`kGuiAnalysisToolsReloadChanges` of
`GoldenGuiReference.h`): the input is the design-view-3d reference, and the lengths Apply optimization
gives are saved and loaded as they are (the inner tube's default ignition too, with the fix of bug 6).

Where QtRocket fixes an OpenRocket bug the scenario reaches (plan section 14.4, and Milestone 3's bug
6), the record is OpenRocket's with the fix made by the tool (its member `toolFixes`;
`kGuiAnalysisToolsToolFixes` of `GoldenGuiReference.h` lists them), or the scenario avoids the bug, as
the tool's README lists:

- Bug 126: File > Open of the input (step 0) and the load of the save keep the level of detail
  (`RocketPanel.3DRenderQuality`, saved with `type="integer"`), as QtRocket's loader does; OpenRocket's
  loader drops every document preference of the types integer and double. The open step's record and
  `state.json`'s `loaded` name it.
- Bug 151: the first change of the custom expressions (step 2) makes the saved design modified, as
  QtRocket's `OpenRocketDocument::setCustomExpressions()` does; OpenRocket's dialog changes the list
  and tells nobody. Step 2's record names it (the later records keep the design modified).
- Bug 136: each edit of the extensions (two in each of steps 13, 15 and 16) tells the simulation of
  its change, as QtRocket's `Simulation::notifyExtensionsChanged()` does (the settings dialog's title
  gets its "* ", the design becomes modified); OpenRocket's panel tells nobody.
- Bug 6: Apply optimization (step 25) keeps the motor mounts' default ignitions, as QtRocket's copies
  of a rocket keep them; OpenRocket's moves the components of a copy of the working copy's rocket into
  the design, and its copy gives every mount a new default ignition (the inner tube's "Launch + 1 s"
  would become "Automatic", and the Motors & Configuration tab would show its configuration without
  a motor as "Default (Automatic)").
- Bugs avoided: no undo or redo after an edit of the extensions (137); no run (138, 141, 142, 143,
  152, 156, 157 to 159); no slider moved and Roll Control's Max Fin Angle left alone (139, 140); the
  names and symbols are plain ASCII names no flight data type of the design has, without `&`, `<` and
  `>` (144 to 147, 153); every expression whose last edit is an insertion ends with a typed character
  (148); no dialog is closed by its window's close button (149); the cancelled Edit leaves the
  expressions as they were (150, checked by the tool); no Import (154); the selectors are answered with
  a row selected (155); the opened design stores no extension (170); the component analysis has no
  plot, export, sweep, component chooser or stage selection and is closed with its own Close (127 to
  135, 171); the optimization is waited for to its end and never stopped (160, 161), opened while the
  design is modified (162: OpenRocket's `copy()` can mark it modified), on lengths that are never
  clamped and change no other value (163), with no limit or range changed after the run (164), no
  Reset and no Plot path (165, 166, 169, 172), no negative current value (167) and no tool tip
  recorded (168).

What the scenario leaves out, and why (no step of version 6 does it; the reader refuses the steps that
would, as the tool does, and `AnalysisToolsReferenceGolden`'s `kAnalysisLeftOut` names them):

- A Monte Carlo analysis (Run, its progress, its results dialog, "Plot cached analysis") and the
  dialog's "New seed", "Reset to default" and "All fixed": QtRocket draws other samples than
  OpenRocket's for a seed (the user's U-M7-2), and the trajectories at the default time step are not
  reproducible across the programs; the core's `MonteCarloGolden` replays OpenRocket's samples, and
  `MonteCarloExitGolden` checks QtRocket's dialogs.
- An optimization with a flight goal (the apogee, say): its flights are not reproducible across the
  programs (run 4's `OptimizerFlightGoalGolden` compares one at the stable time step); the optimizer's
  Stop, Reset, Plot path and Save path (run 4's `OptimizerExitGolden` and `OptimizerSavePathGolden`
  cover Plot path and Save path).
- The component analysis' tables (aerodynamic values, compared within their tolerances by the core's
  component analysis goldens and `ComponentAnalysisExitGolden`, at a wind direction that is last-bit
  noise while Worst is on), its Plot / Export tab, its component chooser and its stage and
  configuration boxes.
- Import of custom expressions from a design (bug 154; `CustomExpressionsExitGolden` covers it).
