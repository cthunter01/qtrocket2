#!/usr/bin/env python3
"""QtRocket's fixes of the defects of OpenRocket's Monte Carlo report, as edits of OpenRocket's own source (the
family monte-carlo-report; README.md, "The family monte-carlo-report").

The family pins what QtRocket prints: OpenRocket's Monte Carlo report, but where QtRocket fixes one of three defects
(FIXES below; none has a bug number yet, each is named by its marker). A fix is an exact edit of a copy of
OpenRocket's swing source at the goldens' commit (EDITS below: the text the edit replaces, how often it must occur
in the file at the time the edit is made, and its replacement), behind a switch,
printgoldens.PrintFixes.on("<switch>"), so that the generator can make OpenRocket's output (every switch off), each
fix alone and QtRocket's (every switch on) in one run. The edit is the rule.

The copy also carries hooks (the edits marked "Hook": calls of printgoldens.MonteCarloReportRecorder), which change
nothing of what is written: which entry, landing body, flight branch and metric each chart's image is of, and the
refusal of a printed number whose rounding the last bits of the arithmetic could turn (a near tie), so that no
golden pins a digit that another platform's arithmetic may round the other way.

Run as a script, it copies OpenRocket's MonteCarloReport into OUT_DIR as FixedMonteCarloReport (in its own package,
info.openrocket.swing.gui.print, so that it compiles against OpenRocket's classes beside the original), applies the
edits, and writes OUT_DIR/fixes.txt: one line per fix, in FIXES' order, its switch, its marker, where OpenRocket
does it, what Java does, what QtRocket does and the rule, separated by tabs; and OUT_DIR/kept.txt: one line per
entry of KEPT (what stays as OpenRocket has it), the case that shows it and the text, separated by a tab.

usage: fixes.py OPENROCKET_DIR OUT_DIR
"""
import pathlib
import re
import sys

PRINT = "swing/src/main/java/info/openrocket/swing/gui/print"

# The copied source: OpenRocket's file (relative to PRINT) and the copy's class name.
COPIES = [
    ("MonteCarloReport.java", "FixedMonteCarloReport"),
]

ON = 'printgoldens.PrintFixes.on("{}")'
REC = "printgoldens.MonteCarloReportRecorder"

# Each fix: its switch, its marker (the defect has no bug number yet; the marker stays unbroken on its line, so
# that it is found when it gets one), where OpenRocket makes the defect, what Java does, what QtRocket does and the
# rule, stated exactly: part M5 of Milestone 8 run 2 implements the rules in C++ (MonteCarloReportModel).
FIXES = [
    {
        "id": "mc-report-empty-table",
        "bug": "OpenRocket bug (to be numbered): A table without a body row is not printed",
        "source": "MonteCarloReport.java:123-140 (writeSimulationOverview) and :203-236 (addMetricSummary)",
        "java": "The outcomes table of a result without a landing body and a flight branch, and the metrics table "
                "of a flight branch none of whose metrics has a value, hold their header row alone, and iText "
                "does not print a table that has no row but its header rows: the subheading 'Trajectory outcomes' "
                "and the heading 'Flight metrics - <branch>' stand over nothing.",
        "qtrocket": "Such a table is printed with one row that says why it has no other.",
        "rule": "The outcomes table of a result that has neither a landing body nor a flight branch gets one body "
                "cell over its 4 columns with the text 'No landing body or flight branch was observed.' "
                "(QtRocket's own); the metrics table of a branch without a metric that has a value gets one body "
                "cell over its 8 columns with the text of LandingDispersionResultsDlg.metrics.noMetric, 'No "
                "flight metric available'. A body cell: SMALL, no border, padding 3, aligned left.",
    },
    {
        "id": "mc-report-locale",
        "bug": "OpenRocket bug (to be numbered): The report's numbers follow the JVM's locale",
        "source": "MonteCarloReport.java:49 (NUMBER_FORMAT)",
        "java": "new DecimalFormat(\"0.###\") takes the decimal separator of the JVM's default locale: a report "
                "printed under a German locale holds '1,5 s' beside the units' own texts, which OpenRocket "
                "formats with a point.",
        "qtrocket": "The report's numbers have a point as their decimal separator in every locale.",
        "rule": "Every number of the report that Java formats with NUMBER_FORMAT is formatted with the pattern "
                "0.### and Locale.ROOT's symbols (QtRocket's util/DecimalFormat, which has no locale). The "
                "generator runs in en_US, whose symbols are the same: the switch changes no case of the family.",
    },
    {
        "id": "mc-report-degrees",
        "bug": "OpenRocket bug (to be numbered): Degrees are printed two ways in one report",
        "source": "MonteCarloReport.java:302-304 (format) against :171, :177 and :185 (the bearings)",
        "java": "format() puts a blank between a number and every unit's name, so that the spread of an angle is "
                "'5 \u00b0', while the bearings of the same report are written as the number with '\u00b0' right "
                "after it, '5\u00b0', as OpenRocket's degree unit itself prints (Unit.hasSpace() is false for "
                "it).",
        "qtrocket": "A number and its unit are separated as the unit says: degrees follow their number without a "
                    "blank everywhere in the report.",
        "rule": "format(value, unit) is the number, then, unless the unit's name is blank, a blank where "
                "Unit.hasSpace() is true and the unit's name: '5\u00b0', '1.25 m/s'.",
    },
]

