#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/print-dialog/print-dialog.json from the transcript of PrintDialogProbe (see its class
comment for the records, and README.md, "print-dialog", for the table).

The table holds what OpenRocket's "Print or export" dialog (PrintDialog with its RocketPrintTree and CheckTreeManager)
and its "Print settings" dialog (PrintSettingsDialog) show, as OpenRocket has it ("openrocket") and with QtRocket's fixes
of OpenRocket's bugs ("fixed", made by the probe from OpenRocket's own classes):
- "fixes": the bugs, by number, with their titles;
- "designs": per example its file, rocket name, stage count and stages, and its "trees": "unstaged" and, for a design of
  more than one stage, "staged" (else null), each in the two forms with its rows and what they choose to print;
- "steps": clicks on the boxes of three fixed trees, with every row's tick and the selection after each;
- "dialogs": the real PrintDialog over three designs: its facts, its walk and four states;
- "settings": PrintSettingsDialog over settings unlike the defaults, as it opens and after Reset.

The generator refuses a table in which the two forms differ in anything but what the fixes change:
- the staged tree of "Parallel booster staging" (9 rows against 13; bugs 247 and 248), also in its dialog's states;
- the stage numbers of the two stage specific kinds in the unstaged selections of the five designs with more than one
  stage (bug 248);
- Preview and Save after "Show by stage" was clicked away from a tree without a tick (bug 251);
- the two combo boxes after Reset (bug 249);
and one in which the selection read from the ticks and OpenRocket's, read after a paint, differ after a step, or in which
the step read before a paint shows no difference (bug 246). It writes no value of its own but the fixes' titles.

