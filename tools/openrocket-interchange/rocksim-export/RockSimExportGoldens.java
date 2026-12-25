package interchange;

import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.HexFormat;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;

import analysis.AnalysisEnvironment;
import analysis.AnalysisJson;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.StorageOptions;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.file.RocketLoadException;
import info.openrocket.core.file.openrocket.OpenRocketSaver;
import info.openrocket.core.logging.ErrorSet;
import info.openrocket.core.logging.Warning;
import info.openrocket.core.logging.WarningSet;
import info.openrocket.core.rocketcomponent.RocketComponent;
import interchange.rocksimexport.RockSimExportFixes;
import probe.DeterministicUuids;

/**
 * The family rocksim-export of tools/openrocket-interchange (its README.md, "The family rocksim-export"):
 * OpenRocket's RockSim export (File > Export as > RockSim: core file/rocksim/export, RockSimSaver over its JAXB data
 * transfer objects) of the 16 example designs, of four synthetic designs and of two hand-made trees, with QtRocket's
 * fixes of the export's defects applied (the tool fixes: fixes.py's edits of copies of OpenRocket's sources, behind
 * {@link RockSimExportFixes}).
 * <p>
 * Every export is made by OpenRocket's own classes (its own text), by the copies with every fix off, which must
 * give the same text (the program stops otherwise), and by the copies with every fix on: the text recorded, which
 * QtRocket's export writes. Each fix is also left out once, and the exports it changes are listed in the manifest's
 * toolFixes. The recorded text is then read back by OpenRocket's GeneralRocketLoader: its warnings and the tree it
 * gives are recorded as they are.
 * <p>
 * Arguments: {@code <repo> <out> <work> <commit> <build version> <dirty> <fixes.txt> example=<name>=<file>...} (the
 * table fixes.py wrote, and the inputs of kind example of tests/data/goldens/manifest.json, in its order).
 */
public final class RockSimExportGoldens {

	static final int SCHEMA_VERSION = 1;

	/** A fix as fixes.py describes it (a line of fixes.txt). */
	record Fix(String id, String bug, String title, String source, String java, String qtrocket) {
	}

	/** One of the three ways an export is made: the text it gives. */
	interface Marshal {
		String text() throws Exception;
	}

	/**
	 * An export's entries of export.json: of "exports" (its file, size and digest, and those of OpenRocket's own
	 * text), of "reimports" (what OpenRocket's loader says of the file) and of "reimportComponents" (the tree it
	 * gives).
	 */
	record Exported(Map<String, Object> export, Map<String, Object> reimport, List<Object> components) {
	}

	private final Path tmp;
	private final List<Fix> fixes;
	private final Map<String, List<String>> fixChanges = new LinkedHashMap<>();
	private int exports;

	private RockSimExportGoldens(Path tmp, List<Fix> fixes) {
		this.tmp = tmp;
		this.fixes = fixes;
		for (Fix fix : fixes) {
			fixChanges.put(fix.id(), new ArrayList<>());
		}
	}

	public static void main(String[] args) throws Exception {
		DeterministicUuids.install();
		Path repo = Path.of(args[0]);
		Path out = Path.of(args[1]);
		Path work = Path.of(args[2]);
		AnalysisEnvironment.bootstrap(repo, work);
		if (!System.lineSeparator().equals("\n")) {
			throw new IllegalStateException("the line separator is not \\n: the exports are written with Linux's");
		}
		Path tmp = work.resolve("rocksim-export");
		Files.createDirectories(tmp);
		RockSimExportGoldens goldens = new RockSimExportGoldens(tmp, readFixes(Path.of(args[6])));

		List<Object> inputs = AnalysisJson.array();
		for (int i = 7; i < args.length; i++) {
			String[] parts = args[i].split("=", 3);
			if (!parts[0].equals("example")) {
				throw new IllegalArgumentException("not an example input: " + args[i]);
			}
			System.err.println(parts[1]);
			goldens.example(repo, out, parts[1], parts[2]);
			inputs.add(inputEntry(parts[1], "example"));
		}
		for (String name : RockSimSyntheticDesigns.names()) {
			System.err.println(name);
			goldens.synthetic(out, name);
			inputs.add(inputEntry(name, "synthetic"));
		}
		System.err.println(RockSimTextRules.NAME);
		goldens.textRules(out);
		inputs.add(inputEntry(RockSimTextRules.NAME, "text-rules"));

		AnalysisJson.write(out.resolve("manifest.json"),
				goldens.manifest(args[3], args[4], Boolean.parseBoolean(args[5]), inputs));
		System.err.println(goldens.exports + " exports, each the same as OpenRocket's own without the fixes");
	}

