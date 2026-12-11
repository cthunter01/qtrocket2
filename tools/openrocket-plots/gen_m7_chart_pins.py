#!/usr/bin/env python3
"""Turns the transcript of M7ChartsProbe into the core's Milestone 7 chart pins (see README.md):

    gen_m7_chart_pins.py <transcript> <output directory> <commit> <dirty>

writes m7-chart-pins.json into the output directory: what JFreeChart 1.5.6 and OpenRocket's
MonteCarloMetricsPanel compute for the histogram bins, the box statistics and the axes' automatic
ranges, which plot/HistogramBins, plot/BoxAndWhiskerStatistics and plot/NumberAxisAutoRange port.
Every double of the transcript is Java's Double.toHexString; the JSON holds it as the shortest
decimal that reads back as the same double (Python's repr), NaN and the infinities as the strings
"NaN", "Infinity" and "-Infinity" (as the other plot goldens). The script refuses a transcript with
an error where none is expected (check()).
"""

import json
import math
import sys

SCHEMA_VERSION = 1

# The cases where JFreeChart throws, and the only ones: a fixed auto range below a unit in the last
# place of the upper bound (setRange()'s "A positive range length is required"), addSeries() without
# bins or values, and the charts of values with an infinity, which JFreeChart cannot draw.
EXPECTED_AUTO_RANGE_ERRORS = {"fixed"}
EXPECTED_SERIES_ERRORS = {"noBins", "noValues"}
EXPECTED_CHART_ERRORS = {"withInfinity"}


def fail(message):
    sys.stderr.write("gen_m7_chart_pins.py: error: " + message + "\n")
    sys.exit(1)


def number(text):
    """A double of the transcript (Double.toHexString, or NaN and the infinities)."""
    if text in ("NaN", "Infinity", "-Infinity"):
        return float(text.replace("Infinity", "inf"))
    return float.fromhex(text)


def numbers(text):
    return [number(v) for v in text.split(",")] if text else []


def pair(text):
    return None if text == "null" else numbers(text)


def as_json_number(value):
    if math.isnan(value):
        return "NaN"
    if math.isinf(value):
        return "Infinity" if value > 0 else "-Infinity"
    return value


def fields(text):
    """The "key=value" words of a record."""
    result = {}
    for word in text.split(" "):
        key, _, value = word.partition("=")
        result[key] = value
    return result


def bins(text):
    result = []
    for item in text.split(";") if text else []:
        start, end, count, x = item.split(",")
        result.append([number(start), number(end), int(count), number(x)])
    return result


def split_error(rest):
    """(the part before " -> " or " chart ", the error or None) of a record."""
    if " ERROR " in rest or rest.startswith("ERROR "):
        head, _, error = rest.partition("ERROR ")
        return head.rstrip(), error.split("java.lang.", 1)[-1]
    return rest, None


