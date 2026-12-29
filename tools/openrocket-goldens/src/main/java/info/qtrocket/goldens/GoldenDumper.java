package info.qtrocket.goldens;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.file.FileVisitOption;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.HexFormat;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;
import java.util.TreeSet;
import java.util.function.Consumer;
import java.util.function.Supplier;
import java.util.stream.Stream;
import java.util.zip.Deflater;
import java.util.zip.GZIPOutputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

import javax.xml.parsers.DocumentBuilderFactory;

import org.w3c.dom.Node;
import org.w3c.dom.NodeList;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Injector;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.document.StorageOptions;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.file.GeneralRocketSaver;
import info.openrocket.core.file.openrocket.OpenRocketSaver;
import info.openrocket.core.logging.ErrorSet;
import info.openrocket.core.logging.Warning;
import info.openrocket.core.logging.WarningSet;
import info.openrocket.core.models.wind.MultiLevelPinkNoiseWindModel;
import info.openrocket.core.models.wind.PinkNoiseWindModel;
import info.openrocket.core.models.wind.WindModelType;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preset.ComponentPreset;
import info.openrocket.core.preset.xml.OpenRocketComponentLoader;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.FlightConfiguration;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.simulation.DefaultSimulationOptionFactory;
import info.openrocket.core.simulation.SimulationOptions;
import info.openrocket.core.simulation.SimulationStepperMethod;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.BuildProperties;
import info.openrocket.core.util.DecalNotFoundException;
import info.openrocket.core.util.GeodeticComputationStrategy;
import info.openrocket.core.util.MathUtil;
import info.openrocket.core.util.TestRockets;

/**
 * Dumps OpenRocket reference data ("goldens") for the C++ port. See README.md for what is dumped,
 * the file formats and how to regenerate.
 * <p>
 * Usage: {@code GoldenDumper --openrocket <checkout> --examples <dir> --legacy <dir> --rocksim <dir> --out <dir>
 * --work <dir> [--commit <hash>] [--preset-commit <hash>] [--dirty true|false]
 * [--stable-examples documents|full|none] [--uuid-salt <text>] [--last-bit <pattern>]
 * [--only <input name>]...}
 */
public final class GoldenDumper {

	/** Version of the golden file schema; bump it when a field changes meaning or disappears. */
	static final int SCHEMA_VERSION = 1;

	/** Output directory prefixes owned by this dumper (anything else in the output directory is kept). */
	private static final String EXAMPLE_PREFIX = "example-";
	private static final String TEST_ROCKET_PREFIX = "testrocket-";
	/** The re-saves of the design files of tests/data/ork (the legacy files). */
	private static final String LEGACY_PREFIX = "legacy-";
	/** The re-saves of the saver-coverage documents ({@link CoverageDocuments}). */
	private static final String COVERAGE_PREFIX = "coverage-";
	/** The imports of the RockSim design files of tests/data/rkt. */
	private static final String ROCKSIM_PREFIX = "rocksim-";
	/** What the manifest calls the RockSim imports (the kind of the entries of its "rocksim"). */
	private static final String ROCKSIM_KIND = "rocksim";
	/** RockSim's launch lug and its two diameters, in millimetres (RockSimCommonConstants, LaunchLugHandler). */
	private static final String ROCKSIM_LAUNCH_LUG = "LaunchLug";
	private static final String ROCKSIM_OUTER_DIAMETER = "OD";
	private static final String ROCKSIM_INNER_DIAMETER = "ID";
	private static final String ROCKSIM_LENGTH = "Len";
	/** From RockSim's diameters to OpenRocket's radii (RockSimCommonConstants.ROCKSIM_TO_OPENROCKET_RADIUS). */
	private static final int ROCKSIM_TO_RADIUS = 2000;
	/** From RockSim's lengths to OpenRocket's (RockSimCommonConstants.ROCKSIM_TO_OPENROCKET_LENGTH). */
	private static final int ROCKSIM_TO_LENGTH = 1000;
	/** The number of the OpenRocket bug {@link #fixLaunchLugs} fixes, and what the manifest says of the fix. */
	private static final int LAUNCH_LUG_BUG = 221;
	private static final String LAUNCH_LUG_FIX = "Import: a RockSim launch lug's ID sets its outer radius. "
			+ "OpenRocket's LaunchLugHandler (LaunchLugHandler.java:61-68) gives the ID to LaunchLug.setInnerRadius() "
			+ "(LaunchLug.java:71-79), which keeps the wall of a new lug, 1 mm, and moves the outside, whatever the OD. "
			+ "Fixed right after the import, before anything is read of the design: each lug gets the outer radius "
			+ "OD / 2000 and the wall OD / 2000 - ID / 2000 of its element, as QtRocket's import gives it.";

	/**
	 * The examples whose re-save WITH simulation data is dumped as well ({@code resave-data/rocket.ork.gz}).
	 * Between them they hold stored events of every kind the examples have but TUMBLE (which "3D printable
	 * nose cone and fins", "Parallel booster staging" and "Three stage low power rocket" store), stored
	 * warnings with their sources, several branches (the boosters of "Deployable payload") and the 70 columns
	 * of "Pods--powered with recovery deployment"; 0.4 MB compressed.
	 */
	private static final List<String> DATA_RESAVE_EXAMPLES = List.of("example-deployable-payload",
			"example-pods-powered-with-recovery-deployment");

	/**
	 * The digests of the component presets of the environment of the legacy files: the six presets the
	 * example designs name, which are the presets the C++ tests have (tests/core/rocket/preset/ExamplePresets.h)
	 * until QtRocket reads preset files. With them OpenRocket finds what QtRocket finds, and its re-save of a
	 * legacy file is what a port of its saver writes for QtRocket's load of the file.
	 */
	private static final Set<String> EXAMPLE_PRESET_DIGESTS = Set.of("e9c3e97d32e96762f65e051d74cb9fd7",
			"b595c8a31baaf325291d5c957f3940f8", "9a96b8806749e790db29bacfbc70eb1e", "18363dec5642206a109389ef48efcb32",
			"a59dec8e4034a2fee5955dbf4ff07f1c", "6f564a198c80de3af437608827fa1bc1");

	/** The subdirectory of an input directory that holds the input's stable-step set. */
	private static final String STABLE_DIR = "stable";

	/**
	 * A pass over an input. The default pass writes every file of the input. The stable pass, which
	 * follows it, builds or loads the design once more from the same UUID seed and repeats the default
	 * pass call by call, so that its simulations meet the same objects with the same ids in the same
	 * state; it writes only the simulations, each run with {@link SimulationDumper#STABLE_TIME_STEP},
	 * into the input's {@value #STABLE_DIR}/ directory, and checks that every other file it would write
	 * is, byte for byte, the one the default pass wrote. Nothing the default pass writes depends on
	 * whether a stable pass follows.
	 */
	private enum Pass {
		DEFAULT, STABLE
	}

	/**
	 * What is written of the stable-step set of the example inputs (that of the test rockets is always
	 * written with its time series). The stable pass is the same whatever is written: only
	 * {@link SimulationDumper#dump} leaves the time series out.
	 */
	private enum StableExamples {
		/**
		 * The simulation documents without the time series of their branches: the committed goldens
		 * (the time series of the examples' stable-step set would add 37 MB).
		 */
		DOCUMENTS("documents"),
		/** The documents and the time series, as for the test rockets: scratch dumps. */
		FULL("full"),
		/** No stable-step set of the examples (no stable pass over them). */
		NONE("none");

		private final String option;

		StableExamples(String option) {
			this.option = option;
		}

		static StableExamples parse(String option, String value) {
			for (StableExamples choice : values()) {
				if (choice.option.equals(value)) {
					return choice;
				}
			}
			throw new IllegalArgumentException(option + " expects documents, full or none, not " + value);
		}
	}

