#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/component-analysis/component-analysis.json from the transcript of
ComponentAnalysisDialogProbe (see its class comment for the records, and README.md, "component-analysis", for the
table).

The table holds what OpenRocket's component analysis dialog shows over each example design, as its widgets show it:
"dialog" (the title, the tabs, the buttons, the General tab's labels, the tables' tabs and their headers with their
tool tips; the same for every design), and per design ("designs", in designs.py's order) the General tab at the three
sets of conditions of the core's component analysis goldens ("sets": "worst", the dialog as it opens; "fixed" and
"supersonic", the conditions typed into its spinners): its four rows (the spinner's text and the unit), Worst, the
warnings, the stages, the configuration, the reference length and area, and its three tables ("stability", "drag",
"roll"), each row's cells as their renderers show them, the Component cell's hierarchy depth and icon, the cells drawn
in bold or striped and, for the drag table, each cell's background; then the Plot / Export tab as it opens
("plotExport").

The numbers behind the tables are the core goldens' (tests/data/goldens/analysis/component-analysis/, the family
component-analysis of tools/openrocket-analysis): the generator checks every number the probe read from the dialog's
lists (the wind direction, the reference length and area, every row's values and its name, the warnings) against the
golden of the design and the set, bit for bit, and writes none of them. It then checks that each cell's text is what
Java's formats give that number (DecimalFormat "0.###", HALF_EVEN; the drag table's share String.format("%.0f"),
HALF_UP; the masses in grams and the lengths in centimetres: Unit.toUnit(), a division), and gives a cell whose
number lies within the goldens' tolerance (a relative 1e-9, an absolute 1e-15) of another text the texts it could
show there: "alternatives": {"<column>": [texts]}, which a comparison accepts in place of the cell's text.

usage: gen_component_analysis_pins.py TRANSCRIPT GOLDENS OUTPUT COMMIT
"""
import decimal
import json
import math
import pathlib
import sys

sys.dont_write_bytecode = True  # no __pycache__ in the repository
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "shared"))

from annotated_json import Num, parse, write_json  # noqa: E402 - shared/annotated_json.py

SCHEMA_VERSION = 1
GENERATOR = "tools/openrocket-gui-pins/generate.sh component-analysis (ComponentAnalysisDialogProbe)"
SETS = ("worst", "fixed", "supersonic")
TABLES = ("stability", "drag", "roll")
RELATIVE = 1e-9  # GoldenComponentAnalysisChecks.h's kGoldenCARelative
ZERO_FLOOR = 1e-15  # kGoldenCAZeroFloor
NO_WARNINGS = '<html><i><font color="gray">No warnings.</font></i>'
GRAM = 0.001  # the default mass unit's multiplier
CENTIMETRE = 0.01  # the default length unit's

EXPANDED = {
    (),
    ("dialog",), ("dialog", "tables"),
    ("designs",), ("designs", "[]"), ("designs", "[]", "sets"), ("designs", "[]", "sets", "[]"),
    ("designs", "[]", "sets", "[]", "tables"),
    ("designs", "[]", "sets", "[]", "tables", "stability"),
    ("designs", "[]", "sets", "[]", "tables", "drag"),
    ("designs", "[]", "sets", "[]", "tables", "roll"),
    ("designs", "[]", "plotExport"), ("designs", "[]", "plotExport", "exportRows"),
}


def fail(message):
    raise SystemExit("gen_component_analysis_pins.py: " + message)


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


def number(value):
    """A number of a transcript or a golden (a Num, a JSON number, or "NaN", "Infinity", "-Infinity") as a float."""
    if isinstance(value, str) and value in ("NaN", "Infinity", "-Infinity"):
        return float(value)
    if isinstance(value, (Num, int, float)):
        return float(value)
    fail("not a number: %r" % (value,))
    return None


def same(a, b):
    """Whether two numbers are the same double (NaN equal to NaN)."""
    x, y = number(a), number(b)
    if math.isnan(x) or math.isnan(y):
        return math.isnan(x) and math.isnan(y)
    return x == y and math.copysign(1, x) == math.copysign(1, y)


# ------------------------------------------------------------------------------------ Java's formats

def decimal_format(value, places=3):
    """Java's DecimalFormat("0." + "#" * places).format(value): HALF_EVEN on the exact double, "-0" for a negative
    value that rounds to zero, "NaN" and the infinity sign."""
    if math.isnan(value):
        return "NaN"
    if math.isinf(value):
        return ("-" if value < 0 else "") + "\u221e"
    exact = decimal.Decimal(value)
    rounded = abs(exact).quantize(decimal.Decimal(1).scaleb(-places), rounding=decimal.ROUND_HALF_EVEN)
    text = format(rounded, "f")
    if "." in text:
        text = text.rstrip("0").rstrip(".")
    negative = math.copysign(1, value) < 0
    return ("-" if negative else "") + text


def percent(value):
    """Java's String.format("%.0f", value): HALF_UP on the digits of Double.toString()."""
    if math.isnan(value) or math.isinf(value):
        return "NaN" if math.isnan(value) else ("-" if value < 0 else "") + "Infinity"
    rounded = abs(decimal.Decimal(repr(value))).quantize(decimal.Decimal(1), rounding=decimal.ROUND_HALF_UP)
    negative = math.copysign(1, value) < 0
    return ("-" if negative else "") + format(rounded, "f")


