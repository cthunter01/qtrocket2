package probe;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Injector;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preset.ComponentPreset;
import info.openrocket.core.preset.xml.OpenRocketComponentLoader;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.TestRockets;
import info.openrocket.swing.gui.util.SwingPreferences;

import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;
import java.util.Set;
import java.util.TreeSet;

/**
 * The environment in which a probe loads designs as QtRocket's GUI tests load them (DesignFileEnvironment with
 * Presets::EXAMPLES): two injectors over swing's ServicesForTesting, one for the designs (the bundled motor database,
 * -Dprobe.motors) and one for the test rockets' re-saves (the seven synthetic motors of TestRockets, in the order of
 * QtRocket's testRocketMotors()), both with the six component presets of the example designs (from the bundled .orc
 * files below a directory) and one SwingPreferences (Scopes.SINGLETON, as OpenRocket's GuiModule binds it) with
 * MotorNameColumn false. A copy of the set-up of simulation-dialog's SimulationDialogProbe (which keeps its own), for
 * the families of Milestone 5 that drive OpenRocket's dialogs on loaded designs (scale-dialog's ScaleDialogProbe).
 * <p>
 * {@link #bootstrap(File, String)} installs DeterministicUuids first, so a probe calls it before anything makes a
 * UUID; then {@link #forKind(String)} gives the injector of a design's kind ("testrocket" or any other).
 */
public final class DesignInjectors {

	/** The digests of the six component presets of the example designs (tests/core/rocket/preset/ExamplePresets.h). */
	static final Set<String> EXAMPLE_PRESET_DIGESTS = Set.of("e9c3e97d32e96762f65e051d74cb9fd7",
			"b595c8a31baaf325291d5c957f3940f8", "9a96b8806749e790db29bacfbc70eb1e", "18363dec5642206a109389ef48efcb32",
			"a59dec8e4034a2fee5955dbf4ff07f1c", "6f564a198c80de3af437608827fa1bc1");

	/** The generators of the motors of TestRockets, in the order of QtRocket's testRocketMotors(). */
	static final List<String> TEST_ROCKET_MOTORS = List.of("generateMotor_A8_18mm", "generateMotor_A10_13mm",
			"generateMotor_B4_18mm", "generateMotor_C6_18mm", "generateMotor_D21_18mm", "generateMotor_M1350_75mm",
			"generateMotor_G77_29mm");

	private static Injector designInjector;
	private static Injector testRocketInjector;

	private DesignInjectors() {
	}

	/**
	 * Makes the two injectors and sets the designs' one as the application's: DeterministicUuids installed and
	 * reseeded from @p seed, the motors read, the six presets found below @p components, MotorNameColumn false.
	 */
	public static void bootstrap(File components, String seed) throws Exception {
		// Before anything makes a UUID: each design gets the same UUIDs on every run.
		DeterministicUuids.install();
		DeterministicUuids.reseed(seed);
		Path bundledDb = Path.of(System.getProperty("probe.motors"));
		Path dbCopy = Files.createTempFile("probe-motors", ".db");
		Files.copy(bundledDb, dbCopy, StandardCopyOption.REPLACE_EXISTING);
		dbCopy.toFile().deleteOnExit();
		ThrustCurveMotorSetDatabase bundled = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase.readDatabase(dbCopy.toFile())) {
			bundled.addMotor(motor);
		}
		ThrustCurveMotorSetDatabase synthetic = new ThrustCurveMotorSetDatabase();
		for (String generator : TEST_ROCKET_MOTORS) {
			Method method = TestRockets.class.getDeclaredMethod(generator);
			method.setAccessible(true);
			synthetic.addMotor((ThrustCurveMotor) method.invoke(null));
		}
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		designInjector = injector(bundled, presets, null);
		Application.setInjector(designInjector);
		testRocketInjector = injector(synthetic, presets, (SwingPreferences) Application.getPreferences());
		addExamplePresets(presets, components);
		// The suites' preference store shows a motor by its common name (DesignFileEnvironment).
		Application.getPreferences().putBoolean(ApplicationPreferences.MOTOR_NAME_COLUMN, false);
		if (Application.getPreferences().getMotorNameColumn()) {
			throw new IllegalStateException("MotorNameColumn is not false");
		}
	}

	/** The injector of a design of @p kind: the test rockets' for "testrocket", the designs' for any other. */
	public static Injector forKind(String kind) {
		if (designInjector == null) {
			throw new IllegalStateException("DesignInjectors.bootstrap() was not called");
		}
		return kind.equals("testrocket") ? testRocketInjector : designInjector;
	}

	static Injector injector(ThrustCurveMotorSetDatabase motors, ComponentPresetDatabase presets,
			SwingPreferences preferences) {
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				// One instance, as OpenRocket's GuiModule binds it (Scopes.SINGLETON); the test rockets' injector is
				// given the instance of the designs' one.
				if (preferences == null) {
					bind(ApplicationPreferences.class).to(SwingPreferences.class).in(Scopes.SINGLETON);
				} else {
					bind(ApplicationPreferences.class).toInstance(preferences);
				}
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		return Guice.createInjector(Modules.override(new info.openrocket.swing.ServicesForTesting()).with(overrides),
				new PluginModule());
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
}
