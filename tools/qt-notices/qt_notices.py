#!/usr/bin/env python3
"""Writes and checks packaging/licenses/QT-THIRD-PARTY-NOTICES.txt: README.md beside this file says how.

The text names every part of other authors in the files of Qt which QtRocket's packages hold, with its copyright notices
and its licence. Which parts there are comes from Qt's own parts lists (its SBOM, sbom/<module>-<version>.spdx.json of an
installed Qt) and, as those leave some out, from the table UNLISTED below; the licence texts come from Qt's source, which
is also searched for parts that neither names. Nothing but Python's standard library (3.9 or newer).
"""

import argparse
import collections
import hashlib
import json
import os
import re
import sys
import textwrap
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[2]
NOTICES = REPOSITORY / "packaging" / "licenses" / "QT-THIRD-PARTY-NOTICES.txt"

# The modules of Qt whose files the packages hold: each has a parts list and a source archive of its own.
MODULES = ("qtbase", "qtsvg")

SYSTEMS = {"linux": "Linux", "macos": "macOS", "windows": "Windows"}

# The files of Qt in each package, by their names: what packaging/<system>/Package.cmake and its prove.cmake let in. The
# frameworks' binaries have no suffix, and a symbolic link beside a library is not a file of its own.
SHIPPED = {
    "linux": """
        libQt6Core.so.{v} libQt6DBus.so.{v} libQt6Gui.so.{v} libQt6OpenGL.so.{v} libQt6OpenGLWidgets.so.{v}
        libQt6Svg.so.{v} libQt6WaylandClient.so.{v} libQt6Widgets.so.{v} libQt6WlShellIntegration.so.{v}
        libQt6XcbQpa.so.{v}
        libbradient.so libcomposeplatforminputcontextplugin.so libdmabuf-server.so libdrm-egl-server.so
        libfullscreen-shell-v1.so libibusplatforminputcontextplugin.so libqgif.so libqico.so libqjpeg.so
        libqoffscreen.so libqsvgicon.so libqt-plugin-wayland-egl.so libqwayland.so libqxcb.so
        libqxcb-egl-integration.so libqxcb-glx-integration.so libqxdgdesktopportal.so libshm-emulation-server.so
        libvulkan-server.so libwl-shell-plugin.so libxdg-shell.so
        """,
    "macos": """
        QtCore QtDBus QtGui QtOpenGL QtOpenGLWidgets QtSvg QtWidgets
        libqcocoa.dylib libqgif.dylib libqico.dylib libqjpeg.dylib libqmacstyle.dylib libqsvg.dylib libqsvgicon.dylib
        """,
    "windows": """
        Qt6Core.dll Qt6Gui.dll Qt6OpenGL.dll Qt6OpenGLWidgets.dll Qt6Svg.dll Qt6Widgets.dll
        qgif.dll qico.dll qjpeg.dll qmodernwindowsstyle.dll qoffscreen.dll qsvgicon.dll qwindows.dll
        """,
}

# Parts which Qt's lists reach from the shipped files, but which no shipped file holds.
NOT_IN_THE_LIBRARIES = {
    "extra-cmake-modules": "CMake files of Qt's build",
    "kwin": "a CMake file of Qt's build",
}

