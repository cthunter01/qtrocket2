package probe;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.aerodynamics.BarrowmanCalculator;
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
import info.openrocket.core.file.CSVExport;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.util.TestRockets;

/**
 * Milestone 7 run 1, part A3: what OpenRocket's CSV export of component analysis data (core
 * file/CSVExport.exportCSV(OutputStream, CAParameters, CADataBranch, ...), the export of the component analysis
 * dialog's Plot / Export tab) writes, byte for byte, on OpenRocket's core with ServicesForTesting and the bundled
 * motor database. tests/core/file/component_analysis_csv_export_tests.cpp pins what it prints by hand (expected.txt;
 * see ../README.md).
 * <p>
 * Each CASE is one export: the lines it wrote (CSV|, split at '\n', every character below 0x20 or above 0x7e as a
 * \\uXXXX escape: a tab is \\u0009, the unit "none" U+200B is \\u200b), then END with the number of bytes (UTF-8).
 * An export that throws prints THROWS with the exception and the first frame of it in OpenRocket's classes, after the
 * lines it wrote before (its writer is closed, and so flushed, in a finally block).
 * <ul>
 * <li>The synthetic cases: a CADataBranch filled by hand (setDomainValue(), setValue()) over the components of
 * TestRockets' makeEstesAlphaIII() (its default configuration selected) or makeBeta() (TEST_FCID_1 selected), with
 * values that exercise TextUtil.doubleToString() (zero, negative zero, NaN, an infinity, small and large magnitudes)
 * and a column that starts in the third row; the parameters theta pi/30, angle of attack 0, Mach 0.3 and roll rate 0
 * unless the case says otherwise, their units null (Double.toString() in the "# Parameters" line) unless it gives
 * them; every option of the export (the field separator, the decimal places, the exponential notation, the comment
 * starter, the analysis comments and the field descriptions), each domain type, empty component lists (Java's header
 * separators), no fields, a branch without the domain column, names with commas, quotes, HTML and non-ASCII
 * characters (written raw), a stage left out of the configuration.</li>
 * <li>The sweeps: CAParameterSweep over "A simple model rocket" (data/examples, its automatic dimensions settled as
 * tools/openrocket-goldens' AutomaticDimensions settles them) with BarrowmanCalculator, the parameters set before the
 * sweep is made (Java's sweep clones them then: OpenRocket bug 128 is not met), and the export of what it gives: the
 * Mach numbers 0 to 0.1 with the defaults (the M7 analysis scout's probe), the angles of attack 0 to 30 degrees with
 * the parameters' units, ";", 5 decimals without the exponential notation and "%".</li>
 * <li>BUG132: a component the branch has no column for (the launch lug chosen for CNa, which the branch has for the
 * rocket and the nose cone only): Java's NullPointerException in writeData().</li>
 * </ul>
 */
public class ComponentAnalysisCsvProbe {

	// Set after bootstrap(): the component analysis types translate their names when their class is loaded, which
	// needs the translator of the services.
	static CADomainDataType MACH;
	static CADomainDataType AOA;
	static CADomainDataType WIND;
	static CADomainDataType ROLL;
	static Unit NONE;

	public static void main(String[] args) throws Exception {
		bootstrap();
		MACH = CADomainDataType.MACH;
		AOA = CADomainDataType.AOA;
		WIND = CADomainDataType.WIND_DIRECTION;
		ROLL = CADomainDataType.ROLL_RATE;
		NONE = UnitGroup.UNITS_NONE.getDefaultUnit();
		synthetic();
		beta();
		sweeps();
		bug132();
		System.out.flush();
	}

	// ------------------------------------------------------------------------------------------ output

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

	static String where(Throwable t) {
		for (StackTraceElement frame : t.getStackTrace()) {
			if (frame.getClassName().startsWith("info.openrocket.")) {
				return frame.getClassName() + "." + frame.getMethodName() + ":" + frame.getLineNumber();
			}
		}
		return "?";
	}

	/** The options of an export. */
	static final class Options {
		String separator = ",";
		int decimals = 3;
		boolean exponential = true;
		boolean analysisComments = true;
		boolean fieldDescriptions = true;
		String comment = "#";

		Options separator(String s) {
			separator = s;
			return this;
		}

