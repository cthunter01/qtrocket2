package info.qtrocket.guireference;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Collections;
import java.util.EnumSet;
import java.util.List;
import java.util.Set;

import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;

/**
 * A scenario of {@code tests/data/goldens/gui/<name>/scenario.json}: what a user does in the GUI, step
 * by step, at the level of its actions (see README.md, "The scenarios"). The same file drives QtRocket's
 * GUI in its exit tests; this class only reads it and checks its form.
 * <p>
 * Five schemas: version 1 ({@value #SCHEMA_V1}, the from-scratch scenario of Milestone 2: File &gt; New
 * and the design, headless), version 2 ({@value #SCHEMA_V2}, Milestone 3: File &gt; Open of a design
 * file, the design steps of version 1 but for the add buttons, Copy and Paste, and the Motors &amp;
 * Configuration tab, whose panels run under a virtual display), version 3 ({@value #SCHEMA_V2} too,
 * Milestone 4: the steps of version 2 and the Flight simulations tab with its dialogs), version 4
 * ({@value #SCHEMA_V2} too, Milestone 5: the steps of version 3 with OpenRocket's real configuration dialog, its
 * Appearance tab, the material combo's custom material and Scale Fin, and the Design tab's Edit &gt; Scale,
 * Select &gt; Components of same color, the Materials preference page, View settings and Save decal images) and
 * version 5 ({@value #SCHEMA_V2} too, Milestone 6: the steps of version 4 with OpenRocket's live 3D view in the design
 * view: its view combo, clicks on the 3D view, the zoom, the pan mode, the keys F and Escape, View settings' 3D
 * controls, the Graphics preference page and the view combo of a new window) and version 6 ({@value #SCHEMA_V2} too,
 * Milestone 7: the steps of version 4, on version 4's design view, and the analysis tools: the custom expressions
 * dialog of Tools &gt; Custom expressions with its Expression Builder and selectors, and in the simulation settings
 * dialog's answers the simulation extensions' menu, configurators and rows; and the Monte Carlo setup dialog closed
 * without a run, the component analysis' conditions and an optimization of the stability with Apply; see
 * AnalysisTools).
 */
final class Scenario {

	/** The schema name of a version 1 scenario. */
	static final String SCHEMA_V1 = "gui-from-scratch-scenario";
	/** The schema name of a version 2 or version 3 scenario. */
	static final String SCHEMA_V2 = "gui-scenario";

