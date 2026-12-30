#!/usr/bin/env python3
"""QtRocket's fixes of the defects of OpenRocket's design report and parts detail, as edits of OpenRocket's own
sources (the family print-report; README.md, "The family print-report").

The family pins what QtRocket prints: OpenRocket's design report and parts detail, but where QtRocket fixes one of
seven OpenRocket bugs (FIXES below: 230, 232, 233, 234, 237, 238 and 254). A fix is an exact edit of a copy of
OpenRocket's swing source at the goldens' commit (EDITS below: the text the edit replaces, which must occur
exactly once in the file at the time the edit is made, and its replacement), behind a switch,
printgoldens.PrintFixes.on("<switch>"), so that the generator can make OpenRocket's output (every switch off), each
fix alone and QtRocket's (every switch on) in one run. The edit is the rule.

The copies also carry recording hooks (the edits marked "Hook": calls of printgoldens.ReportRecorder), which change
nothing of what is written: the figure's numbers, the raw values behind the printed numbers and each icon's
component class; the one place where the generator can hand the figure another Graphics2D than iText's
PdfGraphics2D (ReportRecorder.figureGraphics()), to record its drawing calls and to keep its strokes out of the
page; and the refusals of a decision that the last bits of the arithmetic could turn (a near tie), so that no golden
pins what another platform's arithmetic may decide the other way.

Run as a script, it copies OpenRocket's DesignReport and PartsDetailVisitorStrategy into OUT_DIR as
FixedDesignReport and FixedPartsDetailVisitorStrategy (in their own packages, info.openrocket.swing.gui.print and
info.openrocket.swing.gui.print.visitor, so that they compile against OpenRocket's classes beside the originals),
applies the edits, and writes OUT_DIR/fixes.txt: one line per fix, in FIXES' order, its switch, its bug, where
OpenRocket does it, what Java does, what QtRocket does and the rule, separated by tabs; and OUT_DIR/kept.txt: one
line per entry of KEPT (what stays as OpenRocket has it), the case that shows it and the text, separated by a tab.

usage: fixes.py OPENROCKET_DIR OUT_DIR
"""
import pathlib
import re
import sys

PRINT = "swing/src/main/java/info/openrocket/swing/gui/print"

# The copied sources: OpenRocket's file (relative to PRINT) and the copy's class name.
COPIES = [
    ("DesignReport.java", "FixedDesignReport"),
    ("visitor/PartsDetailVisitorStrategy.java", "FixedPartsDetailVisitorStrategy"),
]

ON = 'printgoldens.PrintFixes.on("{}")'
REC = "printgoldens.ReportRecorder"

