#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/optimizer/optimizer.json from the transcripts of OptimizerModifiersProbe and
OptimizerDialogProbe (see their class comments for the records, and README.md, "optimizer", for the table).

The table holds what OpenRocket's optimization services give and what its Rocket optimization dialog shows of them:
"designs" (the simulation modifiers of each example design, in the services' order: the component's tree path, name and
Java class, the translation keys, the texts, the unit group, the minimum, the maximum, the value the default range is
made from ("rangeBase") and the current value in the design's first simulation), "parameters" (the optimizable
parameters in the services' order) and "dialogs" (the dialog over a few examples: its walk in SwingFacts' format and its
modifier tree, then the same after three modifiers were added, with the table's rows).

QtRocket fixes OpenRocket bug 167 (a negative current value's default range is [2v, 2v], a singular range that changes
nothing): QtRocket's range is made of the smaller and the larger of v / 2 and v * 2. The generator applies the fix: it
replays OpenRocket's setDefaultMinMax() (AbstractSimulationModifier's setters, MathUtil.equals()) on every modifier with
a default range, checks that the replay gives the probe's range, and replays the fixed order where the value is
negative; a modifier whose range the fix changes holds QtRocket's range, with OpenRocket's beside it ("java": {"min",
"max"}), and "toolFixes" lists the JSON pointers of the changed values. Every number is Java's Double.toString() text
(the fixed range's ends are the probe's texts of v / 2 and v * 2).

usage: gen_optimizer_pins.py MODIFIERS DIALOGS OUTPUT COMMIT
"""
import math
import pathlib
import sys

sys.dont_write_bytecode = True  # no __pycache__ in the repository
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "shared"))

from annotated_json import Num, parse, write_json  # noqa: E402 - shared/annotated_json.py

SCHEMA_VERSION = 1
GENERATOR = "tools/openrocket-gui-pins/generate.sh optimizer (OptimizerModifiersProbe, OptimizerDialogProbe)"

# The modifiers DefaultSimulationModifierService gives a fixed range (setMinValue() and setMaxValue() of constants or of
# the component's or its parent's length); every other one gets setDefaultMinMax()'s range.
FIXED_RANGE_KEYS = {
    "optimization.modifier.rocketcomponent.overrideCG",
    "optimization.modifier.motormount.delay",
    "optimization.modifier.internalcomponent.position",
    "optimization.modifier.finset.position",
    "optimization.modifier.launchlug.position",
    "optimization.modifier.recoverydevice.deployDelay",
    "optimization.modifier.nosecone.shapeparameter",
    "optimization.modifier.transition.shapeparameter",
}

MODIFIER_MEMBERS = {"path", "component", "class", "key", "descriptionKey", "name", "description", "unitGroup", "min",
                    "max", "rangeBase", "half", "twice", "current"}

EPSILON = 0.00000001  # MathUtil.EPSILON


def fail(message):
    raise SystemExit("gen_optimizer_pins.py: " + message)


def records(path):
    """The records of a transcript: (line number, kind, parsed JSON)."""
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


def number(value):
    """The double of a number of the probe (a JSON number, or "NaN", "Infinity", "-Infinity")."""
    return float(str(value))


def java_equals(a, b):
    """MathUtil.equals(a, b): a relative 1e-8, an absolute 0.5e-8 near zero."""
    absb = abs(b)
    if absb < EPSILON / 2:
        return abs(a) < EPSILON / 2
    return abs(a - b) < EPSILON * absb


class Range:
    """AbstractSimulationModifier's minimum and maximum, each a (double, Java's text) pair."""

    def __init__(self):
        self.min = (0.0, Num("0.0"))
        self.max = (1.0, Num("1.0"))

    def set_min(self, value):
        if java_equals(self.min[0], value[0]):
            return
        self.min = value
        if self.max[0] < self.min[0]:
            self.max = self.min

    def set_max(self, value):
        if java_equals(self.max[0], value[0]):
            return
        self.max = value
        if self.min[0] > self.max[0]:
            self.min = self.max


def same_double(a, b):
    return (math.isnan(a) and math.isnan(b)) or (a == b and math.copysign(1.0, a) == math.copysign(1.0, b))


def default_range(modifier, fixed):
    """The range setDefaultMinMax() gives @p modifier: OpenRocket's order (setMinValue(v / 2), then setMaxValue(v * 2)),
    or with @p fixed QtRocket's fix of bug 167 (for a negative v: setMinValue(v * 2), then setMaxValue(v / 2))."""
    half = (number(modifier["half"]), modifier["half"])
    twice = (number(modifier["twice"]), modifier["twice"])
    result = Range()
    if fixed and number(modifier["rangeBase"]) < 0:
        result.set_min(twice)
        result.set_max(half)
    else:
        result.set_min(half)
        result.set_max(twice)
    return result


