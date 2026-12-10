# The design view's 3D view in the reference of the GUI

The design view's 3D views of Milestone 6 on the design of the Design tab scenario, in OpenRocket's
GUI with its own live 3D view: the reference of QtRocket's GUI exit test of Milestone 6
(`DesignView3DExitGolden`, plan section 13.6 E7, the user's decision U-M6-9), which does the same in
QtRocket's GUI on the tests' headless 3D surface.

- `scenario.json`: the scenario (schema version 5), written by hand; both GUIs are driven by it.
  It opens `tests/data/goldens/gui/design-tab-edits/rocket.ork` (OpenRocket's save of the Design
  tab scenario: textures with the decal images `decals/small.png` and `decals/pattern.gif`, the
  2D background 230,240,255, two document materials, no 3D document preference) and then, in its
  30 steps:
  - the view combo's "3D Figure" (step 1);
  - clicks on the 3D view, each at a point where the 3D view picks the step's component: the nose
    cone (selected alone), Shift+click on the freeform fin set and Ctrl+click on the body tube (both
    added), a plain click on the nose cone inside that selection (which keeps it, as in OpenRocket's
    tree; OpenRocket's 3D outline shows the nose cone alone meanwhile: bug 120), Ctrl+click on the
    launch lug (added) and on the freeform fin set (taken out: the nose cone, the body tube and the
    launch lug stay), a click on nothing (the selection cleared), and a double click on the body
    tube, which selects it alone and opens its configuration dialog, closed with OK (steps 2 to 9);
  - "3D Unfinished", the zoom selector's 150 %, Zoom to fit, 50 %, and the key F, which fits the
    rocket again with the angles kept (steps 10 to 14);
  - the pan toggle on, Escape (the pan mode off), the pan toggle on and off again (steps 15 to 18);
  - "3D Finished" (step 19), then View settings: the 3D background 20,30,60 and the 3D text colour
    250,240,200 through the colour chooser, the level of detail MEDIUM, shadows and ambient
    occlusion on, roughness off, and on the Advanced tab the origin axes, the light visualizers
    and the rotation pivot on, "rotate rocket on drag" off and "Scale carets with view" on: all
    eleven 3D document preferences of the design away from their defaults; OK (step 20);
  - View settings again: Save as Default (its question Yes, its message OK), which makes the design's
    3D settings this computer's defaults, then Cancel, which leaves the design's eleven as they were
    (QtRocket's; OpenRocket's Cancel removes the nine that equal the new defaults: bug 122, the
    tool's fix) (step 21);
  - Edit > Preferences on its Graphics page: "Enable 3D Graphics" off, OK; File > New: the new
    window's view combo offers the three 2D views; the Graphics page again: "Enable 3D Graphics" on,
    MSAA off, "Disable shadows and post-processing during 3D interaction" on and the drag
    sensitivity 2.5 (a value a float holds exactly), OK; File > New: seven entries with the
    separator again (steps 22 to 25);
  - "Side view" (step 26) and Save as, file `rocket`: the save holds all eleven 3D document
    preferences (the level of detail with `type="integer"`, which OpenRocket's own reload drops:
    bug 126, the tool's fix in the load).
- `decals/small.png`, `decals/pattern.gif`: the decal images the design holds, copies of the
  design-tab-edits scenario's `decals/` (byte for byte `tests/data/decals/small.png` and
  `pattern.gif`), placed by hand: the save holds them as entries of those names, and the plain
  `rocket.ork` below reads them next to itself, in OpenRocket's loader as in QtRocket's.
- `rocket.ork`: the design OpenRocket's Save as wrote at the end of the scenario (the document of the
  archive, as plain XML; the archive also held the two decal images and the thrust curves of its two
  motors, which `state.json` lists with their SHA-256; no preview image: the tool's Save as writes
  none).
- `state.json`: what OpenRocket's GUI had after every step (the record of version 4, and in every
  record the design view: its view, the view combo's items, the ribbon (the pan toggle, the
  rotation control, the calipers' toggle, the zoom selector), the 3D view's size (1022 x 600 here:
  QtRocket's exit gives its headless 3D surface that size), the camera after a 3D view chosen, a zoom
  level, Zoom to fit and F (steps 1, 10 to 14 and 19), the dialog of the double click, the new
  window's view combo, and the design's and the application's 3D preferences; the questions of View
  settings with its 3D controls and of the Graphics page; the fixes the tool made) and `rocket.ork` as
  OpenRocket loads it, with its 3D document preferences.

`rocket.ork` and `state.json` are written by `tools/openrocket-gui-reference/generate.sh`, which runs
OpenRocket's real design view (`RocketPanel`) with its live 3D view (`RocketFigure3d`: LWJGL on the
virtual display's GLX, Mesa's llvmpipe), its display settings dialog, Graphics preference page and
configuration dialog on the scenario on a virtual display, with OpenRocket 5f164fd0e (the commit of
`tests/data/goldens/manifest.json`) and its preset submodule at 1512874 on JDK 17, after a start-up with
the bundled motors and component presets; the tool's README describes the steps, how they run (a
click is dispatched to the 3D view at a point OpenRocket's own camera and raycaster pick the step's
component at), and the format of `state.json`. Edit `scenario.json` by hand and regenerate the other
two (`generate.sh design-view-3d`, about two minutes); edit those through the generator only. The
input is the design-tab-edits reference: a change of that scenario (or of the ones before it) needs a
regeneration of this one too.

