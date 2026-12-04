# The Design tab's reference of the GUI

The Design tab's dialogs of Milestone 5 on the design of the simulations scenario, in OpenRocket's
GUI: the reference of QtRocket's GUI exit test of Milestone 5 (`DesignTabExitGolden`, plan section
12.6 E3), which does the same in QtRocket's GUI. The plan calls the scenario `design-tab`; its
directory is `design-tab-edits`, as `tests/data/goldens/gui/design-tab/` is the design-tab gui-pins
family's (the checklist's inventory).

- `scenario.json`: the scenario (schema version 4), written by hand; both GUIs are driven by it.
  It opens `tests/data/goldens/gui/simulations/rocket.ork` (OpenRocket's save of the simulations
  scenario: three configurations, five simulations without flight data, no decal image and no
  custom material) and then, in its 59 steps:
  - the body tube's configuration dialog, on its Appearance tab: "Use default style" off, the 2D
    colour 200,30,30 through the colour chooser, the line style Dashed, "Save as default style"
    (the body tube class's stored default style; the component's own colour and style go); "Use
    default appearance" of the outside off (OpenRocket's empty appearance: paint 187,187,187, shine
    30 %), the paint 40,90,200 through the colour chooser, shine 60 %, opacity 80 %, the texture
    `tests/data/decals/small.png` through Select file (the decal image `decals/small.png`), its
    scale X 2 (the decal's scale 0.5), offset U 0.25, rotation 30°, edge mode Mirror and "Opacity
    affects texture"; a separate inside appearance, its "Use default appearance" off and its paint
    250,220,0; the edges with the inside's appearance; OK;
  - Edit > Preferences on its Materials tab: New "Test foam" (bulk, 0.05 g/cm³, 0.01 GPa, Foams),
    its row selected and edited (0.06 g/cm³), New "Temporary cloth" (surface, 20 g/m²), its row
    selected and deleted, OK (the record shows the edited "Test foam" and no "Temporary cloth");
    Edit > Preferences again: Revert all answered Yes (every user material removed), OK. The page
    acts while the design is modified and nothing can be redone (bug 85) and before a component
    uses a user material (bug 81);
  - the nose cone's dialog: "Use default style" off and on again while the colour is the default
    one (bug 56), "Use default appearance" off, the texture `tests/data/decals/pattern.gif`
    (`decals/pattern.gif`, another base name: bug 66), the material combo's "Add custom material"
    "Nose cone resin" (1.15 g/cm³, 2 GPa, Plastics) for the document only; OK;
  - the fore centering ring selected, Edit > Select > Components of same color: the ring, the fin
    set, the aft ring, the parachute, the shock cord, the altimeter and the drogue (the same default
    paint);
  - the altimeter and the launch lug selected, Edit > Scale by 150 % with "Scale component offsets"
    ticked ("Update explicit mass values" is on as the dialog opens); the sustainer selected, a scale
    by 200 % cancelled, then the rocket scaled from 4.1 cm to 5 cm;
  - the freeform fin set's dialog: Point Actions > Scale Fin by 80 %; OK;
  - the launch lug's dialog: "Use default appearance" off, the body tube's image `decals/small.png`
    chosen in the texture box, "Add custom material" "Lug plastic" (0.9 g/cm³, 1 GPa) added to the
    database too; OK;
  - View settings: the 2D background 230,240,255 and Save as Default (its question Yes, its message
    OK), OK; View settings again: the text colour 20,20,120, Cancel;
  - File > Save decal images...: `decals/small.png` alone, saved as `pattern.gif` in the export
    directory, and `decals/pattern.gif` alone, saved as `small.png` (each file holds the other
    image); then both images into that directory, where both files exist: OverwritePrompter's
    question for `pattern.gif`, the first, answered Overwrite all, and `small.png` overwritten
    without a question (each file holds its own image again);
  - Undo (the launch lug's edits) and Redo;
  - Save as, file `rocket`.
- `decals/small.png`, `decals/pattern.gif`: the decal images of the save, copies of
  `tests/data/decals/small.png` and `pattern.gif` (the files the textures choose), placed by hand.
  OpenRocket names an image chosen from a file `decals/<file name>`, the save holds it as an entry of
  that name, and the plain `rocket.ork` below reads it next to itself, in OpenRocket's loader as in
  QtRocket's.
- `rocket.ork`: the design OpenRocket's Save as wrote at the end of the scenario (the document of the
  archive, as plain XML; the archive also held the two decal images and the thrust curves of its two
  motors, which `state.json` lists with their SHA-256; no preview image: the tool's Save as writes
  none).
- `state.json`: what OpenRocket's GUI had after every step (the record of version 3: the Undo and
  Redo actions, the selection, the open dialog, the window's tab, the questions asked, the Motors &
  Configuration and Flight simulations tabs, the simulations; and in every record the component tree,
  the document's materials and the user materials, the stored default styles, the 2D display
  settings of the document and the application's defaults, the state of Save decal images... and the
  files of the export directory; the questions of the Design tab with what their answers left, the
  fixes the tool made) and `rocket.ork` as OpenRocket loads it.

