package interchange;

import java.awt.Color;
import java.io.ByteArrayOutputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.EnumMap;
import java.util.EnumSet;
import java.util.HexFormat;
import java.util.List;
import java.util.Map;
import java.util.Set;

import analysis.AnalysisEnvironment;
import analysis.AnalysisJson;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.document.StorageOptions;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.file.openrocket.OpenRocketSaver;
import info.openrocket.core.file.svg.export.SVGBuilder;
import info.openrocket.core.file.svg.export.SVGExportOptions;
import info.openrocket.core.logging.ErrorSet;
import info.openrocket.core.logging.WarningSet;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.swing.gui.export.SVGRocketPartsExporter;
import probe.DeterministicUuids;

/**
 * The family svg-export of tools/openrocket-interchange (its README.md, "The family svg-export"): OpenRocket's SVG
 * parts export (File > Export as > SVG, the components' popup and the configuration dialog's menu: swing
 * gui/export/SVGRocketPartsExporter over core file/svg/export) of the 16 example designs and of synthetic designs,
 * with QtRocket's fixes of OpenRocket bugs 187, 188 and 189 applied (the tool fixes, {@link SvgPartsSheet.Fix}).
 * <p>
 * Every export is made three ways: by SVGRocketPartsExporter itself (OpenRocket's own sheet), by
 * {@link SvgPartsSheet} without a fix, which must give the same bytes (the program stops otherwise), and by
 * SvgPartsSheet with every fix: the sheet recorded, which QtRocket's SvgRocketPartsExporter writes. Each fix is also
 * left out once, and the exports it changes are listed in the manifest's toolFixes.
 * <p>
 * Arguments: {@code <repo> <out> <work> <commit> <build version> <dirty> example=<name>=<file>...} (the inputs of
 * kind example of tests/data/goldens/manifest.json, in its order).
 */
public final class SvgExportGoldens {

	static final int SCHEMA_VERSION = 1;
	static final String NO_PARTS = "No exportable components found.";

	/** An option set of the exports: its name and the options. */
	record OptionSet(String name, String description, SVGExportOptions options) {
	}

	/**
	 * The option sets: the dialog's (OpenRocket's preferences' defaults, as SvgOptionsDialog builds them), every
	 * other option (the crosshair, other colours, a wider stroke, no spacing) and one without labels (a grey stroke
	 * and a wider spacing).
	 */
	static final List<OptionSet> OPTION_SETS = List.of(
			new OptionSet("dialog", "the SVG Export Options dialog's defaults (the preferences' defaults)",
					new SVGExportOptions(Color.BLACK, 0.1, false, Color.GRAY, 2.0, true, Color.BLACK, 0.01)),
			new OptionSet("crosshair", "a red 0.25 mm stroke, a blue 5 mm crosshair, green labels, no part spacing",
					new SVGExportOptions(Color.RED, 0.25, true, Color.BLUE, 5.0, true, new Color(0, 128, 0), 0.0)),
			new OptionSet("unlabelled", "a dark grey 0.5 mm stroke, no crosshair, no labels, a part spacing of 25 mm",
					new SVGExportOptions(new Color(64, 64, 64), 0.5, false, Color.GRAY, 2.0, false, Color.BLACK,
							0.025)));

	/** The option sets of an example's sheets (the singles are exported with the first). */
	static final List<String> EXAMPLE_SHEETS = List.of("dialog", "crosshair");
	/** The option sets of a synthetic design's sheets. */
	static final List<String> SYNTHETIC_SHEETS = List.of("dialog", "crosshair", "unlabelled");

	private final Path tmp;
	private final Map<SvgPartsSheet.Fix, List<String>> fixChanges = new EnumMap<>(SvgPartsSheet.Fix.class);
	private int exports;

	private SvgExportGoldens(Path tmp) {
		this.tmp = tmp;
		for (SvgPartsSheet.Fix fix : SvgPartsSheet.Fix.values()) {
			fixChanges.put(fix, new ArrayList<>());
		}
	}

	public static void main(String[] args) throws Exception {
		DeterministicUuids.install();
		Path repo = Path.of(args[0]);
		Path out = Path.of(args[1]);
		Path work = Path.of(args[2]);
		AnalysisEnvironment.bootstrap(repo, work);
		if (!System.lineSeparator().equals("\n")) {
			throw new IllegalStateException("the line separator is not \\n: the sheets are written with Linux's");
		}
		Path tmp = work.resolve("svg-export");
		Files.createDirectories(tmp);
		SvgExportGoldens goldens = new SvgExportGoldens(tmp);

		List<Object> inputs = AnalysisJson.array();
		for (int i = 6; i < args.length; i++) {
			String[] parts = args[i].split("=", 3);
			if (!parts[0].equals("example")) {
				throw new IllegalArgumentException("not an example input: " + args[i]);
			}
			System.err.println(parts[1]);
			goldens.example(repo, out, parts[1], parts[2]);
			inputs.add(inputEntry(parts[1], "example"));
		}
		for (String name : SyntheticDesigns.names()) {
			System.err.println(name);
			goldens.synthetic(out, name);
			inputs.add(inputEntry(name, "synthetic"));
		}
		AnalysisJson.write(out.resolve("manifest.json"),
				goldens.manifest(args[3], args[4], Boolean.parseBoolean(args[5]), inputs));
		System.err.println(goldens.exports + " exports, each the same as SVGRocketPartsExporter's without the fixes");
	}