		Options decimals(int d, boolean e) {
			decimals = d;
			exponential = e;
			return this;
		}

		Options comments(boolean analysis, boolean descriptions) {
			analysisComments = analysis;
			fieldDescriptions = descriptions;
			return this;
		}

		Options comment(String c) {
			comment = c;
			return this;
		}
	}

	static void export(String label, CAParameters parameters, CADataBranch branch, CADomainDataType domain,
			CADataType[] fields, RocketComponent[][] components, Unit[] units, Options o) {
		Map<CADataType, List<RocketComponent>> map = new HashMap<>();
		for (int i = 0; i < fields.length; i++) {
			map.put(fields[i], new ArrayList<>(Arrays.asList(components[i])));
		}
		System.out.println("CASE " + label);
		ByteArrayOutputStream out = new ByteArrayOutputStream();
		String thrown = null;
		try {
			CSVExport.exportCSV(out, parameters, branch, domain, fields, map, units, o.separator, o.decimals,
					o.exponential, o.analysisComments, o.fieldDescriptions, o.comment);
		} catch (Exception e) {
			thrown = e.getClass().getSimpleName() + " at " + where(e);
		}
		String text = out.toString(StandardCharsets.UTF_8);
		int start = 0;
		while (start < text.length()) {
			int end = text.indexOf('\n', start);
			if (end < 0) {
				System.out.println("CSV-UNTERMINATED|" + escape(text.substring(start)));
				break;
			}
			System.out.println("CSV|" + escape(text.substring(start, end)));
			start = end + 1;
		}
		if (thrown != null) {
			System.out.println("THROWS " + thrown);
		}
		System.out.println("END " + label + " bytes=" + out.size());
	}

	// --------------------------------------------------------------------------------------- the rockets

	/** The parameters of the synthetic cases: theta pi/30, angle of attack 0, Mach 0.3, roll rate 0, no units. */
	static CAParameters parameters(Rocket rocket) {
		CAParameters parameters = new CAParameters(rocket, Math.PI / 30);
		parameters.setAOA(0.0);
		parameters.setMach(0.3);
		parameters.setRollRate(0.0);
		return parameters;
	}

	static RocketComponent named(Rocket rocket, String name) {
		for (RocketComponent c : rocket) {
			if (c.getName().equals(name)) {
				return c;
			}
		}
		throw new IllegalArgumentException("no component " + name);
	}

	static final double[] DOMAIN = { 0.0, 0.0001234, 0.35, 12345.678 };
	static final double[] CP_ROCKET = { 0.33055802703513604, 0.0004, Double.NaN, -0.25 };
	static final double[] CP_FINS = { 0.3745999999999999, 1.5, 0.0, 12.5 };
	static final double[] CNA_ROCKET = { 14.902577021149774, 0.0, 1.0E-7, 123456.0 };
	static final double[] CNA_NOSE = { 2.0, 0.5 };
	static final double[] CD_ROCKET = { 0.6376482208597289, -0.0012, Double.POSITIVE_INFINITY, 2.0 };
	static final double[] CD_BODY = { 0.43446, 0.5, -0.0, 1.0E-12 };
	static final double[] CL_FINS = { -0.1275, 0.0, -0.0, 3.0E-5 };
	static final double[] PRESSURE_LUG = { 0.01, 0.02, 0.03, 0.04 };

	/**
	 * The synthetic branch over the Estes Alpha III: four rows; with the domain type, its column; CP of the rocket and
	 * the fins, CNa of the rocket (and of the nose cone from the third row on), the total CD of the rocket and the
	 * body tube, the total roll coefficient of the fins, the pressure CD of the launch lug.
	 */
	static CADataBranch alphaBranch(Rocket rocket, CADomainDataType domain) {
		RocketComponent nose = named(rocket, "Nose Cone");
		RocketComponent body = named(rocket, "Body Tube");
		RocketComponent fins = named(rocket, "3 Fin Set");
		RocketComponent lug = named(rocket, "Launch Lugs");
		CADataBranch branch = domain != null ? new CADataBranch("Synthetic", domain) : new CADataBranch("Synthetic");
		for (int row = 0; row < DOMAIN.length; row++) {
			branch.addPoint();
			if (domain != null) {
				branch.setDomainValue(domain, DOMAIN[row]);
			}
			branch.setValue(CADataType.CP_X, rocket, CP_ROCKET[row]);
			branch.setValue(CADataType.CP_X, fins, CP_FINS[row]);
			branch.setValue(CADataType.CNa, rocket, CNA_ROCKET[row]);
			if (row >= 2) {
				branch.setValue(CADataType.CNa, nose, CNA_NOSE[row - 2]);
			}
			branch.setValue(CADataType.TOTAL_CD, rocket, CD_ROCKET[row]);
			branch.setValue(CADataType.TOTAL_CD, body, CD_BODY[row]);
			branch.setValue(CADataType.TOTAL_ROLL_COEFFICIENT, fins, CL_FINS[row]);
			branch.setValue(CADataType.PRESSURE_CD, lug, PRESSURE_LUG[row]);
		}
		return branch;
	}

