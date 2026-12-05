#!/usr/bin/env python3
"""Writes the gui-pins family figure3d-meshes (tests/data/goldens/gui/figure3d-meshes/) from MeshPinsProbe's
transcript (see the probe's class comment for its lines and README.md, "figure3d-meshes", for the tables).

The probe printed, for each design and quality and for each case, OpenRocket's snapshot ("java"), QtRocket's
("qtrocket": every fix of fixes.py on) and each fix's alone where it differs from Java's. This writes QtRocket's, and
beside every value a fix changes Java's own: an object holding a changed key K also holds "java": {K: Java's value}
(null where Java has no such key); for a list of lists (a digest's "samples", a dump's "vertices") or a dump's
"indices", "java": {K: {"<i>": Java's element i}} for each changed element. Each file's "toolFixes" lists, per fix,
the JSON pointers (RFC 6901) of the values it changes, attributed by the single-fix snapshots: a fix changes a value
where its own snapshot differs from Java's there (where no single fix does, each fix whose snapshot changes that
component).

The files, JSON with sorted keys whose numbers are the probe's texts verbatim:
- <design>.json for each design (designs.py's names), but for an example's re-save whose snapshot is the example's
  (index.json names the example's file for it, "sameAs");
- cases.json: cases.txt's cases, their inputs and snapshots with every mesh dumped;
- index.json: the designs in designs.py's order with their files, the fixes (their rules from fixes.py, and the files
  each changes), and the margins of the digests' classifications (checked here).

usage: gen_figure3d_mesh_pins.py TRANSCRIPT REPOSITORY OUTPUT_DIR COMMIT
"""
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.dont_write_bytecode = True  # no __pycache__ in the repository
import fixes  # noqa: E402 - fixes.py beside this script

SCHEMA_VERSION = 1
GENERATOR = "tools/openrocket-gui-pins/generate.sh figure3d-meshes (MeshPinsProbe)"
QUALITIES = ("LOW", "MEDIUM", "HIGH")

# The margins the digests' classifications keep (MeshDigest: a triangle is degenerate below a doubled area of 1e-14
# m^2, flipped where the dot product of its winding normal and its normals' sum is negative): no doubled area within
# ten times of the threshold, no nonzero cosine between the two below 1e-4. A value nearer would make a count depend on
# the last bits of a position.
MAX_DEGENERATE_TWICE_AREA = 1e-15
MIN_TWICE_AREA = 1e-13
MIN_COSINE = 1e-4


def fail(message):
    raise SystemExit("gen_figure3d_mesh_pins.py: " + message)


class Num(str):
    """A JSON number, kept as the probe wrote it."""


MISSING = object()


def parse(text):
    return json.loads(text, parse_float=Num, parse_int=Num)


def is_list_of_lists(value):
    return isinstance(value, list) and value != [] and all(isinstance(v, list) for v in value)


def element_granular(key, qt, java):
    """Whether the lists @p qt and @p java under @p key are compared element by element."""
    if not (isinstance(qt, list) and isinstance(java, list) and len(qt) == len(java)):
        return False
    return key == "indices" or is_list_of_lists(qt) or is_list_of_lists(java)


def sparse_row(qt, java):
    """Java's element @p java of a list compared element by element: a row (a sample, a dumped vertex) as null where
    it equals QtRocket's @p qt; anything else whole."""
    if isinstance(qt, list) and isinstance(java, list) and len(qt) == len(java):
        return [None if q == j else j for q, j in zip(qt, java)]
    return java


def pointer_token(key):
    return str(key).replace("~", "~0").replace("/", "~1")


