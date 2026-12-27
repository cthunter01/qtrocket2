package info.openrocket.swing.gui.print;

import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.Iterator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import com.itextpdf.text.Document;
import com.itextpdf.text.Rectangle;
import com.itextpdf.text.Version;
import com.itextpdf.text.pdf.PdfBoolean;
import com.itextpdf.text.pdf.PdfName;
import com.itextpdf.text.pdf.PdfWriter;

import analysis.MonteCarloReportBridge;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.simulation.montecarlo.MonteCarloDistribution;
import info.openrocket.core.simulation.montecarlo.MonteCarloParameter;
import info.openrocket.core.simulation.montecarlo.MonteCarloResult;
import info.openrocket.core.util.TestRockets;
import info.openrocket.swing.gui.print.visitor.PageFitPrintStrategy;
import printgoldens.MonteCarloReportRecorder;
import printgoldens.PdfReadBack;
import printgoldens.PrintFixes;
import printgoldens.PrintJson;
import probe.DeterministicUuids;

/**
 * The family monte-carlo-report (README.md): what OpenRocket's Print design info prints as the Monte Carlo report,
 * read back from the PDF, with QtRocket's fixes of three OpenRocket bugs (fixes.py), for the scenario of
 * OpenRocket's MonteCarloReportTest, the four cases of tools/openrocket-analysis' family monte-carlo flown again,
 * and results made by hand (MonteCarloReportHandMade).
 *
 * <pre>
 * usage: MonteCarloReportGoldens REPO OUT WORK FIXES KEPT COMMIT BUILD_VERSION DIRTY example=NAME=FILE...
 * </pre>
 *
 * It writes into OUT: {@code <case>.json} per case and {@code manifest.json}.
 *
 * A case is written into memory as PrintController.print() writes it and read back with PdfReadBack; no window is
 * made. The class sits in OpenRocket's package of the report, whose charts are package-private (the charts' content
 * is recorded from here).
 */
public final class MonteCarloReportGoldens {

	/** The pixels of a chart's image and of the gap of a pair (MonteCarloReport's CHART_WIDTH, ...). */
	private static final int CHART_WIDTH = 1400;
	private static final int CHART_HEIGHT = 820;
	private static final int CHART_PAIR_GAP = 24;
	/** What an image is fitted into, in points: a landing chart (addChart()) and a pair (addMetricChartPair()). */
	private static final double CHART_MAXIMUM_WIDTH = 520;
	private static final double CHART_MAXIMUM_HEIGHT = 430;
	private static final double PAIR_MAXIMUM_HEIGHT = 680;

	/** The switch that changes no case: the generator's locale has Locale.ROOT's symbols. */
	private static final String LOCALE_SWITCH = "mc-report-locale";

	private static final Pattern TEXT = Pattern.compile("text x=(\\S+) y=(\\S+) w=(\\S+) size=(\\S+) mode=(\\d+)"
			+ "(?: stroke=(\\S+))? color=(\\d+),(\\d+),(\\d+) \"(.*)\"");
	private static final Pattern LINE = Pattern
			.compile("line x1=(\\S+) y1=(\\S+) x2=(\\S+) y2=(\\S+) w=(\\S+) color=(\\S+)");
	private static final Pattern IMAGE = Pattern.compile("image x=(\\S+) y=(\\S+) w=(\\S+) h=(\\S+)");
	private static final Pattern ESCAPE = Pattern.compile("\\\\u([0-9A-F]{4})");

	/** A fix (fixes.txt). */
	private record Fix(String id, String bug, String source, String java, String qtrocket, String rule) {
	}

	/** An entry of a case: its simulation, its result as the report prints it and as the file holds it. */
	private record Entry(Simulation simulation, MonteCarloResult result, Map<String, Object> embedded) {
	}

	/** A case: a report of entries and omitted simulations on a paper. */
	private record Case(String name, String kind, String about, PaperSize paper, List<Entry> entries,
			List<String> omitted) {
		String file() {
			return name + ".json";
		}

		Rectangle pageSize() {
			return PaperOrientation.PORTRAIT.orient(paper.getSize());
		}
	}

