#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/landing-dispersion/landing-dispersion.json from the transcripts of
LandingDispersionSetupProbe and LandingDispersionResultsProbe (see their class comments for the records, and README.md,
"landing-dispersion", for the table).

The table holds what OpenRocket's Monte Carlo dialogs show:
- "setup": the setup dialog (LandingDispersionDialog) as it opens over the first simulation of every example design,
  which is the same for all of them but for its title (the generator checks it): its walk (SwingFacts' format), the
  index of the walk's entry of the seed field ("randomSeedEntry", whose text, a random seed of ThreadLocalRandom, the
  generator leaves out after checking that it is a signed 32-bit integer) and the parameter table's rows (the five
  cells as the renderers show them, which are bold and which editable, the help text the "Selected parameter" box
  shows while the row is selected, and the distributions its editor offers, each with its text, whether it is enabled
  and its tooltip);
- "designs": per example design, in the probe's order (Java's File order), its file, the first simulation's name, the
  number of its simulations, and the dialog's title and modality;
- "results": the results dialog (LandingDispersionResultsDialog) over OpenRocket's own result of each case of
  tools/openrocket-analysis' family monte-carlo, run again by the probe as MonteCarloGoldens runs it and shown with an
  elapsed time of 0: the case, its example, simulation, run count and seed, the dialog's title and modality, its walk
  (both tabs), per landing body its summary text, its chart's texts and series and the run table's rows, and per flight
  branch the metrics table's rows with each row's histogram and box plot.

The generator checks that each case's run gives the CSV export of the case's golden
(tests/data/goldens/analysis/monte-carlo/<case>.json: the same samples and results, byte for byte) and the golden's
run count and seed, and leaves the CSV out of the table. Every number is Java's Double.toString() text.

