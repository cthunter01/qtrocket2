#!/usr/bin/env python3
"""QtRocket's fixes of the defects of OpenRocket's Monte Carlo report, as edits of OpenRocket's own source (the
family monte-carlo-report; README.md, "The family monte-carlo-report").

The family pins what QtRocket prints: OpenRocket's Monte Carlo report and its charts, but where QtRocket fixes one of
six defects (FIXES below; none has a bug number yet, each is named by its marker). A fix is an exact edit of a copy
of OpenRocket's swing source at the goldens' commit (EDITS below: the text the edit replaces, how often it must occur
in the file at the time the edit is made, and its replacement), behind a switch,
printgoldens.PrintFixes.on("<switch>"), so that the generator can make OpenRocket's output (every switch off), each
fix alone and QtRocket's (every switch on) in one run. The edit is the rule.

The copy of the report also carries hooks (the edits marked "Hook": calls of printgoldens.MonteCarloReportRecorder),
which change nothing of what is written: which entry, landing body, flight branch and metric each chart's image is
of, and the refusal of a printed number whose rounding the last bits of the arithmetic could turn (a near tie), so
that no golden pins a digit that another platform's arithmetic may round the other way.

Run as a script, it copies OpenRocket's MonteCarloReport and MonteCarloReportCharts into OUT_DIR as
FixedMonteCarloReport and FixedMonteCarloReportCharts (in their own package, info.openrocket.swing.gui.print, so that
they compile against OpenRocket's classes beside the originals), applies the edits, and writes OUT_DIR/fixes.txt: one
line per fix, in FIXES' order, its switch, its marker, where OpenRocket does it, what Java does, what QtRocket does
and the rule, separated by tabs; and OUT_DIR/kept.txt: one line per entry of KEPT (what stays as OpenRocket has it),
the case that shows it, what shows it there and the text, separated by tabs.

usage: fixes.py OPENROCKET_DIR OUT_DIR
"""
import pathlib
import re
import sys

PRINT = "swing/src/main/java/info/openrocket/swing/gui/print"

# The copied sources: OpenRocket's file (relative to PRINT) and the copy's class name.
COPIES = [
    ("MonteCarloReport.java", "FixedMonteCarloReport"),
    ("MonteCarloReportCharts.java", "FixedMonteCarloReportCharts"),
]

ON = 'printgoldens.PrintFixes.on("{}")'
REC = "printgoldens.MonteCarloReportRecorder"

