package probe;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preset.ComponentPreset;
import info.openrocket.core.preset.xml.OpenRocketComponentLoader;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.swing.gui.util.SwingPreferences;

import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.lang.reflect.Field;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.Locale;
import java.util.Set;
import java.util.TreeSet;

/**
 * What the probes of the family optimizer share (Milestone 7, run 2, part O4): the environment in which they load
 * OpenRocket's example designs as QtRocket's goldens load them (GoldenExamples.h: the bundled motor database,
 * -Dprobe.motors; the six component presets of the example designs, from the bundled .orc files below a directory;
 * one SwingPreferences, Scopes.SINGLETON as OpenRocket's GuiModule binds it, showing a motor by its common name; the
 * translator recording the keys it is asked for, RecordingTranslator), the settling of a design's automatic dimensions
 * (tools/openrocket-goldens' AutomaticDimensions.settle()), and small helpers of the transcripts.
 * <p>
 * Every design's UUIDs are seeded from its file name (DeterministicUuids), although no transcript prints one.
 */
final class OptimizerEnvironment {

	/** The digests of the six component presets of the example designs (tests/core/rocket/preset/ExamplePresets.h). */
	static final Set<String> EXAMPLE_PRESET_DIGESTS = Set.of("e9c3e97d32e96762f65e051d74cb9fd7",
			"b595c8a31baaf325291d5c957f3940f8", "9a96b8806749e790db29bacfbc70eb1e", "18363dec5642206a109389ef48efcb32",
			"a59dec8e4034a2fee5955dbf4ff07f1c", "6f564a198c80de3af437608827fa1bc1");

	/** Passes after which a design's automatic dimensions must have settled (AutomaticDimensions.MAX_PASSES). */
	static final int MAX_SETTLING_PASSES = 20;

	private OptimizerEnvironment() {
	}