	/** The fixes of fixes.txt, which must be {@link RockSimExportFixes#IDS} in their order. */
	private static List<Fix> readFixes(Path file) throws Exception {
		List<Fix> fixes = new ArrayList<>();
		List<String> ids = new ArrayList<>();
		for (String line : Files.readAllLines(file, StandardCharsets.UTF_8)) {
			String[] fields = line.split("\t", -1);
			if (fields.length != 6) {
				throw new IllegalStateException("fixes.txt: not six fields: " + line);
			}
			fixes.add(new Fix(fields[0], fields[1], fields[2], fields[3], fields[4], fields[5]));
			ids.add(fields[0]);
		}
		if (!ids.equals(RockSimExportFixes.IDS)) {
			throw new IllegalStateException("fixes.py's fixes " + ids + " are not RockSimExportFixes' "
					+ RockSimExportFixes.IDS);
		}
		return fixes;
	}

	private static Map<String, Object> inputEntry(String name, String kind) {
		Map<String, Object> entry = AnalysisJson.object();
		entry.put("name", name);
		entry.put("kind", kind);
		entry.put("table", name + "/export.json");
		return entry;
	}

	// ------------------------------------------------------------------------------------------ the inputs

	/** An example: loaded and settled as the goldens' harness does, and exported. */
	private void example(Path repo, Path out, String name, String file) throws Exception {
		DeterministicUuids.reseed(name);
		OpenRocketDocument document = new GeneralRocketLoader(repo.resolve(file).toFile()).load();
		AnalysisEnvironment.settle(document.getRocket());

		Map<String, Object> table = table(name, "example");
		table.put("description", null);
		table.put("source", file);
		writeTable(out, name, table, List.of(designExport(out, name, document)));
	}

	/** A synthetic design: saved as .ork, loaded back as OpenRocket loads it, settled, and exported. */
	private void synthetic(Path out, String name) throws Exception {
		DeterministicUuids.reseed(name);
		RockSimSyntheticDesigns.Design design = RockSimSyntheticDesigns.build(name);
		Path dir = out.resolve(name);
		Files.createDirectories(dir);
		Path designFile = dir.resolve("design.ork");
		Files.write(designFile, saveXml(design.document()));

		DeterministicUuids.reseed(name + "/load");
		GeneralRocketLoader loader = new GeneralRocketLoader(designFile.toFile());
		OpenRocketDocument document = loader.load();
		if (!loader.getWarnings().isEmpty()) {
			throw new IllegalStateException(name + ": OpenRocket loads its design.ork with " + loader.getWarnings());
		}
		AnalysisEnvironment.settle(document.getRocket());
		RockSimSyntheticDesigns.checkLoaded(name, design.document(), document);

		Map<String, Object> table = table(name, "synthetic");
		table.put("description", design.description());
		table.put("source", "design.ork");
		writeTable(out, name, table, List.of(designExport(out, name, document)));
	}

	/** The hand-made trees: marshalled as RockSimSaver marshals a document's. */
	private void textRules(Path out) throws Exception {
		String name = RockSimTextRules.NAME;
		DeterministicUuids.reseed(name);
		Map<String, Object> table = table(name, "text-rules");
		table.put("description", RockSimTextRules.DESCRIPTION);
		table.put("source", null);
		List<Exported> exported = new ArrayList<>();
		for (RockSimTextRules.Tree tree : RockSimTextRules.TREES) {
			exported.add(export(out, name, tree.file(), tree.description(),
					() -> RockSimTextRules.marshal(tree, RockSimTextRules.OPENROCKET_PACKAGE),
					() -> RockSimExportFixes.marshalled(RockSimTextRules.marshal(tree, RockSimTextRules.COPIES_PACKAGE))));
		}
		writeTable(out, name, table, exported);
	}

