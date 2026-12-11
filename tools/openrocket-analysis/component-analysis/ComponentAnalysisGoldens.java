package info.openrocket.swing.gui.dialogs.componentanalysis;

import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.IdentityHashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

import analysis.AnalysisEnvironment;
import analysis.AnalysisJson;
import info.openrocket.core.aerodynamics.AerodynamicCalculator;
import info.openrocket.core.aerodynamics.AerodynamicForces;
import info.openrocket.core.aerodynamics.BarrowmanCalculator;
import info.openrocket.core.aerodynamics.FlightConditions;
import info.openrocket.core.componentanalysis.CADataBranch;
import info.openrocket.core.componentanalysis.CADataType;
import info.openrocket.core.componentanalysis.CADomainDataType;
import info.openrocket.core.componentanalysis.CAParameterSweep;
import info.openrocket.core.componentanalysis.CAParameters;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.file.CSVExport;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.logging.Warning;
import info.openrocket.core.logging.WarningSet;
import info.openrocket.core.masscalc.CMAnalysisEntry;
import info.openrocket.core.masscalc.MassCalculator;
import info.openrocket.core.motor.MotorConfiguration;
import info.openrocket.core.rocketcomponent.ComponentAssembly;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.FlightConfiguration;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.core.util.MathUtil;
import info.openrocket.core.util.ModID;
import info.openrocket.core.util.TestRockets;
import info.openrocket.core.util.TextUtil;
import probe.DeterministicUuids;

/**
 * The family component-analysis of tools/openrocket-analysis (see its README.md): what OpenRocket's component analysis
 * computes for the 16 example designs and the 13 test rockets of the goldens, written as
 * tests/data/goldens/analysis/component-analysis/ (a manifest.json and one file per input), the tables QtRocket's
 * ComponentAnalysisGolden compares its componentanalysis/ with.
 * <p>
 * Per flight configuration of a design (each selected in turn, as the goldens' harness selects it, with a new
 * BarrowmanCalculator and new FlightConditions of it): the General tab's tables as the dialog opens (the figure's
 * rotation 0, the Worst toggle on, the angle of attack 0, Mach 0.3, the roll rate 0), with the wind direction Java
 * found, and at fixed conditions (Worst off; the wind direction 30 degrees, the angle of attack 5 degrees, Mach 0.8,
 * the roll rate 60 degrees per second: values a user types in the General tab's default units, which give these
 * doubles exactly). The tables are those of ComponentAnalysisGeneralPanel.stateChanged()
 * (ComponentAnalysisGeneralPanel.java:635-748), replayed line for line without Swing on the panel's own static helpers
 * (this class sits in the panel's package to call them); the theta model's DoubleModel (0 to 2 pi) clamps the worst
 * direction and its change computes again, as the dialog's listener does.
 * <p>
 * For the selected configuration: the tables at supersonic conditions (Worst off; 45 degrees, 10 degrees, Mach 1.5,
 * 120 degrees per second), where the force analysis warns, so that the warnings are compared too. At the fixed
 * conditions: CAParameterSweep over the four domain parameters' default ranges (full resolution; the values of the
 * rocket at every point and of its other assemblies at every stride-th point, the minimum and the maximum of every
 * column, the domain values at every point), over Mach 0 to 2 in steps of 0.25 (every column of every component), and
 * CSVExport.exportCSV() of the sweep over the angles of attack (the rocket's ten data types in their default units, the
 * export panel's default options and the General tab's default units in the parameters).
 * <p>
 * Where QtRocket fixes OpenRocket (the README's "Tool fixes"): bug 128, every sweep is made right before it runs, from
 * the parameters as they are then (no listener); bug 129, the total roll coefficient of every sweep column is the
 * roll forcing less the roll damping coefficient, its minimum and maximum replayed over the values the sweep writes,
 * and the export is written from a copy of the sweep with that column.
 */
public final class ComponentAnalysisGoldens {

	static final int SCHEMA_VERSION = 1;

	/** The dialog's default Mach number (ApplicationPreferences.getDefaultMach(); the test preferences give 0). */
	static final double DIALOG_MACH = 0.3;
	static final double FIXED_THETA = Math.toRadians(30);
	static final double FIXED_AOA = Math.toRadians(5);
	static final double FIXED_MACH = 0.8;
	/** 60 degrees per second: what typing 60 in the roll rate's default unit (UNITS_ROLL's degrees per second) gives. */
	static final double FIXED_ROLL_RATE = Math.toRadians(60);
	/**
	 * The supersonic conditions of the selected configuration's third set of tables (Worst off): above Mach 1.1 every
	 * symmetric body warns (Warning.SUPERSONIC, SymmetricComponentCalc), where the other two sets have no warning.
	 */
	static final double SUPERSONIC_THETA = Math.toRadians(45);
	static final double SUPERSONIC_AOA = Math.toRadians(10);
	static final double SUPERSONIC_MACH = 1.5;
	static final double SUPERSONIC_ROLL_RATE = Math.toRadians(120);
	/**
	 * The sweep the export writes, and its decimals (the export panel's default). Over the angles of attack no value
	 * of the 29 designs is written differently anywhere within the tables' tolerance (checkFormatting()); over the
	 * Mach numbers of mach-coarse the rocket's base CD of three designs is a tie at the third decimal (0.1525 at Mach
	 * 0.5: 0.12 + 0.13 M^2), whose text the last bit decides.
	 */
	static final String CSV_SWEEP = "angle-of-attack";
	static final int CSV_DECIMALS = 3;