	/** One writing of a case: the PDF's pages read back and what the copy recorded (null for the original). */
	private record Written(List<PdfReadBack.Page> pages, MonteCarloReportRecorder recorder) {
		List<String> transcript() {
			List<String> out = new ArrayList<>();
			for (PdfReadBack.Page page : pages) {
				out.add("-- page " + page.number + " " + page.width + "x" + page.height + " " + page.rotation);
				out.addAll(page.lines);
			}
			return out;
		}
	}

	/** The pages of a writing as the files hold them, and its charts. */
	private record Pages(List<Object> pages, List<Object> charts) {
	}

	private MonteCarloReportGoldens() {
	}

	public static void main(String[] args) {
		// The simulation runner's and AWT's threads may outlive the work: the program ends itself.
		try {
			generate(args);
		} catch (Throwable e) {
			e.printStackTrace();
			System.err.flush();
			System.exit(1);
		}
		System.exit(0);
	}

	private static void generate(String[] args) throws Exception {
		Path repo = Path.of(args[0]);
		Path out = Path.of(args[1]);
		Path work = Path.of(args[2]);
		List<Fix> fixes = readFixes(Path.of(args[3]));
		List<String[]> kept = readKept(Path.of(args[4]));
		String commit = args[5];
		String buildVersion = args[6];
		boolean dirty = Boolean.parseBoolean(args[7]);

		DeterministicUuids.install();
		// One set-up for the flights and for the Swing report.
		MonteCarloReportBridge.bootstrap(repo, work);

		Map<String, String> exampleInputs = new HashMap<>();
		for (int i = 8; i < args.length; i++) {
			String[] fields = args[i].split("=", 3);
			if (fields.length != 3 || !fields[0].equals("example")) {
				throw new IllegalArgumentException("not an input: " + args[i]);
			}
			exampleInputs.put(Path.of(fields[2]).getFileName().toString(), fields[1]);
		}

		List<Case> cases = cases(repo, exampleInputs);
		Map<String, List<Object>> changed = new LinkedHashMap<>();
		for (Fix fix : fixes) {
			changed.put(fix.id(), PrintJson.array());
		}
		List<Object> caseList = PrintJson.array();
		Map<String, Map<String, Object>> files = new LinkedHashMap<>();
		for (Case c : cases) {
			Map<String, Object> file = caseFile(c, fixes, changed);
			MonteCarloReportRecorder.write(out.resolve(c.file()), file);
			files.put(c.name(), file);
			caseList.add(manifestCase(c, ((List<?>) file.get("pages")).size()));
			System.err.println("case " + c.name());
		}
		for (Fix fix : fixes) {
			boolean changes = !changed.get(fix.id()).isEmpty();
			if (fix.id().equals(LOCALE_SWITCH) && changes) {
				throw new IllegalStateException("the fix " + fix.id() + " changes " + changed.get(fix.id())
						+ ": the generator does not run under a locale with Locale.ROOT's symbols");
			}
			if (!fix.id().equals(LOCALE_SWITCH) && !changes) {
				throw new IllegalStateException("the fix " + fix.id() + " changes no case");
			}
		}
		for (String[] k : kept) {
			Map<String, Object> file = files.get(k[0]);
			if (file == null) {
				throw new IllegalStateException("kept.txt names the case " + k[0] + ", which is none");
			}
			if (!PrintJson.compact(file.get("pages")).contains("\"text\":\"Maximum Mach number ()\"")) {
				throw new IllegalStateException("the case " + k[0] + " does not show what is kept");
			}
		}

		MonteCarloReportRecorder.write(out.resolve("manifest.json"),
				manifest(commit, buildVersion, dirty, fixes, changed, kept, caseList));
	}

	// ---- the inputs ----

	private static List<Fix> readFixes(Path file) throws Exception {
		List<Fix> fixes = new ArrayList<>();
		for (String line : Files.readAllLines(file, StandardCharsets.UTF_8)) {
			String[] f = line.split("\t", -1);
			if (f.length != 6) {
				throw new IllegalArgumentException("not a line of fixes.txt: " + line);
			}
			fixes.add(new Fix(f[0], f[1], f[2], f[3], f[4], f[5]));
		}
		return fixes;
	}