# Each fix: its switch, the number of the OpenRocket bug it fixes, where OpenRocket makes the defect, what Java does,
# what QtRocket does and the rule, stated exactly: parts M3 and M4 of Milestone 8 run 2 implement the rules in C++.
FIXES = [
    {
        "id": "design-report-dropped-configuration",
        # OpenRocket bug 230: The design report drops a configuration that has no simulation data.
        "bug": "230",
        "source": "DesignReport.java:297-316 (writeToDocument) and :532-591 (addFlightData)",
        "java": "addFlightData() adds the configuration's heading and the flight table's cell only when the "
                "configuration has flight data; without it the parent table's row holds the motor table's cell "
                "alone, and iText drops a row that is not complete: neither the heading nor the motors of such a "
                "configuration are printed.",
        "qtrocket": "Every configuration is printed: its heading always, and without flight data an empty cell in "
                    "place of the flight table's.",
        "rule": "For each flight configuration, in the order of the rocket's ids: the heading (the stripped name "
                "in BOLD, leading 0 for the first configuration of the rocket and 25 for every other, spacing "
                "after 3) is added whether or not there is flight data. Without flight data the parent table's "
                "first cell is an empty cell (a PdfPCell without content, padding 2) with the flight cell's "
                "frame: setBorder(RIGHT), setBorderWidthTop(0), the border 0.5 wide; the motor table's cell "
                "follows as ever, so the row is complete and is printed.",
    },
    {
        "id": "design-report-first-simulation-with-data",
        # OpenRocket bug 237: The first simulation of a configuration is taken even when it has no data.
        "bug": "237",
        "source": "DesignReport.java:602-612 (findSimulation)",
        "java": "findSimulation() stops at the first simulation of the configuration and returns its simulated "
                "data, null when that simulation has none, although a later simulation of the configuration has "
                "data.",
        "qtrocket": "The flight data is that of the configuration's first simulation that has data.",
        "rule": "The simulations are searched in the document's order; the flight data of a configuration is the "
                "simulated data of the first simulation whose configuration id is the configuration's and whose "
                "simulated data is not null; none when there is no such simulation.",
    },
    {
        "id": "design-report-all-stages",
        # OpenRocket bug 233: The design report's mass, stability, CG and CP are of the stages active in the design
        # view.
        "bug": "233",
        "source": "DesignReport.java:209 (the constructor's RocketPanel) and :231-243 (writeToDocument)",
        "java": "The mass, the stability, CG, CP and the two carets are those of the RocketPanel made in the "
                "constructor, computed for the selected configuration with the stages that were active then; "
                "writeToDocument() makes every stage active afterwards (setAllStages(), which fires no event and "
                "leaves the configuration's cached length and reference length as they were), so the figure "
                "shows every stage while the numbers and the carets are of the stages of the design view.",
        "qtrocket": "The figure, the six lines and the carets are computed on a copy of the selected "
                    "configuration with every stage active.",
        "rule": "With every stage of the selected configuration active and nothing cached from before: the mass "
                "with motors, CG and CP (RocketPanel.updateExtras(): FlightConditions of the configuration at "
                "the default Mach number, angle of attack 0, roll rate 0, the worst CP over theta; CG and mass "
                "of MassCalculator.calculateLaunch()), both stability values in their units and the carets' "
                "positions are computed for that state. 'Mass (with motors)', 'Mass (with motor)' or 'Mass "
                "(Empty)' is chosen in that state too, as in Java (hasMotors() of every stage). No heading "
                "changes: the selected configuration's is its name with every stage active, as Java prints it "
                "(setAllStages() comes first), the others' with their own active stages.",
    },
    {
        "id": "design-report-figure-band",
        # OpenRocket bug 234: A slim rocket's data lines are printed over the figure; a wide rocket pushes the text
        # off the page.
        "bug": "234",
        "source": "DesignReport.java:243-251 (writeToDocument) and :344-346 (paintRocketDiagram)",
        "java": "The scale is PW x 2.2 / figureWidth whatever the figure's height, and the first data line is "
                "70 + figHeightPts + 16 points below the Graphics2D's origin, where figHeightPts is the "
                "figure's height on the page, while the figure is centred in a band half a page high: a slim "
                "rocket's lines start above the figure's bottom and run across it, and a rocket with a wide "
                "fin span gets a figure taller than the page, which pushes the lines and the tables off it.",
        "qtrocket": "The figure is at most half a page high, and the data lines start below it.",
        "rule": "scale = min(PW x 2.2 / figureWidth, PH / (0.4 x figureHeight)), the first alone when the "
                "figure's height is 0 (PW and PH are pageImageableWidth and pageImageableHeight, the figure's "
                "width and height in metres). figHeightPts = (int) (toPoints(figureHeight) x 0.4 x (scale / "
                "toPoints(1))) and diagramHeight = 2 x PH - 70 - figHeightPts from that scale, as Java computes "
                "them; but when the second scale is the smaller one, figHeightPts = PH (the value Java's "
                "expression has but for its rounding, which would give PH or PH - 1). With B = the translation's "
                "y + 0.4 x (the figure's origin y in pixels + scale x figureHeight / 2), the figure's bottom below "
                "the Graphics2D's origin, and L0 = 70 + figHeightPts + 16, the first line: when L0 < B, "
                "diagramHeight = 2 x PH - (int) ceil(B) - 9 + 16; else it is unchanged. The lines and the spacer "
                "paragraph follow from diagramHeight as in Java.",
    },
    {
        "id": "design-report-strip-brackets",
        # OpenRocket bug 238: stripBrackets removes every bracket of a configuration's name.
        "bug": "238",
        "source": "DesignReport.java:765-789 (stripBrackets, stripLeftBracket, stripRightBracket)",
        "java": "Every '[' and every ']' of the configuration's name is removed, wherever it is: 'Test [calm]' "
                "is printed as 'Test calm' and '[A8-3] windy' as 'A8-3 windy'.",
        "qtrocket": "Only the brackets around the whole name are removed.",
        "rule": "When the name starts with '[' and that bracket is closed by the name's last character, a ']' "
                "(the count of '[' less that of ']' reaches 0 there and not before), its first and its last "
                "character are removed (one of each: '[[x]]' gives '[x]'); any other name is printed as it is, "
                "'[A8-3] [calm]' with its two pairs side by side among them.",
    },
    {
        "id": "parts-detail-stage-selection",
        # OpenRocket bug 232: The parts detail ignores the stage selection.
        "bug": "232",
        "source": "PartsDetailVisitorStrategy.java:89 and :117-122 (the field stages, assigned and never read)",
        "java": "The stages ticked in the print dialog are kept in a field that nothing reads: the parts of "
                "every stage are printed whatever is ticked.",
        "qtrocket": "Only the ticked stages are printed.",
        "rule": "Of a stage (an AxialStage, a ParallelStage among them) whose stage number is not in the set "
                "neither the line nor a part or a pod set of its own is printed; a stage below it, whatever "
                "carries it, goes by its own number: a ticked one prints its line and its parts in the tree's "
                "order, at the level, and so at the indent, it has when every stage is ticked.",
    },
    {
        "id": "design-report-heading-with-table",
        # OpenRocket bug 254: A configuration's heading is left alone at a page's foot.
        "bug": "254",
        "source": "DesignReport.java:552 (addFlightData) and :313 (writeToDocument)",
        "java": "The heading is added to the document before its table is built; iText moves a table whose "
                "first row does not fit the page's rest to the next page and leaves the heading behind, alone "
                "at the page's foot.",
        "qtrocket": "A heading starts a new page when its table does not fit below it, and a table higher than a "
                    "page starts below its heading.",
        "rule": "The parent table is built first. On a page that is not empty, when the heading's lines (each "
                "its leading high), its spacing after (3) and the parent's row together are higher than what "
                "is left of the page above the bottom margin, a new page starts before the heading; then the "
                "heading and the parent are added as ever, but the parent may split its row on the first page "
                "it tries (PdfPTable.setSplitLate(false)): a row that does not fit below its heading on an empty "
                "page either is split there and goes on to the next page, where iText as OpenRocket uses it "
                "would move the row whole and leave the heading alone (QtRocket's ReportFlow::add(heading, "
                "table)).",
    },
]