# Each fix: its switch, its marker (the defect has no bug number yet; the marker stays unbroken on its line, so
# that it is found when it gets one), where OpenRocket makes the defect, what Java does, what QtRocket does and the
# rule, stated exactly: parts M5 and M6 of Milestone 8 run 2 implement the rules in C++ (MonteCarloReportModel and
# MonteCarloReportCharts).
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
    {
        "id": "mc-report-landing-scale",
        "bug": "OpenRocket bug (to be numbered): The report's landing chart is not drawn to scale",
        "source": "MonteCarloReportCharts.java:118-162 (landingChart)",
        "java": "The chart sets no range: JFreeChart ranges its two axes each for itself over the points (their "
                "extremes and a margin of 5 %, the north axis with 0 in it, the east axis without it on purpose), "
                "and both fill the plot area. A metre to the east and a metre to the north have different lengths "
                "on the page: a round landing pattern is printed as a flat one, the ellipses' axes and the "
                "bearings of the table cannot be read off the chart, and the launch pad sits on the plot's edge "
                "when every landing lies on one side of it (no margin is added beyond 0). "
                "The results dialog fits its chart to scale (LandingDispersionResultsDialog.fitAxisRanges()).",
        "qtrocket": "The report's landing chart is drawn to scale, fitted as the results dialog fits its own.",
        "rule": "The home ranges, fitAxisRanges() before its aspect rule: of the points of every series the "
                "smallest and largest east and north, each begun at 0; each span the larger of 10 m (in the "
                "display unit) and 1.15 times largest less smallest; each range its span about the middle of "
                "smallest and largest. The chart records of this family hold these ranges. The chart is painted "
                "with an aspect ratio of 1: of the two spans the one too short for the plot area's width over "
                "its height is widened about its middle until a metre is as long on both axes (the rest of "
                "fitAxisRanges(), QtRocket's LandingDispersionPlotModel::fittedRanges()), which depends on the "
                "plot area and is not in the records.",
    },
    {
        "id": "mc-report-nominal-range",
        "bug": "OpenRocket bug (to be numbered): The Nominal line is off the report's histogram and box plot",
        "source": "MonteCarloReportCharts.java:240-286 (addMetricMarkers and addBoxMetricMarkers)",
        "java": "JFreeChart leaves the markers out of an automatic range (OpenRocket bug 159, which the results "
                "dialog has too): a nominal value outside the runs' values is not on the chart, while the legend "
                "below it still lists 'Nominal'.",
        "qtrocket": "The value axis of a metric's two charts holds the nominal value.",
        "rule": "With a finite nominal value the bounds the value axis is ranged over (the histogram's first bin's "
                "start and last bin's end; the box plot's whiskers' ends) are widened to hold it, and JFreeChart's "
                "own automatic range is taken of them: a margin of 5 % on both sides, at least 1e-8 wide, 0 not "
                "drawn in on purpose. The histogram's count axis is ranged over the widened value axis. Nothing "
                "changes when the nominal value lies within the bounds.",
    },
    {
        "id": "mc-report-chart-size",
        "bug": "OpenRocket bug (to be numbered): The report's charts have a fixed size and run off small or landscape pages",
        "source": "MonteCarloReport.java:238-263 (addChart and addMetricChartPair)",
        "java": "Every image is scaled into the same rectangle whatever the page: a landing chart into 520 by 430 "
                "points, the picture of a metric's two charts into 520 by 680. A page of A5 or A6 is narrower "
                "than 520 points and a landscape page of A4 lower than 618: the image runs over the page's edges "
                "and is cut there.",
        "qtrocket": "A chart is scaled into the page between its margins, at most to the size OpenRocket gives it.",
        "rule": "With W' and H' the page's width and height less its margins (36 points on each side): a landing "
                "chart is 1400 by 820 pixels fitted into min(520, W') by min(430, H' - 9) points, the picture of a "
                "metric's two charts (1400 by 1664 pixels, the gap of 24 between them included) into min(520, W') "
                "by min(680, H' - 9), the smaller of the two scales for both sides. The 9 points are half the "
                "leading of 18 the page's last text left, by which iText sets an image lower than what is above "
                "it. An image that does not fit what its page has left starts a new page, as iText itself does "
                "under PrintController's strict image sequence. On A4 and Letter portrait, and on every larger "
                "page, the sizes are OpenRocket's.",
    },
]

# What is kept as OpenRocket has it, without a switch: the case of the family that shows it, what shows it there
# (which the generator checks: "text <a text of the pages>", or "narrow box axis", a box plot whose value axis is
# shorter than 1e-7) and the text.
#  - A metric without a unit is labelled with empty parentheses: the label is the metric's name, ' (', the unit's
#    name and ')' (MonteCarloReport.java:225), and the unit of the Mach number is the coefficient's, whose name is
#    a zero width space, U+200B, which iText does not print: 'Maximum Mach number ()'.
#  - The box plot of a metric that has one value in every run has a value axis 1e-8 wide (JFreeChart's smallest
#    automatic range; its margins are a share of the values' spread, which is 0), on which every tick has the same
#    label; the histogram above it pads the value by 1 % (MonteCarloReportCharts.java:174-177). So has the results
#    dialog's.
KEPT = [
    ("junit-a4", "text Maximum Mach number ()",
     "A metric without a unit is labelled with empty parentheses: the maximum Mach number's unit has the name "
     "U+200B, a zero width space, which is not printed: 'Maximum Mach number ()'."),
    ("edge-constant-metric", "narrow box axis",
     "The box plot of a metric that has one value in every run has a value axis 1e-8 wide, JFreeChart's smallest "
     "automatic range, where the histogram above it pads the value by 1 %."),
]

