#!/usr/bin/env python3
"""Writes the gui-pins family figure3d-scene (tests/data/goldens/gui/figure3d-scene/) from ScenePinsProbe's transcript
(see the probe's class comment for its lines and README.md, "figure3d-scene", for the tables).

The probe printed, for each design and each case of cases.txt, the run of the scripted steps on OpenRocket's scene
("java"), on QtRocket's ("qtrocket": the meshes of figure3d-meshes/fixes.py's copies with every fix on) and on each
fix's alone where it differs from Java's. This writes QtRocket's run, and beside every value a fix changes Java's own,
as figure3d-meshes does (shared/annotated_json.py): an object holding a changed key K also holds "java": {K: Java's
value}, and a pick's "rows" are compared row by row ("java": {"rows": {"<i>": Java's row i}}). Each file's "toolFixes"
lists, per fix, the JSON pointers (RFC 6901) of the values it changes, attributed by the single-fix runs. Only the
picks can change: the camera reads no mesh.

The files, JSON with sorted keys whose numbers are the probe's texts verbatim:
- <design>.json for each design (designs.py's names), but for an example's re-save whose run is the example's (index.json
  names the example's file for it, "sameAs");
- cases.json: cases.txt's cases with their inputs and runs, the runs of a design with other settings (kind "scaled":
  a framebuffer of 1000 x 500; kind "sensitivity": another drag sensitivity), and the two scenes of
  CameraPointOfInterestPassTest;
- index.json: the designs in designs.py's order with their files, the fixes that change a value of the family (their
  rules from figure3d-meshes/fixes.py, and the files each changes), and the constants every run shares.

usage: gen_figure3d_scene_pins.py TRANSCRIPT REPOSITORY OUTPUT_DIR COMMIT
"""
import importlib.util
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "shared"))
sys.dont_write_bytecode = True  # no __pycache__ in the repository
import annotated_json  # noqa: E402 - shared/annotated_json.py
from annotated_json import Num, compact, fix_key, parse, write_json  # noqa: E402

SCHEMA_VERSION = 1
GENERATOR = "tools/openrocket-gui-pins/generate.sh figure3d-scene (ScenePinsProbe)"
COLUMNS = 40
ROWS = 20


