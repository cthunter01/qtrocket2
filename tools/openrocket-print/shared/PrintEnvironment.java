package printgoldens;

import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * OpenRocket set up as the print-templates scout's probes and the parts of Milestone 8 run 1 set it up (README.md,
 * "How OpenRocket is run"):
 * <ul>
 * <li>{@link #bootstrap}: Guice with the core's ServicesForTesting overridden by PluginModule, SwingPreferences as
 * the application's preferences (in the work directory's java.util.prefs store), an EMPTY component preset database
 * (the designs are loaded without presets, as QtRocket's tests load them: DesignFileEnvironment::Presets::NONE) and
 * the bundled thrust curve database (QtRocket's data/motors/initial_motors.db, OpenRocket's, read from a private copy
 * in the work directory).</li>
 * <li>{@link #settle}: tools/openrocket-goldens' AutomaticDimensions.settle(), line for line: the refreshing getters
 * of every component, in tree order, until a whole pass changes nothing.</li>
 * </ul>
 */
public final class PrintEnvironment {

	/** Passes after which the automatic dimensions must have settled (AutomaticDimensions.MAX_PASSES). */
	private static final int MAX_SETTLING_PASSES = 20;

	private PrintEnvironment() {
	}

	/** Sets OpenRocket's Application up (see the class comment), with a copy of the motors in {@code work}. */
	public static void bootstrap(Path repo, Path work) throws Exception {
		Path dbCopy = work.resolve("initial_motors.db");
		Files.copy(repo.resolve("data/motors/initial_motors.db"), dbCopy, StandardCopyOption.REPLACE_EXISTING);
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
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
	}

	/**
	 * Settles the automatic dimensions of {@code rocket} (tools/openrocket-goldens' AutomaticDimensions.settle()).
	 *
	 * @throws IllegalStateException if they do not settle within 20 passes
	 */
	public static void settle(Rocket rocket) {
		List<RocketComponent> components = new ArrayList<>();
		addTree(components, rocket);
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

	private static void addTree(List<RocketComponent> list, RocketComponent component) {
		list.add(component);
		for (RocketComponent child : component.getChildren()) {
			addTree(list, child);
		}
	}
}
