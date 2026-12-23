package info.qtrocket.guireference;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.lang.reflect.InvocationTargetException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.EnumSet;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.prefs.Preferences;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

import javax.swing.Action;
import javax.swing.SwingUtilities;

import com.google.gson.Gson;
import com.google.gson.GsonBuilder;
import com.google.gson.JsonArray;
import com.google.gson.JsonObject;
import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Injector;
import com.google.inject.Scopes;

import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabaseLoader;
import info.openrocket.core.database.Database;
import info.openrocket.core.database.Databases;
import info.openrocket.core.database.MotorDatabaseLoader;
import info.openrocket.core.database.motor.ThrustCurveMotorSet;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.logging.Warning;
import info.openrocket.core.material.Material;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.startup.ExceptionHandler;
import info.openrocket.core.util.BuildProperties;
import info.openrocket.swing.gui.adaptors.DecalModel;
import info.openrocket.swing.gui.configdialog.ComponentConfigDialog;
import info.openrocket.swing.gui.util.GUIUtil;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.startup.GuiModule;

/**
 * The GUI reference tool: runs a scenario of {@code tests/data/goldens/gui/<name>/} on OpenRocket's Swing GUI
 * code, saves the design with OpenRocket's saver and writes QtRocket's reference of it into that directory:
 * {@code rocket.ork} (the document OpenRocket saved) and {@code state.json} (what each step left, and the saved
 * file as OpenRocket loads it). A scenario of version 1 (the from-scratch scenario of Milestone 2) runs
 * headless; one of version 2 (Milestone 3, the Motors &amp; Configuration tab), 3 (Milestone 4, the Flight
 * simulations tab too), 4 (Milestone 5, the Design tab's configuration dialog, Appearance tab and dialogs too, with
 * a real design view), 5 (Milestone 6, the design view's live 3D view too: OpenRocket's own, LWJGL on the virtual
 * display's GLX) or 6 (Milestone 7, version 4's window and the analysis tools: the custom expressions dialog, the
 * simulation extensions, the Monte Carlo settings, the component analysis' conditions and the rocket optimizer;
 * AnalysisTools) runs OpenRocket's real panels and dialogs on a virtual display (generate.sh runs it under xvfb-run).
 * See README.md.
 *
 * <pre>
 *   GuiReference --scenario &lt;scenario.json&gt; --out &lt;directory&gt; --work &lt;directory&gt;
 *                --commit &lt;OpenRocket commit&gt; --dirty &lt;true|false&gt;
 *                [--repo &lt;QtRocket repository&gt; --preset-commit &lt;openrocket-database commit&gt;
 *                 [--input &lt;design file&gt;]]  (versions 2 and 3)
 * </pre>
 * <p>
 * A scenario of version 2 or 3 opens the file its open step names, relative to the repository (the files of a
 * version 3 answer are relative to it too); {@code --input}
 * opens another file in its place (generate.sh: the file a run of another scenario has just written,
 * where the open step names that scenario's reference). state.json records the open step's name and the
 * SHA-256 of the bytes opened.
 */
public final class GuiReference {

	/**
	 * The steps that set a value in a dialog: each must change the component tree (its digest), or the step
	 * would check nothing (a value the field already has, which a binding that does nothing also passes).
	 */
	private static final Set<Scenario.Kind> FIELD_STEPS = Set.of(Scenario.Kind.TYPE, Scenario.Kind.CHOOSE,
			Scenario.Kind.CHECK, Scenario.Kind.EDIT_POINT, Scenario.Kind.INSERT_POINT);

	/** The steps after which a record holds the whole tree, not only its digest. */
	private static final Set<Scenario.Kind> CHECKPOINTS = Set.of(Scenario.Kind.NEW, Scenario.Kind.OK,
			Scenario.Kind.BUTTON, Scenario.Kind.UNDO, Scenario.Kind.REDO, Scenario.Kind.PASTE,
			Scenario.Kind.CHOOSE_FILE);

	/** The steps of the tab that change the design: each must change it, but for a cancelled question. */
	private static final Set<Scenario.Kind> TAB_OPERATIONS;

	/** The steps after which a record of version 2 holds the whole tree: those of version 1, open and the operations. */
	private static final Set<Scenario.Kind> CHECKPOINTS_V2;

	static {
		EnumSet<Scenario.Kind> operations = EnumSet.copyOf(Scenario.TAB_KINDS);
		operations.removeAll(EnumSet.of(Scenario.Kind.CONFIG_TAB, Scenario.Kind.SELECT_CELLS));
		TAB_OPERATIONS = Collections.unmodifiableSet(operations);
		EnumSet<Scenario.Kind> checkpoints = EnumSet.copyOf(CHECKPOINTS);
		checkpoints.add(Scenario.Kind.OPEN);
		checkpoints.addAll(operations);
		CHECKPOINTS_V2 = Collections.unmodifiableSet(checkpoints);
	}

	private GuiReference() {
	}

	public static void main(String[] args) {
		try {
			generate(args);
		} catch (Throwable t) {
			// The windows and the event dispatch thread of version 2 would keep the JVM running.
			t.printStackTrace();
			System.exit(1);
		}
		System.exit(0);
	}

	private static void generate(String[] args) throws Exception {
		Map<String, String> options = options(args);
		Path scenarioFile = Paths.get(options.get("--scenario"));
		Path out = Paths.get(options.get("--out"));
		Path work = Paths.get(options.get("--work"));

		// Before anything creates a UUID.
		DeterministicUuids.install();
		Scenario scenario = Scenario.read(scenarioFile);
		// The seed of the component ids: the scenario's directory ("gui/from-scratch").
		String seed = "gui/" + scenarioFile.toAbsolutePath().getParent().getFileName();
		if (scenario.version() >= 2) {
			mainV2(options, scenarioFile, scenario, seed, out, work);
			return;
		}
		bootstrap();

		// A first run initializes every class the scenario reaches; some static initializers draw
		// UUIDs, which would shift the ids of the run that comes first.
		run(scenario, work.resolve("warm-up"), false, seed);
		// Two runs of the scenario in two directories: the first records every step, the second asks
		// nothing between the steps. The getters the records call store what automatic dimensions
		// compute, as a GUI's figure and tree do; the two saves are the same file only when that order
		// does not matter for this scenario, which is what makes the reference one a GUI can match.
		Run recorded = run(scenario, work.resolve("recorded"), true, seed);
		Run plain = run(scenario, work.resolve("plain"), false, seed);
		if (!Arrays.equals(recorded.document, plain.document)) {
			throw new IllegalStateException("the save depends on what was asked between the steps: compare "
					+ recorded.file + " with " + plain.file);
		}

		// The reference: the document of the archive GeneralRocketSaver wrote, as a plain .ork file (the
		// archive's entries carry the time of the save).
		Files.createDirectories(out);
		Path reference = out.resolve("rocket.ork");
		Files.write(reference, recorded.document);

		// The saved file as OpenRocket loads it: the reference, and the archive itself, must give the same.
		List<String> loaded = loadedState(reference);
		List<String> loadedArchive = loadedState(recorded.file.toPath());
		if (!loaded.equals(loadedArchive)) {
			throw new IllegalStateException("the plain document and the archive load differently");
		}
		List<String> numbers = RocketState.numbers(new GeneralRocketLoader(reference.toFile()).load());

		JsonObject state = new JsonObject();
		state.addProperty("schema", "gui-from-scratch-reference");
		state.addProperty("schemaVersion", 1);
		state.addProperty("generator", "tools/openrocket-gui-reference/generate.sh (GuiReference)");
		JsonObject openrocket = new JsonObject();
		openrocket.addProperty("commit", options.get("--commit"));
		openrocket.addProperty("version", BuildProperties.getVersion());
		openrocket.addProperty("dirty", Boolean.parseBoolean(options.get("--dirty")));
		openrocket.addProperty("javaVersion", System.getProperty("java.version"));
		state.add("openrocket", openrocket);
		state.add("scenario", scenarioInfo(scenarioFile, scenario));
		JsonObject saved = new JsonObject();
		saved.addProperty("file", reference.getFileName().toString());
		saved.addProperty("savedAs", recorded.file.getName());
		saved.add("archiveEntries", strings(recorded.entries));
		state.add("reference", saved);
		state.add("steps", recorded.records);
		JsonObject load = new JsonObject();
		load.add("lines", strings(loaded));
		load.add("numbers", strings(numbers));
		state.add("loaded", load);
		write(out, state, reference, recorded);
	}