def read_modifiers(path):
    designs, parameters, units = [], [], None
    for number_, kind, value in records(path):
        where = "%s:%d" % (path, number_)
        if kind == "DESIGN":
            designs.append({"file": value["file"], "simulations": value["simulations"], "count": int(value["modifiers"]),
                            "modifiers": []})
        elif kind == "MOD":
            if not designs:
                fail("%s: a modifier before a design" % where)
            if not set(value) <= MODIFIER_MEMBERS or not MODIFIER_MEMBERS - {"current"} <= set(value):
                fail("%s: members %s" % (where, sorted(value)))
            designs[-1]["modifiers"].append(value)
        elif kind == "PARAM":
            keys = value["keys"]
            if len(keys) != 1 or keys[0] != value["class"] + ".name":
                fail("%s: the parameter %s asked for %r" % (where, value["class"], keys))
            parameters.append({"class": value["class"], "key": keys[0], "name": value["name"],
                               "unitGroup": value["unitGroup"]})
        elif kind == "UNITS":
            units = {"length": value["length"]}
        else:
            fail("%s: unknown record kind %r" % (where, kind))
    for design in designs:
        if len(design["modifiers"]) != design.pop("count"):
            fail("%s: the modifier count differs" % design["file"])
    if not designs or len(parameters) != 9 or units is None:
        fail("%s: %d designs, %d parameters, units %r" % (path, len(designs), len(parameters), units))
    return designs, parameters, units


def apply_bug_167(designs):
    """QtRocket's ranges (see the module comment); the pointers of the values the fix changes."""
    entries = []
    for i, design in enumerate(designs):
        for j, modifier in enumerate(design["modifiers"]):
            if modifier["key"] not in FIXED_RANGE_KEYS:
                java = default_range(modifier, False)
                if not (same_double(java.min[0], number(modifier["min"]))
                        and same_double(java.max[0], number(modifier["max"]))):
                    fail("%s, %s %s: the replay of setDefaultMinMax() gives [%s, %s], the probe [%s, %s]"
                         % (design["file"], modifier["component"], modifier["key"], java.min[1], java.max[1],
                            modifier["min"], modifier["max"]))
                fixed = default_range(modifier, True)
                changed = {}
                for member, value in (("min", fixed.min), ("max", fixed.max)):
                    if not same_double(value[0], number(modifier[member])):
                        changed[member] = modifier[member]
                        modifier[member] = value[1]
                        entries.append("/designs/%d/modifiers/%d/%s" % (i, j, member))
                if changed:
                    modifier["java"] = changed
            del modifier["half"]
            del modifier["twice"]
    return entries


# The blocks of the dialog probe's transcript: the record that opens one, the kind of its items and the record that
# closes it.
BLOCKS = {"WALK": ("walk", "E", "ENDWALK"), "TREE": ("tree", "N", "ENDTREE"), "ROWS": ("rows", "R", "ENDROWS")}