	/**
	 * Makes the injector and sets it as the application's: DeterministicUuids installed and seeded, the motors read,
	 * the six presets found below @p components, MotorNameColumn false, the recording translator.
	 */
	static void bootstrap(File components) throws Exception {
		// Before anything makes a UUID.
		DeterministicUuids.install();
		DeterministicUuids.reseed("optimizer");
		Path bundledDb = Path.of(System.getProperty("probe.motors"));
		Path dbCopy = Files.createTempFile("probe-motors", ".db");
		Files.copy(bundledDb, dbCopy, StandardCopyOption.REPLACE_EXISTING);
		dbCopy.toFile().deleteOnExit();
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase.readDatabase(dbCopy.toFile())) {
			motors.addMotor(motor);
		}
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class).in(Scopes.SINGLETON);
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
				bind(Translator.class).toInstance(RecordingTranslator.INSTANCE);
			}
		};
		Application.setInjector(Guice.createInjector(
				Modules.override(new info.openrocket.swing.ServicesForTesting()).with(overrides), new PluginModule()));
		addExamplePresets(presets, components);
		// The goldens' preference store shows a motor by its common name (GoldenExamples.h).
		Application.getPreferences().putBoolean(ApplicationPreferences.MOTOR_NAME_COLUMN, false);
		if (Application.getPreferences().getMotorNameColumn()) {
			throw new IllegalStateException("MotorNameColumn is not false");
		}
	}

	/** The example design @p file, loaded and settled (GoldenExamples.h's loadSettledGoldenExample()). */
	static OpenRocketDocument loadSettled(File file) throws Exception {
		DeterministicUuids.reseed(file.getName());
		OpenRocketDocument document = new GeneralRocketLoader(file).load();
		settle(document.getRocket());
		return document;
	}

	/** The .orc files below @p directory, depth first, each directory in name order (DirectoryIterator's walk). */
	static void collectOrcFiles(File directory, List<File> files) {
		File[] children = directory.listFiles();
		if (children == null) {
			throw new IllegalStateException("not a directory: " + directory);
		}
		Arrays.sort(children, (a, b) -> a.getName().compareTo(b.getName()));
		for (File child : children) {
			if (child.getName().startsWith(".")) {
				continue;
			}
			if (child.isDirectory()) {
				collectOrcFiles(child, files);
			} else if (child.getName().toLowerCase(Locale.ROOT).endsWith(".orc")) {
				files.add(child);
			}
		}
	}

	/** Adds to @p presets the six presets of the example designs, from the bundled .orc files below @p components. */
	static void addExamplePresets(ComponentPresetDatabase presets, File components) throws Exception {
		List<File> files = new ArrayList<>();
		collectOrcFiles(components, files);
		Set<String> found = new TreeSet<>();
		int count = 0;
		for (File file : files) {
			try (InputStream in = new FileInputStream(file)) {
				for (ComponentPreset preset : new OpenRocketComponentLoader().load(in, file.getName())) {
					if (EXAMPLE_PRESET_DIGESTS.contains(preset.getDigest())) {
						presets.add(preset);
						found.add(preset.getDigest());
						++count;
					}
				}
			}
		}
		if (count != EXAMPLE_PRESET_DIGESTS.size() || !found.equals(EXAMPLE_PRESET_DIGESTS)) {
			throw new IllegalStateException("the bundled presets hold " + count
					+ " presets of the example designs' digests, not each of the six once: " + found);
		}
	}

	// ------------------------------------------------------------------------------------ settling

	/**
	 * Settles the automatic dimensions of @p rocket (tools/openrocket-goldens' AutomaticDimensions.settle()).
	 *
	 * @throws IllegalStateException if they do not settle within MAX_SETTLING_PASSES passes
	 */
	static void settle(Rocket rocket) {
		List<RocketComponent> components = components(rocket);
		List<Object> previous = snapshot(components);
		for (int pass = 0; pass < MAX_SETTLING_PASSES; pass++) {
			List<Object> current = snapshot(components);
			if (current.equals(previous)) {
				return;
			}
			previous = current;
		}
		throw new IllegalStateException("The automatic dimensions of " + rocket.getName() + " did not settle");
	}

	/** One pass of settle(): the refreshing getters in tree order and what they returned. */
	private static List<Object> snapshot(List<RocketComponent> components) {
		List<Object> values = new ArrayList<>();
		for (RocketComponent c : components) {
			if (c instanceof BodyTube tube) {
				values.add(tube.getOuterRadius());
				values.add(tube.getInnerRadius());
			}
			if (c instanceof SymmetricComponent s) {
				values.add(s.getForeRadius());
				values.add(s.getAftRadius());
				values.add(s.usesPreviousCompAutomatic());
				values.add(s.usesNextCompAutomatic());
			}
			if (c instanceof RingComponent ring) {
				values.add(ring.getOuterRadius());
				values.add(ring.getInnerRadius());
			}
			if (c instanceof MassObject m) {
				values.add(m.getRadius());
				values.add(m.getLength());
			}
		}
		return values;
	}

	/** The components of @p root's tree, @p root first, each before its children (Java's iterator()). */
	static List<RocketComponent> components(RocketComponent root) {
		List<RocketComponent> list = new ArrayList<>();
		for (RocketComponent c : root) {
			list.add(c);
		}
		return list;
	}

	// ------------------------------------------------------------------------------------ helpers

	/** The child indices from the rocket down to @p c (empty for the rocket). */
	static int[] treePath(RocketComponent c) {
		List<Integer> path = new ArrayList<>();
		for (RocketComponent current = c; current.getParent() != null; current = current.getParent()) {
			path.add(current.getParent().getChildPosition(current));
		}
		Collections.reverse(path);
		return path.stream().mapToInt(Integer::intValue).toArray();
	}

	/** The name of @p group's static field of UnitGroup without its prefix UNITS_ ("LENGTH"), or "?". */
	static String unitGroupName(UnitGroup group) throws Exception {
		for (Field field : UnitGroup.class.getFields()) {
			if (field.getType() == UnitGroup.class && field.get(null) == group) {
				String name = field.getName();
				return name.startsWith("UNITS_") ? name.substring("UNITS_".length()) : name;
			}
		}
		return "?";
	}

	/** The keys the recording translator was asked for since @p mark, in order, repeated ones included. */
	@SuppressWarnings("unchecked")
	static List<String> keysAskedSince(int mark) {
		synchronized (RecordingTranslator.INSTANCE) {
			List<String> requested = (List<String>) SwingFacts.field(RecordingTranslator.INSTANCE, "requested");
			return new ArrayList<>(requested.subList(mark, requested.size()));
		}
	}

	/** One transcript line: @p kind, a tab and @p json. */
	static void line(String kind, Object json) {
		System.out.println(kind + "\t" + json);
	}

	/** The example designs of data/examples below @p repo, by name (Java's File order). */
	static File[] examples(File repo) {
		File[] examples = new File(repo, "data/examples").listFiles((dir, n) -> n.endsWith(".ork"));
		if (examples == null || examples.length == 0) {
			throw new IllegalStateException("no example designs below " + repo);
		}
		Arrays.sort(examples);
		return examples;
	}

	/** Forces UTF-8 standard output (the transcripts escape every non-ASCII character anyway). */
	static void utf8Output() {
		System.setOut(new java.io.PrintStream(new java.io.FileOutputStream(java.io.FileDescriptor.out), true,
				StandardCharsets.UTF_8));
	}
}