usage: gen_print_dialog_pins.py TRANSCRIPT EXAMPLES OUTPUT COMMIT
"""
import json
import pathlib
import sys

sys.dont_write_bytecode = True  # no __pycache__ in the repository
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "shared"))

from annotated_json import Num, parse, write_json  # noqa: E402 - shared/annotated_json.py

SCHEMA_VERSION = 1
GENERATOR = "tools/openrocket-gui-pins/generate.sh print-dialog (PrintDialogProbe)"

# The bugs of OpenRocket whose fixes the "fixed" form holds, with their titles.
FIXES = [
    (246, "The ticks to print are read from state that only painting updates"),
    (247, "A staged tree with one top-level stage starts with only the stage ticked"),
    (248, "With 'Show by stage' off the stage kinds print stage 0 only; parallel stages are in neither tree"),
    (249, "The print settings' Reset does not reset the two combo boxes"),
    (251, "Preview and Save are enabled by the last tree event, not by the shown tree"),
]

ONE_STAGE = "A simple model rocket.ork"
THREE_STAGES = "Three stage low power rocket.ork"
PARALLEL_STAGE = "Parallel booster staging.ork"
# The examples with more than one stage: their number of stages.
MULTI_STAGE = {
    "ARC payload rocket.ork": 2,
    "Deployable payload.ork": 2,
    PARALLEL_STAGE: 2,
    THREE_STAGES: 3,
    "Two stage high power rocket.ork": 2,
}
# The steps: the design, the shape of its tree, and each step's row and action.
STEPS = [
    (ONE_STAGE, "unstaged", [(0, "tick"), (0, "untick"), (1, "tick"), (2, "tick")]),
    (THREE_STAGES, "staged", [(6, "untick"), (6, "tick"), (1, "untick"), (1, "tick"), (0, "tick"), (0, "untick")]),
    (PARALLEL_STAGE, "staged", [(4, "untick")]),
]
STATES = ["opened", "nothingTicked", "byStageClicked", "byStageClickedAgain"]

# OpenRocketPrintable's constants, and the two that are printed per stage.
KINDS = ["DESIGN_REPORT", "MONTE_CARLO_REPORT", "PARTS_DETAIL", "NOSE_CONE_TEMPLATE", "TRANSITION_TEMPLATE",
         "CENTERING_RING_TEMPLATE", "FIN_TEMPLATE", "FIN_MARKING_GUIDE"]
STAGE_KINDS = ["PARTS_DETAIL", "FIN_TEMPLATE"]

ROW_MEMBERS = {"depth", "text", "kind", "stage", "ticked"}
FACTS_MEMBERS = {"title", "modality", "resizable", "defaultButton", "escape"}


def fail(message):
    raise SystemExit("gen_print_dialog_pins.py: " + message)


def require(condition, message):
    if not condition:
        fail(message)


def require_members(value, members, where):
    require(set(value) == members, "%s: members %s, not %s" % (where, sorted(value), sorted(members)))


class Records:
    """The records of the transcript, taken in order."""

    def __init__(self, path):
        self.path = path
        self.records = []
        with open(path, encoding="utf-8") as transcript:
            for number, raw in enumerate(transcript, 1):
                kind, tab, rest = raw.rstrip("\n").partition("\t")
                require(tab, "%s:%d: no record: %r" % (path, number, raw[:80]))
                try:
                    self.records.append((number, kind, parse(rest)))
                except ValueError as error:
                    fail("%s:%d (%r): %s" % (path, number, raw[:80], error))
        self.next = 0

    def where(self):
        return "%s:%d" % (self.path, self.records[max(self.next - 1, 0)][0])

    def peek(self):
        return self.records[self.next][1] if self.next < len(self.records) else None

    def take(self, kind):
        require(self.peek() == kind, "%s: %s follows, not %s" % (self.where(), self.peek(), kind))
        value = self.records[self.next][2]
        self.next += 1
        return value

    def take_walk(self):
        """The entries of a walk (WALK, E ..., ENDWALK)."""
        self.take("WALK")
        walk = []
        while self.peek() == "E":
            walk.append(self.take("E"))
        require(int(self.take("ENDWALK")["entries"]) == len(walk), "%s: a walk cut short" % self.where())
        return walk


# ---------------------------------------------------------------------------------------- the rows and selections

def check_rows(rows, where):
    for row in rows:
        require_members(row, ROW_MEMBERS, where)
        require(row["kind"] is None or row["kind"] in KINDS, "%s: the kind %s" % (where, row["kind"]))


def check_selection(selection, where):
    kinds = [item["kind"] for item in selection]
    require(kinds == [kind for kind in KINDS if kind in kinds], "%s: the kinds %s" % (where, kinds))
    for item in selection:
        require_members(item, {"kind", "stages"}, where)
        require(bool(item["stages"]) == (item["kind"] in STAGE_KINDS), "%s: the stages of %s" % (where, item["kind"]))


def selection_of(rows, ticks, stage_numbers):
    """What the ticks @p ticks of @p rows choose: a stage specific kind below a stage's row for that stage, one of the
    unstaged tree for every stage of @p stage_numbers."""
    stages = {}
    for row, ticked in zip(rows, ticks):
        if row["kind"] is None or not ticked:
            continue
        chosen = stages.setdefault(row["kind"], set())
        if row["kind"] in STAGE_KINDS:
            chosen.update(stage_numbers if row["stage"] is None else [row["stage"]])
    return [{"kind": kind, "stages": sorted(stages[kind], key=int)} for kind in KINDS if kind in stages]


def check_parents(rows, ticks, where):
    """A row with rows below it is ticked exactly while all of them are."""
    for i, row in enumerate(rows):
        below = []
        for j in range(i + 1, len(rows)):
            if int(rows[j]["depth"]) <= int(row["depth"]):
                break
            below.append(ticks[j])
        require(not below or all(below) is ticks[i], "%s: the tick of the parent row %d" % (where, i))


def ticks_of(rows):
    return [row["ticked"] for row in rows]


# ---------------------------------------------------------------------------------------- the designs

def read_design(records, name):
    design = records.take("DESIGN")
    where = "%s (%s)" % (records.where(), name)
    require_members(design, {"file", "rocket", "stageCount", "stages"}, where)
    require(design["file"] == name, "%s: the design %s" % (where, design["file"]))
    count = MULTI_STAGE.get(name, 1)
    numbers = [stage["number"] for stage in design["stages"]]
    require(int(design["stageCount"]) == count and [int(n) for n in numbers] == list(range(count)),
            "%s: %s stages, numbered %s, not %d" % (where, design["stageCount"], numbers, count))
    trees = {"unstaged": {}, "staged": {} if count > 1 else None}
    for shape in ["unstaged"] + (["staged"] if count > 1 else []):
        for form in ("openrocket", "fixed"):
            tree = records.take("TREE")
            here = "%s, %s, %s" % (where, shape, form)
            require_members(tree, {"shape", "form", "rows", "selection"}, here)
            require((tree["shape"], tree["form"]) == (shape, form), "%s: %s, %s" % (here, tree["shape"], tree["form"]))
            check_rows(tree["rows"], here)
            check_selection(tree["selection"], here)
            check_parents(tree["rows"], ticks_of(tree["rows"]), here)
            trees[shape][form] = {"rows": tree["rows"], "selection": tree["selection"]}
    check_forms(design, trees, where)
    design["trees"] = trees
    return design


def check_forms(design, trees, where):
    """Refuses a difference between the two forms that no fix makes."""
    numbers = [stage["number"] for stage in design["stages"]]
    unstaged = trees["unstaged"]
    java, fixed = unstaged["openrocket"], unstaged["fixed"]
    require(java["rows"] == fixed["rows"] and len(fixed["rows"]) == 9, "%s: the unstaged trees differ" % where)
    require(fixed["selection"] == selection_of(fixed["rows"], ticks_of(fixed["rows"]), numbers),
            "%s: the unstaged selection is not the ticks'" % where)
    # Bug 248: OpenRocket prints the first stage alone.
    require(java["selection"] == selection_of(fixed["rows"], ticks_of(fixed["rows"]), numbers[:1]),
            "%s: OpenRocket's unstaged selection is not that of stage 0" % where)
    require((java["selection"] != fixed["selection"]) == (len(numbers) > 1),
            "%s: the unstaged selections" % where)
    if trees["staged"] is None:
        return
    java, fixed = trees["staged"]["openrocket"], trees["staged"]["fixed"]
    require(len(fixed["rows"]) == 1 + 3 * len(numbers) + 6, "%s: %d rows" % (where, len(fixed["rows"])))
    require([row["stage"] for row in fixed["rows"] if row["kind"] is None] == [None] + numbers,
            "%s: the stages' rows" % where)
    for tree in (java, fixed):
        require(tree["selection"] == selection_of(tree["rows"], ticks_of(tree["rows"]), numbers),
                "%s: a staged selection is not the ticks'" % where)
    if design["file"] == PARALLEL_STAGE:
        # Bugs 247 and 248: no row for the rocket and the parallel stage, and the first stage's ticks alone.
        require(len(java["rows"]) == 9 and ticks_of(java["rows"]) == [True] * 3 + [False] * 6,
                "%s: OpenRocket's staged tree" % where)
    else:
        require(java == fixed, "%s: the staged trees differ" % where)


# ---------------------------------------------------------------------------------------- the steps

def read_steps(records, designs):
    result = []
    for name, shape, expected in STEPS:
        start = records.take("STEPS")
        where = "%s (the steps of %s)" % (records.where(), name)
        require_members(start, {"file", "shape", "rows", "selection"}, where)
        design = designs[name]
        fixed = design["trees"][shape]["fixed"]
        require((start["file"], start["shape"]) == (name, shape), "%s: %s, %s" % (where, start["file"], start["shape"]))
        require({"rows": start["rows"], "selection": start["selection"]} == fixed,
                "%s: they start from another tree than the design's" % where)
        numbers = [stage["number"] for stage in design["stages"]]
        steps = []
        for row, action in expected:
            step = records.take("STEP")
            here = "%s: step %d" % (where, len(steps))
            painted = step.pop("painted")
            unpainted = step.get("unpainted")
            require_members(step, {"row", "action", "ticks", "selection"} | ({"unpainted"} if unpainted else set()),
                            here)
            require((int(step["row"]), step["action"]) == (row, action),
                    "%s: %s row %s, not %s row %d" % (here, step["action"], step["row"], action, row))
            require(len(step["ticks"]) == len(start["rows"]), "%s: %d ticks" % (here, len(step["ticks"])))
            require(step["ticks"][row] is (action == "tick"), "%s: the row's tick" % here)
            check_selection(step["selection"], here)
            check_parents(start["rows"], step["ticks"], here)
            require(step["selection"] == selection_of(start["rows"], step["ticks"], numbers),
                    "%s: the selection is not the ticks'" % here)
            require(painted == step["selection"], "%s: OpenRocket's selection after a paint differs" % here)
            if unpainted is not None:
                # Bug 246: before the paint OpenRocket still answers what it answered before the step.
                before = steps[-1]["selection"] if steps else start["selection"]
                require(unpainted == before != step["selection"], "%s: bug 246 does not show" % here)
            steps.append(step)
        require(records.peek() != "STEP", "%s: a step more" % where)
        result.append({"file": name, "shape": shape, "steps": steps})
    require(sum("unpainted" in step for entry in result for step in entry["steps"]) == 1,
            "one step reads OpenRocket's selection before a paint")
    return result


# ---------------------------------------------------------------------------------------- the dialogs

def read_print_dialog(records, name, design):
    facts = records.take("DIALOG")
    where = "%s (the dialog of %s)" % (records.where(), name)
    require_members(facts, FACTS_MEMBERS | {"file"}, where)
    require(facts.pop("file") == name, "%s: another design" % where)
    walk = records.take_walk()
    kinds = [entry["kind"] for entry in walk]
    require(kinds == ["LABEL", "TREE", "CHECK", "CHECK", "BUTTON", "BUTTON", "BUTTON", "BUTTON"],
            "%s: the walk %s" % (where, kinds))
    several = len(design["stages"]) > 1
    states = []
    for when in STATES:
        state = records.take("STATE")
        here = "%s: the state %s" % (where, when)
        require_members(state, {"when", "shown", "settings", "preview", "save", "updateSimulations", "showByStage",
                                "openrocket", "fixed"}, here)
        require(state["when"] == when, "%s: %s" % (here, state["when"]))
        by_stage = several and when != "byStageClicked"
        require(state["shown"] == ("staged" if by_stage else "unstaged"), "%s: the %s tree" % (here, state["shown"]))
        require(state["showByStage"] == {"enabled": several, "selected": by_stage}, "%s: the box" % here)
        for form in ("openrocket", "fixed"):
            require_members(state[form], {"rows", "highlighted"}, here)
            check_rows(state[form]["rows"], here)
            check_parents(state[form]["rows"], ticks_of(state[form]["rows"]), here)
        java, fixed = state["openrocket"], state["fixed"]
        if name == PARALLEL_STAGE and by_stage:
            require(len(java["rows"]) == 9 and len(fixed["rows"]) == 13, "%s: the shown trees" % here)
        else:
            require(java == fixed, "%s: the shown trees differ" % here)
        require([int(row) for row in fixed["highlighted"]] == [0], "%s: the highlighted row" % here)
        # The unstaged tree keeps its defaults while the staged one is unticked, the only tree of one stage does not.
        any_tick = when == "opened" or (several and when == "byStageClicked")
        require(any(ticks_of(fixed["rows"])) is any_tick, "%s: the ticks" % here)
        if any_tick:
            tree = design["trees"][state["shown"]]
            for form in ("openrocket", "fixed"):
                require(state[form]["rows"] == tree[form]["rows"], "%s: the %s tree is another than the design's"
                        % (here, form))
        # Bug 251: OpenRocket's buttons keep the state of the last tree event.
        expected = {"openrocket": when == "opened", "fixed": any_tick}
        require(state["preview"] == expected and state["save"] == expected,
                "%s: Preview %s and Save %s, not %s" % (here, state["preview"], state["save"], expected))
        states.append(state)
    return {"file": name, "dialog": facts, "walk": walk, "states": states}


def read_settings(records):
    facts = records.take("SETTINGS")
    where = "%s (the settings dialog)" % records.where()
    require_members(facts, FACTS_MEMBERS | {"paperSizes", "orientations"}, where)
    paper_sizes = facts.pop("paperSizes")
    orientations = facts.pop("orientations")
    walks = {}
    for when, form in (("opened", "openrocket"), ("reset", "openrocket"), ("reset", "fixed")):
        head = records.take("SETTINGSWALK")
        here = "%s: %s, %s" % (where, when, form)
        require_members(head, {"when", "form", "settings"}, here)
        require((head["when"], head["form"]) == (when, form), "%s: %s, %s" % (here, head["when"], head["form"]))
        walks[when, form] = (head["settings"], records.take_walk())
    opened_settings, opened = walks["opened", "openrocket"]
    settings, java = walks["reset", "openrocket"]
    fixed_settings, fixed = walks["reset", "fixed"]
    require(settings == fixed_settings and settings != opened_settings, "%s: the settings after Reset" % where)
    require(settings["paperSize"] == "A4", "%s: the default paper size %s (PAPERSIZE)" % (where, settings["paperSize"]))
    require(len(java) == len(fixed) == len(opened), "%s: the walks' lengths" % where)
    different = [entry.get("name") for entry, other in zip(java, fixed) if entry != other]
    require(different == ["PaperSize", "PaperOrientation"], "%s: Reset's forms differ in %s" % (where, different))
    # Bug 249: OpenRocket's combo boxes still show what they showed before Reset.
    for entry, before in zip(java, opened):
        require((entry == before) == (entry["kind"] != "COLOR"), "%s: %s after Reset" % (where, entry["kind"]))
    return {
        "dialog": facts,
        "paperSizes": paper_sizes,
        "orientations": orientations,
        "opened": {"settings": opened_settings, "walk": opened},
        "reset": {"settings": settings, "walk": {"openrocket": java, "fixed": fixed}},
    }


# What is spread over lines: the document, its lists and the lists of rows, steps, states and walk entries.
EXPANDED_KEYS = {"fixes", "designs", "stages", "trees", "unstaged", "staged", "openrocket", "fixed", "rows", "steps",
                 "dialogs", "walk", "states", "settings", "opened", "reset", "paperSizes", "orientations"}


def expand(path):
    """Everything but a row, a stage, a fix, a selection, a tick list, a walk's entry and the small objects."""
    if not path:
        return True
    if path[-1] == "[]":
        return path[-2] in {"designs", "dialogs", "states"} or path in {("steps", "[]"), ("steps", "[]", "steps", "[]")}
    if path == ("openrocket",) or path[-2:] in {("[]", "settings"), ("opened", "settings"), ("reset", "settings"),
                                                ("preview", "openrocket"), ("preview", "fixed"),
                                                ("save", "openrocket"), ("save", "fixed")}:
        return False
    return path[-1] in EXPANDED_KEYS