def read_transcript(path):
    meta = None
    counts = []
    auto_ranges = []
    series = []
    sets = []
    with open(path, encoding="utf-8") as transcript:
        for line in transcript:
            line = line.rstrip("\n")
            tag, _, rest = line.partition(" ")
            if tag == "META":
                meta = fields(rest)
            elif tag == "BINS_FOR_SAMPLE_COUNT":
                n, b = rest.split(" ")
                counts.append([int(n), int(b)])
            elif tag == "AUTO_RANGE":
                name, _, rest = rest.partition(" ")
                settings, _, result = rest.partition(" -> ")
                f = fields(settings)
                record = {"settings": name, "data": pair(f["data"]),
                          "includesZero": f["includesZero"] == "true", "stickyZero": f["sticky"] == "true",
                          "rangeType": f["type"], "fixedAutoRange": number(f["fixed"]),
                          "minimumSize": number(f["min"]), "lowerMargin": number(f["lower"]),
                          "upperMargin": number(f["upper"])}
                if result.startswith("ERROR "):
                    record["range"] = None
                    record["error"] = result[len("ERROR "):].split("java.lang.", 1)[-1]
                else:
                    record["range"] = pair(result)
                auto_ranges.append(record)
            elif tag == "SERIES":
                name, _, rest = rest.partition(" ")
                head, _, result = rest.partition(" -> ")
                f = fields(head)
                record = {"name": name, "bins": int(f["bins"]),
                          "range": None if f["range"] == "-" else numbers(f["range"]),
                          "values": numbers(f["values"])}
                if result.startswith("ERROR "):
                    record["result"] = None
                    record["error"] = result[len("ERROR "):].split("java.lang.", 1)[-1]
                else:
                    record["result"] = bins(result)
                series.append(record)
            elif tag == "SET":
                name, _, rest = rest.partition(" ")
                sets.append({"name": name, "values": numbers(fields(rest)["values"])})
            elif tag == "SET_HISTOGRAM":
                name, _, rest = rest.partition(" ")
                if not sets or sets[-1]["name"] != name:
                    fail("SET_HISTOGRAM " + name + " out of place")
                head, error = split_error(rest)
                if head.endswith(" chart"):
                    head = head[: -len(" chart")]
                f = fields(head)
                histogram = {"bins": bins(f["bins"]),
                             "xRange": pair(f["x"]) if "x" in f else None,
                             "yRange": pair(f["y"]) if "y" in f else None}
                if error is not None:
                    histogram["chartError"] = error
                sets[-1]["histogram"] = histogram
            elif tag == "SET_BOX":
                name, _, rest = rest.partition(" ")
                if not sets or sets[-1]["name"] != name:
                    fail("SET_BOX " + name + " out of place")
                head, error = split_error(rest)
                if head.endswith(" chart"):
                    head = head[: -len(" chart")]
                f = fields(head)
                box = {key: number(f[key]) for key in
                       ("mean", "median", "q1", "q3", "minRegular", "maxRegular", "minOutlier", "maxOutlier")}
                box["outliers"] = numbers(f["outliers"])
                box["valueRange"] = pair(f["range"]) if "range" in f else None
                if error is not None:
                    box["chartError"] = error
                sets[-1]["box"] = box
            elif line:
                fail("unknown record: " + line[:80])
    if meta is None:
        fail("the transcript has no META record")
    return meta, counts, auto_ranges, series, sets


def check(counts, auto_ranges, series, sets):
    if not counts or not auto_ranges or not series or not sets:
        fail("a part of the transcript is missing")
    for record in auto_ranges:
        if "error" in record and record["settings"] not in EXPECTED_AUTO_RANGE_ERRORS:
            fail("unexpected error of the auto range " + json.dumps(record["settings"]) + ": " + record["error"])
    for record in series:
        if ("error" in record) != (record["name"] in EXPECTED_SERIES_ERRORS):
            fail("unexpected result of the series " + record["name"])
    for record in sets:
        if "histogram" not in record or "box" not in record:
            fail("the value set " + record["name"] + " lacks its histogram or box")
        for part in ("histogram", "box"):
            if ("chartError" in record[part]) != (record["name"] in EXPECTED_CHART_ERRORS):
                fail("unexpected chart result of the value set " + record["name"] + " (" + part + ")")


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


def main():
    if len(sys.argv) != 5:
        fail("usage: gen_m7_chart_pins.py <transcript> <output directory> <commit> <dirty>")
    transcript, out_dir, commit, dirty = sys.argv[1:]
    meta, counts, auto_ranges, series, sets = read_transcript(transcript)
    check(counts, auto_ranges, series, sets)
    head = {
        "schema": "m7-chart-pins",
        "schemaVersion": SCHEMA_VERSION,
        "generator": "tools/openrocket-plots/generate.sh (M7ChartsProbe)",
        "openrocket": {"commit": commit, "version": meta["openrocket"], "dirty": dirty == "true",
                       "javaVersion": meta["java"]},
        "jfreechart": meta["jfreechart"],
        "binsForSampleCount": counts,
    }
    # One record per line, so that a change shows as the lines of its cases.
    lines = ["{"]
    for key, value in head.items():
        lines.append(" {}: {},".format(json.dumps(key), to_json(value)))
    tables = [("autoRanges", auto_ranges), ("histogramSeries", series), ("valueSets", sets)]
    for t, (key, records) in enumerate(tables):
        lines.append(" {}: [".format(json.dumps(key)))
        for i, record in enumerate(records):
            lines.append("  " + to_json(record) + ("," if i + 1 < len(records) else ""))
        lines.append(" ]" + ("," if t + 1 < len(tables) else ""))
    lines.append("}")
    with open(out_dir + "/m7-chart-pins.json", "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
