#!/usr/bin/env python3
"""Writes tests/data/goldens/gui/simulation-extensions/simulation-extensions.json from the transcript of
SimulationExtensionsProbe (see its class comment for the records, and README.md, "simulation-extensions", for the
table).

The table holds what OpenRocket's simulation options tab shows of a simulation's extensions over the example designs
whose simulations hold some ("designs": "Simulation extensions" and "Simulation scripting", each simulation's status,
extensions (id, name, configuration), list rows (the name and the buttons), the line shown without extensions, the
"Copy extension" submenu, and the dialog of each row's Configure but a script's: its title, modality, default button,
Escape, whether it is resizable, its widgets and the configuration after Close), and the edits of QtRocket's exit
SimulationExtensionsExitGolden on "Simulation extensions" ("edits": each step with what it typed or chose, the dialog
it opened, a configure's dialog after the typing, and then every simulation's status and extensions and the edited
simulation's rows and "Copy extension" submenu).

QtRocket's fixes, applied here (the values they change hold QtRocket's, with OpenRocket's beside them as "java": {...};
"toolFixes" lists their JSON pointers by bug):
- OpenRocket bug 136: adding, copying, configuring or deleting an extension is no change of the simulation in
  OpenRocket, whose status stays; QtRocket's record of a run keeps the extensions it ran with, so a simulation whose
  extensions are no longer the loaded design's is OUTDATED.
- OpenRocket bug 139: every Roll Control slider spans 0..1000 SI units in OpenRocket; QtRocket's spans its row's range
  (the row's DoubleModel's minimum and maximum, the slider's position Java's ValueSliderModel's over them), with
  OpenRocket bug 140's fix of the Max Fin Angle row's maximum (FinSet.MAX_CANT_RADIANS where Java has 0.25 rad).
The generator checks the records against each other (the rows the extensions' names, the "Copy extension" submenu the
document's simulations with extensions, a configurator's title its extension's name and its Close no change) and
writes no number of its own but the counts and the fixed slider positions.

usage: gen_simulation_extensions_pins.py TRANSCRIPT OUTPUT COMMIT
"""
import pathlib
import sys

sys.dont_write_bytecode = True  # no __pycache__ in the repository
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "shared"))

from annotated_json import Num, parse, write_json  # noqa: E402 - shared/annotated_json.py

SCHEMA_VERSION = 1
GENERATOR = "tools/openrocket-gui-pins/generate.sh simulation-extensions (SimulationExtensionsProbe)"
DESIGNS = ("Simulation extensions", "Simulation scripting")
EDITED = "Simulation extensions"
EDITS = EDITED + " (edits)"
ROLL_CONTROL = "info.openrocket.core.simulation.extension.example.RollControl"
SCRIPTS = ("info.openrocket.core.simulation.extension.impl.ScriptingExtension",
           "info.openrocket.core.simulation.extension.impl.JavaCode")
SLIDER_STEPS = 1000

EXPANDED = {
    (), ("toolFixes",),
    ("designs",), ("designs", "[]"), ("designs", "[]", "simulations"), ("designs", "[]", "simulations", "[]"),
    ("designs", "[]", "simulations", "[]", "extensions"), ("designs", "[]", "simulations", "[]", "copyMenu"),
    ("designs", "[]", "simulations", "[]", "configurators"),
    ("designs", "[]", "simulations", "[]", "configurators", "[]"),
    ("designs", "[]", "simulations", "[]", "configurators", "[]", "walk"),
    ("edits",), ("edits", "steps"), ("edits", "steps", "[]"), ("edits", "steps", "[]", "walk"),
    ("edits", "steps", "[]", "simulations"), ("edits", "steps", "[]", "simulations", "[]"),
    ("edits", "steps", "[]", "simulations", "[]", "extensions"), ("edits", "steps", "[]", "copyMenu"),
}


def fail(message):
    raise SystemExit("gen_simulation_extensions_pins.py: " + message)


def records(path):
    """The records of the transcript: (line number, kind, parsed JSON)."""
    result = []
    with open(path, encoding="utf-8") as transcript:
        for number, line in enumerate(transcript, 1):
            line = line.rstrip("\n")
            if not line:
                continue
            kind, _, text = line.partition("\t")
            result.append((number, kind, parse(text)))
    return result