	private static List<String[]> readKept(Path file) throws Exception {
		List<String[]> kept = new ArrayList<>();
		for (String line : Files.readAllLines(file, StandardCharsets.UTF_8)) {
			String[] f = line.split("\t", -1);
			if (f.length != 2) {
				throw new IllegalArgumentException("not a line of kept.txt: " + line);
			}
			kept.add(f);
		}
		return kept;
	}

	/** The family's cases: the JUnit test's scenario, the monte-carlo family's four, the hand-made ones. */
	private static List<Case> cases(Path repo, Map<String, String> exampleInputs) throws Exception {
		List<Case> cases = new ArrayList<>();

		// MonteCarloReportTest.writesConfigurationLandingAndMetricSections()'s simulation and settings, flown at the
		// stable options on one thread (the test flies at the default options, whose flights are not reproducible).
		String junit = "junit-a4";
		String junitAbout = "The scenario of OpenRocket's MonteCarloReportTest: TestRockets.makeEstesAlphaIII(), the "
				+ "simulation 'Report simulation' of the configuration TEST_FCID_0, 2 runs with the seed 1234 and a "
				+ "uniform wind direction uncertainty of 5 degrees, flown at the stable options (a time step of 0.01 s, "
				+ "no turbulence)";
		DeterministicUuids.reseed(junit);
		Simulation simulation = new Simulation(TestRockets.makeEstesAlphaIII());
		simulation.setName("Report simulation");
		simulation.setFlightConfigurationId(TestRockets.TEST_FCID_0);
		MonteCarloReportBridge.Flown flown = MonteCarloReportBridge.fly(junit, junitAbout, simulation, 2, 1234,
				MonteCarloParameter.WIND_DIRECTION, MonteCarloDistribution.UNIFORM, Math.toRadians(5));
		cases.add(new Case(junit, "junit", junitAbout, PaperSize.A4,
				List.of(new Entry(flown.simulation(), flown.result(), flown.embedded())), List.of()));
		System.err.println("flown " + junit);

		for (String name : MonteCarloReportBridge.goldenCaseNames()) {
			MonteCarloReportBridge.Flown golden = MonteCarloReportBridge.flyGoldenCase(repo, name, exampleInputs);
			cases.add(new Case(name, "monte-carlo", (String) golden.embedded().get("description"), PaperSize.LETTER,
					List.of(new Entry(golden.simulation(), golden.result(), golden.embedded())), List.of()));
			System.err.println("flown " + name);
		}

		for (MonteCarloReportHandMade.Case made : MonteCarloReportHandMade.cases()) {
			DeterministicUuids.reseed(made.name());
			List<Entry> entries = new ArrayList<>();
			for (MonteCarloReportHandMade.Entry entry : made.entries()) {
				Rocket rocket = TestRockets.makeEstesAlphaIII();
				Simulation handMade = new Simulation(rocket);
				handMade.setName(entry.simulation());
				handMade.setFlightConfigurationId(TestRockets.TEST_FCID_0);
				if (entry.configuration() != null) {
					rocket.getFlightConfiguration(TestRockets.TEST_FCID_0).setName(entry.configuration());
				}
				String embeddedName = made.name() + (entries.isEmpty() ? "" : "-" + (entries.size() + 1));
				entries.add(new Entry(handMade, entry.result(), MonteCarloReportBridge.embedded(embeddedName,
						made.about(), "", "", 0, handMade, entry.result())));
			}
			cases.add(new Case(made.name(), "hand-made", made.about(), PaperSize.A4, entries, made.omitted()));
		}
		return cases;
	}

	// ---- one writing ----