	static Unit unit(UnitGroup group, String name) {
		return group.getUnit(name);
	}

	static void synthetic() {
		Rocket rocket = TestRockets.makeEstesAlphaIII();
		RocketComponent nose = named(rocket, "Nose Cone");
		RocketComponent body = named(rocket, "Body Tube");
		RocketComponent fins = named(rocket, "3 Fin Set");
		RocketComponent lug = named(rocket, "Launch Lugs");
		Unit cm = unit(UnitGroup.UNITS_LENGTH, "cm");

		CADataType[] three = { CADataType.CP_X, CADataType.CNa, CADataType.TOTAL_CD };
		RocketComponent[][] threeComponents = { { rocket, fins }, { rocket, nose }, { rocket, body } };
		Unit[] threeUnits = { cm, NONE, NONE };

		export("defaults", parameters(rocket), alphaBranch(rocket, MACH), MACH, three, threeComponents, threeUnits,
				new Options());

		CAParameters withUnits = parameters(rocket);
		withUnits.setThetaUnit(unit(UnitGroup.UNITS_ANGLE, "\u00b0"));
		withUnits.setMachUnit(UnitGroup.UNITS_COEFFICIENT.getDefaultUnit());
		withUnits.setRollRateUnit(unit(UnitGroup.UNITS_ROLL, "rpm"));
		export("aoa-domain-units", withUnits, alphaBranch(rocket, AOA), AOA, three, threeComponents,
				new Unit[] { unit(UnitGroup.UNITS_LENGTH, "mm"), NONE, NONE }, new Options());

		CAParameters wind = parameters(rocket);
		wind.setAOA(Math.toRadians(5));
		wind.setRollRate(1.0);
		wind.setAOAUnit(unit(UnitGroup.UNITS_ANGLE, "rad"));
		wind.setRollRateUnit(unit(UnitGroup.UNITS_ROLL, "\u00b0/s"));
		export("wind-domain-units", wind, alphaBranch(rocket, WIND), WIND,
				new CADataType[] { CADataType.CP_X, CADataType.TOTAL_ROLL_COEFFICIENT }, new RocketComponent[][] {
						{ fins }, { fins } },
				new Unit[] { unit(UnitGroup.UNITS_LENGTH, "in"), NONE }, new Options());

		CAParameters roll = parameters(rocket);
		roll.setThetaUnit(unit(UnitGroup.UNITS_ANGLE, "arcmin"));
		roll.setAOAUnit(unit(UnitGroup.UNITS_ANGLE, "\u00b0"));
		roll.setMachUnit(UnitGroup.UNITS_COEFFICIENT.getDefaultUnit());
		export("roll-domain-units", roll, alphaBranch(rocket, ROLL), ROLL, new CADataType[] { CADataType.CNa },
				new RocketComponent[][] { { rocket } }, new Unit[] { NONE }, new Options());

		export("separator-semicolon", parameters(rocket), alphaBranch(rocket, MACH), MACH, three, threeComponents,
				threeUnits, new Options().separator(";").comment("%"));
		export("separator-space", parameters(rocket), alphaBranch(rocket, MACH), MACH, three, threeComponents,
				threeUnits, new Options().separator(" ").comment(";"));
		export("separator-tab", parameters(rocket), alphaBranch(rocket, MACH), MACH, three, threeComponents,
				threeUnits, new Options().separator("\t").comment("//"));
		export("decimals-0-plain", parameters(rocket), alphaBranch(rocket, MACH), MACH, three, threeComponents,
				threeUnits, new Options().decimals(0, false));
		export("decimals-1-exponential", parameters(rocket), alphaBranch(rocket, MACH), MACH, three,
				threeComponents, threeUnits, new Options().decimals(1, true));
		export("decimals-8-exponential", parameters(rocket), alphaBranch(rocket, MACH), MACH, three,
				threeComponents, threeUnits, new Options().decimals(8, true));
		export("decimals-15-plain", parameters(rocket), alphaBranch(rocket, MACH), MACH, three, threeComponents,
				threeUnits, new Options().decimals(15, false));
		export("no-analysis-comments", parameters(rocket), alphaBranch(rocket, MACH), MACH, three, threeComponents,
				threeUnits, new Options().comments(false, true));
		export("no-field-descriptions", parameters(rocket), alphaBranch(rocket, MACH), MACH, three,
				threeComponents, threeUnits, new Options().comments(true, false));
		export("no-comments", parameters(rocket), alphaBranch(rocket, MACH), MACH, three, threeComponents,
				threeUnits, new Options().comments(false, false));

		export("empty-middle", parameters(rocket), alphaBranch(rocket, MACH), MACH, three,
				new RocketComponent[][] { { rocket }, {}, { rocket } }, threeUnits, new Options());
		export("empty-last", parameters(rocket), alphaBranch(rocket, MACH), MACH, three,
				new RocketComponent[][] { { rocket }, { rocket }, {} }, threeUnits, new Options());
		export("empty-only", parameters(rocket), alphaBranch(rocket, MACH), MACH,
				new CADataType[] { CADataType.CNa }, new RocketComponent[][] { {} }, new Unit[] { NONE },
				new Options());
		export("no-fields", parameters(rocket), alphaBranch(rocket, MACH), MACH, new CADataType[0],
				new RocketComponent[0][], new Unit[0], new Options());
		export("repeated-component", parameters(rocket), alphaBranch(rocket, MACH), MACH,
				new CADataType[] { CADataType.CP_X }, new RocketComponent[][] { { rocket, fins, rocket } },
				new Unit[] { cm }, new Options());
		export("no-domain-column", parameters(rocket), alphaBranch(rocket, null), MACH,
				new CADataType[] { CADataType.CP_X }, new RocketComponent[][] { { rocket, fins } },
				new Unit[] { cm }, new Options());

		CAParameters odd = parameters(rocket);
		odd.setTheta(Double.NaN);
		odd.setThetaUnit(unit(UnitGroup.UNITS_ANGLE, "\u00b0"));
		odd.setAOA(-0.0);
		odd.setRollRate(1.0E7);
		export("odd-parameters", odd, alphaBranch(rocket, MACH), MACH, new CADataType[] { CADataType.CNa },
				new RocketComponent[][] { { rocket } }, new Unit[] { NONE }, new Options());
		CAParameters small = parameters(rocket);
		small.setTheta(1.0E-5);
		small.setMach(12345.678);
		small.setMachUnit(UnitGroup.UNITS_COEFFICIENT.getDefaultUnit());
		small.setRollRate(-2.5);
		small.setRollRateUnit(unit(UnitGroup.UNITS_ROLL, "rpm"));
		export("small-and-large-parameters", small, alphaBranch(rocket, AOA), AOA,
				new CADataType[] { CADataType.CNa }, new RocketComponent[][] { { rocket } }, new Unit[] { NONE },
				new Options());

		// Names: written as they are, without HTML removal or escaping
		Rocket renamed = TestRockets.makeEstesAlphaIII();
		RocketComponent renamedLug = named(renamed, "Launch Lugs");
		CADataBranch renamedBranch = alphaBranch(renamed, MACH);
		renamedLug.setName("Lug, \"the\" one \u00d7 2 <b>x</b>");
		named(renamed, "Stage").setName("Stage <i>one</i>, \u00e9");
		renamed.getSelectedConfiguration().setName("Flight, \"one\" \u00b0");
		export("names", parameters(renamed), renamedBranch, MACH, new CADataType[] { CADataType.PRESSURE_CD },
				new RocketComponent[][] { { renamedLug } }, new Unit[] { NONE }, new Options());
	}