def nearby(value):
    """@p value and the doubles at the ends of the goldens' tolerance around it; an exact zero (a value no arithmetic
    rounded: a component without a CP, a fin set without a cant) alone."""
    if math.isnan(value) or math.isinf(value) or value == 0:
        return [value]
    delta = max(abs(value) * RELATIVE, ZERO_FLOOR)
    return [value - delta, value, value + delta]


def texts_near(value, format_text):
    """The texts @p format_text gives the numbers within the tolerance of @p value, @p value's first."""
    texts = [format_text(value)]
    for v in nearby(value):
        text = format_text(v)
        if text not in texts:
            texts.append(text)
    return texts


def drag_texts(cd, total_cd):
    """The texts of a drag cell of @p cd whose share is of @p total_cd (DragCellRenderer.formatDouble())."""
    result = []
    for value_text in texts_near(cd, decimal_format):
        for share_text in texts_near(100 * cd / total_cd, percent):
            text = value_text + "  (" + share_text + "%)"
            if text not in result:
                result.append(text)
    return result


def expected_cells(table, raw, row_index, first_each):
    """Per column after the Component column, the texts the cell can show of @p raw (its own first)."""
    if table == "stability":
        values = [number(raw["each"]) / GRAM, number(raw["all"]) / GRAM, number(raw["cg"]) / CENTIMETRE,
                  number(raw["cp"]) / CENTIMETRE, number(raw["cna"])]
        return [texts_near(v, decimal_format) for v in values]
    if table == "drag":
        cells = [drag_texts(number(raw[k]), first_each) for k in ("pressure", "base", "friction")]
        cells.append([""] if row_index == 0 else texts_near(number(raw["each"]), decimal_format))
        cells.append(drag_texts(number(raw["total"]), first_each))
        return cells
    return [texts_near(number(raw[k]), decimal_format) for k in ("forcing", "damping", "total")]


# ------------------------------------------------------------------------------------ the goldens

def golden_tables(golden, manifest, set_name):
    """The golden tables of @p set_name of the design's selected configuration, and the conditions."""
    if set_name == "supersonic":
        return golden["supersonic"]["tables"], manifest["conditions"]["supersonic"]
    configuration = golden["configurations"][int(golden["selectedIndex"])]
    return configuration[set_name]["tables"], manifest["conditions"][set_name]


def check_general(where, general, tables, conditions, set_name):
    """The General tab's numbers against the golden's."""
    parameters = general["parameters"]
    for key in ("aoa", "mach", "rollRate"):
        if not same(parameters[key], conditions[key]):
            fail("%s: the parameters' %s %s, the golden's %s" % (where, key, parameters[key], conditions[key]))
    theta = tables["theta"]
    if set_name != "worst" and not same(theta, conditions["theta"]):
        fail("%s: the golden's theta %s is not the conditions' %s" % (where, theta, conditions["theta"]))
    if not same(parameters["theta"], theta) or not same(general["conditions"]["theta"], theta):
        fail("%s: the dialog's theta %s, the golden's %s" % (where, parameters["theta"], theta))
    for key in ("refLength", "refArea"):
        if not same(general["conditions"][key], tables[key]):
            fail("%s: the dialog's %s %s, the golden's %s" % (where, key, general["conditions"][key], tables[key]))
    warnings = list(tables["warnings"]) or [NO_WARNINGS]
    if general["warnings"] != warnings:
        fail("%s: the dialog's warnings %s, the golden's %s" % (where, general["warnings"], warnings))
    if general["worst"] != (set_name == "worst"):
        fail("%s: Worst is %s" % (where, general["worst"]))


GOLDEN_KEYS = {
    "stability": ("name", "depth", "motor", "each", "all", "cg", "cp", "cna"),
    "drag": ("name", "pressure", "base", "friction", "each", "total"),
    "roll": ("name", "forcing", "damping", "total"),
}


def check_rows(where, table, rows, golden_rows):
    """A table's rows' names, depths and numbers against the golden's rows (path first)."""
    if len(rows) != len(golden_rows):
        fail("%s: %d rows, the golden's %d" % (where, len(rows), len(golden_rows)))
    for i, (row, golden) in enumerate(zip(rows, golden_rows)):
        expected = dict(zip(GOLDEN_KEYS[table], golden[1:]))
        raw = dict(row["raw"])
        raw["depth"] = row["depth"]
        for key in GOLDEN_KEYS[table]:
            if key in ("name", "motor"):
                ok = raw[key] == expected[key]
            elif key == "depth":
                ok = int(raw[key]) == int(expected[key])
            else:
                ok = same(raw[key], expected[key])
            if not ok:
                fail("%s row %d: %s is %r, the golden's %r" % (where, i, key, raw[key], expected[key]))
        if row["texts"][0] != expected["name"]:
            fail("%s row %d: the Component cell %r, the golden's name %r" % (where, i, row["texts"][0],
                                                                         expected["name"]))