	private static Map<String, String> options(String[] args) {
		Map<String, String> options = new HashMap<>();
		for (int i = 0; i + 1 < args.length; i += 2) {
			options.put(args[i], args[i + 1]);
		}
		for (String required : List.of("--scenario", "--out", "--work", "--commit", "--dirty")) {
			if (!options.containsKey(required)) {
				throw new IllegalArgumentException("missing " + required);
			}
		}
		return options;
	}

	private static JsonObject scenarioInfo(Path scenarioFile, Scenario scenario) throws Exception {
		JsonObject scenarioInfo = new JsonObject();
		scenarioInfo.addProperty("file", scenarioFile.getFileName().toString());
		scenarioInfo.addProperty("sha256", sha256(Files.readAllBytes(scenarioFile)));
		scenarioInfo.addProperty("title", scenario.title());
		scenarioInfo.addProperty("steps", scenario.steps().size());
		return scenarioInfo;
	}

	private static void write(Path out, JsonObject state, Path reference, Run recorded) throws IOException {
		Gson gson = new GsonBuilder().setPrettyPrinting().disableHtmlEscaping().create();
		Files.writeString(out.resolve("state.json"), gson.toJson(state) + "\n", StandardCharsets.UTF_8);
		System.err.println("Wrote " + reference + " (" + recorded.document.length + " bytes) and "
				+ out.resolve("state.json"));
	}

	/** The exception handler of the tool's start-up: it fails the run instead of showing a dialog. */
	private static void failingExceptionHandler() {
		Application.setExceptionHandler(new ExceptionHandler() {
			@Override
			public void handleErrorCondition(String message) {
				throw new IllegalStateException(message);
			}

			@Override
			public void handleErrorCondition(String message, Throwable exception) {
				throw new IllegalStateException(message, exception);
			}

			@Override
			public void handleErrorCondition(Throwable exception) {
				throw new IllegalStateException(exception);
			}

			@Override
			public void uncaughtException(Thread thread, Throwable throwable) {
				throw new IllegalStateException(throwable);
			}
		});
	}

	/**
	 * OpenRocket's start-up as SwingStartup.runInEDT (:195-239) does it, without its windows: the
	 * GuiModule and PluginModule injector, the databases (the component presets and the motors
	 * bypassed, so both are empty, as QtRocket's start-up has them in Milestone 2), the default units
	 * and the default component materials. The exception handler fails the run instead of showing a
	 * dialog; the look and feel is not set (nothing is drawn). Version 1.
	 */
	private static void bootstrap() {
		System.setProperty("openrocket.bypass.presets", "true");
		System.setProperty("openrocket.bypass.motors", "true");
		failingExceptionHandler();
		GuiModule guiModule = new GuiModule();
		Injector injector = Guice.createInjector(guiModule, new PluginModule());
		Application.setInjector(injector);
		guiModule.startLoader();
		((SwingPreferences) Application.getPreferences()).loadDefaultUnits();
		((SwingPreferences) Application.getPreferences()).loadDefaultComponentMaterials();
		Databases.fakeMethod();
	}

	/** One run of the scenario: the saved archive, its entries, its document and the step records. */
	private record Run(File file, List<String> entries, byte[] document, JsonArray records) {
	}

	private static Run run(Scenario scenario, Path directory, boolean record, String seed) throws Exception {
		Files.createDirectories(directory);
		DeterministicUuids.reseed(seed);
		JsonArray records = new JsonArray();
		Session session = new Session(directory.toFile());
		JsonObject previous = null;
		if (record) {
			previous = record(scenario.steps().get(0), session);
			records.add(previous);
		}
		for (Scenario.Step step : scenario.steps().subList(1, scenario.steps().size())) {
			try {
				session.run(step);
			} catch (RuntimeException e) {
				throw new IllegalStateException("step " + step.index() + " (" + step.kind().name + ") failed", e);
			}
			if (record) {
				JsonObject current = record(step, session);
				if (FIELD_STEPS.contains(step.kind())
						&& current.get("treeSha256").equals(previous.get("treeSha256"))) {
					throw new IllegalStateException("step " + step.index() + " (" + step.kind().name
							+ ") left the component tree as it was: give the field a value it does not have");
				}
				records.add(current);
				previous = current;
			}
		}
		return finish(session, records);
	}

	/** The end of a run: the scenario must have saved the design with Save as; the archive's entries. */
	private static Run finish(Session session, JsonArray records) throws IOException {
		if (session.savedFile() == null || session.openWindow() != null) {
			throw new IllegalStateException("the scenario must end with the file chooser of Save as");
		}
		Map<String, byte[]> entries = entries(session.savedFile().toPath());
		if (!entries.containsKey("rocket.ork")) {
			throw new IllegalStateException("the archive has no rocket.ork: " + entries.keySet());
		}
		return new Run(session.savedFile(), new ArrayList<>(entries.keySet()), entries.get("rocket.ork"), records);
	}

