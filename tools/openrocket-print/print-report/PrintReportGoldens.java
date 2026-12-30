package printgoldens;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Collection;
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

import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.StorageOptions;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.file.openrocket.OpenRocketSaver;
import info.openrocket.core.logging.ErrorSet;
import info.openrocket.core.logging.WarningSet;
import info.openrocket.core.preset.ComponentPreset;
import info.openrocket.core.preset.xml.OpenRocketComponentLoader;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.print.DesignReport;
import info.openrocket.swing.gui.print.FixedDesignReport;
import info.openrocket.swing.gui.print.PaperOrientation;
import info.openrocket.swing.gui.print.PaperSize;
import info.openrocket.swing.gui.print.PrintUnit;
import info.openrocket.swing.gui.print.visitor.FixedPartsDetailVisitorStrategy;
import info.openrocket.swing.gui.print.visitor.PageFitPrintStrategy;
import info.openrocket.swing.gui.print.visitor.PartsDetailVisitorStrategy;
import info.openrocket.swing.gui.util.SwingPreferences;
import probe.DeterministicUuids;

/**
 * The family print-report (README.md): what OpenRocket's Print design info prints as the design report and the
 * parts detail, read back from the PDF, with QtRocket's fixes of seven OpenRocket bugs (fixes.py), for the 16
 * examples and the family's synthetic designs.
 *
 * <pre>
 * usage: PrintReportGoldens REPO OUT WORK FIXES KEPT COMMIT BUILD_VERSION DIRTY example=NAME=FILE...
 * </pre>
 *
 * It writes into OUT: {@code designs/<name>.ork} (the synthetic designs, OpenRocketSaver's XML with their
 * simulations' data), {@code <kind>-<case>.json} per case and {@code manifest.json}.
 *
 * A case is written into memory as PrintController.print() writes it and read back with PdfReadBack; no flight is
 * flown (the design report with runOutOfDateSims false, the design view's background flight off), no window is
 * made, and every writing takes a document loaded anew, as printing changes it.
 */
public final class PrintReportGoldens {

	private static final String FAMILY = "tests/data/goldens/print/print-report/";
	private static final String DESIGN_REPORT = "design-report";
	private static final String PARTS_DETAIL = "parts-detail";

	/** A paper in an orientation and the end of the names of the cases on it. */
	private record Paper(String suffix, PaperSize size, PaperOrientation orientation) {
	}

	/** The papers beside Letter portrait, of the examples VARIED and of the parts detail's synthetic design. */
	private static final List<Paper> PAPERS = List.of(new Paper("-a5", PaperSize.A5, PaperOrientation.PORTRAIT),
			new Paper("-letter-landscape", PaperSize.LETTER, PaperOrientation.LANDSCAPE),
			new Paper("-a4-landscape", PaperSize.A4, PaperOrientation.LANDSCAPE),
			new Paper("-a5-landscape", PaperSize.A5, PaperOrientation.LANDSCAPE));

	/** The examples whose design report is also printed on the other papers and with a turned figure. */
	private static final List<String> VARIED = List.of("example-a-simple-model-rocket",
			"example-three-stage-low-power-rocket", "example-parallel-booster-staging");

	/** The example of the case parts-presets, and the file of OpenRocket's presets it refers to. */
	private static final String PRESETS_EXAMPLE = "example-pods-powered-with-recovery-deployment";
	private static final String PRESETS_FILE = "data/components/database/estes_classic.orc";

	/** The scale of an icon of the parts detail (PartsDetailVisitorStrategy.iconToImage()). */
	private static final double ICON_SCALE = 0.6;

	private static final Pattern TEXT = Pattern.compile("text x=(\\S+) y=(\\S+) w=(\\S+) size=(\\S+) mode=(\\d+)"
			+ "(?: stroke=(\\S+))? color=(\\d+),(\\d+),(\\d+) \"(.*)\"");
	private static final Pattern LINE = Pattern
			.compile("line x1=(\\S+) y1=(\\S+) x2=(\\S+) y2=(\\S+) w=(\\S+) color=(\\S+)");
	private static final Pattern IMAGE = Pattern.compile("image x=(\\S+) y=(\\S+) w=(\\S+) h=(\\S+)");
	private static final Pattern ESCAPE = Pattern.compile("\\\\u([0-9A-F]{4})");

	/** A design of the family: its name, kind (example, synthetic), file (relative to the repository). */
	private record Input(String name, String kind, String source, String about) {
	}