def load_mesh_fixes():
    """figure3d-meshes/fixes.py: the fixes whose copies build QtRocket's meshes, which the picks read."""
    spec = importlib.util.spec_from_file_location("mesh_fixes", HERE.parent / "figure3d-meshes" / "fixes.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


FIXES = load_mesh_fixes()


def fail(message):
    raise SystemExit("gen_figure3d_scene_pins.py: " + message)


def annotate(qt, java, pointer, entries):
    """QtRocket's @p qt with Java's values of @p java beside the changed ones (a pick's rows row by row); @p entries gets
    their pointers."""
    return annotated_json.annotate(qt, java, pointer, entries, ("rows",))


def attribute(entries, java, variants, base):
    """{fix id: [pointer]} for @p entries: each to the fixes whose own run differs from Java's there, or, where none
    does, to the fixes whose run changes its pick."""
    return annotated_json.attribute(entries, java, variants, base, "picks")


def tool_fixes(by_fix):
    return annotated_json.tool_fixes(by_fix, FIXES.fix_ids())


# ------------------------------------------------------------------------------------------------ writing

RUN_SPREAD = {(), ("steps",), ("picks",), ("picks", "[]"), ("picks", "[]", "rows"), ("picks", "[]", "java"),
              ("picks", "[]", "java", "rows"), ("picks", "[]", "samples"), ("components",)}


def design_rule(path):
    """A design's file: the document spread, a step, a component, a pick's row or sample per line."""
    return path in RUN_SPREAD or path == ("toolFixes",)


def cases_rule(path):
    if path in ((), ("cases",), ("cases", "[]"), ("toolFixes",)):
        return True
    if path[:3] == ("cases", "[]", "result"):
        return path[3:] in RUN_SPREAD
    return False


def index_rule(path):
    return path in ((), ("designs",), ("toolFixes",), ("toolFixes", "[]"), ("constants",))


# ------------------------------------------------------------------------------------------------ reading

class Transcript:
    def __init__(self, path):
        self.designs = []  # [name, kind, file]
        self.runs = {}  # name -> {variant: tree}
        self.cases = []  # [name, inputs]
        self.case_runs = {}  # name -> {variant: tree}
        self.others = []  # [name, kind, design, tree]
        self.markers = []  # [name, tree]
        self.stats = None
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
        if self.stats is None:
            fail("the transcript has no constants (S): the probe did not finish")

    def dispatch(self, kind, fields):
        if kind == "D":
            name, design_kind, file = fields
            self.designs.append([name, design_kind, file])
        elif kind == "R":
            name, variant, text = fields
            self.runs.setdefault(name, {})[variant] = parse(text)
        elif kind == "C":
            name, text = fields
            self.cases.append([name, parse(text)])
        elif kind == "K":
            name, variant, text = fields
            self.case_runs.setdefault(name, {})[variant] = parse(text)
        elif kind == "H":
            name, run_kind, design, text = fields
            if run_kind not in ("scaled", "sensitivity"):
                fail("a run of the kind %r" % run_kind)
            self.others.append([name, run_kind, design, parse(text)])
        elif kind == "M":
            name, text = fields
            self.markers.append([name, parse(text)])
        elif kind == "S":
            (text,) = fields
            self.stats = parse(text)
        else:
            fail("unknown line kind %r" % kind)


def run_pair(variants, what):
    if "java" not in variants or "qtrocket" not in variants:
        fail("%s lacks Java's or QtRocket's run" % what)
    others = {k: v for k, v in variants.items() if k not in ("java", "qtrocket")}
    unknown = set(others) - set(FIXES.fix_ids())
    if unknown:
        fail("%s has runs of unknown fixes %s" % (what, sorted(unknown)))
    return variants["java"], variants["qtrocket"], others


def check_run(run, stats, what):
    """Refuses a run whose steps, picks or rows are not the probe's constants'."""
    steps = [str(s) for s in stats["steps"]]
    picked = [str(s) for s in stats["picked"]]
    if [step["step"] for step in run["steps"]] != steps:
        fail("%s: the steps are not %s" % (what, steps))
    if [pick["step"] for pick in run["picks"]] != picked:
        fail("%s: the picks are not %s" % (what, picked))
    codes = {component["code"] for component in run.get("components", [])}
    for pick in run["picks"]:
        rows = pick["rows"]
        if len(rows) != ROWS or any(len(row) != COLUMNS for row in rows):
            fail("%s: a pick of %d rows" % (what, len(rows)))
        if any(c != "." and codes and c not in codes for row in rows for c in row):
            fail("%s: a pick's code is no component's" % what)


def check_constants(stats):
    if [int(v) for v in stats["window"]] != [800, 400] or [int(v) for v in stats["grid"]] != [COLUMNS, ROWS, 20]:
        fail("the window or the grid is not README's")
    if int(stats["largestComponentCount"]) > len(str(stats["codes"])):
        fail("more components than codes")


def main():
    if len(sys.argv) != 5:
        fail("usage: gen_figure3d_scene_pins.py TRANSCRIPT REPOSITORY OUTPUT_DIR COMMIT")
    transcript_path, repo, output, commit = sys.argv[1:]
    repo = pathlib.Path(repo).resolve()
    output = pathlib.Path(output)
    output.mkdir(parents=True, exist_ok=True)
    transcript = Transcript(transcript_path)
    stats = transcript.stats
    check_constants(stats)
    head = {"generator": GENERATOR, "openrocket": {"commit": commit}, "schemaVersion": Num(str(SCHEMA_VERSION))}
    files_of_fix = {fix_id: [] for fix_id in FIXES.fix_ids()}

    # The designs.
    documents = {}
    index_designs = []
    for name, kind, file in transcript.designs:
        relative = pathlib.Path(file).resolve().relative_to(repo).as_posix()
        variants = transcript.runs.get(name)
        if variants is None:
            fail("%s has no run" % name)
        java, qt, others = run_pair(variants, name)
        check_run(java, stats, name)
        check_run(qt, stats, name)
        entries = []
        run = annotate(qt, java, "", entries)
        by_fix = attribute(entries, java, others, "")
        document = dict(head)
        document.update(run)
        document.update({"schema": "figure3d-scene", "design": name, "kind": kind, "file": relative,
                         "toolFixes": tool_fixes(by_fix)})
        documents[name] = (document, by_fix, run)
        index_designs.append({"design": name, "kind": kind, "file": relative})

    # An example's re-save whose run is the example's is not written again.
    for item in index_designs:
        name = item["design"]
        document, by_fix, run = documents[name]
        if item["kind"] == "example-resave" and name.startswith("resave_"):
            example = name[len("resave_"):]
            if example in documents:
                original = documents[example]
                if compact(run) == compact(original[2]) and compact(document["toolFixes"]) == compact(
                        original[0]["toolFixes"]):
                    item["pins"] = example + ".json"
                    item["sameAs"] = example
                    continue
        item["pins"] = name + ".json"
        write_json(output / item["pins"], document, design_rule)
        for fix_id in by_fix:
            files_of_fix[fix_id].append(item["pins"])

    # The cases.
    cases = []
    case_by_fix = {}
    for i, (name, inputs) in enumerate(transcript.cases):
        variants = transcript.case_runs.get(name)
        if variants is None:
            fail("case %s has no run" % name)
        java, qt, others = run_pair(variants, "case " + name)
        check_run(java, stats, "case " + name)
        check_run(qt, stats, "case " + name)
        base = "/cases/%d/result" % i
        case_entries = []
        result = annotate(qt, java, base, case_entries)
        found = attribute(case_entries, java, others, base)
        for fix_id, pointers in found.items():
            case_by_fix.setdefault(fix_id, []).extend(pointers)
        cases.append({"name": name, "kind": "case", "inputs": inputs, "result": result})
    for name, run_kind, design, run in transcript.others:
        if design not in documents:
            fail("the design %s of %s is no design" % (design, name))
        check_run(run, stats, name)
        cases.append({"name": name, "kind": run_kind, "design": design, "result": run})
    for name, values in transcript.markers:
        cases.append({"name": name, "kind": "marker", "result": values})
    cases_document = dict(head)
    cases_document.update({"schema": "figure3d-scene-cases", "cases": cases, "toolFixes": tool_fixes(case_by_fix)})
    write_json(output / "cases.json", cases_document, cases_rule)
    for fix_id in case_by_fix:
        files_of_fix[fix_id].append("cases.json")

    # The index: the fixes that change a value of the family.
    index_fixes = []
    for fix in FIXES.FIXES:
        if not files_of_fix[fix["id"]]:
            continue
        item = fix_key(fix["id"])
        item.update({"source": fix["source"], "java": fix["java"], "qtrocket": fix["qtrocket"], "rule": fix["rule"],
                     "files": files_of_fix[fix["id"]]})
        index_fixes.append(item)
    constants = {
        "window": stats["window"],
        "grid": {"columns": stats["grid"][0], "rows": stats["grid"][1], "cell": stats["grid"][2]},
        "codes": stats["codes"],
        "steps": stats["steps"],
        "picked": stats["picked"],
        "rayCells": stats["rayCells"],
        "sampleMargin": stats["sampleMargin"],
        "sampleDepthGap": stats["sampleDepthGap"],
        "modes": ["FINISHED", "UNFINISHED", "XRAY"],
    }
    index = dict(head)
    index.update({"schema": "figure3d-scene-index", "designs": index_designs, "cases": "cases.json",
                  "toolFixes": index_fixes, "constants": constants,
                  "stats": {"largestComponentCount": stats["largestComponentCount"],
                            "modesCompared": stats["modesCompared"]}})
    write_json(output / "index.json", index, index_rule)


if __name__ == "__main__":
    main()