def main():
    require(len(sys.argv) == 5, "usage: gen_print_dialog_pins.py TRANSCRIPT EXAMPLES OUTPUT COMMIT")
    transcript, examples, output, commit = sys.argv[1:]
    names = sorted(path.name for path in pathlib.Path(examples).glob("*.ork"))
    require(len(names) == 16 and set(MULTI_STAGE) <= set(names), "%s: the examples %s" % (examples, names))
    records = Records(transcript)
    designs = [read_design(records, name) for name in names]
    by_name = {design["file"]: design for design in designs}
    steps = read_steps(records, by_name)
    dialogs = [read_print_dialog(records, name, by_name[name]) for name in (ONE_STAGE, THREE_STAGES, PARALLEL_STAGE)]
    settings = read_settings(records)
    require(records.peek() is None, "%s: a record too many" % records.where())
    document = {
        "schema": "print-dialog",
        "schemaVersion": Num(str(SCHEMA_VERSION)),
        "generator": GENERATOR,
        "openrocket": {"commit": commit},
        "fixes": [{"bug": Num(str(bug)), "title": title} for bug, title in FIXES],
        "designs": designs,
        "steps": steps,
        "dialogs": dialogs,
        "settings": settings,
    }
    write_json(pathlib.Path(output), document, expand)


if __name__ == "__main__":
    main()
