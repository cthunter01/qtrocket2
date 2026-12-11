package probe;

import java.io.File;
import java.lang.reflect.Field;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;

import javax.swing.JDialog;
import javax.swing.JList;
import javax.swing.JToggleButton;
import javax.swing.ListModel;
import javax.swing.SwingUtilities;
import javax.swing.tree.DefaultTreeSelectionModel;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.aerodynamics.AerodynamicForces;
import info.openrocket.core.aerodynamics.BarrowmanCalculator;
import info.openrocket.core.aerodynamics.FlightConditions;
import info.openrocket.core.componentanalysis.CADataBranch;
import info.openrocket.core.componentanalysis.CADataType;
import info.openrocket.core.componentanalysis.CADomainDataType;
import info.openrocket.core.componentanalysis.CAParameterSweep;
import info.openrocket.core.componentanalysis.CAParameters;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.Motor;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.ParallelStage;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.core.util.TestRockets;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.dialogs.componentanalysis.ComponentAnalysisGeneralPanel;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * Milestone 7 run 1, part A2: what OpenRocket's component analysis dialog computes for its General tab (the stability,
 * drag and roll tables of ComponentAnalysisGeneralPanel.stateChanged()) and what its parameter sweep
 * (core componentanalysis/CAParameterSweep) stores, on OpenRocket's own classes. tests/core/componentanalysis/
 * ComponentAnalysisTablesTests.cpp and CAParameterSweepTests.cpp pin what it prints by hand (expected.txt; see
 * ../README.md).
 * <p>
 * The environment: OpenRocket's services with SwingPreferences of a fresh store (the default Mach number 0.3), the
 * bundled motor database, no component presets, FlatLaf Light, 3D off. Each design is loaded from data/examples and
 * its automatic dimensions settled as the golden harness settles them (tools/openrocket-goldens'
 * AutomaticDimensions), then shown in a RocketPanel (the figure's rotation 0) over which the real
 * ComponentAnalysisGeneralPanel is built in a JDialog that is never shown (a virtual display: needs-display). The
 * tables are read from the panel's own lists by reflection after it computed:
 * <ul>
 * <li>TABLES: a design at the conditions the dialog opens with (Worst on: the theta is the worst wind direction), or
 * at fixed ones (Worst off, then the wind direction, angle of attack, Mach number and roll rate set through the
 * panel's own models, then stateChanged())</li>
 * <li>PARAMS: the parameters' theta, angle of attack, Mach number and roll rate after the computation; REF: the
 * conditions' reference length and area</li>
 * <li>STAB: a row of the stability table (hierarchy depth, the class of its source, a motor's "Motor", the name, the
 * mass of one instance, the aggregate mass and its CG, the CP and CNa); DRAG: a row of the drag table (the class of
 * its component and its name as the table shows it, "Total (Rocket)" for the rocket; the pressure, base, friction,
 * per-instance and total CD, and the total CD's share of the first row's per-instance CD in percent, as its renderer
 * computes it); ROLL: a row of the roll table (the same name; forcing, damping and total, getCroll()); WARN: the
 * warnings list</li>
 * <li>BUG135: the boosters on the boosters of TestRockets' Falcon 9 Heavy (QtRocket's TestBoostersOnBoostersRocket)
 * with only the inner boosters active (an active stage below two inactive ones): what opening the panel throws, and
 * what stateChanged() throws when the selection is made with the panel open; the first frame of the exception in
 * OpenRocket's own classes</li>
 * <li>SWEEP and SROW: CAParameterSweep over the Mach numbers and angles of attack of "A simple model rocket" (fresh
 * parameters of the rocket: theta 0, Mach 0.3, angle of attack 0, roll rate as given; Java's sweep clones them when it
 * is made, after the roll rate was set): the number of points, the domain values and the rocket's, the stage's and the
 * fin set's values at some points (Java's total roll coefficient is forcing + damping, OpenRocket bug 129)</li>
 * </ul>
 * Values are printed as Java's Double.toString() prints them, non-ASCII characters as \\uXXXX escapes.
 */
public class ComponentAnalysisTablesProbe {

