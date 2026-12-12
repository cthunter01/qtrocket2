#!/usr/bin/env python3
"""Turns the transcript of CAPlotsProbe into the core's component analysis plot goldens (see README.md):

    gen_ca_plots.py <transcript> <output directory> <commit> <dirty> <repository>

writes ca-plots.json into the output directory: OpenRocket's component analysis plots (CAPlot over
CAPlotConfiguration) of the 16 example designs, five plots each over a parameter sweep at the component
analysis goldens' fixed conditions, with QtRocket's fixes of OpenRocket bugs 129 and 131 and of the
infinite extremes applied by the probe (README.md, "Where QtRocket's answers are not OpenRocket's").
Every double of the transcript is Java's Double.toHexString; the JSON holds it as the shortest decimal
that reads back as the same double (Python's repr), NaN and the infinities as the strings "NaN",
"Infinity" and "-Infinity" (as the other plot goldens).

The script checks what the tests rely on (check()) and refuses the transcript otherwise. Among the
checks, every value the probe swept is compared, bit for bit, with the component analysis goldens of
tools/openrocket-analysis (tests/data/goldens/analysis/component-analysis/) where they hold it: the
same design, conditions and sweep, so that the two tables describe the same analysis.
"""

import json
import math
import os
import sys

SCHEMA_VERSION = 1

# The plots of every example, in the probe's order.
PLOTS = ["preset", "two-axes", "negative", "roll-damping-over-mach", "roll-rate"]

TOTAL_ROLL = "TOTAL_ROLL_COEFFICIENT"


def fail(message):
    sys.stderr.write("gen_ca_plots.py: error: " + message + "\n")
    sys.exit(1)


def unescape(text):
    """A field of the transcript: \\\\, \\t, \\n and \\r escaped, \\0 for null."""
    if text == "\\0":
        return None
    out = []
    i = 0
    while i < len(text):
        c = text[i]
        if c == "\\" and i + 1 < len(text):
            out.append({"\\": "\\", "t": "\t", "n": "\n", "r": "\r"}[text[i + 1]])
            i += 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


def number(text):
    """A double of the transcript (Double.toHexString, or NaN and the infinities)."""
    if text in ("NaN", "Infinity", "-Infinity"):
        return float(text.replace("Infinity", "inf"))
    return float.fromhex(text)


def numbers(text):
    return [number(v) for v in text.split(",")] if text else []


def axes_of(text):
    return [int(v) for v in text.split(",")] if text else []


def same_double(a, b):
    """Bit for bit, every NaN alike (Double.compare)."""
    if math.isnan(a) or math.isnan(b):
        return math.isnan(a) and math.isnan(b)
    return a == b and math.copysign(1.0, a) == math.copysign(1.0, b)


def same_doubles(a, b):
    return len(a) == len(b) and all(same_double(x, y) for x, y in zip(a, b))