	/**
	 * A sweep the tables hold: its range, the points whose values are written (every stride-th of a component's
	 * column, every rocketStride-th of the rocket's) and the components.
	 */
	record SweepDefinition(String name, CADomainDataType type, String typeId, double min, double max, double delta,
			int stride, int rocketStride, boolean allComponents) {
	}

	/** An input of the goldens' manifest. */
	record Input(String name, String kind, String source) {
	}

	/** The column of a sweep: a data type and a component. */
	record Column(CADataType type, RocketComponent component) {
	}

	/** Made after the bootstrap: CADataType translates its names when the class loads. */
	static List<CADataType> types;
	static Map<CADataType, String> typeIds;
	static List<SweepDefinition> sweeps;
	static String rocketTotalName;
	/** The domain values of every sweep, from the first input (every input must give the same). */
	static final Map<String, List<Double>> domainValues = new HashMap<>();

	private ComponentAnalysisGoldens() {
	}

	/**
	 * Arguments: {@code <repo> <out> <work> <commit> <version> <dirty>}, then every input as {@code
	 * example=<name>=<file>} or {@code testrocket=<name>=<TestRockets method>}, in the order of the goldens'
	 * manifest.
	 */
	public static void main(String[] args) throws Exception {
		DeterministicUuids.install();
		Path repo = Path.of(args[0]);
		Path out = Path.of(args[1]);
		Path work = Path.of(args[2]);
		AnalysisEnvironment.bootstrap(repo, work);
		defineTypes();

		List<Input> inputs = new ArrayList<>();
		for (int i = 6; i < args.length; i++) {
			String[] parts = args[i].split("=", 3);
			inputs.add(new Input(parts[1], parts[0], parts[2]));
		}
		List<Object> manifestInputs = AnalysisJson.array();
		for (Input input : inputs) {
			System.err.println(input.name());
			DeterministicUuids.reseed(input.name());
			Rocket rocket = design(repo, input);
			AnalysisEnvironment.settle(rocket);
			AnalysisJson.write(out.resolve(input.name() + ".json"), dump(input, rocket));
			Map<String, Object> entry = AnalysisJson.object();
			entry.put("name", input.name());
			entry.put("kind", input.kind());
			entry.put("file", input.name() + ".json");
			manifestInputs.add(entry);
		}
		AnalysisJson.write(out.resolve("manifest.json"), manifest(args[3], args[4], Boolean.parseBoolean(args[5]),
				manifestInputs));
	}

	static void defineTypes() {
		types = List.of(CADataType.ALL_TYPES);
		CADataType[] expected = { CADataType.CP_X, CADataType.CNa, CADataType.PRESSURE_CD, CADataType.BASE_CD,
				CADataType.FRICTION_CD, CADataType.PER_INSTANCE_CD, CADataType.TOTAL_CD,
				CADataType.ROLL_FORCING_COEFFICIENT, CADataType.ROLL_DAMPING_COEFFICIENT,
				CADataType.TOTAL_ROLL_COEFFICIENT };
		String[] ids = { "CP_X", "CNA", "PRESSURE_CD", "BASE_CD", "FRICTION_CD", "PER_INSTANCE_CD", "TOTAL_CD",
				"ROLL_FORCING_COEFFICIENT", "ROLL_DAMPING_COEFFICIENT", "TOTAL_ROLL_COEFFICIENT" };
		if (types.size() != expected.length) {
			throw new IllegalStateException("CADataType.ALL_TYPES has " + types.size() + " types");
		}
		typeIds = new IdentityHashMap<>();
		for (int i = 0; i < expected.length; i++) {
			if (types.get(i) != expected[i]) {
				throw new IllegalStateException("CADataType.ALL_TYPES is not in the expected order at " + i);
			}
			typeIds.put(expected[i], ids[i]);
		}
		CADomainDataType w = CADomainDataType.WIND_DIRECTION;
		CADomainDataType m = CADomainDataType.MACH;
		CADomainDataType a = CADomainDataType.AOA;
		CADomainDataType r = CADomainDataType.ROLL_RATE;
		sweeps = List.of(
				new SweepDefinition("wind-direction", w, "WIND_DIRECTION", w.getMin(), w.getMax(), w.getDelta(), 5, 1,
						false),
				new SweepDefinition("mach", m, "MACH", m.getMin(), m.getMax(), m.getDelta(), 10, 1, false),
				new SweepDefinition("angle-of-attack", a, "AOA", a.getMin(), a.getMax(), a.getDelta(), 3, 1, false),
				new SweepDefinition("roll-rate", r, "ROLL_RATE", r.getMin(), r.getMax(), r.getDelta(), 5, 1, false),
				new SweepDefinition("mach-coarse", m, "MACH", 0.0, 2.0, 0.25, 1, 1, true));
		rocketTotalName = Application.getTranslator().get("ComponentAnalysisGeneralTab.TOTAL");
	}