# Parts which files of Qt hold and its lists do not name: Qt's build compiles them in without saying so. The key is the
# entry of a qt_attribution.json that nothing refers to, or, where Qt has none, the file that tells the licence, and then
# the part is described here. Then the system and the packages of the lists that hold it.
PROTOCOLS = "qtbase/src/3rdparty/wayland/protocols"
UNLISTED = {
    f"{PROTOCOLS}/appmenu/qt_attribution.json#0": ("linux", {"WaylandClient"}, None),
    f"{PROTOCOLS}/color-management/qt_attribution.json#0": ("linux", {"WaylandClient"}, None),
    f"{PROTOCOLS}/pointer-warp/qt_attribution.json#0": ("linux", {"WaylandClient"}, None),
    f"{PROTOCOLS}/xdg-system-bell/qt_attribution.json#0": ("linux", {"WaylandClient"}, None),
    f"{PROTOCOLS}/xdg-toplevel-icon/qt_attribution.json#0": ("linux", {"QWaylandXdgShellIntegrationPlugin"}, None),
    f"{PROTOCOLS}/cursor-shape/cursor-shape-v1.xml": ("linux", {"WaylandClient"}, {
        "id": "wayland-cursor-shape-protocol",
        "name": "Wayland Cursor Shape Protocol",
        "source": "https://gitlab.freedesktop.org/wayland/wayland-protocols",
        "license": "MIT License",
        "license id": "MIT",
        "copyright": ["Copyright 2018 The Chromium Authors", "Copyright 2023 Simon Ser"],
    }),
    f"{PROTOCOLS}/xdg-toplevel-drag/xdg-toplevel-drag-v1.xml": ("linux", {"WaylandClient"}, {
        "id": "wayland-xdg-toplevel-drag-protocol",
        "name": "Wayland xdg-toplevel-drag Protocol",
        "source": "https://gitlab.freedesktop.org/wayland/wayland-protocols",
        "license": "MIT License",
        "license id": "MIT",
        "copyright": ["Copyright 2023 David Redondo"],
    }),
    # Qt made code of its own from these interface descriptions, and Gui holds the one of the tray icons as a text. What the
    # REUSE.toml beside them gives as their licence it calls not certain. Named to be on the safe side, IBus' as well.
    "qtbase/src/3rdparty/dbus-ifaces/REUSE.toml": ("linux", {"Gui"}, {
        "id": "dbus-ifaces",
        "name": "D-Bus interfaces of KDE's desktop: tray icons, notifications, menus",
        "source": "https://github.com/KDE/plasma-workspace, https://github.com/KDE/liquidshell",
        "license": "BSD 3-clause \"New\" or \"Revised\" License",
        "license id": "BSD-3-Clause",
        "copyright": ["Copyright \u00a9 2011-2018 The KDE community"],
    }),
    "qtbase/src/plugins/platforminputcontexts/ibus/interfaces/REUSE.toml": (
        "linux", {"QIbusPlatformInputContextPlugin"}, {
            "id": "ibus-interfaces",
            "name": "D-Bus interfaces of the input method IBus",
            "source": "",
            "license": "BSD 3-clause \"New\" or \"Revised\" License",
            "license id": "BSD-3-Clause",
            "copyright": ["Copyright \u00a9 2011-2018 The KDE community"],
        }),
}

# Parts in Qt's source which no shipped file holds and Qt's lists do not reach from one. By their ids:
ELSEWHERE_IN_QT = {
    "android-gradle-wrapper": "Android",
    "android-native-style": "Android",
    "catch2": "Qt Test",
    "cmake-runcmake-test-modules": "tests of Qt's build",
    "cycle": "Qt Test",
    "dejayvu": "WebAssembly",
    "libpsl": "Qt Network",
    "linuxperf": "Qt Test",
    "pixman": "Qt Gui on 32-bit ARM (src/gui/CMakeLists.txt)",
    "presentation-time.xml": "the Wayland compositor",
    "psl-data": "Qt Network",
    "sqlite": "Qt Sql",
    "valgrind": "Qt Test",
    "wayland-eglstream-controller": "the Wayland compositor",
    "wayland-linux-dmabuf-unstable-v1": "the Wayland compositor",
    "wayland-linux-dmabuf-v1": "the Wayland compositor",
    "wayland-scaler-protocol": "the Wayland compositor",
}
# and by their directories, where they have no qt_attribution.json:
ELSEWHERE_DIRECTORIES = {
    f"{PROTOCOLS}/idle-inhibit": "no CMakeLists.txt of qtbase names it",
}

# Parts in one system's ready-made Qt of qt.io which are not in the Qt that QtRocket's package for the system holds.
# The text leaves the system out for them, and the check takes a Qt with them and one without. With --package, where the Qt
# given is the one that ships, it refuses one with them.
NOT_IN_OUR_BUILD = {
    ("windows", "vulkan-xml-spec"): "packaging/windows/build-qt.ps1 builds Qt without it, as GitHub's machine has no Vulkan",
}

# Where a part leaves the choice between licences: the one QtRocket takes.
CHOSEN = {
    "FTL OR GPL-2.0-only": "QtRocket uses it under the FreeType Project License (FTL).",
    "AFL-2.1 OR GPL-2.0-or-later": "QtRocket uses it under the GNU General Public License.",
}

WIDTH = 100
RULE = "-" * WIDTH
END = "End of the third-party notices of Qt. SHA-256 of all the lines above: "


class Refused(Exception):
    """What the user is told, and the end of the run with the exit code 1."""


# ---- Qt's parts lists --------------------------------------------------------------------------------------------------