def read_transcript(path):
    meta = None
    conditions = None
    presets = []
    plots = []
    plot = None
    with open(path, encoding="utf-8") as transcript:
        for raw in transcript:
            raw = raw.rstrip("\n")
            if not raw:
                continue
            parts = raw.split("\t")
            tag = parts[0]
            f = [unescape(p) for p in parts[1:]]
            if tag == "META":
                meta = {"openrocket": f[0], "java": f[1]}
            elif tag == "CONDITIONS":
                conditions = {"theta": number(f[0]), "aoa": number(f[1]), "mach": number(f[2]),
                              "rollRate": number(f[3])}
            elif tag == "PRESET":
                presets.append({"name": f[1], "domain": f[2], "domainUnit": f[3], "rows": []})
            elif tag == "PRESET-ROW":
                presets[-1]["rows"].append({"type": f[1], "unit": f[2], "axis": int(f[3]),
                                            "components": None if f[4] == "null" else int(f[4])})
            elif tag == "INPUT":
                current_input = f[0]
            elif tag == "PLOT":
                plot = {"input": current_input, "plot": f[0],
                        "sweep": {"name": f[1], "domain": f[2], "min": number(f[3]), "max": number(f[4]),
                                  "delta": number(f[5]), "points": int(f[6])},
                        "configuration": {"name": f[7], "domainUnit": f[8], "rows": []},
                        "extremes": [], "series": [], "raw": [], "toolTips": []}
                plots.append(plot)
            elif tag == "SWEPT":
                plot["swept"] = numbers(f[0])
            elif tag == "ROW":
                rest = f[4:]
                components = [[rest[k], rest[k + 1]] for k in range(0, len(rest), 2)]
                plot["configuration"]["rows"].append({"type": f[1], "unit": f[2], "axis": int(f[3]),
                                                      "components": components})
            elif tag == "EXTREME":
                plot["extremes"].append({"row": int(f[0]), "path": f[1], "minimum": number(f[2]),
                                         "maximum": number(f[3]), "finiteMinimum": number(f[4]),
                                         "finiteMaximum": number(f[5])})
            elif tag == "AUTO":
                plot["auto"] = axes_of(f[0])
            elif tag == "FILLED":
                plot["filled"] = {"axes": axes_of(f[0]), "left": [number(f[1]), number(f[2])],
                                  "right": [number(f[3]), number(f[4])]}
            elif tag == "TITLE":
                plot["title"] = f[0]
                plot["subtitle"] = f[1]
            elif tag == "DOMAIN":
                plot["domainLabel"] = f[0]
                plot["domainRange"] = [number(f[1]), number(f[2])]
            elif tag == "X":
                plot["x"] = numbers(f[0])
            elif tag == "Y-AXIS":
                plot.setdefault("yAxes", []).append(
                    {"series": int(f[1]), "label": None if f[2] == "-" else f[2],
                     "range": [number(f[3]), number(f[4])]})
            elif tag == "SERIES":
                plot["series"].append({"name": f[2], "axis": int(f[1]), "row": int(f[4]), "component": int(f[5]),
                                       "path": f[6], "legendKey": f[3], "unit": f[7], "colorIndex": int(f[8]),
                                       "points": int(f[9]), "index": int(f[0])})
            elif tag == "Y":
                plot["series"][-1]["y"] = numbers(f[0])
            elif tag == "RAW":
                plot["raw"].append(numbers(f[0]))
            elif tag == "TOOLTIP":
                plot["toolTips"].append([int(f[0]), int(f[1]), f[2], f[3] == "risky"])
            elif tag == "LEGEND":
                plot["legend"] = [[f[k], f[k + 1]] for k in range(0, len(f), 2)]
            elif tag == "DRAW":
                plot["draw"] = f[0]
            elif tag == "JAVA-FILLED":
                plot["javaFilled"] = {"axes": axes_of(f[0]), "left": [number(f[1]), number(f[2])],
                                      "right": [number(f[3]), number(f[4])]}
            elif tag == "JAVA-DRAW":
                plot["javaDraw"] = f[0]
            elif tag == "END":
                pass
            else:
                fail("unknown record: " + raw[:80])
    if meta is None or conditions is None:
        fail("the transcript has no META or CONDITIONS record")
    return meta, conditions, presets, plots


def same_axes(a, b):
    return (a["axes"] == b["axes"] and same_doubles(a["left"], b["left"])
            and same_doubles(a["right"], b["right"]))


def fixes_of(plot):
    """The fixes of QtRocket that change something of @p plot against OpenRocket: "129" (a row of the total
    roll coefficient: the sweep's forcing less the damping), "131" (a row whose components' maxima are all
    negative), "131-nan" (a component with NaN extremes in a row with numbers) and "infinite-extreme" (a
    component with an infinite running extreme)."""
    fixes = set()
    rows = plot["configuration"]["rows"]
    for index, row in enumerate(rows):
        extremes = [e for e in plot["extremes"] if e["row"] == index]
        if row["type"] == TOTAL_ROLL:
            fixes.add("129")
        maxima = [e["maximum"] for e in extremes if not math.isnan(e["maximum"])]
        if maxima and all(m < 0 for m in maxima):
            fixes.add("131")
        nan = [e for e in extremes if math.isnan(e["minimum"]) or math.isnan(e["maximum"])]
        if nan and len(nan) < len(extremes):
            fixes.add("131-nan")
        if any(math.isinf(e["minimum"]) or math.isinf(e["maximum"]) for e in extremes):
            fixes.add("infinite-extreme")
    return sorted(fixes)