# What is kept as OpenRocket has it, without a switch (a case of the family shows each):
#  - The 'Total:' row's thrust-to-weight is the last stage's alone (addMotorData() sets totalTTW to 0 at every
#    stage, DesignReport.java:431-432), also for parallel stages that burn together: report-parallel.
#  - 'Mass (with motors): ' or 'Mass (with motor): ' is chosen by the configuration's stage count, not by its motor
#    count (DesignReport.java:260-265): the example 'Clustered motors', one stage with a cluster of four motors.
#  - The empty design's 'Stability: 0 cal / NaN %' (a rocket without components has the reference length 0 and the
#    length 0): report-empty.
KEPT = [
    ("report-parallel",
     "The 'Total:' row's thrust-to-weight is the last stage's alone, also for parallel stages that burn together "
     "(addMotorData() sets totalTTW to 0 at every stage)."),
    ("example-clustered-motors",
     "'Mass (with motors): ' or 'Mass (with motor): ' is chosen by the configuration's stage count, not by its "
     "motor count: one stage with a cluster of four motors prints 'Mass (with motor): '."),
    ("report-empty",
     "The empty design's stability is printed as it is computed: 0 cal and NaN %."),
]

DESIGN_REPORT = "FixedDesignReport.java"
PARTS_DETAIL = "FixedPartsDetailVisitorStrategy.java"

