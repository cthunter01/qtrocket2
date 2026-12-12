package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.optimization.rocketoptimization.OptimizableParameter;
import info.openrocket.core.optimization.rocketoptimization.SimulationModifier;
import info.openrocket.core.optimization.services.OptimizationServiceHelper;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;

import java.io.File;
import java.util.ArrayList;
import java.util.Collection;
import java.util.List;

/**
 * OpenRocket's optimization services (core optimization/services: DefaultSimulationModifierService and
 * DefaultOptimizableParameterService, through OptimizationServiceHelper as GeneralOptimizationDialog asks them) for
 * QtRocket's gui-pins family optimizer (Milestone 7, run 2, part O4): the simulation modifiers of each example design
 * and the optimizable parameters. Headless: no widget is made.
 * <p>
 * Each example of data/examples, in name order, is loaded and settled as QtRocket's goldens load it
 * (OptimizerEnvironment); the modifiers are those of its copy (OpenRocketDocument.copy(), settled), as the dialog asks
 * the services for them. For each modifier, in the services' order: its component (the child indices from the rocket,
 * its name and Java class), the translation keys the service asked for its name and description (the recording
 * translator), its texts and unit group, its minimum and maximum, the current value the service's own simulation gives
 * (new Simulation(copy, its rocket): the value the default range of setDefaultMinMax() is made from, "rangeBase") and the
 * current value in the copy's first simulation ("current", what the dialog shows for the simulation it selects first).
 * Then the parameters of the services, in their order, with the keys asked for their names, and the default length
 * unit their names show.
 * <p>
 * Output: one record per line, its kind, a tab and a JSON object (SwingFacts.Json: every double as Java 17's
 * Double.toString()).
 * <ul>
 * <li>DESIGN {"file", "simulations", "modifiers": count}</li>
 * <li>MOD {"path": [child indices], "component", "class", "key", "descriptionKey", "name", "description", "unitGroup",
 * "min", "max", "rangeBase", "half" and "twice" (rangeBase / 2 and rangeBase * 2, setDefaultMinMax()'s ends), "current"
 * (none without a simulation)}</li>
 * <li>PARAM {"class", "name", "keys": [the keys asked for by getName()], "unitGroup"}</li>
 * </ul>
 * usage: OptimizerModifiersProbe REPOSITORY COMPONENTS
 */
public final class OptimizerModifiersProbe {

	private OptimizerModifiersProbe() {
	}

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			OptimizerEnvironment.utf8Output();
			File repo = new File(args[0]);
			OptimizerEnvironment.bootstrap(new File(args[1]));
			OpenRocketDocument first = null;
			for (File example : OptimizerEnvironment.examples(repo)) {
				OpenRocketDocument document = design(example);
				if (first == null) {
					first = document;
				}
			}
			parameters(first);
		} catch (Throwable e) {
			e.printStackTrace();
			status = 1;
		}
		System.out.flush();
		System.exit(status);
	}

	/** The modifiers of @p example's copy; returns the loaded design. */
	static OpenRocketDocument design(File example) throws Exception {
		OpenRocketDocument document = OptimizerEnvironment.loadSettled(example);
		OpenRocketDocument copy = document.copy();
		OptimizerEnvironment.settle(copy.getRocket());
		int mark = RecordingTranslator.INSTANCE.mark();
		List<SimulationModifier> modifiers = new ArrayList<>(OptimizationServiceHelper.getSimulationModifiers(copy));
		List<String> keys = new ArrayList<>();
		for (String key : OptimizerEnvironment.keysAskedSince(mark)) {
			if (key.startsWith("optimization.modifier.")) {
				keys.add(key);
			}
		}
		if (keys.size() != 2 * modifiers.size()) {
			throw new IllegalStateException(example.getName() + ": " + keys.size() + " keys asked for "
					+ modifiers.size() + " modifiers: " + keys);
		}
		Simulation rangeSimulation = new Simulation(copy, copy.getRocket());
		Simulation firstSimulation = copy.getSimulations().isEmpty() ? null : copy.getSimulations().get(0);
		OptimizerEnvironment.line("DESIGN", new SwingFacts.Json().put("file", example.getName())
				.put("simulations", copy.getSimulations().size()).put("modifiers", modifiers.size()));
		for (int i = 0; i < modifiers.size(); i++) {
			SimulationModifier m = modifiers.get(i);
			String key = keys.get(2 * i);
			String descriptionKey = keys.get(2 * i + 1);
			if (!descriptionKey.equals(key + ".desc") || !m.getName().equals(SwingFacts.message(key))
					|| !m.getDescription().equals(SwingFacts.message(descriptionKey))) {
				throw new IllegalStateException(example.getName() + ": the keys " + key + ", " + descriptionKey
						+ " are not those of " + m.getName() + " (" + m.getDescription() + ")");
			}
			RocketComponent c = (RocketComponent) m.getRelatedObject();
			SwingFacts.Json json = new SwingFacts.Json().putInts("path", OptimizerEnvironment.treePath(c))
					.put("component", c.getName()).put("class", c.getClass().getSimpleName()).put("key", key)
					.put("descriptionKey", descriptionKey).put("name", m.getName())
					.put("description", m.getDescription())
					.put("unitGroup", OptimizerEnvironment.unitGroupName(m.getUnitGroup()))
					.put("min", m.getMinValue()).put("max", m.getMaxValue());
			// The default range's ends as setDefaultMinMax() computes them (the generator applies QtRocket's fix of
			// OpenRocket bug 167 with them).
			double rangeBase = m.getCurrentSIValue(rangeSimulation);
			json.put("rangeBase", rangeBase).put("half", rangeBase / 2.0).put("twice", rangeBase * 2.0);
			if (firstSimulation != null) {
				json.put("current", m.getCurrentSIValue(firstSimulation));
			}
			OptimizerEnvironment.line("MOD", json);
		}
		return document;
	}

	/** The parameters of the services for @p document. */
	static void parameters(OpenRocketDocument document) throws Exception {
		Collection<OptimizableParameter> parameters = OptimizationServiceHelper.getOptimizableParameters(document);
		for (OptimizableParameter p : parameters) {
			int mark = RecordingTranslator.INSTANCE.mark();
			String name = p.getName();
			OptimizerEnvironment.line("PARAM", new SwingFacts.Json().put("class", p.getClass().getSimpleName())
					.put("name", name).putStrings("keys", OptimizerEnvironment.keysAskedSince(mark))
					.put("unitGroup", OptimizerEnvironment.unitGroupName(p.getUnitGroup())));
		}
		OptimizerEnvironment.line("UNITS", new SwingFacts.Json().put("length",
				info.openrocket.core.unit.UnitGroup.UNITS_LENGTH.getDefaultUnit().getUnit()).put("preferences",
						Application.getPreferences().getClass().getSimpleName()));
	}
}