	/**
	 * Writes {@code c} as PrintController.print() writes it, with OpenRocket's own class ({@code original}) or with
	 * the copy under {@code switches}, and reads it back.
	 *
	 * @param record     whether the copy records its images
	 * @param drawCharts whether the copy draws its charts (an image of a chart's size otherwise)
	 */
	private static Written write(Case c, boolean original, Set<String> switches, boolean record, boolean drawCharts)
			throws Exception {
		List<MonteCarloReportData.Entry> entries = new ArrayList<>();
		for (Entry entry : c.entries()) {
			entries.add(new MonteCarloReportData.Entry(entry.simulation(), entry.result()));
		}
		MonteCarloReportData monteCarloReportData = new MonteCarloReportData(entries, c.omitted());
		ByteArrayOutputStream bytes = new ByteArrayOutputStream(1 << 16);
		MonteCarloReportRecorder recorder = null;
		PrintFixes.set(switches);
		MonteCarloReportRecorder.setDrawsCharts(drawCharts);
		try {
			if (record) {
				recorder = MonteCarloReportRecorder.begin();
			}
			// PrintController.print(), line for line, for the one printable.
			Document idoc = new Document(c.pageSize());
			PdfWriter writer = PdfWriter.getInstance(idoc, bytes);
			writer.setStrictImageSequence(true);
			writer.addViewerPreference(PdfName.PRINTSCALING, PdfName.NONE);
			writer.addViewerPreference(PdfName.PICKTRAYBYPDFSIZE, PdfBoolean.PDFTRUE);
			idoc.open();
			PageFitPrintStrategy pageFitPrint = new PageFitPrintStrategy(idoc, writer);
			if (original) {
				new MonteCarloReport(idoc, writer, monteCarloReportData).writeToDocument();
			} else {
				new FixedMonteCarloReport(idoc, writer, monteCarloReportData).writeToDocument();
			}
			idoc.newPage();
			pageFitPrint.writeToDocument();
			idoc.newPage();
			if (writer.getCurrentDocumentSize() <= 140) {
				writer.setPageEmpty(false);
			}
			writer.close();
			idoc.close();
		} finally {
			MonteCarloReportRecorder.end();
			MonteCarloReportRecorder.setDrawsCharts(true);
			PrintFixes.set(Set.of());
		}
		return new Written(PdfReadBack.pages(bytes.toByteArray()), recorder);
	}

	// ---- a case's file ----

	/**
	 * The file of {@code c}: its inputs, its pages with every fix on (QtRocket's), OpenRocket's own where a fix
	 * changes them (javaPages) and which fixes do (fixes).
	 */
	private static Map<String, Object> caseFile(Case c, List<Fix> fixes, Map<String, List<Object>> changed)
			throws Exception {
		// The copy with every switch off writes what OpenRocket's class writes.
		Written original = write(c, true, Set.of(), false, true);
		Written java = write(c, false, Set.of(), true, true);
		requireSame(c, "the copy with every switch off", original.transcript(), java.transcript());
		Pages javaPages = pages(c, java);
		String javaText = PrintJson.compact(javaPages.pages());

		Set<String> all = new TreeSet<>();
		for (Fix fix : fixes) {
			all.add(fix.id());
		}
		Pages fixedPages = pages(c, write(c, false, all, true, false));
		String fixedText = PrintJson.compact(fixedPages.pages());
		if (!PrintJson.compact(fixedPages.charts()).equals(PrintJson.compact(javaPages.charts()))) {
			throw new IllegalStateException(c.file() + ": the fixes change the charts");
		}

		// A fix changes the case when its switch alone changes OpenRocket's pages. One that does so only together
		// with another (turned off alone, it changes QtRocket's pages) is refused.
		List<Object> caseFixes = PrintJson.array();
		for (Fix fix : fixes) {
			String alone = PrintJson.compact(pages(c, write(c, false, Set.of(fix.id()), true, false)).pages());
			if (!alone.equals(javaText)) {
				caseFixes.add(fix.id());
				changed.get(fix.id()).add(c.name());
			} else if (!fixedText.equals(javaText)) {
				Set<String> others = new TreeSet<>(all);
				others.remove(fix.id());
				String without = PrintJson.compact(pages(c, write(c, false, others, true, false)).pages());
				if (!without.equals(fixedText)) {
					throw new IllegalStateException(c.file() + ": " + fix.id()
							+ " changes the case only together with another fix: change the case");
				}
			}
		}
		if (caseFixes.isEmpty() != fixedText.equals(javaText)) {
			throw new IllegalStateException(c.file() + ": changed by the fixes together, by none alone");
		}

		Map<String, Object> m = PrintJson.object();
		m.put("case", c.name());
		m.put("kind", c.kind());
		m.put("about", c.about());
		m.put("paper", c.paper().name());
		m.put("orientation", PaperOrientation.PORTRAIT.name());
		m.put("pageSize", pageSize(c));
		m.put("fixes", caseFixes);
		m.put("omitted", new ArrayList<Object>(c.omitted()));
		List<Object> entries = PrintJson.array();
		for (Entry entry : c.entries()) {
			Map<String, Object> e = PrintJson.object();
			e.put("simulation", entry.simulation().getName());
			e.put("configuration", entry.simulation().getActiveConfiguration().getName());
			e.put("elapsedMillis", entry.result().getElapsedMillis());
			e.put("result", entry.embedded());
			entries.add(e);
		}
		m.put("entries", entries);
		m.put("charts", fixedPages.charts());
		m.put("pages", fixedPages.pages());
		if (!caseFixes.isEmpty()) {
			m.put("javaPages", javaPages.pages());
		}
		return m;
	}