	/** The design of {@code input}: an example loaded from its file, or a test rocket built by its maker. */
	static Rocket design(Path repo, Input input) throws Exception {
		if (input.kind().equals("example")) {
			OpenRocketDocument document = new GeneralRocketLoader(repo.resolve(input.source()).toFile()).load();
			return document.getRocket();
		}
		Rocket rocket = (Rocket) TestRockets.class.getMethod(input.source()).invoke(null);
		OpenRocketDocumentFactory.createDocumentFromRocket(rocket);
		return rocket;
	}

	// ---------------------------------------------------------------------------------------------- one input

	static Map<String, Object> dump(Input input, Rocket rocket) throws Exception {
		Map<String, Object> root = AnalysisJson.object();
		root.put("schema", "component-analysis");
		root.put("schemaVersion", SCHEMA_VERSION);
		root.put("input", input.name());

		FlightConfiguration selected = rocket.getSelectedConfiguration();
		int selectedIndex = -1;
		List<Object> configurations = AnalysisJson.array();
		int index = 0;
		for (FlightConfiguration config : rocket.getFlightConfigurations()) {
			if (config.getId().equals(selected.getId())) {
				selectedIndex = index;
			}
			rocket.setSelectedConfiguration(config.getId());
			configurations.add(configuration(rocket, config, index));
			index++;
		}
		rocket.setSelectedConfiguration(selected.getId());
		if (selectedIndex < 0) {
			throw new IllegalStateException(input.name() + ": the selected configuration is none of the rocket's");
		}
		root.put("selectedIndex", selectedIndex);
		root.put("configurations", configurations);

		FlightConfiguration configuration = rocket.getSelectedConfiguration();
		root.put("supersonic", supersonic(rocket, configuration));
		RecordingCalculator calculator = new RecordingCalculator(new BarrowmanCalculator());
		CAParameters parameters = new CAParameters(rocket, 0.0);
		parameters.setTheta(FIXED_THETA);
		parameters.setAOA(FIXED_AOA);
		parameters.setMach(FIXED_MACH);
		parameters.setRollRate(FIXED_ROLL_RATE);
		// The General tab's unit selectors give the parameters the default units when the dialog is made.
		parameters.setThetaUnit(UnitGroup.UNITS_ANGLE.getDefaultUnit());
		parameters.setAOAUnit(UnitGroup.UNITS_ANGLE.getDefaultUnit());
		parameters.setMachUnit(UnitGroup.UNITS_COEFFICIENT.getDefaultUnit());
		parameters.setRollRateUnit(UnitGroup.UNITS_ROLL.getDefaultUnit());
		List<Object> sweepList = AnalysisJson.array();
		CADataBranch csvBranch = null;
		CADomainDataType csvDomain = null;
		for (SweepDefinition definition : sweeps) {
			Sweep sweep = sweep(input, rocket, calculator, parameters, definition);
			sweepList.add(sweep.json);
			if (definition.name().equals(CSV_SWEEP)) {
				csvBranch = sweep.fixedBranch;
				csvDomain = definition.type();
			}
		}
		root.put("sweeps", sweepList);
		root.put("csv", csv(rocket, parameters, csvBranch, csvDomain));
		if (rocket.getSelectedConfiguration() != configuration) {
			throw new IllegalStateException(input.name() + ": the sweeps changed the selected configuration");
		}
		return root;
	}

