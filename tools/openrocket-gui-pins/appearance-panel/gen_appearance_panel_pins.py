#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/appearance-panel/appearance-panel.json from AppearancePanelProbe's transcript (see the
probe's class comment for its lines and README.md, "appearance-panel", for the table).

The table holds, for each design the probe was given (the 66 designs of OpenDesignsExitGolden, open-designs/
designs.py's list), its components in tree order (class, name, whether massive) and, for every massive component
and one mixed multi-component edit, the configuration dialog the tree's Edit opens: its title, its tabs, the tab it
selects, the Appearance tab's index, whether opening it changed the rocket, and the walk of the Appearance tab
(SwingFacts' entries: every widget with its text, value, state and visibility).

The walks share their entries: "entries" lists every distinct entry once, in the order of its first appearance,
"panels" every distinct walk once, as the indices of its entries (an entry's "parent" indexes the walk's own list, not
the table's), and a dialog's "panel" is the index of its walk: the 1040 walks have about 50,000 entries, of which 371
differ, and 179 walks differ. Likewise "tabSets" lists every distinct list of a dialog's tab titles once, and a
dialog's "tabs" is its index. One design per line of its head, one dialog per line.

usage: gen_appearance_panel_pins.py TRANSCRIPT OUTPUT COMMIT
"""
import json
import sys

SCHEMA_VERSION = 1

ENTRY_KINDS = {"MENU", "ITEM", "CHECKITEM", "RADIOITEM", "SEPARATOR", "KEBAB", "BUTTON", "DROPDOWN", "TOGGLE", "CHECK",
               "RADIO", "COMBO", "SPINNER", "SLIDER", "FIELD", "TEXTAREA", "LABEL", "UNIT", "COLOR", "LIST", "TABLE",
               "TREE", "DESCRIPTION", "TABS", "TAB", "BORDER", "POPUP"}

# The members of an entry in the order the table writes them; the probe's others follow in its order.
FIRST = ["parent", "kind", "name", "text", "keys", "tip", "tipKeys"]


def fail(message):
    raise SystemExit("gen_appearance_panel_pins.py: " + message)


def unescape(text):
    """The probe's esc() undone: \\\\, \\n and \\t; <null> is None."""
    if text == "<null>":
        return None
    out = []
    i = 0
    while i < len(text):
        c = text[i]
        if c == "\\" and i + 1 < len(text):
            n = text[i + 1]
            replacement = {"\\": "\\", "n": "\n", "t": "\t"}.get(n)
            if replacement is None:
                fail("unknown escape \\%s in %r" % (n, text))
            out.append(replacement)
            i += 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


def boolean(text):
    if text not in ("true", "false"):
        fail("not a boolean: %r" % text)
    return text == "true"


def canonical(entry):
    out = {key: entry[key] for key in FIRST if key in entry}
    for key, value in entry.items():
        if key not in out:
            out[key] = value
    return out


def to_json(value):
    return json.dumps(value, ensure_ascii=True, separators=(",", ":"), allow_nan=False)


class Reader:
    def __init__(self):
        self.designs = []
        self.design = None
        self.dialog = None
        self.entries = []
        self.entry_index = {}
        self.tab_sets = []
        self.tab_set_index = {}
        self.panels = []
        self.panel_index = {}

    def entry_id(self, entry):
        text = to_json(canonical(entry))
        if text not in self.entry_index:
            self.entry_index[text] = len(self.entries)
            self.entries.append(canonical(entry))
        return self.entry_index[text]

    def panel_id(self, panel):
        text = to_json(panel)
        if text not in self.panel_index:
            self.panel_index[text] = len(self.panels)
            self.panels.append(panel)
        return self.panel_index[text]

    def tab_set_id(self, tabs):
        text = to_json(tabs)
        if text not in self.tab_set_index:
            self.tab_set_index[text] = len(self.tab_sets)
            self.tab_sets.append(tabs)
        return self.tab_set_index[text]

    def read(self, path):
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
        if self.design is not None:
            fail("the transcript ends inside the design %s" % self.design["name"])

    def dispatch(self, kind, fields):
        if kind == "D":
            name, design_kind, file, count = fields
            self.design = {"name": name, "kind": design_kind, "file": unescape(file), "count": int(count),
                           "components": [], "dialogs": []}
        elif kind == "C":
            index, class_name, name, massive = fields
            if int(index) != len(self.design["components"]):
                fail("%s: component %s out of order" % (self.design["name"], index))
            self.design["components"].append([class_name, unescape(name), boolean(massive)])
        elif kind == "P":
            (head,) = fields
            dialog = json.loads(head)
            components = self.design["components"]
            if not 0 <= dialog["component"] < len(components) or not components[dialog["component"]][2]:
                fail("%s: a dialog of the component %s, not a massive one" % (self.design["name"], dialog["component"]))
            if not 0 <= dialog["appearance"] < len(dialog["tabs"]):
                fail("%s: no Appearance tab" % self.design["name"])
            dialog["tabs"] = self.tab_set_id(dialog["tabs"])
            dialog["panel"] = []
            self.dialog = dialog
            self.panel = []
        elif kind == "E":
            (text,) = fields
            entry = json.loads(text)
            if entry.get("kind") not in ENTRY_KINDS:
                fail("no entry kind %r" % entry.get("kind"))
            if not -1 <= entry.get("parent", -1) < len(self.panel):
                fail("a parent out of range")
            self.panel.append(entry)
            self.dialog["panel"].append(self.entry_id(entry))
        elif kind == "ENDP":
            self.dialog["panel"] = self.panel_id(self.dialog["panel"])
            self.design["dialogs"].append(self.dialog)
            self.dialog = None
        elif kind == "END":
            if len(self.design["components"]) != self.design["count"]:
                fail("%s: %d components, not %d" % (self.design["name"], len(self.design["components"]),
                                                     self.design["count"]))
            del self.design["count"]
            self.designs.append(self.design)
            self.design = None
        else:
            fail("unknown line kind %r" % kind)


DIALOG_KEYS = ["component", "with", "title", "tabs", "selected", "appearance", "changed", "panel"]


def write_document(path, head, reader):
    lines = ["{"]
    for key, value in head.items():
        lines.append(" {}: {},".format(json.dumps(key), to_json(value)))
    lines.append(' "tabSets": [')
    for i, tabs in enumerate(reader.tab_sets):
        lines.append("  " + to_json(tabs) + ("," if i + 1 < len(reader.tab_sets) else ""))
    lines.append(" ],")
    lines.append(' "entries": [')
    for i, entry in enumerate(reader.entries):
        lines.append("  " + to_json(entry) + ("," if i + 1 < len(reader.entries) else ""))
    lines.append(" ],")
    lines.append(' "panels": [')
    for i, panel in enumerate(reader.panels):
        lines.append("  " + to_json(panel) + ("," if i + 1 < len(reader.panels) else ""))
    lines.append(" ],")
    lines.append(' "designs": [')
    for i, design in enumerate(reader.designs):
        lines.append("  {")
        for key in ("name", "kind", "file"):
            lines.append("   {}: {},".format(json.dumps(key), to_json(design[key])))
        lines.append('   "components": {},'.format(to_json(design["components"])))
        lines.append('   "dialogs": [')
        dialogs = design["dialogs"]
        for j, dialog in enumerate(dialogs):
            ordered = {key: dialog[key] for key in DIALOG_KEYS if key in dialog}
            lines.append("    " + to_json(ordered) + ("," if j + 1 < len(dialogs) else ""))
        lines.append("   ]")
        lines.append("  }" + ("," if i + 1 < len(reader.designs) else ""))
    lines.append(" ]")
    lines.append("}")
    text = "\n".join(lines) + "\n"
    json.loads(text)  # well-formed
    with open(path, "w", encoding="utf-8", newline="\n") as out:
        out.write(text)


def main():
    if len(sys.argv) != 4:
        fail("usage: gen_appearance_panel_pins.py TRANSCRIPT OUTPUT COMMIT")
    transcript, output, commit = sys.argv[1:]
    reader = Reader()
    reader.read(transcript)
    head = {
        "schema": "appearance-panel",
        "schemaVersion": SCHEMA_VERSION,
        "generator": "tools/openrocket-gui-pins/generate.sh appearance-panel (AppearancePanelProbe)",
        "openrocket": {"commit": commit},
    }
    write_document(output, head, reader)


if __name__ == "__main__":
    main()
