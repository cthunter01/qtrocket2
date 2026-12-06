#!/usr/bin/env python3
"""Writes the gui-pins family figure3d-materials (tests/data/goldens/gui/figure3d-materials/) from MaterialPinsProbe's
transcript (see the probe's class comment for its lines and README.md, "figure3d-materials", for the tables).

The probe printed the class defaults (A), and for each design and each case OpenRocket's values ("java"), QtRocket's
("qtrocket": every fix of fixes.py on) and each fix's alone where they differ from Java's. This writes QtRocket's, and
beside every value a fix changes Java's own (shared/annotated_json.py: "java": {K: Java's value}); each file's
"toolFixes" lists, per fix, the JSON pointers (RFC 6901) of the values it changes, attributed by the single-fix
values (where no single fix changes a value, each fix that changes its object).

The files, JSON with sorted keys whose numbers are the probe's texts verbatim:
- <design>.json for each design (designs.py's names), but for an example's re-save whose values are the example's
  (index.json names the example's file for it, "sameAs");
- cases.json: cases.txt's cases, their inputs and records;
- index.json: the designs in designs.py's order with their files, the class defaults, the motors' defaults, the
  constants, the fixes (their rules from fixes.py, and the files each changes) and the probe's statistics.

usage: gen_figure3d_material_pins.py TRANSCRIPT REPOSITORY OUTPUT_DIR COMMIT
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(1, str(pathlib.Path(__file__).resolve().parent.parent / "shared"))
sys.dont_write_bytecode = True  # no __pycache__ in the repository
import annotated_json  # noqa: E402 - shared/annotated_json.py
import fixes  # noqa: E402 - fixes.py beside this script
from annotated_json import Num, compact, fix_key, parse, write_json  # noqa: E402

SCHEMA_VERSION = 1
GENERATOR = "tools/openrocket-gui-pins/generate.sh figure3d-materials (MaterialPinsProbe)"
MODES = ("FINISHED", "UNFINISHED", "XRAY")


def fail(message):
    raise SystemExit("gen_figure3d_material_pins.py: " + message)


def tool_fixes(by_fix):
    return annotated_json.tool_fixes(by_fix, fixes.fix_ids())


# ------------------------------------------------------------------------------------------------ writing

def design_rule(path):
    """A design's file: the document and its fixes spread out, an object per line."""
    return path in ((), ("objects",), ("toolFixes",))


def cases_rule(path):
    if path in ((), ("cases",), ("cases", "[]"), ("toolFixes",)):
        return True
    return path[:3] == ("cases", "[]", "records") and path[3:] in ((), ("[]",), ("[]", "objects"))


def index_rule(path):
    return path in ((), ("designs",), ("toolFixes",), ("toolFixes", "[]"), ("classDefaults",), ("motorDefaults",),
                    ("stats",))


# ------------------------------------------------------------------------------------------------ reading

class Transcript:
    def __init__(self, path):
        self.defaults = None
        self.designs = []  # [name, kind, file]
        self.bindings = {}  # name -> {variant: tree}
        self.cases = []  # [name, inputs]
        self.case_records = {}  # name -> {variant: tree}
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
        if self.defaults is None or self.stats is None:
            fail("the transcript lacks the defaults (A) or the statistics (S): the probe did not finish")

    def dispatch(self, kind, fields):
        if kind == "A":
            (text,) = fields
            self.defaults = parse(text)
        elif kind == "D":
            name, design_kind, file = fields
            self.designs.append([name, design_kind, file])
        elif kind == "Q":
            name, variant, text = fields
            self.bindings.setdefault(name, {})[variant] = parse(text)
        elif kind == "C":
            name, text = fields
            self.cases.append([name, parse(text)])
        elif kind == "K":
            name, variant, text = fields
            self.case_records.setdefault(name, {})[variant] = parse(text)
        elif kind == "S":
            (text,) = fields
            self.stats = parse(text)
        else:
            fail("unknown line kind %r" % kind)


def variant_pair(variants, what):
    if "java" not in variants or "qtrocket" not in variants:
        fail("%s lacks Java's or QtRocket's values" % what)
    others = {k: v for k, v in variants.items() if k not in ("java", "qtrocket")}
    unknown = set(others) - set(fixes.fix_ids())
    if unknown:
        fail("%s has values of unknown fixes %s" % (what, sorted(unknown)))
    return variants["java"], variants["qtrocket"], others


