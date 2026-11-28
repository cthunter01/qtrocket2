#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/materials/materials.json from MaterialsProbe's transcript (see the probe's class
comment for its records and README.md, "materials", for the table).

The table holds OpenRocket's Materials preference page and its custom material dialog: "tables" (the page's table over
two designs: its rows with their texts, the buttons' states per selection, a sequence of header clicks with the sort
keys and the view's order), "dialogs" (the custom material dialog as each of its entry points opens it: its head and
its walk in SwingFacts' format, every entry with an id as the family design-tab gives them: the dialog's id, then
"/<kind>:<label>") and "scenarios" (the page's, a combo box's and the preferences dialog's actions with the state
before and after; where OpenRocket's bugs 73-85 change the result, "qtRocket" is the result of QtRocket's fix).

usage: gen_materials_pins.py TRANSCRIPT OUTPUT COMMIT
"""
import json
import sys

SCHEMA_VERSION = 1

ENTRY_KINDS = {"MENU", "ITEM", "CHECKITEM", "RADIOITEM", "SEPARATOR", "KEBAB", "BUTTON", "DROPDOWN", "TOGGLE", "CHECK",
               "RADIO", "COMBO", "SPINNER", "SLIDER", "FIELD", "TEXTAREA", "LABEL", "UNIT", "COLOR", "LIST", "TABLE",
               "TREE", "DESCRIPTION", "TABS", "TAB", "BORDER", "POPUP"}

# The members of an entry in the order the table writes them; the probe's others follow in its order.
FIRST = ["id", "parent", "kind", "name", "text", "keys", "tip", "tipKeys"]

# The bugs of the materials (plan 12.4) a scenario may name.
BUGS = set(range(73, 86))


def fail(message):
    raise SystemExit("gen_materials_pins.py: " + message)


def read(path):
    tables, dialogs, scenarios = [], [], []
    dialog = None
    with open(path, encoding="utf-8") as transcript:
        for number, raw in enumerate(transcript, 1):
            line = raw.rstrip("\n")
            if not line:
                continue
            kind, _, rest = line.partition("\t")
            try:
                if kind == "TABLE":
                    tables.append(json.loads(rest))
                elif kind == "DIALOG":
                    if dialog is not None:
                        fail("line %d: a dialog inside %s" % (number, dialog["dialog"]["id"]))
                    dialog = {"dialog": json.loads(rest), "entries": []}
                elif kind == "E":
                    if dialog is None:
                        fail("line %d: an entry outside a dialog" % number)
                    entry = json.loads(rest)
                    if entry.get("kind") not in ENTRY_KINDS:
                        fail("line %d: no entry kind %r" % (number, entry.get("kind")))
                    parent = entry.get("parent", -1)
                    if not -1 <= parent < len(dialog["entries"]):
                        fail("line %d: parent %d out of range" % (number, parent))
                    dialog["entries"].append(entry)
                elif kind == "END":
                    if dialog is None:
                        fail("line %d: END outside a dialog" % number)
                    dialogs.append(dialog)
                    dialog = None
                elif kind == "SCENARIO":
                    scenarios.append(json.loads(rest))
                else:
                    fail("line %d: unknown record kind %r" % (number, kind))
            except (ValueError, KeyError, TypeError) as error:
                fail("line %d (%r): %s" % (number, line[:80], error))
    if dialog is not None:
        fail("the transcript ends inside the dialog %s" % dialog["dialog"]["id"])
    return tables, dialogs, scenarios


def check(tables, dialogs, scenarios):
    ids = [t["id"] for t in tables] + [d["dialog"]["id"] for d in dialogs] + [s["id"] for s in scenarios]
    if len(set(ids)) != len(ids):
        fail("an id twice")
    for table in tables:
        count = len(table["rows"])
        if len(table["states"]["rows"]) != count:
            fail("%s: %d row states for %d rows" % (table["id"], len(table["states"]["rows"]), count))
        for sort in table["sorts"]:
            if sorted(sort["order"]) != list(range(count)):
                fail("%s: a sort's order is no permutation of the rows" % table["id"])
    for scenario in scenarios:
        bugs = scenario.get("bugs", [])
        if not set(bugs) <= BUGS:
            fail("%s: bugs %r beyond 73-85" % (scenario["id"], bugs))
        if bool(bugs) != ("qtRocket" in scenario):
            fail("%s: a QtRocket result without a bug or a bug without one" % scenario["id"])


# The kinds whose text is the value they show (a number, a unit, a field's text, a combo box's selected item): their
# label is what they are, the property their model binds, else their tooltip's one key or their tooltip, before what
# they show, so that a changed default or value does not rename them (nor their siblings' "#2", "#3").
VALUE_KINDS = {"SPINNER", "SLIDER", "UNIT", "FIELD", "TEXTAREA", "COMBO"}


def label(entry):
    if entry["kind"] in VALUE_KINDS:
        if entry.get("name"):
            return entry["name"]
        tip_keys = entry.get("tipKeys")
        if tip_keys and len(tip_keys) == 1:
            return tip_keys[0]
        if entry.get("tip"):
            return entry["tip"]
    for member in ("keys", "tipKeys"):
        keys = entry.get(member)
        if keys and len(keys) == 1:
            if member == "keys" or not entry.get("text"):
                return keys[0]
    for member in ("text", "tip", "name"):
        if entry.get(member):
            return entry[member]
    return ""


def give_ids(dialog):
    taken = set()
    for entry in dialog["entries"]:
        parent = entry.get("parent", -1)
        base = (dialog["dialog"]["id"] if parent < 0 else dialog["entries"][parent]["id"]) + "/"
        base += entry["kind"].lower() + ":" + label(entry).replace("\n", " ")
        entry_id = base
        n = 1
        while entry_id in taken:
            n += 1
            entry_id = "%s#%d" % (base, n)
        taken.add(entry_id)
        entry["id"] = entry_id


def ordered(entry):
    out = {key: entry[key] for key in FIRST if key in entry}
    for key, value in entry.items():
        if key not in out:
            out[key] = value
    return out


def to_json(value):
    return json.dumps(value, ensure_ascii=True, separators=(",", ":"), allow_nan=False)


def object_lines(value, indent, lists=()):
    """An object with one member per line; the members named in @p lists as arrays of one element per line."""
    pad = " " * indent
    lines = [pad + "{"]
    items = list(value.items())
    for i, (key, member) in enumerate(items):
        comma = "," if i + 1 < len(items) else ""
        if key in lists and isinstance(member, list) and member:
            lines.append('{} {}: ['.format(pad, json.dumps(key)))
            for j, element in enumerate(member):
                lines.append(pad + "  " + to_json(element) + ("," if j + 1 < len(member) else ""))
            lines.append(pad + " ]" + comma)
        else:
            lines.append("{} {}: {}{}".format(pad, json.dumps(key), to_json(member), comma))
    lines.append(pad + "}")
    return lines


def write_document(path, head, tables, dialogs, scenarios):
    lines = ["{"]
    for key, value in head.items():
        lines.append(" {}: {},".format(json.dumps(key), to_json(value)))

    def array(name, elements, render, last=False):
        lines.append(' "{}": ['.format(name))
        for i, element in enumerate(elements):
            block = render(element)
            if i + 1 < len(elements):
                block[-1] += ","
            lines.extend(block)
        lines.append(" ]" + ("" if last else ","))

    def table_lines(table):
        states = table["states"]
        flat = {key: value for key, value in table.items() if key != "states"}
        block = object_lines(flat, 2, lists=("rows", "sorts"))
        # The states after the rows: one per line too.
        state_lines = ['   "states": {']
        state_items = list(states.items())
        for i, (key, value) in enumerate(state_items):
            comma = "," if i + 1 < len(state_items) else ""
            if key == "rows":
                state_lines.append('    "rows": [')
                for j, element in enumerate(value):
                    state_lines.append("     " + to_json(element) + ("," if j + 1 < len(value) else ""))
                state_lines.append("    ]" + comma)
            else:
                state_lines.append('    {}: {}{}'.format(json.dumps(key), to_json(value), comma))
        state_lines.append("   }")
        block[-2] += ","
        return block[:-1] + state_lines + block[-1:]

    def dialog_lines(dialog):
        block = ["  {", '   "dialog": {},'.format(to_json(dialog["dialog"])), '   "entries": [']
        entries = dialog["entries"]
        for j, entry in enumerate(entries):
            block.append("    " + to_json(ordered(entry)) + ("," if j + 1 < len(entries) else ""))
        block.extend(["   ]", "  }"])
        return block

    def scenario_lines(scenario):
        return object_lines(scenario, 2, lists=("steps",))

    array("tables", tables, table_lines)
    array("dialogs", dialogs, dialog_lines)
    array("scenarios", scenarios, scenario_lines, last=True)
    lines.append("}")
    text = "\n".join(lines) + "\n"
    json.loads(text)  # well-formed
    with open(path, "w", encoding="utf-8", newline="\n") as out:
        out.write(text)


def main():
    if len(sys.argv) != 4:
        fail("usage: gen_materials_pins.py TRANSCRIPT OUTPUT COMMIT")
    transcript, output, commit = sys.argv[1:]
    tables, dialogs, scenarios = read(transcript)
    check(tables, dialogs, scenarios)
    for dialog in dialogs:
        give_ids(dialog)
    head = {
        "schema": "materials",
        "schemaVersion": SCHEMA_VERSION,
        "generator": "tools/openrocket-gui-pins/generate.sh materials (MaterialsProbe)",
        "openrocket": {"commit": commit},
    }
    write_document(output, head, tables, dialogs, scenarios)


if __name__ == "__main__":
    main()
