#!/usr/bin/env python3
"""QtRocket's fixes of OpenRocket's template bugs 192-198 and 209, as edits of OpenRocket's own sources and as
branches of the family's driver (the family print-templates; README.md, "QtRocket's fixes").

The family pins what QtRocket prints: OpenRocket's templates, pages and fin marking guide, but where QtRocket fixes
one of OpenRocket's bugs 192-198 (plan section 15.4) and 209. A fix of a printable class is an exact edit of a copy of
OpenRocket's swing source at the goldens' commit (EDITS below: the text the edit replaces, which must occur exactly
once in the file at the time the edit is made, and its replacement), behind a switch, printgoldens.PrintFixes.on(
"<bug>"), so that the generator can make OpenRocket's output (every switch off), each fix alone and QtRocket's (every
switch on) in one run. The fixes of bugs 194 and 198 sit in what PrintController and the strategies do around the
printables (the family's TemplateLayoutDriver, which the generator runs for every page layout): their rules are
here too, their branches there. The edit is the rule.

Run as a script, it copies OpenRocket's PrintableNoseCone, PrintableCenteringRing and FinMarkingGuide into OUT_DIR as
FixedPrintableNoseCone, FixedPrintableCenteringRing and FixedFinMarkingGuide (in their own package,
info.openrocket.swing.gui.print, so that they compile against OpenRocket's classes beside the originals), applies the
edits, and writes OUT_DIR/fixes.txt: one line per fix, in FIXES' order, its id, where OpenRocket does it, what Java
does, what QtRocket does and the rule, separated by tabs.

usage: fixes.py OPENROCKET_DIR OUT_DIR
"""
import pathlib
import re
import sys

PRINT = "swing/src/main/java/info/openrocket/swing/gui/print"

# The copied sources: OpenRocket's file (relative to PRINT) and the copy's class name.
COPIES = [
    ("PrintableNoseCone.java", "FixedPrintableNoseCone"),
    ("PrintableCenteringRing.java", "FixedPrintableCenteringRing"),
    ("FinMarkingGuide.java", "FixedFinMarkingGuide"),
]

ON = 'printgoldens.PrintFixes.on("{}")'