	/** What a step does. */
	enum Kind {
		/** File &gt; New: a new design window with a rocket and its sustainer (version 1, first step). */
		NEW("new"),
		/** File &gt; Open of the design file {@code file} (version 2, first step). */
		OPEN("open"),
		/** Click on rows of the component tree (several with Ctrl): {@code paths}. */
		SELECT("select"),
		/** Click the add button of a component class ({@code component}, the Java class name; version 1). */
		ADD("add"),
		/** Edit &gt; Edit (or a double click on the selected row): opens the selection's dialog. */
		EDIT("edit"),
		/** Type {@code text} into the dialog field {@code field}, after choosing {@code unit} in its unit selector. */
		TYPE("type"),
		/** Choose {@code item} in the combo box {@code field}. */
		CHOOSE("choose"),
		/** Set the check box {@code field} to {@code checked}. */
		CHECK("check"),
		/** Type {@code text} into the cell of {@code row} and {@code column} of the fin point table. */
		EDIT_POINT("editPoint"),
		/** Select {@code row} of the fin point table and choose "Insert point" in its context menu. */
		INSERT_POINT("insertPoint"),
		/** Click the dialog button {@code button}. */
		BUTTON("button"),
		/** Click the OK button of the open dialog. */
		OK("ok"),
		/** Edit &gt; Undo. */
		UNDO("undo"),
		/** Edit &gt; Redo. */
		REDO("redo"),
		/** Edit &gt; Copy (version 1). */
		COPY("copy"),
		/** Edit &gt; Paste (version 1). */
		PASTE("paste"),
		/** File &gt; Save as: opens the dialog of the design information first. */
		SAVE_AS("saveAs"),
		/** The file chooser of Save as: the name {@code file} typed, Save clicked. */
		CHOOSE_FILE("chooseFile"),
		/** The window's tab {@code tab}: "design" or "flightConfiguration" (version 2). */
		TAB("tab"),
		/** The sub-tab {@code tab} of the Motors &amp; Configuration tab: "motors", "recovery" or "stages". */
		CONFIG_TAB("configTab"),
		/** Clicks on cells of the current sub-tab's table: {@code cells}. */
		SELECT_CELLS("selectCells"),
		/** The check box of the motor mount {@code mount} in the motor mount table set to {@code checked}. */
		MOUNT_CHECK("mountCheck"),
		/** New Configuration; {@code answer} answers the question it asks next (the current sub-tab's). */
		NEW_CONFIGURATION("newConfiguration"),
		/** Rename Configuration, the rename dialog answered with {@code answer}. */
		RENAME_CONFIGURATION("renameConfiguration"),
		/** Remove Configuration. */
		DELETE_CONFIGURATION("deleteConfiguration"),
		/** Duplicate Configuration. */
		DUPLICATE_CONFIGURATION("duplicateConfiguration"),
		/** Select motor, the motor chooser answered with {@code answer}. */
		SELECT_MOTOR("selectMotor"),
		/** Delete motor. */
		DELETE_MOTOR("deleteMotor"),
		/** Select ignition, the ignition dialog answered with {@code answer}. */
		SELECT_IGNITION("selectIgnition"),
		/** Reset ignition. */
		RESET_IGNITION("resetIgnition"),
		/** Select deployment, the deployment dialog answered with {@code answer}. */
		SELECT_DEPLOYMENT("selectDeployment"),
		/** Reset deployment. */
		RESET_DEPLOYMENT("resetDeployment"),
		/** Select separation, the separation dialog answered with {@code answer}. */
		SELECT_SEPARATION("selectSeparation"),
		/** Reset separation. */
		RESET_SEPARATION("resetSeparation"),
		/** Clicks on rows of the simulations table: {@code rows} (version 3). */
		SELECT_SIMULATIONS("selectSimulations"),
		/** New simulation; {@code answer} answers its settings dialog (version 3). */
		NEW_SIMULATION("newSimulation"),
		/** Edit simulation (the selected rows); {@code answer} answers the settings dialog (version 3). */
		EDIT_SIMULATION("editSimulation"),
		/** Duplicate (the selected simulations; version 3). */
		DUPLICATE_SIMULATIONS("duplicateSimulations"),
		/** Delete (the selected simulations); {@code answer} answers its confirmation, when asked (version 3). */
		DELETE_SIMULATIONS("deleteSimulations"),
		/** Copy (the selected simulations; version 3). */
		COPY_SIMULATIONS("copySimulations"),
		/** Cut (the selected simulations); {@code answer} answers the confirmation of its delete (version 3). */
		CUT_SIMULATIONS("cutSimulations"),
		/** Paste (the simulations of the clipboard, after the selected row; version 3). */
		PASTE_SIMULATIONS("pasteSimulations"),
		/** The column {@code column} of the simulations table shown or hidden ({@code visible}; version 3). */
		COLUMN_VISIBILITY("columnVisibility"),
		/** One edit of the open configuration dialog's Appearance tab: {@code edit} (version 4). */
		APPEARANCE("appearance"),
		/**
		 * The material combo of {@code field} in the open configuration dialog: "Add custom material", its dialog
		 * answered with {@code answer} (version 4).
		 */
		ADD_CUSTOM_MATERIAL("addCustomMaterial"),
		/** Point Actions &gt; Scale Fin of the open freeform fin set dialog, the scale dialog answered (version 4). */
		SCALE_FIN("scaleFin"),
		/** Edit &gt; Select &gt; Components of same color (version 4). */
		SELECT_SAME_COLOR("selectSameColor"),
		/** Edit &gt; Scale..., the scale dialog answered with {@code answer} (version 4). */
		SCALE("scale"),
		/** Edit &gt; Preferences on its Materials tab, the page's actions and OK in {@code answer} (version 4). */
		MATERIALS("materials"),
		/** The design view's View settings, the display settings dialog answered with {@code answer} (version 4). */
		VIEW_SETTINGS("viewSettings"),
		/** File &gt; Save decal images..., its dialogs answered with {@code answer} (version 4). */
		EXPORT_DECALS("exportDecals"),
		/** The design view's view combo: the entry {@code item} chosen by its text (version 5). */
		SELECT_VIEW("selectView"),
		/**
		 * A click on the 3D view at a point whose pick is the component {@code target} (its member "path"; a null path:
		 * a point where nothing is picked), with the key {@code with} held, or a double click ({@code doubleClick}) whose
		 * configuration dialog {@code answer} closes (version 5).
		 */
		CLICK_3D("click3D"),
		/** The zoom selector's level {@code item} chosen by its text (version 5). */
		ZOOM_LEVEL("zoomLevel"),
		/** The zoom selector's Zoom to fit button (version 5). */
		ZOOM_TO_FIT("zoomToFit"),
		/** The design view's pan toggle clicked into the state {@code checked} (version 5). */
		PAN_VIEW("panView"),
		/** The key {@code key} pressed: "F" on the 3D view, "Escape" in the design view (version 5). */
		KEY("key"),
		/** Edit &gt; Preferences on its Graphics tab, the page's edits and OK in {@code answer} (version 5). */
		GRAPHICS("graphics"),
		/** File &gt; New: the new window's design view's view combo read, the window closed (version 5). */
		NEW_WINDOW("newWindow"),
		/** Tools &gt; Custom expressions: OpenRocket's custom expressions dialog, modeless, open until close (version 6). */
		CUSTOM_EXPRESSIONS("customExpressions"),
		/** The custom expressions dialog's New expression, the Expression Builder answered with {@code answer}. */
		NEW_EXPRESSION("newExpression"),
		/** The Edit button of the custom expressions dialog's row {@code row}, the Expression Builder answered. */
		EDIT_EXPRESSION("editExpression"),
		/** The Delete button of the custom expressions dialog's row {@code row}. */
		DELETE_EXPRESSION("deleteExpression"),
		/** The Up or Down button ({@code direction}: "up" or "down") of the custom expressions dialog's row {@code row}. */
		MOVE_EXPRESSION("moveExpression"),
		/**
		 * The Close button of the open dialog of the Tools menu (version 6: the custom expressions dialog, the Rocket
		 * optimization dialog).
		 */
		CLOSE("close"),
		/**
		 * The Flight simulations tab's Monte Carlo action (the selected simulation), its setup dialog answered with
		 * {@code answer} and closed without a run (version 6).
		 */
		LANDING_DISPERSION("landingDispersion"),
		/**
		 * Tools &gt; Component analysis: OpenRocket's component analysis dialog (modeless), its General tab's conditions
		 * set by {@code answer} and the dialog closed, all in the step (version 6).
		 */
		COMPONENT_ANALYSIS("componentAnalysis"),
		/** Tools &gt; Rocket optimization: OpenRocket's Rocket optimization dialog, modeless, open until close (version 6). */
		ROCKET_OPTIMIZATION("rocketOptimization"),
		/** The open Rocket optimization dialog's settings: {@code edits}, in order (version 6). */
		OPTIMIZATION_SETUP("optimizationSetup"),
		/** The open Rocket optimization dialog's Start optimization: the run, to its end (version 6). */
		START_OPTIMIZATION("startOptimization"),
		/** The open Rocket optimization dialog's Apply optimization (version 6). */
		APPLY_OPTIMIZATION("applyOptimization");