# What is kept as OpenRocket has it, without a switch (a case of the family shows each):
#  - A metric without a unit is labelled with empty parentheses: the label is the metric's name, ' (', the unit's
#    name and ')' (MonteCarloReport.java:225), and the unit of the Mach number is the coefficient's, whose name is
#    a zero width space, U+200B, which iText does not print: 'Maximum Mach number ()'.
KEPT = [
    ("junit-a4",
     "A metric without a unit is labelled with empty parentheses: the maximum Mach number's unit has the name "
     "U+200B, a zero width space, which is not printed: 'Maximum Mach number ()'."),
]

REPORT = "FixedMonteCarloReport.java"

# The members the fixes add to FixedMonteCarloReport.
MEMBERS = (
    "\t/** NUMBER_FORMAT with the symbols of no locale (mc-report-locale). */\n"
    "\tprivate static final DecimalFormat FIXED_NUMBER_FORMAT = new DecimalFormat(\"0.###\",\n"
    "\t\t\tjava.text.DecimalFormatSymbols.getInstance(java.util.Locale.ROOT));\n"
    "\n"
    "\t/**\n"
    "\t * A number as the report prints it: NUMBER_FORMAT's text, or with the fix of the locale the same text in\n"
    "\t * every locale. The recorder refuses a value whose third decimal a last bit could round the other way.\n"
    "\t */\n"
    "\tprivate static String fixedNumber(double value) {\n"
    "\t\t" + REC + ".number(value);\n"
    "\t\treturn (" + ON.format("mc-report-locale") + " ? FIXED_NUMBER_FORMAT : NUMBER_FORMAT).format(value);\n"
    "\t}\n"
    "\n"
)