	/** The Kit-bash Beta of TestRockets (two stages), all stages active and then the booster alone. */
	static void beta() {
		Rocket rocket = TestRockets.makeBeta();
		RocketComponent sustainer = rocket.getStage(0);
		RocketComponent booster = rocket.getStage(1);
		CADataBranch branch = new CADataBranch("Beta", MACH);
		double[][] values = { { 1.25, 2.5, 3.75 }, { 0.5, 0.25, 0.125 } };
		for (int row = 0; row < 2; row++) {
			branch.addPoint();
			branch.setDomainValue(MACH, 0.1 * (row + 1));
			branch.setValue(CADataType.CNa, rocket, values[row][0]);
			branch.setValue(CADataType.CNa, sustainer, values[row][1]);
			branch.setValue(CADataType.CNa, booster, values[row][2]);
		}
		CADataType[] fields = { CADataType.CNa };
		RocketComponent[][] components = { { rocket, sustainer, booster } };
		export("beta-all-stages", parameters(rocket), branch, MACH, fields, components, new Unit[] { NONE },
				new Options());
		rocket.getSelectedConfiguration().setOnlyStage(1);
		export("beta-booster-only", parameters(rocket), branch, MACH, fields, components, new Unit[] { NONE },
				new Options());
	}

	static void sweeps() throws Exception {
		File examples = new File(System.getProperty("qtrocket.repo"), "data/examples");
		Rocket rocket = new GeneralRocketLoader(new File(examples, "A simple model rocket.ork")).load().getRocket();
		settle(rocket);
		BarrowmanCalculator calculator = new BarrowmanCalculator();

		// The analysis scout's sweep: the Mach numbers 0 to 0.1, the total CD and CP of the rocket, the defaults
		CAParameters parameters = new CAParameters(rocket, Math.PI / 30);
		parameters.setAOA(0.0);
		parameters.setRollRate(0.0);
		CADataBranch mach = new CAParameterSweep(parameters, calculator, rocket).sweep(MACH, 0.0, 0.1, 0.025,
				parameters.getMach());
		export("sweep-mach", parameters, mach, MACH, new CADataType[] { CADataType.TOTAL_CD, CADataType.CP_X },
				new RocketComponent[][] { { rocket }, { rocket } },
				new Unit[] { NONE, UnitGroup.UNITS_LENGTH.getDefaultUnit() }, new Options());

		// The angles of attack 0 to 30 degrees at the wind direction 30 degrees, Mach 0.3 and 1 rad/s
		CAParameters attack = new CAParameters(rocket, Math.PI / 6);
		attack.setMach(0.3);
		attack.setRollRate(1.0);
		attack.setThetaUnit(unit(UnitGroup.UNITS_ANGLE, "\u00b0"));
		attack.setMachUnit(UnitGroup.UNITS_COEFFICIENT.getDefaultUnit());
		attack.setRollRateUnit(unit(UnitGroup.UNITS_ROLL, "r/s"));
		CADataBranch aoa = new CAParameterSweep(attack, calculator, rocket).sweep(AOA, 0.0, Math.PI / 6,
				Math.PI / 30, attack.getAOA());
		RocketComponent fins = named(rocket, "Trapezoidal fin set");
		export("sweep-aoa", attack, aoa, AOA,
				new CADataType[] { CADataType.CNa, CADataType.CP_X, CADataType.TOTAL_CD,
						CADataType.ROLL_DAMPING_COEFFICIENT },
				new RocketComponent[][] { { rocket }, { rocket, fins }, { rocket }, { fins } },
				new Unit[] { NONE, unit(UnitGroup.UNITS_LENGTH, "mm"), NONE, NONE },
				new Options().separator(";").decimals(5, false).comment("%"));
	}

	static void bug132() {
		Rocket rocket = TestRockets.makeEstesAlphaIII();
		RocketComponent lug = named(rocket, "Launch Lugs");
		export("bug132", parameters(rocket), alphaBranch(rocket, MACH), MACH,
				new CADataType[] { CADataType.CP_X, CADataType.CNa }, new RocketComponent[][] { { rocket }, { lug } },
				new Unit[] { unit(UnitGroup.UNITS_LENGTH, "cm"), NONE }, new Options());
	}

	// --------------------------------------------------------------------------------- the environment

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
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
	}
}