def pinned_row(where, table, row, row_index, first_each):
    """The row as the table holds it: the texts (checked against Java's formats), the alternatives of the risky."""
    cells = expected_cells(table, row["raw"], row_index, first_each)
    alternatives = {}
    for column, texts in enumerate(cells, 1):
        if row["texts"][column] != texts[0]:
            fail("%s row %d column %d: the cell shows %r, Java's format gives %r" % (where, row_index, column,
                                                                                    row["texts"][column], texts[0]))
        if len(texts) > 1:
            alternatives[str(column)] = sorted(texts)
    pinned = {"texts": row["texts"], "depth": row["depth"], "icon": row["icon"], "bold": row["bold"],
              "striped": row["striped"]}
    if table == "drag":
        pinned["background"] = row["background"]
    if alternatives:
        pinned["alternatives"] = alternatives
    return pinned


# ------------------------------------------------------------------------------------ the transcript

def read_designs(path, goldens):
    """The designs of the transcript, checked against the goldens, and the dialog's facts (one for all)."""
    with open(goldens / "manifest.json", encoding="utf-8") as f:
        manifest = parse(f.read())
    items = records(path)
    designs = []
    dialog = None
    risky = 0
    i = 0
    while i < len(items):
        line, kind, record = items[i]
        if kind != "DESIGN":
            fail("line %d: %s where a design starts" % (line, kind))
        name = record["name"]
        golden_input = name.replace("_", "-")
        with open(goldens / (golden_input + ".json"), encoding="utf-8") as f:
            golden = parse(f.read())
        design = {"name": name, "file": record["file"], "goldenInput": golden_input, "rocket": record["rocket"],
                  "sets": []}
        i += 1
        while items[i][1] != "END":
            line, kind, record = items[i]
            if kind == "DIALOG":
                if dialog is None:
                    dialog = record
                elif record != dialog:
                    fail("line %d: %s's dialog differs from the first design's" % (line, name))
                i += 1
            elif kind == "SET":
                set_name = record["set"]
                where = "%s %s" % (name, set_name)
                general = items[i + 1][2]
                if items[i + 1][1] != "GENERAL":
                    fail("line %d: no GENERAL after SET" % line)
                tables, conditions = golden_tables(golden, manifest, set_name)
                check_general(where, general, tables, conditions, set_name)
                i += 2
                pinned_tables = {}
                for table in TABLES:
                    line, kind, record = items[i]
                    if kind != "TABLE" or record["table"] != table:
                        fail("line %d: %s where the table %s starts" % (line, kind, table))
                    rows = []
                    i += 1
                    while items[i][1] == "ROW":
                        rows.append(items[i][2])
                        i += 1
                    if items[i][1] != "ENDTABLE":
                        fail("line %d: %s where the table %s ends" % (items[i][0], items[i][1], table))
                    i += 1
                    check_rows("%s %s" % (where, table), table, rows, tables[table])
                    first_each = number(rows[0]["raw"]["each"]) if table == "drag" and rows else None
                    pinned_tables[table] = [pinned_row("%s %s" % (where, table), table, row, r, first_each)
                                            for r, row in enumerate(rows)]
                    risky += sum(len(row.get("alternatives", {})) for row in pinned_tables[table])
                design["sets"].append({
                    "set": set_name,
                    "general": {
                        "rows": [{"name": r["name"], "text": r["text"], "unit": r["unit"]} for r in general["rows"]],
                        "worst": general["worst"],
                        "warnings": general["warnings"],
                        "stages": general["stages"],
                        "configuration": general["configuration"],
                        "referenceLength": general["referenceLength"],
                        "referenceArea": general["referenceArea"],
                        "analysisTab": general["analysisTab"],
                    },
                    "tables": pinned_tables,
                })
            elif kind == "PLOTEXPORT":
                design["plotExport"] = record
                i += 1
            else:
                fail("line %d: unexpected %s" % (line, kind))
        i += 1
        if [s["set"] for s in design["sets"]] != list(SETS) or "plotExport" not in design:
            fail("%s: the sets %s" % (name, [s["set"] for s in design["sets"]]))
        designs.append(design)
    if len(designs) != 16 or dialog is None:
        fail("%d designs" % len(designs))
    return dialog, designs, risky


def main():
    if len(sys.argv) != 5:
        fail("usage: gen_component_analysis_pins.py TRANSCRIPT GOLDENS OUTPUT COMMIT")
    transcript, goldens, output, commit = sys.argv[1:]
    dialog, designs, risky = read_designs(transcript, pathlib.Path(goldens))
    document = {
        "schema": "component-analysis",
        "schemaVersion": Num(str(SCHEMA_VERSION)),
        "generator": GENERATOR,
        "openrocket": {"commit": commit},
        "dialog": dialog,
        "designs": designs,
    }
    write_json(pathlib.Path(output), document, lambda path: path in EXPANDED)
    print("gen_component_analysis_pins.py: %d designs, %d cells with alternatives" % (len(designs), risky),
          file=sys.stderr)


if __name__ == "__main__":
    main()