def annotate(qt, java, pointer, entries):
    """QtRocket's @p qt with Java's values of @p java beside the changed ones; @p entries gets their pointers."""
    if not isinstance(qt, dict) or not isinstance(java, dict):
        fail("annotate() of a non-object at %s" % pointer)
    result = {}
    changed = {}
    for key in sorted(set(qt) | set(java)):
        if key == "java":
            fail("a key 'java' in a snapshot at %s" % pointer)
        here = pointer + "/" + pointer_token(key)
        if key not in java:
            result[key] = qt[key]
            changed[key] = None
            entries.append(here)
            continue
        if key not in qt:
            changed[key] = java[key]
            entries.append(here)
            continue
        q, j = qt[key], java[key]
        if isinstance(q, dict) and isinstance(j, dict):
            result[key] = annotate(q, j, here, entries)
        elif (isinstance(q, list) and isinstance(j, list) and len(q) == len(j) and q
              and all(isinstance(v, dict) for v in q) and all(isinstance(v, dict) for v in j)):
            result[key] = [annotate(qv, jv, "%s/%d" % (here, i), entries) for i, (qv, jv) in enumerate(zip(q, j))]
        elif element_granular(key, q, j):
            result[key] = q
            elements = {}
            for i, (qv, jv) in enumerate(zip(q, j)):
                if qv != jv:
                    elements[str(i)] = sparse_row(qv, jv)
                    entries.append("%s/%d" % (here, i))
            if elements:
                changed[key] = elements
        else:
            result[key] = q
            if q != j:
                changed[key] = j
                entries.append(here)
    if changed:
        result["java"] = changed
    return result


def resolve(tree, pointer):
    """The value at @p pointer in @p tree, or MISSING."""
    value = tree
    for token in pointer.split("/")[1:]:
        token = token.replace("~1", "/").replace("~0", "~")
        if isinstance(value, dict):
            if token not in value:
                return MISSING
            value = value[token]
        elif isinstance(value, list):
            index = int(token)
            if index >= len(value):
                return MISSING
            value = value[index]
        else:
            return MISSING
    return value


def component_prefix(pointer):
    """The pointer of the component (or case result) an entry belongs to: up to ".../components/<i>"."""
    tokens = pointer.split("/")
    for i in range(len(tokens) - 1, 0, -1):
        if tokens[i - 1] == "components" and tokens[i].isdigit():
            return "/".join(tokens[: i + 1])
    return pointer


def attribute(entries, java, variants, base):
    """{fix id: [pointer]} for @p entries (pointers relative to @p base's trees): each entry to the fixes whose own
    snapshot differs from Java's there, or, where none does, to the fixes whose snapshot changes its component."""
    by_fix = {}
    for entry in entries:
        relative = entry[len(base):]
        java_value = resolve(java, relative)
        owners = [fix for fix, tree in variants.items() if resolve(tree, relative) != java_value]
        if not owners:
            prefix = component_prefix(relative)
            owners = [fix for fix, tree in variants.items()
                      if resolve(tree, prefix) != resolve(java, prefix)]
        if not owners:
            fail("no fix changes %s" % entry)
        for fix in owners:
            by_fix.setdefault(fix, []).append(entry)
    return by_fix


def fix_key(fix_id):
    return {"decision": fix_id} if not fix_id.isdigit() else {"bug": Num(fix_id)}


def tool_fixes(by_fix):
    order = fixes.fix_ids()
    result = []
    for fix_id in sorted(by_fix, key=order.index):
        item = fix_key(fix_id)
        item["entries"] = by_fix[fix_id]
        result.append(item)
    return result


# ------------------------------------------------------------------------------------------------ writing

def compact(value):
    """@p value as JSON without spaces, the keys sorted, the numbers verbatim."""
    if isinstance(value, Num):
        return str(value)
    if value is None or isinstance(value, bool):
        return json.dumps(value)
    if isinstance(value, str):
        return json.dumps(value, ensure_ascii=True)
    if isinstance(value, list):
        return "[" + ",".join(compact(v) for v in value) + "]"
    if isinstance(value, dict):
        return "{" + ",".join(json.dumps(k, ensure_ascii=True) + ":" + compact(value[k]) for k in sorted(value)) + "}"
    fail("cannot write %r" % (value,))
    return None