# Each fix: its id (the bug number), where OpenRocket makes the bug, what Java does, what QtRocket does and the rule.
# The edits of the copies follow (EDITS: file, old text, new text); the fixes of bugs 194 and 198 have none, the driver
# (TemplateLayoutDriver.java) makes them in branches that name them.
FIXES = [
    {
        "id": "192",
        "source": "FinMarkingGuide.java:116-154 (init)",
        "java": "Each fin set, tube fin set, launch lug and rail button goes on the guide of the last body tube met "
                "in the rocket's pre-order, not on its own: in 'Parallel booster staging' the booster tube's guide "
                "carries the sustainer's fins and rail button and the sustainer has none; in 'Pods--airframes and "
                "winglets' the vertical stabilizer is on 'Pod body'.",
        "qtrocket": "Each goes on the guide of its nearest ancestor body tube; one with no body tube above it (fins "
                    "on a nose cone or a transition) gets no guide.",
        "rule": "The guides are the body tubes that carry such a component, in the tubes' pre-order; each lists "
                "them in pre-order (FixedFinMarkingGuide.fixedInit()).",
    },
    {
        "id": "193",
        "source": "FinMarkingGuide.java:474-479 (paintFinMarkingGuide) and :137-156 (init)",
        "java": "The next row of guides starts below the row's second guide (y += its circumference + 18), so a "
                "taller first guide is overlapped and every row overlaps the 'Front' tabs above it; the size counts "
                "(int) toPoints(R * 2 pi) + 18 per row, without the paper allowance, the rounding up and the tab, "
                "and counts tubes without fins.",
        "qtrocket": "A row is as tall as its tallest guide with its 20-point 'Front' tab, the next row 18 points "
                    "below it; the height is the last row's bottom plus 18, or 0 when no guide is drawn. A tiled "
                    "guide gets no pages for a last row of tiles below its last tab.",
        "rule": "Per drawn guide (a tube whose list has a fin set or tube fin set): rowHeight = max(rowHeight, "
                "length + 20), length = (int) ceil(toPoints((R + 0.1 mm) * 2 pi)); every second guide y += "
                "rowHeight + 18 and rowHeight = 0; height = 0 without a drawn guide, else y after an even count, "
                "else y + rowHeight + 18 (y starting at 18). Tiled: no crop whose y is above height - 18 "
                "(TemplateLayoutDriver.renderFinMarkingGuide()).",
    },
    {
        "id": "194",
        "source": "FinMarkingGuideStrategy.java:66-82 and :107-114 (render, printOnOnePage)",
        "java": "A rocket without fins (or whose body tubes carry only launch lugs or rail buttons) gets a blank "
                "page for its fin marking guide.",
        "qtrocket": "A guide that draws nothing gets no page.",
        "rule": "The guide whose width or height is not positive is neither printed on a page nor tiled "
                "(TemplateLayoutDriver.renderFinMarkingGuide()); the rule is still added.",
    },
    {
        "id": "195",
        "source": "PrintableNoseCone.java:44-48 and :74-80 (init, translate)",
        "java": "A nose cone whose shoulder is wider than the cone is drawn at x = (int) toPoints(overhang) + 21 from "
                "the page's edge, wherever its place on the page.",
        "qtrocket": "It is drawn at its own place, moved right by the overhang alone.",
        "rule": "xOffset = (int) toPoints(shoulder radius - radius); translate(offsetX + xOffset, offsetY).",
    },
    {
        "id": "196",
        "source": "PrintableNoseCone.java:39-50 (init)",
        "java": "A flipped nose cone (a tail cone) has its shoulder at the fore end, which the size does not count: "
                "the shoulder is drawn above its place.",
        "qtrocket": "The fore shoulder counts as the aft one does, and the drawing moves down by its length.",
        "rule": "The shoulder radius is the larger of the aft and fore shoulders' (the fore one when the aft one "
                "is smaller); the height is (int) toPoints(length + aft shoulder length + fore shoulder length) + "
                "4; yOffset = fore shoulder length * toPoints(1); translate(x, offsetY + yOffset).",
    },
    {
        "id": "197",
        "source": "PrintableCenteringRing.java:50-56 (the constructor of a single mount)",
        "java": "A ring whose only motor mount is a single tube off the axis gets its hole at its centre, with the "
                "ring's inner radius.",
        "qtrocket": "The hole is where the tube is, with the tube's outer radius.",
        "rule": "A single mount whose radial shift (y or z) is not 0 takes the cluster branch: its cluster points "
                "with x its outer radius.",
    },
    {
        "id": "198",
        "source": "CenteringRingStrategy.java:89-102 (overlaps)",
        "java": "A ring finds a sibling inner tube only when one of the ring's ends lies within the tube: a ring "
                "longer than the tube it encloses finds no mount, and a cluster's holes are lost.",
        "qtrocket": "A ring supports every sibling inner tube that overlaps it along the axis.",
        "rule": "overlaps() is crTop <= mmBottom && crBottom >= mmTop (TemplateLayoutDriver.overlaps()).",
    },
    {
        "id": "209",
        "source": "FinMarkingGuide.java:376-388 (paintFinMarkingGuide)",
        "java": "A canted fin's cross is drawn half the root chord right of the guide's left edge whatever the chord, "
                "though the guide is only 3 inches (216 points) wide: the cross of a root chord longer than about 432 "
                "points (152 mm) lies off its guide, on empty paper or past the page ('Simulation extensions', "
                "'Simulation scripting': x 951 to 957 of a drawing 486 wide), or on the strip of the tube beside it, a "
                "false mark there.",
        "qtrocket": "A fin whose middle lies ahead of its guide has no cross, as Java leaves out its fore end's line; "
                    "its arrow and its aft end's line place and turn it.",
        "rule": "The cross is drawn only when xFinCenter < x + width (x the guide's left edge), the two lines "
                "together.",
    },
]