	private static Map<String, Object> table(String name, String kind) {
		Map<String, Object> table = AnalysisJson.object();
		table.put("schema", "rocksim-export");
		table.put("schemaVersion", SCHEMA_VERSION);
		table.put("input", name);
		table.put("kind", kind);
		return table;
	}

	/**
	 * Writes the input's export.json: {@code table} with its exports, what OpenRocket made of each when it read it
	 * back, and the trees it built then, one component per line (each names its export's file).
	 */
	private static void writeTable(Path out, String name, Map<String, Object> table, List<Exported> exported)
			throws Exception {
		List<Object> exports = AnalysisJson.array();
		List<Object> reimports = AnalysisJson.array();
		List<Object> components = AnalysisJson.array();
		for (Exported export : exported) {
			exports.add(export.export());
			reimports.add(export.reimport());
			components.addAll(export.components());
		}
		table.put("exports", exports);
		table.put("reimports", reimports);
		table.put("reimportComponents", components);
		AnalysisJson.write(out.resolve(name).resolve("export.json"), table);
	}

	// ------------------------------------------------------------------------------------------ the exports

	/** The export of a design, export.rkt: RockSimSaver.marshalToRockSim(document). */
	private Exported designExport(Path out, String name, OpenRocketDocument document) throws Exception {
		return export(out, name, "export.rkt", null,
				() -> new info.openrocket.core.file.rocksim.export.RockSimSaver().marshalToRockSim(document),
				() -> new interchange.rocksimexport.RockSimSaver().marshalToRockSim(document));
	}

	/**
	 * Writes the export {@code file} of the input {@code input}: the text of {@code copies} with every fix, as
	 * UTF-8 (as RockSimSaver.save() writes it), after checking that without the fixes it is the text of
	 * {@code openRocket}, and recording the fixes that change it. Returns its entries of export.json.
	 */
	private Exported export(Path out, String input, String file, String description, Marshal openRocket,
			Marshal copies) throws Exception {
		exports++;
		String label = input + "/" + file;
		String own = openRocket.text();
		if (own == null) {
			throw new IllegalStateException(label + ": OpenRocket's export failed (its log says why)");
		}
		RockSimExportFixes.set(Set.of());
		String faithful = copies.text();
		if (!own.equals(faithful)) {
			throw new IllegalStateException(label + ": the copies without the fixes do not write OpenRocket's text");
		}
		RockSimExportFixes.set(RockSimExportFixes.all());
		String fixed = copies.text();
		if (fixed == null) {
			throw new IllegalStateException(label + ": the export with the fixes failed (the log says why)");
		}
		for (String id : RockSimExportFixes.IDS) {
			RockSimExportFixes.set(RockSimExportFixes.allBut(id));
			if (!fixed.equals(copies.text())) {
				fixChanges.get(id).add(label);
			}
		}
		RockSimExportFixes.set(Set.of());
		// The text's shape, which QtRocket's tests rely on: lines that end with a line feed alone (JAXB writes a
		// carriage return of a text as a character reference) and nothing after the last tag.
		if (fixed.indexOf('\r') >= 0 || fixed.endsWith("\n") || !fixed.startsWith("<RockSimDocument>")) {
			throw new IllegalStateException(label + ": not the text of a RockSim export");
		}

		byte[] bytes = fixed.getBytes(StandardCharsets.UTF_8);
		Path dir = out.resolve(input);
		Files.createDirectories(dir);
		Files.write(dir.resolve(file), bytes);
		Map<String, Object> entry = AnalysisJson.object();
		entry.put("file", file);
		entry.put("description", description);
		entry.putAll(digest(bytes));
		entry.put("openRocket", digest(own.getBytes(StandardCharsets.UTF_8)));
		List<Object> components = AnalysisJson.array();
		return new Exported(entry, reimport(input, file, bytes, components), components);
	}