	/** The TestRockets factories, in the order and under the directory names of the goldens. */
	private static final Map<String, Supplier<Rocket>> TEST_ROCKETS = new LinkedHashMap<>();
	static {
		TEST_ROCKETS.put("estes-alpha-iii", TestRockets::makeEstesAlphaIII);
		TEST_ROCKETS.put("beta", TestRockets::makeBeta);
		TEST_ROCKETS.put("simple-2-stage", TestRockets::makeSimple2Stage);
		TEST_ROCKETS.put("big-blue", TestRockets::makeBigBlue);
		TEST_ROCKETS.put("iso-haisu", TestRockets::makeIsoHaisu);
		TEST_ROCKETS.put("falcon-9-heavy", TestRockets::makeFalcon9Heavy);
		TEST_ROCKETS.put("multi-stage-event-test-rocket", TestRockets::makeMultiStageEventTestRocket);
		TEST_ROCKETS.put("end-plate-rocket", TestRockets::makeEndPlateRocket);
		TEST_ROCKETS.put("estes-alpha-iii-with-pods", TestRockets::makeEstesAlphaIIIWithPods);
		TEST_ROCKETS.put("estes-alpha-iii-with-motor-pods", TestRockets::makeEstesAlphaIIIWithMotorPods);
		TEST_ROCKETS.put("estes-alpha-iii-with-second-motor", TestRockets::makeEstesAlphaIIIWithSecondMotor);
		TEST_ROCKETS.put("estes-alpha-iii-with-inline-pod", TestRockets::makeEstesAlphaIIIwithInlinePod);
		TEST_ROCKETS.put("cluster-pods", TestRockets::makeClusterPods);
	}

	/** The Java method each TestRockets entry calls (for the manifest). */
	private static final Map<String, String> TEST_ROCKET_METHODS = Map.ofEntries(
			Map.entry("estes-alpha-iii", "makeEstesAlphaIII"), Map.entry("beta", "makeBeta"),
			Map.entry("simple-2-stage", "makeSimple2Stage"), Map.entry("big-blue", "makeBigBlue"),
			Map.entry("iso-haisu", "makeIsoHaisu"), Map.entry("falcon-9-heavy", "makeFalcon9Heavy"),
			Map.entry("multi-stage-event-test-rocket", "makeMultiStageEventTestRocket"),
			Map.entry("end-plate-rocket", "makeEndPlateRocket"),
			Map.entry("estes-alpha-iii-with-pods", "makeEstesAlphaIIIWithPods"),
			Map.entry("estes-alpha-iii-with-motor-pods", "makeEstesAlphaIIIWithMotorPods"),
			Map.entry("estes-alpha-iii-with-second-motor", "makeEstesAlphaIIIWithSecondMotor"),
			Map.entry("estes-alpha-iii-with-inline-pod", "makeEstesAlphaIIIwithInlinePod"),
			Map.entry("cluster-pods", "makeClusterPods"));

	/**
	 * A harness-defined extra simulation of a test rocket: the default simulation of one flight
	 * configuration with one option changed, for code paths that no document simulation uses (the RK6
	 * stepper, WGS84 geodetics, the multi-level wind model). {@code description} is written into the
	 * simulation's JSON ({@code variant}).
	 */
	private record Variant(String testRocket, String configurationName, String label, String description,
			Consumer<SimulationOptions> apply) {
	}

	/** The variants, in the order they are appended to the document's simulations. */
	private static final List<Variant> VARIANTS = List.of(
			new Variant("estes-alpha-iii", "[C6-5]", "RK6 stepper", "stepperMethod = RK6",
					options -> options.setSimulationStepperMethodChoice(SimulationStepperMethod.RK6)),
			new Variant("estes-alpha-iii", "[C6-5]", "WGS84 geodetics", "geodeticComputation = WGS84",
					options -> options.setGeodeticComputation(GeodeticComputationStrategy.WGS84)),
			new Variant("estes-alpha-iii", "[C6-5]", "multi-level wind",
					"windModelType = MULTI_LEVEL; levels (altitude m, speed m/s, direction rad): "
							+ "(0, 2, pi/2), (100, 4, 2.2), (200, 6, 3)",
					GoldenDumper::useMultiLevelWind));

	private GoldenDumper() {
	}

	private static final class Arguments {
		Path openrocket;
		Path examples;
		/** The directory of the legacy design files (tests/data/ork). */
		Path legacy;
		/** The directory of the RockSim design files (tests/data/rkt). */
		Path rocksim;
		Path out;
		Path work;
		String commit = "unknown";
		String presetCommit = "unknown";
		boolean dirty = false;
		/** What is written of the stable-step set of the example inputs (the test rockets' always is). */
		StableExamples stableExamples = StableExamples.DOCUMENTS;
		/**
		 * Appended to the name of an input when the UUID sequence is seeded from it. Empty for the
		 * committed goldens; anything else gives every component another id (and OpenRocket's hash maps
		 * another order), to measure how reproducible OpenRocket's results are.
		 */
		String uuidSalt = "";
		/**
		 * The last-bit perturbation of every simulation run, or null for the committed goldens. It does
		 * for the designs loaded from files, which keep their component ids, what the salt does for the
		 * test rockets (see {@link LastBitPerturbation}).
		 */
		LastBitPerturbation perturbation = null;
		final Set<String> only = new LinkedHashSet<>();
	}

	public static void main(String[] args) throws Exception {
		// Before anything creates a UUID (see DeterministicUuids).
		DeterministicUuids.install();
		Locale.setDefault(Locale.US);

		Arguments a = parse(args);
		Path core = a.openrocket.resolve("core");

		Map<String, Path> examplesByName = inputFiles(a.examples, EXAMPLE_PREFIX, ".ork");
		Map<String, Path> legacyByName = inputFiles(a.legacy, LEGACY_PREFIX, ".ork");
		Map<String, CoverageDocuments.Document> coverageByName = new LinkedHashMap<>();
		for (Map.Entry<String, CoverageDocuments.Document> entry : CoverageDocuments.DOCUMENTS.entrySet()) {
			coverageByName.put(COVERAGE_PREFIX + entry.getKey(), entry.getValue());
		}
		Map<String, Path> rockSimByName = inputFiles(a.rocksim, ROCKSIM_PREFIX, ".rkt");
		List<String> fileInputs = new ArrayList<>(examplesByName.keySet());
		fileInputs.addAll(legacyByName.keySet());
		fileInputs.addAll(coverageByName.keySet());
		fileInputs.addAll(rockSimByName.keySet());
		checkOnlyNames(a.only, fileInputs);

		Path processDirectory = useProcessDirectory(a.work);
		Environment environment = bootstrap(core, processDirectory);

		List<Map<String, Object>> inputs = new ArrayList<>();
		List<Object> withData = Json.array();
		cleanOutput(a.out, a.only);
		for (Map.Entry<String, Path> example : examplesByName.entrySet()) {
			String name = example.getKey();
			if (!a.only.isEmpty() && !a.only.contains(name)) {
				continue;
			}
			inputs.add(dumpExample(a, name, example.getValue(), withData));
		}
		for (Map.Entry<String, Supplier<Rocket>> entry : TEST_ROCKETS.entrySet()) {
			String name = TEST_ROCKET_PREFIX + entry.getKey();
			if (!a.only.isEmpty() && !a.only.contains(name)) {
				continue;
			}
			inputs.add(dumpTestRocket(a, name, entry.getKey(), entry.getValue()));
		}

		// The preset golden (presets/presets.json), in a full run only, with the injector of the inputs
		// above: what OpenRocket reads of the bundled preset files depends on nothing a run changes, and
		// PresetDumper alone writes the same bytes.
		Map<String, Object> presets = a.only.isEmpty() ? PresetDumper.writeTo(core, a.out) : null;

		// The inputs of the re-saves alone, after every other input: nothing they do can change a file of
		// the inputs above (they switch the injector, and load files no other input loads).
		List<Object> resaveInputs = Json.array();
		Injector legacyInjector = null;
		for (Map.Entry<String, Path> legacy : legacyByName.entrySet()) {
			String name = legacy.getKey();
			if (!a.only.isEmpty() && !a.only.contains(name)) {
				continue;
			}
			if (legacyInjector == null) {
				legacyInjector = legacyInjector(environment);
			}
			resaveInputs.add(dumpLegacy(a, name, legacy.getValue(), legacyInjector, processDirectory));
		}
		for (Map.Entry<String, CoverageDocuments.Document> coverage : coverageByName.entrySet()) {
			String name = coverage.getKey();
			if (!a.only.isEmpty() && !a.only.contains(name)) {
				continue;
			}
			resaveInputs.add(dumpCoverage(a, name, coverage.getValue(), processDirectory));
		}

		// The RockSim imports, after every other input (in the harness's environment, which the re-saves
		// gave back): whatever OpenRocket's static state keeps from an import cannot reach a file of the
		// inputs above, and the UUID sequence, reseeded per input, keeps the imports apart.
		List<Object> rockSimInputs = Json.array();
		List<Object> launchLugChanges = Json.array();
		for (Map.Entry<String, Path> rockSim : rockSimByName.entrySet()) {
			String name = rockSim.getKey();
			if (!a.only.isEmpty() && !a.only.contains(name)) {
				continue;
			}
			rockSimInputs.add(dumpRockSim(a, name, rockSim.getValue(), launchLugChanges));
		}

		if (a.only.isEmpty()) {
			Map<String, Object> resaves = Json.object();
			resaves.put("legacyPresetDigests", new ArrayList<Object>(new TreeSet<>(EXAMPLE_PRESET_DIGESTS)));
			resaves.put("withData", withData);
			resaves.put("inputs", resaveInputs);
			Map<String, Object> rocksim = Json.object();
			rocksim.put("inputs", rockSimInputs);
			Map<String, Object> launchLugFix = Json.object();
			launchLugFix.put("bug", LAUNCH_LUG_BUG);
			launchLugFix.put("description", LAUNCH_LUG_FIX);
			launchLugFix.put("changes", launchLugChanges);
			List<Object> toolFixes = Json.array();
			toolFixes.add(launchLugFix);
			rocksim.put("toolFixes", toolFixes);
			writeManifest(a, environment.databases(), inputs, resaves, rocksim, presets);
		} else {
			log("--only given: manifest.json not written");
		}
		log("done");
	}