	/** A fix (fixes.txt). */
	private record Fix(String id, String bug, String source, String java, String qtrocket, String rule) {
		/** The report it is a fix of: the kind of the cases it can change. */
		String kind() {
			return id.startsWith("parts-detail-") ? PARTS_DETAIL : DESIGN_REPORT;
		}
	}

	/** A case: a report of a design on a paper. */
	private record Case(String name, String kind, Input design, PaperSize paper, PaperOrientation orientation,
			double rotation, Set<Integer> stages, boolean presets) {
		String file() {
			return kind + "-" + name + ".json";
		}

		Rectangle pageSize() {
			return orientation.orient(paper.getSize());
		}
	}

	/** One writing of a case: the PDF's pages read back and what the copies recorded (null for the originals). */
	private record Written(List<PdfReadBack.Page> pages, ReportRecorder recorder) {
		List<String> transcript() {
			List<String> out = new ArrayList<>();
			for (PdfReadBack.Page page : pages) {
				out.add("-- page " + page.number + " " + page.width + "x" + page.height + " " + page.rotation);
				out.addAll(page.lines);
			}
			return out;
		}
	}

	private static Path repo;
	private static Path out;

	private PrintReportGoldens() {
	}

	public static void main(String[] args) {
		// A RocketPanel leaves threads behind that keep the virtual machine alive: the program ends itself.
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
		repo = Path.of(args[0]);
		out = Path.of(args[1]);
		Path work = Path.of(args[2]);
		List<Fix> fixes = readFixes(Path.of(args[3]));
		List<String[]> kept = readKept(Path.of(args[4]));
		String commit = args[5];
		String buildVersion = args[6];
		boolean dirty = Boolean.parseBoolean(args[7]);

		DeterministicUuids.install();
		PrintEnvironment.bootstrap(repo, work);
		// DesignReport makes a RocketPanel, which with the default preference flies the design's out-of-date
		// simulations on pool threads that never end: no flight is flown here.
		((SwingPreferences) Application.getPreferences()).setComputeFlightInBackground(false);

		List<Input> examples = new ArrayList<>();
		for (int i = 8; i < args.length; i++) {
			String[] fields = args[i].split("=", 3);
			if (fields.length != 3 || !fields[0].equals("example")) {
				throw new IllegalArgumentException("not an input: " + args[i]);
			}
			examples.add(new Input(fields[1], "example", fields[2], null));
		}
		if (examples.size() != 16) {
			throw new IllegalStateException(examples.size() + " examples, not 16");
		}
		List<Input> reports = synthetic(ReportSyntheticDesigns.reports());
		List<Input> parts = synthetic(ReportSyntheticDesigns.parts());

		List<Case> cases = cases(examples, reports, parts);
		Map<String, List<Object>> changed = new LinkedHashMap<>();
		for (Fix fix : fixes) {
			changed.put(fix.id(), PrintJson.array());
		}
		List<Object> caseList = PrintJson.array();
		for (Case c : cases) {
			Map<String, Object> file = caseFile(c, fixes, changed);
			ReportJson.write(out.resolve(c.file()), file);
			caseList.add(manifestCase(c, ((List<?>) file.get("pages")).size()));
			System.err.println("case " + c.kind() + " " + c.name());
		}
		for (Fix fix : fixes) {
			if (changed.get(fix.id()).isEmpty()) {
				throw new IllegalStateException("the fix " + fix.id() + " changes no case");
			}
		}
		for (String[] k : kept) {
			if (cases.stream().noneMatch(c -> c.kind().equals(DESIGN_REPORT) && c.name().equals(k[0]))) {
				throw new IllegalStateException("kept.txt names the case " + k[0] + ", which is none");
			}
		}

		List<Input> designs = new ArrayList<>(reports);
		designs.addAll(parts);
		ReportJson.write(out.resolve("manifest.json"),
				manifest(commit, buildVersion, dirty, fixes, changed, kept, designs, caseList));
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

	/** Saves the synthetic {@code designs} into OUT/designs and returns them as inputs. */
	private static List<Input> synthetic(List<ReportSyntheticDesigns.Design> designs) throws Exception {
		List<Input> inputs = new ArrayList<>();
		for (ReportSyntheticDesigns.Design design : designs) {
			Path file = out.resolve("designs").resolve(design.name() + ".ork");
			Files.createDirectories(file.getParent());
			Files.write(file, saveXml(design.build()));
			inputs.add(new Input(design.name(), "synthetic", FAMILY + "designs/" + design.name() + ".ork",
					design.about()));
		}
		return inputs;
	}

	/** OpenRocketSaver's XML of {@code doc} with its simulations' data (made by hand, never flown). */
	private static byte[] saveXml(OpenRocketDocument doc) throws Exception {
		StorageOptions options = new StorageOptions();
		options.setSaveSimulationData(true);
		WarningSet warnings = new WarningSet();
		ErrorSet errors = new ErrorSet();
		ByteArrayOutputStream bytes = new ByteArrayOutputStream(1 << 16);
		new OpenRocketSaver().save(bytes, doc, options, warnings, errors);
		if (!errors.isEmpty()) {
			throw new IllegalStateException("OpenRocketSaver reported errors: " + errors);
		}
		return bytes.toByteArray();
	}

	/** The family's cases: the design reports, then the parts details. */
	private static List<Case> cases(List<Input> examples, List<Input> reports, List<Input> parts) {
		List<Case> cases = new ArrayList<>();
		for (Input example : examples) {
			cases.add(new Case(example.name(), DESIGN_REPORT, example, PaperSize.LETTER, PaperOrientation.PORTRAIT,
					0.0, null, false));
		}
		for (String name : VARIED) {
			Input example = examples.stream().filter(e -> e.name().equals(name)).findFirst().orElseThrow(
					() -> new IllegalStateException("no example " + name));
			cases.add(new Case(name + "-a4", DESIGN_REPORT, example, PaperSize.A4, PaperOrientation.PORTRAIT, 0.0,
					null, false));
			cases.add(new Case(name + "-a3-landscape", DESIGN_REPORT, example, PaperSize.A3,
					PaperOrientation.LANDSCAPE, 0.0, null, false));
			cases.add(new Case(name + "-letter-rotated", DESIGN_REPORT, example, PaperSize.LETTER,
					PaperOrientation.PORTRAIT, Math.PI / 2, null, false));
			for (Paper paper : PAPERS) {
				cases.add(new Case(name + paper.suffix(), DESIGN_REPORT, example, paper.size(), paper.orientation(),
						0.0, null, false));
			}
		}
		for (Input design : reports) {
			cases.add(new Case(design.name(), DESIGN_REPORT, design, PaperSize.LETTER, PaperOrientation.PORTRAIT,
					0.0, null, false));
		}

		for (Input example : examples) {
			cases.add(new Case(example.name(), PARTS_DETAIL, example, PaperSize.LETTER, PaperOrientation.PORTRAIT,
					0.0, null, false));
		}
		for (Input design : parts) {
			cases.add(new Case(design.name(), PARTS_DETAIL, design, PaperSize.LETTER, PaperOrientation.PORTRAIT,
					0.0, null, false));
			cases.add(new Case(design.name() + "-a4", PARTS_DETAIL, design, PaperSize.A4, PaperOrientation.PORTRAIT,
					0.0, null, false));
			for (Paper paper : PAPERS) {
				cases.add(new Case(design.name() + paper.suffix(), PARTS_DETAIL, design, paper.size(),
						paper.orientation(), 0.0, null, false));
			}
		}
		// The dialog's tree with only the second of three stages ticked: a stage before it and one after it.
		Input threeStages = examples.stream().filter(e -> e.name().equals("example-three-stage-low-power-rocket"))
				.findFirst().orElseThrow();
		cases.add(new Case(threeStages.name() + "-stage-2", PARTS_DETAIL, threeStages, PaperSize.LETTER,
				PaperOrientation.PORTRAIT, 0.0, new TreeSet<>(Set.of(1)), false));
		// Only the booster set ticked, not the sustainer that carries it: a ticked stage below an unticked one.
		Input boosters = examples.stream().filter(e -> e.name().equals("example-parallel-booster-staging"))
				.findFirst().orElseThrow();
		cases.add(new Case(boosters.name() + "-stage-2", PARTS_DETAIL, boosters, PaperSize.LETTER,
				PaperOrientation.PORTRAIT, 0.0, new TreeSet<>(Set.of(1)), false));
		Input withPresets = examples.stream().filter(e -> e.name().equals(PRESETS_EXAMPLE)).findFirst()
				.orElseThrow();
		cases.add(new Case("parts-presets", PARTS_DETAIL, withPresets, PaperSize.LETTER, PaperOrientation.PORTRAIT,
				0.0, null, true));
		return cases;
	}

	// ---- one writing ----

	/** The design of {@code c}, loaded anew and settled. */
	private static OpenRocketDocument load(Case c) throws Exception {
		Path file = c.design().kind().equals("example") ? repo.resolve(c.design().source())
				: out.resolve("designs").resolve(c.design().name() + ".ork");
		ComponentPresetDatabase presets = (ComponentPresetDatabase) Application.getComponentPresetDao();
		OpenRocketDocument doc;
		try {
			if (c.presets()) {
				// The presets the example's components name, found by their digests as OpenRocket finds them with its
				// whole database. Every other case loads without presets (PrintEnvironment).
				try (InputStream stream = Files.newInputStream(repo.resolve(PRESETS_FILE))) {
					Collection<ComponentPreset> loaded = new OpenRocketComponentLoader().load(stream,
							Path.of(PRESETS_FILE).getFileName().toString());
					presets.addAll(loaded);
				}
			}
			doc = new GeneralRocketLoader(file.toFile()).load();
		} finally {
			presets.clear();
		}
		PrintEnvironment.settle(doc.getRocket());
		return doc;
	}

	/** The stages the case prints the parts of: its own, or every stage of {@code doc}. */
	private static Set<Integer> stagesOf(Case c, OpenRocketDocument doc) {
		if (c.stages() != null) {
			return c.stages();
		}
		Set<Integer> stages = new TreeSet<>();
		for (AxialStage stage : doc.getRocket().getStageList()) {
			stages.add(stage.getStageNumber());
		}
		return stages;
	}

	/**
	 * Writes {@code c} as PrintController.print() writes it, with OpenRocket's own classes ({@code original}) or
	 * with the copies under {@code switches}, and reads it back.
	 *
	 * @param record        whether the copies record (the hooks are silent otherwise)
	 * @param recordDrawing whether the design report's figure is drawn on a RecordingGraphics instead of the PDF
	 */
	private static Written write(Case c, boolean original, Set<String> switches, boolean record,
			boolean recordDrawing) throws Exception {
		OpenRocketDocument doc = load(c);
		Rectangle pageSize = c.pageSize();
		ByteArrayOutputStream bytes = new ByteArrayOutputStream(1 << 16);
		ReportRecorder recorder = null;
		PrintFixes.set(switches);
		try {
			if (record) {
				recorder = ReportRecorder.begin(pageSize.getHeight(), recordDrawing);
			}
			// PrintController.print(), line for line, for the one printable.
			Document idoc = new Document(pageSize);
			PdfWriter writer = PdfWriter.getInstance(idoc, bytes);
			writer.setStrictImageSequence(true);
			writer.addViewerPreference(PdfName.PRINTSCALING, PdfName.NONE);
			writer.addViewerPreference(PdfName.PICKTRAYBYPDFSIZE, PdfBoolean.PDFTRUE);
			idoc.open();
			PageFitPrintStrategy pageFitPrint = new PageFitPrintStrategy(idoc, writer);
			if (c.kind().equals(DESIGN_REPORT)) {
				if (original) {
					DesignReport dp = new DesignReport(doc, idoc, c.rotation(), false, true, null);
					dp.writeToDocument(writer);
					idoc.newPage();
					dp.restoreUITheme();
				} else {
					FixedDesignReport dp = new FixedDesignReport(doc, idoc, c.rotation(), false, true, null);
					dp.writeToDocument(writer);
					idoc.newPage();
					dp.restoreUITheme();
				}
			} else {
				Set<Integer> stages = stagesOf(c, doc);
				if (original) {
					PartsDetailVisitorStrategy detailVisitor = new PartsDetailVisitorStrategy(idoc, writer, stages);
					detailVisitor.writeToDocument(doc.getRocket());
					detailVisitor.close();
				} else {
					FixedPartsDetailVisitorStrategy detailVisitor = new FixedPartsDetailVisitorStrategy(idoc, writer,
							stages);
					detailVisitor.writeToDocument(doc.getRocket());
					detailVisitor.close();
				}
				idoc.newPage();
			}
			pageFitPrint.writeToDocument();
			idoc.newPage();
			if (writer.getCurrentDocumentSize() <= 140) {
				writer.setPageEmpty(false);
			}
			writer.close();
			idoc.close();
		} finally {
			ReportRecorder.end();
			PrintFixes.set(Set.of());
		}
		return new Written(PdfReadBack.pages(bytes.toByteArray()), recorder);
	}

	// ---- a case's file ----

	/**
	 * The file of {@code c}: its pages with every fix on (QtRocket's), OpenRocket's own where a fix changes them
	 * (javaPages) and which fixes do (fixes); for a design report its figure and its raw values.
	 */
	private static Map<String, Object> caseFile(Case c, List<Fix> fixes, Map<String, List<Object>> changed)
			throws Exception {
		boolean report = c.kind().equals(DESIGN_REPORT);

		// The copies with every switch off write what OpenRocket's classes write.
		Written original = write(c, true, Set.of(), false, false);
		Written copy = write(c, false, Set.of(), false, false);
		requireSame(c, "the copies with every switch off", original.transcript(), copy.transcript());

		Written java = write(c, false, Set.of(), true, report);
		requireRecorded(c, original, java);
		List<Object> javaPages = pages(c, java);
		String javaText = PrintJson.compact(javaPages);

		Set<String> all = new TreeSet<>();
		for (Fix fix : fixes) {
			all.add(fix.id());
		}
		Written fixed = write(c, false, all, true, report);
		List<Object> fixedPages = pages(c, fixed);
		String fixedText = PrintJson.compact(fixedPages);

		// A fix changes the case when its switch alone changes OpenRocket's pages. One that does so only together
		// with another (turned off alone, it changes QtRocket's pages) is refused for a synthetic design, which is made
		// to show it, and named apart (fixesWithOthers) for an example, which is as it is.
		List<Object> caseFixes = PrintJson.array();
		List<Object> withOthers = PrintJson.array();
		for (Fix fix : fixes) {
			String alone = PrintJson.compact(pages(c, write(c, false, Set.of(fix.id()), true, report)));
			if (!alone.equals(javaText)) {
				if (!fix.kind().equals(c.kind())) {
					throw new IllegalStateException(c.file() + ": changed by " + fix.id());
				}
				caseFixes.add(fix.id());
				changed.get(fix.id()).add(c.name());
			} else if (!fixedText.equals(javaText)) {
				Set<String> others = new TreeSet<>(all);
				others.remove(fix.id());
				String without = PrintJson.compact(pages(c, write(c, false, others, true, report)));
				if (!without.equals(fixedText)) {
					if (!c.design().kind().equals("example")) {
						throw new IllegalStateException(c.file() + ": " + fix.id()
								+ " changes the case only together with another fix: change the design");
					}
					withOthers.add(fix.id());
				}
			}
		}
		if (caseFixes.isEmpty() != fixedText.equals(javaText)) {
			throw new IllegalStateException(c.file() + ": changed by the fixes together, by none alone");
		}

		Map<String, Object> m = PrintJson.object();
		m.put("case", c.name());
		m.put("kind", c.kind());
		m.put("design", c.design().source());
		m.put("paper", c.paper().name());
		m.put("orientation", c.orientation().name());
		m.put("pageSize", pageSize(c));
		if (report) {
			m.put("rotation", c.rotation());
		} else {
			m.put("stages", new ArrayList<Object>(stagesOf(c, load(c))));
		}
		if (c.presets()) {
			m.put("presets", "examples");
		}
		m.put("fixes", caseFixes);
		if (!withOthers.isEmpty()) {
			m.put("fixesWithOthers", withOthers);
		}
		m.put("pages", fixedPages);
		if (!caseFixes.isEmpty()) {
			m.put("javaPages", javaPages);
		}
		if (report) {
			Map<String, Object> figure = PrintJson.object();
			figure.putAll(fixed.recorder().figure());
			// The drawing only where run 3's figure painter is to be compared: a design on Letter, not turned.
			if (c.paper() == PaperSize.LETTER && c.orientation() == PaperOrientation.PORTRAIT && c.rotation() == 0.0) {
				figure.put("drawing", new ArrayList<Object>(fixed.recorder().drawing()));
			}
			m.put("figure", figure);
			m.put("values", fixed.recorder().values());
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
		throw new IllegalStateException(c.file() + ": " + what + " differ from OpenRocket's at line " + i + ":\n  "
				+ (i < expected.size() ? expected.get(i) : "(end)") + "\n  "
				+ (i < actual.size() ? actual.get(i) : "(end)"));
	}

	/**
	 * The recording pass against OpenRocket's own PDF: the same pages and the same texts in the same order, and no
	 * line that OpenRocket's PDF lacks (it holds the figure's strokes besides).
	 */
	private static void requireRecorded(Case c, Written original, Written recorded) {
		if (original.pages().size() != recorded.pages().size()) {
			throw new IllegalStateException(c.file() + ": " + recorded.pages().size() + " pages recorded, "
					+ original.pages().size() + " in OpenRocket's");
		}
		for (int i = 0; i < original.pages().size(); i++) {
			List<String> lines = original.pages().get(i).lines;
			List<String> texts = new ArrayList<>();
			List<String> others = new ArrayList<>();
			for (String line : lines) {
				(line.startsWith("text ") ? texts : others).add(line);
			}
			List<String> recordedTexts = new ArrayList<>();
			for (String line : recorded.pages().get(i).lines) {
				if (line.startsWith("text ")) {
					recordedTexts.add(line);
				} else if (!others.remove(line)) {
					throw new IllegalStateException(c.file() + ": page " + (i + 1)
							+ " records what OpenRocket's lacks: " + line);
				}
			}
			requireSame(c, "page " + (i + 1) + "'s recorded texts", texts, recordedTexts);
			if (c.kind().equals(PARTS_DETAIL) && !others.isEmpty()) {
				throw new IllegalStateException(c.file() + ": page " + (i + 1) + " lacks " + others.get(0));
			}
		}
	}

	// ---- the pages ----

	/** The pages of {@code written} as the files hold them: texts, lines and boxes in PrintItem's frame. */
	private static List<Object> pages(Case c, Written written) {
		Iterator<Map<String, Object>> icons = written.recorder().icons().iterator();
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
			if (page.number == 1 && written.recorder().figureBox() != null) {
				double[] box = written.recorder().figureBox();
				Map<String, Object> b = PrintJson.object();
				b.put("kind", "figure");
				b.put("x", box[0]);
				b.put("y", box[1]);
				b.put("width", box[2]);
				b.put("height", box[3]);
				boxes.add(b);
			}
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
					if (!icons.hasNext()) {
						throw new IllegalStateException(c.file() + ": an image without an icon: " + line);
					}
					Map<String, Object> icon = icons.next();
					Map<String, Object> b = PrintJson.object();
					b.put("kind", "icon");
					b.put("x", Double.parseDouble(image.group(1)));
					b.put("y", Double.parseDouble(image.group(2)));
					b.put("width", Double.parseDouble(image.group(3)));
					b.put("height", Double.parseDouble(image.group(4)));
					b.putAll(icon);
					if (Math.abs((Double) b.get("width") - ICON_SCALE * (Integer) icon.get("pixelWidth")) > 0.01
							|| Math.abs((Double) b.get("height") - ICON_SCALE * (Integer) icon.get("pixelHeight")) > 0.01) {
						throw new IllegalStateException(c.file() + ": an icon of another size than its image: " + line);
					}
					boxes.add(b);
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
		if (icons.hasNext()) {
			throw new IllegalStateException(c.file() + ": an icon without an image");
		}
		return pages;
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

	private static Map<String, Object> manifestCase(Case c, int pages) throws Exception {
		Map<String, Object> m = PrintJson.object();
		m.put("name", c.name());
		m.put("kind", c.kind());
		m.put("design", c.design().source());
		m.put("paper", c.paper().name());
		m.put("orientation", c.orientation().name());
		if (c.kind().equals(DESIGN_REPORT)) {
			m.put("rotation", c.rotation());
		} else {
			m.put("stages", new ArrayList<Object>(stagesOf(c, load(c))));
		}
		if (c.presets()) {
			m.put("presets", "examples");
		}
		m.put("file", c.file());
		m.put("pages", pages);
		return m;
	}

	private static Map<String, Object> manifest(String commit, String buildVersion, boolean dirty, List<Fix> fixes,
			Map<String, List<Object>> changed, List<String[]> kept, List<Input> designs, List<Object> cases) {
		Map<String, Object> m = PrintJson.object();
		m.put("family", "print-report");
		Map<String, Object> openrocket = PrintJson.object();
		openrocket.put("commit", commit);
		openrocket.put("buildVersion", buildVersion);
		openrocket.put("dirty", dirty);
		m.put("openrocket", openrocket);
		m.put("itext", Version.getInstance().getRelease());
		Map<String, Object> constants = PrintJson.object();
		constants.put("pointsPerMetre", PrintUnit.METERS.toPoints(1));
		constants.put("iconScale", ICON_SCALE);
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
			f.put("kind", fix.kind());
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
		List<Object> designList = PrintJson.array();
		for (Input design : designs) {
			Map<String, Object> d = PrintJson.object();
			d.put("name", design.name());
			d.put("source", design.source());
			d.put("about", design.about());
			designList.add(d);
		}
		m.put("designs", designList);
		m.put("cases", cases);
		return m;
	}
}