		final String name;

		Kind(String name) {
			this.name = name;
		}

		static Kind of(String name) {
			for (Kind kind : values()) {
				if (kind.name.equals(name)) {
					return kind;
				}
			}
			throw new IllegalArgumentException("unknown step '" + name + "'");
		}
	}

	/** The steps of version 1. */
	static final Set<Kind> V1_KINDS;

	static {
		EnumSet<Kind> kinds = EnumSet.range(Kind.NEW, Kind.CHOOSE_FILE);
		kinds.remove(Kind.OPEN);
		V1_KINDS = Collections.unmodifiableSet(kinds);
	}

	/**
	 * The steps of version 2: those of version 1 but File &gt; New, the add buttons (which open the real
	 * configuration dialog and the parts library under a display), Copy and Paste (OpenRocket's paste of a
	 * motor mount loses its default ignition: QtRocket's fix of bug 6, which the tool makes only for undo and
	 * redo), and the steps of the Motors &amp; Configuration tab.
	 */
	static final Set<Kind> V2_KINDS;

	/** The steps of the Motors &amp; Configuration tab (version 2). */
	static final Set<Kind> TAB_KINDS = Collections.unmodifiableSet(EnumSet.range(Kind.CONFIG_TAB, Kind.RESET_SEPARATION));