	/** What a step left: the window state, the selection, the undo actions and the tree (see README.md). */
	private static JsonObject record(Scenario.Step step, Session session) throws Exception {
		JsonObject object = new JsonObject();
		object.addProperty("index", step.index());
		object.addProperty("step", step.kind().name);
		object.add("undo", action(session.undoAction()));
		object.add("redo", action(session.redoAction()));
		object.addProperty("saved", session.document().isSaved());
		object.add("selection", selection(session));
		String window = session.openWindow();
		if (window != null) {
			JsonObject open = new JsonObject();
			open.addProperty("window", window);
			if (session.dialogComponent() != null) {
				open.add("component", ComponentPaths.json(session.dialogComponent()));
			}
			object.add("open", open);
		}
		List<String> tree = RocketState.dump(session.document(), Collections.emptySet());
		object.addProperty("treeSha256", sha256(String.join("\n", tree).concat("\n").getBytes(StandardCharsets.UTF_8)));
		if (CHECKPOINTS.contains(step.kind())) {
			object.add("tree", strings(tree));
		}
		return object;
	}

	/**
	 * The selection model can hold the components an undo or a redo replaced: ComponentTreeModel restores the
	 * selection by id and keeps it when the ids are the same (restoreSelection, isCurrentSelection). The record
	 * names the components of the tree that have those ids.
	 */
	private static JsonArray selection(Session session) {
		JsonArray selection = new JsonArray();
		for (RocketComponent c : session.selection()) {
			RocketComponent live = session.document().getRocket().findComponent(c.getID());
			if (live == RocketComponent.REMOVED) {
				throw new IllegalStateException("a selected component is not in the tree: " + c);
			}
			selection.add(ComponentPaths.json(live));
		}
		return selection;
	}

	private static JsonObject action(Action action) {
		JsonObject object = new JsonObject();
		object.addProperty("text", (String) action.getValue(Action.NAME));
		object.addProperty("enabled", action.isEnabled());
		return object;
	}

	/**
	 * The state of @p file as OpenRocket loads it (RecordedProbe.run, "full"): a GeneralRocketLoader of
	 * the file, the rocket's change events counted during the load.
	 */
	private static List<String> loadedState(Path file) throws Exception {
		return loadedState(file, null);
	}

	/**
	 * The state of @p file as loadedState(Path) gives it, and for a scenario of version 5 (@p fixed126 not null) with
	 * QtRocket's fix of OpenRocket bug 126: OpenRocket's loader drops every document preference of the type "integer"
	 * or "double" (DocumentPreferencesHandler.closeElement: EntryHelper.getValueFromEntry knows "boolean", "string",
	 * "number" and "list" only, and the handler returns on its null), which OpenRocket's saver writes for an int or a
	 * double (OpenRocketSaver.saveDocumentPreferences, writeEntry with explicit types), so that the level of detail
	 * View settings stores (RocketPanel.3DRenderQuality) is lost on the reload; QtRocket's loader keeps them (Milestone
	 * 1's deviation, DocumentPreferencesHandler.h). The tool gives the loaded document each such preference of the
	 * file's &lt;docprefs&gt; as QtRocket's loader reads it (DocumentPreferences.putInt and putDouble, in the file's
	 * order) and adds the keys it gave to @p fixed126.
	 */
	private static List<String> loadedState(Path file, List<String> fixed126) throws Exception {
		byte[] document = documentBytes(file);
		GeneralRocketLoader loader = new GeneralRocketLoader(file.toFile());
		OpenRocketDocument doc = (OpenRocketDocument) RocketState.field(loader, "doc");
		final int[] events = new int[1];
		doc.getRocket().addComponentChangeListener(e -> events[0]++);
		loader.load();
		if (fixed126 != null) {
			fixed126.addAll(restoreNumberPreferences(document, doc));
			loadedPreferences = DesignView3D.documentPreferences(doc.getDocumentPreferences());
		}
		List<String> warnings = new ArrayList<>();
		for (Warning w : loader.getWarnings()) {
			warnings.add(w.toString());
		}
		return RocketState.loadedState(document, doc, warnings, events[0]);
	}

	/** Version 5: the design's 3D document preferences of the last load with bug 126's fix (DesignView3D). */
	private static JsonObject loadedPreferences = null;

	/**
	 * The OpenRocketSaver XML of the design file @p file: the file itself, or of an archive (a file that begins with
	 * "PK") its entry rocket.ork.
	 */
	static byte[] documentBytes(Path file) throws IOException {
		byte[] document = Files.readAllBytes(file);
		if (document.length > 1 && document[0] == 'P' && document[1] == 'K') {
			document = entries(file).get("rocket.ork");
		}
		return document;
	}

	/**
	 * QtRocket's fix of OpenRocket bug 126 in the load @p doc of the document @p xml (see loadedState; version 6's File
	 * &gt; Open too, Session.open): each &lt;pref&gt; of &lt;docprefs&gt; of the type "integer" or "double" that
	 * OpenRocket's loader dropped is put into the document's preferences (Integer.parseInt, Double.parseDouble). Returns
	 * the keys put.
	 */
	static List<String> restoreNumberPreferences(byte[] xml, OpenRocketDocument doc) throws Exception {
		javax.xml.parsers.DocumentBuilderFactory factory = javax.xml.parsers.DocumentBuilderFactory.newInstance();
		org.w3c.dom.Document parsed = factory.newDocumentBuilder().parse(new ByteArrayInputStream(xml));
		List<String> restored = new ArrayList<>();
		org.w3c.dom.NodeList docprefs = parsed.getDocumentElement().getElementsByTagName("docprefs");
		if (docprefs.getLength() == 0) {
			return restored;
		}
		org.w3c.dom.NodeList children = docprefs.item(0).getChildNodes();
		for (int i = 0; i < children.getLength(); i++) {
			if (!(children.item(i) instanceof org.w3c.dom.Element pref) || !pref.getTagName().equals("pref")
					|| !pref.hasAttribute("key")) {
				continue;
			}
			String key = pref.getAttribute("key");
			String text = pref.getTextContent().trim();
			switch (pref.getAttribute("type")) {
				case "integer" -> doc.getDocumentPreferences().putInt(key, Integer.parseInt(text));
				case "double" -> doc.getDocumentPreferences().putDouble(key, Double.parseDouble(text));
				default -> {
					continue;
				}
			}
			restored.add(key);
		}
		return restored;
	}

	/** The entries of a zip archive in their order, with their bytes. */
	private static Map<String, byte[]> entries(Path file) throws IOException {
		Map<String, byte[]> entries = new LinkedHashMap<>();
		try (InputStream in = Files.newInputStream(file); ZipInputStream zip = new ZipInputStream(in)) {
			ZipEntry entry;
			while ((entry = zip.getNextEntry()) != null) {
				ByteArrayOutputStream bytes = new ByteArrayOutputStream();
				zip.transferTo(bytes);
				entries.put(entry.getName(), bytes.toByteArray());
			}
		}
		return entries;
	}

	private static JsonArray strings(List<String> values) {
		JsonArray array = new JsonArray();
		for (String value : values) {
			array.add(value);
		}
		return array;
	}

	private static String sha256(byte[] bytes) throws Exception {
		StringBuilder hex = new StringBuilder();
		for (byte b : MessageDigest.getInstance("SHA-256").digest(bytes)) {
			hex.append(String.format("%02x", b));
		}
		return hex.toString();
	}