def expanded(value, indent, rule, path):
    """@p value as JSON, objects and lists spread over lines while rule(path) says so, compact below."""
    if not rule(path) or not isinstance(value, (dict, list)) or not value:
        return compact(value)
    pad = " " * (indent + 1)
    if isinstance(value, dict):
        lines = [pad + json.dumps(k, ensure_ascii=True) + ": " + expanded(value[k], indent + 1, rule, path + (k,))
                 for k in sorted(value)]
        return "{\n" + ",\n".join(lines) + "\n" + " " * indent + "}"
    lines = [pad + expanded(v, indent + 1, rule, path + ("[]",)) for v in value]
    return "[\n" + ",\n".join(lines) + "\n" + " " * indent + "]"


def design_rule(path):
    """A design's file: the document, its qualities and fixes spread out, a component or a fix per line."""
    if path in ((), ("qualities",), ("toolFixes",)):
        return True
    if len(path) == 2 and path[0] == "qualities":
        return True
    if len(path) == 3 and path[0] == "qualities" and path[2] == "components":
        return True
    return False


def cases_rule(path):
    if path in ((), ("cases",), ("cases", "[]"), ("toolFixes",)):
        return True
    if path[:3] == ("cases", "[]", "result"):
        rest = path[3:]
        if rest in ((), ("components",), ("dumps",), ("dumps", "[]"), ("dumps", "[]", "vertices"), ("dump",),
                    ("dump", "vertices")):
            return True
    return False


def index_rule(path):
    return path in ((), ("designs",), ("toolFixes",), ("toolFixes", "[]"))


def write_json(path, document, rule):
    text = expanded(document, 0, rule, ()) + "\n"
    json.loads(text)  # well-formed
    path.write_text(text, encoding="utf-8", newline="\n")


# ------------------------------------------------------------------------------------------------ reading

class Transcript:
    def __init__(self, path):
        self.designs = []  # [name, kind, file, qualities]
        self.snapshots = {}  # (name, quality) -> {variant: tree}
        self.cases = []  # [name, inputs]
        self.case_snapshots = {}  # name -> {variant: tree}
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
            fail("the transcript has no margins (S): the probe did not finish")

    def dispatch(self, kind, fields):
        if kind == "D":
            name, design_kind, file, qualities = fields
            self.designs.append([name, design_kind, file, qualities.split(",")])
        elif kind == "Q":
            name, quality, variant, text = fields
            self.snapshots.setdefault((name, quality), {})[variant] = parse(text)
        elif kind == "C":
            name, text = fields
            self.cases.append([name, parse(text)])
        elif kind == "K":
            name, variant, text = fields
            self.case_snapshots.setdefault(name, {})[variant] = parse(text)
        elif kind == "S":
            (text,) = fields
            self.stats = parse(text)
        else:
            fail("unknown line kind %r" % kind)


def check_margins(stats):
    largest = float(stats["largestDegenerateTwiceArea"])
    smallest = float(stats["smallestTwiceArea"])
    cosine = float(stats["smallestCosine"])
    if largest >= MAX_DEGENERATE_TWICE_AREA:
        fail("a degenerate triangle of doubled area %g, within ten times of the threshold 1e-14" % largest)
    if smallest <= MIN_TWICE_AREA:
        fail("a triangle of doubled area %g, within ten times of the threshold 1e-14" % smallest)
    if cosine <= MIN_COSINE:
        fail("a triangle whose winding is within %g of its normals' plane" % cosine)
    if int(stats["zeroNormalSums"]) != 0 or int(stats["nanNormalSums"]) != 0:
        fail("a triangle whose normals sum to zero or NaN: its winding check means nothing")


def snapshot_pair(variants, what):
    if "java" not in variants or "qtrocket" not in variants:
        fail("%s lacks Java's or QtRocket's snapshot" % what)
    others = {k: v for k, v in variants.items() if k not in ("java", "qtrocket")}
    unknown = set(others) - set(fixes.fix_ids())
    if unknown:
        fail("%s has snapshots of unknown fixes %s" % (what, sorted(unknown)))
    return variants["java"], variants["qtrocket"], others


