package analysis;

import java.nio.file.Path;
import probe.DeterministicUuids;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.optimization.general.FunctionOptimizer;
import info.openrocket.core.optimization.general.OptimizationController;
import info.openrocket.core.optimization.general.Point;
import info.openrocket.core.optimization.general.multidim.MultidirectionalSearchOptimizer;
import info.openrocket.core.optimization.general.onedim.GoldenSectionSearchOptimizer;
import info.openrocket.core.optimization.rocketoptimization.OptimizableParameter;
import info.openrocket.core.optimization.rocketoptimization.OptimizationGoal;
import info.openrocket.core.optimization.rocketoptimization.RocketOptimizationFunction;
import info.openrocket.core.optimization.rocketoptimization.SimulationDomain;
import info.openrocket.core.optimization.rocketoptimization.SimulationModifier;
import info.openrocket.core.optimization.rocketoptimization.domains.IdentitySimulationDomain;
import info.openrocket.core.optimization.rocketoptimization.goals.MaximizationGoal;
import info.openrocket.core.optimization.rocketoptimization.goals.MinimizationGoal;
import info.openrocket.core.optimization.rocketoptimization.goals.ValueSeekGoal;
import info.openrocket.core.optimization.rocketoptimization.parameters.StabilityParameter;
import info.openrocket.core.optimization.services.OptimizationServiceHelper;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.unit.UnitGroup;

/**
 * The near-tie check of a scenario's optimization (tools/openrocket-gui-reference/near-ties/check.sh, see the tool's
 * README.md, "Determinism"): the check of tools/openrocket-analysis' optimizer family (OptimizerGoldens: the lazy
 * evaluation list, the replay of the optimizer's decisions with their margins, the stability domain's margins) on a
 * stability case of a GUI reference scenario of version 6 (analysis-tools: over the design-view-3d reference's save),
 * with the ranges typed into the Rocket optimization dialog's table (cm) instead of the modifiers' default ranges and
 * the dialog's Mach number. It runs OpenRocket's optimizer as the dialog sets it up (on OpenRocketDocument.copy(), the
 * multidirectional search or the golden section search, the dialog's step size limit) but evaluates lazily, the
 * points the search waits for only, so that its count of evaluations is the one QtRocket's lazy evaluation gives
 * (OpenRocket's own count depends on its threads' timing and is no record's). It prints the steps, the optimum, the
 * smallest margin of a decision against the family's limit and the smallest margin to a stability limit, and ends
 * with "NO NEAR TIE" or "NEAR TIE". Written by Milestone 7's run 5 (part V2), committed by its fixer.
 * usage: ScenarioCase REPO WORK DESIGN SIMULATION GOAL SEEK MINCAL MAXCAL (component:modifier:mincm:maxcm)...
 * (SIMULATION: the index of the simulation the dialog's box shows; GOAL: seek, maximize or minimize; SEEK: the sought
 * stability in calibers; MINCAL, MAXCAL: the stability limits in calibers, NaN for none; then per modifier, in the
 * table's order, the component's name, the modifier's name and the range typed in cm.)
 */