	// ====================================================================== version 2

	/** Something that runs on the event dispatch thread and may fail. */
	private interface EdtTask<T> {
		T run() throws Exception;
	}

	/** Runs @p task on the event dispatch thread and waits for it; its exception is rethrown. */
	private static <T> T onEdt(EdtTask<T> task) throws Exception {
		Object[] result = new Object[1];
		try {
			SwingUtilities.invokeAndWait(() -> {
				try {
					result[0] = task.run();
				} catch (Exception e) {
					throw new EdtFailure(e);
				}
			});
		} catch (InvocationTargetException e) {
			Throwable cause = e.getCause();
			if (cause instanceof EdtFailure failure) {
				throw failure.exception;
			}
			if (cause instanceof Exception exception) {
				throw exception;
			}
			throw new IllegalStateException(cause);
		}
		@SuppressWarnings("unchecked")
		T value = (T) result[0];
		return value;
	}

	/** The exceptions no task of the tool caught (version 2). */
	private static final List<Throwable> UNCAUGHT = new ArrayList<>();

	/** Fails when an exception went uncaught since the last call. */
	private static void requireNoUncaughtException(String when) {
		synchronized (UNCAUGHT) {
			if (!UNCAUGHT.isEmpty()) {
				throw new IllegalStateException("an exception went uncaught " + when, UNCAUGHT.get(0));
			}
		}
	}

	/** An exception of an EdtTask, carried out of invokeAndWait. */
	private static final class EdtFailure extends RuntimeException {
		private static final long serialVersionUID = 1L;
		final Exception exception;

		EdtFailure(Exception exception) {
			super(exception);
			this.exception = exception;
		}
	}

	/**
	 * A scenario of version 2 or 3: the start-up with the bundled motors and presets, the three runs (as for
	 * version 1) on the event dispatch thread, each with OpenRocket's preferences as the start-up left them,
	 * and state.json of the scenario's version.
	 */
	private static void mainV2(Map<String, String> options, Path scenarioFile, Scenario scenario, String seed,
			Path out, Path work) throws Exception {
		for (String required : List.of("--repo", "--preset-commit")) {
			if (!options.containsKey(required)) {
				throw new IllegalArgumentException("missing " + required + " (a scenario of version "
						+ scenario.version() + ")");
			}
		}
		Path repo = Paths.get(options.get("--repo"));
		Path input = options.containsKey("--input") ? Paths.get(options.get("--input"))
				: repo.resolve(scenario.steps().get(0).file());
		if (scenario.version() == 4 || scenario.version() >= 6) {
			// Version 4's design view (a RocketPanel, DesignTab) never builds a 3D figure (RocketFigure3d.is3dEnabled());
			// version 5's makes OpenRocket's live 3D view (DesignView3D: LWJGL on the virtual display's GLX); version 6 runs
			// on version 4's design view (none of its steps needs the 3D view).
			System.setProperty("openrocket.3d.disable", "true");
		}
		// An exception of the event dispatch thread outside the tool's own tasks (a listener, a renderer)
		// fails the run: OpenRocket's GUI would show its error dialog.
		Thread.setDefaultUncaughtExceptionHandler((thread, exception) -> {
			synchronized (UNCAUGHT) {
				UNCAUGHT.add(exception);
			}
			exception.printStackTrace();
		});
		JsonObject startup = onEdt(() -> bootstrapV2(scenario.version()));
		if (scenario.version() >= 4) {
			// Version 4's design view runs no simulation in the background (RocketPanel.updateExtras()): a run would
			// change the document's simulations; QtRocket's exit has its background estimate off.
			onEdt(() -> {
				((SwingPreferences) Application.getPreferences()).setComputeFlightInBackground(false);
				return null;
			});
			materials = onEdt(GuiReference::materialDatabases);
		}
		byte[] preferences = exportPreferences();

		run2(scenario, input, repo, work.resolve("warm-up"), false, seed, preferences);
		Run recorded = run2(scenario, input, repo, work.resolve("recorded"), true, seed, preferences);
		Run plain = run2(scenario, input, repo, work.resolve("plain"), false, seed, preferences);
		if (!Arrays.equals(recorded.document, plain.document)) {
			throw new IllegalStateException("the save depends on what was asked between the steps: compare "
					+ recorded.file + " with " + plain.file);
		}

		Files.createDirectories(out);
		Path reference = out.resolve("rocket.ork");
		Files.write(reference, recorded.document);
		if (scenario.version() >= 4) {
			decalFiles(recorded.file.toPath(), scenarioFile.toAbsolutePath().getParent(), out);
		}
		// The load in the environment of the start-up: the preferences as it left them (a run's "Save as
		// default" names the default configuration of every load after it).
		onEdt(() -> {
			restorePreferences(preferences);
			if (materials != null) {
				restoreMaterialDatabases(materials);
			}
			return null;
		});
		// Version 5: the loads with QtRocket's fix of OpenRocket bug 126 (loadedState).
		List<String> fixed126 = scenario.version() >= 5 ? new ArrayList<>() : null;
		List<String> fixed126Archive = scenario.version() >= 5 ? new ArrayList<>() : null;
		List<String> loaded = onEdt(() -> loadedState(reference, fixed126));
		JsonObject loaded3dPreferences = loadedPreferences;
		List<String> loadedArchive = onEdt(() -> loadedState(recorded.file.toPath(), fixed126Archive));
		if (!loaded.equals(loadedArchive) || !java.util.Objects.equals(fixed126, fixed126Archive)) {
			throw new IllegalStateException("the plain document and the archive load differently");
		}
		List<String> numbers = onEdt(() -> RocketState.numbers(new GeneralRocketLoader(reference.toFile()).load()));

		JsonObject state = new JsonObject();
		state.addProperty("schema", "gui-reference");
		state.addProperty("schemaVersion", scenario.version());
		state.addProperty("generator", "tools/openrocket-gui-reference/generate.sh (GuiReference)");
		JsonObject openrocket = new JsonObject();
		openrocket.addProperty("commit", options.get("--commit"));
		openrocket.addProperty("presetDatabaseCommit", options.get("--preset-commit"));
		openrocket.addProperty("version", BuildProperties.getVersion());
		openrocket.addProperty("dirty", Boolean.parseBoolean(options.get("--dirty")));
		openrocket.addProperty("javaVersion", System.getProperty("java.version"));
		state.add("openrocket", openrocket);
		state.add("startup", startup);
		state.add("scenario", scenarioInfo(scenarioFile, scenario));
		JsonObject opened = new JsonObject();
		opened.addProperty("file", scenario.steps().get(0).file());
		opened.addProperty("sha256", sha256(Files.readAllBytes(input)));
		state.add("input", opened);
		JsonObject saved = new JsonObject();
		saved.addProperty("file", reference.getFileName().toString());
		saved.addProperty("savedAs", recorded.file.getName());
		saved.add("archiveEntries", strings(recorded.entries));
		JsonObject entrySha256 = new JsonObject();
		for (Map.Entry<String, byte[]> entry : entries(recorded.file.toPath()).entrySet()) {
			entrySha256.addProperty(entry.getKey(), sha256(entry.getValue()));
		}
		saved.add("archiveSha256", entrySha256);
		state.add("reference", saved);
		state.add("steps", recorded.records);
		JsonObject load = new JsonObject();
		load.add("lines", strings(loaded));
		load.add("numbers", strings(numbers));
		if (scenario.version() >= 5) {
			// Version 5: the design's 3D document preferences as loaded, and the places where the load is OpenRocket's
			// with QtRocket's fix of bug 126.
			load.add("documentPreferences", loaded3dPreferences);
			if (!fixed126.isEmpty()) {
				JsonArray fixes = new JsonArray();
				JsonObject fix = new JsonObject();
				fix.addProperty("bug", 126);
				fix.addProperty("fix", "the reload kept the document preferences of the types integer and double that"
						+ " the save holds: " + fixed126 + " (OpenRocket's loader drops them)");
				fixes.add(fix);
				load.add("toolFixes", fixes);
			}
		}
		state.add("loaded", load);
		write(out, state, reference, recorded);
	}

