#!/usr/bin/env python3
"""Makes tests/core/print/FinMarkingGuidePins.h from the probe fin-marking-guide's transcript (expected.txt beside
this script): the drawing calls of eight designs' guides (four designs' as OpenRocket draws them, four designs' where
QtRocket's fixes of OpenRocket bugs 192, 193 and 209 change what a guide holds) and the table of every example's
guides, places and heights.

usage: gen_pins.py [--check]

Without --check it writes the header; with --check it compares the header it would write with the committed one and
exits with status 1 when they differ. The header is written as clang-format leaves it (a table row longer than 100
columns breaks before its last field), so that the check holds after the formatting hook.
"""
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[3]
TRANSCRIPT = HERE / "expected.txt"
HEADER = REPO / "tests/core/print/FinMarkingGuidePins.h"
COLUMNS = 100

# The guides whose calls the tests compare: (design, JAVA for OpenRocket's guide or FIXED for the fixed one).
GUIDES = [
    ("A simple model rocket", "JAVA"),
    ("Simulation extensions", "FIXED"),
    ("Three stage low power rocket", "JAVA"),
    ("edge-fins", "JAVA"),
    ("fmg-three-tubes", "JAVA"),
    ("Parallel booster staging", "FIXED"),
    ("Pods--airframes and winglets", "FIXED"),
    ("fmg-attachments", "FIXED"),
]

HEAD = '''#pragma once

// The fin marking guide as OpenRocket draws it (commit 5f164fd0e), in the notation of
// PrintItemTranscript.h. Generated from the transcript of the probe fin-marking-guide
// (tools/openrocket-print/probes/fin-marking-guide: FinMarkingGuideProbe, on the print-templates
// scout's RecordingGraphics; its gen_pins.py writes this file, run.sh checks both): the drawing
// calls of OpenRocket's own FinMarkingGuide of the designs (loaded without component presets and
// settled, as the tests load them; settling changes none of the guides, and the examples' calls
// equal the scout's transcript), and the calls of the family print-templates' FixedFinMarkingGuide
// (FinMarkingGuide.java edited by tools/openrocket-print/print-templates/fixes.py, the switches of
// QtRocket's fixes of OpenRocket bugs 192, 193 and 209 on; its drawing code is Java's but for the
// cross of bug 209): the "Fixed" tables, for the designs where the fixes change what a guide holds.
// Each table holds one guide's calls, from its outline to its last mark (the panel's white
// background, the first call, depends on the size, which bug 193 changes). The full drawing of
// every example at full precision is the print-templates golden family's.

#include <array>
#include <string_view>

namespace QtRocket::Test
{

'''

TABLE_HEAD = '''/// An example's fin marking guide in QtRocket: its height (OpenRocket bug 193; the width is
/// always 486), OpenRocket's height for the record (the expected difference of every example's
/// size), and its guides as FinMarkingGuideTests.cpp describes them (each tube's guide, where it
/// is drawn and the components it marks, or "not drawn" for a tube without fins; OpenRocket bug
/// 192), from the probe's FIXED guide (bugs 192, 193 and 209 fixed).
struct FinMarkingGuideExampleRow
{
    std::string_view example;
    int              height;
    int              openRocketHeight;
    std::string_view guides;
};

// NOLINTBEGIN(modernize-use-designated-initializers): the probe's values, row by row
inline constexpr auto kFinMarkingGuideExamples = std::to_array<FinMarkingGuideExampleRow>({
'''

TAIL = '''});
// NOLINTEND(modernize-use-designated-initializers)

}  // namespace QtRocket::Test
'''

OUTLINE = re.compile(r"draw w=1 cap=2 join=0 color=0,0,0 : M (-?\d+),(-?\d+) L (-?\d+),(-?\d+) "
                     r"L (-?\d+),(-?\d+) L (-?\d+),(-?\d+) Z$")


