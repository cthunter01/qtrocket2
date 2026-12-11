package analysis;

import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.TreeMap;
import java.util.stream.Stream;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preset.ComponentPreset;
import info.openrocket.core.preset.xml.OpenRocketComponentLoader;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.startup.Application;

/**
 * OpenRocket set up as tools/openrocket-goldens' GoldenDumper sets it up (its README, "How OpenRocket is run"), so
 * that a design loaded or built here is the design the goldens describe:
 * <ul>
 * <li>{@link #bootstrap}: BaseTestCase.setUp() (Guice with the core's ServicesForTesting overridden by PluginModule),
 * then, as ExampleFilesTest.setUp() does, a second injector that also binds the component preset database and the
 * bundled thrust curve database. The presets are every .orc file of QtRocket's data/components (the files
 * OpenRocket bundles, byte for byte: generate.sh checks their digests against the goldens' manifest), read in the
 * order of their paths as GoldenDumper reads them; the motors are QtRocket's data/motors/initial_motors.db (OpenRocket's
 * bundled database), read from a private copy in the work directory.</li>
 * <li>{@link #settle}: tools/openrocket-goldens' AutomaticDimensions.settle(), line for line: the refreshing getters
 * of every component, in tree order, until a whole pass changes nothing.</li>
 * <li>{@link #components}: a design's components in tree order (a component before its children), and
 * {@link #pathOf} a component's golden path ("/" for the rocket, "/0/1" for the second child of its first child),
 * as the C++ tests' goldenPathOf() gives it.</li>
 * </ul>
 */
public final class AnalysisEnvironment {

	/** Passes after which the automatic dimensions must have settled (AutomaticDimensions.MAX_PASSES). */
	private static final int MAX_SETTLING_PASSES = 20;

	private AnalysisEnvironment() {
	}

	/**
	 * Sets OpenRocket's Application up (see the class comment) with the presets of {@code repo}/data/components and
	 * the motors of {@code repo}/data/motors/initial_motors.db, copied into {@code work}.
	 */
	public static void bootstrap(Path repo, Path work) throws Exception {
		// BaseTestCase.setUp()
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(new PluginModule())));

		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		OpenRocketComponentLoader presetLoader = new OpenRocketComponentLoader();
		for (Map.Entry<String, Path> entry : presetFiles(repo.resolve("data/components")).entrySet()) {
			try (InputStream is = Files.newInputStream(entry.getValue())) {
				List<ComponentPreset> loaded = new ArrayList<>(
						presetLoader.load(is, entry.getValue().getFileName().toString()));
				presets.addAll(loaded);
			}
		}

		Path dbCopy = work.resolve("initial_motors.db");
		Files.copy(repo.resolve("data/motors/initial_motors.db"), dbCopy, StandardCopyOption.REPLACE_EXISTING);
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase.readDatabase(dbCopy.toFile())) {
			motors.addMotor(motor);
		}

		// ExampleFilesTest.setUp()
		Module dbOverrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(dbOverrides),
				new PluginModule()));
	}

	/** The .orc files under {@code components}, by their path relative to it ("database/BMS.ORC"), sorted. */
	static Map<String, Path> presetFiles(Path components) throws IOException {
		TreeMap<String, Path> files = new TreeMap<>();
		try (Stream<Path> walk = Files.walk(components)) {
			walk.filter(p -> Files.isRegularFile(p)
					&& p.getFileName().toString().toLowerCase(Locale.ROOT).endsWith(".orc"))
					.forEach(p -> files.put(components.relativize(p).toString().replace('\\', '/'), p));
		}
		return files;
	}

	/**
	 * Settles the automatic dimensions of {@code rocket} (tools/openrocket-goldens' AutomaticDimensions.settle()).
	 *
	 * @throws IllegalStateException if they do not settle within 20 passes
	 */
	public static void settle(Rocket rocket) {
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

	/** One pass of {@link #settle}: the refreshing getters in tree order and what they returned. */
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

	/** The components of {@code root}'s tree, {@code root} first, each before its children (depth first). */
	public static List<RocketComponent> components(RocketComponent root) {
		List<RocketComponent> list = new ArrayList<>();
		addTree(list, root);
		return list;
	}

	private static void addTree(List<RocketComponent> list, RocketComponent component) {
		list.add(component);
		for (RocketComponent child : component.getChildren()) {
			addTree(list, child);
		}
	}

	/** The golden path of {@code component}: its child indices from the root of its tree, "/" for the root. */
	public static String pathOf(RocketComponent component) {
		StringBuilder path = new StringBuilder();
		RocketComponent c = component;
		while (c.getParent() != null) {
			path.insert(0, "/" + c.getParent().getChildPosition(c));
			c = c.getParent();
		}
		return path.length() == 0 ? "/" : path.toString();
	}
}