	/**
	 * OpenRocket's start-up as SwingStartup.runInEDT (:195-239) does it, on the event dispatch thread,
	 * without its windows (version 2): the GuiModule and PluginModule injector, the look and feel of the
	 * preferences (GUIUtil.applyLAF(): FlatLaf Light, OpenRocket's default), the one-time question whether
	 * OpenRocket may look for updates on the internet answered "Decline" (requestUpdateCheckPermission:
	 * setUpdateCheckPermission(false), which also turns off the motor database's update check at start;
	 * QtRocket has no network features), the databases (GuiModule.startLoader(): the bundled motor database,
	 * copied by MotorDatabaseInitializer into the motor library directory of the run's own home directory, and
	 * the bundled component presets of datafiles/components, internal/ and the openrocket-database submodule's
	 * database/; the user's thrust curve and preset directories are empty, in that home directory too), waited
	 * for here so that no "Loading motors" dialog shows, then the default units and the default component
	 * materials. The exception handler fails the run instead of showing a dialog. Returns what was loaded.
	 * <p>
	 * Version 4 (@p version): the injector also makes SwingPreferences itself one instance, the one of
	 * ApplicationPreferences. GuiModule binds only ApplicationPreferences as a singleton, so that a class that injects
	 * SwingPreferences (EditDecalHelper, which every Appearance tab gets) gets a new instance, whose constructor clears
	 * the preferences node in OpenRocket's debug mode (SwingPreferences.CLEARPREFS with openrocket.debug.prefs, which
	 * the tool runs with to keep the user's preferences out): the application's own instance would then hold a removed
	 * node. Without the debug mode the second instance reads the same node, so that one instance changes nothing else.
	 */
	private static JsonObject bootstrapV2(int version) {
		failingExceptionHandler();
		GuiModule guiModule = new GuiModule();
		Injector injector = version >= 4
				? Guice.createInjector(guiModule, new PluginModule(), new AbstractModule() {
					@Override
					protected void configure() {
						bind(SwingPreferences.class).in(Scopes.SINGLETON);
					}
				})
				: Guice.createInjector(guiModule, new PluginModule());
		Application.setInjector(injector);
		GUIUtil.applyLAF();
		Application.getPreferences().setUpdateCheckPermission(false);
		guiModule.startLoader();
		((MotorDatabaseLoader) Reflection.get(GuiModule.class, guiModule, "motorLoader")).getDatabase();
		((ComponentPresetDatabaseLoader) Reflection.get(GuiModule.class, guiModule, "presetLoader")).getDatabase();
		((SwingPreferences) Application.getPreferences()).loadDefaultUnits();
		((SwingPreferences) Application.getPreferences()).loadDefaultComponentMaterials();
		Databases.fakeMethod();

		JsonObject startup = new JsonObject();
		List<ThrustCurveMotorSet> sets = injector.getInstance(ThrustCurveMotorSetDatabase.class).getMotorSets();
		int motors = 0;
		for (ThrustCurveMotorSet set : sets) {
			motors += set.getMotorCount();
		}
		startup.addProperty("motorSets", sets.size());
		startup.addProperty("motors", motors);
		startup.addProperty("presets", injector.getInstance(ComponentPresetDao.class).listAll().size());
		return startup;
	}

	/**
	 * Version 4: the application's material databases (Databases' bulk, surface and line materials) as the start-up
	 * left them, which a run changes (a custom material added to the database, the Materials page) and the next run and
	 * the load must not see; null in versions 1 to 3.
	 */
	private static Map<Database<Material>, List<Material>> materials = null;

	/** The application's material databases' contents, in their order. */
	@SuppressWarnings("unchecked")
	private static Map<Database<Material>, List<Material>> materialDatabases() {
		Map<Database<Material>, List<Material>> snapshot = new LinkedHashMap<>();
		for (Database<Material> database : List.of(Databases.BULK_MATERIAL, Databases.SURFACE_MATERIAL,
				Databases.LINE_MATERIAL)) {
			snapshot.put(database, new ArrayList<>((List<Material>) Reflection.get(Database.class, database, "list")));
		}
		return snapshot;
	}

	/**
	 * The material databases back as @p snapshot holds them, without their listeners' events (Databases' storage
	 * listener writes the user materials into the preferences, which restorePreferences() sets back too).
	 */
	@SuppressWarnings("unchecked")
	private static void restoreMaterialDatabases(Map<Database<Material>, List<Material>> snapshot) {
		for (Map.Entry<Database<Material>, List<Material>> entry : snapshot.entrySet()) {
			List<Material> list = (List<Material>) Reflection.get(Database.class, entry.getKey(), "list");
			list.clear();
			list.addAll(entry.getValue());
			for (Material m : entry.getValue()) {
				if (m.isUserDefined() || m.isDocumentMaterial()) {
					throw new IllegalStateException("the start-up's material " + m + " was made a user or document"
							+ " material by a run (OpenRocket bug 75 or 76?)");
				}
			}
		}
	}