	private static Map<String, Object> inputEntry(String name, String kind) {
		Map<String, Object> entry = AnalysisJson.object();
		entry.put("name", name);
		entry.put("kind", kind);
		entry.put("table", name + "/export.json");
		return entry;
	}

	// ------------------------------------------------------------------------------------------ the inputs

	/** An example: its sheets, and the export of each component the dialog offers, alone. */
	private void example(Path repo, Path out, String name, String file) throws Exception {
		DeterministicUuids.reseed(name);
		OpenRocketDocument document = new GeneralRocketLoader(repo.resolve(file).toFile()).load();
		AnalysisEnvironment.settle(document.getRocket());

		List<RocketComponent> offered = SVGRocketPartsExporter.collectExportableComponents(document);
		Path dir = out.resolve(name);
		Map<String, Object> table = AnalysisJson.object();
		table.put("schema", "svg-export");
		table.put("schemaVersion", SCHEMA_VERSION);
		table.put("input", name);
		table.put("kind", "example");
		table.put("source", file);
		table.put("sheets", sheets(name, dir, offered, EXAMPLE_SHEETS));
		table.put("singles", EXAMPLE_SHEETS.get(0));
		List<Object> components = AnalysisJson.array();
		SVGExportOptions singleOptions = optionSet(EXAMPLE_SHEETS.get(0)).options();
		for (int index = 0; index < offered.size(); index++) {
			RocketComponent component = offered.get(index);
			Map<String, Object> entry = componentEntry(component);
			byte[] alone = export(name + "/alone/" + index, List.of(component), singleOptions);
			entry.put("alone", alone == null ? null : digest(alone));
			components.add(entry);
		}
		table.put("offered", components);
		AnalysisJson.write(dir.resolve("export.json"), table);
	}

	/** A synthetic design: saved as .ork, loaded back as OpenRocket loads it, and its sheets. */
	private void synthetic(Path out, String name) throws Exception {
		DeterministicUuids.reseed(name);
		SyntheticDesigns.Design design = SyntheticDesigns.build(name);
		Path dir = out.resolve(name);
		Files.createDirectories(dir);
		Path designFile = dir.resolve("design.ork");
		Files.write(designFile, saveXml(OpenRocketDocumentFactory.createDocumentFromRocket(design.rocket())));

		DeterministicUuids.reseed(name + "/load");
		OpenRocketDocument document = new GeneralRocketLoader(designFile.toFile()).load();
		AnalysisEnvironment.settle(document.getRocket());
		SyntheticDesigns.checkLoaded(name, document.getRocket());

		List<RocketComponent> offered = SVGRocketPartsExporter.collectExportableComponents(document);
		Map<String, Object> table = AnalysisJson.object();
		table.put("schema", "svg-export");
		table.put("schemaVersion", SCHEMA_VERSION);
		table.put("input", name);
		table.put("kind", "synthetic");
		table.put("description", design.description());
		table.put("source", "design.ork");
		table.put("sheets", sheets(name, dir, offered, SYNTHETIC_SHEETS));
		table.put("singles", null);
		List<Object> components = AnalysisJson.array();
		for (RocketComponent component : offered) {
			components.add(componentEntry(component));
		}
		table.put("offered", components);
		AnalysisJson.write(dir.resolve("export.json"), table);
	}

	/** Writes the Select All sheet of {@code offered} with each option set of {@code names} into {@code dir}. */
	private List<Object> sheets(String input, Path dir, List<RocketComponent> offered, List<String> names)
			throws Exception {
		List<Object> sheets = AnalysisJson.array();
		for (String options : names) {
			String file = options + ".svg";
			byte[] sheet = export(input + "/" + file, offered, optionSet(options).options());
			if (sheet == null) {
				throw new IllegalStateException(input + ": the whole design has no part");
			}
			Files.createDirectories(dir);
			Files.write(dir.resolve(file), sheet);
			Map<String, Object> entry = AnalysisJson.object();
			entry.put("options", options);
			entry.put("file", file);
			entry.putAll(digest(sheet));
			sheets.add(entry);
		}
		return sheets;
	}

	/** A component the dialog offers: its golden path, Java class, and name. */
	private static Map<String, Object> componentEntry(RocketComponent component) {
		Map<String, Object> entry = AnalysisJson.object();
		entry.put("path", AnalysisEnvironment.pathOf(component));
		entry.put("class", component.getClass().getCanonicalName());
		entry.put("name", component.getName());
		return entry;
	}