NOSE_CONE_EDITS = [
    # 196: the drawing's move down by the fore shoulder's length.
    ("FixedPrintableNoseCone.java",
     "    private int xOffset;\n",
     "    private int xOffset;\n"
     "\n"
     "    /**\n"
     "     * QtRocket's fix of OpenRocket bug 196: how far the drawing moves down (the fore shoulder's length in points).\n"
     "     */\n"
     "    private double yOffset;\n"),
    # 195 and 196: the size and the x offset.
    ("FixedPrintableNoseCone.java",
     "        //Really odd edge case where the shoulder radius exceeds the radius of the nose cone.\n"
     "        if (radius < target.getAftShoulderRadius()) {\n"
     "            double tmp = radius;\n"
     "            radius = target.getAftShoulderRadius();\n"
     "            xOffset = (int) PrintUnit.METERS.toPoints(radius - tmp) + PageFitPrintStrategy.MARGIN;\n"
     "        }\n"
     "        setSize((int) PrintUnit.METERS.toPoints(2 * radius) + 4,\n"
     "                (int) PrintUnit.METERS.toPoints(target.getLength() + target.getAftShoulderLength()) + 4);\n",
     "        double shoulderRadius = target.getAftShoulderRadius();\n"
     "        if (" + ON.format("196") + " && shoulderRadius < target.getForeShoulderRadius()) {\n"
     "            // QtRocket's fix of OpenRocket bug 196: a flipped cone's fore shoulder counts as the aft one does.\n"
     "            shoulderRadius = target.getForeShoulderRadius();\n"
     "        }\n"
     "        //Really odd edge case where the shoulder radius exceeds the radius of the nose cone.\n"
     "        if (radius < shoulderRadius) {\n"
     "            double tmp = radius;\n"
     "            radius = shoulderRadius;\n"
     "            if (" + ON.format("195") + ") {\n"
     "                // QtRocket's fix of OpenRocket bug 195: the overhang alone, from the part's own offset.\n"
     "                xOffset = (int) PrintUnit.METERS.toPoints(radius - tmp);\n"
     "            } else {\n"
     "                xOffset = (int) PrintUnit.METERS.toPoints(radius - tmp) + PageFitPrintStrategy.MARGIN;\n"
     "            }\n"
     "        }\n"
     "        if (" + ON.format("196") + ") {\n"
     "            // QtRocket's fix of OpenRocket bug 196: the height holds the fore shoulder, which the drawing\n"
     "            // makes room for.\n"
     "            setSize((int) PrintUnit.METERS.toPoints(2 * radius) + 4,\n"
     "                    (int) PrintUnit.METERS.toPoints(target.getLength() + target.getAftShoulderLength()\n"
     "                            + target.getForeShoulderLength()) + 4);\n"
     "            yOffset = target.getForeShoulderLength() * PrintUnit.METERS.toPoints(1);\n"
     "        } else {\n"
     "            setSize((int) PrintUnit.METERS.toPoints(2 * radius) + 4,\n"
     "                    (int) PrintUnit.METERS.toPoints(target.getLength() + target.getAftShoulderLength()) + 4);\n"
     "        }\n"),
    ("FixedPrintableNoseCone.java",
     "    protected void translate(final Graphics2D theG2) {\n"
     "        if (xOffset == 0) {\n",
     "    protected void translate(final Graphics2D theG2) {\n"
     "        if (" + ON.format("195") + " || " + ON.format("196") + ") {\n"
     "            // QtRocket's fixes of OpenRocket bugs 195 (from the part's own offset, moved by the overhang) and\n"
     "            // 196 (moved down by the fore shoulder's length).\n"
     "            int x = " + ON.format("195") + " ? getOffsetX() + xOffset : (xOffset == 0 ? getOffsetX() : xOffset);\n"
     "            theG2.translate((double) x, getOffsetY() + yOffset);\n"
     "            return;\n"
     "        }\n"
     "        if (xOffset == 0) {\n"),
]

CENTERING_RING_EDITS = [
    ("FixedPrintableCenteringRing.java",
     "        if (theMotorMount == null || theMotorMount.getClusterConfiguration().equals(ClusterConfiguration.SINGLE)) {\n",
     "        // QtRocket's fix of OpenRocket bug 197: a single tube off the axis takes the cluster branch (its hole where\n"
     "        // it is, with its outer radius).\n"
     "        if (theMotorMount == null || (theMotorMount.getClusterConfiguration().equals(ClusterConfiguration.SINGLE)\n"
     "                && !(" + ON.format("197") + "\n"
     "                        && (theMotorMount.getRadialShiftY() != 0 || theMotorMount.getRadialShiftZ() != 0)))) {\n"),
]

