#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/monte-carlo-report-options/monte-carlo-report-options.json from the transcript of
MonteCarloReportOptionsProbe (see its class comment for the records, and README.md, "monte-carlo-report-options", for the
table).

The table holds what OpenRocket's choice of the Monte Carlo report's simulations (MonteCarloReportOptionsPanel) shows, as
OpenRocket has it: no numbered bug lies in it, and no fix is applied.
- "design": the example, its rocket's name and, per simulation, its name, its run count and that of its cached result;
- "panel": the preferred size, the columns and the text of the Configure button;
- "states": the table as it opens and after each step.

The generator refuses a table whose simulations are not configured as the probe says, whose steps are other ones, or whose
states contradict the rules the panel follows (its status texts and run counts by the settings and the cache, what a tick
and a setup dialog change, who counts). It writes no value of its own.

usage: gen_monte_carlo_report_options_pins.py TRANSCRIPT OUTPUT COMMIT
"""
import pathlib
import sys

sys.dont_write_bytecode = True  # no __pycache__ in the repository
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "shared"))

from annotated_json import Num, parse, write_json  # noqa: E402 - shared/annotated_json.py

SCHEMA_VERSION = 1
GENERATOR = "tools/openrocket-gui-pins/generate.sh monte-carlo-report-options (MonteCarloReportOptionsProbe)"

DESIGN = "A simple model rocket.ork"
# Per simulation of the design: the run count of its settings, and of its result in the cache.
SIMULATIONS = [(40, 40), (1500, 1000), (25, None), (None, None), (None, None)]
NOT_CONFIGURED, MUST_BE_RUN, CACHED = "Not configured", "Must be run", "Cached"
COLUMN_CLASSES = ["java.lang.Boolean", "java.lang.String", "java.lang.String", "java.lang.Integer", "java.lang.String"]
# The steps: the action, its row, whether it opens the setup dialog, and the run count that dialog leaves.
STEPS = [
    ("open", None, False, None),
    ("untick", 0, False, None),
    ("tick", 0, False, None),
    ("select", 1, False, None),
    ("tick", 3, True, None),
    ("tick", 3, True, 60),
    ("untick", 3, False, None),
    ("select", 3, False, None),
    ("configure", 3, True, 90),
    ("refresh", 2, False, None),
]

DESIGN_MEMBERS = {"file", "rocket", "simulations"}
PANEL_MEMBERS = {"preferredSize", "columns", "configure"}
STATE_MEMBERS = {"action", "row", "setup", "rows", "configureEnabled", "selectedRow", "chosen"}


def fail(message):
    raise SystemExit("gen_monte_carlo_report_options_pins.py: " + message)


def require(condition, message):
    if not condition:
        fail(message)


def require_members(value, members, where):
    require(set(value) == members, "%s: members %s, not %s" % (where, sorted(value), sorted(members)))


def read_records(path):
    """The records of the transcript, in order: (line number, kind, value)."""
    records = []
    with open(path, encoding="utf-8") as transcript:
        for number, raw in enumerate(transcript, 1):
            kind, tab, rest = raw.rstrip("\n").partition("\t")
            require(tab, "%s:%d: no record: %r" % (path, number, raw[:80]))
            try:
                records.append((number, kind, parse(rest)))
            except ValueError as error:
                fail("%s:%d (%r): %s" % (path, number, raw[:80], error))
    return records


def integer(value):
    return None if value is None else int(value)


def check_design(design, where):
    require_members(design, DESIGN_MEMBERS, where)
    require(design["file"] == DESIGN, "%s: the design %s" % (where, design["file"]))
    found = [(integer(s["runs"]), integer(s["cachedRuns"])) for s in design["simulations"]]
    require(found == SIMULATIONS, "%s: the simulations' runs %s, not %s" % (where, found, SIMULATIONS))
    for simulation in design["simulations"]:
        require_members(simulation, {"name", "runs", "cachedRuns"}, where)
    names = [simulation["name"] for simulation in design["simulations"]]
    require(len(set(names)) == len(names), "%s: two simulations of one name: %s" % (where, names))
    return names


def check_panel(panel, where):
    require_members(panel, PANEL_MEMBERS, where)
    require([column["class"] for column in panel["columns"]] == COLUMN_CLASSES, "%s: the columns' classes" % where)
    for column in panel["columns"]:
        require_members(column, {"name", "preferredWidth", "maxWidth", "class"}, where)
    require(len(panel["preferredSize"]) == 2, "%s: the preferred size" % where)


class Expected:
    """What the panel's rules make of the design and the steps so far."""

    def __init__(self):
        self.runs = [runs for runs, _ in SIMULATIONS]
        self.cached = [cached for _, cached in SIMULATIONS]
        self.ticked = [runs is not None for runs in self.runs]
        self.was_configured = list(self.ticked)
        self.selected = None

    def step(self, action, row, setup, runs):
        if setup:
            # The dialog leaves these settings; a row configured for the first time is ticked.
            self.runs[row] = runs
            if runs is not None and not self.was_configured[row]:
                self.ticked[row] = True
            self.was_configured[row] = runs is not None
        elif action in ("tick", "untick"):
            self.ticked[row] = action == "tick"
        elif action == "select":
            self.selected = row
        elif action == "refresh":
            # fireTableDataChanged() clears the table's selection.
            self.runs[row] = None
            self.selected = None

    def status(self, row):
        if self.runs[row] is None:
            return NOT_CONFIGURED
        return CACHED if self.cached[row] == self.runs[row] else MUST_BE_RUN