def require(where, record, keys, optional=()):
    """@p record with exactly @p keys (those of @p optional may be missing)."""
    missing = [k for k in keys if k not in record and k not in optional]
    extra = [k for k in record if k not in keys]
    if missing or extra:
        fail("%s: keys %s missing, %s unexpected" % (where, missing, extra))
    return {k: record.get(k) for k in keys}


def extensions_of(where, extensions):
    result = []
    for extension in extensions:
        entry = require(where, extension, ("id", "name", "config"))
        entry["config"] = [require(where, e, ("key", "type", "value")) for e in extension["config"]]
        result.append(entry)
    return result


def same_extensions(a, b):
    """Whether two simulations' extensions are the same, as QtRocket's SimulationExtensionSnapshot::matches() compares
    them: the same ids in the same order, each configuration with the same entries (in any order)."""
    if len(a) != len(b):
        return False
    for x, y in zip(a, b):
        if x["id"] != y["id"]:
            return False
        entries = lambda config: sorted((e["key"], e["type"], e["value"]) for e in config)  # noqa: E731
        if entries(x["config"]) != entries(y["config"]):
            return False
    return True


def check_tab(where, tab, extensions, copy_menu):
    """The rows, the empty line and the "Copy extension" submenu of a tab over a simulation with @p extensions in a
    document whose "Copy extension" submenu should be @p copy_menu."""
    rows = [require(where, r, ("name", "buttons")) for r in tab["rows"]]
    if [r["name"] for r in rows] != [e["name"] for e in extensions]:
        fail("%s: the rows are not the extensions' names" % where)
    for row in rows:
        if row["buttons"][-1:] != ["DELETE"]:
            fail("%s: a row without Delete last" % where)
    empty = tab.get("empty")
    if (empty is None) != bool(extensions):
        fail("%s: the empty line is %s with %d extensions" % (where, empty, len(extensions)))
    if empty is not None:
        empty = require(where, empty, ("text",))["text"]
    if tab["copyMenu"] != copy_menu:
        fail("%s: the Copy extension submenu is not the document's" % where)
    return rows, empty


def expected_copy_menu(simulations):
    """The "Copy extension" submenu of a document whose simulations are @p simulations (SimulationOptionsPanel.
    updateExtensionMenuCopyExtension(): each simulation with extensions, its extensions' names), walked."""
    lines = []
    for simulation in simulations:
        if simulation["extensions"]:
            lines.append("    MENU [%s] enabled=true" % simulation["name"])
            for extension in simulation["extensions"]:
                lines.append("      ITEM [%s] enabled=true icon=false tip=null" % extension["name"])
    return ["  MENU [Copy extension] enabled=true"] + lines if lines else []


def slider_position(value, minimum, maximum):
    """Java's ValueSliderModel.getValue() of a linear model over [minimum, maximum] (QtRocket's SliderMapping::
    positionOf()), in 1000 steps."""
    if value <= minimum:
        return 0
    if value >= maximum:
        return SLIDER_STEPS
    x = (value - minimum) * 1.0 / (maximum - minimum)
    return int(x * SLIDER_STEPS)


def walk_of(where, walk, extension_id, max_cant, pointer, fixed):
    """A configurator's walk as the table holds it; Roll Control's slider positions fixed (bugs 139, 140), their
    pointers into @p fixed."""
    result = []
    label = None
    for index, entry in enumerate(walk):
        kind = entry.get("kind")
        if kind in ("LABEL", "UNIT", "TEXT", "BUTTON"):
            item = require(where, entry, ("kind", "text"))
            if kind == "LABEL":
                label = item["text"]
        elif kind == "SPINNER":
            item = require(where, entry, ("kind", "text", "value", "si"), optional=("si",))
            del item["si"]
        elif kind == "SLIDER":
            item = require(where, entry, ("kind", "min", "max", "position", "si", "rangeMin", "rangeMax"),
                           optional=("si", "rangeMin", "rangeMax"))
            si, low, high = item.pop("si"), item.pop("rangeMin"), item.pop("rangeMax")
            if extension_id == ROLL_CONTROL:
                if si is None or str(item["min"]) != "0" or str(item["max"]) != str(SLIDER_STEPS):
                    fail("%s: a Roll Control slider without its DoubleModel or not over 0..1000" % where)
                maximum = float(max_cant) if label == "Max Fin Angle:" else float(high)
                position = slider_position(float(si), float(low), maximum)
                if str(position) != str(item["position"]):
                    item["java"] = {"position": item["position"]}
                    item["position"] = Num(str(position))
                    fixed.append("%s/%d/position" % (pointer, index))
        else:
            fail("%s: a widget of the kind %r" % (where, kind))
        result.append(item)
    return result