	/** The steps of the Flight simulations tab (version 3). */
	static final Set<Kind> SIMULATION_KINDS = Collections.unmodifiableSet(
			EnumSet.range(Kind.SELECT_SIMULATIONS, Kind.COLUMN_VISIBILITY));

	/** The steps of version 3: those of version 2 and the steps of the Flight simulations tab. */
	static final Set<Kind> V3_KINDS;

	/** The steps of the Design tab that version 4 adds (Milestone 5). */
	static final Set<Kind> DESIGN_KINDS = Collections.unmodifiableSet(EnumSet.range(Kind.APPEARANCE,
			Kind.EXPORT_DECALS));

	/** The steps of the design view's live 3D view that version 5 adds (Milestone 6). */
	static final Set<Kind> VIEW_KINDS = Collections.unmodifiableSet(EnumSet.range(Kind.SELECT_VIEW, Kind.NEW_WINDOW));

	/**
	 * The steps of version 5 that wait for OpenRocket's live 3D view (its render thread's frames, a pick, the camera):
	 * the tool runs them on its own thread and their Swing work on the event dispatch thread (DesignView3D).
	 */
	static final Set<Kind> OFF_EDT_KINDS = Collections.unmodifiableSet(EnumSet.of(Kind.SELECT_VIEW, Kind.CLICK_3D,
			Kind.ZOOM_LEVEL, Kind.ZOOM_TO_FIT, Kind.KEY));

	/**
	 * The steps of the analysis tools that version 6 adds (Milestone 7): every kind from Tools &gt; Custom expressions to
	 * the last of the enumeration, so that a kind appended after them is one too (AnalysisTools runs them).
	 */
	static final Set<Kind> ANALYSIS_KINDS = Collections.unmodifiableSet(EnumSet.range(Kind.CUSTOM_EXPRESSIONS,
			Kind.values()[Kind.values().length - 1]));

	/** The steps of version 4 done in the open configuration dialog (OpenRocket's real ComponentConfigDialog). */
	static final Set<Kind> CONFIG_DIALOG_KINDS = Collections.unmodifiableSet(EnumSet.of(Kind.APPEARANCE,
			Kind.ADD_CUSTOM_MATERIAL, Kind.SCALE_FIN));

	/**
	 * The steps of version 4: those of version 3 and the Design tab's of Milestone 5, but for the fin point table's
	 * and the dialog buttons' steps (editPoint, insertPoint, button), which drive the headless models of versions 1 to
	 * 3: version 4 opens OpenRocket's real configuration dialog. Its type, choose and check steps are the design
	 * information dialog's of Save as only (the session refuses them in a configuration dialog).
	 */
	static final Set<Kind> V4_KINDS;

	/** The steps of version 5: those of version 4 and the live 3D view's (Milestone 6). */
	static final Set<Kind> V5_KINDS;

	/**
	 * The steps of version 6: those of version 4 (version 6 runs on version 4's design view, without OpenRocket's live
	 * 3D view, which none of its steps needs) and the analysis tools' (Milestone 7).
	 */
	static final Set<Kind> V6_KINDS;

	static {
		EnumSet<Kind> kinds = EnumSet.allOf(Kind.class);
		kinds.removeAll(EnumSet.of(Kind.NEW, Kind.ADD, Kind.COPY, Kind.PASTE));
		kinds.removeAll(SIMULATION_KINDS);
		kinds.removeAll(DESIGN_KINDS);
		kinds.removeAll(VIEW_KINDS);
		kinds.removeAll(ANALYSIS_KINDS);
		V2_KINDS = Collections.unmodifiableSet(kinds);
		EnumSet<Kind> v3 = EnumSet.copyOf(kinds);
		v3.addAll(SIMULATION_KINDS);
		V3_KINDS = Collections.unmodifiableSet(v3);
		EnumSet<Kind> v4 = EnumSet.copyOf(v3);
		v4.addAll(DESIGN_KINDS);
		v4.removeAll(EnumSet.of(Kind.EDIT_POINT, Kind.INSERT_POINT, Kind.BUTTON));
		V4_KINDS = Collections.unmodifiableSet(v4);
		EnumSet<Kind> v5 = EnumSet.copyOf(v4);
		v5.addAll(VIEW_KINDS);
		V5_KINDS = Collections.unmodifiableSet(v5);
		EnumSet<Kind> v6 = EnumSet.copyOf(v4);
		v6.addAll(ANALYSIS_KINDS);
		V6_KINDS = Collections.unmodifiableSet(v6);
	}