	private static Map<String, Object> pageSize(Case c) {
		Rectangle size = c.pageSize();
		Map<String, Object> m = PrintJson.object();
		m.put("width", (double) size.getWidth());
		m.put("height", (double) size.getHeight());
		m.put("rotation", size.getRotation());
		return m;
	}

	private static void requireSame(Case c, String what, List<String> expected, List<String> actual) {
		if (expected.equals(actual)) {
			return;
		}
		int i = 0;
		while (i < expected.size() && i < actual.size() && expected.get(i).equals(actual.get(i))) {
			i++;
		}
		throw new IllegalStateException(c.file() + ": " + what + " differs from OpenRocket's at line " + i + ":\n  "
				+ (i < expected.size() ? expected.get(i) : "(end)") + "\n  "
				+ (i < actual.size() ? actual.get(i) : "(end)"));
	}

	// ---- the pages ----

	/**
	 * The pages of {@code written} as the files hold them (texts, lines and boxes in PrintItem's frame) and its
	 * charts, in the order the report adds them: an image is a landing chart's box, or the two boxes of a pair, the
	 * histogram above the box plot.
	 */
	private static Pages pages(Case c, Written written) {
		Iterator<MonteCarloReportRecorder.Image> images = written.recorder().images().iterator();
		List<Object> charts = PrintJson.array();
		List<Object> pages = PrintJson.array();
		for (PdfReadBack.Page page : written.pages()) {
			Rectangle size = c.pageSize();
			if (page.width != size.getWidth() || page.height != size.getHeight()
					|| page.rotation != size.getRotation()) {
				throw new IllegalStateException(c.file() + ": page " + page.number + " is " + page.width + " x "
						+ page.height + " turned by " + page.rotation);
			}
			List<Object> texts = PrintJson.array();
			List<Object> lines = PrintJson.array();
			List<Object> boxes = PrintJson.array();
			for (String line : page.lines) {
				Matcher text = TEXT.matcher(line);
				Matcher stroke = LINE.matcher(line);
				Matcher image = IMAGE.matcher(line);
				if (text.matches()) {
					texts.add(text(c, text));
				} else if (stroke.matches()) {
					if (!stroke.group(6).equals("0,0,0")) {
						throw new IllegalStateException(c.file() + ": a line that is not black: " + line);
					}
					Map<String, Object> l = PrintJson.object();
					l.put("x1", Double.parseDouble(stroke.group(1)));
					l.put("y1", Double.parseDouble(stroke.group(2)));
					l.put("x2", Double.parseDouble(stroke.group(3)));
					l.put("y2", Double.parseDouble(stroke.group(4)));
					l.put("width", Double.parseDouble(stroke.group(5)));
					lines.add(l);
				} else if (image.matches()) {
					if (!images.hasNext()) {
						throw new IllegalStateException(c.file() + ": an image without a chart: " + line);
					}
					chartBoxes(c, images.next(), Double.parseDouble(image.group(1)),
							Double.parseDouble(image.group(2)), Double.parseDouble(image.group(3)),
							Double.parseDouble(image.group(4)), charts, boxes);
				} else {
					throw new IllegalStateException(c.file() + ": page " + page.number + " holds " + line);
				}
			}
			Map<String, Object> p = PrintJson.object();
			p.put("texts", texts);
			p.put("lines", lines);
			p.put("boxes", boxes);
			pages.add(p);
		}
		if (images.hasNext()) {
			throw new IllegalStateException(c.file() + ": a chart without an image");
		}
		return new Pages(pages, charts);
	}