class PartsList:
    """The parts lists of one installed Qt, of all MODULES, joined."""

    def __init__(self, qt):
        self.qt = Path(qt)
        self.packages = {}  # (module, SPDX id) -> the package
        self.files = {}  # (module, SPDX id) -> the file's name
        self.edges = collections.defaultdict(set)
        versions = set()
        for module in MODULES:
            versions.add(self._read(module))
        if len(versions) != 1:
            raise Refused(f"{self.qt}: the parts lists are of different versions of Qt: {', '.join(sorted(versions))}")
        self.version = versions.pop()

    def _read(self, module):
        lists = [f for f in sorted((self.qt / "sbom").glob(f"{module}-*.spdx.json")) if ".source." not in f.name]
        if not lists:
            raise Refused(
                f"{self.qt}: Qt's parts list is missing (sbom/{module}-<version>.spdx.json). Without it nobody knows "
                "what this Qt holds, so nothing can be released with it. Qt writes it when it is configured with -sbom "
                "and -sbom-json-required, and it is in the ready-made Qt of qt.io."
            )
        if len(lists) > 1:
            raise Refused(f"{self.qt}: more than one parts list of {module}: {', '.join(f.name for f in lists)}")
        with open(lists[0], encoding="utf-8") as file:
            document = json.load(file)
        # A module's list names the packages of another list by "<reference>:<SPDX id>".
        others = {}
        for reference in document.get("externalDocumentRefs", []):
            name = reference["spdxDocument"].rsplit("/", 1)[1]
            others[reference["externalDocumentId"]] = name.split("-", 1)[0]

        def key(spdx_id):
            if ":" in spdx_id:
                reference, inner = spdx_id.split(":", 1)
                return others.get(reference, reference), inner
            return module, spdx_id

        for package in document["packages"]:
            self.packages[key(package["SPDXID"])] = package
        for file in document.get("files", []):
            self.files[key(file["SPDXID"])] = file["fileName"]
        for relationship in document["relationships"]:
            if relationship["relationshipType"] in ("DEPENDS_ON", "CONTAINS"):
                self.edges[key(relationship["spdxElementId"])].add(key(relationship["relatedSpdxElement"]))
        return lists[0].name[len(module) + 1 : -len(".spdx.json")]

    def holders_of(self, names):
        """The packages that hold the files of these names, each with the names."""
        holders = collections.defaultdict(set)
        found = set()
        for package, targets in self.edges.items():
            if package not in self.packages:
                continue
            for target in targets:
                name = os.path.basename(self.files.get(target, ""))
                if name in names:
                    holders[package].add(name)
                    found.add(name)
        if found != names:
            raise Refused(f"{self.qt}: Qt's parts lists do not name {', '.join(sorted(names - found))}")
        return holders

    def parts_in(self, names):
        """The parts of other authors in the files of these names: {part's key: (package, the holders' names)}."""
        holders = self.holders_of(names)
        parts = {}
        for holder in holders:
            # A shared library of Qt that another one uses holds its parts itself, so the walk stops there.
            seen, waiting = {holder}, [holder]
            while waiting:
                for target in self.edges[waiting.pop()]:
                    if target in seen or target not in self.packages or target in holders:
                        continue
                    seen.add(target)
                    waiting.append(target)
            for reached in seen:
                package = self.packages[reached]
                part = part_of(package)
                if part is None:
                    continue
                known = parts.setdefault(part["key"], (part, set()))
                if known[0] != part:
                    raise Refused(f"{self.qt}: two different entries of {part['id']} in Qt's parts lists")
                known[1].add(self.packages[holder]["name"])
        return parts


def part_of(package):
    """A package of the parts lists as a part of another author, or None for a package of Qt's own or the system's.

    Qt makes such a package from an entry of a qt_attribution.json file in its source, which the comment names.
    """
    comment = package.get("comment", "")
    where = re.search(r"Information extracted from:\n\s*/src_dir/([^/\n]+)/(\S+)\n", comment)
    index = re.search(r"\n    Entry index: (\d+)\n", comment)
    if not where or not index:
        return None

    def field(name):
        found = re.search(rf"\n    {name}: (.*)\n", comment)
        return found[1].strip() if found else ""

    def known(value):
        return "" if value in (None, "", "unknown", "NOASSERTION", "NONE") else value

    lines = [line.strip() for line in known(package.get("copyrightText")).split("\n")]
    return {
        "key": f"{where[1]}/{where[2]}#{index[1]}",
        "id": field("Id"),
        "name": " ".join(field("Name").split()),
        "version": known(package.get("versionInfo")),
        "source": known(package.get("downloadLocation")),
        "license": field("License"),
        "license id": package["licenseConcluded"],
        "copyright": [line for line in lines if line],
    }