	private static Arguments parse(String[] args) {
		Arguments a = new Arguments();
		for (int i = 0; i < args.length; i++) {
			String option = args[i];
			if (i + 1 >= args.length) {
				throw new IllegalArgumentException("Missing value for " + option);
			}
			String value = args[++i];
			switch (option) {
				case "--openrocket" -> a.openrocket = Path.of(value).toAbsolutePath().normalize();
				case "--examples" -> a.examples = Path.of(value).toAbsolutePath().normalize();
				case "--legacy" -> a.legacy = Path.of(value).toAbsolutePath().normalize();
				case "--rocksim" -> a.rocksim = Path.of(value).toAbsolutePath().normalize();
				case "--out" -> a.out = Path.of(value).toAbsolutePath().normalize();
				case "--work" -> a.work = Path.of(value).toAbsolutePath().normalize();
				case "--commit" -> a.commit = value;
				case "--preset-commit" -> a.presetCommit = value;
				case "--dirty" -> a.dirty = parseBoolean(option, value);
				case "--stable-examples" -> a.stableExamples = StableExamples.parse(option, value);
				case "--uuid-salt" -> a.uuidSalt = value;
				case "--last-bit" -> a.perturbation = LastBitPerturbation.parse(value);
				case "--only" -> a.only.add(value);
				default -> throw new IllegalArgumentException("Unknown option " + option);
			}
		}
		if (a.openrocket == null || a.examples == null || a.legacy == null || a.rocksim == null || a.out == null
				|| a.work == null) {
			throw new IllegalArgumentException(
					"Usage: GoldenDumper --openrocket <dir> --examples <dir> --legacy <dir> --rocksim <dir> --out <dir> "
							+ "--work <dir> "
							+ "[--commit <hash>] [--preset-commit <hash>] [--dirty true|false] "
							+ "[--stable-examples documents|full|none] [--uuid-salt <text>] "
							+ "[--last-bit <pattern>] [--only <name>]...");
		}
		return a;
	}

	private static boolean parseBoolean(String option, String value) {
		return switch (value) {
			case "true" -> true;
			case "false" -> false;
			default -> throw new IllegalArgumentException(option + " expects true or false, not " + value);
		};
	}

	/**
	 * The design files of {@code directory} (the names ending in {@code extension}, ".ork" or ".rkt", in any
	 * case), sorted by file name, by their input names: {@code prefix} and the {@link #slug} of the file name
	 * without its extension.
	 */
	private static Map<String, Path> inputFiles(Path directory, String prefix, String extension) throws IOException {
		List<Path> files;
		try (Stream<Path> list = Files.list(directory)) {
			files = list.filter(p -> p.getFileName().toString().toLowerCase(Locale.ROOT).endsWith(extension))
					.sorted(Comparator.comparing(p -> p.getFileName().toString()))
					.toList();
		}
		Map<String, Path> byName = new LinkedHashMap<>();
		for (Path file : files) {
			String stem = file.getFileName().toString().replaceFirst("[.][^.]+$", "");
			if (byName.put(prefix + slug(stem), file) != null) {
				throw new IllegalStateException("Two design files have the input name " + prefix + slug(stem));
			}
		}
		return byName;
	}

	/**
	 * Fails (before anything is deleted or written) when an {@code --only} name matches no input, listing
	 * the valid names: a typo would otherwise skip every input and still report success.
	 */
	private static void checkOnlyNames(Set<String> only, List<String> otherNames) {
		List<String> valid = new ArrayList<>(otherNames);
		for (String key : TEST_ROCKETS.keySet()) {
			valid.add(TEST_ROCKET_PREFIX + key);
		}
		List<String> unknown = only.stream().filter(name -> !valid.contains(name)).toList();
		if (!unknown.isEmpty()) {
			throw new IllegalArgumentException("--only: no input named " + String.join(", ", unknown)
					+ "; the inputs are: " + String.join(", ", valid));
		}
	}

	/**
	 * Makes the directory of this process under the work directory, for the files that concurrent
	 * dumpers must not share, and returns it. sqlite-jdbc gets it for its native library: it extracts
	 * the library into java.io.tmpdir under a name built from UUID.randomUUID(), which
	 * DeterministicUuids makes the same in every process, so concurrent dumpers would otherwise share
	 * (and delete) one file. The private copy of the motor database goes there as well
	 * ({@link #bootstrap}). The directory is deleted when the JVM exits (after the files in it, which
	 * are registered for deletion later).
	 */
	static Path useProcessDirectory(Path work) throws IOException {
		Path dir = work.resolve("process-" + ProcessHandle.current().pid());
		Files.createDirectories(dir);
		dir.toFile().deleteOnExit();
		System.setProperty("org.sqlite.tmpdir", dir.toString());
		return dir;
	}

	static void log(String message) {
		System.err.println("[goldens] " + message);
	}