def check(conditions, presets, plots, repo):
    if len(presets) != 1 or len(presets[0]["rows"]) != 1:
        fail("OpenRocket's presets are not the one preset of one row")
    inputs = []
    for plot in plots:
        if not inputs or inputs[-1] != plot["input"]:
            inputs.append(plot["input"])
    if len(inputs) != 16:
        fail("the transcript has {} examples, not 16".format(len(inputs)))
    for name in inputs:
        if [p["plot"] for p in plots if p["input"] == name] != PLOTS:
            fail(name + ": the plots are not " + " ".join(PLOTS))
    manifest = analysis_manifest(repo)
    fixed = manifest["conditions"]["fixed"]
    for key in ("theta", "aoa", "mach", "rollRate"):
        if not same_double(conditions[key], fixed[key]):
            fail("the conditions are not the component analysis goldens' fixed ones: " + key)
    for plot in plots:
        where = plot["input"] + " " + plot["plot"]
        if plot.get("draw") != "ok":
            fail(where + ": QtRocket's chart does not draw: " + str(plot.get("draw")))
        if plot["filled"]["axes"] != plot["auto"]:
            fail(where + ": the filled axes are not the automatic ones")
        for axis in ("left", "right"):
            if any(math.isinf(v) for v in plot["filled"][axis]):
                fail(where + ": an infinite range")
        if len(plot["x"]) != plot["sweep"]["points"]:
            fail(where + ": " + str(len(plot["x"])) + " domain values")
        for index, series in enumerate(plot["series"]):
            if series["index"] != index or series["colorIndex"] != index:
                fail(where + ": series " + str(index) + " is not in the palette colour of its place")
            if len(series["y"]) != series["points"] or series["points"] != len(plot["x"]):
                fail(where + ": series " + str(index) + " has another number of points")
            if series["legendKey"] != "{}:{}".format(series["row"], series["component"]):
                fail(where + ": series " + str(index) + " has the legend key " + series["legendKey"])
        if plot["legend"] != [[s["name"], s["legendKey"]] for s in plot["series"]]:
            fail(where + ": the legend is not one entry per series")
        if len(plot["raw"]) != len(plot["series"]):
            fail(where + ": the swept values of a series are missing")
        java_differs = not same_axes(plot["javaFilled"], plot["filled"]) or plot["javaDraw"] != "ok"
        if java_differs and not fixes_of(plot):
            fail(where + ": OpenRocket's plot differs where no fix applies")
        compare_with_analysis_goldens(plot, manifest, repo)


def analysis_manifest(repo):
    path = os.path.join(repo, "tests/data/goldens/analysis/component-analysis/manifest.json")
    with open(path, encoding="utf-8") as f:
        manifest = json.load(f)
    for conditions in manifest["conditions"].values():
        for key in conditions:
            conditions[key] = float(conditions[key])
    return manifest


ANALYSIS_INPUTS = {}


def analysis_input(repo, name):
    if name not in ANALYSIS_INPUTS:
        path = os.path.join(repo, "tests/data/goldens/analysis/component-analysis", name + ".json")
        with open(path, encoding="utf-8") as f:
            ANALYSIS_INPUTS[name] = json.load(f)
    return ANALYSIS_INPUTS[name]


def golden_number(value):
    return float(value.replace("Infinity", "inf")) if isinstance(value, str) else float(value)


def stored_indices(definition, path, points):
    stride = definition["rocketStride"] if path == "/" else definition["stride"]
    indices = list(range(0, points, stride))
    if indices[-1] != points - 1:
        indices.append(points - 1)
    return indices