def shipped_files(system, version):
    return {name.format(v=version) for name in SHIPPED[system].split()}


def parts_of_package(parts_list, system):
    """The parts in the files of Qt of a system's package: {key: (part, holders)}, those no file holds left out."""
    parts = parts_list.parts_in(shipped_files(system, parts_list.version))
    return {key: value for key, value in parts.items() if value[0]["id"] not in NOT_IN_THE_LIBRARIES}


# ---- Qt's source -------------------------------------------------------------------------------------------------------


def read_source(sources, name):
    """The text of a file of Qt's source, "<module>/<path>"."""
    module, path = name.split("/", 1)
    file = sources[module] / path
    if not file.is_file():
        raise Refused(f"{file} is missing")
    return file.read_bytes().decode("utf-8")


def attribution_entries(sources, name):
    """The entries of a qt_attribution.json."""
    entries = json.loads(read_source(sources, name), strict=False)  # Qt's own files hold line breaks inside texts
    return entries if isinstance(entries, list) else [entries]


def unlisted_part(sources, key):
    """A part of UNLISTED, as part_of() gives those of Qt's lists."""
    described = UNLISTED[key][2]
    if described is None:
        name, index = key.rsplit("#", 1)
        entry = attribution_entries(sources, name)[int(index)]
        told = entry.get("Copyright", "")
        told = told if isinstance(told, str) else "\n".join(told)
        if not told:
            raise Refused(f"{key} has no \"Copyright\": describe the part in the table UNLISTED")
        return {
            "key": key,
            "id": entry["Id"],
            "name": " ".join(entry["Name"].split()),
            "version": entry.get("Version", ""),
            "source": entry.get("DownloadLocation") or entry.get("Homepage", ""),
            "license": entry["License"],
            "license id": entry["LicenseId"],
            "copyright": [line.strip() for line in told.split("\n") if line.strip()],
        }
    told = re.findall(r"Copyright .*?(?=\"|$)", read_source(sources, key), re.MULTILINE)
    if [line.strip() for line in told if re.search(r"\d", line)] != described["copyright"]:
        raise Refused(f"{key}: its copyrights are {told}, not those of the table UNLISTED")
    return {"key": key, "version": "", **described}


def foreign_files(qt, module, version):
    """The files of a module's libraries and plugins that are not under Qt's own licence nor by The Qt Company alone.

    They are in Qt's list of its source, sbom/<module>-<version>.source.spdx of an installed Qt, with each file's licence
    and copyrights. Files of Qt's build are no part of a library.
    """
    file = Path(qt) / "sbom" / f"{module}-{version}.source.spdx"
    if not file.is_file():
        raise Refused(f"{file} is missing: Qt's list of its source, which the ready-made Qt of qt.io has")
    for block in file.read_text(encoding="utf-8").split("\nFileName: ./")[1:]:
        name = block.split("\n", 1)[0]
        found = re.search(r"\nFileCopyrightText: (?:<text>(.*?)</text>|(.*))", block, re.DOTALL)
        holders = (found[1] or found[2] or "").split("\n") if found else []
        if (
            name.startswith("src/")
            and not name.endswith((".cmake", "CMakeLists.txt", ".patch"))
            and "\nLicenseInfoInFile: LicenseRef-Qt-Commercial\n" not in block
            and any(line.strip() not in ("", "None", "NONE") and "The Qt Company" not in line for line in holders)
        ):
            yield f"{module}/{name}"


GENERATE = "qt6_generate_wayland_protocol_client_sources"  # Qt's CMake function


