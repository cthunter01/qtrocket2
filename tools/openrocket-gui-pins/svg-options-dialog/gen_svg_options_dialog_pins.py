#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/svg-options-dialog/svg-options-dialog.json from the transcript of
SvgOptionsDialogProbe (see its class comment for the records, and README.md, "svg-options-dialog", for the table).

The table holds what OpenRocket's SVG Export Options dialog (SvgOptionsDialog with its SVGOptionPanel and
SelectableComponentTree) shows over the example "A simple model rocket":
- "design": the example's file, its rocket's name and the number of its components;
- "noSelection": the title and the text of the message that OK shows with no component selected;
- "cases": the dialog made with the first stage or nothing selected, with the SVG preferences at their defaults or with
  the option set "crosshair" of the SVG export goldens stored, and with nothing selected with the three numbers stored
  above and below the bounds of their fields; per case its name, "preferences" ("defaults", "crosshair",
  "above-bounds" or "below-bounds"), "selection" (the components the dialog was made with, by golden path), "stored"
  (the eight SVG preferences as the store answers them), "dialog" (title, modality, whether it is resizable, the
  default button's text or null, whether Escape is bound, its width and height, the split pane's divider location and
  resize weight), "walk" (SwingFacts' format: the options' rows, the tab, the tree and the buttons), "options" (what
  OK would answer for the fields as they open, getExportOptions()) and "tree": its "rows" (golden path, depth, name,
  Java class and "offered": drawn enabled and selectable) and the components selected, by golden path in the order OK
  would answer them, as the dialog opens ("opened"), after Select All ("selectAll") and after Select None
  ("selectNone").

The generator checks the records against each other and against the SVG export goldens
(tests/data/goldens/interchange/svg-export, tools/openrocket-interchange): the preferences stored are the goldens'
option set of the case ("dialog" for the defaults, "crosshair") or the numbers outside the bounds below; the options
the dialog answers are the stored ones, the crosshair size and the part spacing clamped to their fields' bounds and the
stroke width as it is stored (SVGOptionPanel's constructor, then SvgOptionsDialog.setFromPreferences(), which sets the
stroke width past its model); every row is drawn enabled exactly when it can be selected; the rows are the design's
components and the same in the case's three states; the offered rows are the components the goldens' export of the
example offers (golden path, Java class and name, in order); the dialog opens with the offered ones of its selection
selected, Select All selects the offered rows in their order and Select None none; and the walk holds one tree, one tab
and the four buttons in the order Select All, Select None, Cancel, OK. It writes no value of its own: every number is
Java's text.

usage: gen_svg_options_dialog_pins.py TRANSCRIPT GOLDENS OUTPUT COMMIT
"""
import json
import pathlib
import sys

sys.dont_write_bytecode = True  # no __pycache__ in the repository
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "shared"))

from annotated_json import Num, parse, write_json  # noqa: E402 - shared/annotated_json.py

SCHEMA_VERSION = 1
GENERATOR = "tools/openrocket-gui-pins/generate.sh svg-options-dialog (SvgOptionsDialogProbe)"

# The golden input of the example the dialog is made over (tools/openrocket-interchange, family svg-export).
EXAMPLE_INPUT = "example-a-simple-model-rocket"
EXAMPLE_FILE = "A simple model rocket.ork"

# The cases, in the probe's order: name, the goldens' option set its preferences hold.
CASES = [
    ("defaults-stage-selected", "defaults"),
    ("defaults-nothing-selected", "defaults"),
    ("crosshair-stage-selected", "crosshair"),
    ("crosshair-nothing-selected", "crosshair"),
    ("above-bounds-nothing-selected", "above-bounds"),
    ("below-bounds-nothing-selected", "below-bounds"),
]
# The goldens' option set of a case's preferences.
OPTION_SETS = {"defaults": "dialog", "crosshair": "crosshair"}
# The preferences outside the fields' bounds: what the probe stores besides the defaults (its Stored).
OUTSIDE_BOUNDS = {
    "above-bounds": {"drawCrosshair": True, "strokeWidthMm": 20.0, "crosshairSizeMm": 200.0, "partSpacingM": 2.0},
    "below-bounds": {"drawCrosshair": True, "strokeWidthMm": 0.0001, "crosshairSizeMm": 0.01, "partSpacingM": -1.0},
}
# The bounds of the fields whose models clamp what the dialog answers, in metres (SVGOptionPanel.java:95 and :141).
CROSSHAIR_SIZE_BOUNDS_M = (0.0001, 0.1)
PART_SPACING_BOUNDS_M = (0.0, 1.0)

OPTION_MEMBERS = {"strokeColor", "strokeWidthMm", "drawCrosshair", "crosshairColor", "crosshairSizeMm", "showLabels",
                  "labelColor", "partSpacingM"}
DIALOG_MEMBERS = {"title", "modality", "resizable", "defaultButton", "escape", "width", "height", "dividerLocation",
                  "resizeWeight"}
ROW_MEMBERS = {"path", "depth", "name", "class", "enabled", "selectable", "selected"}
STATES = ["opened", "selectAll", "selectNone"]
# The texts of the dialog's buttons, in the walk's order (SVGOptionPanel.btn.selectAll and .selectNone of
# messages.properties; "Cancel" and "OK" are literals of SvgOptionsDialog.java).
BUTTONS = ["Select All", "Select None", "Cancel", "OK"]


def fail(message):
    raise SystemExit("gen_svg_options_dialog_pins.py: " + message)


def records(path):
    """The records of the transcript: (line number, kind, parsed JSON)."""
    result = []
    with open(path, encoding="utf-8") as transcript:
        for number, raw in enumerate(transcript, 1):
            line = raw.rstrip("\n")
            if not line:
                continue
            kind, tab, rest = line.partition("\t")
            if not tab:
                fail("%s:%d: no record: %r" % (path, number, line[:80]))
            try:
                result.append((number, kind, parse(rest)))
            except ValueError as error:
                fail("%s:%d (%r): %s" % (path, number, line[:80], error))
    return result


def require_members(value, members, where):
    if set(value) != members:
        fail("%s: members %s, not %s" % (where, sorted(value), sorted(members)))


def same_options(probe, golden):
    """Whether the options @p probe printed are the goldens' option set @p golden (its numbers as values)."""
    for key in OPTION_MEMBERS:
        ours, theirs = probe[key], golden[key]
        if isinstance(theirs, bool) or isinstance(ours, bool):
            if ours is not theirs:
                return False
        elif isinstance(theirs, list):
            if [int(v) for v in ours] != [int(v) for v in theirs]:
                return False
        elif float(ours) != float(theirs):
            return False
    return True