	static Map<String, Object> configuration(Rocket rocket, FlightConfiguration config, int index) {
		Map<String, Object> o = AnalysisJson.object();
		o.put("index", index);
		o.put("id", config.getId().toString());
		o.put("isDefault", config.getId().isDefaultId());
		o.put("name", config.getName());

		// The dialog's calculator and conditions (ComponentAnalysisGeneralPanel's fields), new per configuration as
		// the goldens' harness makes a new calculator per configuration (BarrowmanCalculator's cache).
		AerodynamicCalculator calculator = new BarrowmanCalculator();
		FlightConditions conditions = new FlightConditions(config);
		CAParameters parameters = new CAParameters(rocket, 0.0);
		parameters.setMach(DIALOG_MACH);
		int[] recomputations = { 0 };
		Map<String, Object> worstTables = stateChanged(rocket, calculator, parameters, conditions, true,
				recomputations);
		if (recomputations[0] > 1) {
			throw new IllegalStateException("the worst wind direction moved again after it was set");
		}
		Map<String, Object> worst = AnalysisJson.object();
		worst.put("theta", parameters.getTheta());
		worst.put("recomputed", recomputations[0] > 0);
		worst.put("tables", worstTables);
		o.put("worst", worst);

		// The user turns Worst off and sets the fixed conditions.
		parameters.setTheta(FIXED_THETA);
		parameters.setAOA(FIXED_AOA);
		parameters.setMach(FIXED_MACH);
		parameters.setRollRate(FIXED_ROLL_RATE);
		Map<String, Object> fixed = AnalysisJson.object();
		fixed.put("tables", stateChanged(rocket, calculator, parameters, conditions, false, null));
		o.put("fixed", fixed);
		return o;
	}

	/**
	 * The tables of the selected configuration at the supersonic conditions (Worst off), with a new calculator and new
	 * conditions as for a configuration.
	 */
	static Map<String, Object> supersonic(Rocket rocket, FlightConfiguration configuration) {
		AerodynamicCalculator calculator = new BarrowmanCalculator();
		FlightConditions conditions = new FlightConditions(configuration);
		CAParameters parameters = new CAParameters(rocket, 0.0);
		parameters.setTheta(SUPERSONIC_THETA);
		parameters.setAOA(SUPERSONIC_AOA);
		parameters.setMach(SUPERSONIC_MACH);
		parameters.setRollRate(SUPERSONIC_ROLL_RATE);
		Map<String, Object> supersonic = AnalysisJson.object();
		supersonic.put("tables", stateChanged(rocket, calculator, parameters, conditions, false, null));
		return supersonic;
	}

	/**
	 * ComponentAnalysisGeneralPanel.stateChanged(), the theta, AOA, Mach and roll models read from {@code parameters}
	 * (the models' source): the tables it fills, as JSON. With {@code worst}, a worst wind direction other than the
	 * parameters' is set on them, clamped as the theta model clamps it, and the computation starts again (the model's
	 * listener), counted in {@code recomputations}.
	 */
	static Map<String, Object> stateChanged(Rocket rocket, AerodynamicCalculator calculator, CAParameters parameters,
			FlightConditions conditions, boolean worst, int[] recomputations) {
		final FlightConfiguration configuration = rocket.getSelectedConfiguration();
		AerodynamicForces forces;
		WarningSet set = new WarningSet();
		conditions.setAOA(parameters.getAOA());
		conditions.setTheta(parameters.getTheta());
		conditions.setMach(parameters.getMach());
		conditions.setRollRate(parameters.getRollRate());
		conditions.setReference(configuration);

		if (worst) {
			calculator.getWorstCP(configuration, conditions, null);
			if (!MathUtil.equals(conditions.getTheta(), parameters.getTheta())) {
				// theta.setValue(conditions.getTheta()): DoubleModel(parameters, "Theta", ..., 0, 2 pi) clamps the
				// value, sets it and fires stateChanged() (fakeChange keeps Worst on).
				parameters.setTheta(MathUtil.clamp(conditions.getTheta(), 0, 2 * Math.PI));
				recomputations[0]++;
				return stateChanged(rocket, calculator, parameters, conditions, worst, recomputations);
			}
		}

		Map<Integer, CMAnalysisEntry> cmMap = MassCalculator.getCMAnalysis(configuration);
		Map<RocketComponent, AerodynamicForces> aeroData = calculator.getForceAnalysis(configuration, conditions, set);

		List<Object> stabData = AnalysisJson.array();
		List<AerodynamicForces> dragData = new ArrayList<>();
		List<AerodynamicForces> rollData = new ArrayList<>();

		for (Object source : ComponentAnalysisGeneralPanel.getStabilityTableSources(configuration)) {
			if (source instanceof MotorConfiguration motorConfig) {
				CMAnalysisEntry cmEntry = cmMap.get(motorConfig.getMotor().getDesignation().hashCode());
				if (cmEntry == null) {
					continue;
				}
				RocketComponent mount = (RocketComponent) motorConfig.getMount();
				stabData.add(stabilityRow(AnalysisEnvironment.pathOf(mount), cmEntry.name,
						ComponentAnalysisGeneralPanel.getComponentHierarchyDepth(mount) + 1, true, cmEntry.eachMass,
						cmEntry.totalCM, 0.0, 0.0));
				continue;
			}

			final RocketComponent comp = (RocketComponent) source;
			CMAnalysisEntry cmEntry = cmMap.get(comp.hashCode());
			if (null == cmEntry) {
				continue;
			}
			if (!ComponentAnalysisGeneralPanel.isComponentSupportedInStabilityTable(comp)) {
				continue;
			}

			String name = cmEntry.name;
			if (cmEntry.source instanceof Rocket) {
				name = rocketTotalName;
			}
			// LongitudinalStabilityRow's cpx and cna start at 0.
			double cpx = 0.0;
			double cna = 0.0;
			forces = aeroData.get(comp);
			if (forces != null && forces.getCP() != null) {
				if ((comp instanceof ComponentAssembly) && (forces.getCP().getWeight() < MathUtil.EPSILON)) {
					cpx = Double.NaN;
				} else {
					cpx = forces.getCP().getX();
				}
				cna = forces.getCP().getWeight();
			}
			stabData.add(stabilityRow(AnalysisEnvironment.pathOf(comp), name,
					ComponentAnalysisGeneralPanel.getComponentHierarchyDepth(comp), false, cmEntry.eachMass,
					cmEntry.totalCM, cpx, cna));
			if (forces == null) {
				continue;
			}

			if (!Double.isNaN(forces.getCD()) && ComponentAnalysisGeneralPanel.isComponentSupportedInDragTable(comp)) {
				dragData.add(forces);
			}
			if (ComponentAnalysisGeneralPanel.isComponentSupportedInRollTable(comp)) {
				rollData.add(forces);
			}
		}

		Map<String, Object> tables = AnalysisJson.object();
		tables.put("theta", conditions.getTheta());
		tables.put("refLength", conditions.getRefLength());
		tables.put("refArea", conditions.getRefArea());
		tables.put("stability", stabData);
		List<Object> drag = AnalysisJson.array();
		for (AerodynamicForces f : dragData) {
			drag.add(AnalysisJson.list(AnalysisEnvironment.pathOf(f.getComponent()), shownName(f.getComponent()),
					f.getPressureCD(), f.getBaseCD(), f.getFrictionCD(), f.getCD(), f.getCDTotal()));
		}
		tables.put("drag", drag);
		List<Object> roll = AnalysisJson.array();
		for (AerodynamicForces f : rollData) {
			roll.add(AnalysisJson.list(AnalysisEnvironment.pathOf(f.getComponent()), shownName(f.getComponent()),
					f.getCrollForce(), f.getCrollDamp(), f.getCroll()));
		}
		tables.put("roll", roll);
		List<Object> warnings = AnalysisJson.array();
		for (Warning w : set) {
			warnings.add(w.toString());
		}
		tables.put("warnings", warnings);
		return tables;
	}