# The members the fixes add to FixedDesignReport.
DESIGN_REPORT_MEMBERS = (
    "\t/** The y of the translation the figure is painted under (paintRocketDiagram()). */\n"
    "\tprivate int fixedTranslateY = 0;\n"
    "\n"
    "\t/** Whether the figure's height limits its scale (paintRocketDiagram(), design-report-figure-band). */\n"
    "\tprivate boolean fixedHeightLimited = false;\n"
    "\n"
    "\t/** A configuration's heading held back until its table is built, or null. */\n"
    "\tprivate Paragraph fixedHeading = null;\n"
    "\n"
    "\t/**\n"
    "\t * Java's diagramHeight, or with the fix of the figure band the one that puts the first data line below the\n"
    "\t * figure (fixes.py, design-report-figure-band).\n"
    "\t */\n"
    "\tprivate int fixedDiagramHeight(int thePageImageableHeight, int figHeightPts, PrintFigure theFigure, double scale) {\n"
    "\t\tfinal int diagramHeight = thePageImageableHeight * 2 - 70 - (figHeightPts);\n"
    "\t\tif (!" + ON.format("design-report-figure-band") + ") {\n"
    "\t\t\treturn diagramHeight;\n"
    "\t\t}\n"
    "\t\t// B: the figure's bottom below the Graphics2D's origin; L0: the first data line's baseline below it.\n"
    "\t\tfinal double figureBottom = fixedTranslateY + SCALE_FUDGE_FACTOR\n"
    "\t\t\t\t* (theFigure.getSubjectOrigin().y + scale * theFigure.getFigureHeight() / 2);\n"
    "\t\tfinal int firstLine = 70 + figHeightPts + 16;\n"
    "\t\t" + REC + ".figureBottom(figureBottom, firstLine);\n"
    "\t\tif (firstLine < figureBottom) {\n"
    "\t\t\treturn thePageImageableHeight * 2 - (int) Math.ceil(figureBottom) - 9 + 16;\n"
    "\t\t}\n"
    "\t\treturn diagramHeight;\n"
    "\t}\n"
    "\n"
    "\t/**\n"
    "\t * Starts a new page when {@code heading} and the row of {@code parent} do not fit what is left of a page\n"
    "\t * that is not empty, and lets the row be split where it does not fit an empty page either (fixes.py,\n"
    "\t * design-report-heading-with-table).\n"
    "\t */\n"
    "\tprivate void fixedKeepWithTable(Paragraph heading, PdfPTable parent, PdfWriter writer) throws DocumentException {\n"
    "\t\tparent.setSplitLate(false);\n"
    "\t\tif (writer.isPageEmpty()) {\n"
    "\t\t\treturn;\n"
    "\t\t}\n"
    "\t\tparent.setTotalWidth((document.right() - document.left()) * parent.getWidthPercentage() / 100);\n"
    "\t\tfinal float needed = " + REC + ".paragraphHeight(heading, document.getPageSize())\n"
    "\t\t\t\t+ heading.getSpacingAfter() + parent.getRowHeight(0);\n"
    "\t\tfinal float rest = writer.getVerticalPosition(true) - document.bottom();\n"
    "\t\t" + REC + ".fit(needed, rest);\n"
    "\t\tif (needed > rest) {\n"
    "\t\t\tdocument.newPage();\n"
    "\t\t}\n"
    "\t}\n"
    "\n"
)

# The heading of a configuration: added at once, or held back until its table is built.
ADD_HEADING = (
    "{indent}" + REC + ".heading(chunk);\n"
    "{indent}if (" + ON.format("design-report-heading-with-table") + ") {{\n"
    "{indent}\tfixedHeading = chunk;\n"
    "{indent}}} else {{\n"
    "{indent}\tdocument.add(chunk);\n"
    "{indent}}}\n"
)