FIN_MARKING_GUIDE_EDITS = [
    # 192 and 193: the guides' lists and the size, in a method of their own.
    ("FixedFinMarkingGuide.java",
     "\t/**\n"
     "\t * Initialize the marking guide class by iterating over a rocket and finding all fin and/or tube fin sets.\n",
     "\t/**\n"
     "\t * The height of the 'Front' tab below a guide (drawFrontIndication()'s tabHeight).\n"
     "\t */\n"
     "\tprivate static final int FIXED_TAB_HEIGHT = 20;\n"
     "\n"
     "\t/**\n"
     "\t * init() with QtRocket's fixes of OpenRocket bugs 192 (the lists) and 193 (the size), each when its switch\n"
     "\t * is on, else OpenRocket's way.\n"
     "\t */\n"
     "\tprivate Map<BodyTube, java.util.List<ExternalComponent>> fixedInit(Rocket component) {\n"
     "\t\tMap<BodyTube, java.util.List<ExternalComponent>> results = new LinkedHashMap<>();\n"
     "\t\tif (" + ON.format("192") + ") {\n"
     "\t\t\t// Bug 192: each item on its nearest ancestor body tube, the guides in the tubes' pre-order.\n"
     "\t\t\tjava.util.List<BodyTube> tubes = new ArrayList<>();\n"
     "\t\t\tMap<BodyTube, java.util.List<ExternalComponent>> lists = new java.util.IdentityHashMap<>();\n"
     "\t\t\tIterator<RocketComponent> iter = component.iterator(false);\n"
     "\t\t\twhile (iter.hasNext()) {\n"
     "\t\t\t\tRocketComponent next = iter.next();\n"
     "\t\t\t\tif (next instanceof BodyTube) {\n"
     "\t\t\t\t\ttubes.add((BodyTube) next);\n"
     "\t\t\t\t} else if (next instanceof FinSet || next instanceof TubeFinSet || next instanceof LaunchLug\n"
     "\t\t\t\t\t\t|| next instanceof RailButton) {\n"
     "\t\t\t\t\tRocketComponent parent = next.getParent();\n"
     "\t\t\t\t\twhile (parent != null && !(parent instanceof BodyTube)) {\n"
     "\t\t\t\t\t\tparent = parent.getParent();\n"
     "\t\t\t\t\t}\n"
     "\t\t\t\t\tif (parent != null) {\n"
     "\t\t\t\t\t\tlists.computeIfAbsent((BodyTube) parent, k -> new ArrayList<>()).add((ExternalComponent) next);\n"
     "\t\t\t\t\t}\n"
     "\t\t\t\t}\n"
     "\t\t\t}\n"
     "\t\t\tfor (BodyTube tube : tubes) {\n"
     "\t\t\t\tjava.util.List<ExternalComponent> list = lists.get(tube);\n"
     "\t\t\t\tif (list != null) {\n"
     "\t\t\t\t\tresults.put(tube, list);\n"
     "\t\t\t\t}\n"
     "\t\t\t}\n"
     "\t\t} else {\n"
     "\t\t\t// OpenRocket's lists (init()): the last body tube met in pre-order.\n"
     "\t\t\tBodyTube current = null;\n"
     "\t\t\tIterator<RocketComponent> iter = component.iterator(false);\n"
     "\t\t\twhile (iter.hasNext()) {\n"
     "\t\t\t\tRocketComponent next = iter.next();\n"
     "\t\t\t\tif (next instanceof BodyTube) {\n"
     "\t\t\t\t\tcurrent = (BodyTube) next;\n"
     "\t\t\t\t} else if (next instanceof FinSet || next instanceof TubeFinSet || next instanceof LaunchLug\n"
     "\t\t\t\t\t\t|| next instanceof RailButton) {\n"
     "\t\t\t\t\tjava.util.List<ExternalComponent> list = results.get(current);\n"
     "\t\t\t\t\tif (list == null && current != null) {\n"
     "\t\t\t\t\t\tlist = new ArrayList<>();\n"
     "\t\t\t\t\t\tresults.put(current, list);\n"
     "\t\t\t\t\t}\n"
     "\t\t\t\t\tif (list != null) {\n"
     "\t\t\t\t\t\tlist.add((ExternalComponent) next);\n"
     "\t\t\t\t\t}\n"
     "\t\t\t\t}\n"
     "\t\t\t}\n"
     "\t\t}\n"
     "\t\tif (" + ON.format("193") + ") {\n"
     "\t\t\t// Bug 193: rows as tall as their tallest guide with its tab; the size the drawing's plus the margin.\n"
     "\t\t\tint y = MARGIN;\n"
     "\t\t\tint column = 0;\n"
     "\t\t\tint rowHeight = 0;\n"
     "\t\t\tfor (Map.Entry<BodyTube, java.util.List<ExternalComponent>> entry : results.entrySet()) {\n"
     "\t\t\t\tif (!hasFins(entry.getValue())) {\n"
     "\t\t\t\t\tcontinue;\n"
     "\t\t\t\t}\n"
     "\t\t\t\tdouble circumferenceInPoints = PrintUnit.METERS.toPoints((entry.getKey().getOuterRadius()\n"
     "\t\t\t\t\t\t+ PAPER_THICKNESS_IN_METERS) * TWO_PI);\n"
     "\t\t\t\tint length = (int) Math.ceil(circumferenceInPoints);\n"
     "\t\t\t\trowHeight = Math.max(rowHeight, length + FIXED_TAB_HEIGHT);\n"
     "\t\t\t\tcolumn++;\n"
     "\t\t\t\tif (column % 2 == 0) {\n"
     "\t\t\t\t\ty += rowHeight + MARGIN;\n"
     "\t\t\t\t\trowHeight = 0;\n"
     "\t\t\t\t}\n"
     "\t\t\t}\n"
     "\t\t\tmaxHeight = column == 0 ? 0 : (column % 2 == 0 ? y : y + rowHeight + MARGIN);\n"
     "\t\t} else {\n"
     "\t\t\t// OpenRocket's size (init()), over the lists in their order.\n"
     "\t\t\tint totalHeight = 0;\n"
     "\t\t\tint iterationHeight = 0;\n"
     "\t\t\tint count = 0;\n"
     "\t\t\tfor (BodyTube tube : results.keySet()) {\n"
     "\t\t\t\tdouble radius = tube.getOuterRadius();\n"
     "\t\t\t\tint circumferenceInPoints = (int) PrintUnit.METERS.toPoints(radius * TWO_PI);\n"
     "\t\t\t\tif (iterationHeight < (circumferenceInPoints + MARGIN)) {\n"
     "\t\t\t\t\titerationHeight = circumferenceInPoints + MARGIN;\n"
     "\t\t\t\t}\n"
     "\t\t\t\tcount++;\n"
     "\t\t\t\tif (count % 2 == 0) {\n"
     "\t\t\t\t\ttotalHeight += iterationHeight;\n"
     "\t\t\t\t\titerationHeight = 0;\n"
     "\t\t\t\t}\n"
     "\t\t\t}\n"
     "\t\t\tmaxHeight = totalHeight + iterationHeight;\n"
     "\t\t}\n"
     "\t\treturn results;\n"
     "\t}\n"
     "\n"
     "\t/**\n"
     "\t * Initialize the marking guide class by iterating over a rocket and finding all fin and/or tube fin sets.\n"),
    ("FixedFinMarkingGuide.java",
     "\tprivate Map<BodyTube, java.util.List<ExternalComponent>> init(Rocket component) {\n"
     "\t\tIterator<RocketComponent> iter = component.iterator(false);\n",
     "\tprivate Map<BodyTube, java.util.List<ExternalComponent>> init(Rocket component) {\n"
     "\t\tif (" + ON.format("192") + " || " + ON.format("193") + ") {\n"
     "\t\t\treturn fixedInit(component);\n"
     "\t\t}\n"
     "\t\tIterator<RocketComponent> iter = component.iterator(false);\n"),
    # 193: the rows of the drawing.
    ("FixedFinMarkingGuide.java",
     "\t\tint column = 0;\n"
     "\t\t\n"
     "\t\tfor (Map.Entry<BodyTube, List<ExternalComponent>> entry : markingGuideItems.entrySet()) {\n",
     "\t\tint column = 0;\n"
     "\t\tint rowHeight = 0;\n"
     "\t\t\n"
     "\t\tfor (Map.Entry<BodyTube, List<ExternalComponent>> entry : markingGuideItems.entrySet()) {\n"),
    ("FixedFinMarkingGuide.java",
     "\t\t\t\tcolumn++;\n"
     "\t\t\t\tif (column % 2 == 0) {\n"
     "\t\t\t\t\tx = MARGIN;\n"
     "\t\t\t\t\ty += circumferenceInPoints + MARGIN;\n"
     "\t\t\t\t}\n",
     "\t\t\t\tcolumn++;\n"
     "\t\t\t\tif (" + ON.format("193") + ") {\n"
     "\t\t\t\t\t// QtRocket's fix of OpenRocket bug 193: the row is as tall as its tallest guide with its tab.\n"
     "\t\t\t\t\trowHeight = Math.max(rowHeight, length + FIXED_TAB_HEIGHT);\n"
     "\t\t\t\t}\n"
     "\t\t\t\tif (column % 2 == 0) {\n"
     "\t\t\t\t\tx = MARGIN;\n"
     "\t\t\t\t\tif (" + ON.format("193") + ") {\n"
     "\t\t\t\t\t\ty += rowHeight + MARGIN;\n"
     "\t\t\t\t\t\trowHeight = 0;\n"
     "\t\t\t\t\t} else {\n"
     "\t\t\t\t\t\ty += circumferenceInPoints + MARGIN;\n"
     "\t\t\t\t\t}\n"
     "\t\t\t\t}\n"),
    # 209: the cross only on the guide.
    ("FixedFinMarkingGuide.java",
     "\t\t\t\t\t\t\t\tint crossSize = 3;\n",
     "\t\t\t\t\t\t\t\tint crossSize = 3;\n"
     "\t\t\t\t\t\t\t\t// QtRocket's fix of OpenRocket bug 209: no cross when the fin's middle is ahead of the guide.\n"
     "\t\t\t\t\t\t\t\tif (!" + ON.format("209") + " || xFinCenter < x + width) {\n"),
    ("FixedFinMarkingGuide.java",
     "\t\t\t\t\t\t\t\tg2.drawLine(xFinCenter-crossSize, yFinCenter+crossSize, xFinCenter+crossSize, "
     "yFinCenter-crossSize);\n",
     "\t\t\t\t\t\t\t\tg2.drawLine(xFinCenter-crossSize, yFinCenter+crossSize, xFinCenter+crossSize, "
     "yFinCenter-crossSize);\n"
     "\t\t\t\t\t\t\t\t}\n"),
]