	static List<Object> stabilityRow(String path, String name, int depth, boolean motor, double eachMass,
			CoordinateIF cm, double cpx, double cna) {
		return AnalysisJson.list(path, name, depth, motor, eachMass, cm.getWeight(), cm.getX(), cpx, cna);
	}

	/** The drag and roll tables' Component column: "Total (Rocket)" for the rocket, else toString(). */
	static String shownName(RocketComponent c) {
		return c instanceof Rocket ? rocketTotalName : c.toString();
	}

	// ---------------------------------------------------------------------------------------------- sweeps

	/** A sweep's JSON and, for the export, a copy of its branch with bug 129's column. */
	record Sweep(Map<String, Object> json, CADataBranch fixedBranch) {
	}

	static double parameterValue(CAParameters parameters, CADomainDataType type) {
		if (type == CADomainDataType.MACH) {
			return parameters.getMach();
		} else if (type == CADomainDataType.AOA) {
			return parameters.getAOA();
		} else if (type == CADomainDataType.ROLL_RATE) {
			return parameters.getRollRate();
		}
		return parameters.getTheta();
	}

	static Sweep sweep(Input input, Rocket rocket, RecordingCalculator calculator, CAParameters parameters,
			SweepDefinition definition) {
		// OpenRocket bug 128: the sweep is made from the parameters as they are now, right before it runs.
		calculator.maps.clear();
		CAParameterSweep sweep = new CAParameterSweep(parameters, calculator, rocket);
		double before = parameterValue(parameters, definition.type());
		CADataBranch branch = sweep.sweep(definition.type(), definition.min(), definition.max(), definition.delta(),
				before);
		if (Double.compare(parameterValue(parameters, definition.type()), before) != 0) {
			throw new IllegalStateException("a sweep changed the parameters");
		}
		List<Double> domain = new ArrayList<>(branch.getView(definition.type()));
		int n = domain.size();
		if (n != branch.getLength() || calculator.maps.size() != n || n == 0) {
			throw new IllegalStateException(input.name() + " " + definition.name() + ": " + n + " domain values, "
					+ branch.getLength() + " points, " + calculator.maps.size() + " force analyses");
		}
		List<Double> known = domainValues.putIfAbsent(definition.name(), domain);
		if (known != null && !sameDoubles(known, domain)) {
			throw new IllegalStateException(input.name() + " " + definition.name() + ": other domain values");
		}

		Map<String, Object> json = AnalysisJson.object();
		json.put("name", definition.name());
		json.put("points", n);
		List<Object> columns = AnalysisJson.array();
		CADataBranch fixedBranch = new CADataBranch(branch.getName(), definition.type());
		Map<Column, List<Double>> fixedColumns = new LinkedHashMap<>();
		for (RocketComponent c : AnalysisEnvironment.components(rocket)) {
			for (CADataType type : types) {
				List<Double> values = branch.getClone(type, c);
				if (values == null) {
					continue;
				}
				double min = branch.getMinimum(type, c);
				double max = branch.getMaximum(type, c);
				if (type == CADataType.TOTAL_ROLL_COEFFICIENT) {
					double[] fixedMinMax = new double[2];
					values = bug129(branch, calculator.maps, rocket, c, values, fixedMinMax);
					min = fixedMinMax[0];
					max = fixedMinMax[1];
				}
				fixedColumns.put(new Column(type, c), values);
				if (!definition.allComponents() && !(c instanceof ComponentAssembly)) {
					continue;
				}
				List<Object> stored = AnalysisJson.array();
				for (int i : strided(n, c == rocket ? definition.rocketStride() : definition.stride())) {
					stored.add(values.get(i));
				}
				columns.add(AnalysisJson.list(AnalysisEnvironment.pathOf(c), c.getName(), typeIds.get(type), min, max,
						stored));
			}
		}
		json.put("columns", columns);

		for (int i = 0; i < n; i++) {
			fixedBranch.addPoint();
			fixedBranch.setDomainValue(definition.type(), domain.get(i));
			for (Map.Entry<Column, List<Double>> entry : fixedColumns.entrySet()) {
				fixedBranch.setValue(entry.getKey().type(), entry.getKey().component(), entry.getValue().get(i));
			}
		}
		return new Sweep(json, fixedBranch);
	}