def overlooked(parts, parts_lists, sources):
    """The parts in Qt's source that are neither in the text nor in the tables of those no shipped file holds."""
    found = []
    seen = set()
    directories, files = set(), set()  # what the entries of the attribution files are about
    for module, root in sources.items():
        for file in sorted(root.rglob("qt_attribution.json")):
            name = f"{module}/{file.relative_to(root).as_posix()}"
            if name.split("/")[1] in ("tests", "examples"):
                continue
            for index, entry in enumerate(attribution_entries(sources, name)):
                seen.add(entry["Id"])
                if f"{name}#{index}" in parts:
                    if entry["Id"] in ELSEWHERE_IN_QT:
                        found.append(f"{entry['Id']} is in a shipped file, against the table ELSEWHERE_IN_QT")
                elif entry["Id"] not in ELSEWHERE_IN_QT and entry["Id"] not in NOT_IN_THE_LIBRARIES:
                    found.append(f"{entry['Name']} ({name}#{index}), of which Qt says: {entry.get('QtUsage', '')}")
                directory = os.path.normpath(os.path.join(os.path.dirname(name), entry.get("Path", "")))
                named = entry.get("Files", [])
                if "/3rdparty/" in name or not named:
                    directories.add(directory)
                for one in named.split() if isinstance(named, str) else named:
                    files.add(os.path.normpath(os.path.join(directory, one)))
    found += [f"{one}: in a table of this script, but not in Qt's source" for one in
              sorted((ELSEWHERE_IN_QT.keys() | NOT_IN_THE_LIBRARIES.keys()) - seen)]

    directories |= ELSEWHERE_DIRECTORIES.keys() | {os.path.dirname(key) for key in UNLISTED}
    for module in MODULES:
        for name in foreign_files(parts_lists["linux"].qt, module, parts_lists["linux"].version):
            if name not in files and not any(name.startswith(f"{directory}/") for directory in directories):
                found.append(f"{name}, a file of others that no qt_attribution.json names")

    # What Qt's Wayland libraries and plugins are generated from. Those in extensions/ are Qt's own.
    holders = {parts_lists["linux"].packages[holder]["name"]
               for holder in parts_lists["linux"].holders_of(shipped_files("linux", parts_lists["linux"].version))}
    calls = 0
    for file in sorted((sources["qtbase"] / "src" / "plugins" / "platforms" / "wayland").rglob("CMakeLists.txt")):
        text = file.read_text(encoding="utf-8")
        for target, body in re.findall(rf"^{GENERATE}\((\w+)(.*?)\)", text, re.MULTILINE | re.DOTALL):
            calls += 1
            for protocol in re.findall(r"/3rdparty/wayland/protocols/(\S+)/\S+\.xml", body):
                known = [where for key, (_, where) in parts.items() if key.startswith(f"{PROTOCOLS}/{protocol}/")]
                if target in holders and not any(target in where.get("linux", ()) for where in known):
                    found.append(f"the Wayland protocol {protocol}, which Qt compiles into {target}")
    if not calls:
        found.append(f"no call of {GENERATE}() in Qt's source: does it have another name?")
    return found


# ---- The text ----------------------------------------------------------------------------------------------------------


def wrapped(text, first, rest=None):
    """Lines of at most WIDTH characters, broken at spaces."""
    rest = " " * len(first) if rest is None else rest
    lines, line = [], first
    for word in text.split():
        if len(line.rstrip()) > len(first if not lines else rest) and len(line) + len(word) > WIDTH:
            lines.append(line.rstrip())
            line = rest
        line += word + " "
    return lines + [line.rstrip()]


def places(holders):
    """{system: names of Qt's modules and plugins} as a line: the systems with the same names together."""
    groups = collections.OrderedDict()
    for system in SYSTEMS:
        if system in holders:
            groups.setdefault(", ".join(sorted(holders[system])), []).append(SYSTEMS[system])
    return "; ".join(f"{', '.join(systems)}: {names}" for names, systems in groups.items())


def places_read(line):
    """The reverse of places()."""
    holders = {}
    names_of = {name: system for system, name in SYSTEMS.items()}
    for group in line.split("; "):
        systems, names = group.split(": ", 1)
        for system in systems.split(", "):
            holders[names_of[system]] = set(names.split(", "))
    return holders


def license_texts(sources, part):
    """The licence files of a part in Qt's source, or the text of the licence itself where the part names no file."""
    module = part["key"].split("/", 1)[0]
    name, _, index = part["key"].partition("#")
    if name.endswith(".xml"):  # a protocol, whose element <copyright> holds the whole notice
        notice = re.search(r"<copyright>\n(.*?)\n *</copyright>", read_source(sources, name), re.DOTALL)
        if not notice:
            raise Refused(f"{name} has no <copyright>")
        files = {name: textwrap.dedent(notice[1])}
    else:
        named = []
        if index:
            entry = attribution_entries(sources, name)[int(index)]
            if entry["Id"] != part["id"]:
                raise Refused(f"{name}: the entry {index} is {entry['Id']}, not {part['id']}")
            named = entry.get("LicenseFiles") or ([entry["LicenseFile"]] if entry.get("LicenseFile") else [])
        paths = [os.path.normpath(os.path.join(os.path.dirname(name), file)).replace(os.sep, "/") for file in named]
        if not paths:
            ids = [word for word in re.split(r"[\s()]+", part["license id"]) if word not in ("", "AND", "OR", "WITH")]
            paths = [f"{module}/LICENSES/{license_id}.txt" for license_id in ids]
        files = {path: read_source(sources, path) for path in paths}
    texts = []
    for file, text in files.items():
        shown = f"{sources[module].name}/{file.split('/', 1)[1]}"
        texts.append((shown, text.replace("\r\n", "\n").replace("\f", "").strip("\n").rstrip()))
    return texts