def configurator_of(where, record, simulation, max_cant, pointer, fixed):
    configurator = require(where, record, ("simulation", "row", "title", "modality", "defaultButton", "escape",
                                           "resizable", "walk", "configAfterClose"))
    row = int(record["row"])
    if row >= len(simulation["extensions"]):
        fail("%s: no extension in the row %d" % (where, row))
    extension = simulation["extensions"][row]
    if configurator["title"] != extension["name"]:
        fail("%s: the title is not the extension's name" % where)
    after = [require(where, e, ("key", "type", "value")) for e in record["configAfterClose"]]
    if after != extension["config"]:
        fail("%s: Close changed the configuration" % where)
    del configurator["simulation"]
    configurator["row"] = Num(str(row))
    configurator["walk"] = walk_of(where, record["walk"], extension["id"], max_cant, pointer + "/walk", fixed)
    configurator["configAfterClose"] = after
    return configurator


def with_status(where, simulation, loaded, pointer, fixed):
    """@p simulation with QtRocket's status (OpenRocket bug 136): OUTDATED once its extensions are not @p loaded's."""
    if simulation["status"] != "LOADED":
        fail("%s: the status of %r is %s" % (where, simulation["name"], simulation["status"]))
    if not same_extensions(simulation["extensions"], loaded["extensions"]):
        simulation["java"] = {"status": simulation["status"]}
        simulation["status"] = "OUTDATED"
        fixed.append(pointer + "/status")
    return simulation


# The JSON pointers of the values QtRocket's fixes change, by bug.
FIXED = {"136": [], "139": []}


def read(path):
    facts = None
    designs = []
    current = None
    steps = []
    edits = None
    for number, kind, record in records(path):
        where = "line %d (%s)" % (number, kind)
        if kind == "FACTS":
            facts = require(where, record, ("maxCantRadians",))
            continue
        if facts is None:
            fail("%s: before FACTS" % where)
        if kind == "DESIGN":
            if current is not None:
                fail("%s: the design %r did not end" % (where, current["name"]))
            current = require(where, record, ("name", "file", "simulations"))
            current["simulations"] = []
            current["count"] = int(record["simulations"])
            if current["name"] == EDITS:
                edits = current
            continue
        if current is None:
            fail("%s: outside a design" % where)
        design = len(designs)
        if kind == "SIMULATION":
            if current is edits:
                fail("%s: a simulation of the edits" % where)
            simulation = require(where, record, ("index", "name", "status", "extensions", "rows", "empty",
                                                 "copyMenu"), optional=("empty",))
            index = len(current["simulations"])
            if str(record["index"]) != str(index):
                fail("%s: the simulation %s, not %d" % (where, record["index"], index))
            simulation["index"] = Num(str(index))
            simulation["extensions"] = extensions_of(where, record["extensions"])
            simulation["configurators"] = []
            current["simulations"].append(simulation)
        elif kind == "CONFIGURATOR":
            simulation = current["simulations"][-1] if current["simulations"] else None
            if simulation is None or str(record["simulation"]) != str(simulation["index"]):
                fail("%s: not after its simulation" % where)
            pointer = "/designs/%d/simulations/%s/configurators/%d" % (design, simulation["index"],
                                                                       len(simulation["configurators"]))
            simulation["configurators"].append(configurator_of(where, record, simulation, facts["maxCantRadians"],
                                                               pointer, FIXED["139"]))
        elif kind == "STEP":
            if current is not edits:
                fail("%s: a step outside the edits" % where)
            steps.append(record)
        elif kind == "STATE":
            if current is not edits or not steps or str(record["step"]) != str(steps[-1]["step"]):
                fail("%s: not after its step" % where)
            steps[-1] = (steps[-1], record)
        elif kind == "END":
            if record.get("name") != current["name"]:
                fail("%s: the end of %r, not of %r" % (where, record.get("name"), current["name"]))
            if current is not edits:
                if len(current["simulations"]) != current["count"]:
                    fail("%s: %d simulations, not %d" % (where, len(current["simulations"]), current["count"]))
                del current["count"]
                designs.append(current)
            current = None
        else:
            fail("%s: unknown record" % where)
    if current is not None:
        fail("the transcript ends inside the design %r" % current["name"])
    if tuple(d["name"] for d in designs) != DESIGNS:
        fail("the designs are %s, not %s" % ([d["name"] for d in designs], list(DESIGNS)))
    if edits is None:
        fail("no edits")
    return facts, designs, steps


