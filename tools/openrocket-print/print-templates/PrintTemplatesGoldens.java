package printgoldens;

import java.awt.Color;
import java.awt.Graphics;
import java.io.ByteArrayOutputStream;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;
import java.util.function.Consumer;

import javax.swing.UIManager;
import javax.swing.plaf.ColorUIResource;

import com.itextpdf.text.pdf.PRStream;
import com.itextpdf.text.pdf.PdfDictionary;
import com.itextpdf.text.pdf.PdfName;
import com.itextpdf.text.pdf.PdfObject;
import com.itextpdf.text.pdf.PdfReader;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.StorageOptions;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.file.openrocket.OpenRocketSaver;
import info.openrocket.core.logging.ErrorSet;
import info.openrocket.core.logging.WarningSet;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.CenteringRing;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.swing.gui.print.AbstractPrintable;
import info.openrocket.swing.gui.print.FinMarkingGuide;
import info.openrocket.swing.gui.print.FixedFinMarkingGuide;
import info.openrocket.swing.gui.print.FixedPrintableCenteringRing;
import info.openrocket.swing.gui.print.FixedPrintableNoseCone;
import info.openrocket.swing.gui.print.OpenRocketPrintable;
import info.openrocket.swing.gui.print.PaperOrientation;
import info.openrocket.swing.gui.print.PaperSize;
import info.openrocket.swing.gui.print.PrintController;
import info.openrocket.swing.gui.print.PrintSettings;
import info.openrocket.swing.gui.print.PrintUnit;
import info.openrocket.swing.gui.print.PrintableCenteringRing;
import info.openrocket.swing.gui.print.PrintableContext;
import info.openrocket.swing.gui.print.PrintableFinSet;
import info.openrocket.swing.gui.print.PrintableNoseCone;
import info.openrocket.swing.gui.print.PrintableTransition;
import info.openrocket.swing.gui.print.TemplateProperties;
import info.openrocket.swing.gui.print.components.Rule;
import info.openrocket.swing.gui.print.visitor.CenteringRingStrategy;
import info.openrocket.swing.gui.print.visitor.Dimension;
import info.openrocket.swing.gui.print.visitor.PageFitPrintStrategy;
import info.openrocket.swing.gui.print.visitor.TemplateLayoutDriver;
import probe.DeterministicUuids;

/**
 * The family print-templates (README.md): what OpenRocket's Print design info prints of a design's templates, with
 * QtRocket's fixes of OpenRocket's bugs 192-198 and 209 (fixes.py), for the 16 examples and the family's synthetic
 * designs.
 *
 * <pre>
 * usage: PrintTemplatesGoldens REPO OUT WORK FIXES COMMIT BUILD_VERSION DIRTY example=NAME=FILE...
 * </pre>
 *
 * It writes into OUT: {@code designs/<name>.ork} (the synthetic designs, OpenRocketSaver's XML), {@code <name>.json}
 * per design (its parts and its page layouts), {@code rule.json} (the rule) and {@code manifest.json}.
 */
public final class PrintTemplatesGoldens {

	/** The offset at which every part's printed drawing ("printed") is made. */
	private static final int PRINTED_X = 100;
	private static final int PRINTED_Y = 50;

	/** The page layouts of an example: Letter portrait, A4 portrait, Letter landscape. */
	private static final List<Object[]> EXAMPLE_PAPERS = List.of(
			new Object[] { PaperSize.LETTER, PaperOrientation.PORTRAIT },
			new Object[] { PaperSize.A4, PaperOrientation.PORTRAIT },
			new Object[] { PaperSize.LETTER, PaperOrientation.LANDSCAPE });

	/** The page layout of a synthetic design: Letter portrait. */
	private static final List<Object[]> SYNTHETIC_PAPERS = List.<Object[]>of(
			new Object[] { PaperSize.LETTER, PaperOrientation.PORTRAIT });

	/** A design of the family: its name, kind (example, synthetic), file (relative to the repository). */
	private record Input(String name, String kind, String source, String about) {
	}

	/** A fix (fixes.txt). */
	private record Fix(String id, String source, String java, String qtrocket, String rule) {
	}