EDITS = NOSE_CONE_EDITS + CENTERING_RING_EDITS + FIN_MARKING_GUIDE_EDITS


def copy_sources(openrocket, out):
    """Copies the sources of COPIES into out with their classes renamed; returns {copy file name: text}."""
    texts = {}
    for entry in COPIES:
        file_name, copy_name = entry
        original_name = file_name[:-len(".java")]
        text = (openrocket / PRINT / file_name).read_text(encoding="utf-8")
        if "\r" in text:
            sys.exit(f"error: {file_name} has CR line ends")
        # The class's name outside string literals ("FinMarkingGuide.lbl.Front" is a key, and stays).
        parts = re.split(r'("(?:[^"\\\n]|\\.)*")', text)
        renamed = "".join(part if i % 2 else re.sub(r"\b" + re.escape(original_name) + r"\b", copy_name, part)
                          for i, part in enumerate(parts))
        texts[copy_name + ".java"] = renamed
    return texts


def apply_edits(texts):
    for file_name, old, new in EDITS:
        text = texts[file_name]
        count = text.count(old)
        if count != 1:
            sys.exit(f"error: {file_name}: the text an edit replaces occurs {count} times:\n{old}")
        texts[file_name] = text.replace(old, new)


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: fixes.py OPENROCKET_DIR OUT_DIR")
    openrocket = pathlib.Path(sys.argv[1])
    out = pathlib.Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    texts = copy_sources(openrocket, out)
    apply_edits(texts)
    for file_name, text in texts.items():
        (out / file_name).write_text(text, encoding="utf-8", newline="\n")
    lines = []
    for fix in FIXES:
        fields = [fix["id"], fix["source"], fix["java"], fix["qtrocket"], fix["rule"]]
        for field in fields:
            if "\t" in field or "\n" in field:
                sys.exit(f"error: fix {fix['id']}: a tab or a line end in its texts")
        lines.append("\t".join(fields))
    (out / "fixes.txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