	static final String[] DESIGNS = { "A simple model rocket.ork", "Clustered motors.ork",
			"Pods--airframes and winglets.ork", "Parallel booster staging.ork" };

	public static void main(String[] args) throws Exception {
		System.setProperty("openrocket.3d.disable", "true");
		bootstrap();
		UITheme.Themes.LIGHT.applyTheme();
		((SwingPreferences) Application.getPreferences()).setComputeFlightInBackground(false);
		int status = 0;
		try {
			SwingUtilities.invokeAndWait(() -> {
				try {
					run();
				} catch (Exception e) {
					throw new RuntimeException(e);
				}
			});
		} catch (Exception e) {
			e.printStackTrace();
			status = 1;
		}
		System.out.flush();
		System.exit(status);
	}

	static void run() throws Exception {
		File examples = new File(System.getProperty("qtrocket.repo"), "data/examples");
		for (String design : DESIGNS) {
			tables(new File(examples, design), null);
		}
		// theta 30 degrees, angle of attack 5 degrees, Mach 0.8, roll rate 1 rad/s
		double[] fixed = { Math.toRadians(30), Math.toRadians(5), 0.8, 1.0 };
		tables(new File(examples, "A simple model rocket.ork"), fixed);
		tables(new File(examples, "Parallel booster staging.ork"), fixed);
		bug135();
		sweeps(new File(examples, "A simple model rocket.ork"));
	}

	static String escape(String text) {
		StringBuilder out = new StringBuilder();
		for (char c : text.toCharArray()) {
			if (c < 0x20 || c > 0x7e) {
				out.append(String.format("\\u%04x", (int) c));
			} else {
				out.append(c);
			}
		}
		return out.toString();
	}

	static String d(double value) {
		return Double.toString(value);
	}

	static Object field(Object o, String name) throws Exception {
		Field f = o.getClass().getDeclaredField(name);
		f.setAccessible(true);
		return f.get(o);
	}

	static OpenRocketDocument load(File file) throws Exception {
		OpenRocketDocument document = new GeneralRocketLoader(file).load();
		settle(document.getRocket());
		return document;
	}

	/** The panel over a RocketPanel of the document, in a dialog that is never shown. */
	static ComponentAnalysisGeneralPanel panel(OpenRocketDocument document) {
		RocketPanel rocketPanel = new RocketPanel(document);
		rocketPanel.setSelectionModel(new DefaultTreeSelectionModel());
		return new ComponentAnalysisGeneralPanel(new JDialog(), rocketPanel);
	}