def clamp(value, bounds):
    return min(max(value, bounds[0]), bounds[1])


def answered_options(stored):
    """What the dialog answers for fields nobody edits over the preferences @p stored (Java's arithmetic in doubles)."""
    answered = dict(stored)
    answered["crosshairSizeMm"] = clamp(float(stored["crosshairSizeMm"]) / 1000.0, CROSSHAIR_SIZE_BOUNDS_M) * 1000.0
    answered["partSpacingM"] = clamp(float(stored["partSpacingM"]), PART_SPACING_BOUNDS_M)
    return answered


def check_rows(case, tree, design, offered, where):
    """Checks the rows of one TREE record and returns them without their state: path, depth, name, class, offered."""
    rows = []
    for row in tree["rows"]:
        require_members(row, ROW_MEMBERS, where)
        if row["enabled"] is not row["selectable"]:
            fail("%s: the row %s is drawn %s and is %s" % (where, row["path"],
                                                          "enabled" if row["enabled"] else "disabled",
                                                          "selectable" if row["selectable"] else "not selectable"))
        if (row["path"] in tree["selected"]) is not row["selected"]:
            fail("%s: the row %s and the selected components disagree" % (where, row["path"]))
        if int(row["depth"]) != (0 if row["path"] == "/" else row["path"].count("/")):
            fail("%s: the row %s at depth %s" % (where, row["path"], row["depth"]))
        rows.append({"path": row["path"], "depth": row["depth"], "name": row["name"], "class": row["class"],
                     "offered": row["enabled"]})
    if len(rows) != int(design["components"]) or len({row["path"] for row in rows}) != len(rows):
        fail("%s: %d rows for the design's %s components" % (where, len(rows), design["components"]))
    shown = [(row["path"], row["class"], row["name"]) for row in rows if row["offered"]]
    if shown != offered:
        fail("%s (%s): the offered rows are not the components the goldens' export offers" % (where, case["name"]))
    return rows


def check_selected(case, where):
    """Checks the three states' selected components against the rows and the case's selection."""
    offered = [row["path"] for row in case["tree"]["rows"] if row["offered"]]
    expected = {
        "opened": [path for path in case["selection"] if path in offered],
        "selectAll": offered,
        "selectNone": [],
    }
    for state in STATES:
        if case["tree"][state] != expected[state]:
            fail("%s (%s): %s selects %s, expected %s" % (where, case["name"], state, case["tree"][state],
                                                          expected[state]))


def check_walk(walk, where):
    """Checks that the walk holds one tree, one tab and the four buttons in order."""
    kinds = [entry["kind"] for entry in walk]
    for kind in ("TREE", "TABS", "TAB"):
        if kinds.count(kind) != 1:
            fail("%s: %d entries %s in the walk, not one" % (where, kinds.count(kind), kind))
    buttons = [entry.get("text") for entry in walk if entry["kind"] == "BUTTON"]
    if buttons != BUTTONS:
        fail("%s: the buttons %s, not %s" % (where, buttons, BUTTONS))