DESIGN_REPORT_EDITS = [
    # The members.
    (DESIGN_REPORT,
     "\tpublic void restoreUITheme() {\n",
     DESIGN_REPORT_MEMBERS +
     "\tpublic void restoreUITheme() {\n"),
    # design-report-all-stages: the numbers and the carets again, of every stage. _setStageActive() fires the
    # configuration's change (setAllStages() does not), so its cached bounds and reference length are computed
    # again; a new RocketPanel has no calculator with anything cached.
    (DESIGN_REPORT,
     "\t\tconfiguration.setAllStages();\n"
     "\t\tPdfContentByte canvas = writer.getDirectContent();\n",
     "\t\tconfiguration.setAllStages();\n"
     "\t\tRocketPanel fixedPanel = panel;\n"
     "\t\tif (" + ON.format("design-report-all-stages") + ") {\n"
     "\t\t\tconfiguration._setStageActive(0, true);\n"
     "\t\t\tfixedPanel = new RocketPanel(this.rocketDocument);\n"
     "\t\t}\n"
     "\t\tPdfContentByte canvas = writer.getDirectContent();\n"),
    (DESIGN_REPORT,
     "\t\tFigureElement cp = panel.getExtraCP();\n"
     "\t\tFigureElement cg = panel.getExtraCG();\n"
     "\t\tRocketInfo text = panel.getExtraText();\n",
     "\t\tFigureElement cp = fixedPanel.getExtraCP();\n"
     "\t\tFigureElement cg = fixedPanel.getExtraCG();\n"
     "\t\tRocketInfo text = fixedPanel.getExtraText();\n"),
    # design-report-figure-band: a figure whose height limits its scale is half a page high; the first data line
    # below the figure. (Hooks: the figure's numbers.)
    (DESIGN_REPORT,
     "\t\tfinal int diagramHeight = pageImageableHeight * 2 - 70 - (figHeightPts);\n",
     "\t\tif (fixedHeightLimited) {\n"
     "\t\t\tfigHeightPts = pageImageableHeight;\n"
     "\t\t} else {\n"
     "\t\t\t" + REC + ".cast(\"figHeightPts\", figureHeightInPoints * SCALE_FUDGE_FACTOR\n"
     "\t\t\t\t\t* (scale / PrintUnit.METERS.toPoints(1)));\n"
     "\t\t}\n"
     "\t\tfinal int diagramHeight = fixedDiagramHeight(pageImageableHeight, figHeightPts, figure, scale);\n"
     "\t\t" + REC + ".figureBand(pageImageableWidth, pageImageableHeight, figHeightPts, diagramHeight);\n"),
    # Hook: the raw values behind the six lines.
    (DESIGN_REPORT,
     "\t\tcanvas.endText();\n",
     "\t\tcanvas.endText();\n"
     "\t\t" + REC + ".design(rocket, configuration, text);\n"),
    # design-report-heading-with-table: the heading goes with its table. (Hook: the configuration.)
    (DESIGN_REPORT,
     "\t\t\t\tFlightData flight = findSimulation(fcid, simulations);\n"
     "\t\t\t\taddFlightData(flight, rocket, fcid, parent, leading);\n"
     "\t\t\t\taddMotorData(rocket, fcid, parent);\n"
     "\t\t\t\tdocument.add(parent);\n",
     "\t\t\t\t" + REC + ".configuration(fcid);\n"
     "\t\t\t\tFlightData flight = findSimulation(fcid, simulations);\n"
     "\t\t\t\taddFlightData(flight, rocket, fcid, parent, leading);\n"
     "\t\t\t\taddMotorData(rocket, fcid, parent);\n"
     "\t\t\t\tif (fixedHeading != null) {\n"
     "\t\t\t\t\tfixedKeepWithTable(fixedHeading, parent, writer);\n"
     "\t\t\t\t\tdocument.add(fixedHeading);\n"
     "\t\t\t\t\tfixedHeading = null;\n"
     "\t\t\t\t}\n"
     "\t\t\t\tdocument.add(parent);\n"),
    # design-report-figure-band: the scale that keeps the figure within half a page.
    (DESIGN_REPORT,
     "\t\tdouble scale =\n"
     "\t\t\t\t(thePageImageableWidth * 2.2) / theFigure.getFigureWidth();\n",
     "\t\tdouble scale =\n"
     "\t\t\t\t(thePageImageableWidth * 2.2) / theFigure.getFigureWidth();\n"
     "\t\tfixedHeightLimited = false;\n"
     "\t\tif (" + ON.format("design-report-figure-band") + " && theFigure.getFigureHeight() > 0) {\n"
     "\t\t\tfinal double heightScale = thePageImageableHeight / (SCALE_FUDGE_FACTOR * theFigure.getFigureHeight());\n"
     "\t\t\t" + REC + ".scales(scale, heightScale);\n"
     "\t\t\tif (heightScale < scale) {\n"
     "\t\t\t\tscale = heightScale;\n"
     "\t\t\t\tfixedHeightLimited = true;\n"
     "\t\t\t}\n"
     "\t\t}\n"),
    # Hook: the figure's Graphics2D (iText's PdfGraphics2D, or the generator's recorder).
    (DESIGN_REPORT,
     "\t\tPdfGraphics2D g2d = new PdfGraphics2D(theCanvas, thePageImageableWidth, thePageImageableHeight * 2, mapper);\n",
     "\t\tjava.awt.Graphics2D g2d = " + REC + ".figureGraphics(theCanvas, thePageImageableWidth,\n"
     "\t\t\t\tthePageImageableHeight * 2, mapper);\n"),
    # Hook: the figure as it was painted.
    (DESIGN_REPORT,
     "\t\tg2d.translate(20, y);\n",
     "\t\tg2d.translate(20, y);\n"
     "\t\tfixedTranslateY = y;\n"),
    (DESIGN_REPORT,
     "\t\ttheFigure.paint(g2d);\n",
     "\t\ttheFigure.paint(g2d);\n"
     "\t\t" + REC + ".figurePainted(theFigure, scale, 20, y, SCALE_FUDGE_FACTOR, theCp, theCg);\n"),
    # Hooks: the motor table's raw numbers.
    (DESIGN_REPORT,
     "\t\t\t\ttotalTTW = 0;\n"
     "\t\t\t\ttopBorder = true;\n",
     "\t\t\t\ttotalTTW = 0;\n"
     "\t\t\t\ttopBorder = true;\n"
     "\t\t\t\t" + REC + ".stage((AxialStage) c, stageMass);\n"),
    (DESIGN_REPORT,
     "\t\t\t\ttotalTTW += ttw * motorCount;\n",
     "\t\t\t\ttotalTTW += ttw * motorCount;\n"
     "\t\t\t\t" + REC + ".motor(motor, motorCount, ttw, propMass);\n"),
    (DESIGN_REPORT,
     "\t\tif (totalMotorCount > 1) {\n"
     "\t\t\tint border = Rectangle.TOP;\n",
     "\t\tif (totalMotorCount > 1) {\n"
     "\t\t\t" + REC + ".total(totalMotorCount, totalImpulse, totalTTW, totalPropMass);\n"
     "\t\t\tint border = Rectangle.TOP;\n"),
    # Hook: the flight table's raw numbers.
    (DESIGN_REPORT,
     "\t\t\t\tif (flight.getBranchCount() > 0) {\n"
     "\t\t\t\t\tbranch = flight.getBranch(0);\n"
     "\t\t\t\t}\n",
     "\t\t\t\tif (flight.getBranchCount() > 0) {\n"
     "\t\t\t\t\tbranch = flight.getBranch(0);\n"
     "\t\t\t\t}\n"
     "\t\t\t\t" + REC + ".flight(flight, branch);\n"),
    # design-report-heading-with-table: the heading is held back.
    (DESIGN_REPORT,
     "\t\t\t\tdocument.add(chunk);\n",
     ADD_HEADING.format(indent="\t\t\t\t")),
    # design-report-dropped-configuration: the heading and an empty cell for a configuration without flight data.
    (DESIGN_REPORT,
     "\t\t\t} catch (DocumentException e) {\n"
     "\t\t\t\tlog.error(\"Could not add flight data to document.\", e);\n"
     "\t\t\t}\n"
     "\t\t}\n",
     "\t\t\t} catch (DocumentException e) {\n"
     "\t\t\t\tlog.error(\"Could not add flight data to document.\", e);\n"
     "\t\t\t}\n"
     "\t\t} else if (" + ON.format("design-report-dropped-configuration") + ") {\n"
     "\t\t\ttry {\n"
     "\t\t\t\tfinal Paragraph chunk = ITextHelper.createParagraph(stripBrackets(\n"
     "\t\t\t\t\t\tdescriptor.format(theRocket, motorId)), PrintUtilities.BOLD);\n"
     "\t\t\t\tchunk.setLeading(leading);\n"
     "\t\t\t\tchunk.setSpacingAfter(3.0f);\n"
     + ADD_HEADING.format(indent="\t\t\t\t") +
     "\t\t\t\t// An empty cell with the flight cell's frame.\n"
     "\t\t\t\tPdfPCell c = new PdfPCell();\n"
     "\t\t\t\tc.setBorder(PdfPCell.RIGHT);\n"
     "\t\t\t\tc.setBorderWidthTop(0);\n"
     "\t\t\t\tc.setTop(0);\n"
     "\t\t\t\tparent.addCell(c);\n"
     "\t\t\t} catch (DocumentException e) {\n"
     "\t\t\t\tlog.error(\"Could not add flight data to document.\", e);\n"
     "\t\t\t}\n"
     "\t\t}\n"),
    # design-report-first-simulation-with-data: the first simulation that has data.
    (DESIGN_REPORT,
     "\t\t\t\tflight = simulation.getSimulatedData();\n"
     "\t\t\t\tbreak;\n",
     "\t\t\t\tflight = simulation.getSimulatedData();\n"
     "\t\t\t\tif (flight == null && " + ON.format("design-report-first-simulation-with-data") + ") {\n"
     "\t\t\t\t\tcontinue;\n"
     "\t\t\t\t}\n"
     "\t\t\t\tbreak;\n"),
    # design-report-strip-brackets: only the one pair of brackets around the whole name.
    (DESIGN_REPORT,
     "\tprivate String stripBrackets(String target) {\n",
     "\tprivate String stripBrackets(String target) {\n"
     "\t\tif (" + ON.format("design-report-strip-brackets") + ") {\n"
     "\t\t\tint depth = 0;\n"
     "\t\t\tint closed = -1;\n"
     "\t\t\tfor (int i = 0; i < target.length() && target.startsWith(\"[\") && closed < 0; i++) {\n"
     "\t\t\t\tdepth += target.charAt(i) == '[' ? 1 : target.charAt(i) == ']' ? -1 : 0;\n"
     "\t\t\t\tclosed = depth == 0 ? i : -1;\n"
     "\t\t\t}\n"
     "\t\t\treturn closed >= 0 && closed == target.length() - 1 ? target.substring(1, closed) : target;\n"
     "\t\t}\n"),
]

