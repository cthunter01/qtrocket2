#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/scale-dialog/scale-dialog.json from ScaleDialogProbe's transcript (see the probe's
class comment for its lines, cases.txt for the cases and README.md, "scale-dialog", for the table).

The table holds, for each case of cases.txt, OpenRocket's scale dialog on a loaded and settled design: the selection,
the dialog's title and window options, its walk, its state when it opens and after each step, the diameters its
initial size reads (with the initial size of QtRocket's fix of OpenRocket bug 71), the events of Scale or Cancel, the
document's undo state before and after, the fin sets' tabs before and after, the lines of the save the click changed
and what the document's Undo gave back. Every double is the probe's Double.toHexString, written as the shortest text
that reads back as that double.

The walks share their lines: "lines" lists every distinct walk line once, in the order of its first appearance, and
a case's "walk" is the indices of its lines. One case per block of lines, one change per line.

usage: gen_scale_dialog_pins.py TRANSCRIPT OUTPUT COMMIT
"""
import json
import sys

SCHEMA_VERSION = 1


def fail(message):
    raise SystemExit("gen_scale_dialog_pins.py: " + message)


def unescape(text):
    """The probe's esc() undone: \\\\, \\n and \\t; <null> is None."""
    if text == "<null>":
        return None
    out = []
    i = 0
    while i < len(text):
        c = text[i]
        if c == "\\" and i + 1 < len(text):
            n = text[i + 1]
            out.append({"\\": "\\", "n": "\n", "t": "\t"}.get(n))
            if out[-1] is None:
                fail("unknown escape \\%s in %r" % (n, text))
            i += 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


def boolean(text):
    if text not in ("true", "false"):
        fail("not a boolean: %r" % text)
    return text == "true"


def double(text):
    """A Double.toHexString of the probe (a finite double)."""
    try:
        value = float.fromhex(text)
    except ValueError:
        fail("not a hexadecimal double: %r" % text)
    if value != value or value in (float("inf"), float("-inf")):
        fail("not a finite double: %r" % text)
    return value


def component_path(text):
    """A path of the probe (unescaped first): names joined by '/', '\\' escaping '\\', '/' and '#', a later child of
    its name with "#<occurrence>"; as the GUI reference's paths are written, a name or {"name", "occurrence"}."""
    elements = []
    if text == "":
        return elements
    name = []
    occurrence = None
    i = 0
    while True:
        c = text[i] if i < len(text) else None
        if c is None or c == "/":
            if occurrence is None:
                elements.append("".join(name))
            else:
                if not occurrence.isdigit() or int(occurrence) < 2:
                    fail("not an occurrence: %r in %r" % (occurrence, text))
                elements.append({"name": "".join(name), "occurrence": int(occurrence)})
            if c is None:
                return elements
            name = []
            occurrence = None
        elif c == "\\":
            if i + 1 >= len(text) or text[i + 1] not in "\\/#" or occurrence is not None:
                fail("a broken escape in the path %r" % text)
            name.append(text[i + 1])
            i += 1
        elif c == "#":
            if occurrence is not None:
                fail("two occurrences in the path %r" % text)
            occurrence = ""
        elif occurrence is not None:
            occurrence += c
        else:
            name.append(c)
        i += 1


def undo_state(fields):
    """An UNDO line's fields after "before"/"after"."""
    if len(fields) != 10:
        fail("an UNDO line of %d fields" % len(fields))
    position, descriptions, next_description, stored, clean, saved, undo, undo_text, redo, redo_text = fields
    return {
        "position": int(position),
        # The descriptions are joined by "|" with each escaped; a description holds no "|" in these cases.
        "descriptions": [unescape(d) for d in descriptions.split("|")],
        "next": unescape(next_description),
        "stored": unescape(stored),
        "clean": boolean(clean),
        "saved": boolean(saved),
        "undoAvailable": boolean(undo),
        "undoDescription": unescape(undo_text),
        "redoAvailable": boolean(redo),
        "redoDescription": unescape(redo_text),
    }


def fin(fields):
    """A FIN line's fields after "before"/"after"."""
    if len(fields) != 9:
        fail("a FIN line of %d fields" % len(fields))
    path, length, offset, method, front, trailing, height, tab_length, thickness = fields
    return {
        "path": component_path(unescape(path)),
        "length": double(length),
        "tabOffset": double(offset),
        "tabOffsetMethod": method,
        "tabFrontEdge": double(front),
        "tabTrailingEdge": double(trailing),
        "tabHeight": double(height),
        "tabLength": double(tab_length),
        "thickness": double(thickness),
    }


def change(fields):
    sign, number, text = fields
    if sign not in ("-", "+"):
        fail("not a change's sign: %r" % sign)
    return [sign, int(number), unescape(text)]


def dialog_state(fields):
    """A STATE line's fields after its phase."""
    if len(fields) != 16:
        fail("a STATE line of %d fields" % len(fields))
    (options, selected, from_value, to_value, multiplier, from_text, to_text, multiplier_text, from_unit, to_unit,
     multiplier_unit, slider, mass_enabled, mass_selected, offsets_enabled, offsets_selected) = fields
    return {
        "options": unescape(options).split("|"),
        "selected": unescape(selected),
        "from": double(from_value),
        "to": double(to_value),
        "multiplier": double(multiplier),
        "fromText": unescape(from_text),
        "toText": unescape(to_text),
        "multiplierText": unescape(multiplier_text),
        "fromUnit": unescape(from_unit),
        "toUnit": unescape(to_unit),
        "multiplierUnit": unescape(multiplier_unit),
        "slider": int(slider),
        "scaleMass": {"enabled": boolean(mass_enabled), "selected": boolean(mass_selected)},
        "scaleOffsets": {"enabled": boolean(offsets_enabled), "selected": boolean(offsets_selected)},
    }


class Reader:
    def __init__(self):
        self.cases = []
        self.case = None
        self.lines = []
        self.line_index = {}

    def line_id(self, text):
        if text not in self.line_index:
            self.line_index[text] = len(self.lines)
            self.lines.append(text)
        return self.line_index[text]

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
        if self.case is not None:
            fail("the transcript ends inside the case %s" % self.case["id"])
        if not self.cases:
            fail("no case")

    def finish(self):
        case = self.case
        steps = case["steps"]
        if len(case["states"]) != len(steps):
            fail("%s: %d states for %d steps" % (case["id"], len(case["states"]), len(steps)))
        for key in ("title", "fixedInitialSize", "undoBefore", "undoAfter"):
            if key not in case:
                fail("the case %s has no %s" % (case["id"], key))
        if len(case["finsBefore"]) != len(case["finsAfter"]):
            fail("%s: not the same fin sets before and after" % case["id"])
        if case["undone"] is not None and len(case["undone"]) != case.pop("undoneCount"):
            fail("%s: UNDONE does not count its changes" % case["id"])
        case.pop("undoneCount", None)
        self.cases.append(case)
        self.case = None

    def dispatch(self, kind, fields):
        if kind == "CASE":
            if self.case is not None:
                fail("a case inside the case %s" % self.case["id"])
            case_id, case_kind, file, only_selection, steps = fields
            if any(c["id"] == case_id for c in self.cases):
                fail("two cases %s" % case_id)
            self.case = {"id": case_id, "kind": case_kind, "file": unescape(file),
                         "onlySelection": boolean(only_selection), "steps": unescape(steps).split(";"),
                         "selection": [], "walk": [], "diameters": [], "states": [], "events": [],
                         "finsBefore": [], "finsAfter": [], "changes": [], "undone": None}
            return
        case = self.case
        if case is None:
            fail("a %s line outside a case" % kind)
        if kind == "END":
            self.finish()
        elif kind == "SELECT":
            (path,) = fields
            case["selection"].append(component_path(unescape(path)))
        elif kind == "FIN":
            key = {"before": "finsBefore", "after": "finsAfter"}[fields[0]]
            case[key].append(fin(fields[1:]))
        elif kind == "SYM":
            path, diameter = fields
            case["diameters"].append({"path": component_path(unescape(path)), "diameter": double(diameter)})
        elif kind == "FIXED":
            (size,) = fields
            case["fixedInitialSize"] = double(size)
        elif kind == "UNDO":
            key = {"before": "undoBefore", "after": "undoAfter"}[fields[0]]
            case[key] = undo_state(fields[1:])
        elif kind == "TITLE":
            title, modality, close, default, escape = fields
            case["title"] = unescape(title)
            case["modality"] = modality
            case["closeOperation"] = close
            case["defaultButton"] = unescape(default)
            case["escape"] = unescape(escape)
        elif kind == "W":
            (text,) = fields
            case["walk"].append(self.line_id(unescape(text)))
        elif kind == "STATE":
            phase = fields[0]
            expected = "initial" if not case["states"] else str(len(case["states"]) - 1)
            if phase != expected:
                fail("%s: the state %s out of order" % (case["id"], phase))
            case["states"].append(dialog_state(fields[1:]))
        elif kind == "STEP":
            index, step = fields
            if int(index) != len(case["states"]) - 1 or unescape(step) != case["steps"][int(index)]:
                fail("%s: the step %s out of order" % (case["id"], index))
        elif kind == "EVENT":
            event_type, source = fields
            case["events"].append({"type": int(event_type), "source": unescape(source)})
        elif kind == "CHANGE":
            case["changes"].append(change(fields))
        elif kind == "UNDONE":
            (count,) = fields
            case["undone"] = []
            case["undoneCount"] = int(count)
        elif kind == "UNDONE-CHANGE":
            if case["undone"] is None:
                fail("%s: UNDONE-CHANGE before UNDONE" % case["id"])
            case["undone"].append(change(fields))
        else:
            fail("unknown line kind %r" % kind)


def to_json(value):
    return json.dumps(value, ensure_ascii=True, separators=(", ", ": "), allow_nan=False)


# The members of a case in the table's order; each on a line of its own, but the lists of changes, one per line.
CASE_KEYS = ["id", "kind", "file", "onlySelection", "steps", "selection", "title", "modality", "closeOperation",
             "defaultButton", "escape", "walk", "diameters", "fixedInitialSize", "states", "events", "undoBefore",
             "undoAfter", "finsBefore", "finsAfter", "changes", "undone"]
LISTED_KEYS = {"states", "diameters", "finsBefore", "finsAfter", "changes", "undone"}


def write_document(path, head, reader):
    lines = ["{"]
    for key, value in head.items():
        lines.append(" {}: {},".format(json.dumps(key), to_json(value)))
    lines.append(' "lines": [')
    for i, text in enumerate(reader.lines):
        lines.append("  " + to_json(text) + ("," if i + 1 < len(reader.lines) else ""))
    lines.append(" ],")
    lines.append(' "cases": [')
    for i, case in enumerate(reader.cases):
        if set(case) != set(CASE_KEYS):
            fail("%s: the members %s" % (case["id"], sorted(set(case) ^ set(CASE_KEYS))))
        lines.append("  {")
        for k, key in enumerate(CASE_KEYS):
            comma = "," if k + 1 < len(CASE_KEYS) else ""
            value = case[key]
            if key in LISTED_KEYS and value:
                lines.append("   {}: [".format(json.dumps(key)))
                for j, item in enumerate(value):
                    lines.append("    " + to_json(item) + ("," if j + 1 < len(value) else ""))
                lines.append("   ]" + comma)
            else:
                lines.append("   {}: {}{}".format(json.dumps(key), to_json(value), comma))
        lines.append("  }" + ("," if i + 1 < len(reader.cases) else ""))
    lines.append(" ]")
    lines.append("}")
    text = "\n".join(lines) + "\n"
    json.loads(text)  # well-formed
    with open(path, "w", encoding="utf-8", newline="\n") as out:
        out.write(text)


def main():
    if len(sys.argv) != 4:
        fail("usage: gen_scale_dialog_pins.py TRANSCRIPT OUTPUT COMMIT")
    transcript, output, commit = sys.argv[1:]
    reader = Reader()
    reader.read(transcript)
    head = {
        "schema": "scale-dialog",
        "schemaVersion": SCHEMA_VERSION,
        "generator": "tools/openrocket-gui-pins/generate.sh scale-dialog (ScaleDialogProbe)",
        "openrocket": {"commit": commit},
    }
    write_document(output, head, reader)


if __name__ == "__main__":
    main()