def read_transcript(path, option_sets, offered):
    """The table's "design", "noSelection" and "cases"."""
    design = None
    message = None
    cases = []
    case = None
    walk = None
    for number, kind, value in records(path):
        where = "%s:%d" % (path, number)
        if kind == "E":
            if walk is None:
                fail("%s: an entry outside a walk" % where)
            walk.append(value)
        elif walk is not None and kind != "ENDWALK":
            fail("%s: %s inside a walk" % (where, kind))
        elif kind == "DESIGN":
            require_members(value, {"file", "rocket", "components"}, where)
            if design is not None or value["file"] != EXAMPLE_FILE:
                fail("%s: a second design, or another one than %s" % (where, EXAMPLE_FILE))
            design = value
        elif kind == "MESSAGE":
            require_members(value, {"title", "message"}, where)
            if message is not None:
                fail("%s: a second message" % where)
            message = value
        elif kind == "CASE":
            require_members(value, {"name", "preferences", "selection"}, where)
            if case is not None or design is None or len(cases) >= len(CASES) or \
                    (value["name"], value["preferences"]) != CASES[len(cases)]:
                fail("%s: the case %s out of place" % (where, value["name"]))
            case = dict(value)
            case["tree"] = {}
        elif case is None:
            fail("%s: %s outside a case" % (where, kind))
        elif kind == "PREFERENCES":
            require_members(value, OPTION_MEMBERS, where)
            if not same_options(value, option_sets[case["preferences"]]):
                fail("%s: the preferences of %s are not the options %s" % (where, case["name"], case["preferences"]))
            case["stored"] = value
        elif kind == "DIALOG":
            require_members(value, DIALOG_MEMBERS, where)
            case["dialog"] = value
        elif kind == "WALK":
            walk = []
        elif kind == "ENDWALK":
            if walk is None or int(value["entries"]) != len(walk):
                fail("%s: the walk ends with %s entries" % (where, value.get("entries")))
            check_walk(walk, where)
            case["walk"] = walk
            walk = None
        elif kind == "OPTIONS":
            require_members(value, OPTION_MEMBERS, where)
            if not same_options(value, answered_options(case["stored"])):
                fail("%s: %s does not answer the options stored, clamped to their fields' bounds"
                     % (where, case["name"]))
            case["options"] = value
        elif kind == "TREE":
            require_members(value, {"when", "rows", "selected"}, where)
            state = value["when"]
            done = [known for known in STATES if known in case["tree"]]
            if len(done) == len(STATES) or state != STATES[len(done)]:
                fail("%s: the tree's state %s out of place" % (where, state))
            rows = check_rows(case, value, design, offered, where)
            if case["tree"].setdefault("rows", rows) != rows:
                fail("%s: the rows changed with %s" % (where, state))
            case["tree"][state] = value["selected"]
        elif kind == "END":
            if value != {"name": case["name"]} or \
                    set(case) != {"name", "preferences", "selection", "stored", "dialog", "walk", "options", "tree"} \
                    or set(case["tree"]) != {"rows"} | set(STATES):
                fail("%s: the case %s is not complete" % (where, case["name"]))
            check_selected(case, where)
            cases.append(case)
            case = None
        else:
            fail("%s: an unknown record %s" % (where, kind))
    if design is None or message is None or case is not None or len(cases) != len(CASES):
        fail("%s: the design, the message and the %d cases are not all there" % (path, len(CASES)))
    return design, message, cases


def read_goldens(goldens):
    """The options a case's preferences hold, by the preferences' name (the SVG export goldens' sets, and those outside
    the bounds over the goldens' defaults), and the components the goldens' export of the example offers."""
    directory = pathlib.Path(goldens)
    with open(directory / "manifest.json", encoding="utf-8") as manifest_file:
        manifest = json.load(manifest_file)
    golden_sets = {entry["name"]: entry for entry in manifest["options"]}
    option_sets = {}
    for preferences, name in OPTION_SETS.items():
        if name not in golden_sets or not OPTION_MEMBERS <= set(golden_sets[name]):
            fail("%s: no option set %s with the eight options" % (directory / "manifest.json", name))
        option_sets[preferences] = golden_sets[name]
    for preferences, values in OUTSIDE_BOUNDS.items():
        option_sets[preferences] = {**option_sets["defaults"], **values}
    with open(directory / EXAMPLE_INPUT / "export.json", encoding="utf-8") as export_file:
        export = json.load(export_file)
    if pathlib.PurePosixPath(export["source"]).name != EXAMPLE_FILE:
        fail("%s is the export of %s" % (EXAMPLE_INPUT, export["source"]))
    offered = [(entry["path"], entry["class"], entry["name"]) for entry in export["offered"]]
    return option_sets, offered


# What is spread over lines: the document, each case, its walk and its tree's rows.
EXPANDED = {
    (),
    ("cases",), ("cases", "[]"), ("cases", "[]", "walk"),
    ("cases", "[]", "tree"), ("cases", "[]", "tree", "rows"),
}


def main():
    if len(sys.argv) != 5:
        fail("usage: gen_svg_options_dialog_pins.py TRANSCRIPT GOLDENS OUTPUT COMMIT")
    transcript, goldens, output, commit = sys.argv[1:]
    option_sets, offered = read_goldens(goldens)
    design, message, cases = read_transcript(transcript, option_sets, offered)
    document = {
        "schema": "svg-options-dialog",
        "schemaVersion": Num(str(SCHEMA_VERSION)),
        "generator": GENERATOR,
        "openrocket": {"commit": commit},
        "design": design,
        "noSelection": message,
        "cases": cases,
    }
    write_json(pathlib.Path(output), document, lambda path: path in EXPANDED)


if __name__ == "__main__":
    main()