	/**
	 * What OpenRocket's GeneralRocketLoader gives for the recorded text: whether it loads, its error otherwise, its
	 * warnings in their order and the tree it built, component by component in tree order. Recorded as it is: the
	 * import has defects of its own. The components go into {@code components}.
	 */
	private Map<String, Object> reimport(String input, String file, byte[] bytes, List<Object> components)
			throws Exception {
		Path dir = tmp.resolve("reimport");
		Files.createDirectories(dir);
		Path copy = dir.resolve(file);
		Files.write(copy, bytes);
		DeterministicUuids.reseed(input + "/" + file + "/reimport");
		GeneralRocketLoader loader = new GeneralRocketLoader(copy.toFile());
		Map<String, Object> entry = AnalysisJson.object();
		entry.put("file", file);
		List<Object> warnings = AnalysisJson.array();
		try {
			OpenRocketDocument document = loader.load();
			entry.put("loads", true);
			entry.put("error", null);
			for (Warning warning : loader.getWarnings()) {
				warnings.add(warning.toString());
			}
			for (RocketComponent component : AnalysisEnvironment.components(document.getRocket())) {
				Map<String, Object> node = AnalysisJson.object();
				node.put("file", file);
				node.put("depth", depthOf(component));
				node.put("class", component.getClass().getCanonicalName());
				node.put("name", component.getName());
				components.add(node);
			}
		} catch (RocketLoadException | RuntimeException e) {
			// The message of a file that is not read names the file: by its name alone here.
			entry.put("loads", false);
			entry.put("error", e.getClass().getName() + ": "
					+ String.valueOf(e.getMessage()).replace(copy.toString(), file));
			components.clear();
		}
		entry.put("warnings", warnings);
		Files.delete(copy);
		return entry;
	}

	private static int depthOf(RocketComponent component) {
		int depth = 0;
		for (RocketComponent c = component.getParent(); c != null; c = c.getParent()) {
			depth++;
		}
		return depth;
	}

	private static Map<String, Object> digest(byte[] bytes) throws Exception {
		Map<String, Object> digest = AnalysisJson.object();
		digest.put("size", bytes.length);
		digest.put("sha256", HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(bytes)));
		return digest;
	}

	/** OpenRocketSaver's XML of {@code document} without simulation data (GoldenDumper.saveXml()). */
	private static byte[] saveXml(OpenRocketDocument document) throws Exception {
		StorageOptions options = new StorageOptions();
		options.setSaveSimulationData(false);
		WarningSet warnings = new WarningSet();
		ErrorSet errors = new ErrorSet();
		ByteArrayOutputStream out = new ByteArrayOutputStream(1 << 16);
		new OpenRocketSaver().save(out, document, options, warnings, errors);
		if (!errors.isEmpty() || !warnings.isEmpty()) {
			throw new IllegalStateException("OpenRocketSaver reported " + errors + " " + warnings);
		}
		return out.toByteArray();
	}

	// ------------------------------------------------------------------------------------------ the manifest

	/**
	 * The manifest. It names the OpenRocket commit and build, but not the Java that ran it (the Java version's
	 * last part changes with every update of the JDK 17 the files are made with, and the manifest is compared
	 * byte for byte by generate.sh --check).
	 */
	private Map<String, Object> manifest(String commit, String version, boolean dirty, List<Object> inputs) {
		Map<String, Object> root = AnalysisJson.object();
		root.put("schema", "rocksim-export-manifest");
		root.put("schemaVersion", SCHEMA_VERSION);
		root.put("generator", "tools/openrocket-interchange/generate.sh rocksim-export (RockSimExportGoldens)");
		Map<String, Object> openrocket = AnalysisJson.object();
		openrocket.put("commit", commit);
		openrocket.put("version", version);
		openrocket.put("dirty", dirty);
		root.put("openrocket", openrocket);
		List<Object> toolFixes = AnalysisJson.array();
		for (Fix fix : fixes) {
			Map<String, Object> entry = AnalysisJson.object();
			entry.put("id", fix.id());
			entry.put("bug", fix.bug());
			entry.put("title", fix.title());
			entry.put("source", fix.source());
			entry.put("java", fix.java());
			entry.put("qtrocket", fix.qtrocket());
			entry.put("changes", new ArrayList<Object>(fixChanges.get(fix.id())));
			toolFixes.add(entry);
		}
		root.put("toolFixes", toolFixes);
		root.put("inputs", inputs);
		return root;
	}
}