def compare_with_analysis_goldens(plot, manifest, repo):
    """Every swept value of @p plot that the component analysis goldens hold for the same sweep, the
    same column's minimum and maximum too, bit for bit."""
    where = plot["input"] + " " + plot["plot"]
    definition = next((d for d in manifest["sweeps"] if d["name"] == plot["sweep"]["name"]), None)
    if definition is None:
        fail(where + ": the component analysis goldens have no sweep " + plot["sweep"]["name"])
    for key in ("min", "max", "delta"):
        if not same_double(golden_number(definition[key]), plot["sweep"][key]):
            fail(where + ": the sweep's " + key + " is not the component analysis goldens'")
    if not same_doubles([golden_number(v) for v in definition["values"]], plot["swept"]):
        fail(where + ": the swept values are not the component analysis goldens'")
    golden = analysis_input(repo, plot["input"])
    sweep = next(s for s in golden["sweeps"] if s["name"] == plot["sweep"]["name"])
    columns = {(c[0], c[2]): c for c in sweep["columns"]}
    compared = 0
    for series, raw in zip(plot["series"], plot["raw"]):
        row = plot["configuration"]["rows"][series["row"]]
        column = columns.get((series["path"], row["type"]))
        extreme = next(e for e in plot["extremes"] if e["row"] == series["row"] and e["path"] == series["path"])
        if column is None:
            continue
        if not same_double(golden_number(column[3]), extreme["minimum"]) or not same_double(
                golden_number(column[4]), extreme["maximum"]):
            fail(where + ": the extremes of " + series["name"] + " are not the component analysis goldens'")
        indices = stored_indices(definition, series["path"], len(raw))
        if not same_doubles([golden_number(v) for v in column[5]], [raw[i] for i in indices]):
            fail(where + ": the values of " + series["name"] + " are not the component analysis goldens'")
        compared += 1
    if compared == 0:
        fail(where + ": no series is among the component analysis goldens' columns")


def as_json_number(value):
    if math.isnan(value):
        return "NaN"
    if math.isinf(value):
        return "Infinity" if value > 0 else "-Infinity"
    return value


def to_json(value):
    """Compact JSON with Java's special doubles as strings."""
    def convert(v):
        if isinstance(v, float):
            return as_json_number(v)
        if isinstance(v, dict):
            return {k: convert(x) for k, x in v.items()}
        if isinstance(v, list):
            return [convert(x) for x in v]
        return v
    return json.dumps(convert(value), ensure_ascii=True, separators=(", ", ": "), allow_nan=False)


def output_plot(plot):
    """A plot as the table holds it."""
    record = {
        "input": plot["input"],
        "plot": plot["plot"],
        "sweep": plot["sweep"],
        "configuration": plot["configuration"],
        "auto": plot["auto"],
        "filled": plot["filled"],
        "title": plot["title"],
        "subtitle": plot["subtitle"],
        "domainLabel": plot["domainLabel"],
        "domainRange": plot["domainRange"],
        "yAxes": plot["yAxes"],
        "x": plot["x"],
        "series": [{key: s[key] for key in ("name", "axis", "row", "component", "path", "legendKey", "unit",
                                             "colorIndex", "y")} for s in plot["series"]],
        "legend": plot["legend"],
        "toolTips": plot["toolTips"],
        "fixes": fixes_of(plot),
    }
    if not same_axes(plot["javaFilled"], plot["filled"]) or plot["javaDraw"] != "ok":
        record["openRocket"] = {"filled": plot["javaFilled"], "draw": plot["javaDraw"]}
    return record


def main():
    if len(sys.argv) != 6:
        fail("usage: gen_ca_plots.py <transcript> <output directory> <commit> <dirty> <repository>")
    transcript, out_dir, commit, dirty, repo = sys.argv[1:]
    meta, conditions, presets, plots = read_transcript(transcript)
    check(conditions, presets, plots, repo)
    head = {
        "schema": "ca-plots",
        "schemaVersion": SCHEMA_VERSION,
        "generator": "tools/openrocket-plots/generate.sh (CAPlotsProbe)",
        "openrocket": {"commit": commit, "version": meta["openrocket"], "dirty": dirty == "true",
                       "javaVersion": meta["java"]},
        "conditions": conditions,
        "toolFixes": [
            {"bug": 129, "what": "the sweep's total roll coefficient is the forcing less the damping"},
            {"bug": 131, "what": "a row's minimum and maximum start with no value; a NaN extreme is ignored"},
            {"bug": None, "what": "an infinite extreme is the column's smallest or largest finite value"},
        ],
        "presets": presets,
    }
    # One record per line, so that a change shows as the lines of its plots.
    lines = ["{"]
    for key, value in head.items():
        lines.append(" {}: {},".format(json.dumps(key), to_json(value)))
    lines.append(' "plots": [')
    for i, plot in enumerate(plots):
        lines.append("  " + to_json(output_plot(plot)) + ("," if i + 1 < len(plots) else ""))
    lines.append(" ]")
    lines.append("}")
    with open(out_dir + "/ca-plots.json", "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
