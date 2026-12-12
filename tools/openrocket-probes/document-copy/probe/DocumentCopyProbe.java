package probe;

import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.IdentityHashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;

import com.google.inject.Guice;
import com.google.inject.Injector;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.document.events.SimulationChangeEvent;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.rocketcomponent.FlightConfigurationId;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.simulation.customexpression.CustomExpression;
import info.openrocket.core.simulation.extension.SimulationExtension;
import info.openrocket.core.simulation.extension.example.AirStart;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.TestRockets;

/**
 * Milestone 7 run 2, part O3: what OpenRocket's OpenRocketDocument.copy() (the optimization dialog's working copy)
 * makes of a document and what it does to the document it copies, on OpenRocket's core with ServicesForTesting:
 * the state of the copy (its undo history, saved flag, simulations and flight configurations, as the tier 9
 * DocumentProbe prints a document's state), what it carries over (the rocket with its ids, the selected
 * configuration, the simulations as duplicateSimulation() makes them) and what it does not (the file, the custom
 * expressions, the document preferences, the photo settings), the events that the document and the copy hear
 * when the copy is made, when a simulation of the copy changes and when either rocket changes (OpenRocket bug
 * 162: the copy's simulations keep the copied document as their change listener), and a copy of a copy.
 * tests/core/document/OpenRocketDocumentTests.cpp pins what it prints by hand (expected.txt; see ../README.md).
 */
public class DocumentCopyProbe {
	/** What the listeners of one document heard, as the tests' DocumentRecorder writes it. */
	static final class Recorder {
		final List<String> log = new ArrayList<>();

		Recorder(OpenRocketDocument document) {
			document.addUndoRedoListener(() -> log.add("U"));
			document.addDocumentChangeListener(e -> log.add((e instanceof SimulationChangeEvent ? "S(" : "D(")
					+ e.getSource().getClass().getSimpleName() + ")"));
		}

		String take() {
			String text = String.join(" ", log);
			log.clear();
			return "[" + text + "]";
		}
	}

	/** The documents of the probe by name, for what a simulation's document field holds. */
	static final Map<OpenRocketDocument, String> names = new IdentityHashMap<>();

	static String nameOf(Object document) {
		String name = names.get(document);
		return name != null ? name : (document == null ? "null" : "unnamed");
	}

	static Object field(Object object, String name) throws Exception {
		Field f = object.getClass().getDeclaredField(name);
		f.setAccessible(true);
		return f.get(object);
	}

	/** DocumentProbe's state(), with " configs=<n>" as DocumentProbe3 prints it. */
	static String state(OpenRocketDocument d) throws Exception {
		return "pos=" + field(d, "undoPosition") + " hist=" + ((List<?>) field(d, "undoHistory")).size() + " desc="
				+ field(d, "undoDescription") + " next=" + field(d, "nextDescription") + " stored="
				+ field(d, "storedDescription") + " undoAvail=" + d.isUndoAvailable() + " undoDesc="
				+ d.getUndoDescription() + " redoAvail=" + d.isRedoAvailable() + " redoDesc=" + d.getRedoDescription()
				+ " saved=" + d.isSaved() + " sims=" + d.getSimulations().size() + " configs="
				+ d.getRocket().getConfigurationCount();
	}

	static Simulation sim(OpenRocketDocument d, String name, FlightConfigurationId id) {
		Simulation s = new Simulation(d, d.getRocket());
		s.getOptions().setISAAtmosphere(true);
		s.getOptions().setTimeStep(0.05);
		s.getOptions().setRandomSeed(0);
		s.setFlightConfigurationId(id);
		s.setName(name);
		return s;
	}

	static NoseCone nose(Rocket r) {
		return (NoseCone) r.getChild(0).getChild(0);
	}

	/** The ids of both trees, in order: "same" when they are equal, else both lists. */
	static String ids(Rocket a, Rocket b) {
		List<String> first = new ArrayList<>();
		List<String> second = new ArrayList<>();
		for (Iterator<RocketComponent> i = a.iterator(true); i.hasNext();) {
			first.add(i.next().getID().toString());
		}
		for (Iterator<RocketComponent> i = b.iterator(true); i.hasNext();) {
			second.add(i.next().getID().toString());
		}
		return first.equals(second) ? "same(" + first.size() + ")" : first + " vs " + second;
	}

	/** The simulations of {@code copy}, each against the one at its index in {@code source}, the document copied. */
	static String simulations(OpenRocketDocument copy, OpenRocketDocument source) throws Exception {
		StringBuilder text = new StringBuilder();
		for (int i = 0; i < copy.getSimulations().size(); i++) {
			Simulation s = copy.getSimulations().get(i);
			Simulation original = i < source.getSimulations().size() ? source.getSimulations().get(i) : null;
			String extensions = "";
			for (int e = 0; e < s.getSimulationExtensions().size(); e++) {
				SimulationExtension extension = s.getSimulationExtensions().get(e);
				extensions += " ext" + e + "=" + extension.getId() + "/"
						+ (original != null && extension == original.getSimulationExtensions().get(e) ? "shared" : "clone");
			}
			text.append("  ").append(s.getName()).append(" status=").append(s.getStatus().name()).append(" config=")
					.append(s.getFlightConfigurationId().toShortKey()).append(" sameConfig=")
					.append(original != null && s.getFlightConfigurationId().equals(original.getFlightConfigurationId()))
					.append(" document=").append(nameOf(field(s, "document")))
					.append(" rocketIsCopys=").append(s.getRocket() == copy.getRocket()).append(" rod=")
					.append(s.getOptions().getLaunchRodLength()).append(" data=").append(s.getSimulatedData() != null)
					.append(extensions).append('\n');
		}
		return text.toString();
	}