	/** What a design prints under one set of switches: its parts and its layouts, each as JSON. */
	private record Prints(List<Map<String, Object>> parts, List<Map<String, Object>> layouts) {
	}

	private PrintTemplatesGoldens() {
	}

	public static void main(String[] args) throws Exception {
		Path repo = Path.of(args[0]);
		Path out = Path.of(args[1]);
		Path work = Path.of(args[2]);
		List<Fix> fixes = readFixes(Path.of(args[3]));
		String commit = args[4];
		String buildVersion = args[5];
		boolean dirty = Boolean.parseBoolean(args[6]);

		DeterministicUuids.install();
		PrintEnvironment.bootstrap(repo, work);
		// A component's print() draws in its foreground colour where it sets none (JComponent.getComponentGraphics():
		// the rule): OpenRocket's default Light theme (FlatLightLaf, @foreground = #000) gives black, where the
		// headless default look and feel (Metal) would give (51, 51, 51). Its font stays Metal's 12-point Dialog.
		UIManager.put("Panel.foreground", new ColorUIResource(Color.BLACK));
		// PrintDialog sets the template colours into Swing's UIManager before it prints (PrintDialog.java:412): the
		// settings' defaults, which are TemplateProperties' fallbacks.
		TemplateProperties.setColors(new PrintSettings());

		List<Input> inputs = new ArrayList<>();
		for (int i = 7; i < args.length; i++) {
			String[] fields = args[i].split("=", 3);
			if (fields.length != 3 || !fields[0].equals("example")) {
				throw new IllegalArgumentException("not an input: " + args[i]);
			}
			inputs.add(new Input(fields[1], "example", fields[2], null));
		}
		if (inputs.size() != 16) {
			throw new IllegalStateException(inputs.size() + " examples, not 16");
		}
		for (SyntheticDesigns.Design design : SyntheticDesigns.all()) {
			Path file = out.resolve("designs").resolve(design.name() + ".ork");
			Files.createDirectories(file.getParent());
			Files.write(file, saveXml(design.build()));
			inputs.add(new Input(design.name(), "synthetic",
					"tests/data/goldens/print/print-templates/designs/" + design.name() + ".ork", design.about()));
		}

		List<Object> designs = PrintJson.array();
		for (Input input : inputs) {
			Path file = input.kind().equals("example") ? repo.resolve(input.source())
					: out.resolve("designs").resolve(input.name() + ".ork");
			Map<String, Object> design = design(input, file, fixes);
			PrintJson.write(out.resolve(input.name() + ".json"), design);
			Map<String, Object> entry = PrintJson.object();
			entry.put("name", input.name());
			entry.put("kind", input.kind());
			entry.put("source", input.source());
			if (input.about() != null) {
				entry.put("about", input.about());
			}
			entry.put("file", input.name() + ".json");
			designs.add(entry);
			System.err.println("design " + input.name());
		}

		PrintJson.write(out.resolve("rule.json"), rule());
		PrintJson.write(out.resolve("manifest.json"), manifest(commit, buildVersion, dirty, fixes, designs));
		System.out.flush();
		System.exit(0);
	}

	private static List<Fix> readFixes(Path file) throws Exception {
		List<Fix> fixes = new ArrayList<>();
		for (String line : Files.readAllLines(file, StandardCharsets.UTF_8)) {
			String[] f = line.split("\t", -1);
			if (f.length != 5) {
				throw new IllegalArgumentException("not a line of fixes.txt: " + line);
			}
			fixes.add(new Fix(f[0], f[1], f[2], f[3], f[4]));
		}
		return fixes;
	}

	/** OpenRocketSaver's XML of {@code doc} without simulation data (GoldenDumper.saveXml()). */
	private static byte[] saveXml(OpenRocketDocument doc) throws Exception {
		StorageOptions options = new StorageOptions();
		options.setSaveSimulationData(false);
		WarningSet warnings = new WarningSet();
		ErrorSet errors = new ErrorSet();
		ByteArrayOutputStream out = new ByteArrayOutputStream(1 << 16);
		new OpenRocketSaver().save(out, doc, options, warnings, errors);
		if (!errors.isEmpty()) {
			throw new IllegalStateException("OpenRocketSaver reported errors: " + errors);
		}
		return out.toByteArray();
	}