def parse(lines):
    """The transcript's designs: {design: {JAVA|FIXED: {size, tubes: [(name, marks)], calls}}}."""
    designs = {}
    current = None
    kind = None
    for line in lines:
        match = re.match(r"==== (.*?)(\.ork)? \(settle", line)
        if match:
            current = match.group(1)
            designs[current] = {}
            kind = None
            continue
        match = re.match(r"(JAVA|FIXED) size=(\d+)x(-?\d+)", line)
        if match:
            kind = match.group(1)
            designs[current][kind] = {"size": (int(match.group(2)), int(match.group(3))), "tubes": [],
                                      "calls": []}
            continue
        match = re.match(r'(JAVA|FIXED) tube "(.*)" r=\S+(.*)', line)
        if match:
            marks = [mark.strip() for mark in match.group(3).split(" | ") if mark.strip()]
            designs[current][match.group(1)]["tubes"].append((match.group(2), marks))
            continue
        if line.startswith("  ") and kind:
            designs[current][kind]["calls"].append(line[2:])
    return designs


def is_guide_outline(match):
    return match is not None and int(match.group(3)) - int(match.group(1)) == 216


def guides(calls):
    """A drawing's calls split into its guides' (the panel's background, the first call, left out)."""
    if not calls or not calls[0].startswith("fillRect"):
        sys.exit("error: a guide's drawing does not begin with the panel's background")
    out = []
    for call in calls[1:]:
        if is_guide_outline(OUTLINE.match(call)):
            out.append([])
        if not out:
            sys.exit("error: a call before the first guide's outline: " + call)
        out[-1].append(call)
    return out


def identifier(name):
    return "".join(word[:1].upper() + word[1:] for word in re.split(r"[^A-Za-z0-9]+", name) if word)


def arrays(designs):
    text = []
    for design, kind in GUIDES:
        for index, calls in enumerate(guides(designs[design][kind]["calls"])):
            text.append("/// %s, guide %d (%s).\n"
                        % (design, index + 1, "OpenRocket" if kind == "JAVA" else "bugs 192, 193 and 209 fixed"))
            text.append("inline constexpr auto k%s%sGuide%d = std::to_array<std::string_view>({\n"
                        % (identifier(design), "Fixed" if kind == "FIXED" else "", index + 1))
            for call in calls:
                if ')"' in call:
                    sys.exit("error: a call holds the raw string's end: " + call)
                text.append('    R"(%s)",\n' % call)
            text.append("});\n\n")
    return "".join(text)


def row(example, height, java_height, guides_text):
    """A table row as clang-format leaves it: on one line when it fits, else broken before the guides."""
    one_line = '    {"%s.ork", %d, %d, R"(%s)"},' % (example, height, java_height, guides_text)
    if len(one_line) <= COLUMNS:
        return one_line + "\n"
    return '    {"%s.ork", %d, %d,\n     R"(%s)"},\n' % (example, height, java_height, guides_text)


def table(designs):
    text = []
    for design, record in designs.items():
        if design.startswith("edge") or design.startswith("fmg"):
            continue
        fixed = record["FIXED"]
        outlines = [OUTLINE.match(call) for call in fixed["calls"]]
        places = [(int(m.group(1)), int(m.group(2)), int(m.group(6)) - int(m.group(2)))
                  for m in outlines if is_guide_outline(m)]
        rows = []
        drawn = 0
        for tube, marks in fixed["tubes"]:
            names = ", ".join(mark[2:] for mark in marks)
            if any(mark.startswith("F:") or mark.startswith("T:") for mark in marks):
                x, y, length = places[drawn]
                drawn += 1
                rows.append("%s at %d,%d length %d: %s" % (tube, x, y, length, names))
            else:
                rows.append("%s not drawn: %s" % (tube, names))
        if drawn != len(places):
            sys.exit("error: %s: %d drawn tubes, %d outlines" % (design, drawn, len(places)))
        text.append(row(design, fixed["size"][1], record["JAVA"]["size"][1], "; ".join(rows)))
    return "".join(text)


def main():
    if sys.argv[1:] not in ([], ["--check"]):
        sys.exit("usage: gen_pins.py [--check]")
    designs = parse(TRANSCRIPT.read_text(encoding="utf-8").split("\n"))
    header = HEAD + arrays(designs) + TABLE_HEAD + table(designs) + TAIL
    relative = HEADER.relative_to(REPO)
    if sys.argv[1:] == ["--check"]:
        if HEADER.is_file() and HEADER.read_text(encoding="utf-8") == header:
            print("same: %s" % relative, file=sys.stderr)
            return
        print("DIFFERENT: %s (run gen_pins.py without --check)" % relative, file=sys.stderr)
        sys.exit(1)
    HEADER.write_text(header, encoding="utf-8", newline="\n")
    print("wrote: %s" % relative, file=sys.stderr)


if __name__ == "__main__":
    main()