def check_objects(objects, modes, what):
    """Every object bound in exactly @p modes, a motor's object with its motor."""
    for i, item in enumerate(objects):
        if sorted(item["modes"]) != sorted(modes):
            fail("%s: object %d is bound in %s, not %s" % (what, i, sorted(item["modes"]), sorted(modes)))
        if (item["role"] == "MOTOR") != ("motor" in item):
            fail("%s: object %d's role and motor disagree" % (what, i))


def main():
    if len(sys.argv) != 5:
        fail("usage: gen_figure3d_material_pins.py TRANSCRIPT REPOSITORY OUTPUT_DIR COMMIT")
    transcript_path, repo, output, commit = sys.argv[1:]
    repo = pathlib.Path(repo).resolve()
    output = pathlib.Path(output)
    output.mkdir(parents=True, exist_ok=True)
    transcript = Transcript(transcript_path)
    head = {"generator": GENERATOR, "openrocket": {"commit": commit}, "schemaVersion": Num(str(SCHEMA_VERSION))}
    files_of_fix = {fix_id: [] for fix_id in fixes.fix_ids()}

    # The designs.
    documents = {}
    index_designs = []
    for name, kind, file in transcript.designs:
        relative = pathlib.Path(file).resolve().relative_to(repo).as_posix()
        variants = transcript.bindings.get(name)
        if variants is None:
            fail("%s has no values" % name)
        java, qt, others = variant_pair(variants, name)
        check_objects(qt["objects"], MODES, name)
        entries = []
        values = annotated_json.annotate(qt, java, "", entries)
        by_fix = annotated_json.attribute(entries, java, others, "", "objects")
        document = dict(head)
        document.update({"schema": "figure3d-materials", "design": name, "kind": kind, "file": relative})
        document.update(values)
        document["toolFixes"] = tool_fixes(by_fix)
        documents[name] = document
        index_designs.append({"design": name, "kind": kind, "file": relative})

    # An example's re-save whose values are the example's is not written again.
    def content(document):
        return compact({k: v for k, v in document.items() if k not in ("design", "kind", "file")})

    for item in index_designs:
        name = item["design"]
        document = documents[name]
        if item["kind"] == "example-resave" and name.startswith("resave_"):
            example = name[len("resave_"):]
            if example in documents and content(documents[example]) == content(document):
                item["pins"] = example + ".json"
                item["sameAs"] = example
                continue
        item["pins"] = name + ".json"
        write_json(output / item["pins"], document, design_rule)
        for fix in document["toolFixes"]:
            files_of_fix[str(fix["bug"])].append(item["pins"])

    # The cases.
    cases = []
    case_by_fix = {}
    for i, (name, inputs) in enumerate(transcript.cases):
        variants = transcript.case_records.get(name)
        if variants is None:
            fail("case %s has no records" % name)
        java, qt, others = variant_pair(variants, "case " + name)
        records = [step for step in inputs["steps"] if step["op"] == "record"]
        if len(records) != len(qt["records"]):
            fail("case %s: %d records of %d record steps" % (name, len(qt["records"]), len(records)))
        for step, record in zip(records, qt["records"]):
            if record["label"] != step["label"]:
                fail("case %s: the record %s for the step %s" % (name, record["label"], step["label"]))
            check_objects(record["objects"], step["modes"], "case %s, record %s" % (name, step["label"]))
        base = "/cases/%d" % i
        case_entries = []
        case = {"name": name, "inputs": inputs}
        case.update(annotated_json.annotate(qt, java, base, case_entries))
        for fix_id, pointers in annotated_json.attribute(case_entries, java, others, base, "objects").items():
            case_by_fix.setdefault(fix_id, []).extend(pointers)
        cases.append(case)
    cases_document = dict(head)
    cases_document.update({"schema": "figure3d-materials-cases", "cases": cases, "toolFixes": tool_fixes(case_by_fix)})
    write_json(output / "cases.json", cases_document, cases_rule)
    for fix_id in case_by_fix:
        files_of_fix[fix_id].append("cases.json")

    # The index.
    index_fixes = []
    for fix in fixes.FIXES:
        item = fix_key(fix["id"])
        item.update({"source": fix["source"], "java": fix["java"], "qtrocket": fix["qtrocket"], "rule": fix["rule"],
                     "files": files_of_fix[fix["id"]]})
        if not item["files"]:
            fail("fix %s changes no value of the family" % fix["id"])
        index_fixes.append(item)
    index = dict(head)
    index.update({"schema": "figure3d-materials-index", "designs": index_designs, "cases": "cases.json",
                  "toolFixes": index_fixes, "stats": transcript.stats})
    index.update(transcript.defaults)
    write_json(output / "index.json", index, index_rule)


if __name__ == "__main__":
    main()