	/** The indices of the points whose values are written: 0, stride, 2 stride, ..., and the last. */
	static List<Integer> strided(int n, int stride) {
		List<Integer> indices = new ArrayList<>();
		for (int i = 0; i < n; i += stride) {
			indices.add(i);
		}
		if (indices.get(indices.size() - 1) != n - 1) {
			indices.add(n - 1);
		}
		return indices;
	}

	static boolean sameDoubles(List<Double> a, List<Double> b) {
		if (a.size() != b.size()) {
			return false;
		}
		for (int i = 0; i < a.size(); i++) {
			if (Double.compare(a.get(i), b.get(i)) != 0) {
				return false;
			}
		}
		return true;
	}

	/**
	 * OpenRocket bug 129: the total roll coefficient column of {@code component} with the roll forcing less the roll
	 * damping coefficient, and in {@code minMax} its minimum and maximum over every value the sweep writes to it
	 * (CAParameterSweep.addComponentData() for a fin set or an assembly, then addRollData() for the rocket), with
	 * CADataBranch.updateMinMaxValues()' rule. Java's own column, minimum and maximum are first checked to be the
	 * sums the same replay gives.
	 */
	static List<Double> bug129(CADataBranch branch, List<Map<RocketComponent, AerodynamicForces>> maps, Rocket rocket,
			RocketComponent component, List<Double> total, double[] minMax) {
		List<Double> forcing = branch.getClone(CADataType.ROLL_FORCING_COEFFICIENT, component);
		List<Double> damping = branch.getClone(CADataType.ROLL_DAMPING_COEFFICIENT, component);
		double[] javaMinMax = replayTotalWrites(maps, rocket, component, 1, total);
		if (Double.compare(javaMinMax[0], branch.getMinimum(CADataType.TOTAL_ROLL_COEFFICIENT, component)) != 0
				|| Double.compare(javaMinMax[1],
						branch.getMaximum(CADataType.TOTAL_ROLL_COEFFICIENT, component)) != 0) {
			throw new IllegalStateException("the replay of the total roll coefficient's writes is not Java's for "
					+ component.getName());
		}
		List<Double> fixed = new ArrayList<>();
		for (int i = 0; i < total.size(); i++) {
			if (Double.compare(total.get(i), forcing.get(i) + damping.get(i)) != 0) {
				throw new IllegalStateException("Java's total roll coefficient is not forcing + damping");
			}
			fixed.add(forcing.get(i) - damping.get(i));
		}
		double[] fixedMinMax = replayTotalWrites(maps, rocket, component, -1, fixed);
		minMax[0] = fixedMinMax[0];
		minMax[1] = fixedMinMax[1];
		return fixed;
	}