def read_dialogs(path):
    dialogs = []
    dialog = None
    stage = None  # "before" or "after"
    block = None  # (the list, its item kind, its end kind, the count its end or start states)
    for number_, kind, value in records(path):
        where = "%s:%d" % (path, number_)
        if block is not None:
            items, item, end, count = block
            if kind == item:
                items.append(value)
                continue
            if kind != end:
                fail("%s: %s inside a block that %s ends" % (where, kind, end))
            if kind == "ENDWALK":
                count = int(value["entries"])
            if count is not None and count != len(items):
                fail("%s: %d items, not %d" % (where, len(items), count))
            block = None
            continue
        if kind == "DIALOG":
            if dialog is not None:
                fail("%s: a dialog inside a dialog" % where)
            dialog = {"file": value["file"], "title": value["title"], "modal": value["modal"], "before": {}}
            stage = "before"
        elif dialog is None:
            fail("%s: %s outside a dialog" % (where, kind))
        elif kind in BLOCKS:
            member, item, end = BLOCKS[kind]
            if member in dialog[stage]:
                fail("%s: a second %s in %s" % (where, kind, stage))
            items = []
            count = None
            if kind == "TREE":
                dialog[stage]["tree"] = {"rootVisible": value["rootVisible"], "rows": value["rows"], "nodes": items}
            else:
                dialog[stage][member] = items
                if kind == "ROWS":
                    count = int(value["rows"])
            block = (items, item, end, count)
        elif kind == "ADDED":
            if stage != "before":
                fail("%s: a second ADDED" % where)
            stage = "after"
            dialog["after"] = {"added": value["modifiers"], "selectedRow": value["selectedRow"]}
        elif kind == "END":
            if value["file"] != dialog["file"] or stage != "after":
                fail("%s: END of %s in %s" % (where, value["file"], dialog["file"]))
            for member in ("walk", "tree"):
                for name in ("before", "after"):
                    if member not in dialog[name]:
                        fail("%s: %s has no %s" % (where, name, member))
            if len(dialog["after"].get("rows", [])) != len(dialog["after"]["added"]):
                fail("%s: the rows are not those of the added modifiers" % where)
            dialogs.append(dialog)
            dialog = None
        else:
            fail("%s: unknown record kind %r" % (where, kind))
    if dialog is not None or block is not None:
        fail("%s: the transcript ends inside a dialog" % path)
    if not dialogs:
        fail("%s: no dialog" % path)
    return dialogs


# The containers spread over lines: the top level, the lists of designs, parameters and dialogs and their elements, a
# design's modifiers, a dialog's stages and their walks, trees and rows. Below, one element per line.
EXPANDED = {
    (),
    ("designs",), ("designs", "[]"), ("designs", "[]", "modifiers"),
    ("parameters",),
    ("dialogs",), ("dialogs", "[]"),
    ("dialogs", "[]", "before"), ("dialogs", "[]", "after"),
    ("dialogs", "[]", "before", "walk"), ("dialogs", "[]", "after", "walk"),
    ("dialogs", "[]", "before", "tree"), ("dialogs", "[]", "after", "tree"),
    ("dialogs", "[]", "before", "tree", "nodes"), ("dialogs", "[]", "after", "tree", "nodes"),
    ("dialogs", "[]", "after", "rows"),
    ("toolFixes",), ("toolFixes", "[]"), ("toolFixes", "[]", "entries"),
}


def main():
    if len(sys.argv) != 5:
        fail("usage: gen_optimizer_pins.py MODIFIERS DIALOGS OUTPUT COMMIT")
    modifiers_path, dialogs_path, output, commit = sys.argv[1:]
    designs, parameters, units = read_modifiers(modifiers_path)
    entries = apply_bug_167(designs)
    dialogs = read_dialogs(dialogs_path)
    document = {
        "schema": "optimizer",
        "schemaVersion": Num(str(SCHEMA_VERSION)),
        "generator": GENERATOR,
        "openrocket": {"commit": commit},
        "units": units,
        "parameters": parameters,
        "designs": designs,
        "dialogs": dialogs,
        "toolFixes": [{"bug": Num("167"), "entries": entries}] if entries else [],
    }
    write_json(pathlib.Path(output), document, lambda path: path in EXPANDED)


if __name__ == "__main__":
    main()