	/**
	 * Adds the chart or the two charts of {@code recorded} to {@code charts} and their boxes to {@code boxes}: the
	 * image read back at (x, y), {@code width} by {@code height}, must be the image the report made, fitted. A box
	 * has the size the fit gives exactly (520 by 304.571...), where the image was read back (to a hundredth).
	 */
	private static void chartBoxes(Case c, MonteCarloReportRecorder.Image recorded, double x, double y, double width,
			double height, List<Object> charts, List<Object> boxes) {
		double pixelHeight = recorded.isPair() ? 2 * CHART_HEIGHT + CHART_PAIR_GAP : CHART_HEIGHT;
		double scale = Math.min(CHART_MAXIMUM_WIDTH / CHART_WIDTH,
				(recorded.isPair() ? PAIR_MAXIMUM_HEIGHT : CHART_MAXIMUM_HEIGHT) / pixelHeight);
		if (Math.abs(width - scale * CHART_WIDTH) > 0.01 || Math.abs(height - scale * pixelHeight) > 0.01) {
			throw new IllegalStateException(c.file() + ": an image of " + width + " x " + height + ", not of "
					+ scale * CHART_WIDTH + " x " + scale * pixelHeight);
		}
		double chartWidth = scale * CHART_WIDTH;
		double chartHeight = scale * CHART_HEIGHT;
		if (!recorded.isPair()) {
			Map<String, Object> chart = PrintJson.object();
			chart.put("kind", "LANDING");
			chart.put("entry", recorded.entry());
			chart.put("body", recorded.id());
			boxes.add(chartBox(charts.size(), x, y, chartWidth, chartHeight));
			charts.add(chart);
			return;
		}
		// The pair's image holds the histogram, the gap and the box plot, one below the other.
		double second = scale * (CHART_HEIGHT + CHART_PAIR_GAP);
		for (String kind : List.of("HISTOGRAM", "BOX_PLOT")) {
			Map<String, Object> chart = PrintJson.object();
			chart.put("kind", kind);
			chart.put("entry", recorded.entry());
			chart.put("branch", recorded.id());
			chart.put("metric", recorded.metric());
			boxes.add(chartBox(charts.size(), x, kind.equals("HISTOGRAM") ? y : y + second, chartWidth, chartHeight));
			charts.add(chart);
		}
	}

	private static Map<String, Object> chartBox(int chart, double x, double y, double width, double height) {
		Map<String, Object> b = PrintJson.object();
		b.put("kind", "chart");
		b.put("x", x);
		b.put("y", y);
		b.put("width", width);
		b.put("height", height);
		b.put("chart", chart);
		return b;
	}