	/**
	 * Version 4, the decal images of the save: OpenRocket's saver writes each decal image the design uses as an entry
	 * of the archive named after the image (a file a texture's chooser chose is named after the file,
	 * DecalRegistry.getDecalImage), and the reference keeps only the archive's rocket.ork, as a plain file, whose
	 * loaders read the images next to it (GeneralRocketLoader's FileSystemAttachmentFactory over the file's directory).
	 * Every decal entry of @p archive (but rocket.ork, the preview and the thrust curves) must therefore be byte for
	 * byte the file of its name in the scenario's directory @p scenarioDirectory (the scenario chooses its images from
	 * there, or copies of them are placed there); when the reference goes elsewhere (@p out, GUI_REFERENCE_OUT or
	 * --check), the entries are written next to it there, so that its load reads them.
	 */
	private static void decalFiles(Path archive, Path scenarioDirectory, Path out) throws IOException {
		boolean elsewhere = !Files.isSameFile(scenarioDirectory, out);
		for (Map.Entry<String, byte[]> entry : entries(archive).entrySet()) {
			String name = entry.getKey();
			if (name.equals("rocket.ork") || name.equals("preview.png") || name.startsWith("thrustcurves/")) {
				continue;
			}
			Path relative = Paths.get(name).normalize();
			if (relative.isAbsolute() || relative.startsWith("..")) {
				throw new IllegalStateException("the archive's decal entry " + name + " is no relative path");
			}
			Path committed = scenarioDirectory.resolve(relative);
			if (!Files.isRegularFile(committed) || !Arrays.equals(Files.readAllBytes(committed), entry.getValue())) {
				throw new IllegalStateException("the archive's decal entry " + name + " is not the file " + committed
						+ ": place a copy of the image the scenario chooses there (the reference's loaders read the"
						+ " images next to rocket.ork)");
			}
			if (elsewhere) {
				Path target = out.resolve(relative);
				Files.createDirectories(target.getParent());
				Files.write(target, entry.getValue());
			}
		}
	}

	/** OpenRocket's preferences node (SwingPreferences' "OpenRocket-debug") as the start-up left it. */
	private static byte[] exportPreferences() throws Exception {
		Preferences node = ((SwingPreferences) Application.getPreferences()).getPreferences();
		node.flush();
		ByteArrayOutputStream bytes = new ByteArrayOutputStream();
		node.exportSubtree(bytes);
		return bytes.toByteArray();
	}

	/**
	 * OpenRocket's preferences back as the start-up left them, before a run: a run stores some (the motor
	 * chooser's preferred thrust curves and filters, the default configuration name of "Save as default", the
	 * windows' sizes), which would change the next run. The node keeps its object (SwingPreferences holds it);
	 * its keys and children are replaced, and SwingPreferences' cache of the keys it knows is cleared.
	 */
	private static void restorePreferences(byte[] snapshot) throws Exception {
		SwingPreferences prefs = (SwingPreferences) Application.getPreferences();
		Preferences node = prefs.getPreferences();
		for (String child : node.childrenNames()) {
			node.node(child).removeNode();
		}
		node.clear();
		Preferences.importPreferences(new ByteArrayInputStream(snapshot));
		((Map<?, ?>) Reflection.get(SwingPreferences.class, prefs, "cachedNodeKeys")).clear();
		node.flush();
	}

	/**
	 * One run of a scenario of version 2, every step and record on the event dispatch thread: File &gt; Open of
	 * @p input (the session's window with the Motors &amp; Configuration tab), the steps, the checks of the
	 * recorded run (README.md, "The checks"), and the window closed.
	 */
	private static Run run2(Scenario scenario, Path input, Path repo, Path directory, boolean record, String seed,
			byte[] preferences) throws Exception {
		Files.createDirectories(directory);
		onEdt(() -> {
			restorePreferences(preferences);
			if (scenario.version() >= 4) {
				// Version 4: the databases of the start-up, and the statics of OpenRocket's Swing classes a run leaves
				// set (the configuration dialog's singleton and the tab it remembers, the texture chooser's directory).
				restoreMaterialDatabases(materials);
				Reflection.set(ComponentConfigDialog.class, null, "dialog", null);
				Reflection.set(ComponentConfigDialog.class, null, "previousSelectedTab", null);
				ComponentConfigDialog.clearConfigListeners = true;
				Reflection.set(DecalModel.class, null, "lastImageDir", null);
			}
			return null;
		});
		DeterministicUuids.reseed(seed);
		Session session = onEdt(() -> scenario.version() == 2 ? Session.open(directory.toFile(), input.toFile())
				: Session.open(directory.toFile(), input.toFile(), scenario.version(), repo));
		try {
			if (session.designView3D() != null) {
				// Version 5: the new window's layout settled before the first record (DesignView3D.settle).
				session.designView3D().settle();
			}
			JsonArray records = new JsonArray();
			JsonObject previous = null;
			if (record) {
				Scenario.Step first = scenario.steps().get(0);
				previous = onEdt(() -> record2(first, session));
				records.add(previous);
			}
			for (Scenario.Step step : scenario.steps().subList(1, scenario.steps().size())) {
				try {
					if (Scenario.OFF_EDT_KINDS.contains(step.kind())) {
						// Version 5: a step that waits for OpenRocket's live 3D view runs on this thread, its Swing work on
						// the event dispatch thread (DesignView3D).
						onEdt(() -> {
							session.beginOffEdtStep(step);
							return null;
						});
						session.designView3D().run(step);
						onEdt(() -> {
							session.endOffEdtStep(step);
							return null;
						});
					} else {
						onEdt(() -> {
							session.run(step);
							return null;
						});
					}
					if (session.designView3D() != null) {
						// Version 5: the GL work the step queued has run on the 3D view's render thread.
						session.designView3D().settle();
					}
				} catch (Exception e) {
					throw new IllegalStateException("step " + step.index() + " (" + step.kind().name + ") failed", e);
				}
				// What the step queued (repaints, a listener's invokeLater) runs before the record.
				onEdt(() -> null);
				requireNoUncaughtException("in step " + step.index() + " (" + step.kind().name + ")");
				if (record) {
					JsonObject current = onEdt(() -> record2(step, session));
					records.add(current);
					try {
						check(step, previous, current, session);
					} catch (RuntimeException e) {
						writeFailedRecords(directory, records);
						throw e;
					}
					previous = current;
				}
			}
			return finish(session, records);
		} finally {
			onEdt(() -> {
				session.dispose();
				return null;
			});
		}
	}

	/**
	 * The records of a recorded run whose check failed, the failed step's last, into @p directory (the run's work
	 * directory, which GUI_REFERENCE_WORK keeps): records-of-the-failed-run.json, to see what the step left.
	 */
	private static void writeFailedRecords(Path directory, JsonArray records) {
		try {
			Gson gson = new GsonBuilder().setPrettyPrinting().disableHtmlEscaping().create();
			Files.writeString(directory.resolve("records-of-the-failed-run.json"), gson.toJson(records) + "\n",
					StandardCharsets.UTF_8);
		} catch (IOException e) {
			e.printStackTrace();
		}
	}

