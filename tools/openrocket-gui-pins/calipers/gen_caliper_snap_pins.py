#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/calipers/snap-targets.json from CaliperSnapProbe's transcript (see the probe's class
comment for its lines and README.md, "calipers", for the table).

The table holds, for each design the probe ran (the sixteen examples and two test rockets), its components in tree
order and, for each of its scenarios (a 2D view and a rotation of the figure), the figure's scale, origin and size,
the CG and CP the calipers get, the calipers' initial positions, and the snap targets of each caliper mode in blocks
(a block serves the modes it names: one, or both where their targets are the same, as in the back view). A target is
an array, one per line:

  [tree, feature, coordinates, pixel, searches]          or, where a fix changes it,
  [tree, feature, coordinates, pixel, searches, {"bug": n, "openrocket": coordinates}]

- tree: its component's index in tree order (0, the rocket, for the CG and CP);
- feature: its index in the document's "features", each an orientation ("VERTICAL", "HORIZONTAL" or "BOTH") and a
  description, in the order of their first targets (93 pairs for about six thousand targets);
- coordinates: [x, y, z] of a point, [x1, y1, z1, x2, y2, z2] of a line (start, end): QtRocket's, which are
  OpenRocket's but where QtRocket fixes OpenRocket's bug 86 or 87; OpenRocket's own then follow in the object;
- pixel: [x, y], its anchor pixel (the projection of its position, rounded down);
- searches: per mode of the block, [nearest, drag], the indices in the block of the targets CaliperManager's snap mode
  search (2D, within 8 px) and drag search (1D, within 20 px) find at that pixel, -1 for none.

The scenarios' doubles (the rotation, the scale, the CG and CP, the calipers' positions) are the probe's to the last
bit: the shortest text that reads back as it, an integral value without its ".0" (-0.0 kept). The targets'
coordinates are rounded to 15 significant digits (within 5e-15 of the double, relatively: half a unit in the 15th
digit): the table stays near 450 KB, and the test compares them within 1e-14 all the same (the rounding takes up to
half of it), since sin and cos differ between Java and the C libraries in the last bits.