`tests/core/goldens/design_view_3d_reference_golden_tests.cpp` (suite `DesignView3DReferenceGolden`,
label `golden`) checks that `state.json` is the record of the committed scenario and input, that the
reference comes from the OpenRocket of the other goldens, that the scenario covers U-M6-9 (each item
named) and that the reader refuses what it leaves out, that every step of the 3D view changes what it
is for (a click the selection QtRocket's rules give, the camera recorded after the discrete actions
only) and none changes the design, that every question belongs to its step, that View settings sets
all eleven 3D document preferences, Save as Default makes them the defaults and Cancel keeps them,
that the Graphics page sets the application's preferences and a new window's view combo follows "Enable
3D Graphics", that QtRocket loads the input and `rocket.ork` without warnings into OpenRocket's state,
the eleven 3D document preferences included, that the records' preferences are values QtRocket stores
in the same text, and that the records of the tool's fixes are those `kGuiDesignView3DToolFixes` of
`GoldenGuiReference.h` lists; `GoldenGuiReference.h` reads the files.

What the save and the reload change: nothing (`kGuiDesignView3DReloadChanges` of
`GoldenGuiReference.h`): the input is the design-tab-edits reference, whose reload took the freeform fin
set's root chord and tab already, and no step changes the rocket.

Where QtRocket fixes an OpenRocket bug the scenario reaches (plan section 13.4), the record is
OpenRocket's with the fix made by the tool (its member `toolFixes`; `kGuiDesignView3DToolFixes` of
`GoldenGuiReference.h` lists them), or the scenario avoids the bug, as the tool's README lists:

- Bug 122: after View settings' Cancel (step 21) the design keeps its eleven 3D settings, as in
  QtRocket; OpenRocket's Cancel writes them back through `Figure3DPreferences.saveToDocument()`, which
  removes those equal to this computer's defaults (after the Save as Default of the same visit: the
  level of detail and the eight flags). The record of step 21 names the nine.
- Bug 126: the load of the save keeps the level of detail (`RocketPanel.3DRenderQuality`, saved with
  `type="integer"`), as QtRocket's loader does; OpenRocket's loader drops every document preference
  of the types integer and double. `state.json`'s `loaded` names it.
- Bug 119 is avoided: no Shift+click on a selected component of a multi-selection. Bug 120 is met
  at step 5 but shows in no record: OpenRocket's 3D outline shows the nose cone alone while the tree
  keeps the three (no record holds the outline), and the next click (step 6) is a Ctrl+click, which
  OpenRocket's reduced scene selection does not change (its scene takes Ctrl as a plain click, its
  RocketPanel rules as a toggle). The tool checks after every click that OpenRocket's selection is
  the one QtRocket's rules give.
- Bugs 123 and 124 are avoided: the Graphics page closes with OK, and its drag sensitivity is typed
  within 0.05 to 5.
- Bugs 91 and 92 are avoided: no 3D colour is reset and no theme colour chosen.
- Bugs 104 to 118, 121 and 125 change what the 3D view draws, its overlay's text or its colours, none
  of which a record holds.

What the scenario leaves out, and why (no step of version 5 does it; the reader refuses the steps
that would, as the tool does):

- A drag on the 3D view (rotating the rocket, panning, turning the light) and the mouse wheel: their
  effect depends on the pixels of the platform's view; the camera moves by the zoom selector, Zoom to
  fit and F only, and is recorded only after them.
- A Shift+click on nothing: OpenRocket's scene reports no change, so its click stays pending and the
  next change of the 3D selection delivers it to RocketPanel as a click (an OpenRocket bug QtRocket
  does not have, unnumbered).
- A Ctrl+click on nothing: on Linux and Windows OpenRocket's scene takes Ctrl as a plain click and
  clears the selection, where QtRocket's multi-select click on nothing changes nothing. OpenRocket's
  result could be recorded, but QtRocket's differs by a documented deviation (no bug:
  `docs/gui-differences.md`, section "The design view's 3D views", its entry on a click on a 3D
  view).
- The keys E and Shift+E (OpenRocket's silent PNG export of the 3D view, not ported).
- The 3D view's pixels, its overlay's text and the colours it shows (the GUI exit test is headless;
  the gl suites check frames).