	static void tables(File file, double[] fixed) throws Exception {
		OpenRocketDocument document = load(file);
		ComponentAnalysisGeneralPanel panel = panel(document);
		if (fixed == null) {
			System.out.println("TABLES " + file.getName() + " opened (Worst)");
		} else {
			System.out.println("TABLES " + file.getName() + " fixed theta=" + d(fixed[0]) + " aoa=" + d(fixed[1])
					+ " mach=" + d(fixed[2]) + " roll=" + d(fixed[3]));
			((JToggleButton) field(panel, "worstToggle")).setSelected(false);
			((DoubleModel) field(panel, "theta")).setValue(fixed[0]);
			((DoubleModel) field(panel, "aoa")).setValue(fixed[1]);
			((DoubleModel) field(panel, "mach")).setValue(fixed[2]);
			((DoubleModel) field(panel, "roll")).setValue(fixed[3]);
			panel.stateChanged(null);
		}
		CAParameters parameters = panel.getParameters();
		System.out.println("PARAMS theta=" + d(parameters.getTheta()) + " aoa=" + d(parameters.getAOA()) + " mach="
				+ d(parameters.getMach()) + " roll=" + d(parameters.getRollRate()));
		FlightConditions conditions = (FlightConditions) field(panel, "conditions");
		System.out.println("REF length=" + d(conditions.getRefLength()) + " area=" + d(conditions.getRefArea())
				+ " theta=" + d(conditions.getTheta()));
		for (Object row : (List<?>) field(panel, "stabData")) {
			Object source = field(row, "source");
			String kind = source instanceof Motor ? "Motor" : source.getClass().getSimpleName();
			CoordinateIF cm = (CoordinateIF) field(row, "cm");
			System.out.println("STAB|" + field(row, "hierarchyDepth") + "|" + kind + "|"
					+ escape((String) field(row, "name")) + "|each=" + d((Double) field(row, "eachMass")) + "|all="
					+ d(cm.getWeight()) + "|cg=" + d(cm.getX()) + "|cp=" + d((Double) field(row, "cpx")) + "|cna="
					+ d((Double) field(row, "cna")));
		}
		@SuppressWarnings("unchecked")
		List<AerodynamicForces> drag = (List<AerodynamicForces>) field(panel, "dragData");
		double totalCD = drag.isEmpty() ? Double.NaN : drag.get(0).getCD();
		for (AerodynamicForces forces : drag) {
			RocketComponent c = forces.getComponent();
			System.out.println("DRAG|" + c.getClass().getSimpleName() + "|" + shownName(c) + "|pressure="
					+ d(forces.getPressureCD()) + "|base=" + d(forces.getBaseCD()) + "|friction="
					+ d(forces.getFrictionCD()) + "|each=" + d(forces.getCD()) + "|total=" + d(forces.getCDTotal())
					+ "|share=" + d(100 * forces.getCDTotal() / totalCD));
		}
		@SuppressWarnings("unchecked")
		List<AerodynamicForces> roll = (List<AerodynamicForces>) field(panel, "rollData");
		for (AerodynamicForces forces : roll) {
			RocketComponent c = forces.getComponent();
			System.out.println("ROLL|" + c.getClass().getSimpleName() + "|" + shownName(c) + "|forcing="
					+ d(forces.getCrollForce()) + "|damping=" + d(forces.getCrollDamp()) + "|total="
					+ d(forces.getCroll()));
		}
		@SuppressWarnings("unchecked")
		ListModel<Object> warnings = ((JList<Object>) field(panel, "warningList")).getModel();
		for (int i = 0; i < warnings.getSize(); i++) {
			System.out.println("WARN " + escape(String.valueOf(warnings.getElementAt(i))));
		}
	}

	/** The drag and roll tables' Component column: "Total (Rocket)" for the rocket, the component's name otherwise. */
	static String shownName(RocketComponent c) {
		return escape(c instanceof Rocket ? "Total (Rocket)" : c.toString());
	}

	/** The first frame of @p t in OpenRocket's own classes. */
	static String where(Throwable t) {
		for (StackTraceElement frame : t.getStackTrace()) {
			if (frame.getClassName().startsWith("info.openrocket.")) {
				return frame.getClassName() + "." + frame.getMethodName() + ":" + frame.getLineNumber();
			}
		}
		return "?";
	}

	static String thrown(Throwable t) {
		return t.getClass().getSimpleName() + " at " + where(t);
	}

	/** TestRockets' Falcon 9 Heavy with boosters on its boosters (QtRocket's TestBoostersOnBoostersRocket). */
	static Rocket boostersOnBoosters() {
		Rocket rocket = TestRockets.makeFalcon9Heavy();
		BodyTube boosterBody = null;
		for (RocketComponent c : rocket) {
			if (c instanceof BodyTube && c.getName().equals("Booster Body")) {
				boosterBody = (BodyTube) c;
			}
		}
		ParallelStage inner = new ParallelStage();
		inner.setName("Inner Boosters");
		inner.setInstanceCount(2);
		boosterBody.addChild(inner);
		inner.addChild(new NoseCone(Transition.Shape.OGIVE, 0.05, 0.015));
		BodyTube innerBody = new BodyTube(0.2, 0.015, 0.001);
		inner.addChild(innerBody);
		innerBody.addChild(new TrapezoidFinSet(3, 0.04, 0.02, 0.01, 0.03));
		return rocket;
	}