def main():
    if len(sys.argv) != 5:
        fail("usage: gen_figure3d_mesh_pins.py TRANSCRIPT REPOSITORY OUTPUT_DIR COMMIT")
    transcript_path, repo, output, commit = sys.argv[1:]
    repo = pathlib.Path(repo).resolve()
    output = pathlib.Path(output)
    output.mkdir(parents=True, exist_ok=True)
    transcript = Transcript(transcript_path)
    check_margins(transcript.stats)
    head = {"generator": GENERATOR, "openrocket": {"commit": commit}, "schemaVersion": Num(str(SCHEMA_VERSION))}
    files_of_fix = {fix_id: [] for fix_id in fixes.fix_ids()}

    # The designs.
    documents = {}
    index_designs = []
    for name, kind, file, qualities in transcript.designs:
        if [q for q in QUALITIES if q in qualities] != qualities:
            fail("%s: qualities %s" % (name, qualities))
        relative = pathlib.Path(file).resolve().relative_to(repo).as_posix()
        document = dict(head)
        document.update({"schema": "figure3d-meshes", "design": name, "kind": kind, "file": relative,
                         "qualities": {}})
        entries = []
        by_fix = {}
        for quality in qualities:
            variants = transcript.snapshots.get((name, quality))
            if variants is None:
                fail("%s has no snapshot at %s" % (name, quality))
            java, qt, others = snapshot_pair(variants, "%s at %s" % (name, quality))
            if "error" in java or "error" in qt:
                fail("%s at %s: building failed" % (name, quality))
            base = "/qualities/" + quality
            quality_entries = []
            document["qualities"][quality] = annotate(qt, java, base, quality_entries)
            for fix_id, pointers in attribute(quality_entries, java, others, base).items():
                by_fix.setdefault(fix_id, []).extend(pointers)
            entries += quality_entries
        document["toolFixes"] = tool_fixes(by_fix)
        documents[name] = (document, by_fix)
        index_designs.append({"design": name, "kind": kind, "file": relative,
                              "qualities": list(qualities)})

    # An example's re-save whose snapshot is the example's is not written again.
    for item in index_designs:
        name = item["design"]
        document, by_fix = documents[name]
        if item["kind"] == "example-resave" and name.startswith("resave_"):
            example = name[len("resave_"):]
            if example in documents:
                original = documents[example][0]
                if (compact(document["qualities"]["HIGH"]) == compact(original["qualities"]["HIGH"])
                        and compact(tool_fixes({k: [e for e in v if e.startswith("/qualities/HIGH/")]
                                                for k, v in documents[example][1].items()}))
                        == compact(document["toolFixes"])):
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
        variants = transcript.case_snapshots.get(name)
        if variants is None:
            fail("case %s has no snapshot" % name)
        case = {"name": name, "inputs": inputs}
        base = "/cases/%d/result" % i
        if inputs["kind"] == "primitive":
            if set(variants) != {"java"}:
                fail("primitive %s has variants %s" % (name, sorted(variants)))
            case["result"] = variants["java"]
        else:
            java, qt, others = snapshot_pair(variants, "case " + name)
            if "error" in qt:
                fail("case %s: QtRocket's snapshot fails: %s" % (name, qt["error"]))
            case_entries = []
            case["result"] = annotate(qt, java, base, case_entries)
            for fix_id, pointers in attribute(case_entries, java, others, base).items():
                case_by_fix.setdefault(fix_id, []).extend(pointers)
        cases.append(case)
    cases_document = dict(head)
    cases_document.update({"schema": "figure3d-meshes-cases", "cases": cases, "toolFixes": tool_fixes(case_by_fix)})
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
    index.update({"schema": "figure3d-meshes-index", "designs": index_designs, "cases": "cases.json",
                  "toolFixes": index_fixes, "margins": transcript.stats})
    write_json(output / "index.json", index, index_rule)


if __name__ == "__main__":
    main()