STAGE = "info.openrocket.core.rocketcomponent.AxialStage"

PARTS_DETAIL_EDITS = [
    # parts-detail-stage-selection: of a stage that is not chosen nothing is printed; the stages below it go by their
    # own numbers, each at the level it has in the report of every stage.
    (PARTS_DETAIL,
     "    private void handle (RocketComponent component) {\n",
     "    private void handle (RocketComponent component) {\n"
     "        if (" + ON.format("parts-detail-stage-selection") + " && component instanceof " + STAGE + "\n"
     "                && !stages.contains(((" + STAGE + ") component).getStageNumber())) {\n"
     "            goToStagesBelow(component);\n"
     "            return;\n"
     "        }\n"),
    (PARTS_DETAIL,
     "    protected void goDeep (final List<RocketComponent> theRc) {\n",
     "    private void goToStagesBelow (final RocketComponent component) {\n"
     "        level++;\n"
     "        for (RocketComponent child : component.getChildren()) {\n"
     "            if (child instanceof " + STAGE + ") {\n"
     "                handle(child);\n"
     "            } else {\n"
     "                goToStagesBelow(child);\n"
     "            }\n"
     "        }\n"
     "        level--;\n"
     "    }\n"
     "\n"
     "    protected void goDeep (final List<RocketComponent> theRc) {\n"),
    # Hook: the icon's component and its size in pixels.
    (PARTS_DETAIL,
     "                        im.scaleToFit(icon.getIconWidth() * 0.6f, icon.getIconHeight() * 0.6f);\n",
     "                        " + REC + ".icon(visitable, icon.getIconWidth(), icon.getIconHeight());\n"
     "                        im.scaleToFit(icon.getIconWidth() * 0.6f, icon.getIconHeight() * 0.6f);\n"),
]