public final class ScenarioCase {
	public static void main(String[] args) throws Exception {
		DeterministicUuids.install();
		Path repo = Path.of(args[0]);
		AnalysisEnvironment.bootstrap(repo, Path.of(args[1]));
		OptimizerGoldens.useDialogMach();
		DeterministicUuids.reseed("scenario");
		OpenRocketDocument document = new GeneralRocketLoader(Path.of(args[2]).toFile()).load();
		AnalysisEnvironment.settle(document.getRocket());
		OpenRocketDocument copy = document.copy();
		Simulation simulation = copy.getSimulations().get(Integer.parseInt(args[3]));
		String goalName = args[4];
		double seek = Double.parseDouble(args[5]);
		double minCal = Double.parseDouble(args[6]);
		double maxCal = Double.parseDouble(args[7]);
		List<SimulationModifier> all = new ArrayList<>(OptimizationServiceHelper.getSimulationModifiers(copy));
		List<SimulationModifier> chosen = new ArrayList<>();
		for (int i = 8; i < args.length; i++) {
			String[] p = args[i].split(":");
			SimulationModifier found = null;
			for (SimulationModifier m : all) {
				if (((RocketComponent) m.getRelatedObject()).getName().equals(p[0]) && m.getName().equals(p[1])) {
					found = m;
				}
			}
			if (found == null) {
				throw new IllegalArgumentException("no modifier " + args[i]);
			}
			double min = UnitGroup.UNITS_LENGTH.getDefaultUnit().fromUnit(Double.parseDouble(p[2]));
			double max = UnitGroup.UNITS_LENGTH.getDefaultUnit().fromUnit(Double.parseDouble(p[3]));
			found.setMinValue(min);
			found.setMaxValue(max);
			found.initialize(simulation);
			System.err.println("modifier " + args[i] + " current " + found.getCurrentSIValue(simulation) + " scaled "
					+ found.getCurrentScaledValue(simulation) + " range " + found.getMinValue() + ".."
					+ found.getMaxValue());
			chosen.add(found);
		}
		SimulationModifier[] modifiers = chosen.toArray(new SimulationModifier[0]);
		double[] initial = new double[modifiers.length];
		for (int i = 0; i < modifiers.length; i++) {
			initial[i] = modifiers[i].getCurrentScaledValue(simulation);
		}
		OptimizableParameter parameter = new StabilityParameter(false);
		System.err.println("stability now " + parameter.computeValue(simulation) + " cal; parameter "
				+ parameter.getName());
		OptimizationGoal goal = switch (goalName) {
			case "maximize" -> new MaximizationGoal();
			case "minimize" -> new MinimizationGoal();
			default -> new ValueSeekGoal(seek);
		};
		OptimizerGoldens.Limits limits = new OptimizerGoldens.Limits(minCal, false, maxCal, false);
		boolean anyLimit = !Double.isNaN(minCal) || !Double.isNaN(maxCal);
		OptimizerGoldens.MarginRecordingDomain recordingDomain = anyLimit
				? new OptimizerGoldens.MarginRecordingDomain(limits) : null;
		SimulationDomain domain = recordingDomain == null ? new IdentitySimulationDomain() : recordingDomain;
		RocketOptimizationFunction function = new RocketOptimizationFunction(simulation, parameter, goal, domain,
				modifiers);
		Map<List<Long>, Double> domainMargins = Collections.synchronizedMap(new HashMap<>());
		Map<List<Long>, Double> parameterValues = Collections.synchronizedMap(new HashMap<>());
		function.addRocketOptimizationListener((point, state, domainReference, parameterValue, goalValue) -> {
			if (recordingDomain != null) {
				domainMargins.putIfAbsent(OptimizerGoldens.bits(point.asArray()), recordingDomain.lastMargin());
			}
			parameterValues.putIfAbsent(OptimizerGoldens.bits(point.asArray()),
					parameterValue == null ? Double.NaN : parameterValue.getValue());
		});
		OptimizerGoldens.LazyRecordingCache cache = new OptimizerGoldens.LazyRecordingCache();
		cache.setFunction(function);
		FunctionOptimizer optimizer = modifiers.length == 1 ? new GoldenSectionSearchOptimizer(cache)
				: new MultidirectionalSearchOptimizer(cache);
		List<double[][]> steps = new ArrayList<>();
		List<double[]> stepValues = new ArrayList<>();
		OptimizationController controller = (oldPoint, oldValue, newPoint, newValue, stepSize) -> {
			steps.add(new double[][] { oldPoint.asArray(), newPoint.asArray() });
			stepValues.add(new double[] { oldValue, newValue, stepSize });
			return !(stepSize < OptimizerGoldens.STEP_SIZE_LIMIT);
		};
		optimizer.optimize(new Point(initial), controller);
		cache.shutDown();
		List<Point> lazy = cache.lazy();
		Map<Point, Double> values = new HashMap<>();
		for (Point point : lazy) {
			values.put(point, cache.getValue(point));
		}
		double scale = goalName.equals("seek") ? Math.abs(seek) : 0.0;
		OptimizerGoldens.Replay replay = modifiers.length == 1
				? OptimizerGoldens.replayGoldenSection(values, steps, scale)
				: OptimizerGoldens.replayMultidirectional(values, new Point(initial), steps, scale);
		for (int i = 0; i < steps.size(); i++) {
			System.err.println("step " + (i + 1) + " " + new Point(steps.get(i)[1]) + " value " + stepValues.get(i)[1]
					+ " size " + stepValues.get(i)[2]);
		}
		Point optimum = new Point(steps.get(steps.size() - 1)[1]);
		System.err.println("steps=" + steps.size() + " lazy=" + lazy.size() + " optimum " + optimum + " stability "
				+ parameterValues.get(OptimizerGoldens.bits(optimum.asArray())));
		for (int i = 0; i < modifiers.length; i++) {
			double si = modifiers[i].getMinValue()
					+ optimum.get(i) * (modifiers[i].getMaxValue() - modifiers[i].getMinValue());
			System.err.println("  optimum " + modifiers[i].getName() + " = " + si + " m");
		}
		System.err.println("smallest decision margin " + replay.margin + " at step " + replay.marginStep + " ("
				+ replay.marginValues + "); limit " + OptimizerGoldens.STABILITY_MARGIN);
		if (recordingDomain != null) {
			double domainMargin = Double.POSITIVE_INFINITY;
			for (Point point : lazy) {
				domainMargin = Math.min(domainMargin, domainMargins.get(OptimizerGoldens.bits(point.asArray())));
			}
			System.err.println("smallest domain margin " + domainMargin);
		}
		System.err.println(replay.margin >= OptimizerGoldens.STABILITY_MARGIN ? "NO NEAR TIE" : "NEAR TIE");
	}
}