def finish_designs(designs):
    """The designs' tabs checked and written as the table holds them."""
    for d, design in enumerate(designs):
        copy_menu = expected_copy_menu(design["simulations"])
        for simulation in design["simulations"]:
            where = "%s, %s" % (design["name"], simulation["name"])
            rows, empty = check_tab(where, simulation, simulation["extensions"], copy_menu)
            simulation["rows"], simulation["empty"] = rows, empty
            configurable = [r for r, e in zip(rows, simulation["extensions"])
                            if "CONFIGURE" in r["buttons"] and e["id"] not in SCRIPTS]
            if len(configurable) != len(simulation["configurators"]):
                fail("%s: %d rows with Configure, %d dialogs" % (where, len(configurable),
                                                                 len(simulation["configurators"])))
            with_status(where, simulation, simulation, "/designs/%d/simulations/%s" % (d, simulation["index"]),
                        FIXED["136"])
    return designs


def finish_edits(facts, designs, steps):
    """The edits' steps checked and written as the table holds them."""
    loaded = designs[DESIGNS.index(EDITED)]["simulations"]
    result = []
    for index, pair in enumerate(steps):
        if not isinstance(pair, tuple):
            fail("the step %d has no state" % index)
        step, state = pair
        where = "the step %d" % index
        action = step.get("action")
        keys = {"configure": ("step", "session", "action", "simulation", "row", "field", "text", "unit", "dialog",
                              "walk"),
                "copy": ("step", "session", "action", "simulation", "path", "dialog"),
                "delete": ("step", "session", "action", "simulation", "row", "dialog")}.get(action)
        if keys is None or str(step["step"]) != str(index):
            fail("%s: not a step %d of a known action" % (where, index))
        entry = require(where, step, keys)
        for key in ("step", "session", "simulation", "row"):
            if key in entry:
                entry[key] = Num(str(entry[key]))
        simulations = []
        for s, simulation in enumerate(state["simulations"]):
            item = require(where, simulation, ("index", "name", "status", "extensions"))
            item["index"] = Num(str(s))
            item["extensions"] = extensions_of(where, simulation["extensions"])
            simulations.append(with_status(where, item, loaded[s], "/edits/steps/%d/simulations/%d" % (index, s),
                                           FIXED["136"]))
        edited = simulations[int(entry["simulation"])]
        tab = require(where, state, ("step", "simulations", "rows", "empty", "copyMenu"), optional=("empty",))
        entry["rows"], entry["empty"] = check_tab(where, tab, edited["extensions"], expected_copy_menu(simulations))
        entry["copyMenu"] = tab["copyMenu"]
        entry["simulations"] = simulations
        if action == "configure":
            extension = edited["extensions"][int(entry["row"])]
            if entry["dialog"] is None or entry["walk"] is None:
                fail("%s: no dialog" % where)
            entry["walk"] = walk_of(where, entry["walk"], extension["id"], facts["maxCantRadians"],
                                    "/edits/steps/%d/walk" % index, FIXED["139"])
        result.append(entry)
    return result


def main():
    if len(sys.argv) != 4:
        fail("usage: gen_simulation_extensions_pins.py TRANSCRIPT OUTPUT COMMIT")
    transcript, output, commit = sys.argv[1:]
    facts, designs, steps = read(transcript)
    designs = finish_designs(designs)
    steps = finish_edits(facts, designs, steps)
    document = {
        "schema": "simulation-extensions",
        "schemaVersion": Num(str(SCHEMA_VERSION)),
        "generator": GENERATOR,
        "openrocket": {"commit": commit},
        "designs": designs,
        "edits": {"design": EDITED, "steps": steps},
        "toolFixes": [{"bug": Num(bug), "entries": entries} for bug, entries in sorted(FIXED.items()) if entries],
    }
    write_json(pathlib.Path(output), document, lambda path: path in EXPANDED)
    print("gen_simulation_extensions_pins.py: %d designs, %d simulations, %d steps" % (
        len(designs), sum(len(d["simulations"]) for d in designs), len(steps)), file=sys.stderr)


if __name__ == "__main__":
    main()