usage: gen_landing_dispersion_pins.py SETUP RESULTS GOLDENS OUTPUT COMMIT
"""
import json
import pathlib
import sys

sys.dont_write_bytecode = True  # no __pycache__ in the repository
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "shared"))

from annotated_json import Num, parse, write_json  # noqa: E402 - shared/annotated_json.py

SCHEMA_VERSION = 1
GENERATOR = ("tools/openrocket-gui-pins/generate.sh landing-dispersion (LandingDispersionSetupProbe,"
             " LandingDispersionResultsProbe)")

ROW_MEMBERS = {"cells", "bold", "editable", "help", "editor", "distributions"}
BODY_MEMBERS = {"index", "name", "summary", "chart", "columns", "columnTips", "rows"}
BRANCH_MEMBERS = {"index", "name", "columns", "columnTips", "rows", "charts"}


def fail(message):
    raise SystemExit("gen_landing_dispersion_pins.py: " + message)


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


def require_members(value, members, where):
    if set(value) != members:
        fail("%s: members %s, not %s" % (where, sorted(value), sorted(members)))


class Walks:
    """Collects the walks of a transcript: WALK, its E entries and ENDWALK {"entries"}."""

    def __init__(self):
        self.items = None

    def take(self, kind, value, where):
        """Whether the record belongs to a walk; the finished walk is returned by finished()."""
        if kind == "WALK":
            if self.items is not None:
                fail("%s: a walk inside a walk" % where)
            self.items = []
            self.done = None
            return True
        if kind == "E":
            if self.items is None:
                fail("%s: an entry outside a walk" % where)
            self.items.append(value)
            return True
        if kind == "ENDWALK":
            if self.items is None or int(value["entries"]) != len(self.items):
                fail("%s: the walk ends with %s entries" % (where, value.get("entries")))
            self.done = self.items
            self.items = None
            return True
        if self.items is not None:
            fail("%s: %s inside a walk" % (where, kind))
        return False

    def finished(self):
        done, self.done = self.done, None
        return done


def random_seed_entry(walk, where):
    """The index of the seed field's entry (the walk's only FIELD), its random text checked and left out."""
    fields = [i for i, entry in enumerate(walk) if entry["kind"] == "FIELD"]
    if len(fields) != 1:
        fail("%s: %d fields in the walk, not the seed's one" % (where, len(fields)))
    entry = walk[fields[0]]
    text = entry.pop("text", None)
    try:
        seed = int(text)
    except (TypeError, ValueError):
        fail("%s: the seed field holds %r" % (where, text))
    if not -2 ** 31 <= seed < 2 ** 31:
        fail("%s: the seed %d is no signed 32-bit integer" % (where, seed))
    return fields[0]


def read_setup(path):
    setup = None
    designs = []
    design = None
    walks = Walks()
    for number, kind, value in records(path):
        where = "%s:%d" % (path, number)
        if walks.take(kind, value, where):
            walk = walks.finished()
            if walk is not None:
                if design is None or "walk" in design:
                    fail("%s: a walk outside a design" % where)
                design["walk"] = walk
            continue
        if kind == "DESIGN":
            if design is not None:
                fail("%s: a design inside a design" % where)
            design = {"file": value["file"], "simulation": value["simulation"],
                      "simulations": value["simulations"], "title": value["title"],
                      "modality": value["modality"], "rows": []}
        elif kind == "ROW":
            if design is None or "walk" not in design:
                fail("%s: a row outside a design's walk" % where)
            require_members(value, ROW_MEMBERS, where)
            design["rows"].append(value)
        elif kind == "END":
            if design is None or value["file"] != design["file"] or "walk" not in design:
                fail("%s: END of %s" % (where, value["file"]))
            design["randomSeedEntry"] = random_seed_entry(design["walk"], where)
            shown = {"walk": design.pop("walk"), "rows": design.pop("rows"),
                     "randomSeedEntry": Num(str(design.pop("randomSeedEntry")))}
            if setup is None:
                setup = shown
            elif shown != setup:
                fail("%s: the dialog of %s shows other widgets or rows than the first design's" % (where,
                                                                                                    design["file"]))
            designs.append(design)
            design = None
        else:
            fail("%s: unknown record kind %r" % (where, kind))
    if design is not None:
        fail("%s: the transcript ends inside a design" % path)
    if len(designs) != 16 or setup is None or len(setup["rows"]) != 13:
        fail("%s: %d designs, %s rows" % (path, len(designs), None if setup is None else len(setup["rows"])))
    return setup, designs


def golden_case(goldens, name):
    path = pathlib.Path(goldens) / (name + ".json")
    with open(path, encoding="utf-8") as golden:
        return json.load(golden)


def read_results(path, goldens):
    results = []
    case = None
    walks = Walks()
    for number, kind, value in records(path):
        where = "%s:%d" % (path, number)
        if walks.take(kind, value, where):
            walk = walks.finished()
            if walk is not None:
                if case is None or "walk" in case or "title" not in case:
                    fail("%s: a walk outside a case's dialog" % where)
                case["walk"] = walk
            continue
        if kind == "CASE":
            if case is not None:
                fail("%s: a case inside a case" % where)
            golden = golden_case(goldens, value["case"])
            if value["csv"] != golden["csv"]:
                fail("%s: the case %s gives another CSV export than its golden's" % (where, value["case"]))
            settings = golden["settings"]
            if (int(value["runCount"]) != int(settings["runCount"]) or int(value["seed"]) != int(settings["seed"])
                    or value["example"] != golden["example"] or value["simulation"] != golden["simulation"]["name"]):
                fail("%s: the case %s is not its golden's" % (where, value["case"]))
            case = {"case": value["case"], "example": value["example"], "simulation": value["simulation"],
                    "runCount": value["runCount"], "seed": value["seed"], "bodies": [], "branches": []}
        elif kind == "RESULTS":
            if case is None or "title" in case:
                fail("%s: RESULTS outside a case" % where)
            case.update({"title": value["title"], "modality": value["modality"],
                         "elapsedMillis": value["elapsedMillis"]})
        elif kind == "BODY":
            if case is None or "walk" not in case:
                fail("%s: a body outside a case's dialog" % where)
            require_members(value, BODY_MEMBERS, where)
            case["bodies"].append(value)
        elif kind == "BRANCH":
            if case is None or "walk" not in case:
                fail("%s: a branch outside a case's dialog" % where)
            require_members(value, BRANCH_MEMBERS, where)
            if len(value["charts"]) != len(value["rows"]):
                fail("%s: %d charts for %d rows" % (where, len(value["charts"]), len(value["rows"])))
            case["branches"].append(value)
        elif kind == "END":
            if case is None or value["case"] != case["case"] or "walk" not in case:
                fail("%s: END of %s" % (where, value["case"]))
            if not case["bodies"] or not case["branches"]:
                fail("%s: the case %s has no body or no branch" % (where, case["case"]))
            results.append(case)
            case = None
        else:
            fail("%s: unknown record kind %r" % (where, kind))
    if case is not None:
        fail("%s: the transcript ends inside a case" % path)
    with open(pathlib.Path(goldens) / "manifest.json", encoding="utf-8") as manifest:
        names = [entry["name"] for entry in json.load(manifest)["cases"]]
    if [case["case"] for case in results] != names:
        fail("%s: the cases %s, not the goldens' %s" % (path, [case["case"] for case in results], names))
    return results


# The containers spread over lines: the top level, the setup's walk and rows, the designs, the results and, in each,
# its walk, bodies (and their rows) and branches (their rows and charts). Below, one element per line.
EXPANDED = {
    (),
    ("setup",), ("setup", "walk"), ("setup", "rows"),
    ("designs",),
    ("results",), ("results", "[]"), ("results", "[]", "walk"),
    ("results", "[]", "bodies"), ("results", "[]", "bodies", "[]"), ("results", "[]", "bodies", "[]", "rows"),
    ("results", "[]", "branches"), ("results", "[]", "branches", "[]"),
    ("results", "[]", "branches", "[]", "rows"), ("results", "[]", "branches", "[]", "charts"),
}


def main():
    if len(sys.argv) != 6:
        fail("usage: gen_landing_dispersion_pins.py SETUP RESULTS GOLDENS OUTPUT COMMIT")
    setup_path, results_path, goldens, output, commit = sys.argv[1:]
    setup, designs = read_setup(setup_path)
    results = read_results(results_path, goldens)
    document = {
        "schema": "landing-dispersion",
        "schemaVersion": Num(str(SCHEMA_VERSION)),
        "generator": GENERATOR,
        "openrocket": {"commit": commit},
        "setup": setup,
        "designs": designs,
        "results": results,
    }
    write_json(pathlib.Path(output), document, lambda path: path in EXPANDED)


if __name__ == "__main__":
    main()