	private static Map<String, Object> manifest(String commit, String buildVersion, boolean dirty, List<Fix> fixes,
			List<Object> designs) {
		Map<String, Object> m = PrintJson.object();
		m.put("family", "print-templates");
		Map<String, Object> openrocket = PrintJson.object();
		openrocket.put("commit", commit);
		openrocket.put("buildVersion", buildVersion);
		openrocket.put("dirty", dirty);
		m.put("openrocket", openrocket);
		Map<String, Object> constants = PrintJson.object();
		constants.put("pointsPerMetre", PrintUnit.METERS.toPoints(1));
		constants.put("pageFitMargin", PageFitPrintStrategy.MARGIN);
		constants.put("printedX", PRINTED_X);
		constants.put("printedY", PRINTED_Y);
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
			f.put("bug", fix.id());
			f.put("source", fix.source());
			f.put("java", fix.java());
			f.put("qtrocket", fix.qtrocket());
			f.put("rule", fix.rule());
			fixList.add(f);
		}
		m.put("toolFixes", fixList);
		m.put("designs", designs);
		return m;
	}

	/** The rule (Rule, orientation BOTTOM): its size, its drawing at (0, 0) and printed at the printed offset. */
	private static Map<String, Object> rule() {
		Rule r = new Rule(Rule.Orientation.BOTTOM);
		Map<String, Object> m = PrintJson.object();
		m.put("width", r.getWidth());
		m.put("height", r.getHeight());
		m.put("items", drawing(r::paintComponent));
		Rule printed = new Rule(Rule.Orientation.BOTTOM);
		printed.setPrintOffset(PRINTED_X, PRINTED_Y);
		m.put("printed", printed(PRINTED_X, PRINTED_Y, printing(printed::print)));
		return m;
	}

	/** Every drawing call a painter makes on a RecordingGraphics. */
	private static List<String> drawing(Consumer<Graphics> painter) {
		List<String> rec = new ArrayList<>();
		painter.accept(new RecordingGraphics(rec));
		return rec;
	}

	/** Every drawing call JComponent.print() makes on a RecordingGraphics with a clip, as PdfGraphics2D has. */
	private static List<String> printing(Consumer<Graphics> print) {
		List<String> rec = new ArrayList<>();
		print.accept(RecordingGraphics.forPrint(rec));
		return rec;
	}

	private static Map<String, Object> printed(int x, int y, List<String> items) {
		Map<String, Object> m = PrintJson.object();
		m.put("x", x);
		m.put("y", y);
		m.put("items", new ArrayList<Object>(items));
		return m;
	}

	/**
	 * A design's file: its parts and layouts with every fix on (QtRocket's), OpenRocket's own where a fix changes
	 * them ("java"), and which fix changes what ("toolFixes").
	 */
	private static Map<String, Object> design(Input input, Path file, List<Fix> fixes) throws Exception {
		OpenRocketDocument doc = new GeneralRocketLoader(file.toFile()).load();
		Rocket rocket = doc.getRocket();
		PrintEnvironment.settle(rocket);
		List<Object[]> papers = input.kind().equals("example") ? EXAMPLE_PAPERS : SYNTHETIC_PAPERS;

		PrintFixes.set(Set.of());
		Prints java = prints(doc, papers);
		selfCheck(doc, papers, java);

		Map<String, Prints> single = new LinkedHashMap<>();
		Set<String> all = new TreeSet<>();
		for (Fix fix : fixes) {
			PrintFixes.set(Set.of(fix.id()));
			single.put(fix.id(), prints(doc, papers));
			all.add(fix.id());
		}
		PrintFixes.set(all);
		Prints qtrocket = prints(doc, papers);
		PrintFixes.set(Set.of());

		Map<String, List<Object>> changed = new LinkedHashMap<>();
		for (Fix fix : fixes) {
			changed.put(fix.id(), PrintJson.array());
		}
		List<Object> parts = annotate("/parts", java.parts(), single, qtrocket.parts(), changed, Prints::parts);
		List<Object> layouts = annotate("/layouts", java.layouts(), single, qtrocket.layouts(), changed,
				Prints::layouts);

		Map<String, Object> m = PrintJson.object();
		m.put("design", input.name());
		m.put("source", input.source());
		m.put("rocket", rocket.getName());
		List<Object> stages = PrintJson.array();
		for (AxialStage stage : rocket.getStageList()) {
			stages.add(stage.getStageNumber());
		}
		m.put("stages", stages);
		m.put("parts", parts);
		m.put("layouts", layouts);
		List<Object> toolFixes = PrintJson.array();
		for (Map.Entry<String, List<Object>> e : changed.entrySet()) {
			if (!e.getValue().isEmpty()) {
				Map<String, Object> f = PrintJson.object();
				f.put("bug", e.getKey());
				f.put("values", e.getValue());
				toolFixes.add(f);
			}
		}
		m.put("toolFixes", toolFixes);
		return m;
	}

	/**
	 * QtRocket's records with OpenRocket's beside each one a fix changes ("java"), and the pointers of the changed
	 * records in {@code changed}, per fix: each fix whose switch alone changes the record. A record that only every
	 * switch together changes is refused.
	 */
	private static List<Object> annotate(String pointer, List<Map<String, Object>> java, Map<String, Prints> single,
			List<Map<String, Object>> qtrocket, Map<String, List<Object>> changed,
			java.util.function.Function<Prints, List<Map<String, Object>>> of) {
		if (java.size() != qtrocket.size()) {
			throw new IllegalStateException(pointer + ": " + qtrocket.size() + " records with the fixes, "
					+ java.size() + " without");
		}
		List<Object> out = PrintJson.array();
		for (int i = 0; i < qtrocket.size(); i++) {
			String javaText = PrintJson.compact(java.get(i));
			Map<String, Object> record = new LinkedHashMap<>(qtrocket.get(i));
			if (!PrintJson.compact(record).equals(javaText)) {
				boolean attributed = false;
				for (Map.Entry<String, Prints> e : single.entrySet()) {
					List<Map<String, Object>> alone = of.apply(e.getValue());
					if (alone.size() != java.size() || !PrintJson.compact(alone.get(i)).equals(javaText)) {
						changed.get(e.getKey()).add(pointer + "/" + i);
						attributed = true;
					}
				}
				if (!attributed) {
					throw new IllegalStateException(pointer + "/" + i + ": changed by the fixes together, by none alone");
				}
				record.put("java", java.get(i));
			}
			out.add(record);
		}
		return out;
	}

	/** The parts and layouts of {@code doc} under the switches that are on. */
	private static Prints prints(OpenRocketDocument doc, List<Object[]> papers) throws Exception {
		List<Map<String, Object>> layouts = new ArrayList<>();
		for (Object[] paper : papers) {
			layouts.add(layout(doc.getRocket(), (PaperSize) paper[0], (PaperOrientation) paper[1]).record);
		}
		return new Prints(parts(doc.getRocket(), false), layouts);
	}

	// ---------------------------------------------------------------------------------------------------------------
	// The parts

	/**
	 * Every template part of {@code rocket} in the strategies' orders (nose cones, transitions, centering rings, the
	 * fin sets of every stage) and the fin marking guide: OpenRocket's own classes ({@code originals}) or the family's
	 * copies under the switches.
	 */
	private static List<Map<String, Object>> parts(Rocket rocket, boolean originals) throws Exception {
		List<Map<String, Object>> parts = new ArrayList<>();
		for (Transition t : TemplateLayoutDriver.transitionsToPrint(rocket, true)) {
			NoseCone cone = (NoseCone) t;
			Map<String, Object> fields = PrintJson.object();
			if (originals) {
				PrintableNoseCone p = new PrintableNoseCone(cone);
				fields.put("xOffset", field(p, PrintableNoseCone.class, "xOffset"));
				fields.put("yOffset", 0.0);
				parts.add(part("NOSE_CONE", cone, p, fields, null));
			} else {
				FixedPrintableNoseCone p = new FixedPrintableNoseCone(cone);
				fields.put("xOffset", field(p, FixedPrintableNoseCone.class, "xOffset"));
				fields.put("yOffset", field(p, FixedPrintableNoseCone.class, "yOffset"));
				parts.add(part("NOSE_CONE", cone, p, fields, null));
			}
		}
		for (Transition t : TemplateLayoutDriver.transitionsToPrint(rocket, false)) {
			PrintableTransition p = new PrintableTransition(t);
			Map<String, Object> fields = PrintJson.object();
			fields.put("theta", (double) (float) field(p, PrintableTransition.class, "theta"));
			fields.put("circleCenterX", field(p, PrintableTransition.class, "circleCenterX"));
			fields.put("circleCenterY", field(p, PrintableTransition.class, "circleCenterY"));
			fields.put("tick3X", field(p, PrintableTransition.class, "tick3X"));
			fields.put("tick4X", field(p, PrintableTransition.class, "tick4X"));
			parts.add(part("TRANSITION", t, p, fields, null));
		}
		for (CenteringRing r : TemplateLayoutDriver.ringsToPrint(rocket)) {
			List<InnerTube> mounts = originals ? javaFindMotorMount(r) : TemplateLayoutDriver.findMotorMount(r);
			AbstractPrintable<CenteringRing> p = originals ? PrintableCenteringRing.create(r, mounts)
					: FixedPrintableCenteringRing.create(r, mounts);
			Class<?> type = originals ? PrintableCenteringRing.class : FixedPrintableCenteringRing.class;
			Set<?> holes = (Set<?>) field(p, type, "innerCenterPoints");
			List<Dimension> drawOrder = new ArrayList<>();
			for (Object hole : holes) {
				drawOrder.add((Dimension) hole);
			}
			Map<String, Object> fields = PrintJson.object();
			List<Object> mountNames = PrintJson.array();
			for (InnerTube mount : mounts) {
				mountNames.add(mount.getName());
			}
			fields.put("mounts", mountNames);
			List<Object> holeList = PrintJson.array();
			for (Dimension hole : sortedHoles(drawOrder)) {
				holeList.add(PrintJson.list((double) hole.getWidth(), (double) hole.getHeight(),
						(double) hole.getBreadth()));
			}
			fields.put("holes", holeList);
			parts.add(part("CENTERING_RING", r, p, fields, drawOrder));
		}
		for (FinSet f : TemplateLayoutDriver.finSetsToPrint(rocket)) {
			PrintableFinSet p = new PrintableFinSet(f);
			Map<String, Object> fields = PrintJson.object();
			fields.put("minX", field(p, PrintableFinSet.class, "minX"));
			fields.put("minY", field(p, PrintableFinSet.class, "minY"));
			parts.add(part("FIN_SET", f, p, fields, null));
		}
		Map<String, Object> guide = PrintJson.object();
		guide.put("kind", "FIN_MARKING_GUIDE");
		if (originals) {
			FinMarkingGuide g = new FinMarkingGuide(rocket);
			guide.put("width", g.getWidth());
			guide.put("height", g.getHeight());
			guide.put("items", drawing(g::paintComponent));
			guide.put("printed", printed(0, 0, printing(new FinMarkingGuide(rocket)::print)));
		} else {
			FixedFinMarkingGuide g = new FixedFinMarkingGuide(rocket);
			guide.put("width", g.getWidth());
			guide.put("height", g.getHeight());
			guide.put("items", drawing(g::paintComponent));
			guide.put("printed", printed(0, 0, printing(new FixedFinMarkingGuide(rocket)::print)));
		}
		parts.add(guide);
		return parts;
	}

	/**
	 * A template's record: its kind, its component's name and stage, its size, its fields, its drawing at (0, 0)
	 * (paintComponent(), the tiles' drawing) and its drawing printed at the printed offset (print(), the page-fit
	 * pages'). A centering ring's holes ({@code holes}, in the order the ring draws them) are written sorted
	 * (sortedHoles()), their drawing calls with them.
	 */
	private static Map<String, Object> part(String kind, RocketComponent component, AbstractPrintable<?> p,
			Map<String, Object> fields, List<Dimension> holes) {
		Map<String, Object> m = PrintJson.object();
		m.put("kind", kind);
		m.put("name", component.getName());
		m.put("stage", component.getStageNumber());
		m.put("width", p.getWidth());
		m.put("height", p.getHeight());
		m.put("fields", fields);
		List<String> items = drawing(p::paintComponent);
		p.setPrintOffset(PRINTED_X, PRINTED_Y);
		List<String> atOffset = printing(p::print);
		if (holes != null) {
			items = canonicalRing(holes, items);
			atOffset = canonicalRing(holes, atOffset);
		}
		m.put("items", new ArrayList<Object>(items));
		m.put("printed", printed(PRINTED_X, PRINTED_Y, atOffset));
		return m;
	}

	/** The holes in the files' order: by centre x, then centre y, then radius (Float.compare()). */
	private static List<Dimension> sortedHoles(List<Dimension> holes) {
		List<Dimension> sorted = new ArrayList<>(holes);
		sorted.sort(HOLE_ORDER);
		return sorted;
	}

	private static final Comparator<Dimension> HOLE_ORDER = Comparator
			.comparing((Dimension d) -> d.getWidth(), Float::compare)
			.thenComparing(d -> d.getHeight(), Float::compare)
			.thenComparing(d -> d.getBreadth(), Float::compare);

	/**
	 * A centering ring's drawing with its holes' calls in the files' order: PrintableCenteringRing.draw() fills and
	 * outlines the disc (2 calls), then draws each hole of its HashSet (a fill, an outline and the cross's two lines),
	 * in the set's order, which follows identity hashes and changes from run to run.
	 */
	private static List<String> canonicalRing(List<Dimension> drawOrder, List<String> items) {
		if (items.isEmpty()) {
			return items;
		}
		if (items.size() != 2 + 4 * drawOrder.size()) {
			throw new IllegalStateException("a ring of " + drawOrder.size() + " holes drew " + items.size() + " calls");
		}
		List<Integer> order = new ArrayList<>();
		for (int i = 0; i < drawOrder.size(); i++) {
			order.add(i);
		}
		order.sort((a, b) -> HOLE_ORDER.compare(drawOrder.get(a), drawOrder.get(b)));
		List<String> out = new ArrayList<>(items.subList(0, 2));
		for (int hole : order) {
			out.addAll(items.subList(2 + 4 * hole, 6 + 4 * hole));
		}
		return out;
	}

	/** OpenRocket's own CenteringRingStrategy.findMotorMount() (private). */
	@SuppressWarnings("unchecked")
	private static List<InnerTube> javaFindMotorMount(CenteringRing ring) throws Exception {
		Method m = CenteringRingStrategy.class.getDeclaredMethod("findMotorMount", CenteringRing.class);
		m.setAccessible(true);
		return (List<InnerTube>) m.invoke(new CenteringRingStrategy(null, null, null, null), ring);
	}

	private static Object field(Object o, Class<?> c, String name) throws Exception {
		Field f = c.getDeclaredField(name);
		f.setAccessible(true);
		return f.get(o);
	}

	// ---------------------------------------------------------------------------------------------------------------
	// The page layouts

	/** A layout's record and its PDF. */
	private record LayoutPrint(Map<String, Object> record, byte[] pdf) {
	}

	/**
	 * The item list the layouts print, as the print dialog's tree gives it with every template ticked and "Show by
	 * stage" on: the nose cone, transition and centering ring templates, the fin templates of every stage
	 * (rocket.getStageList()) and the fin marking guide.
	 */
	private static PrintableContext context(Rocket rocket) {
		PrintableContext pc = new PrintableContext();
		pc.add(null, OpenRocketPrintable.NOSE_CONE_TEMPLATE);
		pc.add(null, OpenRocketPrintable.TRANSITION_TEMPLATE);
		pc.add(null, OpenRocketPrintable.CENTERING_RING_TEMPLATE);
		for (AxialStage stage : rocket.getStageList()) {
			pc.add(stage.getStageNumber(), OpenRocketPrintable.FIN_TEMPLATE);
		}
		pc.add(null, OpenRocketPrintable.FIN_MARKING_GUIDE);
		return pc;
	}

	private static PrintSettings settings(PaperSize size, PaperOrientation orientation) {
		PrintSettings settings = new PrintSettings();
		settings.setPaperSize(size);
		settings.setPaperOrientation(orientation);
		return settings;
	}

	/** The layout of {@code rocket}'s templates on a paper: TemplateLayoutDriver.print() under the switches. */
	private static LayoutPrint layout(Rocket rocket, PaperSize size, PaperOrientation orientation) throws Exception {
		PrintSettings settings = settings(size, orientation);
		TemplateLayoutDriver.Layout layout = TemplateLayoutDriver.print(rocket, context(rocket), settings);
		com.itextpdf.text.Rectangle page = orientation.orient(size.getSize());

		Map<String, Object> m = PrintJson.object();
		m.put("paper", size.name());
		m.put("orientation", orientation.name());
		m.put("pageWidth", (double) page.getWidth());
		m.put("pageHeight", (double) page.getHeight());
		List<Object> parts = PrintJson.array();
		for (TemplateLayoutDriver.Part part : layout.parts) {
			Map<String, Object> p = PrintJson.object();
			p.put("kind", part.kind);
			p.put("name", part.component == null ? "" : part.component.getName());
			p.put("width", part.width);
			p.put("height", part.height);
			parts.add(p);
		}
		m.put("parts", parts);
		List<Object> sections = PrintJson.array();
		int expected = 1;
		for (TemplateLayoutDriver.Section section : layout.sections) {
			Map<String, Object> s = PrintJson.object();
			s.put("item", section.item);
			List<Object> pages = PrintJson.array();
			for (TemplateLayoutDriver.Page page2 : section.pages) {
				if (page2.number != expected) {
					throw new IllegalStateException("page " + expected + " is the PDF's page " + page2.number);
				}
				expected++;
				Map<String, Object> p = PrintJson.object();
				p.put("kind", page2.kind);
				List<Object> placements = PrintJson.array();
				for (TemplateLayoutDriver.Placement placement : page2.placements) {
					Map<String, Object> pl = PrintJson.object();
					pl.put("part", placement.part);
					pl.put("x", placement.x);
					pl.put("y", placement.y);
					if (placement.crop != null) {
						pl.put("crop", PrintJson.list(placement.crop[0], placement.crop[1], placement.crop[2],
								placement.crop[3]));
					}
					placements.add(pl);
				}
				if (placements.isEmpty()) {
					throw new IllegalStateException("a page without a part");
				}
				p.put("placements", placements);
				pages.add(p);
			}
			s.put("pages", pages);
			sections.add(s);
		}
		m.put("sections", sections);
		int pageCount = expected - 1;
		m.put("pageCount", pageCount);
		// The PDF holds the pages, or the one blank page of an empty print (setPageEmpty(false)).
		PdfReader reader = new PdfReader(layout.pdf);
		int pdfPages = reader.getNumberOfPages();
		reader.close();
		if (pdfPages != Math.max(1, pageCount)) {
			throw new IllegalStateException("the PDF has " + pdfPages + " pages, the layout " + pageCount);
		}
		return new LayoutPrint(m, layout.pdf);
	}

	// ---------------------------------------------------------------------------------------------------------------
	// The self-check

	/**
	 * With every switch off, the family's copies and driver are OpenRocket's code: the copies' parts equal those of
	 * OpenRocket's own classes, and the driver's PDF of each layout equals PrintController.print()'s, page for page
	 * (each page's content stream and the image streams it shows).
	 */
	private static void selfCheck(OpenRocketDocument doc, List<Object[]> papers, Prints java) throws Exception {
		if (!PrintFixes.current().isEmpty()) {
			throw new IllegalStateException("the self-check runs with every switch off");
		}
		List<Map<String, Object>> originals = parts(doc.getRocket(), true);
		if (!PrintJson.compact(originals).equals(PrintJson.compact(java.parts()))) {
			throw new IllegalStateException(doc.getRocket().getName()
					+ ": the copies' parts with every switch off are not OpenRocket's");
		}
		for (Object[] paper : papers) {
			PaperSize size = (PaperSize) paper[0];
			PaperOrientation orientation = (PaperOrientation) paper[1];
			LayoutPrint driver = layout(doc.getRocket(), size, orientation);
			ByteArrayOutputStream controller = new ByteArrayOutputStream();
			new PrintController().print(doc, context(doc.getRocket()).iterator(), controller,
					settings(size, orientation), 0.0, false);
			String difference = pdfDifference(driver.pdf(), controller.toByteArray(), ringPages(driver.record()));
			if (difference != null) {
				throw new IllegalStateException(doc.getRocket().getName() + " " + size + " " + orientation
						+ ": the driver's PDF is not PrintController's: " + difference);
			}
		}
	}

	/**
	 * The pages (numbered from 1) of a layout on which a centering ring is drawn: PrintableCenteringRing draws its
	 * holes in the order of a HashSet keyed by identity hashes, which two printings of one ring need not share.
	 */
	@SuppressWarnings("unchecked")
	private static Set<Integer> ringPages(Map<String, Object> layout) {
		List<Object> parts = (List<Object>) layout.get("parts");
		Set<Integer> pages = new TreeSet<>();
		int number = 0;
		for (Object section : (List<Object>) layout.get("sections")) {
			for (Object page : (List<Object>) ((Map<String, Object>) section).get("pages")) {
				number++;
				for (Object placement : (List<Object>) ((Map<String, Object>) page).get("placements")) {
					int part = (Integer) ((Map<String, Object>) placement).get("part");
					if ("CENTERING_RING".equals(((Map<String, Object>) parts.get(part)).get("kind"))) {
						pages.add(number);
					}
				}
			}
		}
		return pages;
	}

	/** The lines of a content stream, sorted. */
	private static List<String> sortedLines(byte[] content) {
		List<String> lines = new ArrayList<>(List.of(new String(content, StandardCharsets.ISO_8859_1).split("\n")));
		lines.sort(null);
		return lines;
	}

	/**
	 * The first difference between the pages of two PDFs, or null. A page of {@code ringPages} may hold its content's
	 * lines in another order (a ring's holes in another order: ringPages()).
	 */
	private static String pdfDifference(byte[] a, byte[] b, Set<Integer> ringPages) throws Exception {
		PdfReader ra = new PdfReader(a);
		PdfReader rb = new PdfReader(b);
		try {
			if (ra.getNumberOfPages() != rb.getNumberOfPages()) {
				return ra.getNumberOfPages() + " pages, PrintController's " + rb.getNumberOfPages();
			}
			for (int i = 1; i <= ra.getNumberOfPages(); i++) {
				byte[] ca = ra.getPageContent(i);
				byte[] cb = rb.getPageContent(i);
				if (!Arrays.equals(ca, cb) && !(ringPages.contains(i) && sortedLines(ca).equals(sortedLines(cb)))) {
					return "page " + i + "'s content";
				}
				if (!ra.getPageSizeWithRotation(i).toString().equals(rb.getPageSizeWithRotation(i).toString())) {
					return "page " + i + "'s size";
				}
				List<byte[]> ia = images(ra, i);
				List<byte[]> ib = images(rb, i);
				if (ia.size() != ib.size()) {
					return "page " + i + "'s images";
				}
				for (int j = 0; j < ia.size(); j++) {
					if (!Arrays.equals(ia.get(j), ib.get(j))) {
						return "page " + i + "'s image " + j;
					}
				}
			}
			return null;
		} finally {
			ra.close();
			rb.close();
		}
	}

	/** The raw streams of the image XObjects page {@code page} shows, by their names' order. */
	private static List<byte[]> images(PdfReader reader, int page) throws Exception {
		List<byte[]> out = new ArrayList<>();
		PdfDictionary resources = reader.getPageN(page).getAsDict(PdfName.RESOURCES);
		if (resources == null) {
			return out;
		}
		PdfDictionary xobjects = resources.getAsDict(PdfName.XOBJECT);
		if (xobjects == null) {
			return out;
		}
		List<PdfName> names = new ArrayList<>(xobjects.getKeys());
		names.sort(Comparator.comparing(PdfName::toString));
		for (PdfName name : names) {
			PdfObject object = PdfReader.getPdfObject(xobjects.get(name));
			if (object instanceof PRStream stream) {
				out.add(PdfReader.getStreamBytesRaw(stream));
			}
		}
		return out;
	}
}