def notices(parts_lists, sources):
    """The whole text."""
    version = parts_lists["linux"].version
    parts = {}  # key -> (part, {system: holders})
    for system in SYSTEMS:
        for key, (part, holders) in parts_of_package(parts_lists[system], system).items():
            if (system, part["id"]) in NOT_IN_OUR_BUILD:
                continue
            known = parts.setdefault(key, (part, {}))
            if known[0] != part:
                raise Refused(f"{part['id']}: Qt's parts lists of two systems describe it differently")
            known[1][system] = holders
    for key, (system, holders, _) in UNLISTED.items():
        if key in parts:
            raise Refused(f"{key}: Qt's parts lists name it now: take it out of the table UNLISTED")
        parts[key] = (unlisted_part(sources, key), {system: holders})
    missing = overlooked(parts, parts_lists, sources)
    if missing:
        raise Refused(
            "Qt's source has parts that the text would not name. Does a file of Qt in the packages hold them? Then they "
            "go into the table UNLISTED, otherwise into ELSEWHERE_IN_QT or ELSEWHERE_DIRECTORIES:\n" + "\n".join(missing)
        )
    ordered = sorted(parts.values(), key=lambda value: (value[0]["name"].lower(), value[0]["key"]))

    title = f"Third-party notices of Qt {version}"
    out = [title, "=" * len(title), ""]
    out += wrapped(
        f"QtRocket's packages hold shared libraries of Qt {version} (https://www.qt.io), built from its unmodified "
        "source: Copyright (C) The Qt Company Ltd. and other contributors. QtRocket uses them under the GNU Lesser "
        "General Public License version 3 (LGPL-3.0.txt). These libraries hold code and data of other authors. This "
        "text names every such part of the files of Qt that are in QtRocket's packages, with its copyright notices and "
        "its licence.",
        "",
    )
    out += [""]
    out += wrapped(
        "It is made by tools/qt-notices of QtRocket's source from Qt's own lists of its parts, to which it adds what they "
        "leave out, and from Qt's source. The "
        f"files of Qt in the packages, which it covers ({', '.join(MODULES)}):",
        "",
    )
    for system, name in SYSTEMS.items():
        out += [""] + wrapped(", ".join(sorted(shipped_files(system, version), key=str.lower)), f"  {name}: ", "    ")
    out += [""]
    out += wrapped(
        f"The {len(ordered)} parts follow in the order of their names; after them, the licence texts. \"In\" names Qt's "
        "libraries and plugins that hold a part, by Qt's own names (Core is libQt6Core.so, QtCore or Qt6Core.dll).",
        "",
    )
    out += ["", "", "THE PARTS", "=" * WIDTH]

    texts = collections.OrderedDict()  # text -> [number, the files it is from]
    for number, (part, holders) in enumerate(ordered, 1):
        used = []
        for file, text in license_texts(sources, part):
            entry = texts.setdefault(text, [len(texts) + 1, []])
            if file not in entry[1]:
                entry[1].append(file)
            used.append(str(entry[0]))
        out += [""] + wrapped(part["name"], f"{number}. ")
        out += [f"    Id:        {part['id']}"]
        if part["version"]:
            out += [f"    Version:   {part['version']}"]
        out += [f"    In:        {places(holders)}"]
        if part["source"]:
            out += [f"    Source:    {part['source']}"]
        out += [f"    Licence:   {part['license']}", f"    SPDX id:   {part['license id']}"]
        if part["license id"] in CHOSEN:
            out += [f"               {CHOSEN[part['license id']]}"]
        out += [f"    Text:      {', '.join(used)}"]
        out += [f"    Listed in: {part['key']}"]
        if part["copyright"]:
            out += ["    Copyright:"] + [f"        {line}" for line in part["copyright"]]
        out += [RULE]
    out += ["", "", "THE LICENCE TEXTS", "=" * WIDTH]
    for text, (number, files) in texts.items():
        out += ["", f"Text {number}"] + [f"(from {file})" for file in files] + ["", text, "", RULE]
    body = "\n".join(out) + "\n\n"
    return body + END + hashlib.sha256(body.encode("utf-8")).hexdigest() + "\n"