	/**
	 * The checks of a step of the recorded run (README.md, "The checks"): a field step changes the tree (as in
	 * version 1); an operation of the tab changes it, but for one whose question was cancelled, which must
	 * leave it as it was (QtRocket's fix of bug 3: Cancel changes nothing), and every operation that changes it
	 * fires a change event of the rocket (QtRocket's operations always fire one; OpenRocket's panels fire
	 * only when their "update" says so).
	 */
	private static void check(Scenario.Step step, JsonObject previous, JsonObject current, Session session) {
		boolean changed = !current.get("treeSha256").equals(previous.get("treeSha256"));
		String name = "step " + step.index() + " (" + step.kind().name + ")";
		if (FIELD_STEPS.contains(step.kind()) && !changed) {
			throw new IllegalStateException(name + " left the component tree as it was: give the field a value it"
					+ " does not have");
		}
		if (Scenario.SIMULATION_KINDS.contains(step.kind())) {
			checkSimulationStep(step, previous, current, name);
			return;
		}
		if (Scenario.DESIGN_KINDS.contains(step.kind())) {
			checkDesignStep(step, previous, current, name);
			return;
		}
		if (Scenario.VIEW_KINDS.contains(step.kind())) {
			checkViewStep(step, previous, current, name);
			return;
		}
		if (Scenario.ANALYSIS_KINDS.contains(step.kind())) {
			AnalysisTools.check(step, previous, current, name);
			return;
		}
		if (!TAB_OPERATIONS.contains(step.kind())) {
			return;
		}
		boolean cancelled = step.answer() != null && "cancel".equals(Questions.string(step.answer(), "button"))
				&& step.kind() != Scenario.Kind.NEW_CONFIGURATION;
		if (cancelled && changed) {
			throw new IllegalStateException(name + ": OpenRocket's Cancel changed the design (bug 3: QtRocket's"
					+ " Cancel changes nothing)");
		}
		if (!cancelled && !changed) {
			throw new IllegalStateException(name + " left the component tree as it was: it checks nothing");
		}
		if (changed && session.tab().eventsOfStep() == 0) {
			throw new IllegalStateException(name + " changed the design without a change event (QtRocket's"
					+ " operations always fire one; OpenRocket's tables, its configurations' motors and its undo"
					+ " history miss the change)");
		}
	}

	/**
	 * The checks of a step of the simulations tab (version 3, README.md, "The checks"): a click on rows changes the
	 * table's selection; New and Edit with OK change the simulations, with Cancel they leave the simulations and the
	 * tree as they were before the step (QtRocket's fix of bugs 29 and 30: OpenRocket's Cancel undoes the user's
	 * previous change after an edit SimulationOptions.equals() ignores, and keeps a new simulation after an edit);
	 * Duplicate, Cut and Paste change the simulations, Delete does unless its confirmation was cancelled (which
	 * changes nothing); a column's visibility changes the table.
	 */
	private static void checkSimulationStep(Scenario.Step step, JsonObject previous, JsonObject current,
			String name) {
		boolean treeChanged = !current.get("treeSha256").equals(previous.get("treeSha256"));
		// Version 6: the simulations' extensions with their configurations are part of the simulations
		// (AnalysisTools.record, "simulationExtensions": a configuration may change no extension's name).
		boolean simulationsChanged = !current.get("simulations").equals(previous.get("simulations"))
				|| !java.util.Objects.equals(current.get("simulationExtensions"), previous.get("simulationExtensions"));
		boolean tabChanged = !current.get("simulationsTab").equals(previous.get("simulationsTab"));
		boolean cancelled = step.answer() != null && "cancel".equals(Questions.string(step.answer(), "button"));
		switch (step.kind()) {
			case SELECT_SIMULATIONS -> {
				if (!tabChanged) {
					throw new IllegalStateException(name + " left the table's selection as it was: it checks nothing");
				}
			}
			case NEW_SIMULATION, EDIT_SIMULATION -> {
				if (cancelled && (treeChanged || simulationsChanged)) {
					throw new IllegalStateException(name + ": OpenRocket's Cancel left the simulations or the design"
							+ " otherwise than they were before the step (bugs 29 and 30: QtRocket's Cancel gives them"
							+ " back as they were)");
				}
				if (!cancelled && !simulationsChanged) {
					throw new IllegalStateException(name + " left the simulations as they were: it checks nothing");
				}
			}
			case DUPLICATE_SIMULATIONS, CUT_SIMULATIONS, PASTE_SIMULATIONS -> {
				if (!simulationsChanged) {
					throw new IllegalStateException(name + " left the simulations as they were");
				}
			}
			case DELETE_SIMULATIONS -> {
				if (cancelled == simulationsChanged) {
					throw new IllegalStateException(name + (cancelled ? ": the cancelled Delete changed the simulations"
							: " left the simulations as they were"));
				}
			}
			case COLUMN_VISIBILITY -> {
				if (!tabChanged) {
					throw new IllegalStateException(name + " left the table as it was");
				}
			}
			default -> {
			}
		}
		if (treeChanged && !cancelled) {
			throw new IllegalStateException(name + " changed the component tree");
		}
	}

	/**
	 * The checks of a step of the Design tab (version 4, README.md, "The checks (version 4)"): an edit of the Appearance
	 * tab changes the component tree or the stored default styles ("Save as default style"); a custom material's OK
	 * changes the tree (the component's material) and the materials, its Cancel neither; a scale (Edit &gt; Scale, Scale
	 * Fin) with Scale changes the tree, with Cancel nothing; View settings' OK changes the display settings, its Cancel
	 * leaves the document's as they were; no step of the Design tab changes the simulations.
	 */
	private static void checkDesignStep(Scenario.Step step, JsonObject previous, JsonObject current, String name) {
		boolean treeChanged = !current.get("treeSha256").equals(previous.get("treeSha256"));
		boolean cancelled = step.answer() != null && "cancel".equals(Questions.string(step.answer(), "button"));
		switch (step.kind()) {
			case APPEARANCE -> {
				if (!treeChanged && current.get("defaultStyles").equals(previous.get("defaultStyles"))) {
					throw new IllegalStateException(name + " left the component tree and the default styles as they"
							+ " were: it checks nothing");
				}
			}
			case ADD_CUSTOM_MATERIAL -> {
				boolean materialsChanged = !current.get("materials").equals(previous.get("materials"));
				if (cancelled && (treeChanged || materialsChanged)) {
					throw new IllegalStateException(name + ": the cancelled custom material changed the design");
				}
				if (!cancelled && (!treeChanged || !materialsChanged)) {
					throw new IllegalStateException(name + " left the component's material or the materials as they"
							+ " were: it checks nothing");
				}
			}
			case SCALE, SCALE_FIN -> {
				if (cancelled == treeChanged) {
					throw new IllegalStateException(name + (cancelled ? ": the cancelled scale changed the design"
							: " left the component tree as it was: it checks nothing"));
				}
			}
			case VIEW_SETTINGS -> {
				JsonObject before = previous.getAsJsonObject("display");
				JsonObject after = current.getAsJsonObject("display");
				if (current.has("designView")) {
					// Version 5: the 3D settings too, the design's and the application's (Save as Default).
					before = before.deepCopy();
					after = after.deepCopy();
					JsonObject viewBefore = previous.getAsJsonObject("designView");
					JsonObject viewAfter = current.getAsJsonObject("designView");
					before.add("document3D", viewBefore.get("documentPreferences"));
					after.add("document3D", viewAfter.get("documentPreferences"));
					before.add("application3D", viewBefore.get("applicationPreferences"));
					after.add("application3D", viewAfter.get("applicationPreferences"));
					if (cancelled && !before.get("document3D").equals(after.get("document3D"))) {
						throw new IllegalStateException(name + ": View settings' Cancel left the design's 3D settings"
								+ " changed (after the fix of bug 122)");
					}
				}
				if (cancelled && !before.get("document").equals(after.get("document"))) {
					throw new IllegalStateException(name + ": View settings' Cancel left the document's display"
							+ " settings changed");
				}
				if (!cancelled && before.equals(after)) {
					throw new IllegalStateException(name + " left the display settings as they were: it checks nothing");
				}
			}
			default -> {
			}
		}
		if (!current.get("simulations").equals(previous.get("simulations"))) {
			throw new IllegalStateException(name + " changed the simulations");
		}
	}