EDITS = DESIGN_REPORT_EDITS + PARTS_DETAIL_EDITS


def copy_sources(openrocket):
    """Reads the sources of COPIES with their classes renamed; returns {copy file name: text}."""
    texts = {}
    for file_name, copy_name in COPIES:
        original_name = pathlib.PurePosixPath(file_name).name[:-len(".java")]
        text = (openrocket / PRINT / file_name).read_text(encoding="utf-8")
        if "\r" in text:
            sys.exit(f"error: {file_name} has CR line ends")
        # The class's name outside string literals.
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
    texts = copy_sources(openrocket)
    apply_edits(texts)
    for file_name, text in texts.items():
        (out / file_name).write_text(text, encoding="utf-8", newline="\n")
    lines = []
    for fix in FIXES:
        fields = [fix["id"], fix["bug"], fix["source"], fix["java"], fix["qtrocket"], fix["rule"]]
        for field in fields:
            if "\t" in field or "\n" in field:
                sys.exit(f"error: fix {fix['id']}: a tab or a line end in its texts")
        lines.append("\t".join(fields))
    (out / "fixes.txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    kept = []
    for case, text in KEPT:
        if "\t" in text or "\n" in text:
            sys.exit(f"error: kept {case}: a tab or a line end in its text")
        kept.append(case + "\t" + text)
    (out / "kept.txt").write_text("\n".join(kept) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