	static void bug135() {
		Rocket rocket = boostersOnBoosters();
		int innerStage = rocket.getStageCount() - 1;
		OpenRocketDocument document = OpenRocketDocumentFactory.createDocumentFromRocket(rocket);
		System.out.println("BUG135 stages=" + rocket.getStageCount() + " inner=" + innerStage);
		rocket.getSelectedConfiguration().setOnlyStage(innerStage);
		try {
			panel(document);
			System.out.println("BUG135 opened with only the inner boosters active");
		} catch (Throwable t) {
			System.out.println("BUG135 opening with only the inner boosters active throws " + thrown(t));
		}
		rocket.getSelectedConfiguration().setAllStages();
		ComponentAnalysisGeneralPanel panel = panel(document);
		System.out.println("BUG135 opened with every stage active");
		try {
			rocket.getSelectedConfiguration().setOnlyStage(innerStage);
			System.out.println("BUG135 selecting only the inner boosters: no exception");
		} catch (Throwable t) {
			System.out.println("BUG135 selecting only the inner boosters throws " + thrown(t));
		}
		for (int i = 0; i < 2; i++) {
			try {
				panel.stateChanged(null);
				System.out.println("BUG135 recomputation " + i + ": no exception");
			} catch (Throwable t) {
				System.out.println("BUG135 recomputation " + i + " throws " + thrown(t));
			}
		}
	}

	static void sweeps(File file) throws Exception {
		Rocket rocket = load(file).getRocket();
		AxialStage stage = rocket.getStage(0);
		RocketComponent fins = null;
		for (RocketComponent c : rocket) {
			if (c instanceof TrapezoidFinSet) {
				fins = c;
			}
		}
		CAParameters parameters = new CAParameters(rocket, 0);
		BarrowmanCalculator calculator = new BarrowmanCalculator();
		sweep("M", new CAParameterSweep(parameters, calculator, rocket), CADomainDataType.MACH, rocket, stage, fins,
				new int[] { 0, 1, 12, 40, 200 });
		parameters.setRollRate(2 * Math.PI);
		sweep("a roll=" + d(parameters.getRollRate()), new CAParameterSweep(parameters, calculator, rocket),
				CADomainDataType.AOA, rocket, stage, fins, new int[] { 0, 5, 30 });
	}

	static void sweep(String label, CAParameterSweep sweep, CADomainDataType type, Rocket rocket, AxialStage stage,
			RocketComponent fins, int[] rows) {
		CADataBranch branch = sweep.sweep(type, type.getMin(), type.getMax(), type.getDelta(), 0);
		System.out.println("SWEEP " + label + " points=" + branch.getLength());
		List<Double> domain = branch.getView(type);
		CADataType[] types = { CADataType.CP_X, CADataType.CNa, CADataType.PRESSURE_CD, CADataType.BASE_CD,
				CADataType.FRICTION_CD, CADataType.PER_INSTANCE_CD, CADataType.TOTAL_CD,
				CADataType.ROLL_FORCING_COEFFICIENT, CADataType.ROLL_DAMPING_COEFFICIENT,
				CADataType.TOTAL_ROLL_COEFFICIENT };
		RocketComponent[] components = { rocket, stage, fins };
		String[] names = { "rocket", "stage", "fins" };
		for (int row : rows) {
			for (int c = 0; c < components.length; c++) {
				StringBuilder line = new StringBuilder("SROW " + row + "|" + d(domain.get(row)) + "|" + names[c]);
				for (CADataType t : types) {
					line.append('|').append(t.getSymbol()).append('=')
							.append(d(branch.getByIndex(t, components[c], row)));
				}
				System.out.println(line);
			}
		}
	}

	/** tools/openrocket-goldens' AutomaticDimensions.settle(). */
	static void settle(Rocket rocket) {
		List<RocketComponent> comps = new ArrayList<>();
		for (RocketComponent c : rocket) {
			comps.add(c);
		}
		List<Object> previous = settledValues(comps);
		for (int pass = 0; pass < 20; pass++) {
			List<Object> current = settledValues(comps);
			if (current.equals(previous)) {
				return;
			}
			previous = current;
		}
		throw new IllegalStateException("did not settle: " + rocket.getName());
	}

	static List<Object> settledValues(List<RocketComponent> comps) {
		List<Object> values = new ArrayList<>();
		for (RocketComponent c : comps) {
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

	static void bootstrap() throws Exception {
		Path bundledDb = Path.of(System.getProperty("qtrocket.repo"), "data", "motors", "initial_motors.db");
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
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
	}
}