	/** A text run: where its baseline starts, its width, its size, whether it is bold, its colour and the text. */
	private static Map<String, Object> text(Case c, Matcher text) {
		double size = Double.parseDouble(text.group(4));
		int mode = Integer.parseInt(text.group(5));
		// iText draws the bold face of a font that has none by stroking the glyphs with a line of size / 30.
		boolean bold = mode == 2;
		if (mode != 0 && mode != 2 || bold && Math.abs(Double.parseDouble(text.group(6)) - size / 30) > 0.0005) {
			throw new IllegalStateException(c.file() + ": a text in another mode: " + text.group());
		}
		Map<String, Object> t = PrintJson.object();
		t.put("text", unescape(text.group(10)));
		t.put("x", Double.parseDouble(text.group(1)));
		t.put("y", Double.parseDouble(text.group(2)));
		t.put("width", Double.parseDouble(text.group(3)));
		t.put("size", size);
		t.put("bold", bold);
		t.put("color", PrintJson.list(Integer.parseInt(text.group(7)), Integer.parseInt(text.group(8)),
				Integer.parseInt(text.group(9))));
		return t;
	}

	/** The text of a PdfReadBack line: its {@code \}{@code uXXXX} escapes as characters. */
	private static String unescape(String escaped) {
		Matcher m = ESCAPE.matcher(escaped);
		StringBuilder sb = new StringBuilder();
		while (m.find()) {
			m.appendReplacement(sb, Matcher.quoteReplacement(String.valueOf((char) Integer.parseInt(m.group(1), 16))));
		}
		m.appendTail(sb);
		return sb.toString();
	}

	// ---- the manifest ----

	private static Map<String, Object> manifestCase(Case c, int pages) {
		Map<String, Object> m = PrintJson.object();
		m.put("name", c.name());
		m.put("kind", c.kind());
		m.put("about", c.about());
		m.put("paper", c.paper().name());
		m.put("orientation", PaperOrientation.PORTRAIT.name());
		m.put("entries", c.entries().size());
		m.put("omitted", c.omitted().size());
		m.put("file", c.file());
		m.put("pages", pages);
		return m;
	}

	private static Map<String, Object> manifest(String commit, String buildVersion, boolean dirty, List<Fix> fixes,
			Map<String, List<Object>> changed, List<String[]> kept, List<Object> cases) {
		Map<String, Object> m = PrintJson.object();
		m.put("family", "monte-carlo-report");
		Map<String, Object> openrocket = PrintJson.object();
		openrocket.put("commit", commit);
		openrocket.put("buildVersion", buildVersion);
		openrocket.put("dirty", dirty);
		m.put("openrocket", openrocket);
		m.put("itext", Version.getInstance().getRelease());
		Map<String, Object> constants = PrintJson.object();
		constants.put("chartPixelWidth", CHART_WIDTH);
		constants.put("chartPixelHeight", CHART_HEIGHT);
		constants.put("chartPairGapPixels", CHART_PAIR_GAP);
		constants.put("chartMaximumWidth", CHART_MAXIMUM_WIDTH);
		constants.put("chartMaximumHeight", CHART_MAXIMUM_HEIGHT);
		constants.put("pairMaximumHeight", PAIR_MAXIMUM_HEIGHT);
		constants.put("nearTie", MonteCarloReportRecorder.NEAR_TIE);
		m.put("constants", constants);
		List<Object> papers = PrintJson.array();
		for (PaperSize size : PaperSize.values()) {
			Map<String, Object> p = PrintJson.object();
			p.put("name", size.name());
			p.put("width", (double) size.getSize().getWidth());
			p.put("height", (double) size.getSize().getHeight());
			papers.add(p);
		}
		m.put("papers", papers);
		List<Object> fixList = PrintJson.array();
		for (Fix fix : fixes) {
			Map<String, Object> f = PrintJson.object();
			f.put("switch", fix.id());
			f.put("bug", fix.bug());
			f.put("source", fix.source());
			f.put("java", fix.java());
			f.put("qtrocket", fix.qtrocket());
			f.put("rule", fix.rule());
			f.put("cases", changed.get(fix.id()));
			fixList.add(f);
		}
		m.put("toolFixes", fixList);
		List<Object> keptList = PrintJson.array();
		for (String[] k : kept) {
			Map<String, Object> e = PrintJson.object();
			e.put("case", k[0]);
			e.put("kept", k[1]);
			keptList.add(e);
		}
		m.put("kept", keptList);
		m.put("cases", cases);
		return m;
	}
}