	/**
	 * The minimum and maximum of the writes of the total roll coefficient of {@code component}, forcing + sign *
	 * damping, over the force analyses {@code maps} of a sweep; the last write of every point is checked against
	 * {@code expected}.
	 */
	static double[] replayTotalWrites(List<Map<RocketComponent, AerodynamicForces>> maps, Rocket rocket,
			RocketComponent component, int sign, List<Double> expected) {
		double[] minMax = { Double.NaN, Double.NaN };
		for (int i = 0; i < maps.size(); i++) {
			double last = Double.NaN;
			boolean written = false;
			for (Map.Entry<RocketComponent, AerodynamicForces> entry : maps.get(i).entrySet()) {
				RocketComponent c = entry.getKey();
				if (c == component && (c instanceof FinSet || c instanceof ComponentAssembly)) {
					AerodynamicForces f = entry.getValue();
					last = f.getCrollForce() + sign * f.getCrollDamp();
					written = true;
					update(minMax, last);
				}
			}
			if (component == rocket) {
				double totalRollForce = 0;
				double totalRollDamping = 0;
				for (Map.Entry<RocketComponent, AerodynamicForces> entry : maps.get(i).entrySet()) {
					if (entry.getKey() instanceof FinSet) {
						totalRollForce += entry.getValue().getCrollForce();
						totalRollDamping += entry.getValue().getCrollDamp();
					}
				}
				last = totalRollForce + sign * totalRollDamping;
				written = true;
				update(minMax, last);
			}
			if (!written || Double.compare(last, expected.get(i)) != 0) {
				throw new IllegalStateException("the replay of the total roll coefficient's writes differs at point "
						+ i + " for " + component.getName());
			}
		}
		return minMax;
	}

	/** CADataBranch.updateMinMaxValues(). */
	static void update(double[] minMax, double value) {
		if (Double.isNaN(minMax[0]) || (value < minMax[0])) {
			minMax[0] = value;
		}
		if (Double.isNaN(minMax[1]) || (value > minMax[1])) {
			minMax[1] = value;
		}
	}

	// ---------------------------------------------------------------------------------------------- the export

	/**
	 * CSVExport.exportCSV() of {@code branch} (the sweep CSV_SWEEP with bug 129's column): the rocket's ten data
	 * types in their default units, ',' as the separator, CSV_DECIMALS decimals in exponential notation, both kinds of
	 * comments and '#'. Every number written must format alike anywhere within the tables' tolerance of it
	 * (checkFormatting()), so that QtRocket's export of a value it computes within that tolerance is the same text.
	 */
	static String csv(Rocket rocket, CAParameters parameters, CADataBranch branch, CADomainDataType domain)
			throws Exception {
		CADataType[] fields = types.toArray(new CADataType[0]);
		Map<CADataType, List<RocketComponent>> components = new HashMap<>();
		Unit[] units = new Unit[fields.length];
		List<String> problems = new ArrayList<>();
		for (int i = 0; i < fields.length; i++) {
			components.put(fields[i], List.of(rocket));
			units[i] = fields[i].getUnitGroup().getDefaultUnit();
			List<Double> values = branch.getClone(fields[i], rocket);
			for (double value : values) {
				checkFormatting(problems, typeIds.get(fields[i]), units[i].toUnit(value));
			}
		}
		if (!problems.isEmpty()) {
			throw new IllegalStateException("the export's text depends on the last digits of " + problems);
		}
		ByteArrayOutputStream out = new ByteArrayOutputStream();
		CSVExport.exportCSV(out, parameters, branch, domain, fields, components, units, ",", CSV_DECIMALS, true, true,
				true, "#");
		return out.toString(StandardCharsets.UTF_8);
	}

	/**
	 * Adds {@code value} of {@code field} to {@code problems} when the export would write it differently somewhere
	 * within a relative 1e-9 or an absolute 1e-15 of it (a tie at the last decimal, a value at the threshold
	 * TextUtil.doubleToString() writes as 0): QtRocket's value may lie anywhere there.
	 */
	static void checkFormatting(List<String> problems, String field, double value) {
		if (Double.isNaN(value)) {
			return;
		}
		String text = TextUtil.doubleToString(value, CSV_DECIMALS, true);
		double[] neighbours = { value * (1 + 1e-9), value * (1 - 1e-9), value + 1e-15, value - 1e-15 };
		for (double neighbour : neighbours) {
			if (!text.equals(TextUtil.doubleToString(neighbour, CSV_DECIMALS, true))) {
				problems.add(field + " " + value + " (" + text + ")");
				return;
			}
		}
	}

	// ---------------------------------------------------------------------------------------------- the manifest