# (file, the text replaced, how often it occurs, the replacement), applied in this order.
EDITS = [
    # mc-report-locale and Hook (the near ties): every number the report formats goes through fixedNumber().
    (REPORT,
     "NUMBER_FORMAT.format(",
     8,
     "fixedNumber("),
    (REPORT,
     "\tprivate static final int CHART_PAIR_GAP = 24;\n"
     "\n",
     1,
     "\tprivate static final int CHART_PAIR_GAP = 24;\n"
     "\n" + MEMBERS),

    # mc-report-degrees: the blank between a number and its unit only where the unit has one.
    (REPORT,
     "\t\treturn fixedNumber(value) + (unit.getUnit().isBlank() ? \"\" : \" \" + unit.getUnit());\n",
     1,
     "\t\tif (" + ON.format("mc-report-degrees") + ") {\n"
     "\t\t\treturn fixedNumber(value)\n"
     "\t\t\t\t\t+ (unit.getUnit().isBlank() ? \"\" : (unit.hasSpace() ? \" \" : \"\") + unit.getUnit());\n"
     "\t\t}\n"
     "\t\treturn fixedNumber(value) + (unit.getUnit().isBlank() ? \"\" : \" \" + unit.getUnit());\n"),

    # mc-report-empty-table: the outcomes table of a result without a landing body and a flight branch.
    (REPORT,
     "\t\tdocument.add(outcomes);\n",
     1,
     "\t\tif (" + ON.format("mc-report-empty-table") + " && result.getLandingBodies().isEmpty()\n"
     "\t\t\t\t&& result.getFlightBranches().isEmpty()) {\n"
     "\t\t\tPdfPCell none = bodyCell(\"No landing body or flight branch was observed.\");\n"
     "\t\t\tnone.setColspan(4);\n"
     "\t\t\toutcomes.addCell(none);\n"
     "\t\t}\n"
     "\t\tdocument.add(outcomes);\n"),
    # mc-report-empty-table: the metrics table of a branch without a metric that has a value.
    (REPORT,
     "\t\tdocument.add(metrics);\n"
     "\t\treturn available;\n",
     1,
     "\t\tif (" + ON.format("mc-report-empty-table") + " && available.isEmpty()) {\n"
     "\t\t\tPdfPCell none = bodyCell(trans.get(\"LandingDispersionResultsDlg.metrics.noMetric\"));\n"
     "\t\t\tnone.setColspan(8);\n"
     "\t\t\tmetrics.addCell(none);\n"
     "\t\t}\n"
     "\t\tdocument.add(metrics);\n"
     "\t\treturn available;\n"),

    # Hook: the entry whose sections follow.
    (REPORT,
     "\t\t\tEntry entry = data.entries().get(index);\n",
     1,
     "\t\t\tEntry entry = data.entries().get(index);\n"
     "\t\t\t" + REC + ".entry(index);\n"),
    # Hook: a landing chart's image is of this body.
    (REPORT,
     "\t\t\taddChart(MonteCarloReportCharts.landingChart(simulation.getName(), result, body), 520);\n",
     1,
     "\t\t\t" + REC + ".landingChart(body.bodyId());\n"
     "\t\t\taddChart(MonteCarloReportCharts.landingChart(simulation.getName(), result, body), 520);\n"),
    # Hook: a chart pair's image is of this branch and metric, the histogram above the box plot.
    (REPORT,
     "\t\t\t\taddMetricChartPair(MonteCarloReportCharts.histogramChart(result, branch, metric),\n",
     1,
     "\t\t\t\t" + REC + ".metricChartPair(branch.branchId(), metric.name());\n"
     "\t\t\t\taddMetricChartPair(MonteCarloReportCharts.histogramChart(result, branch, metric),\n"),
    # Hook: a pass that only asks whether a switch changes the pages draws no chart: an image of the same size.
    (REPORT,
     "\t\tImage image = chartImage(chart);\n",
     1,
     "\t\tImage image = " + REC + ".drawsCharts() ? chartImage(chart)\n"
     "\t\t\t\t: imageFromBufferedImage(new BufferedImage(CHART_WIDTH, CHART_HEIGHT, BufferedImage.TYPE_INT_RGB));\n"),
    (REPORT,
     "\t\tBufferedImage histogramImage = histogram.createBufferedImage(CHART_WIDTH, CHART_HEIGHT);\n"
     "\t\tBufferedImage boxPlotImage = boxPlot.createBufferedImage(CHART_WIDTH, CHART_HEIGHT);\n",
     1,
     "\t\tBufferedImage histogramImage = " + REC + ".drawsCharts()\n"
     "\t\t\t\t? histogram.createBufferedImage(CHART_WIDTH, CHART_HEIGHT)\n"
     "\t\t\t\t: new BufferedImage(CHART_WIDTH, CHART_HEIGHT, BufferedImage.TYPE_INT_RGB);\n"
     "\t\tBufferedImage boxPlotImage = " + REC + ".drawsCharts()\n"
     "\t\t\t\t? boxPlot.createBufferedImage(CHART_WIDTH, CHART_HEIGHT)\n"
     "\t\t\t\t: new BufferedImage(CHART_WIDTH, CHART_HEIGHT, BufferedImage.TYPE_INT_RGB);\n"),
]


def copy_sources(openrocket):
    """Reads the sources of COPIES with their classes renamed; returns {copy file name: text}."""
    texts = {}
    for file_name, copy_name in COPIES:
        original_name = pathlib.PurePosixPath(file_name).name[:-len(".java")]
        text = (openrocket / PRINT / file_name).read_text(encoding="utf-8")
        if "\r" in text:
            sys.exit(f"error: {file_name} has CR line ends")
        # The class's name outside string literals (MonteCarloReportData and MonteCarloReportCharts are other
        # words).
        parts = re.split(r'("(?:[^"\\\n]|\\.)*")', text)
        renamed = "".join(part if i % 2 else re.sub(r"\b" + re.escape(original_name) + r"\b", copy_name, part)
                          for i, part in enumerate(parts))
        texts[copy_name + ".java"] = renamed
    return texts


def apply_edits(texts):
    for file_name, old, expected, new in EDITS:
        text = texts[file_name]
        count = text.count(old)
        if count != expected:
            sys.exit(f"error: {file_name}: the text an edit replaces occurs {count} times, not {expected}:\n{old}")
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