REPORT = "FixedMonteCarloReport.java"
CHARTS = "FixedMonteCarloReportCharts.java"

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
    "\t/** Half the leading an image is set lower than what is above it by (mc-report-chart-size). */\n"
    "\tprivate static final float FIXED_IMAGE_DROP = 9;\n"
    "\n"
    "\t/**\n"
    "\t * Scales {@code image} into {@code maximumWidth} by {@code maximumHeight} points, or with the fix of the\n"
    "\t * charts' size into as much of them as the page has between its margins.\n"
    "\t */\n"
    "\tprivate void fixedScaleToFit(Image image, float maximumWidth, float maximumHeight) {\n"
    "\t\tif (" + ON.format("mc-report-chart-size") + ") {\n"
    "\t\t\tfloat width = document.getPageSize().getWidth() - document.leftMargin() - document.rightMargin();\n"
    "\t\t\tfloat height = document.getPageSize().getHeight() - document.topMargin() - document.bottomMargin();\n"
    "\t\t\timage.scaleToFit(Math.min(maximumWidth, width), Math.min(maximumHeight, height - FIXED_IMAGE_DROP));\n"
    "\t\t\treturn;\n"
    "\t\t}\n"
    "\t\timage.scaleToFit(maximumWidth, maximumHeight);\n"
    "\t}\n"
    "\n"
)