	static Map<String, Object> manifest(String commit, String version, boolean dirty, List<Object> inputs) {
		Map<String, Object> root = AnalysisJson.object();
		root.put("schema", "component-analysis-manifest");
		root.put("schemaVersion", SCHEMA_VERSION);
		root.put("generator", "tools/openrocket-analysis/generate.sh component-analysis (ComponentAnalysisGoldens)");
		Map<String, Object> openrocket = AnalysisJson.object();
		openrocket.put("commit", commit);
		openrocket.put("version", version);
		openrocket.put("dirty", dirty);
		openrocket.put("javaVersion", System.getProperty("java.version"));
		root.put("openrocket", openrocket);

		Map<String, Object> conditions = AnalysisJson.object();
		conditions.put("worst", conditions(0.0, 0.0, DIALOG_MACH, 0.0));
		conditions.put("fixed", conditions(FIXED_THETA, FIXED_AOA, FIXED_MACH, FIXED_ROLL_RATE));
		conditions.put("supersonic", conditions(SUPERSONIC_THETA, SUPERSONIC_AOA, SUPERSONIC_MACH,
				SUPERSONIC_ROLL_RATE));
		root.put("conditions", conditions);

		List<Object> sweepList = AnalysisJson.array();
		for (SweepDefinition definition : sweeps) {
			Map<String, Object> o = AnalysisJson.object();
			o.put("name", definition.name());
			o.put("domain", definition.typeId());
			o.put("min", definition.min());
			o.put("max", definition.max());
			o.put("delta", definition.delta());
			o.put("stride", definition.stride());
			o.put("rocketStride", definition.rocketStride());
			o.put("components", definition.allComponents() ? "all" : "assemblies");
			o.put("values", new ArrayList<Object>(domainValues.get(definition.name())));
			sweepList.add(o);
		}
		root.put("sweeps", sweepList);

		Map<String, Object> csv = AnalysisJson.object();
		csv.put("sweep", CSV_SWEEP);
		List<Object> fields = AnalysisJson.array();
		for (CADataType type : types) {
			fields.add(typeIds.get(type));
		}
		csv.put("fields", fields);
		csv.put("components", "rocket");
		csv.put("units", "default");
		csv.put("fieldSeparator", ",");
		csv.put("decimalPlaces", CSV_DECIMALS);
		csv.put("exponentialNotation", true);
		csv.put("commentStarter", "#");
		csv.put("analysisComments", true);
		csv.put("fieldDescriptions", true);
		root.put("csv", csv);

		List<Object> toolFixes = AnalysisJson.array();
		toolFixes.add(toolFix(128, "every sweep is made right before it runs, from the parameters as they are then "
				+ "(OpenRocket's dialog makes its sweep when it opens, from the parameters as they are then, sets the "
				+ "swept parameter of its copy to the dialog's value of the end of each sweep, and shares the "
				+ "parameters' listeners)"));
		toolFixes.add(toolFix(129, "the total roll coefficient of every sweep column is the roll forcing less the roll "
				+ "damping coefficient (OpenRocket's sweep adds them), with its minimum and maximum over the values "
				+ "written, and the export is written with it"));
		root.put("toolFixes", toolFixes);
		root.put("inputs", inputs);
		return root;
	}

	static Map<String, Object> conditions(double theta, double aoa, double mach, double rollRate) {
		Map<String, Object> o = AnalysisJson.object();
		o.put("theta", theta);
		o.put("aoa", aoa);
		o.put("mach", mach);
		o.put("rollRate", rollRate);
		return o;
	}

	static Map<String, Object> toolFix(int bug, String what) {
		Map<String, Object> o = AnalysisJson.object();
		o.put("bug", bug);
		o.put("what", what);
		return o;
	}

	/** A BarrowmanCalculator that keeps every force analysis it gives, in order (bug 129's replay). */
	static final class RecordingCalculator implements AerodynamicCalculator {
		final AerodynamicCalculator calculator;
		final List<Map<RocketComponent, AerodynamicForces>> maps = new ArrayList<>();

		RecordingCalculator(AerodynamicCalculator calculator) {
			this.calculator = calculator;
		}

		@Override
		public double getStallAngle() {
			return calculator.getStallAngle();
		}

		@Override
		public CoordinateIF getCP(FlightConfiguration configuration, FlightConditions conditions,
				WarningSet warnings) {
			return calculator.getCP(configuration, conditions, warnings);
		}

		@Override
		public AerodynamicForces getAerodynamicForces(FlightConfiguration configuration, FlightConditions conditions,
				WarningSet warnings) {
			return calculator.getAerodynamicForces(configuration, conditions, warnings);
		}

		@Override
		public Map<RocketComponent, AerodynamicForces> getForceAnalysis(FlightConfiguration configuration,
				FlightConditions conditions, WarningSet warnings) {
			Map<RocketComponent, AerodynamicForces> map = calculator.getForceAnalysis(configuration, conditions,
					warnings);
			maps.add(map);
			return map;
		}

		@Override
		public CoordinateIF getWorstCP(FlightConfiguration configuration, FlightConditions conditions,
				WarningSet warnings) {
			return calculator.getWorstCP(configuration, conditions, warnings);
		}

		@Override
		public AerodynamicCalculator newInstance() {
			return new RecordingCalculator(calculator.newInstance());
		}

		@Override
		public void checkGeometry(FlightConfiguration configuration, RocketComponent component, WarningSet warnings) {
			calculator.checkGeometry(configuration, component, warnings);
		}

		@Override
		public ModID getModID() {
			return calculator.getModID();
		}
	}
}