def parts_read(text):
    """The parts of the text: {key: (part, {system: holders})}."""
    _, _, rest = text.partition("\nTHE PARTS\n")
    rest, _, _ = rest.partition("\nTHE LICENCE TEXTS\n")
    parts = {}
    for block in rest.split(f"\n{RULE}\n"):
        lines = block.strip("\n").split("\n")
        while lines and re.fullmatch(r"=*", lines[0]):
            lines.pop(0)
        if not lines:
            continue
        name, fields, copyright_lines = [], {}, []
        for line in lines:
            field = re.match(r"^    (Id|Version|In|Source|Licence|SPDX id|Text|Listed in): +(.*)$", line)
            if field:
                fields[field[1]] = field[2]
            elif line.startswith("        ") and "Copyright" in fields:
                copyright_lines.append(line.strip())
            elif line == "    Copyright:":
                fields["Copyright"] = ""
            elif not fields:
                name.append(re.sub(r"^\d+\. ", "", line).strip())
        part = {
            "key": fields["Listed in"],
            "id": fields["Id"],
            "name": " ".join(name),
            "version": fields.get("Version", ""),
            "source": fields.get("Source", ""),
            "license": fields["Licence"],
            "license id": fields["SPDX id"],
            "copyright": copyright_lines,
        }
        parts[part["key"]] = (part, places_read(fields["In"]))
    return parts


# ---- The check ---------------------------------------------------------------------------------------------------------


def differences_with(text, parts_list, system, ships):
    """What of an installed Qt the text does not say, or says otherwise. ships: the packages hold this very Qt."""
    version = re.match(r"Third-party notices of Qt (\S+)\n", text)
    if not version or version[1] != parts_list.version:
        return [f"the notices are of Qt {version[1] if version else '?'}, this Qt is {parts_list.version}"]
    everywhere = parts_read(text)
    told = {key: value for key, value in everywhere.items() if system in value[1]}
    held = parts_of_package(parts_list, system)
    found = []
    for key, (where, holders, _) in UNLISTED.items():
        if where != system:
            continue
        if key in held:
            found.append(f"{key}: Qt's parts lists name it now: take it out of the table UNLISTED")
        elif key not in told or told[key][1][system] != holders:
            found.append(
                f"not in the notices for {SYSTEMS[system]}, or in another place: {key}, in {', '.join(sorted(holders))}"
            )
        told.pop(key, None)
        held.pop(key, None)
    for key in sorted(held.keys() | told.keys()):
        part = (held.get(key) or told.get(key))[0]
        name = f"{part['name']} ({key})"
        if key not in told:
            if (system, part["id"]) in NOT_IN_OUR_BUILD and key in everywhere and not ships:
                print(f"note: {name}: in this Qt; {NOT_IN_OUR_BUILD[system, part['id']]}")
                continue
            found.append(f"not in the notices for {SYSTEMS[system]}: {name}")
        elif key not in held:
            found.append(f"in the notices for {SYSTEMS[system]}, but not in this Qt: {name}")
        else:
            for field, value in held[key][0].items():
                in_the_text = told[key][0][field]
                if value != in_the_text:
                    found.append(f"{name}: another {field}: {value!r} in this Qt, {in_the_text!r} in the notices")
            if held[key][1] != told[key][1][system]:
                found.append(
                    f"{name}: in {', '.join(sorted(held[key][1]))} of this Qt, in the notices in "
                    f"{', '.join(sorted(told[key][1][system]))}"
                )
    return found


def digest_difference(text):
    body, end, digest = text.rpartition(END)
    if not end or digest != hashlib.sha256(body.encode("utf-8")).hexdigest() + "\n":
        return ["the notices were changed since tools/qt-notices wrote them (the SHA-256 in their last line)"]
    return []