`rocket.ork` and `state.json` are written by `tools/openrocket-gui-reference/generate.sh`, which runs
OpenRocket's real configuration dialog, Appearance tab, scale dialog, custom material dialog,
Materials page, display settings dialog, decal export and their questions on the scenario on a virtual
display, with OpenRocket 5f164fd0e (the commit of `tests/data/goldens/manifest.json`) and its preset
submodule at 1512874 on JDK 17, after a start-up with the bundled motors and component presets; the
tool's README describes the steps, how they run, and the format of `state.json`. Edit `scenario.json`
by hand and regenerate the other two (`generate.sh design-tab-edits`); edit those through the
generator only. The input is the simulations reference: a change of that scenario (or of the ones
before it) needs a regeneration of this one too. A change of the images' fixtures needs new copies
here (the tool fails unless each decal entry of the save is the file of its name in this directory).

`tests/core/goldens/design_tab_reference_golden_tests.cpp` (suite `DesignTabReferenceGolden`, label
`golden`) checks that `state.json` is the record of the committed scenario and input, that the
reference comes from the OpenRocket of the other goldens, that the scenario covers plan 12.6 E3, that
every step of the Design tab changes what it is for and every question belongs to its step, that the
decal images are the fixtures the scenario chose, and that QtRocket loads the input and `rocket.ork`
without warnings into OpenRocket's state, the appearances, decals, materials and display preferences
included; `tests/core/goldens/GoldenGuiReference.h` reads the files.

The interop check of the milestone's exit (plan section 12.6 E8; `tools/openrocket-goldens/interop.sh`,
its README's "Interop check") has OpenRocket read QtRocket's save of the scenario (the input
`gui-design-tab-edits`, written as `gui-design-tab-edits.zip-nodata.ork` by the DISABLED_ test
`DesignTabInteropSave` of `tests/gui/exit/design_tab_exit_tests.cpp`, run by hand) and compares it
with this `rocket.ork`, which OpenRocket loads
with the decal images beside it: no load warning, the same re-save, the same decal bytes, document
materials and document preferences, the same archive entries but for QtRocket's preview image.

What the save and the reload change (`kGuiDesignTabReloadChanges` of `GoldenGuiReference.h`): the
freeform fin set's root chord, which the scale computed and the reload takes from the last fin point,
and its tab of no height, which the save leaves out, so that the reload has the default tab length,
offset and front edge.

Where QtRocket fixes an OpenRocket bug the scenario reaches (plan section 12.4), the record is
OpenRocket's with the fix made by the tool (its member `toolFixes`; the records
`kGuiDesignTabToolFixes` of `GoldenGuiReference.h` lists), or the scenario avoids the bug, as the
tool's README lists:

- Bug 64: File > Save decal images... is enabled from the first texture on (step 11), as QtRocket's;
  OpenRocket keeps the state of the window's creation, disabled for the input without images.
- Bug 68: after each Scale (steps 35 and 38) and Scale Fin (step 41) the Undo item names the scale
  ("Undo (Scale component)", "Undo (Scale rocket)"), as QtRocket's; the fix is listed in the record
  of the scale that makes it, and the later records keep the fixed undo history without listing it
  again (the Undo item of steps 36, 37, 39, 40 and 42-44, and of the Undo of step 54, names a scale
  because of it).
- Bug 71: the scale dialog of the altimeter and the launch lug starts at the largest diameter, 4.1 cm,
  in OpenRocket as in QtRocket (every symmetric component has that diameter), so no record lists it.
- Bug 6: the Undo and the Redo (steps 54 and 55) keep the inner tube's default ignition.
- Bugs 56, 57, 59, 60, 66, 67, 69, 70, 72-75, 78-82, 84, 85, 91, 92 and 99 are avoided: "Use default
  style" is ticked while the colour is the default one, the line style names a style, every
  configuration dialog edits one component (QtRocket's multi-component edit keeps each component's
  own values, the user's decision U3, which the tool refuses to record), "Use default appearance"
  is ticked in no dialog, the images have two base names, no trapezoidal or tube fin set
  is scaled, no scale is by 100 %, the explicit mass values are scaled with the offsets, the Materials
  page edits a user material of its own, its materials differ from the application's, have names and
  a shear modulus, no fin set uses one as its fillet's, Revert all comes before a user material is in
  use, the page closes with OK, no in-use message shows, no reset or theme colour meets an
  application default, and no value is typed in kg/cm³.