	/** One element of a component path: the name of a child, and which of the children of that name. */
	record PathElement(String name, int occurrence) {
	}

	/**
	 * A click on a cell of a table of the Motors &amp; Configuration tab: its row (the configuration's place
	 * among the rocket's), the component of its column (null for the configuration column, column 0) and the
	 * key held ("ctrl" toggles the cell, "shift" extends the selection to it, null for a plain click).
	 */
	record Cell(int row, List<PathElement> column, String with) {
	}

	/**
	 * A click on a row of the simulations table (version 3): the row (the simulation's place in the document; the
	 * table is never sorted by a scenario, so its rows are in the document's order) and the key held ("ctrl"
	 * toggles the row, "shift" extends the selection to it, null for a plain click).
	 */
	record SimulationRow(int row, String with) {
	}

	/**
	 * One step of the scenario, with the members its kind uses (the others are null). Version 5's click3D: {@code target}
	 * the component path of its member "path" (null for a click on nothing), {@code with} the key held ("shift" or
	 * "ctrl", null for none), {@code doubleClick} its member "double" (true, or null for a single click); key's
	 * {@code key} ("F" or "Escape"). Version 6's moveExpression: {@code direction} ("up" or "down"); optimizationSetup:
	 * {@code edits} (the dialog's edits, in order: AnalysisTools reads them).
	 */
	record Step(int index, Kind kind, String note, List<List<PathElement>> paths, String component,
			String field, String text, String unit, String item, Boolean checked, Integer row, String column,
			String button, String file, String tab, List<Cell> cells, List<PathElement> mount, JsonObject answer,
			List<SimulationRow> rows, Boolean visible, JsonObject edit, List<PathElement> target, String with,
			Boolean doubleClick, String key, String direction, JsonArray edits) {
	}

	private final int version;
	private final String title;
	private final List<Step> steps;

	private Scenario(int version, String title, List<Step> steps) {
		this.version = version;
		this.title = title;
		this.steps = steps;
	}

	/** The schema version: 1, 2, 3, 4, 5 or 6. */
	int version() {
		return version;
	}

	String title() {
		return title;
	}

	List<Step> steps() {
		return Collections.unmodifiableList(steps);
	}

	/** Reads and checks the scenario file. */
	static Scenario read(Path file) throws IOException {
		JsonObject root = JsonParser.parseString(Files.readString(file, StandardCharsets.UTF_8)).getAsJsonObject();
		String schema = string(root, "schema");
		int version = root.has("schemaVersion") ? root.get("schemaVersion").getAsInt() : 0;
		if (!(SCHEMA_V1.equals(schema) && version == 1)
				&& !(SCHEMA_V2.equals(schema) && version >= 2 && version <= 6)) {
			throw new IllegalArgumentException(file + " is neither a " + SCHEMA_V1 + " of version 1 nor a "
					+ SCHEMA_V2 + " of version 2, 3, 4, 5 or 6");
		}
		for (String key : root.keySet()) {
			if (!Set.of("schema", "schemaVersion", "title", "steps").contains(key)) {
				throw new IllegalArgumentException(file + " has an unknown member '" + key + "'");
			}
		}
		Set<Kind> allowed = switch (version) {
			case 1 -> V1_KINDS;
			case 2 -> V2_KINDS;
			case 3 -> V3_KINDS;
			case 4 -> V4_KINDS;
			case 5 -> V5_KINDS;
			default -> V6_KINDS;
		};
		Kind first = version == 1 ? Kind.NEW : Kind.OPEN;
		List<Step> steps = new ArrayList<>();
		JsonArray array = root.getAsJsonArray("steps");
		for (int i = 0; i < array.size(); i++) {
			Step step = step(i, array.get(i).getAsJsonObject(), version);
			if (!allowed.contains(step.kind())) {
				throw new IllegalArgumentException("step " + i + " (" + step.kind().name + ") is no step of version "
						+ version);
			}
			if ((i == 0) != (step.kind() == first)) {
				throw new IllegalArgumentException("step " + i + ": the scenario starts with " + first.name
						+ ", and only there");
			}
			steps.add(step);
		}
		if (steps.isEmpty()) {
			throw new IllegalArgumentException("the scenario has no step");
		}
		return new Scenario(version, string(root, "title"), steps);
	}