def check_state(state, step, expected, names, where):
    action, row, setup, runs = step
    require_members(state, STATE_MEMBERS, where)
    require((state["action"], integer(state["row"])) == (action, row),
            "%s: %s of row %s, not %s of row %s" % (where, state["action"], state["row"], action, row))
    if setup:
        require(state["setup"] is not None, "%s: no setup dialog" % where)
        require_members(state["setup"], {"simulation", "runs"}, where)
        require((state["setup"]["simulation"], integer(state["setup"]["runs"])) == (names[row], runs),
                "%s: the setup dialog %s" % (where, state["setup"]))
    else:
        require(state["setup"] is None, "%s: a setup dialog" % where)
    require(len(state["rows"]) == len(names), "%s: %d rows" % (where, len(state["rows"])))
    for index, cells in enumerate(state["rows"]):
        here = "%s: row %d" % (where, index)
        for cell, name in zip(cells, COLUMN_CLASSES):
            require_members(cell, {"value", "class"}, here)
            require(cell["class"] == (None if cell["value"] is None else name), "%s: the class %s" % (here, cell["class"]))
        values = [cell["value"] for cell in cells]
        require(len(values) == len(COLUMN_CLASSES), "%s: %d cells" % (here, len(values)))
        found = (values[0], values[1], integer(values[3]), values[4])
        wanted = (expected.ticked[index], names[index], expected.runs[index], expected.status(index))
        require(found == wanted, "%s: %s, not %s" % (here, found, wanted))
    require(integer(state["selectedRow"]) == expected.selected, "%s: the selected row %s" % (where, state["selectedRow"]))
    require(state["configureEnabled"] is (expected.selected is not None), "%s: Configure" % where)
    chosen = [name for index, name in enumerate(names) if expected.ticked[index] and expected.runs[index] is not None]
    require(state["chosen"] == chosen, "%s: chosen %s, not %s" % (where, state["chosen"], chosen))


def expand(path):
    """The document, the lists of simulations, columns, states and rows over lines; a row's cells and the small objects
    not."""
    if not path:
        return True
    if path[-1] == "[]":
        return path in {("states", "[]"), ("states", "[]", "rows", "[]")}
    return path[-1] in {"design", "simulations", "panel", "columns", "states", "rows"}


def main():
    require(len(sys.argv) == 4, "usage: gen_monte_carlo_report_options_pins.py TRANSCRIPT OUTPUT COMMIT")
    transcript, output, commit = sys.argv[1:]
    records = read_records(transcript)
    kinds = [kind for _, kind, _ in records]
    require(kinds == ["DESIGN", "PANEL"] + ["STATE"] * len(STEPS), "%s: the records %s" % (transcript, kinds))
    design, panel = records[0][2], records[1][2]
    names = check_design(design, "%s:%d" % (transcript, records[0][0]))
    check_panel(panel, "%s:%d" % (transcript, records[1][0]))
    expected = Expected()
    states = []
    for step, (number, _, state) in zip(STEPS, records[2:]):
        expected.step(*step)
        check_state(state, step, expected, names, "%s:%d (%s)" % (transcript, number, step[0]))
        states.append(state)
    document = {
        "schema": "monte-carlo-report-options",
        "schemaVersion": Num(str(SCHEMA_VERSION)),
        "generator": GENERATOR,
        "openrocket": {"commit": commit},
        "design": design,
        "panel": panel,
        "states": states,
    }
    write_json(pathlib.Path(output), document, expand)


if __name__ == "__main__":
    main()