	public static void main(String[] args) throws Exception {
		Injector injector = Guice.createInjector(Modules.override(new ServicesForTesting()).with(new PluginModule()));
		Application.setInjector(injector);

		System.out.println("== a document of the Estes Alpha III with three simulations, saved");
		OpenRocketDocument base = OpenRocketDocumentFactory.createDocumentFromRocket(TestRockets.makeEstesAlphaIII());
		names.put(base, "base");
		Rocket rocket = base.getRocket();
		rocket.setSelectedConfiguration(TestRockets.TEST_FCID_1);
		Simulation a = sim(base, "A", TestRockets.TEST_FCID_0);
		a.getOptions().setLaunchRodLength(2.5);
		Simulation b = sim(base, "B", TestRockets.TEST_FCID_1);
		AirStart airStart = new AirStart();
		airStart.setLaunchAltitude(100);
		b.getSimulationExtensions().add(airStart);
		Simulation c = sim(base, "C", TestRockets.TEST_FCID_2);
		base.addSimulation(a);
		base.addSimulation(b);
		base.addSimulation(c);
		a.simulate();
		base.addCustomExpression(new CustomExpression(base, "Doubled", "DBL", "m", "2*h"));
		base.getDocumentPreferences().putString("probe.key", "probe value");
		Map<String, String> photo = new HashMap<>();
		photo.put("probe.photo", "1");
		base.setPhotoSettings(photo);
		base.clearUndo();
		base.setSaved(true);
		System.out.println("base: " + state(base));
		System.out.println("base statuses: A=" + a.getStatus().name() + " B=" + b.getStatus().name() + " C="
				+ c.getStatus().name());
		Recorder baseEvents = new Recorder(base);

		System.out.println("== copy()");
		OpenRocketDocument copy = base.copy();
		names.put(copy, "copy");
		System.out.println("base events: " + baseEvents.take());
		System.out.println("base: " + state(base));
		System.out.println("copy: " + state(copy));
		System.out.println("copy: file=" + copy.getFile() + " expressions=" + copy.getCustomExpressions().size()
				+ " docpref=" + copy.getDocumentPreferences().getString("probe.key", "none") + " photo="
				+ copy.getPhotoSettings().size() + " decals=" + copy.getDecalList().size());
		System.out.println("copy rocket: sameObject=" + (copy.getRocket() == rocket) + " documentIsCopy="
				+ (copy.getRocket().getDocument() == copy) + " ids=" + ids(rocket, copy.getRocket()) + " name="
				+ copy.getRocket().getName() + " selected="
				+ copy.getRocket().getSelectedConfiguration().getFlightConfigurationID().toShortKey()
				+ " configIdsEqual=" + rocket.getIds().equals(copy.getRocket().getIds()));
		System.out.print(simulations(copy, base));
		Recorder copyEvents = new Recorder(copy);

		System.out.println("== a change of the copy's simulation A");
		Simulation copyA = copy.getSimulations().get(0);
		copyA.setName("A2");
		System.out.println("setName: base events=" + baseEvents.take() + " copy events=" + copyEvents.take()
				+ " base saved=" + base.isSaved() + " copy saved=" + copy.isSaved());
		copyA.getOptions().setLaunchRodLength(1.0);
		System.out.println("setLaunchRodLength: base events=" + baseEvents.take() + " copy events="
				+ copyEvents.take() + " base rod=" + a.getOptions().getLaunchRodLength());
		copyA.simulate();
		System.out.println("simulate: base events=" + baseEvents.take() + " copy events=" + copyEvents.take()
				+ " copy A=" + copyA.getStatus().name() + " base A=" + a.getStatus().name());
		System.out.println("base: " + state(base));
		System.out.println("copy: " + state(copy));

		System.out.println("== an edit of either rocket");
		nose(copy.getRocket()).setLength(0.12);
		System.out.println("copy nose: base events=" + baseEvents.take() + " copy events=" + copyEvents.take()
				+ " base length=" + nose(rocket).getLength() + " copy A=" + copyA.getStatus().name() + " base A="
				+ a.getStatus().name());
		nose(rocket).setLength(0.08);
		System.out.println("base nose: base events=" + baseEvents.take() + " copy events=" + copyEvents.take()
				+ " copy length=" + nose(copy.getRocket()).getLength());

		System.out.println("== a copy of the copy");
		OpenRocketDocument copy2 = copy.copy();
		names.put(copy2, "copy2");
		System.out.println("base events: " + baseEvents.take() + " copy events: " + copyEvents.take());
		System.out.println("copy2: " + state(copy2));
		System.out.print(simulations(copy2, copy));

		System.out.println("== a copy of a document without simulations");
		OpenRocketDocument empty = OpenRocketDocumentFactory.createDocumentFromRocket(TestRockets.makeEstesAlphaIII());
		System.out.println("empty copy: " + state(empty.copy()));
	}
}