	/** The members each kind of step takes (besides "step" and the optional "note"). */
	private static Set<String> membersOf(Kind kind) {
		return switch (kind) {
			case NEW, EDIT, OK, UNDO, REDO, COPY, PASTE, SAVE_AS, DELETE_CONFIGURATION, DUPLICATE_CONFIGURATION,
					DELETE_MOTOR, RESET_IGNITION, RESET_DEPLOYMENT, RESET_SEPARATION, DUPLICATE_SIMULATIONS,
					COPY_SIMULATIONS, PASTE_SIMULATIONS, SELECT_SAME_COLOR, ZOOM_TO_FIT, NEW_WINDOW, CUSTOM_EXPRESSIONS,
					CLOSE, ROCKET_OPTIMIZATION, START_OPTIMIZATION, APPLY_OPTIMIZATION -> Set.of();
			case OPEN -> Set.of("file");
			case SELECT -> Set.of("paths");
			case ADD -> Set.of("component");
			case TYPE -> Set.of("field", "text", "unit");
			case CHOOSE -> Set.of("field", "item");
			case CHECK -> Set.of("field", "checked");
			case EDIT_POINT -> Set.of("row", "column", "text", "unit");
			case INSERT_POINT -> Set.of("row");
			case BUTTON -> Set.of("button");
			case CHOOSE_FILE -> Set.of("file");
			case TAB, CONFIG_TAB -> Set.of("tab");
			case SELECT_CELLS -> Set.of("cells");
			case MOUNT_CHECK -> Set.of("mount", "checked");
			case NEW_CONFIGURATION, RENAME_CONFIGURATION, SELECT_MOTOR, SELECT_IGNITION, SELECT_DEPLOYMENT,
					SELECT_SEPARATION, NEW_SIMULATION, EDIT_SIMULATION, DELETE_SIMULATIONS, CUT_SIMULATIONS, SCALE_FIN,
					SCALE, MATERIALS, VIEW_SETTINGS, EXPORT_DECALS, GRAPHICS, NEW_EXPRESSION, LANDING_DISPERSION,
					COMPONENT_ANALYSIS -> Set.of("answer");
			case SELECT_SIMULATIONS -> Set.of("rows");
			case COLUMN_VISIBILITY -> Set.of("column", "visible");
			case APPEARANCE -> Set.of("edit");
			case ADD_CUSTOM_MATERIAL -> Set.of("field", "answer");
			case SELECT_VIEW, ZOOM_LEVEL -> Set.of("item");
			case CLICK_3D -> Set.of("path", "with", "double", "answer");
			case PAN_VIEW -> Set.of("checked");
			case KEY -> Set.of("key");
			case EDIT_EXPRESSION -> Set.of("row", "answer");
			case DELETE_EXPRESSION -> Set.of("row");
			case MOVE_EXPRESSION -> Set.of("row", "direction");
			case OPTIMIZATION_SETUP -> Set.of("edits");
		};
	}

	/**
	 * The members a step may leave out: a unit (a field without a unit selector), New Configuration's answer (no
	 * question), and the answer of Delete and Cut of simulations (no confirmation: its "Do not ask me again" was
	 * ticked before), and of version 5's click3D the key held, "double" and the answer (Scenario.click3D).
	 */
	private static boolean isOptional(Kind kind, String member) {
		return member.equals("unit") || (kind == Kind.NEW_CONFIGURATION && member.equals("answer"))
				|| ((kind == Kind.DELETE_SIMULATIONS || kind == Kind.CUT_SIMULATIONS) && member.equals("answer"))
				|| (kind == Kind.CLICK_3D && Set.of("with", "double", "answer").contains(member));
	}