	/**
	 * The checks of a step of the live 3D view (version 5, README.md, "The checks (version 5)"): a view, a zoom, the
	 * pan toggle and Escape change what they are for (the steps refuse the entry, the level and the state shown
	 * already, and Zoom to fit and F that leave the camera and the zoom selector as they were); the Graphics page
	 * changes the application's 3D preferences; no step of the 3D view changes the component tree or the simulations
	 * (a double click's configuration dialog is closed with OK and nothing typed).
	 */
	private static void checkViewStep(Scenario.Step step, JsonObject previous, JsonObject current, String name) {
		JsonObject before = previous.getAsJsonObject("designView");
		JsonObject after = current.getAsJsonObject("designView");
		switch (step.kind()) {
			case SELECT_VIEW -> {
				if (before.get("view").equals(after.get("view"))) {
					throw new IllegalStateException(name + " left the view as it was");
				}
			}
			case ZOOM_LEVEL -> {
				if (before.getAsJsonObject("ribbon").get("zoom").equals(after.getAsJsonObject("ribbon").get("zoom"))) {
					throw new IllegalStateException(name + " left the zoom selector as it was");
				}
			}
			case PAN_VIEW -> {
				if (before.getAsJsonObject("ribbon").get("panView").equals(
						after.getAsJsonObject("ribbon").get("panView"))) {
					throw new IllegalStateException(name + " left the pan toggle as it was");
				}
			}
			case GRAPHICS -> {
				if (before.get("applicationPreferences").equals(after.get("applicationPreferences"))) {
					throw new IllegalStateException(name + " left the application's 3D preferences as they were: it"
							+ " checks nothing");
				}
			}
			default -> {
			}
		}
		if (!current.get("treeSha256").equals(previous.get("treeSha256"))) {
			throw new IllegalStateException(name + " changed the component tree");
		}
		if (!current.get("simulations").equals(previous.get("simulations"))) {
			throw new IllegalStateException(name + " changed the simulations");
		}
	}

	/** What a step of version 2 or 3 left (README.md, "state.json"). */
	private static JsonObject record2(Scenario.Step step, Session session) throws Exception {
		JsonObject object = new JsonObject();
		object.addProperty("index", step.index());
		object.addProperty("step", step.kind().name);
		object.add("undo", action(session.undoAction()));
		object.add("redo", action(session.redoAction()));
		object.addProperty("saved", session.document().isSaved());
		object.add("selection", selection(session));
		object.addProperty("tab", session.windowTab());
		String window = session.openWindow();
		if (window != null) {
			JsonObject open = new JsonObject();
			open.addProperty("window", window);
			if (session.dialogComponent() != null) {
				open.add("component", ComponentPaths.json(session.dialogComponent()));
			}
			object.add("open", open);
		}
		SimulationsTab simulations = session.simulationsTab();
		DesignTab design = session.designTab();
		List<JsonObject> asked = session.tab().askedQuestions();
		if (simulations != null) {
			asked = new ArrayList<>(asked);
			asked.addAll(simulations.askedQuestions());
		}
		if (design != null) {
			asked.addAll(design.askedQuestions());
		}
		AnalysisTools analysis = session.analysisTools();
		if (analysis != null) {
			asked.addAll(analysis.askedQuestions());
		}
		if (!asked.isEmpty()) {
			JsonArray questions = new JsonArray();
			asked.forEach(questions::add);
			object.add("questions", questions);
		}
		object.add("flightConfiguration", session.tab().record());
		if (simulations != null) {
			// Version 3: the simulations tab, the document's simulations, QtRocket's fixes the tool made in the step,
			// and the system clipboard's text after a Copy or a Cut.
			object.add("simulationsTab", simulations.record());
			object.add("simulations", simulations.simulations());
			JsonArray fixes = new JsonArray();
			simulations.toolFixes().forEach(fixes::add);
			if (design != null) {
				// Version 4: the Design tab's fixes (bugs 68, 71), and bug 64's wherever OpenRocket's File > Save decal
				// images... would show another state than QtRocket's.
				design.toolFixes().forEach(fixes::add);
				if (design.exportDecalsEnabled() != design.exportDecalsEnabledInOpenRocket()) {
					JsonObject fix = new JsonObject();
					fix.addProperty("bug", 64);
					fix.addProperty("fix", "File > Save decal images... " + (design.exportDecalsEnabled()
							? "enabled: the document lists a decal image" : "disabled: the document lists no decal image")
							+ " (OpenRocket keeps the state of the window's creation)");
					fixes.add(fix);
				}
			}
			if (analysis != null) {
				// Version 6: the analysis tools' fixes (bugs 151 and 136: AnalysisTools, SimulationQuestions), and bug
				// 126's in File > Open.
				if (step.kind() == Scenario.Kind.OPEN && session.openFixed126() != null
						&& !session.openFixed126().isEmpty()) {
					JsonObject fix = new JsonObject();
					fix.addProperty("bug", 126);
					fix.addProperty("fix", "File > Open kept the document preferences of the types integer and double"
							+ " that the file holds: " + session.openFixed126() + " (OpenRocket's loader drops them)");
					fixes.add(fix);
				}
				analysis.toolFixes().forEach(fixes::add);
			}
			if (!fixes.isEmpty()) {
				object.add("toolFixes", fixes);
			}
			if (simulations.clipboardText() != null) {
				object.addProperty("clipboardText", simulations.clipboardText());
			}
		}
		if (design != null) {
			design.record(object);
		}
		if (session.designView3D() != null) {
			// Version 5: the design view with its live 3D view.
			session.designView3D().record(object);
		}
		if (analysis != null) {
			// Version 6: the custom expressions, the simulations' extensions and the open dialog of the Tools menu.
			analysis.record(object);
		}
		List<String> tree = RocketState.dump(session.document(), Collections.emptySet());
		object.addProperty("treeSha256", sha256(String.join("\n", tree).concat("\n").getBytes(StandardCharsets.UTF_8)));
		// Version 4: the whole tree in every record (its steps change the components' appearances and materials).
		if (CHECKPOINTS_V2.contains(step.kind()) || design != null) {
			object.add("tree", strings(tree));
		}
		return object;
	}
}