def package_differences(directory, system, version):
    """The files of Qt in an unpacked package that the notices do not cover, and those covered that are not there.

    The other libraries of the AppImage (ICU and packaging/linux/bundled-libraries.txt) have a number after ".so"; the
    packages for macOS and Windows hold no library but Qt's.
    """
    looks_like_qt = {
        "linux": re.compile(r"^(libQt6.*\.so[.\d]*|lib.*\.so)$"),
        "macos": re.compile(r"^(Qt(?!Rocket)[A-Z]\w*|lib.*\.dylib)$"),
        "windows": re.compile(r"^.*\.dll$", re.IGNORECASE),
    }[system]
    files = set()
    for root, _, names in os.walk(directory):
        for name in names:
            if looks_like_qt.match(name) and not os.path.islink(os.path.join(root, name)):
                files.add(name)
    if not files:
        return [f"{directory}: no file of Qt there"]
    covered = shipped_files(system, version)
    # On Linux a package holds a library under its short name (libQt6Core.so.6), a link in an installed Qt.
    if system == "linux":
        files = {re.sub(r"^(libQt6\w+\.so)(\.\d+)*$", rf"\1.{version}", name) for name in files}
    found = [f"in the package, but not covered by the notices: {name}" for name in sorted(files - covered)]
    return found + [f"covered by the notices, but not in the package: {name}" for name in sorted(covered - files)]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--check", action="store_true", help="compare the text with the given Qt, write nothing")
    parser.add_argument(
        "--qt",
        action="append",
        required=True,
        metavar="SYSTEM=DIRECTORY",
        help="an installed Qt (the directory with sbom/) for linux, macos or windows; for each of the three to write",
    )
    parser.add_argument(
        "--sources",
        metavar="DIRECTORY",
        help="holds Qt's unpacked source archives, <module>-everywhere-src-<version>; needed to write. With --check and "
        "the three Qt's, the whole text is made again and compared, byte for byte",
    )
    parser.add_argument("--package", metavar="DIRECTORY", help="with --check: an unpacked package of the system given")
    parser.add_argument("--notices", type=Path, default=NOTICES, metavar="FILE", help="the text (default: %(default)s)")
    options = parser.parse_args()

    installed = {}
    for value in options.qt:
        system, _, directory = value.partition("=")
        if system not in SYSTEMS or not directory:
            parser.error(f"--qt {value}: it is linux=, macos= or windows=, and the directory of an installed Qt")
        installed[system] = directory
    complete = set(installed) == set(SYSTEMS)
    if not options.check and not (complete and options.sources):
        parser.error("to write the text it takes the Qt of all three systems and --sources")
    if options.package and not (options.check and len(installed) == 1):
        parser.error("--package goes with --check and one --qt")

    parts_lists = {system: PartsList(directory) for system, directory in installed.items()}

    def written_anew():
        versions = {parts_list.version for parts_list in parts_lists.values()}
        if len(versions) != 1:
            raise Refused(f"the three systems have different versions of Qt: {', '.join(sorted(versions))}")
        version = next(iter(versions))
        sources = {module: Path(options.sources) / f"{module}-everywhere-src-{version}" for module in MODULES}
        for source in sources.values():
            if not source.is_dir():
                raise Refused(f"{source} is missing")
        return notices(parts_lists, sources)

    if not options.check:
        text = written_anew()
        options.notices.write_bytes(text.encode("utf-8"))
        print(f"{options.notices}: {len(parts_read(text))} parts, {len(text.encode('utf-8'))} bytes")
        return

    try:
        text = options.notices.read_bytes().decode("utf-8")
    except OSError as error:
        raise Refused(f"{options.notices}: {error.strerror}") from error
    found = digest_difference(text)
    for system, parts_list in parts_lists.items():
        found += [f"{SYSTEMS[system]}: {line}" for line in differences_with(text, parts_list, system, options.package)]
        if options.package:
            found += package_differences(options.package, system, parts_list.version)
    if complete and options.sources and text != written_anew():
        found.append("the text differs from what the script writes from these Qt's and this source")
    if found:
        raise Refused(
            "\n".join(found) + f"\n{options.notices} does not fit this Qt: write it again (tools/qt-notices/README.md)"
        )
    for system, parts_list in parts_lists.items():
        count = sum(system in value[1] for value in parts_read(text).values())
        print(f"{SYSTEMS[system]}: the notices fit Qt {parts_list.version}, {count} parts of other authors in its files")


if __name__ == "__main__":
    # The names and texts hold letters that a Windows console may not have.
    sys.stdout.reconfigure(encoding="utf-8", errors="backslashreplace")
    sys.stderr.reconfigure(encoding="utf-8", errors="backslashreplace")
    try:
        main()
    except Refused as refusal:
        print(f"qt_notices.py: {refusal}", file=sys.stderr)
        sys.exit(1)