# The members the fixes add to FixedMonteCarloReportCharts.
CHART_MEMBERS = (
    "\t/**\n"
    "\t * Sets the axes of {@code plot} to the ranges of LandingDispersionResultsDialog.fitAxisRanges() before its\n"
    "\t * aspect rule (mc-report-landing-scale).\n"
    "\t */\n"
    "\tprivate static void fixedHomeRanges(XYPlot plot, XYSeriesCollection dataset, double minimumSpan) {\n"
    "\t\tdouble minimumEast = 0;\n"
    "\t\tdouble maximumEast = 0;\n"
    "\t\tdouble minimumNorth = 0;\n"
    "\t\tdouble maximumNorth = 0;\n"
    "\t\tfor (int series = 0; series < dataset.getSeriesCount(); series++) {\n"
    "\t\t\tfor (int item = 0; item < dataset.getItemCount(series); item++) {\n"
    "\t\t\t\tminimumEast = Math.min(minimumEast, dataset.getXValue(series, item));\n"
    "\t\t\t\tmaximumEast = Math.max(maximumEast, dataset.getXValue(series, item));\n"
    "\t\t\t\tminimumNorth = Math.min(minimumNorth, dataset.getYValue(series, item));\n"
    "\t\t\t\tmaximumNorth = Math.max(maximumNorth, dataset.getYValue(series, item));\n"
    "\t\t\t}\n"
    "\t\t}\n"
    "\t\tdouble eastSpan = Math.max(minimumSpan, (maximumEast - minimumEast) * 1.15);\n"
    "\t\tdouble northSpan = Math.max(minimumSpan, (maximumNorth - minimumNorth) * 1.15);\n"
    "\t\tdouble eastCenter = (minimumEast + maximumEast) / 2;\n"
    "\t\tdouble northCenter = (minimumNorth + maximumNorth) / 2;\n"
    "\t\tplot.getDomainAxis().setRange(eastCenter - eastSpan / 2, eastCenter + eastSpan / 2);\n"
    "\t\tplot.getRangeAxis().setRange(northCenter - northSpan / 2, northCenter + northSpan / 2);\n"
    "\t}\n"
    "\n"
    "\t/**\n"
    "\t * Sets {@code axis} of {@code plot} to JFreeChart's automatic range of its data and {@code nominal}\n"
    "\t * (mc-report-nominal-range): the range the same axis takes in a plot of the two bounds alone.\n"
    "\t */\n"
    "\tprivate static void fixedRangeWithNominal(org.jfree.chart.plot.ValueAxisPlot plot,\n"
    "\t\t\torg.jfree.chart.axis.ValueAxis axis, double nominal) {\n"
    "\t\torg.jfree.data.Range data = plot.getDataRange(axis);\n"
    "\t\tdouble[] bounds = { Math.min(data.getLowerBound(), nominal), Math.max(data.getUpperBound(), nominal) };\n"
    "\t\torg.jfree.data.xy.DefaultXYDataset dataset = new org.jfree.data.xy.DefaultXYDataset();\n"
    "\t\tdataset.addSeries(\"bounds\", new double[][] { bounds, { 0, 0 } });\n"
    "\t\torg.jfree.chart.axis.ValueAxis ranged;\n"
    "\t\ttry {\n"
    "\t\t\tranged = (org.jfree.chart.axis.ValueAxis) axis.clone();\n"
    "\t\t} catch (CloneNotSupportedException e) {\n"
    "\t\t\tthrow new IllegalStateException(e);\n"
    "\t\t}\n"
    "\t\tnew XYPlot(dataset, ranged, new org.jfree.chart.axis.NumberAxis(), new XYLineAndShapeRenderer());\n"
    "\t\taxis.setRange(ranged.getRange());\n"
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

    # mc-report-chart-size: a landing chart's image and a pair's.
    (REPORT,
     "\t\timage.scaleToFit(maximumWidth, 430);\n",
     1,
     "\t\tfixedScaleToFit(image, maximumWidth, 430);\n"),
    (REPORT,
     "\t\timage.scaleToFit(520, 680);\n",
     1,
     "\t\tfixedScaleToFit(image, 520, 680);\n"),
    # The copy of the report draws the copy's charts (every edit above names OpenRocket's class).
    (REPORT,
     "(MonteCarloReportCharts.",
     2,
     "(FixedMonteCarloReportCharts."),
    (REPORT,
     "\t\t\t\t\t\tMonteCarloReportCharts.",
     1,
     "\t\t\t\t\t\tFixedMonteCarloReportCharts."),

    (CHARTS,
     "\tstatic JFreeChart landingChart(",
     1,
     CHART_MEMBERS + "\tstatic JFreeChart landingChart("),
    # mc-report-landing-scale: the ranges of both axes.
    (CHARTS,
     "\t\tconfigureLandingRenderer((XYLineAndShapeRenderer) chart.getXYPlot().getRenderer(),\n",
     1,
     "\t\tif (" + ON.format("mc-report-landing-scale") + ") {\n"
     "\t\t\tfixedHomeRanges(chart.getXYPlot(), dataset, unit.toUnit(10));\n"
     "\t\t}\n"
     "\t\tconfigureLandingRenderer((XYLineAndShapeRenderer) chart.getXYPlot().getRenderer(),\n"),
    # mc-report-nominal-range: the histogram's value axis, and its count axis over it.
    (CHARTS,
     "\t\t\tplot.addDomainMarker(marker);\n",
     1,
     "\t\t\tplot.addDomainMarker(marker);\n"
     "\t\t\tif (" + ON.format("mc-report-nominal-range") + ") {\n"
     "\t\t\t\tfixedRangeWithNominal(plot, plot.getDomainAxis(), marker.getValue());\n"
     "\t\t\t\tplot.getRangeAxis().configure();\n"
     "\t\t\t}\n"),
    # mc-report-nominal-range: the box plot's value axis.
    (CHARTS,
     "\t\t\tplot.addRangeMarker(marker);\n",
     1,
     "\t\t\tplot.addRangeMarker(marker);\n"
     "\t\t\tif (" + ON.format("mc-report-nominal-range") + ") {\n"
     "\t\t\t\tfixedRangeWithNominal(plot, plot.getRangeAxis(), marker.getValue());\n"
     "\t\t\t}\n"),
]


def copy_sources(openrocket):
    """Reads the sources of COPIES with their classes renamed; returns {copy file name: text}."""
    texts = {}
    for file_name, copy_name in COPIES:
        original_name = pathlib.PurePosixPath(file_name).name[:-len(".java")]
        text = (openrocket / PRINT / file_name).read_text(encoding="utf-8")
        if "\r" in text:
            sys.exit(f"error: {file_name} has CR line ends")
        # The class's name outside string literals (MonteCarloReportData and, in the report, MonteCarloReportCharts
        # are other words).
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
    for case, evidence, text in KEPT:
        for field in (evidence, text):
            if "\t" in field or "\n" in field:
                sys.exit(f"error: kept {case}: a tab or a line end in its texts")
        kept.append(case + "\t" + evidence + "\t" + text)
    (out / "kept.txt").write_text("\n".join(kept) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
