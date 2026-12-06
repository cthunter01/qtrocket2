"""The JSON of the gui-pins families that hold QtRocket's values with Java's beside the ones QtRocket's fixes change
(Milestone 6: figure3d-meshes, figure3d-materials; README.md, "Java's values beside QtRocket's"), shared by their
generators.

A probe prints, for each table, OpenRocket's values ("java"), QtRocket's ("qtrocket": every fix on) and each fix's
alone where they differ from Java's, as CanonicalJson.java writes JSON. annotate() makes QtRocket's tree with Java's
values beside the changed ones: an object holding a changed key K also holds "java": {K: Java's value} (null where Java
has no such key); for a list of lists, or a list whose key is named "element granular", "java": {K: {"<i>": Java's
element i}} for each changed element. attribute() tells which fix changed which value (the JSON pointers, RFC 6901),
by the single-fix trees. The writers keep every number as the probe wrote it, the keys sorted.
"""
import json

MISSING = object()


class Num(str):
    """A JSON number, kept as the probe wrote it."""


def fail(message):
    raise SystemExit("annotated_json.py: " + message)


def parse(text):
    return json.loads(text, parse_float=Num, parse_int=Num)


def is_list_of_lists(value):
    return isinstance(value, list) and value != [] and all(isinstance(v, list) for v in value)


def element_granular(key, qt, java, granular_keys):
    """Whether the lists @p qt and @p java under @p key are compared element by element."""
    if not (isinstance(qt, list) and isinstance(java, list) and len(qt) == len(java)):
        return False
    return key in granular_keys or is_list_of_lists(qt) or is_list_of_lists(java)


def sparse_row(qt, java):
    """Java's element @p java of a list compared element by element: a row (a sample, a dumped vertex) as null where
    it equals QtRocket's @p qt; anything else whole."""
    if isinstance(qt, list) and isinstance(java, list) and len(qt) == len(java):
        return [None if q == j else j for q, j in zip(qt, java)]
    return java


def pointer_token(key):
    return str(key).replace("~", "~0").replace("/", "~1")


def annotate(qt, java, pointer, entries, granular_keys=()):
    """QtRocket's @p qt with Java's values of @p java beside the changed ones; @p entries gets their pointers. The
    lists under a key of @p granular_keys are compared element by element, as the lists of lists are."""
    if not isinstance(qt, dict) or not isinstance(java, dict):
        fail("annotate() of a non-object at %s" % pointer)
    result = {}
    changed = {}
    for key in sorted(set(qt) | set(java)):
        if key == "java":
            fail("a key 'java' in a probe's tree at %s" % pointer)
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
            result[key] = annotate(q, j, here, entries, granular_keys)
        elif (isinstance(q, list) and isinstance(j, list) and len(q) == len(j) and q
              and all(isinstance(v, dict) for v in q) and all(isinstance(v, dict) for v in j)):
            result[key] = [annotate(qv, jv, "%s/%d" % (here, i), entries, granular_keys)
                           for i, (qv, jv) in enumerate(zip(q, j))]
        elif element_granular(key, q, j, granular_keys):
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


def container_prefix(pointer, container):
    """The pointer of the element of the list @p container an entry belongs to: up to ".../<container>/<i>"."""
    tokens = pointer.split("/")
    for i in range(len(tokens) - 1, 0, -1):
        if tokens[i - 1] == container and tokens[i].isdigit():
            return "/".join(tokens[: i + 1])
    return pointer


def attribute(entries, java, variants, base, container):
    """{fix id: [pointer]} for @p entries (pointers relative to @p base's trees): each entry to the fixes whose own
    tree differs from Java's there, or, where none does, to the fixes whose tree changes the element of the list
    @p container ("components", "objects") it belongs to."""
    by_fix = {}
    for entry in entries:
        relative = entry[len(base):]
        java_value = resolve(java, relative)
        owners = [fix for fix, tree in variants.items() if resolve(tree, relative) != java_value]
        if not owners:
            prefix = container_prefix(relative, container)
            owners = [fix for fix, tree in variants.items()
                      if resolve(tree, prefix) != resolve(java, prefix)]
        if not owners:
            fail("no fix changes %s" % entry)
        for fix in owners:
            by_fix.setdefault(fix, []).append(entry)
    return by_fix


def fix_key(fix_id):
    """A fix's key in "toolFixes": {"bug": n} for a bug number, else {"decision": id}."""
    return {"decision": fix_id} if not fix_id.isdigit() else {"bug": Num(fix_id)}


def tool_fixes(by_fix, order):
    """"toolFixes" of a document: per fix, in @p order (the fixes' ids), the pointers of the values it changes."""
    result = []
    for fix_id in sorted(by_fix, key=order.index):
        item = fix_key(fix_id)
        item["entries"] = by_fix[fix_id]
        result.append(item)
    return result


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


def write_json(path, document, rule):
    """Writes @p document to @p path as expanded() spreads it by @p rule, with a final line break."""
    text = expanded(document, 0, rule, ()) + "\n"
    json.loads(text)  # well-formed
    path.write_text(text, encoding="utf-8", newline="\n")
