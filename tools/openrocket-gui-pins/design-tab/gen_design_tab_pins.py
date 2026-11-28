#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/design-tab/inventory.json from DesignTabInventoryProbe's transcript (see the probe's
class comment for its lines and README.md, "design-tab", for the table).

The table is the inventory of OpenRocket's Design tab: its surfaces (the window's menus, the component tree's popup,
the design panel, the design view's ribbon and footer, the calipers' panel and popup, the configuration dialog of
every component kind and of a mixed selection, the preferences dialog's tabs with the UI, Materials and Graphics
pages, and the dialogs the tab reaches), each a list of entries in the order Swing holds them (SwingFacts' format;
their keys are those of messages.properties whose English is the text, narrowed by the probe to those the translator
was asked for while the surface was made: RecordingTranslator). The generator gives every entry a stable id: its
parent's id (the surface's for a top-level entry) and "/<kind>:<label>", where the label is the entry's key when
exactly one is left, else its text, else its tooltip's one key or its tooltip, else its model's property, else
nothing; for an entry that shows a value (a spinner, slider, unit selector, field, text area or combo box) its
model's property, else its tooltip's one key or its tooltip, comes first; an id a sibling already took gets "#2",
"#3", ... in order. So an id names where the entry lives (the menu
path, the dialog and tab, the titled border) and what it is:
"new/stage/menubar/menu:main.menu.file/item:main.menu.file.exportDecal".

usage: gen_design_tab_pins.py TRANSCRIPT OUTPUT COMMIT
"""
import json
import sys

SCHEMA_VERSION = 1

SURFACE_KINDS = {"menubar", "popup", "design-panel", "rocket-panel", "calipers", "caliper-popup", "config-dialog",
                 "preferences", "dialog"}

ENTRY_KINDS = {"MENU", "ITEM", "CHECKITEM", "RADIOITEM", "SEPARATOR", "KEBAB", "BUTTON", "DROPDOWN", "TOGGLE", "CHECK",
               "RADIO", "COMBO", "SPINNER", "SLIDER", "FIELD", "TEXTAREA", "LABEL", "UNIT", "COLOR", "LIST", "TABLE",
               "TREE", "DESCRIPTION", "TABS", "TAB", "BORDER", "POPUP"}

# The members of an entry in the order the table writes them; the probe's others follow in its order.
FIRST = ["id", "parent", "kind", "name", "text", "keys", "tip", "tipKeys"]


def fail(message):
    raise SystemExit("gen_design_tab_pins.py: " + message)


def read(path):
    surfaces = []
    surface = None
    with open(path, encoding="utf-8") as transcript:
        for number, raw in enumerate(transcript, 1):
            line = raw.rstrip("\n")
            if not line:
                continue
            kind, _, rest = line.partition("\t")
            try:
                if kind == "SURFACE":
                    if surface is not None:
                        fail("line %d: a surface inside %s" % (number, surface["id"]))
                    surface = json.loads(rest)
                    if surface.get("kind") not in SURFACE_KINDS:
                        fail("line %d: no surface kind %r" % (number, surface.get("kind")))
                    surface["entries"] = []
                elif kind == "E":
                    entry = json.loads(rest)
                    if entry.get("kind") not in ENTRY_KINDS:
                        fail("line %d: no entry kind %r" % (number, entry.get("kind")))
                    parent = entry.get("parent", -1)
                    if not -1 <= parent < len(surface["entries"]):
                        fail("line %d: parent %d out of range" % (number, parent))
                    surface["entries"].append(entry)
                elif kind == "END":
                    surfaces.append(surface)
                    surface = None
                else:
                    fail("line %d: unknown line kind %r" % (number, kind))
            except (ValueError, KeyError, TypeError) as error:
                fail("line %d (%r): %s" % (number, line[:80], error))
    if surface is not None:
        fail("the transcript ends inside the surface %s" % surface["id"])
    ids = [s["id"] for s in surfaces]
    if len(set(ids)) != len(ids):
        fail("a surface id twice")
    return surfaces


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


def give_ids(surface):
    taken = set()
    for entry in surface["entries"]:
        parent = entry.get("parent", -1)
        base = (surface["id"] if parent < 0 else surface["entries"][parent]["id"]) + "/" + entry["kind"].lower() + ":"
        base += label(entry).replace("\n", " ")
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


def write_document(path, head, surfaces):
    lines = ["{"]
    for key, value in head.items():
        lines.append(" {}: {},".format(json.dumps(key), to_json(value)))
    lines.append(' "surfaces": [')
    for i, surface in enumerate(surfaces):
        surface_head = {key: value for key, value in surface.items() if key != "entries"}
        lines.append("  {")
        lines.append('   "surface": {},'.format(to_json(surface_head)))
        lines.append('   "entries": [')
        entries = surface["entries"]
        for j, entry in enumerate(entries):
            lines.append("    " + to_json(ordered(entry)) + ("," if j + 1 < len(entries) else ""))
        lines.append("   ]")
        lines.append("  }" + ("," if i + 1 < len(surfaces) else ""))
    lines.append(" ]")
    lines.append("}")
    text = "\n".join(lines) + "\n"
    json.loads(text)  # well-formed
    with open(path, "w", encoding="utf-8", newline="\n") as out:
        out.write(text)


def main():
    if len(sys.argv) != 4:
        fail("usage: gen_design_tab_pins.py TRANSCRIPT OUTPUT COMMIT")
    transcript, output, commit = sys.argv[1:]
    surfaces = read(transcript)
    for surface in surfaces:
        give_ids(surface)
    head = {
        "schema": "design-tab",
        "schemaVersion": SCHEMA_VERSION,
        "generator": "tools/openrocket-gui-pins/generate.sh design-tab (DesignTabInventoryProbe)",
        "openrocket": {"commit": commit},
    }
    write_document(output, head, surfaces)


if __name__ == "__main__":
    main()
