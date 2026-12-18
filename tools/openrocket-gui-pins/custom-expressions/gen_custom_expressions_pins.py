#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/custom-expressions/custom-expressions.json from the transcript of
CustomExpressionsDialogProbe (see its class comment for the records, and README.md, "custom-expressions", for the
table), next to the design files the probe saved there.

The table holds what OpenRocket's Custom Expressions dialog shows over three designs that OpenRocket made and saved
itself (the probe's .ork files beside the table, each the document of OpenRocket's archive as a plain .ork file, with
the decal images it names in decals/): "dialog" (the title, the modality, the close operation, the rows panel's tool
tip and the three buttons with their tool tips; the same for every design), and per design ("designs", in the probe's
order) its file, the archive's entries, the rocket's name, the number of simulations, its expressions as OpenRocket
loaded them, the dialog's rows (the labels' texts, the unit selector's text and units, the Up, Down, Edit and Delete
buttons' tool tips and whether they are shown) and the Expression Builder of each row (its texts, LEDs and buttons). For
the design whose first simulation the probe ran ("run"), the types of the flight (name, symbol, default unit, units,
group, in FlightDataBranch.getTypes()' order), as the plot tab's X axis box holds them (its model's order and its
popup's groups) and as the export tab lists them (name, tick, unit).

The generator checks the records against each other (every design's dialog the same; a row and a builder per
expression, their texts the expression's; the run's types once each, every expression's type in the group Custom, the
plot box and the export the run's types) and writes them; it writes no number but the counts.

usage: gen_custom_expressions_pins.py TRANSCRIPT OUTPUT COMMIT
"""
import pathlib
import sys

sys.dont_write_bytecode = True  # no __pycache__ in the repository
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "shared"))

from annotated_json import Num, parse, write_json  # noqa: E402 - shared/annotated_json.py

SCHEMA_VERSION = 1
GENERATOR = "tools/openrocket-gui-pins/generate.sh custom-expressions (CustomExpressionsDialogProbe)"
DESIGNS = ("builder-probe", "simple-model-rocket", "unparsable")
RUN_DESIGN = "simple-model-rocket"
BUTTONS = ("up", "down", "edit", "delete")

EXPANDED = {
    (),
    ("dialog",), ("dialog", "buttons"),
    ("designs",), ("designs", "[]"), ("designs", "[]", "expressions"), ("designs", "[]", "rows"),
    ("designs", "[]", "builders"),
    ("designs", "[]", "run"), ("designs", "[]", "run", "types"), ("designs", "[]", "run", "plot"),
    ("designs", "[]", "run", "plot", "domainGroups"), ("designs", "[]", "run", "export"),
}


def fail(message):
    raise SystemExit("gen_custom_expressions_pins.py: " + message)


def records(path):
    """The records of the transcript: (line number, kind, parsed JSON)."""
    result = []
    with open(path, encoding="utf-8") as transcript:
        for number, line in enumerate(transcript, 1):
            line = line.rstrip("\n")
            if not line:
                continue
            kind, _, text = line.partition("\t")
            result.append((number, kind, parse(text)))
    return result


def require(where, record, keys):
    """@p record with exactly @p keys (a missing optional text is null)."""
    missing = [k for k in keys if k not in record and k not in ("tip",)]
    extra = [k for k in record if k not in keys]
    if missing or extra:
        fail("%s: keys %s missing, %s unexpected" % (where, missing, extra))
    return {k: record.get(k) for k in keys}


def dialog_of(where, record):
    dialog = require(where, record, ("title", "modality", "defaultClose", "rowsTip", "buttons"))
    dialog["defaultClose"] = Num(str(record["defaultClose"]))
    dialog["buttons"] = [require(where, b, ("text", "tip")) for b in record["buttons"]]
    if [b["text"] for b in dialog["buttons"]] != ["New expression", "Import", "Close"]:
        fail("%s: not the buttons New expression, Import and Close" % where)
    return dialog


def row_of(where, record, expression, index, count):
    row = require(where, record, ("nameLabel", "name", "symbolLabel", "symbol", "unitLabel", "unit", "units")
                  + BUTTONS)
    for button in BUTTONS:
        row[button] = require(where, record[button], ("tip", "visible"))
    if row["name"] != " %s " % expression["name"] or row["symbol"] != " %s " % expression["symbol"]:
        fail("%s: the row does not show its expression's name and symbol" % where)
    if row["up"]["visible"] != (index != 0) or row["down"]["visible"] != (index != count - 1):
        fail("%s: Up or Down is not shown as CustomExpressionPanel.updateExpressions() shows it" % where)
    if row["unit"] not in row["units"]:
        fail("%s: the unit selector shows a unit that is not its group's" % where)
    return row


def builder_of(where, record, expression, index):
    builder = require(where, record, ("row", "title", "modality", "labels", "fields", "leds", "ledTips", "buttons"))
    if str(record["row"]) != str(index):
        fail("%s: the builder of row %s, not %d" % (where, record["row"], index))
    builder["row"] = Num(str(index))
    builder["leds"] = require(where, record["leds"], ("name", "unit", "expression"))
    for led in builder["leds"].values():
        if led not in ("OK", "Bad"):
            fail("%s: an LED is %r" % (where, led))
    builder["buttons"] = [require(where, b, ("text", "enabled")) for b in record["buttons"]]
    fields = [expression["name"], expression["symbol"], expression["unit"], expression["expression"]]
    if builder["fields"] != fields:
        fail("%s: the fields are not the expression's" % where)
    ok = [b for b in builder["buttons"] if b["text"] == "OK"]
    leds_ok = all(led == "OK" for led in builder["leds"].values())
    if len(ok) != 1 or ok[0]["enabled"] != leds_ok:
        fail("%s: OK is not enabled exactly when every LED is green (updateOK())" % where)
    return builder


def run_of(where, types, plot, export, expressions):
    run = require(where, types, ("simulation", "branches", "types"))
    run["branches"] = Num(str(types["branches"]))
    run["types"] = [require(where, t, ("name", "symbol", "unit", "units", "group")) for t in types["types"]]
    names = [t["name"] for t in run["types"]]
    if len(set(n.lower() for n in names)) != len(names):
        fail("%s: a type twice" % where)
    custom = [t["name"] for t in run["types"] if t["group"] == "Custom"]
    for expression in expressions:
        if expression["name"] not in custom:
            fail("%s: no type of the expression %r in the group Custom" % (where, expression["name"]))
    run["plot"] = require(where, plot, ("domain", "rowTypes", "domainGroups"))
    run["plot"]["domainGroups"] = [require(where, g, ("group", "items")) for g in plot["domainGroups"]]
    if sorted(plot["domain"]) != sorted(names) or plot["rowTypes"] != plot["domain"]:
        fail("%s: the plot tab's boxes do not hold the run's types" % where)
    grouped = [item for g in plot["domainGroups"] for item in g["items"]]
    if sorted(grouped) != sorted(names):
        fail("%s: the popup's groups do not hold the run's types" % where)
    run["export"] = [require(where, r, ("name", "selected", "unit")) for r in export["rows"]]
    if [r["name"] for r in run["export"]] != names:
        fail("%s: the export does not list the run's types in their order" % where)
    for row, type_ in zip(run["export"], run["types"]):
        if row["unit"] != type_["unit"]:
            fail("%s: the export's unit of %r is not its type's default unit" % (where, row["name"]))
    return run


def read_designs(path):
    dialog = None
    designs = []
    current = None
    pending = {}
    for number, kind, record in records(path):
        where = "line %d (%s)" % (number, kind)
        if kind == "DESIGN":
            if current is not None:
                fail("%s: the design %r did not end" % (where, current["name"]))
            current = require(where, record, ("name", "file", "entries", "rocket", "simulations"))
            current["simulations"] = Num(str(record["simulations"]))
            current["expressions"] = []
            current["rows"] = []
            current["builders"] = []
            pending = {}
            continue
        if current is None:
            fail("%s: outside a design" % where)
        if kind == "EXPRESSION":
            current["expressions"].append(require(where, record, ("name", "symbol", "unit", "expression")))
        elif kind == "DIALOG":
            facts = dialog_of(where, record)
            if dialog is None:
                dialog = facts
            elif facts != dialog:
                fail("%s: the dialog of %r is not the first design's" % (where, current["name"]))
        elif kind == "ROW":
            index = len(current["rows"])
            expressions = current["expressions"]
            if index >= len(expressions):
                fail("%s: more rows than expressions" % where)
            current["rows"].append(row_of(where, record, expressions[index], index, len(expressions)))
        elif kind == "BUILDER":
            index = len(current["builders"])
            if index >= len(current["expressions"]):
                fail("%s: more builders than expressions" % where)
            current["builders"].append(builder_of(where, record, current["expressions"][index], index))
        elif kind in ("TYPES", "PLOT", "EXPORT"):
            pending[kind] = record
        elif kind == "END":
            if record.get("name") != current["name"]:
                fail("%s: the end of %r, not of %r" % (where, record.get("name"), current["name"]))
            count = len(current["expressions"])
            if len(current["rows"]) != count or len(current["builders"]) != count:
                fail("%s: %r has %d expressions, %d rows and %d builders" % (
                    where, current["name"], count, len(current["rows"]), len(current["builders"])))
            if current["name"] == RUN_DESIGN:
                if sorted(pending) != ["EXPORT", "PLOT", "TYPES"]:
                    fail("%s: the run of %r is not complete" % (where, current["name"]))
                current["run"] = run_of(where, pending["TYPES"], pending["PLOT"], pending["EXPORT"],
                                        current["expressions"])
            elif pending:
                fail("%s: %r was run" % (where, current["name"]))
            designs.append(current)
            current = None
        else:
            fail("%s: unknown record" % where)
    if current is not None:
        fail("the transcript ends inside the design %r" % current["name"])
    if tuple(d["name"] for d in designs) != DESIGNS:
        fail("the designs are %s, not %s" % ([d["name"] for d in designs], list(DESIGNS)))
    return dialog, designs


def main():
    if len(sys.argv) != 4:
        fail("usage: gen_custom_expressions_pins.py TRANSCRIPT OUTPUT COMMIT")
    transcript, output, commit = sys.argv[1:]
    dialog, designs = read_designs(transcript)
    directory = pathlib.Path(output).parent
    for design in designs:
        if not (directory / design["file"]).is_file():
            fail("the probe did not write %s" % design["file"])
    document = {
        "schema": "custom-expressions",
        "schemaVersion": Num(str(SCHEMA_VERSION)),
        "generator": GENERATOR,
        "openrocket": {"commit": commit},
        "dialog": dialog,
        "designs": designs,
    }
    write_json(pathlib.Path(output), document, lambda path: path in EXPANDED)
    print("gen_custom_expressions_pins.py: %d designs, %d expressions" % (
        len(designs), sum(len(d["expressions"]) for d in designs)), file=sys.stderr)


if __name__ == "__main__":
    main()