	/**
	 * A file-system-safe name: lower-case ASCII letters and digits, every other run of characters
	 * replaced by one '-'.
	 */
	static String slug(String text) {
		StringBuilder sb = new StringBuilder();
		boolean dash = false;
		for (char c : text.toLowerCase(Locale.ROOT).toCharArray()) {
			if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
				if (dash && sb.length() > 0) {
					sb.append('-');
				}
				dash = false;
				sb.append(c);
			} else {
				dash = true;
			}
		}
		return sb.length() == 0 ? "unnamed" : sb.toString();
	}

	// ---------------------------------------------------------------------------------------------
	// OpenRocket bootstrap

	/**
	 * Sets up OpenRocket's Application exactly as its tests do: BaseTestCase.setUp() (Guice with
	 * ServicesForTesting overridden by PluginModule), then, as ExampleFilesTest.setUp() does for the
	 * example files, a second injector that also binds the component preset database (the .orc files
	 * of {@link #presetFiles}, sorted) and the bundled thrust curve database (initial_motors.db, read
	 * with ThrustCurveMotorSQLiteDatabase from a private copy in {@code processDirectory}, the
	 * directory of this process: a copy at a path that every dumper shares could be replaced by a
	 * concurrent one while this one reads it). Returns the databases with their description for the
	 * manifest.
	 */
	static Environment bootstrap(Path core, Path processDirectory) throws Exception {
		// BaseTestCase.setUp()
		Module testModule = new ServicesForTesting();
		Application.setInjector(Guice.createInjector(Modules.override(testModule).with(new PluginModule())));

		Map<String, Path> presetFiles = presetFiles(core);
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		OpenRocketComponentLoader presetLoader = new OpenRocketComponentLoader();
		for (Map.Entry<String, Path> entry : presetFiles.entrySet()) {
			try (InputStream is = Files.newInputStream(entry.getValue())) {
				List<ComponentPreset> loaded = new ArrayList<>(
						presetLoader.load(is, entry.getValue().getFileName().toString()));
				presets.addAll(loaded);
			}
		}

		Path bundledDb = core.resolve("src/main/resources/datafiles/thrustcurves/initial_motors.db");
		Path dbCopy = processDirectory.resolve("initial_motors.db");
		Files.copy(bundledDb, dbCopy, StandardCopyOption.REPLACE_EXISTING);
		dbCopy.toFile().deleteOnExit();
		List<ThrustCurveMotor> motorList = ThrustCurveMotorSQLiteDatabase.readDatabase(dbCopy.toFile());
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : motorList) {
			motors.addMotor(motor);
		}

		// ExampleFilesTest.setUp()
		Module applicationModule = new ServicesForTesting();
		Module pluginModule = new PluginModule();
		Module dbOverrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Injector injector = Guice.createInjector(Modules.override(applicationModule).with(dbOverrides), pluginModule);
		Application.setInjector(injector);

		Map<String, Object> o = Json.object();
		o.put("motorDatabase", "core/src/main/resources/datafiles/thrustcurves/initial_motors.db");
		o.put("motorDatabaseSha256", sha256(bundledDb));
		o.put("motorCount", motorList.size());
		o.put("presetFiles", new ArrayList<Object>(presetFiles.keySet()));
		Map<String, Object> presetSha256 = Json.object();
		for (Map.Entry<String, Path> entry : presetFiles.entrySet()) {
			presetSha256.put(entry.getKey(), sha256(entry.getValue()));
		}
		o.put("presetFileSha256", presetSha256);
		o.put("presetCount", presets.listAll().size());
		log("motor database: " + motorList.size() + " motors; presets: " + presets.listAll().size());
		return new Environment(o, presets, motors);
	}

	/**
	 * The databases of the run: the component presets and the motors the harness's injector binds, with
	 * their description for the manifest ({@code databases}).
	 */
	record Environment(Map<String, Object> databases, ComponentPresetDatabase presets,
			ThrustCurveMotorSetDatabase motors) {
	}

	/**
	 * The injector of the legacy files: the harness's, with the presets of {@link #EXAMPLE_PRESET_DIGESTS}
	 * alone (taken from the harness's preset database, which has to hold each of them once). Made after
	 * every input of the other kinds is written, so that nothing it does at its creation can touch them.
	 */
	static Injector legacyInjector(Environment environment) {
		List<ComponentPreset> chosen = new ArrayList<>();
		Set<String> digests = new TreeSet<>();
		for (ComponentPreset preset : environment.presets().listAll()) {
			if (EXAMPLE_PRESET_DIGESTS.contains(preset.getDigest())) {
				chosen.add(preset);
				digests.add(preset.getDigest());
			}
		}
		if (chosen.size() != EXAMPLE_PRESET_DIGESTS.size() || !digests.equals(EXAMPLE_PRESET_DIGESTS)) {
			throw new IllegalStateException("The preset database holds " + chosen.size()
					+ " presets of the example designs' digests, not each of the six once: " + digests);
		}
		ComponentPresetDatabase examplePresets = new ComponentPresetDatabase();
		examplePresets.addAll(chosen);
		ThrustCurveMotorSetDatabase motors = environment.motors();
		Module dbOverrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ComponentPresetDao.class).toInstance(examplePresets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		return Guice.createInjector(Modules.override(new ServicesForTesting()).with(dbOverrides),
				new PluginModule());
	}

	/** The build copy of the preset submodule inside core/src/main/resources/datafiles/components. */
	private static final String PRESET_DATABASE_DIR = "database";

	/**
	 * The .orc files ExampleFilesTest loads (every file under core/src/main/resources/datafiles/components,
	 * sorted by path), taken from tracked sources only: internal/ (and any other tracked directory)
	 * from that directory, and database/ from the openrocket-database submodule's orc/ directory,
	 * walked recursively (*.bak files, which OpenRocket's externalComponentsCopy leaves out, never end
	 * in .orc). The database/ copy that OpenRocket's build leaves in core/src/main/resources is git-ignored
	 * and may come from another submodule commit (the copy task can run {@code git submodule update
	 * --remote}), so it is never read. Symbolic links are followed.
	 */
	static Map<String, Path> presetFiles(Path core) throws IOException {
		Path components = core.resolve("src/main/resources/datafiles/components");
		Path buildCopy = components.resolve(PRESET_DATABASE_DIR);
		Path submodule = core.resolve("resources-src/datafiles/openrocket-database/orc");
		if (!Files.isDirectory(submodule)) {
			throw new IOException("The openrocket-database submodule is missing (" + submodule
					+ "); run: git -C <OpenRocket checkout> submodule update --init");
		}
		TreeMap<String, Path> files = new TreeMap<>();
		try (Stream<Path> walk = Files.walk(components, FileVisitOption.FOLLOW_LINKS)) {
			walk.filter(p -> !p.startsWith(buildCopy)).filter(GoldenDumper::isPresetFile)
					.forEach(p -> files.put(components.relativize(p).toString().replace('\\', '/'), p));
		}
		try (Stream<Path> walk = Files.walk(submodule, FileVisitOption.FOLLOW_LINKS)) {
			walk.filter(GoldenDumper::isPresetFile).forEach(p -> files.put(
					PRESET_DATABASE_DIR + "/" + submodule.relativize(p).toString().replace('\\', '/'), p));
		}
		return files;
	}

	private static boolean isPresetFile(Path p) {
		return Files.isRegularFile(p) && p.getFileName().toString().toLowerCase(Locale.ROOT).endsWith(".orc");
	}

	// ---------------------------------------------------------------------------------------------
	// Inputs

	/**
	 * Dumps the example {@code file} (its passes) and, for an example of {@link #DATA_RESAVE_EXAMPLES}, its
	 * re-save with simulation data, whose manifest entry goes to {@code withData}.
	 */
	private static Map<String, Object> dumpExample(Arguments a, String name, Path file, List<Object> withData)
			throws Exception {
		log(name);
		Map<String, Object> entry = Json.object();
		entry.put("name", name);
		entry.put("kind", "example");
		entry.put("source", "data/examples/" + file.getFileName());
		entry.put("sourceSha256", sha256(file));

		List<Object> simulations = examplePass(a, name, file, Pass.DEFAULT, entry);
		entry.put("simulations", simulations);
		// An input without a stable-step set has no "stableSimulations" (see "stableSimulationsOf").
		if (a.stableExamples != StableExamples.NONE) {
			log(name + ": stable time step");
			List<Object> stableSimulations = examplePass(a, name, file, Pass.STABLE, entry);
			entry.put("stableSimulations", stableSimulations);
		}
		if (DATA_RESAVE_EXAMPLES.contains(name)) {
			withData.add(resaveWithData(a, name, file));
		}
		return entry;
	}

	/**
	 * {@code <input>/resave-data/rocket.ork.gz}: OpenRocketSaver's XML of the example as loaded WITH its
	 * simulation data ({@code StorageOptions.setSaveSimulationData(true)}), gzip-compressed. It is the first
	 * save of a load of its own, made after the passes over the example: the saves of one loaded design can
	 * differ (a save stores the automatic dimensions its getters compute), and the passes change nothing
	 * they wrote. Returns the entry of {@code resaves.withData} of the manifest.
	 */
	private static Map<String, Object> resaveWithData(Arguments a, String name, Path file) throws Exception {
		log(name + ": re-save with simulation data");
		DeterministicUuids.reseed(name + "/resave-data" + a.uuidSalt);
		OpenRocketDocument doc = new GeneralRocketLoader(file.toFile()).load();
		String path = name + "/resave-data/rocket.ork.gz";
		writeGzip(a.out.resolve(path), saveXml(doc, true));
		Map<String, Object> entry = Json.object();
		entry.put("input", name);
		entry.put("resave", path);
		return entry;
	}

	/**
	 * {@code legacy-<name>/resave/rocket.ork}: OpenRocketSaver's XML of the design file {@code file} of
	 * tests/data/ork as loaded, without simulation data (as {@link #resave}), in the environment of the
	 * legacy files (the harness's with the six presets of the example designs alone: {@link #legacyInjector}).
	 * An archive whose first entry is not the document is loaded packed again with its document first
	 * ({@link #documentFirst}). Then GeneralRocketSaver saves the loaded design as an .ork archive with
	 * the simulation data: the manifest entry records the names of the archive's entries, or the decal
	 * whose image could not be found.
	 */
	private static Map<String, Object> dumpLegacy(Arguments a, String name, Path file, Injector legacyInjector,
			Path processDirectory) throws Exception {
		log(name);
		Map<String, Object> entry = Json.object();
		entry.put("name", name);
		entry.put("kind", "legacy");
		entry.put("source", "tests/data/ork/" + file.getFileName());
		entry.put("sourceSha256", sha256(file));
		Injector harnessInjector = Application.getInjector();
		Application.setInjector(legacyInjector);
		try {
			DeterministicUuids.reseed(name + a.uuidSalt);
			Path loaded = documentFirst(file, processDirectory);
			entry.put("documentEntryMovedFirst", !loaded.equals(file));
			OpenRocketDocument doc = new GeneralRocketLoader(loaded.toFile()).load();
			resave(Pass.DEFAULT, a.out.resolve(name), doc);
			entry.put("resave", name + "/resave/rocket.ork");
			Path archive = processDirectory.resolve("archive.ork");
			StorageOptions options = new StorageOptions();
			options.setSaveSimulationData(true);
			try {
				new GeneralRocketSaver().save(archive.toFile(), doc, options);
				entry.put("archiveEntries", new ArrayList<Object>(entryNames(archive)));
				entry.put("archiveError", null);
			} catch (DecalNotFoundException e) {
				// Its message holds the absolute path of the file it looked for: the name of the decal only.
				entry.put("archiveEntries", null);
				entry.put("archiveError", "DecalNotFoundException: " + e.getDecal().getName());
			} finally {
				Files.deleteIfExists(archive);
				if (!loaded.equals(file)) {
					Files.delete(loaded);
				}
			}
		} finally {
			Application.setInjector(harnessInjector);
		}
		return entry;
	}

	/**
	 * {@code file}, or, when it is a zip archive whose first entry is not named *.ork, a copy of it in the
	 * directory {@code work} with its first *.ork entry moved in front, as tier 9c's RecordedProbe packs it
	 * for RecordedOrkFiles.h. OpenRocket reads the first entry of an archive only and makes the empty rocket
	 * of one whose first entry is a directory (v1.6-preset-usage-decals-first.ork); QtRocket takes the
	 * first *.ork entry.
	 */
	static Path documentFirst(Path file, Path work) throws IOException {
		byte[] bytes = Files.readAllBytes(file);
		if (bytes.length < 4 || bytes[0] != 'P' || bytes[1] != 'K' || bytes[2] != 3 || bytes[3] != 4) {
			return file;
		}
		Map<String, byte[]> entries = new LinkedHashMap<>();
		String document = null;
		try (ZipInputStream in = new ZipInputStream(Files.newInputStream(file))) {
			ZipEntry entry;
			while ((entry = in.getNextEntry()) != null) {
				entries.put(entry.getName(), entry.isDirectory() ? null : in.readAllBytes());
				if (document == null && entry.getName().toLowerCase(Locale.ROOT).endsWith(".ork")) {
					document = entry.getName();
				}
			}
		}
		if (document == null || entries.keySet().iterator().next().equals(document)) {
			return file;
		}
		Path packed = work.resolve("repacked").resolve(file.getFileName().toString());
		Files.createDirectories(packed.getParent());
		try (OutputStream out = Files.newOutputStream(packed); ZipOutputStream zip = new ZipOutputStream(out)) {
			zip.putNextEntry(new ZipEntry(document));
			zip.write(entries.get(document));
			zip.closeEntry();
			for (Map.Entry<String, byte[]> entry : entries.entrySet()) {
				if (entry.getKey().equals(document)) {
					continue;
				}
				zip.putNextEntry(new ZipEntry(entry.getKey()));
				if (entry.getValue() != null) {
					zip.write(entry.getValue());
				}
				zip.closeEntry();
			}
		}
		return packed;
	}

	/** The names of the entries of the zip archive {@code file}, in their order. */
	private static List<String> entryNames(Path file) throws IOException {
		List<String> names = new ArrayList<>();
		try (ZipInputStream in = new ZipInputStream(Files.newInputStream(file))) {
			ZipEntry entry;
			while ((entry = in.getNextEntry()) != null) {
				names.add(entry.getName());
			}
		}
		return names;
	}

	/**
	 * {@code coverage-<name>/resave/rocket.ork}: OpenRocketSaver's XML of a saver-coverage document
	 * ({@link CoverageDocuments}) as built, with its simulation data when the document says so. The
	 * document has to be a fixed point of OpenRocket's save and load: its save, loaded again without a
	 * warning, saves as the same bytes; anything else fails the dump.
	 */
	private static Map<String, Object> dumpCoverage(Arguments a, String name, CoverageDocuments.Document document,
			Path processDirectory) throws Exception {
		log(name);
		DeterministicUuids.reseed(name + a.uuidSalt);
		OpenRocketDocument doc = document.builder().get();
		byte[] saved = saveXml(doc, document.saveSimulationData());

		Path copy = processDirectory.resolve("coverage.ork");
		Files.write(copy, saved);
		DeterministicUuids.reseed(name + "/reload" + a.uuidSalt);
		GeneralRocketLoader loader = new GeneralRocketLoader(copy.toFile());
		OpenRocketDocument reloaded = loader.load();
		Files.delete(copy);
		if (!loader.getWarnings().isEmpty()) {
			throw new IllegalStateException(name + ": OpenRocket's load of the save warns: " + loader.getWarnings());
		}
		if (!Arrays.equals(saved, saveXml(reloaded, document.saveSimulationData()))) {
			throw new IllegalStateException(name + " is no fixed point of OpenRocket's save and load");
		}

		Path file = a.out.resolve(name).resolve("resave/rocket.ork");
		Files.createDirectories(file.getParent());
		Files.write(file, saved);
		Map<String, Object> entry = Json.object();
		entry.put("name", name);
		entry.put("kind", "coverage");
		entry.put("source", CoverageDocuments.class.getName() + "." + document.method() + "()");
		entry.put("sourceSha256", null);
		entry.put("saveSimulationData", document.saveSimulationData());
		entry.put("resave", name + "/resave/rocket.ork");
		return entry;
	}

	/**
	 * {@code rocksim-<name>/}: the RockSim design file {@code file} of tests/data/rkt as OpenRocket imports it
	 * (GeneralRocketLoader, in the harness's environment; the import reads no motor and no preset) with
	 * QtRocket's fix of OpenRocket bug 221 made right after ({@link #fixLaunchLugs}; the only fix, and
	 * {@code name} goes to {@code launchLugChanges} when it changes the design), in the order of an example's
	 * default pass: {@code resave/rocket.ork} (OpenRocketSaver's XML of the design as imported, without
	 * simulation data: an import brings no simulation), {@code load.json} (what the import gave besides the
	 * design: {@link #rockSimLoad}), then, settled, {@code geometry.json}, {@code mass.json}, {@code aero.json}
	 * and {@code figure.json} ({@link #dumpDesign}). A RockSim file stores no component id: the loader draws
	 * every one from the UUID sequence, reseeded from the input's name. Returns the entry of the manifest's
	 * {@code rocksim.inputs}.
	 */
	private static Map<String, Object> dumpRockSim(Arguments a, String name, Path file,
			List<Object> launchLugChanges) throws Exception {
		log(name);
		Map<String, Object> entry = Json.object();
		entry.put("name", name);
		entry.put("kind", ROCKSIM_KIND);
		entry.put("source", "tests/data/rkt/" + file.getFileName());
		entry.put("sourceSha256", sha256(file));
		DeterministicUuids.reseed(name + a.uuidSalt);
		GeneralRocketLoader loader = new GeneralRocketLoader(file.toFile());
		OpenRocketDocument doc = loader.load();
		if (fixLaunchLugs(file, doc.getRocket())) {
			launchLugChanges.add(name);
		}

		Path dir = a.out.resolve(name);
		resave(Pass.DEFAULT, dir, doc);
		writeOrVerify(Pass.DEFAULT, dir.resolve("load.json"),
				Json.bytes(rockSimLoad(name, doc, loader.getWarnings())));
		entry.put("load", name + "/load.json");
		Rocket rocket = doc.getRocket();
		ComponentIndex index = new ComponentIndex(rocket);
		dumpDesign(Pass.DEFAULT, dir, name, rocket, index, loader.getWarnings(), entry);
		return entry;
	}

	/**
	 * QtRocket's fix of OpenRocket bug 221 in {@code rocket}, the import of the RockSim file {@code file}
	 * ({@link #LAUNCH_LUG_FIX}): the launch lugs of the file in document order are those of the rocket in
	 * pre-order, and each gets the size of its element, computed as QtRocket's LaunchLugHandler does (both
	 * numbers divided first: the goldens hold the last bits). Another number of lugs, and a lug whose length is
	 * not its element's, which the fix would pair with the wrong one, is an IllegalStateException. Returns
	 * whether a lug has another size than OpenRocket's import gave it (a lug whose wall is 1 mm has not).
	 */
	private static boolean fixLaunchLugs(Path file, Rocket rocket) throws Exception {
		NodeList elements = DocumentBuilderFactory.newInstance().newDocumentBuilder().parse(file.toFile())
				.getElementsByTagName(ROCKSIM_LAUNCH_LUG);
		List<LaunchLug> lugs = new ArrayList<>();
		for (RocketComponent component : new ComponentIndex(rocket).components()) {
			if (component instanceof LaunchLug lug) {
				lugs.add(lug);
			}
		}
		if (elements.getLength() != lugs.size()) {
			throw new IllegalStateException(file + " has " + elements.getLength() + " launch lugs, its import "
					+ lugs.size());
		}
		boolean changed = false;
		for (int i = 0; i < lugs.size(); i++) {
			LaunchLug lug = lugs.get(i);
			double fileLength = rockSimNumber(file, elements.item(i), ROCKSIM_LENGTH) / ROCKSIM_TO_LENGTH;
			if (!MathUtil.equals(lug.getLength(), fileLength)) {
				throw new IllegalStateException(file + ": launch lug " + i + " of the import is " + lug.getLength()
						+ " m long, that of the file " + fileLength + " m");
			}
			double outerRadius = lug.getOuterRadius();
			double thickness = lug.getThickness();
			double fileOuterRadius = rockSimNumber(file, elements.item(i), ROCKSIM_OUTER_DIAMETER) / ROCKSIM_TO_RADIUS;
			double fileInnerRadius = rockSimNumber(file, elements.item(i), ROCKSIM_INNER_DIAMETER) / ROCKSIM_TO_RADIUS;
			lug.setOuterRadius(fileOuterRadius);
			lug.setThickness(fileOuterRadius - fileInnerRadius);
			changed |= lug.getOuterRadius() != outerRadius || lug.getThickness() != thickness;
		}
		return changed;
	}

	/** The number of the only child element {@code name} of {@code part}, a part of the RockSim file {@code file}. */
	private static double rockSimNumber(Path file, Node part, String name) {
		String text = null;
		for (Node child = part.getFirstChild(); child != null; child = child.getNextSibling()) {
			if (name.equals(child.getNodeName())) {
				if (text != null) {
					throw new IllegalStateException(file + ": a " + part.getNodeName() + " with two " + name);
				}
				text = child.getTextContent();
			}
		}
		if (text == null) {
			throw new IllegalStateException(file + ": a " + part.getNodeName() + " without " + name);
		}
		return Double.parseDouble(text);
	}

	/**
	 * {@code load.json} of a RockSim import: the texts of the import's warnings in their order
	 * ({@code Warning.toString()}), the file type of the document's default storage options, the rocket's
	 * name, the names of its stages by stage number, the stage numbers of the active stages of its selected
	 * flight configuration (sorted) and the number of the document's simulations.
	 */
	private static Map<String, Object> rockSimLoad(String name, OpenRocketDocument doc, WarningSet warnings) {
		Map<String, Object> root = Json.object();
		root.put("schema", "load");
		root.put("schemaVersion", SCHEMA_VERSION);
		root.put("input", name);
		List<Object> texts = Json.array();
		for (Warning warning : warnings) {
			texts.add(warning.toString());
		}
		root.put("warnings", texts);
		root.put("fileType", doc.getDefaultStorageOptions().getFileType().name());
		Rocket rocket = doc.getRocket();
		root.put("rocketName", rocket.getName());
		List<AxialStage> stages = new ArrayList<>(rocket.getStageList());
		stages.sort(Comparator.comparingInt(AxialStage::getStageNumber));
		List<Object> stageNames = Json.array();
		for (AxialStage stage : stages) {
			stageNames.add(stage.getName());
		}
		root.put("stages", stageNames);
		List<Integer> active = new ArrayList<>();
		for (AxialStage stage : rocket.getSelectedConfiguration().getActiveStages()) {
			active.add(stage.getStageNumber());
		}
		active.sort(Comparator.naturalOrder());
		root.put("activeStages", new ArrayList<Object>(active));
		root.put("simulationCount", doc.getSimulationCount());
		return root;
	}

	/** One pass over an example design; returns the manifest entries of the simulations it wrote. */
	private static List<Object> examplePass(Arguments a, String name, Path file, Pass pass, Map<String, Object> entry)
			throws Exception {
		DeterministicUuids.reseed(name + a.uuidSalt);
		GeneralRocketLoader loader = new GeneralRocketLoader(file.toFile());
		OpenRocketDocument doc = loader.load();

		Path dir = a.out.resolve(name);
		resave(pass, dir, doc);
		Rocket rocket = doc.getRocket();
		ComponentIndex index = new ComponentIndex(rocket);
		dumpDesign(pass, dir, name, rocket, index, loader.getWarnings(), entry);

		// The stable-step set of the examples is written without its time series, unless asked for.
		boolean timeSeries = pass == Pass.DEFAULT || a.stableExamples == StableExamples.FULL;
		List<Object> sims = Json.array();
		int simIndex = 0;
		for (Simulation sim : doc.getSimulations()) {
			Map<String, Object> harness = SimulationDumper.makeReproducible(sim.getOptions());
			sims.add(dumpSimulation(a, pass, dir, name, simIndex, sim, rocket, index, "document", null, harness,
					timeSeries));
			simIndex++;
		}
		return sims;
	}

	private static Map<String, Object> dumpTestRocket(Arguments a, String name, String key, Supplier<Rocket> factory)
			throws Exception {
		log(name);
		Map<String, Object> entry = Json.object();
		entry.put("name", name);
		entry.put("kind", "testrocket");
		entry.put("source", "info.openrocket.core.util.TestRockets." + TEST_ROCKET_METHODS.get(key) + "()");
		entry.put("sourceSha256", null);

		List<Object> simulations = testRocketPass(a, name, key, factory, Pass.DEFAULT, entry);
		entry.put("simulations", simulations);
		log(name + ": stable time step");
		List<Object> stableSimulations = testRocketPass(a, name, key, factory, Pass.STABLE, entry);
		entry.put("stableSimulations", stableSimulations);
		return entry;
	}

	/** One pass over a test rocket; returns the manifest entries of the simulations it wrote. */
	private static List<Object> testRocketPass(Arguments a, String name, String key, Supplier<Rocket> factory,
			Pass pass, Map<String, Object> entry) throws Exception {
		DeterministicUuids.reseed(name + a.uuidSalt);
		Rocket rocket = factory.get();
		OpenRocketDocument doc = OpenRocketDocumentFactory.createDocumentFromRocket(rocket);

		// A default simulation per flight configuration (the default configuration included), with
		// the options a fresh OpenRocket installation gives a new simulation, then the variants.
		SimulationOptions defaultOptions = applicationDefaultOptions();
		List<Map<String, Object>> harnesses = new ArrayList<>();
		List<String> variants = new ArrayList<>();
		for (FlightConfiguration config : rocket.getFlightConfigurations()) {
			Simulation sim = new Simulation(doc, rocket);
			sim.setFlightConfigurationId(config.getId());
			sim.setName(config.getName());
			sim.getOptions().copyConditionsFrom(defaultOptions);
			harnesses.add(SimulationDumper.makeReproducible(sim.getOptions()));
			variants.add(null);
			doc.addSimulation(sim);
		}
		for (Variant variant : VARIANTS) {
			if (!variant.testRocket().equals(key)) {
				continue;
			}
			FlightConfiguration config = configurationNamed(rocket, variant.configurationName());
			Simulation sim = new Simulation(doc, rocket);
			sim.setFlightConfigurationId(config.getId());
			sim.setName(config.getName() + " " + variant.label());
			sim.getOptions().copyConditionsFrom(defaultOptions);
			variant.apply().accept(sim.getOptions());
			harnesses.add(SimulationDumper.makeReproducible(sim.getOptions()));
			variants.add(variant.description());
			doc.addSimulation(sim);
		}

		Path dir = a.out.resolve(name);
		resave(pass, dir, doc);
		ComponentIndex index = new ComponentIndex(rocket);
		dumpDesign(pass, dir, name, rocket, index, new WarningSet(), entry);

		List<Object> sims = Json.array();
		int simIndex = 0;
		for (Simulation sim : doc.getSimulations()) {
			sims.add(dumpSimulation(a, pass, dir, name, simIndex, sim, rocket, index, "applicationDefaults",
					variants.get(simIndex), harnesses.get(simIndex), true));
			simIndex++;
		}
		return sims;
	}

	/**
	 * Runs and writes one simulation of a pass and returns its manifest entry. The stable pass gives it
	 * the stable time step first, at the last moment before the run, and writes into the input's
	 * {@value #STABLE_DIR}/ directory.
	 *
	 * @param timeSeries whether the time series of the branches are written (else the document alone,
	 *        and the manifest entry lists no branch file)
	 */
	private static Map<String, Object> dumpSimulation(Arguments a, Pass pass, Path dir, String name, int simIndex,
			Simulation sim, Rocket rocket, ComponentIndex index, String optionsSource, String variant,
			Map<String, Object> harness, boolean timeSeries) throws IOException {
		Path simulationDir = dir;
		String prefix = name + "/";
		if (pass == Pass.STABLE) {
			SimulationDumper.useStableTimeStep(sim.getOptions(), harness);
			simulationDir = dir.resolve(STABLE_DIR);
			prefix = name + "/" + STABLE_DIR + "/";
		}
		return simulationEntry(prefix, sim, SimulationDumper.dump(simulationDir, name, simIndex, sim, rocket, index,
				optionsSource, variant, harness, timeSeries, a.perturbation));
	}

	/**
	 * The options a fresh OpenRocket installation gives a new simulation: those of
	 * {@link DefaultSimulationOptionFactory} over {@link ApplicationDefaultsPreferences}, plus the other
	 * application defaults a new simulation reads, and the multi-level wind model's initial level.
	 * {@code MultiLevelPinkNoiseWindModel} takes that level from the preferences that were current
	 * when the class was loaded (here the test preferences, which answer 0), so it is set explicitly
	 * to what an installed OpenRocket gives: one level at 0 m with the average wind's speed,
	 * direction and standard deviation. The simulations of {@link CoverageDocuments} start from them too.
	 */
	static SimulationOptions applicationDefaultOptions() {
		ApplicationDefaultsPreferences defaults = new ApplicationDefaultsPreferences();
		SimulationOptions options = new DefaultSimulationOptionFactory(defaults).getDefault();
		options.setTimeStep(defaults.getTimeStep());
		options.setMaxSimulationTime(defaults.getMaxSimulationTime());
		options.setGeodeticComputation(defaults.getGeodeticComputation());
		options.setGravityModelType(defaults.getGravityModel());
		options.setConstantGravity(defaults.getConstantGravityValue());
		PinkNoiseWindModel averageWind = defaults.getAverageWindModel();
		MultiLevelPinkNoiseWindModel multiLevel = options.getMultiLevelWindModel();
		multiLevel.clearLevels();
		multiLevel.addWindLevel(0, averageWind.getAverage(), averageWind.getDirection(),
				averageWind.getStandardDeviation());
		return options;
	}

	/** The multi-level wind variant: three levels up to 200 m (the harness makes them calm). */
	private static void useMultiLevelWind(SimulationOptions options) {
		MultiLevelPinkNoiseWindModel multiLevel = options.getMultiLevelWindModel();
		multiLevel.clearLevels();
		multiLevel.addWindLevel(0, 2.0, Math.PI / 2, 0.0);
		multiLevel.addWindLevel(100, 4.0, 2.2, 0.0);
		multiLevel.addWindLevel(200, 6.0, 3.0, 0.0);
		options.setWindModelType(WindModelType.MULTI_LEVEL);
	}

	private static FlightConfiguration configurationNamed(Rocket rocket, String name) {
		for (FlightConfiguration config : rocket.getFlightConfigurations()) {
			if (config.getName().equals(name)) {
				return config;
			}
		}
		throw new IllegalStateException("No flight configuration named " + name + " in " + rocket.getName());
	}

	private static void dumpDesign(Pass pass, Path dir, String name, Rocket rocket, ComponentIndex index,
			WarningSet loadWarnings, Map<String, Object> entry) throws IOException {
		// Geometry, mass, aero and the figure describe the settled automatic dimensions (see
		// AutomaticDimensions). The figure comes last: it reads the design and changes nothing.
		int changedPasses = AutomaticDimensions.settle(rocket, index);
		if (changedPasses > 0 && pass == Pass.DEFAULT) {
			log("  automatic dimensions: " + changedPasses + " settling pass(es) changed values");
		}
		writeOrVerify(pass, dir.resolve("geometry.json"),
				Json.bytes(GeometryDumper.dump(name, rocket, index, loadWarnings)));
		writeOrVerify(pass, dir.resolve("mass.json"), Json.bytes(MassDumper.dump(name, rocket, index)));
		writeOrVerify(pass, dir.resolve("aero.json"), Json.bytes(AeroDumper.dump(name, rocket, index)));
		writeOrVerify(pass, dir.resolve("figure.json"), Json.bytes(FigureDumper.dump(name, rocket, index)));
		if (pass == Pass.DEFAULT) {
			entry.put("geometry", name + "/geometry.json");
			entry.put("mass", name + "/mass.json");
			entry.put("aero", name + "/aero.json");
			entry.put("resave", name + "/resave/rocket.ork");
			entry.put("figure", name + "/figure.json");
		}
	}

	/**
	 * The manifest entry of a simulation whose files {@code files} (the document, then the time series
	 * of its branches, if they were written) are in the directory {@code prefix}.
	 */
	private static Map<String, Object> simulationEntry(String prefix, Simulation sim, List<String> files) {
		Map<String, Object> o = Json.object();
		o.put("name", sim.getName());
		o.put("json", prefix + files.get(0));
		List<Object> branches = Json.array();
		for (String file : files.subList(1, files.size())) {
			branches.add(prefix + file);
		}
		o.put("branches", branches);
		return o;
	}

	/**
	 * resave/rocket.ork: OpenRocketSaver's XML for the document as loaded (as built, for TestRockets),
	 * without simulation data (StorageOptions.setSaveSimulationData(false)).
	 */
	private static void resave(Pass pass, Path dir, OpenRocketDocument doc) throws IOException {
		writeOrVerify(pass, dir.resolve("resave/rocket.ork"), saveXml(doc, false));
	}

	/** OpenRocketSaver's XML of {@code doc}, with or without its simulation data. */
	static byte[] saveXml(OpenRocketDocument doc, boolean saveSimulationData) throws IOException {
		StorageOptions options = new StorageOptions();
		options.setSaveSimulationData(saveSimulationData);
		WarningSet warnings = new WarningSet();
		ErrorSet errors = new ErrorSet();
		ByteArrayOutputStream out = new ByteArrayOutputStream(1 << 16);
		new OpenRocketSaver().save(out, doc, options, warnings, errors);
		if (!errors.isEmpty()) {
			throw new IOException("OpenRocketSaver reported errors: " + errors);
		}
		return out.toByteArray();
	}

	/** Writes {@code bytes} gzip-compressed at the best compression to {@code file}. */
	private static void writeGzip(Path file, byte[] bytes) throws IOException {
		Files.createDirectories(file.getParent());
		try (OutputStream out = Files.newOutputStream(file);
				GZIPOutputStream gzip = new GZIPOutputStream(out, 1 << 16) {
					{
						def.setLevel(Deflater.BEST_COMPRESSION);
					}
				}) {
			gzip.write(bytes);
		}
	}

	/**
	 * The default pass writes {@code bytes} to {@code file}. The stable pass writes nothing here: it
	 * checks that the default pass wrote these very bytes, which is what makes it a repetition of the
	 * default pass (the same components with the same ids in the same state).
	 */
	private static void writeOrVerify(Pass pass, Path file, byte[] bytes) throws IOException {
		if (pass == Pass.DEFAULT) {
			Files.createDirectories(file.getParent());
			Files.write(file, bytes);
		} else if (!Arrays.equals(bytes, Files.readAllBytes(file))) {
			throw new IllegalStateException(
					"The stable pass does not repeat the default pass: it would write another " + file);
		}
	}

	// ---------------------------------------------------------------------------------------------
	// Output

	/**
	 * Deletes the directories this dumper writes (all of them, or only the --only ones), and in a full
	 * run manifest.json and the preset golden.
	 */
	private static void cleanOutput(Path out, Set<String> only) throws IOException {
		Files.createDirectories(out);
		List<Path> dirs;
		try (Stream<Path> list = Files.list(out)) {
			dirs = list.filter(Files::isDirectory).filter(p -> {
				String n = p.getFileName().toString();
				boolean ours = n.startsWith(EXAMPLE_PREFIX) || n.startsWith(TEST_ROCKET_PREFIX)
						|| n.startsWith(LEGACY_PREFIX) || n.startsWith(COVERAGE_PREFIX) || n.startsWith(ROCKSIM_PREFIX);
				return ours && (only.isEmpty() || only.contains(n));
			}).toList();
		}
		for (Path dir : dirs) {
			try (Stream<Path> walk = Files.walk(dir)) {
				for (Path p : walk.sorted(Comparator.reverseOrder()).toList()) {
					Files.delete(p);
				}
			}
		}
		if (only.isEmpty()) {
			Files.deleteIfExists(out.resolve("manifest.json"));
			Files.deleteIfExists(out.resolve(PresetDumper.OUTPUT));
		}
	}

	/**
	 * Writes manifest.json. {@code resaves} holds what the re-saves of the legacy files and of the
	 * saver-coverage documents and the re-saves with simulation data add (README.md, "resaves"),
	 * {@code rocksim} the imports of the RockSim design files (README.md, "RockSim imports"), a list of its
	 * own that no reader of "inputs" or "resaves" meets, with the fixes made in them, and {@code presets} the
	 * entry of the preset golden (PresetDumper.writeTo()), the last one.
	 */
	private static void writeManifest(Arguments a, Map<String, Object> databases, List<Map<String, Object>> inputs,
			Map<String, Object> resaves, Map<String, Object> rocksim, Map<String, Object> presets) throws IOException {
		Map<String, Object> root = Json.object();
		root.put("schema", "manifest");
		root.put("schemaVersion", SCHEMA_VERSION);
		root.put("generator", "tools/openrocket-goldens/generate.sh (GoldenDumper)");

		Map<String, Object> openrocket = Json.object();
		openrocket.put("commit", a.commit);
		openrocket.put("version", BuildProperties.getVersion());
		openrocket.put("presetDatabaseCommit", a.presetCommit);
		openrocket.put("dirty", a.dirty);
		openrocket.put("javaVersion", System.getProperty("java.version"));
		root.put("openrocket", openrocket);
		root.put("databases", databases);

		Map<String, Object> settings = Json.object();
		settings.put("machs", Json.numbers(AeroDumper.MACHS));
		settings.put("aoasDeg", Json.numbers(AeroDumper.AOAS_DEG));
		settings.put("simulationRandomSeed", SimulationDumper.RANDOM_SEED);
		settings.put("windStandardDeviation", 0.0);
		settings.put("pitchYawJitterRemoved", true);
		settings.put("resaveIncludesSimulationData", false);
		settings.put("stableTimeStep", SimulationDumper.STABLE_TIME_STEP);
		// The kinds of the inputs that have a stable-step set, and those of them whose set has the time
		// series of its branches (the others have the simulation documents alone).
		List<Object> stableKinds = Json.array();
		List<Object> timeSeriesKinds = Json.array();
		if (a.stableExamples != StableExamples.NONE) {
			stableKinds.add("example");
		}
		if (a.stableExamples == StableExamples.FULL) {
			timeSeriesKinds.add("example");
		}
		stableKinds.add("testrocket");
		timeSeriesKinds.add("testrocket");
		settings.put("stableSimulationsOf", stableKinds);
		settings.put("stableTimeSeriesOf", timeSeriesKinds);
		if (!a.uuidSalt.isEmpty()) {
			settings.put("uuidSalt", a.uuidSalt);
		}
		if (a.perturbation != null) {
			settings.put("lastBitPerturbation", a.perturbation.pattern());
		}
		root.put("settings", settings);

		Map<String, Object> tolerances = Json.object();
		tolerances.put("geometryMassAeroRelative", 1e-9);
		tolerances.put("cpCgAbsoluteMetres", 1e-9);
		tolerances.put("tableInterpolatedAeroRelative", 1e-7);
		tolerances.put("eventTimeAbsoluteSeconds", 1e-3);
		tolerances.put("apogeeMaxVelocityRelative", 1e-4);
		tolerances.put("noisyRunsRelative", 2e-2);
		root.put("tolerances", tolerances);

		root.put("inputs", new ArrayList<Object>(inputs));
		root.put("resaves", resaves);
		root.put("rocksim", rocksim);
		root.put(PresetDumper.MANIFEST_KEY, presets);
		Json.write(a.out.resolve("manifest.json"), root);
	}

	static String sha256(Path file) throws IOException {
		try {
			MessageDigest digest = MessageDigest.getInstance("SHA-256");
			return HexFormat.of().formatHex(digest.digest(Files.readAllBytes(file)));
		} catch (NoSuchAlgorithmException e) {
			throw new IllegalStateException(e);
		}
	}
}