	// ------------------------------------------------------------------------------------------ the exports

	/**
	 * The sheet of {@code components} with {@code options} and every tool fix, or null when they have no part,
	 * after checking that SvgPartsSheet without the fixes gives SVGRocketPartsExporter's own bytes, and recording the
	 * fixes that change it (under {@code label}).
	 */
	private byte[] export(String label, List<RocketComponent> components, SVGExportOptions options) throws Exception {
		exports++;
		byte[] openRocket = openRocketExport(components, options);
		byte[] faithful = sheetExport(components, options, SvgPartsSheet.NO_FIXES);
		if (!Arrays.equals(openRocket, faithful)) {
			throw new IllegalStateException(label + ": SvgPartsSheet without the fixes is not SVGRocketPartsExporter's"
					+ " sheet");
		}
		byte[] fixed = sheetExport(components, options, SvgPartsSheet.ALL_FIXES);
		for (SvgPartsSheet.Fix fix : SvgPartsSheet.Fix.values()) {
			Set<SvgPartsSheet.Fix> others = EnumSet.copyOf(SvgPartsSheet.ALL_FIXES);
			others.remove(fix);
			if (!Arrays.equals(sheetExport(components, options, others), fixed)) {
				fixChanges.get(fix).add(label);
			}
		}
		return fixed;
	}

	/** SVGRocketPartsExporter.export(components, file, options), or null when it finds no part. */
	private byte[] openRocketExport(List<RocketComponent> components, SVGExportOptions options) throws Exception {
		Path file = tmp.resolve("openrocket.svg");
		Files.deleteIfExists(file);
		try {
			new SVGRocketPartsExporter().export(components, file.toFile(), options);
		} catch (IllegalStateException e) {
			if (!NO_PARTS.equals(e.getMessage())) {
				throw e;
			}
			return null;
		}
		return Files.readAllBytes(file);
	}

	/** SvgPartsSheet's sheet with {@code fixes}, written by SVGBuilder.writeToFile(), or null without a part. */
	private byte[] sheetExport(List<RocketComponent> components, SVGExportOptions options,
			Set<SvgPartsSheet.Fix> fixes) throws Exception {
		SVGBuilder builder = new SVGBuilder();
		if (!SvgPartsSheet.build(builder, components, options, fixes)) {
			return null;
		}
		Path file = tmp.resolve("sheet.svg");
		Files.deleteIfExists(file);
		builder.writeToFile(file.toFile());
		return Files.readAllBytes(file);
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

	private static OptionSet optionSet(String name) {
		for (OptionSet set : OPTION_SETS) {
			if (set.name().equals(name)) {
				return set;
			}
		}
		throw new IllegalArgumentException("no option set " + name);
	}

	private static List<Object> rgb(Color color) {
		return AnalysisJson.list(color.getRed(), color.getGreen(), color.getBlue());
	}

	private Map<String, Object> manifest(String commit, String version, boolean dirty, List<Object> inputs) {
		Map<String, Object> root = AnalysisJson.object();
		root.put("schema", "svg-export-manifest");
		root.put("schemaVersion", SCHEMA_VERSION);
		root.put("generator", "tools/openrocket-interchange/generate.sh svg-export (SvgExportGoldens)");
		Map<String, Object> openrocket = AnalysisJson.object();
		openrocket.put("commit", commit);
		openrocket.put("version", version);
		openrocket.put("dirty", dirty);
		openrocket.put("javaVersion", System.getProperty("java.version"));
		root.put("openrocket", openrocket);
		List<Object> options = AnalysisJson.array();
		for (OptionSet set : OPTION_SETS) {
			SVGExportOptions o = set.options();
			Map<String, Object> entry = AnalysisJson.object();
			entry.put("name", set.name());
			entry.put("description", set.description());
			entry.put("strokeColor", rgb(o.getStrokeColor()));
			entry.put("strokeWidthMm", o.getStrokeWidthMm());
			entry.put("drawCrosshair", o.isDrawCrosshair());
			entry.put("crosshairColor", rgb(o.getCrosshairColor()));
			entry.put("crosshairSizeMm", o.getCrosshairSizeMm());
			entry.put("showLabels", o.isShowLabels());
			entry.put("labelColor", rgb(o.getLabelColor()));
			entry.put("partSpacingM", o.getPartSpacingM());
			options.add(entry);
		}
		root.put("options", options);
		List<Object> fixes = AnalysisJson.array();
		for (SvgPartsSheet.Fix fix : SvgPartsSheet.Fix.values()) {
			Map<String, Object> entry = AnalysisJson.object();
			entry.put("bug", fix.bug);
			entry.put("description", fix.description);
			entry.put("changes", new ArrayList<Object>(fixChanges.get(fix)));
			fixes.add(entry);
		}
		root.put("toolFixes", fixes);
		root.put("inputs", inputs);
		return root;
	}
}