	private static Step step(int index, JsonObject object, int version) {
		Kind kind = Kind.of(string(object, "step"));
		Set<String> allowed = membersOf(kind);
		for (String key : object.keySet()) {
			if (!key.equals("step") && !key.equals("note") && !allowed.contains(key)) {
				throw new IllegalArgumentException("step " + index + " (" + kind.name + ") has an unknown member '"
						+ key + "'");
			}
		}
		for (String required : allowed) {
			if (!isOptional(kind, required) && !object.has(required)) {
				throw new IllegalArgumentException("step " + index + " (" + kind.name + ") needs '" + required + "'");
			}
		}
		List<List<PathElement>> paths = null;
		if (object.has("paths")) {
			paths = new ArrayList<>();
			for (JsonElement path : object.getAsJsonArray("paths")) {
				paths.add(path(path.getAsJsonArray()));
			}
		}
		List<Cell> cells = null;
		if (object.has("cells")) {
			cells = new ArrayList<>();
			for (JsonElement cell : object.getAsJsonArray("cells")) {
				cells.add(cell(index, cell.getAsJsonObject()));
			}
			if (cells.isEmpty()) {
				throw new IllegalArgumentException("step " + index + " (" + kind.name + ") clicks no cell");
			}
		}
		JsonObject answer = null;
		if (object.has("answer")) {
			answer = object.getAsJsonObject("answer");
			if (!answer.has("button")) {
				throw new IllegalArgumentException("step " + index + " (" + kind.name + "): the answer needs 'button'");
			}
		}
		List<PathElement> target = null;
		String with = null;
		Boolean doubleClick = null;
		if (kind == Kind.CLICK_3D) {
			JsonElement path = object.get("path");
			target = path.isJsonNull() ? null : path(path.getAsJsonArray());
			with = string(object, "with");
			doubleClick = object.has("double") ? object.get("double").getAsBoolean() : null;
			click3D(index, target, with, doubleClick, answer);
		}
		String key = string(object, "key");
		if (kind == Kind.KEY && !Set.of("F", "Escape").contains(key)) {
			throw new IllegalArgumentException("step " + index + " (key): the keys are F and Escape, not " + key);
		}
		if (kind == Kind.OPTIMIZATION_SETUP && (!object.get("edits").isJsonArray()
				|| object.getAsJsonArray("edits").isEmpty())) {
			throw new IllegalArgumentException("step " + index + " (optimizationSetup): 'edits' is a list of edits, not"
					+ " empty");
		}
		String direction = string(object, "direction");
		if (kind == Kind.MOVE_EXPRESSION && !Set.of("up", "down").contains(direction)) {
			throw new IllegalArgumentException("step " + index + " (moveExpression): the direction is up or down, not "
					+ direction);
		}
		List<SimulationRow> rows = null;
		if (object.has("rows")) {
			rows = new ArrayList<>();
			for (JsonElement row : object.getAsJsonArray("rows")) {
				rows.add(simulationRow(index, row.getAsJsonObject()));
			}
		}
		String tab = string(object, "tab");
		if (tab != null) {
			Set<String> tabs = kind != Kind.TAB ? Set.of("motors", "recovery", "stages")
					: version >= 3 ? Set.of("design", "flightConfiguration", "simulations")
					: Set.of("design", "flightConfiguration");
			if (!tabs.contains(tab)) {
				throw new IllegalArgumentException("step " + index + " (" + kind.name + "): no tab '" + tab + "'");
			}
		}
		return new Step(index, kind, string(object, "note"), paths, string(object, "component"),
				string(object, "field"), string(object, "text"), string(object, "unit"), string(object, "item"),
				object.has("checked") ? object.get("checked").getAsBoolean() : null,
				object.has("row") ? object.get("row").getAsInt() : null, string(object, "column"),
				string(object, "button"), string(object, "file"), tab, cells,
				object.has("mount") ? path(object.getAsJsonArray("mount")) : null, answer, rows,
				object.has("visible") ? object.get("visible").getAsBoolean() : null,
				object.has("edit") ? object.getAsJsonObject("edit") : null, target, with, doubleClick, key, direction,
				object.has("edits") ? object.getAsJsonArray("edits") : null);
	}