usage: gen_caliper_snap_pins.py TRANSCRIPT OUTPUT COMMIT
"""
import json
import math
import sys

SCHEMA_VERSION = 1

VIEWS = {"SideView": "SIDE", "TopView": "TOP", "BackView": "BACK"}
MODES = ("VERTICAL", "HORIZONTAL")
ORIENTATIONS = ("VERTICAL", "HORIZONTAL", "BOTH")
BUGS = (86, 87)


def fail(message):
    raise SystemExit("gen_caliper_snap_pins.py: " + message)


def double(text):
    """A double of the transcript (Java's Double.toString, "NaN" included); an infinity is refused."""
    value = float(text)
    if math.isinf(value):
        fail("an infinite value: %r" % text)
    return value


def number_text(value):
    """The shortest JSON text that reads back as @p value: repr(), an integral value without ".0" (-0.0 kept)."""
    if math.isnan(value) or math.isinf(value):
        fail("not a finite number: %r" % value)
    if value == 0 and math.copysign(1.0, value) < 0:
        return "-0.0"
    if value.is_integer() and abs(value) < 1e15:
        return str(int(value))
    return repr(value)


def to_json(value, compact=False):
    """JSON of @p value, its doubles through number_text(); without spaces when @p compact (a target's line)."""
    comma, colon = (",", ":") if compact else (", ", ": ")
    if isinstance(value, bool) or value is None:
        return json.dumps(value)
    if isinstance(value, float):
        return number_text(value)
    if isinstance(value, int):
        return str(value)
    if isinstance(value, str):
        return json.dumps(value, ensure_ascii=True)
    if isinstance(value, list):
        return "[" + comma.join(to_json(v, compact) for v in value) + "]"
    if isinstance(value, dict):
        return "{" + comma.join(json.dumps(k) + colon + to_json(v, compact) for k, v in value.items()) + "}"
    fail("cannot write %r" % (value,))
    return None


def coordinates(text):
    """A target's coordinates, each rounded to 15 significant digits."""
    values = [double(v) for v in text.split(",")]
    if len(values) not in (3, 6):
        fail("not a point or a line: %r" % text)
    for v in values:
        if math.isnan(v):
            fail("a NaN coordinate: %r" % text)
    return [math.copysign(float("%.15g" % v), v) for v in values]


def pair(x, y, what):
    """[x, y], or None when both are NaN (a NaN beside a number is refused)."""
    vx, vy = double(x), double(y)
    if math.isnan(vx) and math.isnan(vy):
        return None
    if math.isnan(vx) or math.isnan(vy):
        fail("%s is half NaN: %s, %s" % (what, x, y))
    return [vx, vy]


class Reader:
    def __init__(self):
        self.features = []
        self.feature_index = {}
        self.designs = []
        self.design = None
        self.scenario = None
        self.block = None

    def read(self, path):
        with open(path, encoding="utf-8") as transcript:
            for number, raw in enumerate(transcript, 1):
                line = raw.rstrip("\n")
                if not line:
                    continue
                kind, *fields = line.split("\t")
                try:
                    self.dispatch(kind, fields)
                except SystemExit:
                    raise
                except Exception as error:  # noqa: BLE001 - reported with the line
                    fail("line %d (%r): %s" % (number, line[:80], error))
        if self.scenario is not None:
            fail("the transcript ends inside a scenario")
        if not self.designs:
            fail("no design")

    def feature(self, orientation, description):
        """The index of the feature (@p orientation, @p description), added at its first target."""
        key = (orientation, description)
        if key not in self.feature_index:
            self.feature_index[key] = len(self.features)
            self.features.append([orientation, description])
        return self.feature_index[key]

    def finish_block(self):
        if self.block is not None:
            count = len(self.block["targets"])
            for target in self.block["targets"]:
                for search in target[4]:
                    for index in search:
                        if not -1 <= index < count:
                            fail("a search answer %d out of the block's %d targets" % (index, count))
            self.scenario["blocks"].append(self.block)
            self.block = None

    def dispatch(self, kind, fields):
        if kind == "D":
            source, name = fields
            if source not in ("example", "testrocket"):
                fail("unknown source %r" % source)
            self.design = {"source": source, "name": name, "components": [], "scenarios": []}
            self.designs.append(self.design)
        elif kind == "C":
            index, name = fields
            if int(index) != len(self.design["components"]):
                fail("component %s out of order" % index)
            self.design["components"].append(name)
        elif kind == "S":
            view, rotation = fields
            if view not in VIEWS:
                fail("unknown view %r" % view)
            self.scenario = {"view": VIEWS[view], "rotation": double(rotation), "blocks": []}
        elif kind == "F":
            scale, x, y, width, height = fields
            self.scenario.update({"scale": double(scale), "origin": [int(x), int(y)],
                                  "size": [int(width), int(height)]})
        elif kind == "K":
            cgx, cgy, cpx, cpy = fields
            self.scenario["cg"] = pair(cgx, cgy, "the CG")
            self.scenario["cp"] = pair(cpx, cpy, "the CP")
        elif kind == "I":
            mode, first, second, distance, text = fields
            if mode not in MODES:
                fail("unknown mode %r" % mode)
            self.scenario.setdefault("calipers", {})[mode] = [double(first), double(second), double(distance),
                                                               text]
        elif kind == "B":
            self.finish_block()
            for mode in fields:
                if mode not in MODES:
                    fail("unknown mode %r" % mode)
            if not fields:
                fail("a block of no mode")
            self.block = {"modes": list(fields), "targets": []}
        elif kind == "T":
            if len(fields) not in (7, 9):
                fail("a target of %d fields" % len(fields))
            tree, orientation, description, coords, pixel_x, pixel_y, searches = fields[:7]
            if orientation not in ORIENTATIONS:
                fail("unknown orientation %r" % orientation)
            if int(tree) >= len(self.design["components"]):
                fail("no component %s" % tree)
            answers = [[int(i) for i in search.split(",")] for search in searches.split(";")]
            if len(answers) != len(self.block["modes"]) or any(len(a) != 2 for a in answers):
                fail("searches %r for the modes %s" % (searches, self.block["modes"]))
            target = [int(tree), self.feature(orientation, description), coordinates(coords),
                      [int(pixel_x), int(pixel_y)], answers]
            if len(fields) == 9:
                bug, openrocket = fields[7:]
                if int(bug) not in BUGS:
                    fail("unknown bug %s" % bug)
                java = coordinates(openrocket)
                if len(java) != len(target[2]):
                    fail("OpenRocket's target is of another type")
                target.append({"bug": int(bug), "openrocket": java})
            self.block["targets"].append(target)
        elif kind == "E":
            self.finish_block()
            for key in ("scale", "cg", "calipers"):
                if key not in self.scenario:
                    fail("a scenario without %s" % key)
            if sorted(self.scenario["calipers"]) != sorted(MODES):
                fail("a scenario without both modes' calipers")
            served = [mode for block in self.scenario["blocks"] for mode in block["modes"]]
            if sorted(served) != sorted(MODES):
                fail("a scenario whose blocks serve %s" % served)
            self.design["scenarios"].append(self.scenario)
            self.scenario = None
        else:
            fail("unknown line kind %r" % kind)


SCENARIO_KEYS = ["view", "rotation", "scale", "origin", "size", "cg", "cp", "calipers"]


def write_document(path, head, reader):
    lines = ["{"]
    for key, value in head.items():
        lines.append(" {}: {},".format(json.dumps(key), to_json(value)))
    lines.append(' "features": [')
    for i, feature in enumerate(reader.features):
        lines.append("  " + to_json(feature) + ("," if i + 1 < len(reader.features) else ""))
    lines.append(" ],")
    lines.append(' "designs": [')
    for i, design in enumerate(reader.designs):
        lines.append("  {")
        for key in ("source", "name", "components"):
            lines.append("   {}: {},".format(json.dumps(key), to_json(design[key])))
        lines.append('   "scenarios": [')
        for j, scenario in enumerate(design["scenarios"]):
            lines.append("    {")
            for key in SCENARIO_KEYS:
                lines.append("     {}: {},".format(json.dumps(key), to_json(scenario[key])))
            lines.append('     "blocks": [')
            blocks = scenario["blocks"]
            for k, block in enumerate(blocks):
                lines.append('      {{"modes": {}, "targets": ['.format(to_json(block["modes"])))
                targets = block["targets"]
                for m, target in enumerate(targets):
                    lines.append(to_json(target, True) + ("," if m + 1 < len(targets) else ""))
                lines.append("      ]}" + ("," if k + 1 < len(blocks) else ""))
            lines.append("     ]")
            lines.append("    }" + ("," if j + 1 < len(design["scenarios"]) else ""))
        lines.append("   ]")
        lines.append("  }" + ("," if i + 1 < len(reader.designs) else ""))
    lines.append(" ]")
    lines.append("}")
    text = "\n".join(lines) + "\n"
    json.loads(text)  # well-formed
    with open(path, "w", encoding="utf-8", newline="\n") as out:
        out.write(text)


def main():
    if len(sys.argv) != 4:
        fail("usage: gen_caliper_snap_pins.py TRANSCRIPT OUTPUT COMMIT")
    transcript, output, commit = sys.argv[1:]
    reader = Reader()
    reader.read(transcript)
    head = {
        "schema": "calipers",
        "schemaVersion": SCHEMA_VERSION,
        "generator": "tools/openrocket-gui-pins/generate.sh calipers (CaliperSnapProbe)",
        "openrocket": {"commit": commit},
    }
    write_document(output, head, reader)


if __name__ == "__main__":
    main()