	/**
	 * The form of a click on the 3D view (version 5): "with" is "shift" or "ctrl"; "double" is true (a single click
	 * leaves it out), is made on a component without a key held, and takes exactly the answer that closes the
	 * configuration dialog it opens. A click on nothing (a null path) holds no key: OpenRocket's Shift+click on nothing
	 * leaves its click pending (the scene reports no change, so GLScenePanel's pending click event is never consumed and
	 * the next change of the 3D selection delivers it to RocketPanel as a click), and its Ctrl+click on nothing clears
	 * the selection (the scene takes Ctrl, unlike Shift and Meta, as a plain click: GLScenePanel.java:636-637), where
	 * QtRocket's multi-select click on nothing changes nothing: a documented deviation of QtRocket
	 * (docs/gui-differences.md, "The design view's 3D views"), no bug.
	 */
	private static void click3D(int index, List<PathElement> target, String with, Boolean doubleClick,
			JsonObject answer) {
		String name = "step " + index + " (click3D)";
		if (with != null && !with.equals("shift") && !with.equals("ctrl")) {
			throw new IllegalArgumentException(name + ": a click is made with shift or ctrl, not " + with);
		}
		if (doubleClick != null && !doubleClick) {
			throw new IllegalArgumentException(name + ": \"double\" is true or left out");
		}
		boolean isDouble = doubleClick != null;
		if (isDouble != (answer != null)) {
			throw new IllegalArgumentException(name + ": a double click, and only one, takes the answer that closes the"
					+ " configuration dialog it opens");
		}
		if (isDouble && (with != null || target == null)) {
			throw new IllegalArgumentException(name + ": a double click is made on a component without a key held");
		}
		if (target == null && with != null) {
			throw new IllegalArgumentException(name + ": a click on nothing holds no key (" + with
					+ ": see Scenario.click3D)");
		}
	}

	/**
	 * A row of selectSimulations: {"row": n, "with": "ctrl" | "shift" (absent for a plain click)}. An empty list of
	 * rows is a click on the table below its last row, which clears the selection.
	 */
	private static SimulationRow simulationRow(int index, JsonObject object) {
		for (String key : object.keySet()) {
			if (!Set.of("row", "with").contains(key)) {
				throw new IllegalArgumentException("step " + index + ": a row has an unknown member '" + key + "'");
			}
		}
		if (!object.has("row")) {
			throw new IllegalArgumentException("step " + index + ": a row needs 'row'");
		}
		String with = string(object, "with");
		if (with != null && !with.equals("ctrl") && !with.equals("shift")) {
			throw new IllegalArgumentException("step " + index + ": a row is clicked with ctrl or shift, not " + with);
		}
		return new SimulationRow(object.get("row").getAsInt(), with);
	}

	/** A cell of selectCells: {"row": n, "column": path (absent for column 0), "with": "ctrl" | "shift" (absent)}. */
	private static Cell cell(int index, JsonObject object) {
		for (String key : object.keySet()) {
			if (!Set.of("row", "column", "with").contains(key)) {
				throw new IllegalArgumentException("step " + index + ": a cell has an unknown member '" + key + "'");
			}
		}
		if (!object.has("row")) {
			throw new IllegalArgumentException("step " + index + ": a cell needs 'row'");
		}
		String with = string(object, "with");
		if (with != null && !with.equals("ctrl") && !with.equals("shift")) {
			throw new IllegalArgumentException("step " + index + ": a cell is clicked with ctrl or shift, not " + with);
		}
		return new Cell(object.get("row").getAsInt(), object.has("column") ? path(object.getAsJsonArray("column")) : null,
				with);
	}

	/**
	 * A component path: the names from the child of the rocket (a stage) down to the component, an
	 * element being a name (the first child of that name) or {"name": ..., "occurrence": n} (the n-th
	 * child of that name, from 1). The empty path is the rocket.
	 */
	static List<PathElement> path(JsonArray array) {
		List<PathElement> path = new ArrayList<>();
		for (JsonElement element : array) {
			if (element.isJsonPrimitive()) {
				path.add(new PathElement(element.getAsString(), 1));
			} else {
				JsonObject object = element.getAsJsonObject();
				path.add(new PathElement(string(object, "name"), object.get("occurrence").getAsInt()));
			}
		}
		return path;
	}

	private static String string(JsonObject object, String key) {
		JsonElement element = object.get(key);
		return element == null || element.isJsonNull() ? null : element.getAsString();
	}
}
