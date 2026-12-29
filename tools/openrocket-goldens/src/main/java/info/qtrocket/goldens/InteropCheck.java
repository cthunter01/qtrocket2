package info.qtrocket.goldens;

import java.awt.image.BufferedImage;
import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.EnumMap;
import java.util.HexFormat;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;
import java.util.TreeSet;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import java.util.stream.Stream;
import java.util.zip.GZIPInputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

import javax.imageio.ImageIO;

import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Injector;
import com.google.inject.Key;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.appearance.DecalImage;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.Databases;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.document.StorageOptions;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.file.GeneralRocketSaver;
import info.openrocket.core.file.motor.GeneralMotorLoader;
import info.openrocket.core.logging.Warning;
import info.openrocket.core.logging.WarningSet;
import info.openrocket.core.material.Material;
import info.openrocket.core.motor.MotorDigest;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.optimization.rocketoptimization.SimulationModifier;
import info.openrocket.core.optimization.services.OptimizationServiceHelper;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preferences.DocumentPreferences;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.simulation.FlightData;
import info.openrocket.core.simulation.FlightDataBranch;
import info.openrocket.core.simulation.FlightDataType;
import info.openrocket.core.simulation.FlightEvent;
import info.openrocket.core.simulation.SimulationOptions;
import info.openrocket.core.simulation.customexpression.CustomExpression;
import info.openrocket.core.simulation.extension.SimulationExtension;
import info.openrocket.core.simulation.extension.SimulationExtensionProvider;
import info.openrocket.core.simulation.extension.example.AirStart;
import info.openrocket.core.simulation.extension.example.RollControl;
import info.openrocket.core.simulation.extension.example.StopSimulation;
import info.openrocket.core.simulation.montecarlo.MonteCarloDistribution;
import info.openrocket.core.simulation.montecarlo.MonteCarloParameter;
import info.openrocket.core.simulation.montecarlo.MonteCarloSettings;
import info.openrocket.core.simulation.montecarlo.UncertaintySpec;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.util.BuildProperties;
import info.openrocket.core.util.Config;
import info.openrocket.core.util.MathUtil;
import info.openrocket.core.util.TestRockets;
import info.openrocket.core.util.TextUtil;
import info.openrocket.swing.gui.figure3d.scene.properties.GraphicsQualitySettings;

/**
 * Section 7's interop check (README.md, "Interop check"): OpenRocket reads the design files QtRocket
 * saved (the DISABLED_ test of tests/core/goldens/ork_interop_saves_tests.cpp writes them, and the
 * GUI's saves the DISABLED_ FromScratchInteropSave of tests/gui/exit/from_scratch_exit_tests.cpp,
 * FlightConfigurationsInteropSave of tests/gui/exit/flight_configurations_exit_tests.cpp,
 * SimulationsInteropSave of tests/gui/exit/simulations_exit_tests.cpp, DesignTabInteropSave of
 * tests/gui/exit/design_tab_exit_tests.cpp, DesignView3DInteropSave of
 * tests/gui/exit/design_view_3d_exit_tests.cpp, AnalysisToolsInteropSave of
 * tests/gui/exit/analysis_tools_exit_tests.cpp, FlightDataInteropSave of
 * tests/gui/exit/flight_data_interop_tests.cpp, View3DSettingsInteropSave of
 * tests/gui/exit/view3d_settings_interop_tests.cpp, the writers of Milestone 7's analysis tools of
 * tests/gui/exit/analysis_interop_tests.cpp and Milestone 8's RockSimImportInteropSave and
 * RockSimExportInteropSave of tests/gui/exit/rocksim_interop_tests.cpp, named {@code <input>.<form>.ork}, the form
 * being {@code zip-data}, {@code zip-nodata}, {@code plain-data} or {@code plain-nodata}, and the RockSim export
 * {@code <input>.rkt}) and gets from each the design it gets from its own save of the same input.
 * <p>
 * The inputs are those of the goldens' manifest: the sixteen examples (an archive saved with the
 * document's default storage options, and plain XML without simulation data), the thirteen test
 * rockets (loaded from their re-saves; an archive), the eighteen legacy files of tests/data/ork (an
 * archive with simulation data, or plain XML with it where OpenRocket's archive fails: v1.6-apocd) and
 * the two saver-coverage documents (loaded from their re-saves; an archive); the GUI's from-scratch
 * design ({@value #GUI_INPUT}: the design QtRocket's GUI made from the scenario of
 * tests/data/goldens/gui/from-scratch and saved with Save as, an archive with the document's default
 * storage options; the input is OpenRocket's own save of the same scenario, rocket.ork there); the
 * designs of the six scenarios of the tabs ({@link #GUI_TAB_SCENARIOS}, the inputs {@code gui-<scenario>}:
 * the two of the Motors &amp; Configuration tab, the one of the Flight simulations tab, the one of the
 * Design tab, the one of the Design tab's design view in 3D and the one of the analysis tools; the design file
 * the scenario of tests/data/goldens/gui/&lt;scenario&gt; opens, changed in QtRocket's tab, its design view and its
 * dialogs as the scenario says and saved with Save as, an archive with the document's default storage options;
 * the input is OpenRocket's own save of the same scenario, rocket.ork there, with the decal images it names beside
 * it);
 * and the flights QtRocket's GUI ran
 * ({@link #GUI_RUNS}, the inputs {@code gui-run-<example>}: an example opened in QtRocket's GUI, one of its
 * simulations run there on the application's executor, saved with Save as with the simulation data; the
 * input is the example, loaded as for its own saves); and the design whose 3D document preferences QtRocket's GUI
 * set ({@value #GUI_DOCPREFS_INPUT}: the example {@value #GUI_DOCPREFS_EXAMPLE} opened in QtRocket's GUI with its 3D
 * view live, the eleven 3D preferences of {@link #GUI_DOCPREFS} set away from their defaults in View settings, saved
 * with Save as; the input is the example, loaded as for its own saves); and the examples QtRocket's GUI changed with
 * the tools of Milestone 7 ({@link #GUI_EDITS}, the inputs {@code gui-extensions}, {@code gui-run-custom-expressions},
 * {@code gui-optimized} and {@code gui-landing-dispersion}: an example opened in QtRocket's GUI, changed there through
 * its dialogs (a simulation's extensions, the custom expressions with a run of a simulation, Apply optimization, a
 * simulation's Monte Carlo settings), saved with Save as; the input
 * is the example, loaded as for its own saves and changed by OpenRocket's own API as QtRocket's GUI changed it,
 * {@link GuiEdit}); and Milestone 8's two of the RockSim format: the design QtRocket's GUI imported
 * ({@value #GUI_IMPORT_INPUT}: {@value #GUI_IMPORT_FILE} of tests/data/rkt through File &gt; Import &gt; RockSim, saved
 * with Save as; the input is the .rkt, which OpenRocket's own loader imports) and the RockSim file QtRocket's GUI
 * exported ({@value #GUI_EXPORT_INPUT}: the example {@value #GUI_EXPORT_EXAMPLE} through File &gt; Export as &gt;
 * RockSim; the input is OpenRocket's own export of that example in the goldens; its check is one of its own,
 * {@link #checkRockSimExport}). Each input is loaded in the environment of its goldens: the harness's (the examples,
 * the flights QtRocket ran, the design with the 3D preferences, the examples QtRocket's GUI changed, the RockSim file
 * it exported and the coverage documents), the legacy
 * files' ({@link GoldenDumper#legacyInjector}), the seven motors of TestRockets with no component preset
 * (the test rockets, whose motors are synthetic) or that of OpenRocket's GUI after its start-up, in which
 * tools/openrocket-gui-reference loads the saved design: without a motor and a preset for the from-scratch
 * design (the reference's version 1 bypasses both, {@link #guiInjector}), with the bundled ones for the
 * tabs' scenarios and for the RockSim design QtRocket's GUI imported (the start-up of versions 2 to 6,
 * {@link #guiTabInjector}).
 * <p>
 * Per .ork file, with Q OpenRocket's load of QtRocket's save, O its load of the input (for an example QtRocket's GUI
 * changed, {@link #GUI_EDITS}, with the same changes made by OpenRocket's own API: the reference, {@link GuiEdit})
 * and OO its load of its own save of O in the same form (the first save of a fresh load, as QtRocket's is):
 * <ul>
 * <li>the load warnings of Q are on the allow-list ({@link #ALLOWED_WARNINGS}: what QtRocket keeps by
 * a decision and OpenRocket warns about), and O gives each of them too; nothing else;</li>
 * <li>Q is no empty document: its components and simulations are those of O and OO (OpenRocket makes
 * an empty rocket, without a warning, of an archive whose first entry is not the document);</li>
 * <li>for a save with the document's default storage options, O's defaults save the simulation data
 * where QtRocket's did;</li>
 * <li>OpenRocket's re-save of Q (OpenRocketSaver, with the simulation data) is its re-save of OO, byte
 * for byte, but for the lines of {@link #ALLOWED_RESAVE_CHANGES} (decided deviations, and the statuses of
 * the simulations whose extensions QtRocket's GUI changed: OpenRocket bug 136), the ids that the
 * input does not name numbered on both sides (every id for the GUI's from-scratch design, whose
 * component ids QtRocket's GUI drew, and for the design it imported, as a RockSim file names none; for a scenario
 * of the tab, the ids that the design file it opens
 * does not name: the configurations New and Duplicate made), and the {@code <pref>} lines of {@code <docprefs>}
 * in one order on both sides (OpenRocket writes them in the order of its HashMap, which for keys of one bucket is
 * the order of the file its load read: {@link #withSortedDocprefLines}). Not the committed re-save: OpenRocket's
 * own round trip changes a design (its saver writes the warning type RecoveryHighSpeedDeployment, which its
 * loader reads as Other);</li>
 * <li>the geometry, mass and aerodynamics documents of Q, written by the harness's dumpers after the
 * re-save and the settling of the automatic dimensions as GoldenDumper writes them, are the goldens,
 * byte for byte, for an example; those of OO for a test rocket (the goldens of a test rocket describe
 * the maker's rocket, which OpenRocket's reload of its re-save changes in fourteen values: README.md,
 * "resave/rocket.ork"), and for a coverage document or a legacy file whose components have the same
 * ids in Q and OO (a loader draws the component ids of the formats 1.0 to 1.8, which store none, and
 * OpenRocket's sums follow them in the last bit; the GUI's from-scratch design has other ids than
 * OpenRocket's save of the scenario too, and the design it imported other ids than OpenRocket's import; the report
 * lists a comparison it leaves out under "not compared"), for a scenario of the tab, whose components keep the ids of
 * the file it opens, and for an example QtRocket's GUI changed (whose rocket Apply optimization changes: OO is the
 * reference);</li>
 * <li>the options of every simulation of Q are those of O (or of OO, where OpenRocket's own save
 * changes them); for an example or a test rocket also, made reproducible as the harness makes them,
 * the options and extensions of the golden simulation documents (and the harness's record of what it
 * changed, for an example); for an example QtRocket's GUI changed the options and the harness's record
 * of the golden simulation documents, and the extensions of O (the reference's);</li>
 * <li>the custom expressions of Q (each one's name, symbol, unit and expression, in order) are those of O (or of
 * OO); reported when the document has any;</li>
 * <li>the landing-dispersion settings of every simulation of Q (its Monte Carlo settings: the run count, the master
 * seed and each uncertainty's distribution and spread, bit for bit) are those of O (or of OO); reported when a
 * simulation has any;</li>
 * <li>for a design of a scenario of a tab, the simulation extensions of every simulation of Q (each one's id, name and
 * configuration, its entries' values and types in their order) are those of O (or of OO); reported when a simulation
 * has any (the other inputs compare them with the golden simulation documents or the reference,
 * {@link #checkGuiTabExtensions});</li>
 * <li>the stored flight data of every simulation of Q (summary values, warnings, every branch with
 * every value of every type bit for bit, its events) is that of O, or that of OO where OpenRocket's own
 * save changes it (a save without the data, the six decimal places a save writes, ...); but for a flight
 * QtRocket ran ({@link #GUI_RUNS}), which no OpenRocket load has: QtRocket's file holds it with its branches
 * (not the input's flight), the summary values QtRocket stored are those OpenRocket computes from the
 * branches it read (or, where the rounding of the branches to the storage precision can change one, agree
 * with the branches within it), OpenRocket's re-save of Q writes the flight's {@code <flightdata>} element as
 * QtRocket's file holds it, line for line but for the summary values of its start tag, OpenRocket's
 * reload of that re-save has the flight of Q bit for bit, and every column of its branches is one of OpenRocket's
 * built-in flight data types or, for a design with custom expressions, an expression's of Q, each expression with a
 * column ({@link #checkRunColumns}); the re-saves of Q and OO are compared without the elements of those flights;</li>
 * <li>the document preferences of Q (its {@code <docprefs>}: the design view's 2D colours, the simulation table's
 * hidden columns, ...) and its document materials are those of O (or of OO); for the design with the 3D
 * preferences ({@value #GUI_DOCPREFS_INPUT}), which no OpenRocket save holds, the document preferences are those
 * of OpenRocket's load of its own save of the input with the eleven of {@link #GUI_DOCPREFS} put through its typed
 * putters (whose document has O's and the table's; {@link DocprefsReference}: OpenRocket's loader drops the level of
 * detail, a {@code <pref>} of type "integer", from any save), each of them read back through OpenRocket's typed
 * getters (the colours with getColor(), the level of detail with getInt() as GraphicsQualitySettings.RenderQuality,
 * the flags with getBoolean()) as from that load and as the table's where that load keeps it; the {@code <pref>}
 * lines of QtRocket's file are those of OpenRocket's own save of the input with the eleven, which hold the table's
 * eleven as OpenRocket's saver writes them; and the re-saves are compared without exactly the {@code <pref>} lines
 * of the table that OpenRocket's load keeps in its re-save of Q; for a scenario of a tab, the {@code <pref>} lines
 * of QtRocket's file are those of OpenRocket's save of the scenario (the input), whatever their order, those its
 * load drops among them; and the preferences OpenRocket's load drops (a {@code <pref>} of type "integer" or
 * "double", OpenRocket bug 126) are exactly those {@link #BUG_126_DROPPED_DOCPREFS} names for the input (for the
 * design with the 3D preferences those its load of its own save with the eleven drops; for a scenario those its
 * load of the input drops, the level of detail of the scenario of the design view in 3D:
 * {@link #checkGuiTabDocprefLines});</li>
 * <li>the decal images of Q are those of O (or of OO) by name and bytes; for an archive, its entries
 * are those of OpenRocket's own archive of O in name and order, each with the same bytes (rocket.ork
 * aside, which the re-saves compare), and every thrust curve in it, {@code thrustcurves/<digest>.rse},
 * loads with a curve of its digest (MotorDigest.isDigestCompatible, as OpenRocket's MotorHandler takes
 * an embedded curve), or is allowed: a synthetic digest of TestRockets ("digest A8 test") in a test rocket,
 * or the one curve whose digest OpenRocket's RockSim writer does not keep ({@link #ALLOWED_CURVES}: an Estes
 * A10 of the bundled database); either has the bytes of OpenRocket's own archive. An archive of QtRocket's
 * GUI also holds the preview image of the design view right after the document ({@value #PREVIEW_ENTRY},
 * BasicFrame.generatePreviewImage(), plan section 12.6 E6), which OpenRocket's own archive of O lacks (its
 * core saves none: only its GUI makes one): allowed ({@link #PREVIEW_IMAGE}) when it is the second entry and
 * ImageIO reads it as a PNG image {@value #PREVIEW_WIDTH} wide and {@value #PREVIEW_MIN_HEIGHT} to
 * {@value #PREVIEW_MAX_HEIGHT} high; its pixels are never compared (they hold text).</li>
 * </ul>
 * For the RockSim file QtRocket's GUI exported, with Q OpenRocket's import of it and O its import of its own export:
 * Q loads without a warning, its components are those the goldens record of OpenRocket's import of its own export, and
 * the re-save of Q is that of O, the ids numbered and the numbers within {@value #ROCKSIM_NUMBER_TOLERANCE}
 * ({@link #checkRockSimExport}).
 * <p>
 * Prints a report on standard output, every file with what was checked, allowed, not compared and found, and
 * exits with 0 when every file passes and every allowance was used as often as {@link #EXPECTED_ALLOWANCES}
 * says, 1 otherwise and 2 on a usage error.
 * <p>
 * Usage: {@code InteropCheck --openrocket <checkout> --goldens <tests/data/goldens> --examples <data/examples>
 * --legacy <tests/data/ork> --rocksim <tests/data/rkt> --saves <directory> --work <directory>}
 */
public final class InteropCheck {

	private InteropCheck() {
	}

	/**
	 * The kinds of the inputs, by the prefixes of their names: GUI is the GUI's from-scratch design, GUI_TAB a
	 * design of a scenario of a tab (the Motors &amp; Configuration tab's, the Flight simulations tab's, the Design
	 * tab's, the Design tab's design view's in 3D, the analysis tools'), GUI_RUN an example with a flight QtRocket's
	 * GUI ran, GUI_DOCPREFS the example with the 3D document preferences QtRocket's GUI set, GUI_EDIT an example
	 * QtRocket's GUI changed with the tools of Milestone 7 ({@link GuiEdit}), GUI_IMPORT the RockSim design QtRocket's
	 * GUI imported and saved, GUI_EXPORT the RockSim file it exported.
	 */
	private enum Kind {
		EXAMPLE, TEST_ROCKET, LEGACY, COVERAGE, GUI, GUI_TAB, GUI_RUN, GUI_DOCPREFS, GUI_EDIT, GUI_IMPORT, GUI_EXPORT
	}

	/**
	 * The input of the GUI's from-scratch design, which no manifest lists: the name of QtRocket's save
	 * (FromScratchInteropSave of tests/gui/exit/from_scratch_exit_tests.cpp).
	 */
	private static final String GUI_INPUT = "gui-from-scratch";

	/** OpenRocket's save of the GUI's from-scratch scenario (tools/openrocket-gui-reference), in the goldens. */
	private static final String GUI_REFERENCE = "gui/from-scratch/rocket.ork";

	/**
	 * The scenarios of the tabs, whose designs no manifest lists either: those of the Motors &amp; Configuration
	 * tab (tools/openrocket-gui-reference's version 2, the C++ tests' kGuiTabScenarios;
	 * FlightConfigurationsInteropSave of tests/gui/exit/flight_configurations_exit_tests.cpp), that of the
	 * Flight simulations tab (version 3, kGuiSimulationsScenario; SimulationsInteropSave of
	 * tests/gui/exit/simulations_exit_tests.cpp), that of the Design tab (version 4, kGuiDesignTabScenario:
	 * appearances with decals, a custom material, Scale and Scale Fin, the design view's display settings;
	 * DesignTabInteropSave of tests/gui/exit/design_tab_exit_tests.cpp) and that of the Design tab's design view
	 * in 3D (version 5, Milestone 6, kGuiDesignView3DScenario: the design-tab-edits scenario's save opened, the 3D
	 * views chosen, clicked and zoomed, View settings' eleven 3D document preferences set, the Graphics page of the
	 * preferences; DesignView3DInteropSave of tests/gui/exit/design_view_3d_exit_tests.cpp; its save holds the 3D
	 * level of detail, which OpenRocket's load drops: {@link #BUG_126_DROPPED_DOCPREFS}) and that of the analysis
	 * tools (version 6, Milestone 7, plan section 14.6 "Interop", kGuiAnalysisToolsScenario: the design view in 3D
	 * scenario's save opened, custom expressions made, edited, moved and deleted in Tools &gt; Custom expressions,
	 * simulation extensions added, copied, configured and deleted in the settings dialog, a simulation's Monte Carlo
	 * settings set in its setup dialog without a run, the component analysis' conditions, a stability optimization
	 * run and applied in Tools &gt; Rocket optimization; AnalysisToolsInteropSave of
	 * tests/gui/exit/analysis_tools_exit_tests.cpp; its save keeps the 3D level of detail of the file it opens:
	 * {@link #BUG_126_DROPPED_DOCPREFS}; its simulations were never run, so the extensions' edits leave their status
	 * not simulated in both programs, and OpenRocket bug 136 shows in no status line). The input
	 * {@code gui-<scenario>} is QtRocket's save of the scenario against OpenRocket's,
	 * {@code gui/<scenario>/rocket.ork} in the goldens (a plain file: OpenRocket's loader reads the decal images it
	 * names, {@code decals/<file>}, from beside it, GeneralRocketLoader's decal resolution). The design file the
	 * scenario opens is the one its reference names ({@code input.file} of {@code gui/<scenario>/state.json}, with
	 * its SHA-256).
	 */
	private static final List<String> GUI_TAB_SCENARIOS = List.of("flight-configurations", "multi-stage",
			"simulations", "design-tab-edits", "design-view-3d", "analysis-tools");

	/**
	 * A flight QtRocket's GUI ran (plan section 11.6 E7, the mode for flight data QtRocket ran): the example
	 * {@code example} (an input of the manifest) opened in QtRocket's GUI, its simulations {@code simulations}
	 * (indices from 0) run with the Run button of the Flight simulations tab on the application's executor, and
	 * the design saved with Save as, with the simulation data: the input {@code input}, an archive with the
	 * simulation data (FlightDataInteropSave of tests/gui/exit/flight_data_interop_tests.cpp, whose list is
	 * kGuiFlightRuns of tests/core/goldens/GuiInteropInputs.h). OpenRocket's load of the example is the input,
	 * and the flights are compared with OpenRocket's reading of QtRocket's file, never with values of their
	 * own: a fresh flight is chaotic.
	 */
	private record GuiRun(String input, String example, Set<Integer> simulations) {
	}

	/** The flights QtRocket's GUI ran: "A simple model rocket" #1 and "Clustered motors" #1. */
	private static final List<GuiRun> GUI_RUNS = List.of(
			new GuiRun("gui-run-example-a-simple-model-rocket", "example-a-simple-model-rocket", Set.of(0)),
			new GuiRun("gui-run-example-clustered-motors", "example-clustered-motors", Set.of(0)));

	/**
	 * The design whose 3D document preferences QtRocket's GUI set (Milestone 6, plan section 13.6 E6), which no
	 * manifest lists: the example {@value #GUI_DOCPREFS_EXAMPLE} (an input of the manifest) opened with File &gt; Open
	 * in a window of QtRocket's GUI whose 3D view is live, the eleven 3D document preferences of {@link #GUI_DOCPREFS}
	 * set in its View settings (the two 3D colours with their colour buttons, the level of detail with its combo
	 * box, the eight 3D check boxes clicked), the dialog closed with OK, and the design saved with Save as with the
	 * storage option the chooser offers (View3DSettingsInteropSave of tests/gui/exit/view3d_settings_interop_tests.cpp,
	 * whose input, example and table are kGuiDocprefsInput, kGuiDocprefsExample and kGuiDocprefs of
	 * tests/core/goldens/GuiInteropInputs.h). OpenRocket's load of the example is the input, in the harness's
	 * environment, as for a flight QtRocket ran: no OpenRocket save holds these preferences, so the expected ones are
	 * those OpenRocket gets from its own save of the input with the table's put through its typed putters
	 * ({@link DocprefsReference}).
	 */
	private static final String GUI_DOCPREFS_INPUT = "gui-3d-docprefs";

	/** The example of {@link #GUI_DOCPREFS_INPUT}, an input of the manifest: "A simple model rocket". */
	private static final String GUI_DOCPREFS_EXAMPLE = "example-a-simple-model-rocket";

	/**
	 * A 3D document preference of {@link #GUI_DOCPREFS}: its key, how OpenRocket reads it ({@code kind}:
	 * {@value #DOCPREF_COLOR}, DocumentPreferences.getColor(), stored as the string "R,G,B";
	 * {@value #DOCPREF_QUALITY}, getInt() as GraphicsQualitySettings.RenderQuality,
	 * Figure3DPreferences.getRenderQuality(), stored as the integer of the constant's ordinal;
	 * {@value #DOCPREF_BOOLEAN}, getBoolean(), stored as a boolean) and its value as the table writes it ("R,G,B",
	 * the RenderQuality constant's name, "true" or "false").
	 */
	private record GuiDocpref(String key, String kind, String value) {
	}

	/** The kinds of a {@link GuiDocpref}. */
	private static final String DOCPREF_COLOR = "color";
	private static final String DOCPREF_QUALITY = "quality";
	private static final String DOCPREF_BOOLEAN = "boolean";

	/**
	 * The eleven 3D document preferences of {@link #GUI_DOCPREFS_INPUT} (DocumentPreferences.PREF_3D_BACKGROUND_COLOR
	 * to PREF_3D_CARET_SCALE_WITH_VIEW, in their order there), each away from its default (the theme's colours, which
	 * no design stores; Figure3DPreferences' application defaults: HIGH, the shadows, the ambient occlusion, the
	 * origin axes, the light visualizers, the rotation pivot and the caret scaling off, the surface roughness and the
	 * rocket's rotation on drag on), so that View settings stores each one (Figure3DPreferences.saveToDocument()
	 * removes a value equal to the default). The C++ tests' kGuiDocprefs of tests/core/goldens/GuiInteropInputs.h is
	 * the same table (gui_interop_inputs_tests.cpp holds them equal, reading the string literals here).
	 */
	private static final List<GuiDocpref> GUI_DOCPREFS = List.of(
			new GuiDocpref("RocketPanel.3DBackgroundColor", "color", "32,48,64"),
			new GuiDocpref("RocketPanel.3DTextColor", "color", "240,200,40"),
			new GuiDocpref("RocketPanel.3DRenderQuality", "quality", "MEDIUM"),
			new GuiDocpref("RocketPanel.3DShadowsEnabled", "boolean", "true"),
			new GuiDocpref("RocketPanel.3DAmbientOcclusionEnabled", "boolean", "true"),
			new GuiDocpref("RocketPanel.3DRoughnessBumpEnabled", "boolean", "false"),
			new GuiDocpref("RocketPanel.3DOriginAxesVisible", "boolean", "true"),
			new GuiDocpref("RocketPanel.3DLightVisualizersVisible", "boolean", "true"),
			new GuiDocpref("RocketPanel.3DCameraPointOfInterestVisible", "boolean", "true"),
			new GuiDocpref("RocketPanel.3DRotateRocketOnDrag", "boolean", "false"),
			new GuiDocpref("RocketPanel.3DCaretScaleWithView", "boolean", "true"));

	/** OpenRocket's keys of the 3D document preferences, in their order (DocumentPreferences.java:36-47). */
	private static final List<String> DOCUMENT_3D_KEYS = List.of(DocumentPreferences.PREF_3D_BACKGROUND_COLOR,
			DocumentPreferences.PREF_3D_TEXT_COLOR, DocumentPreferences.PREF_3D_RENDER_QUALITY,
			DocumentPreferences.PREF_3D_SHADOWS_ENABLED, DocumentPreferences.PREF_3D_AMBIENT_OCCLUSION_ENABLED,
			DocumentPreferences.PREF_3D_ROUGHNESS_BUMP_ENABLED, DocumentPreferences.PREF_3D_ORIGIN_AXES_VISIBLE,
			DocumentPreferences.PREF_3D_LIGHT_VISUALIZERS_VISIBLE,
			DocumentPreferences.PREF_3D_CAMERA_POINT_OF_INTEREST_VISIBLE,
			DocumentPreferences.PREF_3D_ROTATE_ROCKET_ON_DRAG, DocumentPreferences.PREF_3D_CARET_SCALE_WITH_VIEW);

	/**
	 * The document preferences OpenRocket's load drops from a GUI save, by input, which QtRocket's file holds
	 * (OpenRocket bug 126, which QtRocket fixes: OpenRocket's loader drops every {@code <pref>} of type "integer" or
	 * "double", EntryHelper.getValueFromEntry() reading "boolean", "string", "number" and "list" alone, so that
	 * DocumentPreferencesHandler.closeElement() returns at its null, although its saver writes a document's integers
	 * and doubles with these types; a design's 3D level of detail, RocketPanel.3DRenderQuality, an integer
	 * (Figure3DPreferences.saveToDocument() puts it with putInt()), is lost whenever OpenRocket opens a file, its own
	 * saves included; QtRocket's DocumentPreferencesHandler reads both types). The level of detail of the design with
	 * the 3D preferences ({@value #GUI_DOCPREFS_INPUT}, {@link DocprefsReference}), of the scenario of the design
	 * view in 3D ({@code gui-design-view-3d}: OpenRocket's save of the scenario holds it, its load of that save and of
	 * QtRocket's drops it, {@link #checkGuiTabDocprefLines}) and of the scenario of the analysis tools
	 * ({@code gui-analysis-tools}, which opens the design view in 3D scenario's save: the reference tool's fix of bug
	 * 126 at File &gt; Open keeps it in OpenRocket's save of the scenario, its load of that save and of QtRocket's
	 * drops it). A preference OpenRocket's load drops that the table does not name for the input, or one it names that
	 * the load keeps, fails the check: the table cannot hide a new case.
	 */
	private static final Map<String, List<String>> BUG_126_DROPPED_DOCPREFS = Map.of(GUI_DOCPREFS_INPUT,
			List.of(DocumentPreferences.PREF_3D_RENDER_QUALITY), "gui-design-view-3d",
			List.of(DocumentPreferences.PREF_3D_RENDER_QUALITY), "gui-analysis-tools",
			List.of(DocumentPreferences.PREF_3D_RENDER_QUALITY));

	/**
	 * What OpenRocket's own API makes of its load of an example to give the design QtRocket's GUI made of it (the
	 * reference of a {@link GuiEdit}): the change is made on {@code document}, OpenRocket's load of the example, before
	 * the check describes or saves it; {@code a} names the goldens it may read.
	 */
	@FunctionalInterface
	private interface ReferenceEdit {
		void apply(Arguments a, OpenRocketDocument document) throws Exception;
	}

	/**
	 * An example QtRocket's GUI changed with the tools of Milestone 7 (plan section 14.6, "Interop"), which no manifest
	 * lists: the example {@code example} (an input of the manifest) opened with File &gt; Open in QtRocket's GUI (an
	 * application of the test's own, ApplicationSession), changed there through the dialogs a user changes it with,
	 * the simulations {@code ran} (indices from 0; none for most) run with the Run button of the Flight simulations tab
	 * on the application's executor, and the design saved with Save as with the storage option the chooser offers:
	 * the input {@code input} (the writers of tests/gui/exit/analysis_interop_tests.cpp, whose list is kGuiEdits of
	 * tests/core/goldens/GuiInteropInputs.h). The input is the example, loaded as for its own saves, in the harness's
	 * environment, and changed by {@code edit} as QtRocket's GUI changed it, through OpenRocket's own API (what
	 * OpenRocket's dialogs call): O of the check is that reference, OO OpenRocket's load of its own save of it, and
	 * every check of an example's save applies, the flights of {@code ran} checked as those of a flight QtRocket ran
	 * ({@link #checkRunFlights}). Its dumps are compared with OO's (the reference's design), its simulations' options
	 * and the harness's record with the example's golden simulation documents and their extensions with O's.
	 */
	private record GuiEdit(String input, String example, Set<Integer> ran, ReferenceEdit edit) {
	}

	/**
	 * The examples QtRocket's GUI changed (Milestone 7): a simulation's extensions in the Simulation options tab
	 * ({@link #extensionsEdit}), the custom expressions of Tools &gt; Custom expressions with a run of the first
	 * simulation ({@link #customExpressionsEdit}), a stability optimization applied with Apply optimization
	 * ({@link #optimizedEdit}) and the Monte Carlo settings of the first simulation set in its setup dialog and kept
	 * with Close ({@link #landingDispersionEdit}).
	 */
	private static final List<GuiEdit> GUI_EDITS = List.of(
			new GuiEdit("gui-extensions", "example-simulation-extensions", Set.of(), InteropCheck::extensionsEdit),
			new GuiEdit("gui-run-custom-expressions", "example-a-simple-model-rocket", Set.of(0),
					InteropCheck::customExpressionsEdit),
			new GuiEdit("gui-optimized", "example-a-simple-model-rocket", Set.of(), InteropCheck::optimizedEdit),
			new GuiEdit("gui-landing-dispersion", "example-a-simple-model-rocket", Set.of(),
					InteropCheck::landingDispersionEdit));

	/**
	 * A custom expression of {@link #GUI_CUSTOM_EXPRESSIONS}: its name, symbol, unit and expression, as the builder's
	 * fields were typed.
	 */
	private record GuiExpression(String name, String symbol, String unit, String expression) {
	}

	/**
	 * The custom expressions QtRocket's GUI made for {@code gui-run-custom-expressions}, in their order (New expression
	 * of Tools &gt; Custom expressions, each typed into the Expression Builder and OK): each with a symbol of its own,
	 * none of them the name of one of OpenRocket's flight data types (its loader finds a type by its name before it
	 * looks at the custom expressions), no text with a character XML escapes (OpenRocketSaver writes them as they are);
	 * the second an expression of the first, the last a mean over a range. The C++ tests' kGuiCustomExpressions of
	 * tests/core/goldens/GuiInteropInputs.h is the same table (gui_interop_inputs_tests.cpp holds them equal, reading
	 * the string literals here).
	 */
	private static final List<GuiExpression> GUI_CUSTOM_EXPRESSIONS = List.of(
			new GuiExpression("Interop altitude", "qtrIopH", "m", "h"),
			new GuiExpression("Interop doubled altitude", "qtrIopTwiceH", "m", "qtrIopH*2"),
			new GuiExpression("Interop kinetic energy", "qtrIopEk", "J", ".5*m*Vt^2"),
			new GuiExpression("Interop mean altitude", "qtrIopMeanH", "m", "mean(h[0:t])"));

	/**
	 * The case of the optimizer goldens (tests/data/goldens/analysis/optimizer/&lt;case&gt;.json, OpenRocket's own run of
	 * its optimizer, tools/openrocket-analysis) whose optimization QtRocket's GUI ran and applied for
	 * {@code gui-optimized}: "A simple model rocket", the fin height and the nose cone length for a stability of 2 cal,
	 * at least 1 cal (the multidirectional search). The C++ tests' kGuiOptimizedCase of
	 * tests/core/goldens/GuiInteropInputs.h (gui_interop_inputs_tests.cpp holds them equal).
	 */
	private static final String GUI_OPTIMIZED_CASE = "seek-2-cal-fin-height-nose-length";

	/**
	 * The changes QtRocket's GUI made to "Simulation extensions" for {@code gui-extensions} (ExtensionsInteropSave of
	 * tests/gui/exit/analysis_interop_tests.cpp, each session a settings dialog of its own, opened with the Flight
	 * simulations tab's Edit and closed with OK), made as OpenRocket's Simulation options tab makes them
	 * (SimulationOptionsPanel: a configurator's field sets the extension's value through its DoubleModel or IntegerModel,
	 * in the unit typed; "Copy extension" adds a clone of the extension, "Add extension" the instance of its provider,
	 * Delete removes it):
	 * <ol>
	 * <li>the third simulation ("Roll control + air-start"): its Air-start configured, the launch altitude 250 m, and
	 * its Roll Control configured, the desired roll rate -20 &deg;/s;</li>
	 * <li>the first ("No controlling"): "Copy extension" of the third's Air-start, its configurator closed;</li>
	 * <li>the second ("Active roll control"): its Roll Control deleted, and "Add extension" of a Stop Simulation, whose
	 * configurator's stop time is typed as 5 s.</li>
	 * </ol>
	 * QtRocket's simulations whose extensions changed are outdated (OpenRocket bug 136), OpenRocket's stay loaded:
	 * the allowed change of the re-saves' status lines.
	 */
	private static void extensionsEdit(Arguments a, OpenRocketDocument document) {
		Simulation third = document.getSimulation(2);
		AirStart airStart = (AirStart) third.getSimulationExtensions().get(1);
		airStart.setLaunchAltitude(UnitGroup.UNITS_DISTANCE.getUnit("m").fromUnit(250));
		RollControl rollControl = (RollControl) third.getSimulationExtensions().get(0);
		rollControl.setSetPoint(UnitGroup.UNITS_ROLL.getUnit("\u00b0/s").fromUnit(-20));
		document.getSimulation(0).getSimulationExtensions().add(airStart.clone());
		Simulation second = document.getSimulation(1);
		second.getSimulationExtensions().remove(0);
		StopSimulation stop = (StopSimulation) newExtension(STOP_SIMULATION_ID);
		stop.setStopTime(5);
		second.getSimulationExtensions().add(stop);
	}

	/** The id of the Stop Simulation extension (StopSimulationProvider's). */
	private static final String STOP_SIMULATION_ID = StopSimulation.class.getName();

	/**
	 * A new extension of the id {@code id}, as "Add extension" makes it: the instance of the provider that offers the
	 * id (SimulationExtensionProvider.getInstance()).
	 */
	private static SimulationExtension newExtension(String id) {
		Set<SimulationExtensionProvider> providers = Application.getInjector()
				.getInstance(new Key<Set<SimulationExtensionProvider>>() {
				});
		for (SimulationExtensionProvider provider : providers) {
			if (provider.getIds().contains(id)) {
				return provider.getInstance(id);
			}
		}
		throw new IllegalStateException("no provider of the simulation extension " + id);
	}

	/**
	 * The custom expressions QtRocket's GUI made for {@code gui-run-custom-expressions}: those of
	 * {@link #GUI_CUSTOM_EXPRESSIONS}, in order, each added as the Expression Builder's OK adds a new one
	 * (CustomExpression.addToDocument(), OpenRocketDocument.addCustomExpression()). The run of the first simulation is
	 * QtRocket's (the flight is compared with OpenRocket's reading of QtRocket's file, {@link #checkRunFlights}).
	 */
	private static void customExpressionsEdit(Arguments a, OpenRocketDocument document) {
		for (GuiExpression expression : GUI_CUSTOM_EXPRESSIONS) {
			document.addCustomExpression(new CustomExpression(document, expression.name(), expression.symbol(),
					expression.unit(), expression.expression()));
		}
	}

	/**
	 * The optimization QtRocket's GUI applied for {@code gui-optimized} (Tools &gt; Rocket optimization: the modifiers
	 * of the case {@link #GUI_OPTIMIZED_CASE} added through the tree, its parameter, goal and stability limit chosen,
	 * Start, the run to its end, Apply optimization), as OpenRocket's own run of the same case leaves its design
	 * (GeneralOptimizationDialog: every step modifies the working copy's simulation to the step's new point,
	 * selectedModifiers.get(i).modify(sim, newPoint.get(i)), and applyDesign() moves the working copy's components
	 * into the design): each modifier of the case (OptimizationServiceHelper.getSimulationModifiers() of the design,
	 * found by its component's path and its name, initialize()d on the case's simulation, whose range is the case's)
	 * modifies the design's simulation to the coordinate of OpenRocket's optimum (the case's result, the point of its
	 * last step).
	 */
	private static void optimizedEdit(Arguments a, OpenRocketDocument document) throws Exception {
		Path file = a.goldens.resolve("analysis").resolve("optimizer").resolve(GUI_OPTIMIZED_CASE + ".json");
		JsonObject golden = JsonParser.parseString(Files.readString(file)).getAsJsonObject();
		Simulation simulation = document.getSimulation(golden.getAsJsonObject("simulation").get("index").getAsInt());
		JsonArray modifiers = golden.getAsJsonArray("modifiers");
		JsonArray optimum = golden.getAsJsonObject("result").getAsJsonArray("optimum");
		if (modifiers.size() != optimum.size()) {
			throw new IllegalStateException(file + ": " + modifiers.size() + " modifiers, an optimum of "
					+ optimum.size() + " coordinates");
		}
		List<SimulationModifier> all = new ArrayList<>(OptimizationServiceHelper.getSimulationModifiers(document));
		for (int i = 0; i < modifiers.size(); i++) {
			JsonObject wanted = modifiers.get(i).getAsJsonObject();
			RocketComponent component = componentAtPath(document.getRocket(), wanted.get("path").getAsString());
			SimulationModifier modifier = null;
			for (SimulationModifier candidate : all) {
				if (candidate.getRelatedObject() == component
						&& candidate.getName().equals(wanted.get("name").getAsString())) {
					modifier = candidate;
				}
			}
			if (modifier == null) {
				throw new IllegalStateException(file + ": no modifier " + wanted.get("name").getAsString() + " of "
						+ component.getName());
			}
			modifier.initialize(simulation);
			if (modifier.getMinValue() != wanted.get("min").getAsDouble()
					|| modifier.getMaxValue() != wanted.get("max").getAsDouble()) {
				throw new IllegalStateException(file + ": the range of " + modifier.getName() + " is ["
						+ modifier.getMinValue() + ", " + modifier.getMaxValue() + "], not the case's");
			}
			modifier.modify(simulation, optimum.get(i).getAsDouble());
		}
	}

	/** The component at {@code path} of {@code rocket} ("/0/1/4": the child indices from the rocket down). */
	private static RocketComponent componentAtPath(Rocket rocket, String path) {
		RocketComponent component = rocket;
		for (String index : path.substring(1).split("/", -1)) {
			if (!index.isEmpty()) {
				component = component.getChild(Integer.parseInt(index));
			}
		}
		return component;
	}

	/**
	 * A row of the Monte Carlo setup dialog's parameter table that QtRocket's GUI changed for
	 * {@code gui-landing-dispersion}: the row of the parameter {@code parameter} (MonteCarloParameter's constant), its
	 * distribution chosen as {@code distribution} (MonteCarloDistribution's constant; the row's shown one, NORMAL, when
	 * it is not changed) and its spread typed as {@code spread} in the row's unit (the default unit of its unit group),
	 * as Java's Double reads it; an empty {@code spread} is not typed (the row keeps its default spread).
	 */
	private record GuiSpread(String parameter, String distribution, String spread) {
	}

	/**
	 * The run count QtRocket's GUI typed into the Monte Carlo setup dialog for {@code gui-landing-dispersion} (its
	 * "Dispersed runs" spinner). The C++ tests' kGuiLandingDispersionRuns of tests/core/goldens/GuiInteropInputs.h
	 * (gui_interop_inputs_tests.cpp holds them equal).
	 */
	private static final String GUI_LANDING_DISPERSION_RUNS = "250";

	/**
	 * The master seed QtRocket's GUI typed into the Monte Carlo setup dialog for {@code gui-landing-dispersion} (its
	 * "Master seed" field, which Integer.parseInt(text.trim()) reads): a negative one. The C++ tests'
	 * kGuiLandingDispersionSeed.
	 */
	private static final String GUI_LANDING_DISPERSION_SEED = "-271828";

	/**
	 * The rows QtRocket's GUI changed in the Monte Carlo setup dialog for {@code gui-landing-dispersion}, in the
	 * table's order: the wind speed uniform, 2.5 m/s; the wind direction 15&deg;; the air density fixed (a spread of
	 * 0, which leaves it out of the settings); the total mass log-normal, 3 %; the axial CG uniform, 7.5 mm; the thrust
	 * log-normal with its default spread; the deployment delay uniform, 0.25 s. The other rows keep their defaults
	 * (normal, the default spreads). The C++ tests' kGuiLandingDispersionSpreads (gui_interop_inputs_tests.cpp holds
	 * them equal).
	 */
	private static final List<GuiSpread> GUI_LANDING_DISPERSION_SPREADS = List.of(
			new GuiSpread("WIND_SPEED", "UNIFORM", "2.5"),
			new GuiSpread("WIND_DIRECTION", "NORMAL", "15"),
			new GuiSpread("AIR_DENSITY", "NORMAL", "0"),
			new GuiSpread("TOTAL_MASS", "LOG_NORMAL", "3"),
			new GuiSpread("CG_AXIAL", "UNIFORM", "7.5"),
			new GuiSpread("THRUST", "LOG_NORMAL", ""),
			new GuiSpread("DEPLOYMENT_DELAY", "UNIFORM", "0.25"));

	/**
	 * The default spread of each parameter in SI units, and the unit group of its row, as the Monte Carlo setup
	 * dialog's createParameterRows() has them (swing gui/simulation/LandingDispersionDialog.java:548-579: the
	 * dialog is a Swing class, which the harness does not compile).
	 */
	private record DispersionRow(MonteCarloParameter parameter, UnitGroup unitGroup, double defaultSpread) {
	}

	/** The rows of the Monte Carlo setup dialog's parameter table, in its order (createParameterRows()). */
	private static final List<DispersionRow> DISPERSION_ROWS = List.of(
			new DispersionRow(MonteCarloParameter.WIND_SPEED, UnitGroup.UNITS_WINDSPEED, 1),
			new DispersionRow(MonteCarloParameter.WIND_DIRECTION, UnitGroup.UNITS_ANGLE, Math.toRadians(10)),
			new DispersionRow(MonteCarloParameter.AIR_DENSITY, UnitGroup.UNITS_RELATIVE, 0.02),
			new DispersionRow(MonteCarloParameter.LAUNCH_GUIDE_ANGLE, UnitGroup.UNITS_ANGLE, Math.toRadians(1)),
			new DispersionRow(MonteCarloParameter.LAUNCH_GUIDE_DIRECTION, UnitGroup.UNITS_ANGLE, Math.toRadians(5)),
			new DispersionRow(MonteCarloParameter.TOTAL_MASS, UnitGroup.UNITS_RELATIVE, 0.02),
			new DispersionRow(MonteCarloParameter.CG_AXIAL, UnitGroup.UNITS_MOTOR_DIMENSIONS, 0.005),
			new DispersionRow(MonteCarloParameter.AXIAL_DRAG, UnitGroup.UNITS_RELATIVE, 0.10),
			new DispersionRow(MonteCarloParameter.NORMAL_FORCE, UnitGroup.UNITS_RELATIVE, 0.10),
			new DispersionRow(MonteCarloParameter.THRUST, UnitGroup.UNITS_RELATIVE, 0.05),
			new DispersionRow(MonteCarloParameter.IGNITION_DELAY, UnitGroup.UNITS_SHORT_TIME, 0.1),
			new DispersionRow(MonteCarloParameter.RECOVERY_DRAG, UnitGroup.UNITS_RELATIVE, 0.15),
			new DispersionRow(MonteCarloParameter.DEPLOYMENT_DELAY, UnitGroup.UNITS_SHORT_TIME, 0.5));

	/**
	 * The Monte Carlo settings QtRocket's GUI set for {@code gui-landing-dispersion} (LandingDispersionInteropSave of
	 * tests/gui/exit/analysis_interop_tests.cpp: the Flight simulations tab's Monte Carlo button for the first
	 * simulation, the run count {@link #GUI_LANDING_DISPERSION_RUNS} and the seed {@link #GUI_LANDING_DISPERSION_SEED}
	 * typed, the rows of {@link #GUI_LANDING_DISPERSION_SPREADS} changed in the parameter table, Close), as
	 * OpenRocket's own dialog makes them and Close keeps them: each row's spread in its unit (the default unit of its
	 * group, {@code unit.toUnit()} of its SI default; createParameterRows() and row(),
	 * LandingDispersionDialog.java:548-590), a typed one as Java's Double reads it (JTable's number editor; the table
	 * model's setValueAt()), then the settings built as buildSettings() builds them (:390-416: the run count, the seed
	 * through Integer.parseInt(text.trim()), every row's distribution with its spread times its unit's multiplier, a
	 * spread of 0 leaving the parameter out) and saved into the simulation as Close's persistSettings() saves them
	 * (Simulation.setLandingDispersionSettings(): its status unchanged). The thread count, which no file stores, is
	 * 1. The analysis never runs.
	 */
	private static void landingDispersionEdit(Arguments a, OpenRocketDocument document) {
		Map<MonteCarloParameter, GuiSpread> typed = new EnumMap<>(MonteCarloParameter.class);
		for (GuiSpread spread : GUI_LANDING_DISPERSION_SPREADS) {
			if (typed.put(MonteCarloParameter.valueOf(spread.parameter()), spread) != null) {
				throw new IllegalStateException("GUI_LANDING_DISPERSION_SPREADS names " + spread.parameter() + " twice");
			}
		}
		MonteCarloSettings.Builder builder = MonteCarloSettings.builder()
				.runCount(Integer.parseInt(GUI_LANDING_DISPERSION_RUNS))
				.seed(Integer.parseInt(GUI_LANDING_DISPERSION_SEED.trim()))
				.threadCount(1);
		for (DispersionRow row : DISPERSION_ROWS) {
			Unit unit = row.unitGroup().getDefaultUnit();
			MonteCarloDistribution distribution = MonteCarloDistribution.NORMAL;
			double spread = unit.toUnit(row.defaultSpread());
			GuiSpread change = typed.remove(row.parameter());
			if (change != null) {
				distribution = MonteCarloDistribution.valueOf(change.distribution());
				if (!change.spread().isEmpty()) {
					spread = Double.parseDouble(change.spread());
				}
			}
			builder.uncertainty(row.parameter(), distribution, spread * unit.getMultiplier());
		}
		if (!typed.isEmpty()) {
			throw new IllegalStateException("no row of the setup dialog for " + typed.keySet());
		}
		document.getSimulation(0).setLandingDispersionSettings(builder.build());
	}

	/**
	 * The RockSim design QtRocket's GUI imported (Milestone 8): {@value #GUI_IMPORT_FILE} opened with File &gt; Import
	 * &gt; RockSim and saved with Save as, an archive without simulation data (RockSimImportInteropSave of
	 * tests/gui/exit/rocksim_interop_tests.cpp, whose constants are kGuiRockSimImportInput and kGuiRockSimImportFile of
	 * tests/core/goldens/GuiInteropInputs.h). OpenRocket's own import of the file is the input. A RockSim file names no
	 * id, so both loaders draw every one.
	 */
	private static final String GUI_IMPORT_INPUT = "gui-rocksim-import";

	/**
	 * The RockSim file of {@link #GUI_IMPORT_INPUT} in tests/data/rkt, a source of the manifest's {@code rocksim}
	 * entries: 30 components, two launch lugs among them, imported without a warning, and with nothing that QtRocket's
	 * fixes of OpenRocket's import (bugs 173 to 179, 204 to 207, 221, 261, 262 and 264) would change: both programs
	 * import one design.
	 */
	private static final String GUI_IMPORT_FILE = "apocdecals.rkt";

	/**
	 * The RockSim file QtRocket's GUI exported (Milestone 8): the example {@value #GUI_EXPORT_EXAMPLE} opened with
	 * File &gt; Open and exported with File &gt; Export as &gt; RockSim, {@code gui-rocksim-export.rkt}, the one file of
	 * the check that is no .ork (RockSimExportInteropSave of tests/gui/exit/rocksim_interop_tests.cpp, whose constants
	 * are kGuiRockSimExportInput and kGuiRockSimExportExample of tests/core/goldens/GuiInteropInputs.h).
	 */
	private static final String GUI_EXPORT_INPUT = "gui-rocksim-export";

	/**
	 * The example of {@link #GUI_EXPORT_INPUT}, an input of the manifest and of the rocksim-export goldens
	 * (tools/openrocket-interchange): three stages and two launch lugs, exported without a warning, and OpenRocket
	 * imports its export without one.
	 */
	private static final String GUI_EXPORT_EXAMPLE = "example-three-stage-low-power-rocket";

	/** The directory of the RockSim export goldens in the goldens, one directory per design. */
	private static final String ROCKSIM_EXPORT_GOLDENS = "interchange/rocksim-export";

	/** The name of the RockSim export of a design in its directory of {@link #ROCKSIM_EXPORT_GOLDENS}. */
	private static final String ROCKSIM_EXPORT_FILE = "export.rkt";

	/** What ends the name of a RockSim file among the saves. */
	private static final String ROCKSIM_SUFFIX = ".rkt";

	/**
	 * How far, relative to the larger or absolute, a number of the re-save of QtRocket's RockSim export may be from
	 * that of OpenRocket's: Java's mathematical functions and those of the C++ library differ in the last bits (the
	 * C++ golden tests compare the texts of the exports within the same relative tolerance).
	 */
	private static final double ROCKSIM_NUMBER_TOLERANCE = 1e-9;

	/**
	 * An input of the manifest, or a design of the GUI: what OpenRocket loads as the input ({@code source}),
	 * the golden simulation documents of an example or a test rocket ({@code simulations}, relative to the
	 * goldens; an example's for a flight QtRocket ran), the failure of OpenRocket's archive of a legacy file
	 * ({@code archiveError}, or null), for a scenario of a tab the design file it opens ({@code opened}, whose
	 * ids the saves keep; null otherwise), the example whose goldens describe the design ({@code example}: an
	 * example's own name, the example of a flight QtRocket ran, of an example QtRocket's GUI changed or of the one it
	 * exported as RockSim; null otherwise), the simulations QtRocket ran ({@code ran}: those of a flight QtRocket ran
	 * or of an example QtRocket's GUI changed, empty otherwise) and, for an example QtRocket's GUI changed, what
	 * OpenRocket's API makes of the input's load to give the reference ({@code edit}, {@link GuiEdit}; null
	 * otherwise).
	 */
	private record Input(String name, Kind kind, Path source, List<String> simulations, String archiveError,
			Path opened, String example, Set<Integer> ran, ReferenceEdit edit) {
	}

	/** How QtRocket saved a file: as an .ork archive or as plain XML, with the simulation data or without. */
	private record Form(boolean archive, boolean withData) {
		String label() {
			return (archive ? "zip" : "plain") + (withData ? "-data" : "-nodata");
		}

		static Form parse(String label) {
			for (boolean archive : new boolean[] { true, false }) {
				for (boolean withData : new boolean[] { true, false }) {
					Form form = new Form(archive, withData);
					if (form.label().equals(label)) {
						return form;
					}
				}
			}
			return null;
		}
	}

	/** A warning OpenRocket gives for what QtRocket keeps by a decision. */
	private record AllowedWarning(String prefix, String suffix, String name, String decision) {
		boolean matches(String text) {
			return text.startsWith(prefix) && text.endsWith(suffix);
		}
	}

	/**
	 * The load warnings a QtRocket save may give in OpenRocket, each only where OpenRocket's load of the
	 * input gives the same warning.
	 */
	private static final List<AllowedWarning> ALLOWED_WARNINGS = List.of(
			new AllowedWarning("Simulation extension with id '", "' not found.", "D11 and L10",
					"decisions D11 and L10: QtRocket keeps a simulation extension whose id no provider knows, with "
							+ "its configuration, and writes it back; OpenRocket drops it with this warning"),
			new AllowedWarning("No matching ComponentPreset for component ", "", "U8",
					"decision U8: QtRocket keeps a <preset> reference that its presets cannot resolve and writes "
							+ "it back; OpenRocket, without that preset too, forgets it with this warning"));

	/** A line of OpenRocket's re-save of QtRocket's save that differs from its re-save of its own save. */
	private record AllowedChange(String input, String ownLine, String qtRocketLine, String name, String decision) {
	}

	/** The short name of the allowance of the statuses of OpenRocket bug 136. */
	private static final String BUG_136 = "bug 136";

	/**
	 * The differences of the re-saves that a decided deviation or a fixed OpenRocket bug makes (the lines without
	 * indentation).
	 */
	private static final List<AllowedChange> ALLOWED_RESAVE_CHANGES = List.of(
			new AllowedChange("legacy-v1-7-simulation-extensions-and-scripting",
					"<entry key=\"enabled\" type=\"boolean\">true</entry>",
					"<entry key=\"enabled\" type=\"boolean\">false</entry>", "D1 and E4",
					"decisions D1 and E4: QtRocket runs no script and disables every enabled script with code on "
							+ "load, the roll control script OpenRocket trusts by its hash included, so its save "
							+ "writes it disabled"),
			new AllowedChange("gui-extensions", "<simulation status=\"loaded\">",
					"<simulation status=\"outdated\">", BUG_136,
					"OpenRocket bug 136, which QtRocket fixes: a simulation whose extensions changed is out of date "
							+ "(Simulation::notifyExtensionsChanged(), its record's SimulationExtensionSnapshot), "
							+ "so QtRocket's save writes it outdated; OpenRocket's Simulation.getStatus() compares the "
							+ "options and the configuration alone, so its simulation stays loaded"));

	/** A thrust curve of an archive whose digest OpenRocket's RockSim writer does not keep. */
	private record AllowedCurve(String input, String entry) {
	}

	/**
	 * The thrust curves of the archives of other inputs than the test rockets that load with a curve of another
	 * digest, in OpenRocket's own archive too: the RockSim text of the bundled database's Estes A10 of this digest
	 * reads back as a curve of the digest 6c22c2c6a938ec433d9e0208c31f4476 (OpenRocket's loader takes the database
	 * motor of the digest first and never reads the entry).
	 */
	private static final List<AllowedCurve> ALLOWED_CURVES = List.of(new AllowedCurve(
			"example-pods-powered-with-recovery-deployment", "thrustcurves/e5b53def203dd437ebf0d67846f6cd3b.rse"));

	/** The short name of the allowance of a synthetic digest of TestRockets. */
	private static final String SYNTHETIC_DIGESTS = "TestRockets' synthetic digests";
	/** The short name of the allowance of {@link #ALLOWED_CURVES}. */
	private static final String ROCKSIM_WRITER = "OpenRocket's RockSim writer";
	/**
	 * The short name of the allowance of the preview image that QtRocket's GUI saves and OpenRocket's own
	 * archive of the input lacks ({@link #checkPreview}).
	 */
	private static final String PREVIEW_IMAGE = "QtRocket's preview image";

	/** The entry of the preview image of an .ork archive (GeneralRocketSaver: right after rocket.ork). */
	private static final String PREVIEW_ENTRY = "preview.png";
	/**
	 * The size of the preview image of a GUI save (BasicFrame.PREVIEW_WIDTH, PREVIEW_MIN_HEIGHT and
	 * PREVIEW_MAX_HEIGHT; QtRocket's DesignViewImage::kPreviewWidth, kPreviewMinHeight, kPreviewMaxHeight).
	 */
	private static final int PREVIEW_WIDTH = 1000;
	private static final int PREVIEW_MIN_HEIGHT = 600;
	private static final int PREVIEW_MAX_HEIGHT = 800;
	/** The signature that starts a PNG file. */
	private static final byte[] PNG_SIGNATURE = { (byte) 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };

	/**
	 * How often the files of all inputs use each allowance (by the short names of the allow-lists): a count
	 * that differs fails the check, so that an allowance cannot hide a new case of its kind.
	 */
	private static final Map<String, Integer> EXPECTED_ALLOWANCES = Map.of("U8", 13, "D1 and E4", 2,
			"D11 and L10", 1, SYNTHETIC_DIGESTS, 26, ROCKSIM_WRITER, 1, PREVIEW_IMAGE, 15, BUG_136, 3);

	/** A synthetic digest of TestRockets, as the name of an entry gives it: "digest A8 test". */
	private static final Pattern SYNTHETIC_DIGEST = Pattern.compile("digest [A-Z][0-9]+ test");

	/** The generators of the motors of TestRockets, in the order the test rockets' motor database has them. */
	private static final List<String> TEST_ROCKET_MOTORS = List.of("generateMotor_A8_18mm",
			"generateMotor_A10_13mm", "generateMotor_B4_18mm", "generateMotor_C6_18mm", "generateMotor_D21_18mm",
			"generateMotor_M1350_75mm", "generateMotor_G77_29mm");

	/** The subdirectory of the process directory that holds OpenRocket's own save of the input at hand. */
	private static final String OWN_DIRECTORY = "own";

	/** How many differing lines a failure shows. */
	private static final int MAX_SHOWN = 12;

	private static final class Arguments {
		Path openrocket;
		Path goldens;
		Path examples;
		Path legacy;
		Path rocksim;
		Path saves;
		Path work;
	}

	/** What the check of one file found. */
	private static final class Report {
		final String file;
		final List<String> checked = new ArrayList<>();
		/** What was allowed, each with the short name of its reason (a decision). */
		final Map<String, String> allowed = new LinkedHashMap<>();
		/** What was not compared, and why. */
		final List<String> notCompared = new ArrayList<>();
		final List<String> failures = new ArrayList<>();

		Report(String file) {
			this.file = file;
		}
	}

	/** The injectors of the five environments. */
	private record Injectors(Injector harness, Injector legacy, Injector testRockets, Injector gui,
			Injector guiTab) {
		Injector of(Kind kind) {
			return switch (kind) {
				case EXAMPLE, COVERAGE, GUI_RUN, GUI_DOCPREFS, GUI_EDIT, GUI_EXPORT -> harness;
				case LEGACY -> legacy;
				case TEST_ROCKET -> testRockets;
				case GUI -> gui;
				// An imported fin set keeps the default material of a new one for its fillets, which no RockSim
				// file names and every save writes (<filletmaterial>): in a program that started as its users
				// start it, as QtRocket's GUI did, the Balsa its start-up stores for fin sets, in the harness's
				// environment the Cardboard of OpenRocket's test preferences.
				case GUI_TAB, GUI_IMPORT -> guiTab;
			};
		}
	}

	public static void main(String[] args) throws Exception {
		// Before anything creates a UUID (see DeterministicUuids).
		DeterministicUuids.install();
		Locale.setDefault(Locale.US);
		Arguments a;
		try {
			a = parse(args);
		} catch (IllegalArgumentException e) {
			System.err.println(e.getMessage());
			System.exit(2);
			return;
		}
		Path processDirectory = GoldenDumper.useProcessDirectory(a.work);
		// The directories of OpenRocket's own saves and of the repacked legacy archive, deleted at the exit
		// before the process directory (in the reverse order of the registrations).
		processDirectory.resolve(OWN_DIRECTORY).toFile().deleteOnExit();
		processDirectory.resolve("repacked").toFile().deleteOnExit();
		GoldenDumper.Environment environment = GoldenDumper.bootstrap(a.openrocket.resolve("core"),
				processDirectory);
		Injectors injectors = new Injectors(Application.getInjector(), GoldenDumper.legacyInjector(environment),
				testRocketInjector(), guiInjector(), guiTabInjector(environment));
		Application.setInjector(injectors.harness());

		JsonObject manifest = JsonParser.parseString(Files.readString(a.goldens.resolve("manifest.json")))
				.getAsJsonObject();
		List<Input> inputs;
		try {
			inputs = inputs(a, manifest);
		} catch (IllegalStateException e) {
			System.err.println("error: " + e.getMessage());
			System.exit(1);
			return;
		}
		Map<String, Path> saves = savedFiles(a.saves);
		System.out.println("InteropCheck: OpenRocket " + BuildProperties.getVersion() + " reads QtRocket's saves in "
				+ a.saves);

		List<Report> reports = new ArrayList<>();
		Set<String> expected = new TreeSet<>();
		for (Input input : inputs) {
			for (String file : expectedFiles(input, saves, reports)) {
				expected.add(file);
				reports.add(input.kind() == Kind.GUI_EXPORT
						? checkRockSimExport(injectors, input, saves.get(file))
						: check(a, injectors, input, saves.get(file), processDirectory));
			}
		}
		for (String file : saves.keySet()) {
			if (!expected.contains(file)) {
				Report report = new Report(file);
				report.failures.add("not checked: the file name (<input>.<form>.ork) names no input of the manifest "
						+ "(or " + GUI_INPUT + ", gui-<scenario> of " + GUI_TAB_SCENARIOS + ", a flight of "
						+ GUI_RUNS.stream().map(GuiRun::input).toList() + ", " + GUI_DOCPREFS_INPUT + ", one of "
						+ GUI_EDITS.stream().map(GuiEdit::input).toList() + " or " + GUI_IMPORT_INPUT
						+ ") with that form, or a second save of one kind; the only RockSim file is " + GUI_EXPORT_INPUT
						+ ROCKSIM_SUFFIX);
				reports.add(report);
			}
		}
		System.exit(printReports(reports, inputs.size()));
	}

	private static Arguments parse(String[] args) {
		Arguments a = new Arguments();
		for (int i = 0; i < args.length; i++) {
			String option = args[i];
			if (i + 1 >= args.length) {
				throw new IllegalArgumentException("Missing value for " + option);
			}
			Path value = Path.of(args[++i]).toAbsolutePath().normalize();
			switch (option) {
				case "--openrocket" -> a.openrocket = value;
				case "--goldens" -> a.goldens = value;
				case "--examples" -> a.examples = value;
				case "--legacy" -> a.legacy = value;
				case "--rocksim" -> a.rocksim = value;
				case "--saves" -> a.saves = value;
				case "--work" -> a.work = value;
				default -> throw new IllegalArgumentException("Unknown option " + option);
			}
		}
		if (a.openrocket == null || a.goldens == null || a.examples == null || a.legacy == null || a.rocksim == null
				|| a.saves == null || a.work == null) {
			throw new IllegalArgumentException("Usage: InteropCheck --openrocket <checkout> --goldens <dir> "
					+ "--examples <dir> --legacy <dir> --rocksim <dir> --saves <dir> --work <dir>");
		}
		return a;
	}

	/**
	 * The injector of the test rockets: OpenRocket's test bootstrap with the seven motors of TestRockets
	 * (made by its private generators, as the C++ tests make them) and no component preset, as tier 9d's
	 * ResaveProbe loads the re-saves. The test rockets' motors are synthetic: with the bundled database a
	 * load would give their mounts real motors of the same designations.
	 */
	private static Injector testRocketInjector() throws ReflectiveOperationException {
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (String generator : TEST_ROCKET_MOTORS) {
			Method method = TestRockets.class.getDeclaredMethod(generator);
			method.setAccessible(true);
			motors.addMotor((ThrustCurveMotor) method.invoke(null));
		}
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		Module dbOverrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		return Guice.createInjector(Modules.override(new ServicesForTesting()).with(dbOverrides),
				new PluginModule());
	}

	/**
	 * The injector of the GUI's from-scratch design: OpenRocket's GUI after its start-up, in which
	 * tools/openrocket-gui-reference loaded the design its scenario saved (its README, "How OpenRocket is
	 * run") and the C++ tests load a save of that scenario (tests/core/goldens/GuiReferenceEnvironment.h):
	 * no component preset and no motor (the start-up bypasses both databases), and the default component
	 * materials the start-up stores (SwingPreferences.loadDefaultComponentMaterials, :911-914: Balsa for fin
	 * sets, Polystyrene for nose cones), with which a new component of the loader starts. The other
	 * preferences are those of OpenRocket's tests, as for the other inputs and in GuiReferenceEnvironment.h.
	 */
	private static Injector guiInjector() {
		GuiStartupPreferences preferences = new GuiStartupPreferences();
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).toInstance(preferences);
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Injector injector = Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule());
		setStartupComponentMaterials(preferences);
		return injector;
	}

	/**
	 * The injector of the designs of the tabs' scenarios: OpenRocket's GUI after the start-up of
	 * tools/openrocket-gui-reference's version 2, which versions 3 and 4 keep (its README, "Version 2"), in which
	 * it loads the design its scenario saved (the reload behind "loaded") and the C++ tests load a save of that
	 * scenario (GuiReferenceEnvironment(Databases::BUNDLED) of tests/core/goldens/GuiReferenceEnvironment.h):
	 * the bundled motors and component presets (the harness's databases: initial_motors.db, 1458 motor sets of
	 * 1588 motors, and the 5228 presets of the .orc files, as the start-up's state.json records them) and the
	 * default component materials of {@link #guiInjector}, the test preferences otherwise. The RockSim design
	 * QtRocket's GUI imported is loaded in it too, for those default materials: its fin sets' fillets get them
	 * (Injectors.of()).
	 */
	private static Injector guiTabInjector(GoldenDumper.Environment environment) {
		GuiStartupPreferences preferences = new GuiStartupPreferences();
		ComponentPresetDatabase presets = environment.presets();
		ThrustCurveMotorSetDatabase motors = environment.motors();
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).toInstance(preferences);
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Injector injector = Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule());
		setStartupComponentMaterials(preferences);
		return injector;
	}

	/**
	 * The default component materials the GUI's start-up stores (SwingPreferences.loadDefaultComponentMaterials,
	 * :911-914: Balsa for fin sets, Polystyrene for nose cones), with which a new component of the loader starts.
	 */
	private static void setStartupComponentMaterials(GuiStartupPreferences preferences) {
		preferences.setDefaultComponentMaterial(FinSet.class, Databases.findMaterial(Material.Type.BULK, "Balsa"));
		preferences.setDefaultComponentMaterial(NoseCone.class,
				Databases.findMaterial(Material.Type.BULK, "Polystyrene"));
	}

	/**
	 * OpenRocket's test preferences (ServicesForTesting.PreferencesForTesting, which keep nothing) that keep
	 * the default component materials (the directory "componentMaterials" of
	 * ApplicationPreferences.setDefaultComponentMaterial and getDefaultComponentMaterial).
	 */
	private static final class GuiStartupPreferences extends ServicesForTesting.PreferencesForTesting {
		private static final String COMPONENT_MATERIALS = "componentMaterials";

		private final Map<String, String> componentMaterials = new TreeMap<>();

		@Override
		public String getString(String directory, String key, String defaultValue) {
			if (COMPONENT_MATERIALS.equals(directory)) {
				return componentMaterials.getOrDefault(key, defaultValue);
			}
			return super.getString(directory, key, defaultValue);
		}

		@Override
		public void putString(String directory, String key, String value) {
			if (!COMPONENT_MATERIALS.equals(directory)) {
				super.putString(directory, key, value);
			} else if (value == null) {
				componentMaterials.remove(key);
			} else {
				componentMaterials.put(key, value);
			}
		}
	}

	// ---------------------------------------------------------------------------------------------
	// The inputs and the files

	/**
	 * The inputs of the manifest: "inputs" (examples and test rockets), then "resaves.inputs" (its "rocksim", the
	 * RockSim imports, are no inputs of the check: the core's saves of the imports are held to OpenRocket's re-saves by
	 * the C++ golden test RockSimImportGolden, and those of its GUI by RockSimImportExitGolden); and last the
	 * GUI's from-scratch design, the designs of the tabs' scenarios, the flights QtRocket's GUI ran, the design
	 * with the 3D document preferences its GUI set, the examples its GUI changed ({@link #GUI_EDITS}), the RockSim
	 * design it imported and saved ({@link #GUI_IMPORT_INPUT}: one import of the manifest's "rocksim", read by
	 * OpenRocket from QtRocket's file) and the RockSim file it exported ({@link #GUI_EXPORT_INPUT}), which the
	 * manifest does not list. Throws IllegalStateException when the design file a scenario opens is not the one of
	 * its reference, the RockSim file of the import not the one of the manifest, the example of a flight, of the 3D
	 * preferences, of a change or of the RockSim export is no input of the manifest,
	 * {@link #GUI_DOCPREFS} is no table of the 3D preferences, or
	 * {@link #BUG_126_DROPPED_DOCPREFS} names another input than those it may ({@link #checkBug126Table}).
	 */
	private static List<Input> inputs(Arguments a, JsonObject manifest) throws IOException {
		List<Input> inputs = new ArrayList<>();
		Map<String, Input> examples = new TreeMap<>();
		for (JsonElement element : manifest.getAsJsonArray("inputs")) {
			JsonObject o = element.getAsJsonObject();
			String name = o.get("name").getAsString();
			boolean example = "example".equals(o.get("kind").getAsString());
			List<String> simulations = new ArrayList<>();
			for (JsonElement simulation : o.getAsJsonArray("simulations")) {
				simulations.add(simulation.getAsJsonObject().get("json").getAsString());
			}
			Path source = example ? a.examples.resolve(fileName(o.get("source").getAsString()))
					: a.goldens.resolve(o.get("resave").getAsString());
			Input input = new Input(name, example ? Kind.EXAMPLE : Kind.TEST_ROCKET, source, simulations, null, null,
					example ? name : null, Set.of(), null);
			inputs.add(input);
			if (example) {
				examples.put(name, input);
			}
		}
		for (JsonElement element : manifest.getAsJsonObject("resaves").getAsJsonArray("inputs")) {
			JsonObject o = element.getAsJsonObject();
			String name = o.get("name").getAsString();
			boolean legacy = "legacy".equals(o.get("kind").getAsString());
			Path source = legacy ? a.legacy.resolve(fileName(o.get("source").getAsString()))
					: a.goldens.resolve(o.get("resave").getAsString());
			String archiveError = legacy && !o.get("archiveError").isJsonNull() ? o.get("archiveError").getAsString()
					: null;
			inputs.add(new Input(name, legacy ? Kind.LEGACY : Kind.COVERAGE, source, List.of(), archiveError, null,
					null, Set.of(), null));
		}
		inputs.add(new Input(GUI_INPUT, Kind.GUI, a.goldens.resolve(GUI_REFERENCE), List.of(), null, null, null,
				Set.of(), null));
		for (String scenario : GUI_TAB_SCENARIOS) {
			Path directory = a.goldens.resolve("gui").resolve(scenario);
			inputs.add(new Input("gui-" + scenario, Kind.GUI_TAB, directory.resolve("rocket.ork"), List.of(), null,
					openedFile(a, directory), null, Set.of(), null));
		}
		for (GuiRun run : GUI_RUNS) {
			Input example = examples.get(run.example());
			if (example == null) {
				throw new IllegalStateException("the example " + run.example() + " of the flight " + run.input()
						+ " is no input of the manifest");
			}
			inputs.add(new Input(run.input(), Kind.GUI_RUN, example.source(), example.simulations(), null, null,
					example.name(), run.simulations(), null));
		}
		checkGuiDocprefsTable();
		Input docprefsExample = examples.get(GUI_DOCPREFS_EXAMPLE);
		if (docprefsExample == null) {
			throw new IllegalStateException("the example " + GUI_DOCPREFS_EXAMPLE + " of " + GUI_DOCPREFS_INPUT
					+ " is no input of the manifest");
		}
		inputs.add(new Input(GUI_DOCPREFS_INPUT, Kind.GUI_DOCPREFS, docprefsExample.source(),
				docprefsExample.simulations(), null, null, docprefsExample.name(), Set.of(), null));
		for (GuiEdit edit : GUI_EDITS) {
			Input example = examples.get(edit.example());
			if (example == null) {
				throw new IllegalStateException("the example " + edit.example() + " of " + edit.input()
						+ " is no input of the manifest");
			}
			inputs.add(new Input(edit.input(), Kind.GUI_EDIT, example.source(), example.simulations(), null, null,
					example.name(), edit.ran(), edit.edit()));
		}
		inputs.add(new Input(GUI_IMPORT_INPUT, Kind.GUI_IMPORT, importedFile(a, manifest), List.of(), null, null, null,
				Set.of(), null));
		if (!examples.containsKey(GUI_EXPORT_EXAMPLE)) {
			throw new IllegalStateException("the example " + GUI_EXPORT_EXAMPLE + " of " + GUI_EXPORT_INPUT
					+ " is no input of the manifest");
		}
		inputs.add(new Input(GUI_EXPORT_INPUT, Kind.GUI_EXPORT,
				a.goldens.resolve(ROCKSIM_EXPORT_GOLDENS).resolve(GUI_EXPORT_EXAMPLE).resolve(ROCKSIM_EXPORT_FILE),
				List.of(), null, null, GUI_EXPORT_EXAMPLE, Set.of(), null));
		checkBug126Table(inputs);
		return inputs;
	}

	/**
	 * Throws IllegalStateException when {@link #BUG_126_DROPPED_DOCPREFS} names an input that is none of
	 * {@code inputs} or one whose check does not read the table (only a scenario of a tab and the design with the 3D
	 * preferences have the preferences OpenRocket's load drops checked).
	 */
	private static void checkBug126Table(List<Input> inputs) {
		for (String name : new TreeSet<>(BUG_126_DROPPED_DOCPREFS.keySet())) {
			Input input = inputs.stream().filter(candidate -> candidate.name().equals(name)).findFirst().orElse(null);
			if (input == null || (input.kind() != Kind.GUI_TAB && input.kind() != Kind.GUI_DOCPREFS)) {
				throw new IllegalStateException("BUG_126_DROPPED_DOCPREFS names " + name + ", which is no input of a "
						+ "scenario of a tab or of the 3D document preferences");
			}
		}
	}

	/**
	 * Throws IllegalStateException when {@link #GUI_DOCPREFS} is not a table of OpenRocket's eleven 3D document
	 * preferences in their order ({@link #DOCUMENT_3D_KEYS}), each of a kind that reads it and a value of that kind.
	 */
	private static void checkGuiDocprefsTable() {
		List<String> keys = GUI_DOCPREFS.stream().map(GuiDocpref::key).toList();
		if (!keys.equals(DOCUMENT_3D_KEYS)) {
			throw new IllegalStateException("the keys of GUI_DOCPREFS " + keys + " are not OpenRocket's 3D document "
					+ "preferences " + DOCUMENT_3D_KEYS);
		}
		for (GuiDocpref pref : GUI_DOCPREFS) {
			// The expected texts of the value, which name what is wrong with it.
			expectedDocprefLine(pref);
		}
	}

	/**
	 * The value of {@code pref} as OpenRocket stores it: the colour's text, the ordinal of the RenderQuality constant
	 * (an Integer), the flag (a Boolean). Throws IllegalStateException for a kind or a value the table may not have.
	 */
	private static Object storedDocprefValue(GuiDocpref pref) {
		switch (pref.kind()) {
			case DOCPREF_COLOR -> {
				if (docprefColor(pref.value()) == null) {
					throw new IllegalStateException("GUI_DOCPREFS: " + pref.key() + " is no colour R,G,B: "
							+ pref.value());
				}
				return pref.value();
			}
			case DOCPREF_QUALITY -> {
				try {
					return GraphicsQualitySettings.RenderQuality.valueOf(pref.value()).ordinal();
				} catch (IllegalArgumentException e) {
					throw new IllegalStateException("GUI_DOCPREFS: " + pref.key() + " is no RenderQuality: "
							+ pref.value(), e);
				}
			}
			case DOCPREF_BOOLEAN -> {
				if (!pref.value().equals("true") && !pref.value().equals("false")) {
					throw new IllegalStateException("GUI_DOCPREFS: " + pref.key() + " is no flag: " + pref.value());
				}
				return Boolean.valueOf(pref.value());
			}
			default -> throw new IllegalStateException("GUI_DOCPREFS: " + pref.key() + " has the kind " + pref.kind()
					+ ", not " + DOCPREF_COLOR + ", " + DOCPREF_QUALITY + " or " + DOCPREF_BOOLEAN);
		}
	}

	/**
	 * The colour of the text {@code text}, "R,G,B" with three integers of 0 to 255 and nothing else (the table's form,
	 * which DocumentPreferences.parseColor() reads as that colour), or null.
	 */
	private static java.awt.Color docprefColor(String text) {
		String[] rgb = text.split(",", -1);
		if (rgb.length != 3) {
			return null;
		}
		int[] channels = new int[3];
		for (int i = 0; i < 3; i++) {
			if (!rgb[i].matches("[0-9]{1,3}")) {
				return null;
			}
			channels[i] = Integer.parseInt(rgb[i]);
			if (channels[i] > 255) {
				return null;
			}
		}
		return new java.awt.Color(channels[0], channels[1], channels[2]);
	}

	/**
	 * The line of {@code pref} in {@link #documentPreferences}' form: "key = value (Type)" of the value OpenRocket
	 * stores.
	 */
	private static String expectedDocprefLine(GuiDocpref pref) {
		Object value = storedDocprefValue(pref);
		return pref.key() + " = " + value + " (" + value.getClass().getSimpleName() + ")";
	}

	/**
	 * The line of {@code pref} in OpenRocket's re-save, without its indentation: OpenRocketSaver.writeEntry("pref",
	 * key, value, true) of the value OpenRocket stores (a string escaped, an integer, a boolean).
	 */
	private static String expectedDocprefResaveLine(GuiDocpref pref) {
		Object value = storedDocprefValue(pref);
		String type = switch (pref.kind()) {
			case DOCPREF_COLOR -> "string";
			case DOCPREF_QUALITY -> "integer";
			default -> "boolean";
		};
		String text = value instanceof String string ? TextUtil.escapeXML(string) : value.toString();
		return "<pref key=\"" + pref.key() + "\" type=\"" + type + "\">" + text + "</pref>";
	}

	/**
	 * The design file the scenario of {@code directory} opens: {@code input.file} of its reference
	 * (state.json), a path relative to the repository (the directory three above the goldens:
	 * tests/data/goldens), whose SHA-256 has to be {@code input.sha256} there.
	 */
	private static Path openedFile(Arguments a, Path directory) throws IOException {
		JsonObject input = JsonParser.parseString(Files.readString(directory.resolve("state.json")))
				.getAsJsonObject().getAsJsonObject("input");
		String name = input.get("file").getAsString();
		Path file = a.goldens.getParent().getParent().getParent();
		for (String part : name.split("/", -1)) {
			if (part.isEmpty() || part.equals(".") || part.equals("..")) {
				throw new IllegalStateException(directory + "/state.json: the input file " + name
						+ " is no path in the repository");
			}
			file = file.resolve(part);
		}
		String sha256 = HexFormat.of().formatHex(sha256().digest(Files.readAllBytes(file)));
		if (!sha256.equals(input.get("sha256").getAsString())) {
			throw new IllegalStateException(file + " has the SHA-256 " + sha256 + ", the reference "
					+ directory.resolve("state.json") + " was made from " + input.get("sha256").getAsString()
					+ ": regenerate the reference (tools/openrocket-gui-reference/generate.sh)");
		}
		return file;
	}

	/**
	 * The RockSim file {@link #GUI_IMPORT_FILE} of tests/data/rkt, whose SHA-256 has to be the one of the manifest's
	 * "rocksim" entry of that source.
	 */
	private static Path importedFile(Arguments a, JsonObject manifest) throws IOException {
		Path file = a.rocksim.resolve(GUI_IMPORT_FILE);
		for (JsonElement element : manifest.getAsJsonObject("rocksim").getAsJsonArray("inputs")) {
			JsonObject o = element.getAsJsonObject();
			if (!fileName(o.get("source").getAsString()).equals(GUI_IMPORT_FILE)) {
				continue;
			}
			String sha256 = HexFormat.of().formatHex(sha256().digest(Files.readAllBytes(file)));
			if (!sha256.equals(o.get("sourceSha256").getAsString())) {
				throw new IllegalStateException(file + " has the SHA-256 " + sha256 + ", the manifest's "
						+ o.get("name").getAsString() + " was made from " + o.get("sourceSha256").getAsString());
			}
			return file;
		}
		throw new IllegalStateException("the RockSim file " + GUI_IMPORT_FILE + " of " + GUI_IMPORT_INPUT
				+ " is no source of the manifest's rocksim entries");
	}

	/** The last part of a path of the manifest ("data/examples/A simple model rocket.ork"). */
	private static String fileName(String path) {
		return path.substring(path.lastIndexOf('/') + 1);
	}

	/** The files of {@code directory} named *.ork or *.rkt, by name. */
	private static Map<String, Path> savedFiles(Path directory) throws IOException {
		Map<String, Path> files = new TreeMap<>();
		try (Stream<Path> list = Files.list(directory)) {
			for (Path file : list.filter(Files::isRegularFile).toList()) {
				String name = file.getFileName().toString();
				if (name.endsWith(".ork") || name.endsWith(ROCKSIM_SUFFIX)) {
					files.put(name, file);
				}
			}
		}
		return files;
	}

	/**
	 * The saved files of {@code input}: its archive (with or without data, as the document's default storage
	 * options save it; a legacy file's and one with a flight QtRocket ran with data) and, for an example, its plain XML
	 * without data; for a legacy file whose archive OpenRocket cannot save, its plain XML with data instead; for the
	 * RockSim export the one file {@code <input>.rkt}. A file that is missing is a failed report of its own.
	 */
	private static List<String> expectedFiles(Input input, Map<String, Path> saves, List<Report> reports) {
		if (input.kind() == Kind.GUI_EXPORT) {
			String file = input.name() + ROCKSIM_SUFFIX;
			if (saves.containsKey(file)) {
				return List.of(file);
			}
			Report report = new Report(file);
			report.failures.add("QtRocket's export is missing");
			reports.add(report);
			return List.of();
		}
		List<List<String>> choices = new ArrayList<>();
		if (input.kind() == Kind.LEGACY) {
			choices.add(List.of(input.archiveError() == null ? "zip-data" : "plain-data"));
		} else if (!input.ran().isEmpty()) {
			// The flight is the point: an archive with the simulation data.
			choices.add(List.of("zip-data"));
		} else {
			choices.add(List.of("zip-data", "zip-nodata"));
		}
		if (input.kind() == Kind.EXAMPLE) {
			choices.add(List.of("plain-nodata"));
		}
		List<String> files = new ArrayList<>();
		for (List<String> labels : choices) {
			List<String> found = labels.stream().map(label -> input.name() + "." + label + ".ork")
					.filter(saves::containsKey).toList();
			if (found.size() == 1) {
				files.add(found.get(0));
			} else {
				Report report = new Report(input.name() + "." + String.join("|", labels) + ".ork");
				report.failures.add(found.isEmpty() ? "QtRocket's save is missing" : "two saves of one kind: " + found);
				reports.add(report);
			}
		}
		return files;
	}

	// ---------------------------------------------------------------------------------------------
	// The check of one file

	/**
	 * What is compared of a loaded document: the numbers of its components and simulations, the component ids,
	 * the simulations' options and flight data, the decal images ({@link #decals}), the document preferences
	 * ({@link #documentPreferences}), the document materials ({@link #documentMaterials}), the custom expressions
	 * ({@link #customExpressions}), the simulations' landing-dispersion settings ({@link #landingDispersions}) and
	 * their extensions ({@link #extensions}).
	 */
	private record Described(int components, List<String> componentIds, int simulations, List<String> options,
			List<List<String>> flightData, List<String> decals, List<String> documentPreferences,
			List<String> documentMaterials, List<String> customExpressions, List<String> landingDispersions,
			List<String> extensions) {
	}

	/** One load: the document and the texts of its warnings. */
	private record Loaded(OpenRocketDocument document, WarningSet warnings, List<String> warningTexts) {
	}

	private static Report check(Arguments a, Injectors injectors, Input input, Path saved, Path work) {
		Report report = new Report(saved.getFileName().toString());
		// On the standard error, where OpenRocket logs, so that what it logs can be told by file.
		System.err.println("[interop] " + report.file);
		String label = report.file.substring(input.name().length() + 1, report.file.length() - ".ork".length());
		Form form = Form.parse(label);
		Injector previous = Application.getInjector();
		Application.setInjector(injectors.of(input.kind()));
		Path own = work.resolve(OWN_DIRECTORY).resolve(report.file);
		// OpenRocket's own save of the input with the 3D preferences of GUI_DOCPREFS (guiDocprefsReference()).
		Path ownWithDocprefs = work.resolve(OWN_DIRECTORY).resolve("docprefs-" + report.file);
		Path originalFile = input.source();
		try {
			// OpenRocket reads the first entry of an archive only: a legacy archive whose first entry is not
			// the document is given to it packed again, as the harness gives it (decals-first). The copy
			// stays until the end: the decal images of an archive are read from its file when asked for.
			if (input.kind() == Kind.LEGACY) {
				originalFile = GoldenDumper.documentFirst(input.source(), work);
			}
			DeterministicUuids.reseed(input.name() + "/original");
			Loaded original = load(originalFile);
			if (input.edit() != null) {
				// The reference of an example QtRocket's GUI changed: OpenRocket's API makes the same changes.
				input.edit().apply(a, original.document());
				report.checked.add("the reference: OpenRocket's load of " + input.example() + " changed by OpenRocket's "
						+ "own API as QtRocket's GUI changed it");
			}
			Described o = describe(original.document());
			checkDefaultOptions(input, form, original.document(), report);
			saveOwn(original.document(), form, own);
			DeterministicUuids.reseed(input.name() + "/own");
			Loaded ownLoad = load(own);
			Described oo = describe(ownLoad.document());
			DeterministicUuids.reseed(input.name() + "/qtrocket");
			Loaded qtRocket = load(saved);
			Described q = describe(qtRocket.document());

			checkWarnings(qtRocket.warningTexts(), original.warningTexts(), report);
			checkNotEmpty(q, o, oo, report);
			checkOptions(q, o, oo, report);
			checkFlightData(q, o, oo, input.ran(), report);
			if (!input.ran().isEmpty()) {
				checkRunFlights(input, saved, qtRocket.document(), q, o, work, report);
				checkRunColumns(input, qtRocket.document(), report);
			}
			checkCustomExpressions(q, o, oo, report);
			checkLandingDispersions(q, o, oo, report);
			if (input.kind() == Kind.GUI_TAB) {
				checkGuiTabExtensions(q, o, oo, report);
			}
			checkDecals(q, o, oo, report);
			DocprefsReference docprefs = input.kind() == Kind.GUI_DOCPREFS
					? guiDocprefsReference(input, originalFile, form, ownWithDocprefs)
					: null;
			checkDocumentPreferences(q, o, oo, docprefs, report);
			if (docprefs != null) {
				checkGuiDocprefValues(input, qtRocket.document(), docprefs, report);
				checkGuiDocprefLines(documentText(saved), docprefs, report);
			}
			if (input.kind() == Kind.GUI_TAB) {
				checkGuiTabDocprefLines(input, documentText(saved), documentText(input.source()),
						original.document(), qtRocket.document(), report);
			}
			if (form.archive()) {
				checkArchive(input, saved, own, report);
			}
			// The ids of the input that a save keeps; none for the GUI's from-scratch design, whose ids QtRocket's
			// GUI drew where the reference's DeterministicUuids drew those of OpenRocket's save, nor for the RockSim
			// design it imported, whose file names none; for a scenario of the tab those of the design file it opens
			// (the configurations its steps made have ids drawn so).
			Set<String> inputIds = switch (input.kind()) {
				case GUI, GUI_IMPORT -> Set.of();
				case GUI_TAB -> idsOf(documentText(input.opened()));
				default -> idsOf(documentText(originalFile));
			};
			checkResaves(input, inputIds, qtRocket.document(), ownLoad.document(), docprefs, report);
			checkGoldenSimulations(a, input, qtRocket.document(), original.document(), report);
			checkDumps(a, input, inputIds, qtRocket, ownLoad, q, oo, report);
		} catch (Exception e) {
			report.failures.add("the check stopped: " + e);
		} finally {
			Application.setInjector(previous);
			try {
				Files.deleteIfExists(own);
				Files.deleteIfExists(ownWithDocprefs);
				if (!originalFile.equals(input.source())) {
					Files.deleteIfExists(originalFile);
				}
			} catch (IOException e) {
				report.failures.add("cannot delete a file of the work directory: " + e);
			}
		}
		return report;
	}

	/**
	 * The text of the design document of the file {@code file}: the first entry of an archive whose name
	 * ends in .ork (in any case), the contents of a gzip file, or the file.
	 */
	private static String documentText(Path file) throws IOException {
		byte[] bytes = Files.readAllBytes(file);
		if (bytes.length >= 2 && bytes[0] == 'P' && bytes[1] == 'K') {
			try (ZipInputStream in = new ZipInputStream(new ByteArrayInputStream(bytes))) {
				ZipEntry entry;
				while ((entry = in.getNextEntry()) != null) {
					if (entry.getName().toLowerCase(Locale.ROOT).endsWith(".ork")) {
						return new String(in.readAllBytes(), StandardCharsets.UTF_8);
					}
				}
			}
			return "";
		}
		if (bytes.length >= 2 && bytes[0] == (byte) 0x1f && bytes[1] == (byte) 0x8b) {
			try (InputStream in = new GZIPInputStream(new ByteArrayInputStream(bytes))) {
				return new String(in.readAllBytes(), StandardCharsets.UTF_8);
			}
		}
		return new String(bytes, StandardCharsets.UTF_8);
	}

	/** A UUID as UUID.toString() writes it, in either case. */
	private static final Pattern UUID_PATTERN = Pattern
			.compile("[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}");

	/** The UUIDs {@code text} spells out, in lower case. */
	private static Set<String> idsOf(String text) {
		Set<String> ids = new TreeSet<>();
		Matcher matcher = UUID_PATTERN.matcher(text);
		while (matcher.find()) {
			ids.add(matcher.group().toLowerCase(Locale.ROOT));
		}
		return ids;
	}

	/**
	 * {@code text} with every UUID that {@code known} does not hold replaced by "drawn-id-<n>", numbered from 1
	 * in the order of the first occurrences (as withDrawnIdsNumbered() of the C++ tests' GoldenResaves.h): the
	 * ids a loader drew for what the input names no id for (the components of the formats 1.0 to 1.8, the
	 * events of a file that stores none, ...), which OpenRocket's and QtRocket's loads draw otherwise. An id
	 * of the input stays as it is.
	 */
	private static String withDrawnIdsNumbered(String text, Set<String> known) {
		Map<String, String> numbers = new LinkedHashMap<>();
		Matcher matcher = UUID_PATTERN.matcher(text);
		StringBuilder sb = new StringBuilder(text.length());
		while (matcher.find()) {
			String id = matcher.group().toLowerCase(Locale.ROOT);
			String replacement = known.contains(id) ? matcher.group()
					: numbers.computeIfAbsent(id, key -> "drawn-id-" + (numbers.size() + 1));
			matcher.appendReplacement(sb, Matcher.quoteReplacement(replacement));
		}
		matcher.appendTail(sb);
		return sb.toString();
	}

	private static Loaded load(Path file) throws Exception {
		GeneralRocketLoader loader = new GeneralRocketLoader(file.toFile());
		OpenRocketDocument document = loader.load();
		WarningSet warnings = loader.getWarnings();
		List<String> texts = new ArrayList<>();
		for (Warning warning : warnings) {
			texts.add(warning.toString());
		}
		texts.sort(null);
		return new Loaded(document, warnings, texts);
	}

	/** OpenRocket's own save of {@code document} in {@code form}, the first save of a fresh load. */
	private static void saveOwn(OpenRocketDocument document, Form form, Path file) throws Exception {
		Files.createDirectories(file.getParent());
		StorageOptions options = new StorageOptions();
		options.setSaveSimulationData(form.withData());
		if (form.archive()) {
			new GeneralRocketSaver().save(file.toFile(), document, options);
		} else {
			Files.write(file, GoldenDumper.saveXml(document, form.withData()));
		}
	}

	private static Described describe(OpenRocketDocument document) throws IOException {
		ComponentIndex index = new ComponentIndex(document.getRocket());
		List<String> ids = new ArrayList<>();
		for (RocketComponent component : index.components()) {
			ids.add(component.getID().toString());
		}
		List<String> options = new ArrayList<>();
		List<List<String>> flightData = new ArrayList<>();
		for (Simulation simulation : document.getSimulations()) {
			options.add(optionsText(simulation.getOptions()));
			flightData.add(flightData(simulation.getSimulatedData(), index));
		}
		return new Described(index.components().size(), ids, document.getSimulations().size(), options, flightData,
				decals(document), documentPreferences(document), documentMaterials(document),
				customExpressions(document), landingDispersions(document), extensions(document));
	}

	/**
	 * The simulation extensions of the document's simulations (Simulation.getSimulationExtensions()), in the
	 * simulations' order and each simulation's, each as "simulation &lt;index&gt;: &lt;id&gt; '&lt;name&gt;'"
	 * followed by every entry of its configuration in the order of its Config (a LinkedHashMap: the order of the file
	 * its load read) as ", &lt;key&gt; = &lt;value&gt; (&lt;Type&gt;)" (a Double's Double.toString(), every bit of it;
	 * an Integer, a String, a Boolean, a List as Java prints them).
	 */
	private static List<String> extensions(OpenRocketDocument document) {
		List<String> lines = new ArrayList<>();
		List<Simulation> simulations = document.getSimulations();
		for (int i = 0; i < simulations.size(); i++) {
			for (SimulationExtension extension : simulations.get(i).getSimulationExtensions()) {
				StringBuilder line = new StringBuilder("simulation " + i + ": " + extension.getId() + " '"
						+ extension.getName() + "'");
				Config config = extension.getConfig();
				if (config != null) {
					for (String key : config.keySet()) {
						Object value = config.get(key, null);
						line.append(", ").append(key).append(" = ").append(value).append(" (")
								.append(value == null ? "null" : value.getClass().getSimpleName()).append(')');
					}
				}
				lines.add(line.toString());
			}
		}
		return lines;
	}

	/**
	 * The landing-dispersion settings of the document's simulations that have any
	 * (Simulation.getLandingDispersionSettings()), in the simulations' order, each as "simulation &lt;index&gt;: runs
	 * &lt;count&gt;, seed &lt;seed&gt;" followed by each uncertainty in MonteCarloParameter's order as ", &lt;PARAMETER&gt;
	 * &lt;DISTRIBUTION&gt; &lt;spread&gt;" (the spread's Double.toString(), every bit of it; the thread count, which no
	 * file stores, left out).
	 */
	private static List<String> landingDispersions(OpenRocketDocument document) {
		List<String> lines = new ArrayList<>();
		List<Simulation> simulations = document.getSimulations();
		for (int i = 0; i < simulations.size(); i++) {
			MonteCarloSettings settings = simulations.get(i).getLandingDispersionSettings();
			if (settings == null) {
				continue;
			}
			StringBuilder line = new StringBuilder("simulation " + i + ": runs " + settings.getRunCount() + ", seed "
					+ settings.getSeed());
			for (MonteCarloParameter parameter : MonteCarloParameter.values()) {
				UncertaintySpec uncertainty = settings.getUncertainties().get(parameter);
				if (uncertainty != null) {
					line.append(", ").append(parameter.name()).append(' ').append(uncertainty.distribution().name())
							.append(' ').append(Double.toString(uncertainty.spread()));
				}
			}
			lines.add(line.toString());
		}
		return lines;
	}

	/**
	 * The custom expressions of the document (OpenRocketDocument.getCustomExpressions()), in their order (the order
	 * of their calculation), each as "name [symbol] unit = expression".
	 */
	private static List<String> customExpressions(OpenRocketDocument document) {
		List<String> expressions = new ArrayList<>();
		for (CustomExpression expression : document.getCustomExpressions()) {
			expressions.add(expression.getName() + " [" + expression.getSymbol() + "] " + expression.getUnit() + " = "
					+ expression.getExpressionString());
		}
		return expressions;
	}

	/**
	 * The options of a simulation as the golden simulation documents write them, but for a random seed
	 * that is not fixed: such a seed is drawn when the options are made, and no file stores it.
	 */
	private static String optionsText(SimulationOptions options) {
		Map<String, Object> o = SimulationDumper.options(options);
		if (!options.isRandomSeedFixed()) {
			o.remove("randomSeed");
		}
		return new String(Json.bytes(o), StandardCharsets.UTF_8);
	}

	/**
	 * The stored flight data of a simulation, line by line: the summary values and every branch with the
	 * bits of all values of each type (as a SHA-256 digest) and its events; the warnings sorted.
	 */
	private static List<String> flightData(FlightData data, ComponentIndex index) {
		List<String> lines = new ArrayList<>();
		if (data == null) {
			lines.add("no flight data");
			return lines;
		}
		lines.add("summary " + bits(data.getMaxAltitude(), data.getMaxVelocity(), data.getMaxAcceleration(),
				data.getMaxMachNumber(), data.getTimeToApogee(), data.getFlightTime(), data.getGroundHitVelocity(),
				data.getLaunchRodVelocity(), data.getDeploymentVelocity(), data.getOptimumDelay()));
		List<String> warnings = new ArrayList<>();
		for (Warning warning : data.getWarningSet()) {
			warnings.add("warning " + warning.getClass().getSimpleName() + ": " + warning);
		}
		warnings.sort(null);
		lines.addAll(warnings);
		for (int b = 0; b < data.getBranchCount(); b++) {
			FlightDataBranch branch = data.getBranch(b);
			lines.add("branch " + b + " '" + branch.getName() + "' rows " + branch.getLength());
			for (FlightDataType type : branch.getTypes()) {
				lines.add("  type " + type.getName() + " [" + type.getSymbol() + "] " + digest(branch.get(type)));
			}
			for (FlightEvent event : branch.getEvents()) {
				lines.add("  event " + event.getType().name() + " at " + bits(event.getTime()) + " source "
						+ index.path(event.getSource()) + " data " + eventData(event.getData()));
			}
		}
		return lines;
	}

	private static String eventData(Object data) {
		return data == null ? "none" : data.getClass().getSimpleName() + ": " + data;
	}

	/** The values with the hexadecimal bits of each. */
	private static String bits(double... values) {
		StringBuilder sb = new StringBuilder();
		for (double value : values) {
			sb.append(sb.length() == 0 ? "" : " ").append(value).append('/')
					.append(Long.toHexString(Double.doubleToRawLongBits(value)));
		}
		return sb.toString();
	}

	/** The number of values and the SHA-256 of their bits. */
	private static String digest(List<Double> values) {
		MessageDigest sha = sha256();
		byte[] bytes = new byte[Long.BYTES];
		for (Double value : values) {
			long bits = value == null ? 0x7ff8dead0000beefL : Double.doubleToRawLongBits(value);
			for (int i = 0; i < Long.BYTES; i++) {
				bytes[i] = (byte) (bits >>> (8 * i));
			}
			sha.update(bytes);
		}
		return values.size() + " values " + HexFormat.of().formatHex(sha.digest());
	}

	private static MessageDigest sha256() {
		try {
			return MessageDigest.getInstance("SHA-256");
		} catch (NoSuchAlgorithmException e) {
			throw new IllegalStateException(e);
		}
	}

	/** The decal images, sorted: each with the SHA-256 of its bytes, or why they cannot be read. */
	private static List<String> decals(OpenRocketDocument document) {
		List<String> decals = new ArrayList<>();
		for (DecalImage image : document.getDecalList()) {
			String what;
			try (InputStream in = image.getBytes()) {
				byte[] bytes = in.readAllBytes();
				what = bytes.length + " bytes " + HexFormat.of().formatHex(sha256().digest(bytes));
			} catch (Exception e) {
				what = "unreadable: " + e.getClass().getSimpleName();
			}
			decals.add(image.getName() + " = " + what);
		}
		decals.sort(null);
		return decals;
	}

	/**
	 * The document preferences ({@code <docprefs>} of a design file, DocumentPreferences.getPreferencesMap(): the
	 * design view's 2D colours, the simulation table's hidden columns, ...), sorted, each as "key = value (type)".
	 * The map is a HashMap, whose order the re-saves write; this list compares them whatever the order.
	 */
	private static List<String> documentPreferences(OpenRocketDocument document) {
		List<String> preferences = new ArrayList<>();
		for (Map.Entry<String, DocumentPreferences.DocumentPreference> entry : document.getDocumentPreferences()
				.getPreferencesMap().entrySet()) {
			Object value = entry.getValue().getValue();
			preferences.add(entry.getKey() + " = " + value + " (" + value.getClass().getSimpleName() + ")");
		}
		preferences.sort(null);
		return preferences;
	}

	/**
	 * The document materials of the loaded document (DocumentPreferences.getAllMaterials(): the bulk, surface and
	 * line materials, each in the order of its database), each as Material.toStorableString() writes it, with
	 * whether it is user-defined and a document material. Those of the load, not the file's {@code <docmaterials>}
	 * element: the loader adds every user-defined material a component uses
	 * (OpenRocketDocument.reloadDocumentMaterials()), so a file that left such a material out of the element loads
	 * into the same list.
	 */
	private static List<String> documentMaterials(OpenRocketDocument document) {
		List<String> materials = new ArrayList<>();
		for (Material material : document.getDocumentPreferences().getAllMaterials()) {
			materials.add(material.toStorableString() + (material.isUserDefined() ? " user-defined" : "")
					+ (material.isDocumentMaterial() ? " document" : ""));
		}
		return materials;
	}

	private static void checkDefaultOptions(Input input, Form form, OpenRocketDocument original, Report report) {
		// The archives of the examples, the test rockets and the coverage documents are saved with the
		// document's default storage options, and so are the GUI's designs (Save as).
		if (!form.archive() || input.kind() == Kind.LEGACY) {
			return;
		}
		boolean openRocketsDefault = original.getDefaultStorageOptions().getSaveSimulationData();
		if (openRocketsDefault != form.withData()) {
			report.failures.add("QtRocket's default storage options " + (form.withData() ? "save" : "do not save")
					+ " the simulation data, OpenRocket's " + (openRocketsDefault ? "do" : "do not"));
		} else {
			report.checked.add("default storage options as OpenRocket's");
		}
	}

	private static void checkWarnings(List<String> warnings, List<String> originalWarnings, Report report) {
		int allowed = 0;
		for (String warning : warnings) {
			AllowedWarning rule = null;
			for (AllowedWarning candidate : ALLOWED_WARNINGS) {
				if (candidate.matches(warning)) {
					rule = candidate;
				}
			}
			if (rule != null && originalWarnings.contains(warning)) {
				report.allowed.put("load warning \"" + warning + "\" (" + rule.decision() + ")", rule.name());
				allowed++;
			} else {
				report.failures.add("load warning \"" + warning + "\""
						+ (rule == null ? "" : ", which OpenRocket's load of the input does not give"));
			}
		}
		if (allowed == warnings.size()) {
			report.checked.add("load warnings " + (warnings.isEmpty() ? "none" : allowed + " allowed"));
		}
	}

	private static void checkNotEmpty(Described q, Described o, Described oo, Report report) {
		if (q.components() < 2 || q.components() != o.components() || q.components() != oo.components()
				|| q.simulations() != o.simulations() || q.simulations() != oo.simulations()) {
			report.failures.add("components " + q.components() + " and simulations " + q.simulations()
					+ ", where OpenRocket's load of the input has " + o.components() + " and " + o.simulations()
					+ " and of its own save " + oo.components() + " and " + oo.simulations());
		} else {
			report.checked.add(q.components() + " components and " + q.simulations() + " simulations");
		}
	}

	/**
	 * Compares a description of Q with those of O and OO: "original" when it is O's, "own save" when it
	 * is OO's and OO's differs from O's, null otherwise.
	 */
	private static String verdict(Object q, Object o, Object oo) {
		if (q.equals(o)) {
			return "original";
		}
		return q.equals(oo) && !oo.equals(o) ? "own save" : null;
	}

	private static void checkOptions(Described q, Described o, Described oo, Report report) {
		String verdict = verdict(q.options(), o.options(), oo.options());
		if (verdict == null) {
			report.failures.add("the options of the simulations differ from OpenRocket's: "
					+ firstDifference(q.options(), oo.options()));
		} else {
			report.checked.add("the options of " + q.simulations() + " simulations as OpenRocket's "
					+ (verdict.equals("original") ? "load of the input" : "own save"));
		}
	}

	/**
	 * The flight data of every simulation of Q against those of O and OO, but for the simulations {@code ran}
	 * (the flights QtRocket ran, which {@link #checkRunFlights} checks).
	 */
	private static void checkFlightData(Described q, Described o, Described oo, Set<Integer> ran, Report report) {
		int failures = report.failures.size();
		int asOriginal = 0;
		int asOwnSave = 0;
		for (int i = 0; i < q.flightData().size() && i < o.flightData().size() && i < oo.flightData().size(); i++) {
			if (ran.contains(i)) {
				continue;
			}
			String verdict = verdict(q.flightData().get(i), o.flightData().get(i), oo.flightData().get(i));
			if (verdict == null) {
				report.failures.add("the flight data of simulation " + i + " differ from OpenRocket's: "
						+ firstDifference(q.flightData().get(i), oo.flightData().get(i)));
			} else if (verdict.equals("original")) {
				asOriginal++;
			} else {
				asOwnSave++;
				report.checked.add("the flight data of simulation " + i + " as OpenRocket's own save, which changes "
						+ "the input's: " + shortened(firstDifference(oo.flightData().get(i), o.flightData().get(i),
								"the save's", "the input's")));
			}
		}
		if (report.failures.size() == failures) {
			report.checked.add("the flight data of " + asOriginal + " simulations as the input's, of " + asOwnSave
					+ " as OpenRocket's own save" + (ran.isEmpty() ? "" : ", but for the flights QtRocket ran " + ran));
		}
	}

	// ---------------------------------------------------------------------------------------------
	// The flights QtRocket ran

	/** A start tag's attributes: name="value". */
	private static final Pattern ATTRIBUTE = Pattern.compile("([A-Za-z_][A-Za-z0-9_]*)=\"([^\"]*)\"");

	/**
	 * The {@code <flightdata>} elements of the document text {@code text}, one entry per simulation in the order
	 * of the document (null for a simulation without one): each the lines from its start tag to its end tag,
	 * without their indentation.
	 */
	private static List<List<String>> flightDataElements(String text) {
		List<List<String>> elements = new ArrayList<>();
		List<String> element = null;
		for (String line : lines(text)) {
			String stripped = line.strip();
			if (stripped.startsWith("<simulation ")) {
				elements.add(null);
			} else if (stripped.startsWith("<flightdata") && !elements.isEmpty()) {
				element = new ArrayList<>();
				elements.set(elements.size() - 1, element);
			}
			if (element != null) {
				element.add(stripped);
				boolean selfClosing = stripped.startsWith("<flightdata") && stripped.endsWith("/>");
				if (stripped.equals("</flightdata>") || selfClosing) {
					element = null;
				}
			}
		}
		return elements;
	}

	/**
	 * {@code text} with the {@code <flightdata>} element of each simulation of {@code simulations} (indices in the
	 * order of the document) replaced by one line that says so: the re-saves are compared without the flights
	 * QtRocket ran, which {@link #checkRunFlights} compares on their own.
	 */
	private static String withoutFlightData(String text, Set<Integer> simulations) {
		if (simulations.isEmpty()) {
			return text;
		}
		StringBuilder sb = new StringBuilder(text.length());
		int simulation = -1;
		boolean skipping = false;
		List<String> lines = lines(text);
		for (int i = 0; i < lines.size(); i++) {
			String line = lines.get(i);
			String stripped = line.strip();
			if (stripped.startsWith("<simulation ")) {
				simulation++;
			}
			boolean start = stripped.startsWith("<flightdata") && simulations.contains(simulation);
			if (start) {
				sb.append("<flightdata of a flight QtRocket ran, compared on its own/>");
				skipping = !stripped.endsWith("/>");
			} else if (skipping) {
				skipping = !stripped.equals("</flightdata>");
				continue;
			} else {
				sb.append(line);
			}
			if (i + 1 < lines.size()) {
				sb.append('\n');
			}
		}
		return sb.toString();
	}

	/** The attributes of the start tag {@code tag}, in their order. */
	private static Map<String, String> attributes(String tag) {
		Map<String, String> attributes = new LinkedHashMap<>();
		Matcher matcher = ATTRIBUTE.matcher(tag);
		while (matcher.find()) {
			attributes.put(matcher.group(1), matcher.group(2));
		}
		return attributes;
	}

	/**
	 * The summary values of {@code data} as OpenRocketSaver writes them into the {@code <flightdata>} start tag
	 * (the attributes of the values that are not NaN, TextUtil.doubleToString with
	 * TextUtil.STORAGE_DECIMAL_PLACES, OpenRocketSaver.java:474-494).
	 */
	private static Map<String, String> storedSummary(FlightData data) {
		Map<String, String> summary = new LinkedHashMap<>();
		putSummaryValue(summary, "maxaltitude", data.getMaxAltitude());
		putSummaryValue(summary, "maxvelocity", data.getMaxVelocity());
		putSummaryValue(summary, "maxacceleration", data.getMaxAcceleration());
		putSummaryValue(summary, "maxmach", data.getMaxMachNumber());
		putSummaryValue(summary, "timetoapogee", data.getTimeToApogee());
		putSummaryValue(summary, "flighttime", data.getFlightTime());
		putSummaryValue(summary, "groundhitvelocity", data.getGroundHitVelocity());
		putSummaryValue(summary, "launchrodvelocity", data.getLaunchRodVelocity());
		putSummaryValue(summary, "deploymentvelocity", data.getDeploymentVelocity());
		putSummaryValue(summary, "optimumdelay", data.getOptimumDelay());
		return summary;
	}

	private static void putSummaryValue(Map<String, String> summary, String name, double value) {
		if (!Double.isNaN(value)) {
			summary.put(name, TextUtil.doubleToString(value, TextUtil.STORAGE_DECIMAL_PLACES));
		}
	}

	/** How many lines of {@code lines} start with {@code prefix}. */
	private static long count(List<String> lines, String prefix) {
		return lines.stream().filter(line -> line.startsWith(prefix)).count();
	}

	/**
	 * One unit of the last place OpenRocketSaver writes of {@code value} (TextUtil.doubleToString with
	 * TextUtil.STORAGE_DECIMAL_PLACES): of the sixth decimal place, or of the sixth decimal of the mantissa in
	 * the exponential notation of a magnitude below 0.001 or from 10000 on.
	 */
	private static double storageUnit(double value) {
		double magnitude = Math.abs(value);
		if (magnitude != 0 && (magnitude < 0.001 || magnitude >= 10000)) {
			return Math.pow(10, Math.floor(Math.log10(magnitude)) - TextUtil.STORAGE_DECIMAL_PLACES);
		}
		return Math.pow(10, -TextUtil.STORAGE_DECIMAL_PLACES);
	}

	/**
	 * The value of the text {@code text} of a flight's value, as OpenRocket's loader reads it
	 * (DocumentConfig.stringToDouble, which is package-private: NaN, Inf and -Inf in any case, else
	 * Double.parseDouble).
	 */
	private static double storedValue(String text) {
		if (text.equalsIgnoreCase("NaN")) {
			return Double.NaN;
		}
		if (text.equalsIgnoreCase("Inf")) {
			return Double.POSITIVE_INFINITY;
		}
		if (text.equalsIgnoreCase("-Inf")) {
			return Double.NEGATIVE_INFINITY;
		}
		return Double.parseDouble(text);
	}

	/** {@code value} as OpenRocketSaver writes a flight's values (TextUtil.doubleToString, six places). */
	private static String stored(double value) {
		return TextUtil.doubleToString(value, TextUtil.STORAGE_DECIMAL_PLACES);
	}

	/**
	 * The time of the last event of the type {@code type} of {@code branch}, as FlightData's loop over the events
	 * leaves its value (calculateInterestingValues(): the last LAUNCHROD, RECOVERY_DEVICE_DEPLOYMENT or
	 * GROUND_HIT wins); NaN when there is none.
	 */
	private static double lastEventTime(FlightDataBranch branch, FlightEvent.Type type) {
		double time = Double.NaN;
		for (FlightEvent event : branch.getEvents()) {
			if (event.getType() == type) {
				time = event.getTime();
			}
		}
		return time;
	}

	/**
	 * The rows of {@code times} that MathUtil.interpolate(times, values, t) interpolates between (its left and
	 * right end points), or null when t is outside the rows.
	 */
	private static int[] interpolationRows(List<Double> times, double t) {
		int length = times.size();
		if (length <= 1 || Double.isNaN(t) || t < times.get(0) || t > times.get(length - 1) + MathUtil.EPSILON) {
			return null;
		}
		int right = 1;
		while (t > times.get(right) + MathUtil.EPSILON) {
			right++;
		}
		return new int[] { right - 1, right };
	}

	/**
	 * Whether the summary value {@code name} that QtRocket stored ({@code storedText}) agrees with the branch
	 * {@code branch} it was stored with, when it is not the text of OpenRocket's recomputation from that branch
	 * ({@code recomputedText}): what the rounding of the branch's values to the storage precision can change of
	 * a value FlightData.calculateInterestingValues() computes, with what it is ("" when the value cannot differ
	 * so), or null when it does not agree. QtRocket, as OpenRocket after its own run, computes the summary from the
	 * values of the flight and stores both rounded; a load computes it again from the rounded values
	 * (FlightDataHandler.endHandler()). Rounding keeps the order of the values, so a maximum and the last time
	 * stay the same in the storage form; what can differ:
	 * <ul>
	 * <li>timetoapogee, the time of the first row at the maximum altitude, which the rounding can make another
	 * row (two rows at the same rounded altitude): it agrees when it is the time of a row whose altitude is the
	 * maximum, both in the storage form;</li>
	 * <li>maxacceleration, the maximum before the first deployment, whose bound the rounding of the times can
	 * move across a row: it agrees when it is the maximum before the first deployment one time unit later;</li>
	 * <li>launchrodvelocity, deploymentvelocity and groundhitvelocity, linear interpolations at an event's time:
	 * they agree when they differ by at most two units of the value's storage precision and the change two time
	 * units make along the rows the interpolation uses (the first-order bound of the rounding of the values,
	 * of the three times and of the two results);</li>
	 * <li>optimumdelay, the time to the optimum altitude (stored exactly) less the last burnout's time (rounded):
	 * it agrees when it differs by at most two units.</li>
	 * </ul>
	 */
	private static String summaryAgreement(String name, String storedText, String recomputedText,
			FlightDataBranch branch, Map<String, String> summary) {
		if (storedText == null || recomputedText == null) {
			return null;
		}
		double storedNumber = storedValue(storedText);
		double recomputed = storedValue(recomputedText);
		List<Double> times = branch.getView(FlightDataType.TYPE_TIME);
		switch (name) {
			case "timetoapogee" -> {
				List<Double> altitudes = branch.getView(FlightDataType.TYPE_ALTITUDE);
				for (int row = 0; times != null && altitudes != null && row < times.size(); row++) {
					if (stored(altitudes.get(row)).equals(summary.get("maxaltitude"))
							&& stored(times.get(row)).equals(storedText)) {
						return "the time of row " + row + ", also at the maximum altitude";
					}
				}
				return null;
			}
			case "maxacceleration" -> {
				double end = firstDeploymentTime(branch) + storageUnit(1);
				List<Double> accelerations = branch.getView(FlightDataType.TYPE_ACCELERATION_TOTAL);
				double max = 0;
				for (int row = 0; times != null && accelerations != null && row < times.size()
						&& times.get(row) < end; row++) {
					double acceleration = accelerations.get(row);
					if (acceleration > max) {
						max = acceleration;
					}
				}
				return stored(max).equals(storedText) ? "the maximum up to one time unit after the first deployment"
						: null;
			}
			case "launchrodvelocity", "deploymentvelocity", "groundhitvelocity" -> {
				FlightEvent.Type type = name.equals("launchrodvelocity") ? FlightEvent.Type.LAUNCHROD
						: name.equals("deploymentvelocity") ? FlightEvent.Type.RECOVERY_DEVICE_DEPLOYMENT
								: FlightEvent.Type.GROUND_HIT;
				List<Double> velocities = branch.getView(FlightDataType.TYPE_VELOCITY_TOTAL);
				int[] rows = times == null || velocities == null ? null
						: interpolationRows(times, lastEventTime(branch, type));
				if (rows == null) {
					return null;
				}
				double dt = times.get(rows[1]) - times.get(rows[0]);
				double slope = dt > storageUnit(times.get(rows[1]))
						? Math.abs((velocities.get(rows[1]) - velocities.get(rows[0])) / dt)
						: Double.POSITIVE_INFINITY;
				double bound = 2 * storageUnit(recomputed) + 2 * storageUnit(times.get(rows[1])) * slope;
				if (Double.isInfinite(bound)) {
					// Rows the rounding brought together: the interpolation lies between their values.
					double unit = 2 * storageUnit(recomputed);
					double low = Math.min(velocities.get(rows[0]), velocities.get(rows[1])) - unit;
					double high = Math.max(velocities.get(rows[0]), velocities.get(rows[1])) + unit;
					return storedNumber >= low && storedNumber <= high
							? "between the values of rows " + rows[0] + " and " + rows[1]
									+ ", which the rounding brought together"
							: null;
				}
				return Math.abs(storedNumber - recomputed) <= bound ? "within " + bound + " (rows " + rows[0] + " and "
						+ rows[1] + ")" : null;
			}
			case "optimumdelay" -> {
				double bound = 2 * storageUnit(recomputed);
				return Math.abs(storedNumber - recomputed) <= bound ? "within " + bound : null;
			}
			default -> {
				return null;
			}
		}
	}

	/** The time of the first RECOVERY_DEVICE_DEPLOYMENT of {@code branch} (FlightData.calculateMaxAcceleration). */
	private static double firstDeploymentTime(FlightDataBranch branch) {
		double end = Double.MAX_VALUE;
		for (FlightEvent event : branch.getEvents()) {
			if (event.getType() == FlightEvent.Type.RECOVERY_DEVICE_DEPLOYMENT && event.getTime() < end) {
				end = event.getTime();
			}
		}
		return end;
	}

	/**
	 * The flights QtRocket ran (the simulations {@code input.ran()} of a flight of {@link #GUI_RUNS}), which no
	 * OpenRocket load has, so that nothing compares their values with values of OpenRocket's own: each is
	 * compared with OpenRocket's reading of QtRocket's file. Of each:
	 * <ul>
	 * <li>QtRocket's file holds the flight with its branches, and it is not the input's (QtRocket ran it);</li>
	 * <li>the summary values QtRocket stored (the attributes of {@code <flightdata>}, which OpenRocket's loader
	 * reads only without branches) are those OpenRocket computes from the branches it read
	 * (FlightData.calculateInterestingValues(), FlightDataHandler.endHandler()), as its saver writes them, or,
	 * where the rounding of the branches to the storage precision can change a value, agree with the branches
	 * within it ({@link #checkRunSummary}: QtRocket, as OpenRocket after its own run, computes them from the
	 * flight's values before they are rounded);</li>
	 * <li>OpenRocket's re-save of Q (OpenRocketSaver, with the simulation data) writes the flight's
	 * {@code <flightdata>} element as QtRocket's file holds it, line for line, but for the summary values of its
	 * start tag (its own, above): the warnings, each branch's attributes, its events with their ids and every
	 * data point;</li>
	 * <li>OpenRocket's load of that re-save gives no warning and has the flight of Q bit for bit (every value of
	 * every type of every branch, the events, the summary values, the warnings).</li>
	 * </ul>
	 */
	private static void checkRunFlights(Input input, Path saved, OpenRocketDocument q, Described described,
			Described original, Path work, Report report) throws Exception {
		List<List<String>> ours = flightDataElements(documentText(saved));
		byte[] resave = GoldenDumper.saveXml(q, true);
		List<List<String>> theirs = flightDataElements(text(resave));
		Path resaveFile = work.resolve(OWN_DIRECTORY).resolve(report.file + ".resave.ork");
		Described reloaded;
		List<String> reloadWarnings;
		try {
			Files.write(resaveFile, resave);
			DeterministicUuids.reseed(input.name() + "/resave");
			Loaded load = load(resaveFile);
			reloaded = describe(load.document());
			reloadWarnings = load.warningTexts();
		} finally {
			Files.deleteIfExists(resaveFile);
		}
		if (!reloadWarnings.isEmpty()) {
			report.failures.add("OpenRocket's load of its re-save of QtRocket's save gives warnings: "
					+ reloadWarnings);
		}
		for (int i : new TreeSet<>(input.ran())) {
			checkRunFlight(i, ours, theirs, q, described, original, reloaded, report);
		}
	}

	/**
	 * The summary values QtRocket stored with a flight it ran ({@code stored}, the attributes of its
	 * {@code <flightdata>}) against those OpenRocket computes from the branches it read ({@code computed}, in the
	 * storage form): the same values, each the same text or, where the rounding of the branches to the storage
	 * precision can change it, agreeing with the branch ({@link #summaryAgreement}).
	 */
	private static void checkRunSummary(String flight, Map<String, String> stored, Map<String, String> computed,
			FlightDataBranch branch, Report report) {
		if (!stored.keySet().equals(computed.keySet())) {
			report.failures.add(flight + ": QtRocket stored the summary values " + stored.keySet() + ", OpenRocket "
					+ "computes " + computed.keySet() + " from the branches it read");
			return;
		}
		List<String> within = new ArrayList<>();
		List<String> differing = new ArrayList<>();
		for (Map.Entry<String, String> entry : stored.entrySet()) {
			String name = entry.getKey();
			if (entry.getValue().equals(computed.get(name))) {
				continue;
			}
			String agreement = summaryAgreement(name, entry.getValue(), computed.get(name), branch, stored);
			String what = name + " " + entry.getValue() + ", OpenRocket's " + computed.get(name);
			if (agreement == null) {
				differing.add(what);
			} else {
				within.add(what + " (" + agreement + ")");
			}
		}
		if (!differing.isEmpty()) {
			report.failures.add(flight + ": summary values QtRocket stored that the branches do not give: "
					+ differing);
		} else {
			report.checked.add(flight + ": the " + stored.size() + " summary values QtRocket stored are those "
					+ "OpenRocket computes from the branches it read" + (within.isEmpty() ? ""
							: ", " + within.size() + " within the storage precision of the branches: " + within));
		}
	}

	/** The checks of {@link #checkRunFlights} of the flight of the simulation {@code i}. */
	private static void checkRunFlight(int i, List<List<String>> ours, List<List<String>> theirs,
			OpenRocketDocument q, Described described, Described original, Described reloaded, Report report) {
		String flight = "the flight QtRocket ran of simulation " + i;
		List<String> element = i < ours.size() ? ours.get(i) : null;
		if (element == null || i >= q.getSimulations().size() || i >= original.flightData().size()) {
			report.failures.add(flight + ": QtRocket's save holds no <flightdata> of the simulation");
			return;
		}
		long branches = count(element, "<databranch");
		long points = count(element, "<datapoint>");
		long events = count(element, "<event ");
		long warnings = count(element, "<warning ");
		FlightData data = q.getSimulations().get(i).getSimulatedData();
		if (branches == 0 || data == null || data.getBranchCount() != branches) {
			report.failures.add(flight + ": QtRocket's save holds " + branches + " branches of it, OpenRocket's load "
					+ (data == null ? "no flight" : data.getBranchCount() + " branches"));
			return;
		}
		if (described.flightData().get(i).equals(original.flightData().get(i))) {
			report.failures.add(flight + ": QtRocket's save holds the input's flight, not one QtRocket ran");
		} else {
			report.checked.add(flight + ": QtRocket's save holds it (" + branches + " branches, " + points
					+ " data points, " + events + " events, " + warnings + " warnings), not the input's");
		}
		Map<String, String> stored = attributes(element.get(0));
		Map<String, String> computed = storedSummary(data);
		checkRunSummary(flight, stored, computed, data.getBranch(0), report);
		List<String> resaved = i < theirs.size() ? theirs.get(i) : null;
		// The start tag holds the summary values, which OpenRocket's re-save computes from the branches it read
		// (compared above); the rest of the element, line for line.
		boolean sameStart = resaved != null && !resaved.isEmpty() && element.get(0).equals(resaved.get(0));
		boolean sameNames = resaved != null && !resaved.isEmpty()
				&& stored.keySet().equals(attributes(resaved.get(0)).keySet());
		// QtRocket's element with OpenRocket's start tag, when it has the same summary values.
		List<String> comparable = new ArrayList<>(element);
		if (sameNames) {
			comparable.set(0, resaved.get(0));
		}
		if (resaved == null || !comparable.equals(resaved)) {
			report.failures.add(flight + ": OpenRocket's re-save writes its <flightdata> otherwise than QtRocket's "
					+ "save (" + element.size() + " lines): " + (resaved == null ? "not at all"
							: shortened(firstDifference(comparable, resaved))));
		} else {
			report.checked.add(flight + ": OpenRocket's re-save writes its <flightdata> as QtRocket's save holds it, "
					+ "line for line (" + element.size() + " lines" + (sameStart ? ")"
							: "), but for the summary values of its start tag, which it computes from the branches"));
		}
		if (i >= reloaded.flightData().size() || !reloaded.flightData().get(i).equals(described.flightData().get(i))) {
			report.failures.add(flight + ": OpenRocket's reload of its re-save differs from its load of QtRocket's "
					+ "save: " + (i >= reloaded.flightData().size() ? "no such simulation"
							: shortened(firstDifference(reloaded.flightData().get(i), described.flightData().get(i),
									"the reload's", "the load's"))));
		} else {
			report.checked.add(flight + ": OpenRocket's reload of its re-save has it bit for bit ("
					+ described.flightData().get(i).size() + " lines of values, digests and events)");
		}
	}

	/**
	 * The columns of the flights QtRocket ran (the simulations {@code input.ran()}) in OpenRocket's load of QtRocket's
	 * save {@code q}: each type of each branch is one of OpenRocket's built-in flight data types (one with a save key,
	 * FlightDataType.getTypeBySaveKey()) or the type of one of q's custom expressions, as OpenRocket's loader finds a
	 * column by its name (FlightDataBranchHandler.findFlightDataType(): its built-in types, then the document's custom
	 * expressions, else a type of its own with the symbol "Unknown"), and each custom expression of q has its column in
	 * every branch (a run computes every expression at every step, CustomExpressionSimulationListener).
	 */
	private static void checkRunColumns(Input input, OpenRocketDocument q, Report report) {
		List<FlightDataType> expressionTypes = new ArrayList<>();
		for (CustomExpression expression : q.getCustomExpressions()) {
			expressionTypes.add(expression.getType());
		}
		int failures = report.failures.size();
		for (int i : new TreeSet<>(input.ran())) {
			FlightData data = i < q.getSimulations().size() ? q.getSimulations().get(i).getSimulatedData() : null;
			if (data == null) {
				continue;
			}
			for (int b = 0; b < data.getBranchCount(); b++) {
				FlightDataBranch branch = data.getBranch(b);
				List<FlightDataType> types = List.of(branch.getTypes());
				for (FlightDataType type : types) {
					if (!isBuiltIn(type) && !containsSame(expressionTypes, type)) {
						report.failures.add("the flight QtRocket ran of simulation " + i + ", branch " + b + ": the "
								+ "column " + type.getName() + " [" + type.getSymbol() + "] is neither one of "
								+ "OpenRocket's flight data types nor a custom expression's of the design");
					}
				}
				for (FlightDataType type : expressionTypes) {
					if (!containsSame(types, type)) {
						report.failures.add("the flight QtRocket ran of simulation " + i + ", branch " + b + " has no "
								+ "column of the custom expression " + type.getName());
					}
				}
			}
		}
		if (report.failures.size() == failures) {
			report.checked.add("the columns of the flights QtRocket ran " + new TreeSet<>(input.ran()) + " are "
					+ "OpenRocket's built-in flight data types" + (expressionTypes.isEmpty() ? ""
							: " and the " + expressionTypes.size() + " custom expressions' of the design, each with "
									+ "its column (FlightDataBranchHandler finds them by name)"));
		}
	}

	/** Whether {@code type} is one of OpenRocket's built-in flight data types: the type of its save key. */
	private static boolean isBuiltIn(FlightDataType type) {
		return type.getSaveKey() != null && FlightDataType.getTypeBySaveKey(type.getSaveKey()) == type;
	}

	/** Whether {@code types} holds {@code type} itself. */
	private static boolean containsSame(List<FlightDataType> types, FlightDataType type) {
		for (FlightDataType candidate : types) {
			if (candidate == type) {
				return true;
			}
		}
		return false;
	}

	/** The custom expressions of Q against those of O and OO; reported when the document has any. */
	private static void checkCustomExpressions(Described q, Described o, Described oo, Report report) {
		String verdict = verdict(q.customExpressions(), o.customExpressions(), oo.customExpressions());
		if (verdict == null) {
			report.failures.add("the custom expressions differ from OpenRocket's: "
					+ firstDifference(q.customExpressions(), oo.customExpressions()));
		} else if (!q.customExpressions().isEmpty()) {
			report.checked.add(q.customExpressions().size() + " custom expressions as OpenRocket's "
					+ (verdict.equals("original") ? "load of the input" : "own save") + ": " + q.customExpressions());
		}
	}

	/**
	 * For a design of the tabs' scenarios ({@link Kind#GUI_TAB}), the extensions of every simulation of Q (each one's
	 * id, name and configuration, {@link #extensions}) against those of O and OO; reported when a simulation has any
	 * (the scenario of the analysis tools: those its settings dialogs added, copied, configured and deleted). The
	 * other inputs compare them elsewhere: with the golden simulation documents (an example, a test rocket, a flight
	 * QtRocket ran, the design with the 3D preferences) or the reference's (an example changed with the analysis
	 * tools, {@link #checkGoldenSimulations}); a legacy file's scripting extension differs from O's by a decision
	 * (QtRocket disables the script, an allowed change of the re-saves, D1 and E4); and every file's re-saves compare
	 * the {@code <extension>} elements line for line.
	 */
	private static void checkGuiTabExtensions(Described q, Described o, Described oo, Report report) {
		String verdict = verdict(q.extensions(), o.extensions(), oo.extensions());
		if (verdict == null) {
			report.failures.add("the simulation extensions differ from OpenRocket's: "
					+ firstDifference(q.extensions(), oo.extensions()));
		} else if (!q.extensions().isEmpty()) {
			report.checked.add(q.extensions().size() + " simulation extensions as OpenRocket's "
					+ (verdict.equals("original") ? "load of the input" : "own save") + ": " + q.extensions());
		}
	}

	/** The landing-dispersion settings of Q against those of O and OO; reported when a simulation has any. */
	private static void checkLandingDispersions(Described q, Described o, Described oo, Report report) {
		String verdict = verdict(q.landingDispersions(), o.landingDispersions(), oo.landingDispersions());
		if (verdict == null) {
			report.failures.add("the landing-dispersion settings differ from OpenRocket's: "
					+ firstDifference(q.landingDispersions(), oo.landingDispersions()));
		} else if (!q.landingDispersions().isEmpty()) {
			report.checked.add(q.landingDispersions().size() + " simulations' landing-dispersion settings as "
					+ "OpenRocket's " + (verdict.equals("original") ? "load of the input" : "own save") + ": "
					+ q.landingDispersions());
		}
	}

	private static void checkDecals(Described q, Described o, Described oo, Report report) {
		String verdict = verdict(q.decals(), o.decals(), oo.decals());
		if (verdict == null) {
			report.failures.add(
					"the decal images differ from OpenRocket's: " + firstDifference(q.decals(), oo.decals()));
		} else if (!q.decals().isEmpty()) {
			report.checked.add(q.decals().size() + " decal images as OpenRocket's "
					+ (verdict.equals("original") ? "load of the input" : "own save"));
		}
	}

	/**
	 * OpenRocket's reference for the design with the 3D preferences QtRocket's GUI set ({@link Kind#GUI_DOCPREFS}),
	 * which no OpenRocket save holds: OpenRocket's own load of the input with the eleven preferences of
	 * {@link #GUI_DOCPREFS} put through its typed putters (DocumentPreferences.putColor() of the colour, putInt() of
	 * the RenderQuality constant's ordinal, as Figure3DPreferences.saveToDocument() puts it, putBoolean()), whose
	 * preferences are {@code putLines} ({@link #documentPreferences}' lines); OpenRocket's own save of that document
	 * in the form of QtRocket's save, the first save of the load, whose design document is {@code ownText}; and
	 * OpenRocket's load of that save, {@code reloaded}, whose preferences are {@code reloadedLines}: what OpenRocket
	 * gets from its own save of the design. It is not the input and the table: OpenRocket's loader drops a
	 * {@code <pref>} of type "integer" or "double" (EntryHelper.getValueFromEntry() reads "boolean", "string",
	 * "number" and "list" alone, so DocumentPreferencesHandler.closeElement() returns at its null), although its
	 * saver writes a document's integers and doubles with these types: the level of detail of a design is lost
	 * when OpenRocket opens its own save of it.
	 */
	private record DocprefsReference(List<String> putLines, String ownText, OpenRocketDocument reloaded,
			List<String> reloadedLines) {
		/** Whether OpenRocket's load of its own save keeps the preference {@code pref}. */
		boolean keeps(GuiDocpref pref) {
			return reloaded.getDocumentPreferences().getPreferencesMap().containsKey(pref.key());
		}
	}

	/** {@link DocprefsReference} of {@code input}, loaded from {@code originalFile}, its own save in {@code file}. */
	private static DocprefsReference guiDocprefsReference(Input input, Path originalFile, Form form, Path file)
			throws Exception {
		DeterministicUuids.reseed(input.name() + "/docprefs");
		OpenRocketDocument document = load(originalFile).document();
		DocumentPreferences preferences = document.getDocumentPreferences();
		for (GuiDocpref pref : GUI_DOCPREFS) {
			switch (pref.kind()) {
				case DOCPREF_COLOR -> preferences.putColor(pref.key(), docprefColor(pref.value()));
				case DOCPREF_QUALITY -> preferences.putInt(pref.key(),
						GraphicsQualitySettings.RenderQuality.valueOf(pref.value()).ordinal());
				default -> preferences.putBoolean(pref.key(), Boolean.parseBoolean(pref.value()));
			}
		}
		List<String> putLines = documentPreferences(document);
		saveOwn(document, form, file);
		String ownText = documentText(file);
		DeterministicUuids.reseed(input.name() + "/docprefs-own");
		OpenRocketDocument reloaded = load(file).document();
		return new DocprefsReference(putLines, ownText, reloaded, documentPreferences(reloaded));
	}

	/**
	 * The document preferences and the document materials of Q against those of O and OO (the re-saves compare
	 * them too, the preferences' lines sorted, {@link #withSortedDocprefLines}); reported when the document has
	 * any. For the design with the 3D preferences QtRocket's GUI set ({@code docprefs} not null,
	 * {@link Kind#GUI_DOCPREFS}) the preferences of Q are those of OpenRocket's load of its own save of the input
	 * with the eleven of {@link #GUI_DOCPREFS} ({@link DocprefsReference#reloadedLines}), and OpenRocket's document
	 * with the eleven put has those of O and the eleven ({@link #withGuiDocprefs}: the table puts what it says).
	 */
	private static void checkDocumentPreferences(Described q, Described o, Described oo, DocprefsReference docprefs,
			Report report) {
		if (docprefs == null) {
			String preferences = verdict(q.documentPreferences(), o.documentPreferences(), oo.documentPreferences());
			if (preferences == null) {
				report.failures.add("the document preferences differ from OpenRocket's: "
						+ firstDifference(q.documentPreferences(), oo.documentPreferences()));
			} else if (!q.documentPreferences().isEmpty()) {
				report.checked.add(q.documentPreferences().size() + " document preferences as OpenRocket's "
						+ (preferences.equals("original") ? "load of the input" : "own save"));
			}
		} else {
			List<String> put = withGuiDocprefs(o.documentPreferences());
			if (!docprefs.putLines().equals(put)) {
				report.failures.add("OpenRocket's load of the input with the " + GUI_DOCPREFS.size()
						+ " 3D preferences of GUI_DOCPREFS put has other preferences than the input's and the table's: "
						+ firstDifference(docprefs.putLines(), put, "the document's", "the expected"));
			}
			if (!q.documentPreferences().equals(docprefs.reloadedLines())) {
				report.failures.add("the document preferences differ from OpenRocket's load of its own save of the "
						+ "input with the 3D preferences of GUI_DOCPREFS: "
						+ firstDifference(q.documentPreferences(), docprefs.reloadedLines()));
			} else {
				report.checked.add(q.documentPreferences().size() + " document preferences as OpenRocket's load of its "
						+ "own save of the input with the " + GUI_DOCPREFS.size() + " 3D preferences of GUI_DOCPREFS");
			}
		}
		String materials = verdict(q.documentMaterials(), o.documentMaterials(), oo.documentMaterials());
		if (materials == null) {
			report.failures.add("the document materials differ from OpenRocket's: "
					+ firstDifference(q.documentMaterials(), oo.documentMaterials()));
		} else if (!q.documentMaterials().isEmpty()) {
			report.checked.add(q.documentMaterials().size() + " document materials as OpenRocket's "
					+ (materials.equals("original") ? "load of the input" : "own save"));
		}
	}

	/**
	 * The document preferences {@code preferences} ({@link #documentPreferences}' lines, of OpenRocket's load of the
	 * input) with the lines of the eleven of {@link #GUI_DOCPREFS}, sorted as they are; a key of the table that
	 * {@code preferences} has already is replaced.
	 */
	private static List<String> withGuiDocprefs(List<String> preferences) {
		List<String> lines = new ArrayList<>();
		for (String line : preferences) {
			boolean replaced = false;
			for (GuiDocpref pref : GUI_DOCPREFS) {
				replaced |= line.startsWith(pref.key() + " = ");
			}
			if (!replaced) {
				lines.add(line);
			}
		}
		for (GuiDocpref pref : GUI_DOCPREFS) {
			lines.add(expectedDocprefLine(pref));
		}
		lines.sort(null);
		return lines;
	}

	/**
	 * The value of the 3D preference {@code pref} of {@code preferences} read back through OpenRocket's typed getter
	 * of its kind, as OpenRocket reads it, in the table's form: DocumentPreferences.getColor() as "R,G,B"; getInt() as
	 * GraphicsQualitySettings.RenderQuality, as Figure3DPreferences.getRenderQuality() (:139-145) reads it, clamped to
	 * the constants, the constant's name; getBoolean() as "true" or "false"; "not stored" without the key, and what
	 * is wrong when a getter's cast refuses the stored value.
	 */
	private static String typedDocprefValue(DocumentPreferences preferences, GuiDocpref pref) {
		if (!preferences.getPreferencesMap().containsKey(pref.key())) {
			return "not stored";
		}
		try {
			return switch (pref.kind()) {
				case DOCPREF_COLOR -> {
					java.awt.Color color = preferences.getColor(pref.key(), null);
					yield color == null ? "no colour" : color.getRed() + "," + color.getGreen() + "," + color.getBlue();
				}
				case DOCPREF_QUALITY -> {
					GraphicsQualitySettings.RenderQuality[] values = GraphicsQualitySettings.RenderQuality.values();
					int choice = preferences.getInt(pref.key(), -1);
					yield values[MathUtil.clamp(choice, 0, values.length - 1)].name();
				}
				default -> Boolean.toString(preferences.getBoolean(pref.key(), false));
			};
		} catch (ClassCastException e) {
			return "stored as another type: " + e.getMessage();
		}
	}

	/**
	 * The eleven 3D preferences of {@link #GUI_DOCPREFS} in Q's document, each read back through OpenRocket's typed
	 * getter of its kind ({@link #typedDocprefValue}) as from OpenRocket's load of its own save of the input with the
	 * eleven ({@code docprefs}), and as the table's value where that load keeps it; one it does not keep (the level
	 * of detail, a {@code <pref>} of type "integer": {@link DocprefsReference}) is not in Q's either, and is listed;
	 * those not kept are exactly the ones {@link #BUG_126_DROPPED_DOCPREFS} names for {@code input} (OpenRocket bug
	 * 126).
	 */
	private static void checkGuiDocprefValues(Input input, OpenRocketDocument q, DocprefsReference docprefs,
			Report report) {
		int failures = report.failures.size();
		int asTable = 0;
		List<String> dropped = new ArrayList<>();
		for (GuiDocpref pref : GUI_DOCPREFS) {
			String ours = typedDocprefValue(q.getDocumentPreferences(), pref);
			String theirs = typedDocprefValue(docprefs.reloaded().getDocumentPreferences(), pref);
			if (!ours.equals(theirs)) {
				report.failures.add("the 3D preference " + pref.key() + " reads " + ours + " in OpenRocket's load of "
						+ "QtRocket's save, " + theirs + " in its load of its own save");
			} else if (!docprefs.keeps(pref)) {
				dropped.add(pref.key());
			} else if (!ours.equals(pref.value())) {
				report.failures.add("the 3D preference " + pref.key() + " reads " + ours + ", GUI_DOCPREFS has "
						+ pref.value());
			} else {
				asTable++;
			}
		}
		List<String> named = new ArrayList<>(BUG_126_DROPPED_DOCPREFS.getOrDefault(input.name(), List.of()));
		named.sort(null);
		dropped.sort(null);
		if (!dropped.equals(named)) {
			report.failures.add("OpenRocket's load of its own save drops the 3D preferences " + dropped
					+ ", where BUG_126_DROPPED_DOCPREFS names " + named + " for " + input.name());
		}
		if (report.failures.size() == failures) {
			report.checked.add(asTable + " of the " + GUI_DOCPREFS.size() + " 3D preferences of GUI_DOCPREFS read back "
					+ "through OpenRocket's typed getters (getColor(), getInt() as RenderQuality, getBoolean()) as "
					+ "QtRocket's View settings set them" + (dropped.isEmpty() ? ""
							: "; " + dropped + " kept by neither OpenRocket load, of QtRocket's save or of its own "
									+ "(OpenRocket bug 126: its loader drops a <pref> of type integer, "
									+ "EntryHelper.getValueFromEntry())"));
		}
	}

	/**
	 * The {@code <pref>} lines of the {@code <docprefs>} element of the design document {@code text}, without their
	 * indentation, sorted.
	 */
	private static List<String> docprefLines(String text) {
		List<String> lines = new ArrayList<>();
		boolean inside = false;
		for (String line : lines(text)) {
			String stripped = line.strip();
			if (stripped.equals("<docprefs>")) {
				inside = true;
			} else if (stripped.equals("</docprefs>")) {
				inside = false;
			} else if (inside && stripped.startsWith("<pref ")) {
				lines.add(stripped);
			}
		}
		lines.sort(null);
		return lines;
	}

	/**
	 * The {@code <pref>} lines of QtRocket's file ({@code savedText}, its design document) are those of OpenRocket's
	 * own save of the input with the eleven preferences of {@link #GUI_DOCPREFS} ({@code docprefs}), whatever their
	 * order, and hold the eleven lines OpenRocket's saver writes for the table ({@link #expectedDocprefResaveLine}):
	 * QtRocket writes every value as OpenRocket does, the level of detail's too, which OpenRocket's loader drops.
	 */
	private static void checkGuiDocprefLines(String savedText, DocprefsReference docprefs, Report report) {
		List<String> ours = docprefLines(savedText);
		List<String> theirs = docprefLines(docprefs.ownText());
		List<String> missing = new ArrayList<>();
		for (GuiDocpref pref : GUI_DOCPREFS) {
			if (!ours.contains(expectedDocprefResaveLine(pref))) {
				missing.add(expectedDocprefResaveLine(pref));
			}
		}
		if (!ours.equals(theirs)) {
			report.failures.add("the <pref> lines of QtRocket's file differ from those of OpenRocket's own save of the "
					+ "input with the 3D preferences of GUI_DOCPREFS: " + firstDifference(ours, theirs));
		} else if (!missing.isEmpty()) {
			report.failures.add("QtRocket's file lacks the <pref> lines " + missing);
		} else {
			report.checked.add("the " + ours.size() + " <pref> lines of QtRocket's file as OpenRocket's own save of "
					+ "the input with the 3D preferences of GUI_DOCPREFS writes them, the " + GUI_DOCPREFS.size()
					+ " of the table among them");
		}
	}

	/**
	 * For a scenario of a tab: the {@code <pref>} lines of QtRocket's file ({@code savedText}, its design document)
	 * are those of OpenRocket's save of the scenario, the input ({@code inputText}), whatever their order (the order
	 * of OpenRocket's HashMap): QtRocket saves the document preferences the scenario left as OpenRocket's GUI saved
	 * them, those OpenRocket's load drops among them. The preferences of the input that OpenRocket's load of it
	 * ({@code o}) drops, by key, are exactly those {@link #BUG_126_DROPPED_DOCPREFS} names for the input, each a
	 * {@code <pref>} of type "integer" or "double" (OpenRocket bug 126), and its load of QtRocket's save
	 * ({@code q}) drops each of them too: the comparisons of the document preferences with O's
	 * ({@link #checkDocumentPreferences}) and of the re-saves cannot see them, as no OpenRocket load has them.
	 */
	private static void checkGuiTabDocprefLines(Input input, String savedText, String inputText, OpenRocketDocument o,
			OpenRocketDocument q, Report report) {
		int failures = report.failures.size();
		List<String> ours = docprefLines(savedText);
		List<String> theirs = docprefLines(inputText);
		if (!ours.equals(theirs)) {
			report.failures.add("the <pref> lines of QtRocket's file differ from those of OpenRocket's save of the "
					+ "scenario: " + firstDifference(ours, theirs));
		}
		Set<String> keptByO = escapedPreferenceKeys(o.getDocumentPreferences());
		Set<String> keptByQ = escapedPreferenceKeys(q.getDocumentPreferences());
		List<String> dropped = new ArrayList<>();
		for (String line : theirs) {
			Map<String, String> attributes = attributes(line.substring(0, line.indexOf('>') + 1));
			String key = attributes.get("key");
			String type = attributes.get("type");
			if (key == null || type == null) {
				report.failures.add("OpenRocket's save of the scenario has a <pref> line without a key or a type: "
						+ line);
				continue;
			}
			if (keptByO.contains(key)) {
				continue;
			}
			dropped.add(key);
			if (!type.equals("integer") && !type.equals("double")) {
				report.failures.add("OpenRocket's load of its save of the scenario drops the preference " + key
						+ " of type " + type + ", which OpenRocket bug 126 (a <pref> of type integer or double) does "
						+ "not explain");
			}
			if (keptByQ.contains(key)) {
				report.failures.add("OpenRocket's load of QtRocket's save keeps the preference " + key
						+ ", which its load of its save of the scenario drops");
			}
		}
		dropped.sort(null);
		List<String> named = new ArrayList<>();
		for (String key : BUG_126_DROPPED_DOCPREFS.getOrDefault(input.name(), List.of())) {
			named.add(TextUtil.escapeXML(key));
		}
		named.sort(null);
		if (!dropped.equals(named)) {
			report.failures.add("OpenRocket's load of its save of the scenario drops the preferences " + dropped
					+ ", where BUG_126_DROPPED_DOCPREFS names " + named + " for " + input.name());
		}
		if (report.failures.size() == failures && !theirs.isEmpty()) {
			report.checked.add("the " + ours.size() + " <pref> lines of QtRocket's file as OpenRocket's save of the "
					+ "scenario writes them" + (dropped.isEmpty() ? ""
							: ", " + dropped + " among them, kept by neither OpenRocket load, of QtRocket's save or of "
									+ "the scenario's (OpenRocket bug 126: its loader drops a <pref> of type integer "
									+ "or double, EntryHelper.getValueFromEntry())"));
		}
	}

	/** The keys of the document preferences {@code preferences}, as a {@code <pref>} line writes them (escaped). */
	private static Set<String> escapedPreferenceKeys(DocumentPreferences preferences) {
		Set<String> keys = new TreeSet<>();
		for (String key : preferences.getPreferencesMap().keySet()) {
			keys.add(TextUtil.escapeXML(key));
		}
		return keys;
	}

	/** The first line where {@code ours} (QtRocket's) and {@code theirs} (OpenRocket's) differ. */
	private static String firstDifference(List<String> ours, List<String> theirs) {
		return firstDifference(ours, theirs, "QtRocket's", "OpenRocket's");
	}

	/** The first line where {@code first} and {@code second} differ, or their numbers of lines. */
	private static String firstDifference(List<String> first, List<String> second, String firstName,
			String secondName) {
		for (int i = 0; i < Math.min(first.size(), second.size()); i++) {
			if (!first.get(i).equals(second.get(i))) {
				return "line " + (i + 1) + ": " + firstName + " \"" + first.get(i) + "\", " + secondName + " \""
						+ second.get(i) + "\"";
			}
		}
		return firstName + " " + first.size() + " lines, " + secondName + " " + second.size();
	}

	/** {@code text} cut after 400 characters. */
	private static String shortened(String text) {
		return text.length() <= 400 ? text : text.substring(0, 400) + " ...";
	}

	// ---------------------------------------------------------------------------------------------
	// The archive

	/** The entries of the zip archive {@code file}, by name in their order. */
	private static Map<String, byte[]> entries(Path file) throws IOException {
		Map<String, byte[]> entries = new LinkedHashMap<>();
		try (ZipInputStream in = new ZipInputStream(Files.newInputStream(file))) {
			ZipEntry entry;
			while ((entry = in.getNextEntry()) != null) {
				entries.put(entry.getName(), in.readAllBytes());
			}
		}
		return entries;
	}

	private static void checkArchive(Input input, Path saved, Path own, Report report) throws IOException {
		Map<String, byte[]> ours = entries(saved);
		Map<String, byte[]> theirs = entries(own);
		// QtRocket's preview image, which only its archive has: the entries are compared without it.
		boolean preview = ours.containsKey(PREVIEW_ENTRY) && !theirs.containsKey(PREVIEW_ENTRY);
		List<String> ourNames = new ArrayList<>(ours.keySet());
		if (preview) {
			ourNames.remove(PREVIEW_ENTRY);
		}
		if (!ourNames.equals(new ArrayList<>(theirs.keySet()))) {
			report.failures.add("the entries " + ours.keySet() + ", OpenRocket's archive " + theirs.keySet());
			return;
		}
		int failures = report.failures.size();
		if (preview) {
			checkPreview(new ArrayList<>(ours.keySet()), ours.get(PREVIEW_ENTRY), report);
		}
		int decals = 0;
		int curves = 0;
		for (Map.Entry<String, byte[]> entry : ours.entrySet()) {
			String name = entry.getKey();
			if (name.equals("rocket.ork") || (preview && name.equals(PREVIEW_ENTRY))) {
				continue;
			}
			if (!Arrays.equals(entry.getValue(), theirs.get(name))) {
				report.failures.add("the entry " + name + " differs from OpenRocket's");
				continue;
			}
			if (name.startsWith("thrustcurves/") && name.endsWith(".rse")) {
				curves++;
				checkThrustCurve(input, name, entry.getValue(), report);
			} else {
				decals++;
			}
		}
		if (report.failures.size() == failures) {
			report.checked.add("the " + theirs.size() + " entries as OpenRocket's archive (" + decals
					+ " decal images, " + curves + " thrust curves)" + (preview ? ", and QtRocket's preview image" : ""));
		}
	}

	/**
	 * The preview image {@code bytes} of QtRocket's archive, whose entries are {@code names} in their order, which
	 * OpenRocket's own archive lacks: allowed when it is the second entry, after rocket.ork (GeneralRocketSaver's
	 * order) and a PNG image that ImageIO reads, {@value #PREVIEW_WIDTH} pixels wide and {@value #PREVIEW_MIN_HEIGHT}
	 * to {@value #PREVIEW_MAX_HEIGHT} high (BasicFrame.generatePreviewImage()); a failure otherwise. OpenRocket's
	 * loader does not read it back (the other checks of the file are those of its load).
	 */
	private static void checkPreview(List<String> names, byte[] bytes, Report report) throws IOException {
		if (names.size() < 2 || !names.get(0).equals("rocket.ork") || !names.get(1).equals(PREVIEW_ENTRY)) {
			report.failures.add("the entry " + PREVIEW_ENTRY + " is not the second, after rocket.ork: " + names);
			return;
		}
		if (bytes.length < PNG_SIGNATURE.length
				|| !Arrays.equals(Arrays.copyOf(bytes, PNG_SIGNATURE.length), PNG_SIGNATURE)) {
			report.failures.add("the entry " + PREVIEW_ENTRY + " is no PNG file");
			return;
		}
		BufferedImage image = ImageIO.read(new ByteArrayInputStream(bytes));
		if (image == null) {
			report.failures.add("the entry " + PREVIEW_ENTRY + " is no image ImageIO reads");
			return;
		}
		int width = image.getWidth();
		int height = image.getHeight();
		if (width != PREVIEW_WIDTH || height < PREVIEW_MIN_HEIGHT || height > PREVIEW_MAX_HEIGHT) {
			report.failures.add("the entry " + PREVIEW_ENTRY + " is " + width + " x " + height + ", not "
					+ PREVIEW_WIDTH + " x " + PREVIEW_MIN_HEIGHT + ".." + PREVIEW_MAX_HEIGHT);
			return;
		}
		report.allowed.put("the entry " + PREVIEW_ENTRY + ", a PNG image of " + width + " x " + height
				+ " (QtRocket's GUI saves the preview of the design view, BasicFrame.generatePreviewImage(); "
				+ "OpenRocket's own archive of the input, made by its core, has none)", PREVIEW_IMAGE);
	}

	/** A thrust curve of the archive: it loads, with a curve of the digest its name gives. */
	private static void checkThrustCurve(Input input, String name, byte[] bytes, Report report) throws IOException {
		String digest = name.substring("thrustcurves/".length(), name.length() - ".rse".length());
		List<ThrustCurveMotor.Builder> motors = new GeneralMotorLoader().load(new ByteArrayInputStream(bytes),
				digest + ".rse");
		boolean compatible = false;
		for (ThrustCurveMotor.Builder builder : motors) {
			compatible |= MotorDigest.isDigestCompatible(builder.build(), digest);
		}
		if (compatible) {
			return;
		}
		List<String> loaded = new ArrayList<>();
		for (ThrustCurveMotor.Builder builder : motors) {
			ThrustCurveMotor motor = builder.build();
			loaded.add(motor.getManufacturer().getSimpleName() + " " + motor.getDesignation() + " of the digest "
					+ motor.getDigest());
		}
		// The entry has the bytes of the same entry of OpenRocket's own archive (checkArchive()).
		if (motors.isEmpty()) {
			report.failures.add("the thrust curve " + name + " holds no motor");
		} else if (input.kind() == Kind.TEST_ROCKET && SYNTHETIC_DIGEST.matcher(digest).matches()) {
			report.allowed.put("the thrust curve " + name + " " + loaded + " (a synthetic digest of TestRockets, "
					+ "which no curve gives: OpenRocket's own archive has the same bytes)", SYNTHETIC_DIGESTS);
		} else if (ALLOWED_CURVES.contains(new AllowedCurve(input.name(), name))) {
			report.allowed.put("the thrust curve " + name + " " + loaded + " (OpenRocket's RockSim writer does not "
					+ "keep the digest of this curve: OpenRocket's own archive has the same bytes)", ROCKSIM_WRITER);
		} else {
			report.failures.add("the thrust curve " + name + " " + loaded + " loads with no curve of its digest");
		}
	}

	// ---------------------------------------------------------------------------------------------
	// The re-saves, the golden simulations and the dumps

	private static void checkResaves(Input input, Set<String> inputIds, OpenRocketDocument q, OpenRocketDocument oo,
			DocprefsReference docprefs, Report report) throws IOException {
		List<String> ours = lines(
				withDrawnIdsNumbered(withoutFlightData(text(GoldenDumper.saveXml(q, true)), input.ran()), inputIds));
		List<String> theirs = lines(
				withDrawnIdsNumbered(withoutFlightData(text(GoldenDumper.saveXml(oo, true)), input.ran()), inputIds));
		int skipped = 0;
		if (docprefs != null) {
			int failures = report.failures.size();
			int before = ours.size();
			ours = withoutGuiDocprefLines(ours, docprefs, report);
			if (report.failures.size() != failures) {
				return;
			}
			skipped = before - ours.size();
		}
		// The <pref> lines in one order on both sides: OpenRocket's re-save writes them in the order of its
		// HashMap, which for keys of one bucket is the order its load put them in, the order of the file it read
		// (QtRocket's, OpenRocket's own).
		boolean reordered = !docprefRuns(ours).equals(docprefRuns(theirs));
		ours = withSortedDocprefLines(ours);
		theirs = withSortedDocprefLines(theirs);
		if (ours.size() != theirs.size()) {
			report.failures.add("OpenRocket's re-save of QtRocket's save has " + ours.size()
					+ " lines, its re-save of its own save " + theirs.size() + ": " + firstDifference(ours, theirs));
			return;
		}
		int shown = 0;
		for (int i = 0; i < ours.size(); i++) {
			String mine = ours.get(i).strip();
			String own = theirs.get(i).strip();
			if (mine.equals(own)) {
				continue;
			}
			AllowedChange rule = null;
			for (AllowedChange candidate : ALLOWED_RESAVE_CHANGES) {
				if (candidate.input().equals(input.name()) && candidate.ownLine().equals(own)
						&& candidate.qtRocketLine().equals(mine)) {
					rule = candidate;
				}
			}
			if (rule != null) {
				report.allowed.put("re-save line " + (i + 1) + " \"" + mine + "\" where OpenRocket's own has \"" + own
						+ "\" (" + rule.decision() + ")", rule.name());
			} else if (shown++ < MAX_SHOWN) {
				report.failures.add("re-save line " + (i + 1) + ": \"" + mine + "\", OpenRocket's own \"" + own + "\"");
			}
		}
		if (shown > MAX_SHOWN) {
			report.failures.add((shown - MAX_SHOWN) + " more differing lines of the re-saves");
		}
		if (shown == 0) {
			report.checked.add("OpenRocket's re-save (" + ours.size() + " lines) as of its own save"
					+ (input.ran().isEmpty() ? "" : ", without the <flightdata> of the flights QtRocket ran")
					+ (docprefs == null ? ""
							: ", without the " + skipped + " <pref> lines of GUI_DOCPREFS that OpenRocket's load keeps "
									+ "in its re-save of QtRocket's save")
					+ (reordered ? ", the <pref> lines of <docprefs> in one order on both sides (OpenRocket's HashMap "
							+ "order follows the order of the file its load read)" : ""));
		}
	}

	/**
	 * The lines {@code lines} of a re-save with the {@code <pref>} lines of its {@code <docprefs>} element (the run
	 * of them right after its start tag, before {@code <docmaterials>}) sorted by their text without indentation;
	 * every other line where it was.
	 */
	private static List<String> withSortedDocprefLines(List<String> lines) {
		List<String> sorted = new ArrayList<>(lines);
		for (int start = 0; start < sorted.size(); start++) {
			if (!sorted.get(start).strip().equals("<docprefs>")) {
				continue;
			}
			int end = docprefRunEnd(sorted, start);
			List<String> prefs = new ArrayList<>(sorted.subList(start + 1, end));
			prefs.sort((a, b) -> a.strip().compareTo(b.strip()));
			for (int i = 0; i < prefs.size(); i++) {
				sorted.set(start + 1 + i, prefs.get(i));
			}
			start = end - 1;
		}
		return sorted;
	}

	/**
	 * The {@code <pref>} lines of the {@code <docprefs>} elements of the lines {@code lines} of a re-save (the run of
	 * them right after each start tag, {@link #withSortedDocprefLines}), without their indentation, in their order.
	 */
	private static List<String> docprefRuns(List<String> lines) {
		List<String> prefs = new ArrayList<>();
		for (int start = 0; start < lines.size(); start++) {
			if (!lines.get(start).strip().equals("<docprefs>")) {
				continue;
			}
			int end = docprefRunEnd(lines, start);
			for (int i = start + 1; i < end; i++) {
				prefs.add(lines.get(i).strip());
			}
			start = end - 1;
		}
		return prefs;
	}

	/**
	 * The index after the run of {@code <pref>} lines that follows the {@code <docprefs>} start tag at {@code start}
	 * of {@code lines}.
	 */
	private static int docprefRunEnd(List<String> lines, int start) {
		int end = start + 1;
		while (end < lines.size() && lines.get(end).strip().startsWith("<pref ")) {
			end++;
		}
		return end;
	}

	/**
	 * The lines {@code lines} of OpenRocket's re-save of Q without the {@code <pref>} lines of {@link #GUI_DOCPREFS}
	 * ({@link #expectedDocprefResaveLine}, compared without their indentation) that OpenRocket's load of its own save
	 * of the input with the table keeps ({@link DocprefsReference#keeps}: all but the level of detail), each of which
	 * has to be there exactly once, inside the {@code <docprefs>} element: a failure otherwise. A line of the table
	 * that load drops is left: its re-save of its own save has none, so the comparison fails on it.
	 */
	private static List<String> withoutGuiDocprefLines(List<String> lines, DocprefsReference docprefs,
			Report report) {
		int start = -1;
		int end = -1;
		for (int i = 0; i < lines.size(); i++) {
			String line = lines.get(i).strip();
			if (line.equals("<docprefs>")) {
				start = i;
			} else if (line.equals("</docprefs>")) {
				end = i;
			}
		}
		Set<Integer> removed = new TreeSet<>();
		for (GuiDocpref pref : GUI_DOCPREFS) {
			if (!docprefs.keeps(pref)) {
				continue;
			}
			String expected = expectedDocprefResaveLine(pref);
			List<Integer> found = new ArrayList<>();
			for (int i = 0; i < lines.size(); i++) {
				if (lines.get(i).strip().equals(expected)) {
					found.add(i);
				}
			}
			if (found.size() != 1) {
				report.failures.add("OpenRocket's re-save of QtRocket's save has the line '" + expected + "' "
						+ found.size() + " times, not once");
			} else if (found.get(0) <= start || found.get(0) >= end) {
				report.failures.add("OpenRocket's re-save of QtRocket's save has the line '" + expected + "' outside "
						+ "<docprefs>");
			} else {
				removed.add(found.get(0));
			}
		}
		List<String> kept = new ArrayList<>();
		for (int i = 0; i < lines.size(); i++) {
			if (!removed.contains(i)) {
				kept.add(lines.get(i));
			}
		}
		return kept;
	}

	private static String text(byte[] bytes) {
		return new String(bytes, StandardCharsets.UTF_8);
	}

	private static List<String> lines(String text) {
		return List.of(text.split("\n", -1));
	}

	/**
	 * For an example, a flight QtRocket ran of an example, the example with the 3D preferences QtRocket's GUI set, an
	 * example QtRocket's GUI changed, or a test rocket: the options and extensions of every simulation of Q, made
	 * reproducible as the harness makes them (SimulationDumper.makeReproducible), are those of the golden simulation
	 * document; for an example (whose re-save was written before the harness changed the options) also the harness's
	 * record of what it changed. For an example QtRocket's GUI changed, the extensions are those of the reference
	 * {@code reference} (O: the example with the changes OpenRocket's API made), in the goldens' form.
	 */
	private static void checkGoldenSimulations(Arguments a, Input input, OpenRocketDocument q,
			OpenRocketDocument reference, Report report) throws IOException {
		if (input.kind() != Kind.EXAMPLE && input.kind() != Kind.GUI_RUN && input.kind() != Kind.GUI_DOCPREFS
				&& input.kind() != Kind.GUI_EDIT && input.kind() != Kind.TEST_ROCKET) {
			return;
		}
		List<Simulation> simulations = q.getSimulations();
		if (simulations.size() != input.simulations().size()) {
			report.failures.add(simulations.size() + " simulations, the goldens " + input.simulations().size());
			return;
		}
		int failures = report.failures.size();
		for (int i = 0; i < simulations.size(); i++) {
			JsonObject golden = JsonParser.parseString(Files.readString(a.goldens.resolve(input.simulations().get(i))))
					.getAsJsonObject();
			SimulationOptions options = simulations.get(i).getOptions().clone();
			Map<String, Object> harness = SimulationDumper.makeReproducible(options);
			compareJson("simulation " + i + " options", SimulationDumper.options(options), golden.get("options"),
					report);
			JsonElement extensions = input.kind() == Kind.GUI_EDIT
					? JsonParser.parseString(new String(
							Json.bytes(SimulationDumper.extensions(reference.getSimulations().get(i))),
							StandardCharsets.UTF_8))
					: golden.get("extensions");
			compareJson("simulation " + i + " extensions", SimulationDumper.extensions(simulations.get(i)),
					extensions, report);
			if (input.kind() == Kind.EXAMPLE || input.kind() == Kind.GUI_RUN || input.kind() == Kind.GUI_DOCPREFS
					|| input.kind() == Kind.GUI_EDIT) {
				compareJson("simulation " + i + " harness", harness, golden.get("harness"), report);
			}
		}
		if (report.failures.size() == failures) {
			report.checked.add("the options " + (input.kind() == Kind.GUI_EDIT ? "" : "and extensions ") + "of "
					+ simulations.size() + " simulations as the golden simulations'"
					+ (input.kind() == Kind.GUI_EDIT ? ", their extensions as the reference's" : ""));
		}
	}

	private static void compareJson(String what, Object ours, JsonElement golden, Report report) {
		JsonElement parsed = JsonParser.parseString(new String(Json.bytes(ours), StandardCharsets.UTF_8));
		if (!parsed.equals(golden)) {
			report.failures.add(what + ": " + parsed + ", expected " + golden);
		}
	}

	/** The geometry, mass and aerodynamics documents of a settled design, as GoldenDumper writes them. */
	private static List<byte[]> dumps(String name, OpenRocketDocument document, WarningSet loadWarnings) {
		Rocket rocket = document.getRocket();
		ComponentIndex index = new ComponentIndex(rocket);
		AutomaticDimensions.settle(rocket, index);
		return List.of(Json.bytes(GeometryDumper.dump(name, rocket, index, loadWarnings)),
				Json.bytes(MassDumper.dump(name, rocket, index)), Json.bytes(AeroDumper.dump(name, rocket, index)));
	}

	private static final List<String> DUMP_FILES = List.of("geometry.json", "mass.json", "aero.json");

	/**
	 * The dumps of Q against the goldens (an example, the example of a flight QtRocket ran and that with the 3D
	 * preferences QtRocket's GUI set) or those of OO
	 * (when the components have the same ids in both). For a scenario of a tab, whose dumps name the
	 * configurations by their ids, the ids that {@code inputIds} does not hold (those the configurations New and
	 * Duplicate made: drawn by QtRocket's GUI at random, by DeterministicUuids in OpenRocket's run) are numbered
	 * on both sides first, as in the re-saves.
	 */
	private static void checkDumps(Arguments a, Input input, Set<String> inputIds, Loaded qtRocket,
			Loaded ownLoad, Described q, Described oo, Report report) throws IOException {
		List<byte[]> expected;
		String reference;
		boolean example = input.kind() == Kind.EXAMPLE || input.kind() == Kind.GUI_RUN
				|| input.kind() == Kind.GUI_DOCPREFS;
		if (example) {
			expected = new ArrayList<>();
			for (String file : DUMP_FILES) {
				expected.add(Files.readAllBytes(a.goldens.resolve(input.example()).resolve(file)));
			}
			reference = "the goldens";
		} else if (q.componentIds().equals(oo.componentIds())) {
			// The warnings are checked on their own; the design is compared here.
			expected = dumps(input.name(), ownLoad.document(), new WarningSet());
			reference = "those of OpenRocket's own save";
		} else {
			String drawn = switch (input.kind()) {
				case GUI, GUI_TAB -> "drawn by QtRocket's GUI, and by DeterministicUuids for OpenRocket's save of the "
						+ "scenario";
				case GUI_IMPORT -> "drawn by the two imports of the RockSim file, which names none";
				default -> "drawn by the loaders";
			};
			report.notCompared.add("geometry.json, mass.json and aero.json: the components have other ids than in "
					+ "OpenRocket's own save (" + drawn + "), and OpenRocket's sums follow the ids in the last bit");
			return;
		}
		WarningSet warnings = example ? qtRocket.warnings() : new WarningSet();
		// An example's goldens name the example as their input.
		List<byte[]> ours = dumps(example ? input.example() : input.name(), qtRocket.document(), warnings);
		boolean numbered = input.kind() == Kind.GUI_TAB;
		int failures = report.failures.size();
		for (int i = 0; i < DUMP_FILES.size(); i++) {
			String mine = text(ours.get(i));
			String theirs = text(expected.get(i));
			boolean same;
			if (numbered) {
				mine = withDrawnIdsNumbered(mine, inputIds);
				theirs = withDrawnIdsNumbered(theirs, inputIds);
				same = mine.equals(theirs);
			} else {
				same = Arrays.equals(ours.get(i), expected.get(i));
			}
			if (!same) {
				report.failures.add(DUMP_FILES.get(i) + " differs from " + reference + ": "
						+ firstDifference(lines(mine), lines(theirs)));
			}
		}
		if (report.failures.size() == failures) {
			report.checked.add("geometry.json, mass.json and aero.json after settling as " + reference
					+ (numbered ? ", the ids of the configurations the scenario made numbered" : ""));
		}
	}

	// ---------------------------------------------------------------------------------------------
	// The RockSim export

	/** A number of a re-save, as Double.toString() and the saver's fixed decimals write it. */
	private static final Pattern NUMBER_PATTERN = Pattern.compile("[-+]?[0-9]+(?:\\.[0-9]*)?(?:[eE][-+]?[0-9]+)?");

	/**
	 * The RockSim file {@code saved} QtRocket's GUI exported ({@link #GUI_EXPORT_INPUT}) against OpenRocket's own export
	 * of the example, the goldens' {@code export.rkt} ({@code input.source()}), as OpenRocket imports both: QtRocket's
	 * loads without a warning; the depth, class and name of each of its components are those export.json beside it
	 * records of the import of OpenRocket's own ({@code reimportComponents}), in their order; and OpenRocketSaver's
	 * re-save of it is that of the import of OpenRocket's own, line for line, the ids, which a RockSim file does not
	 * name, numbered on both sides and each number within {@value #ROCKSIM_NUMBER_TOLERANCE}, relative to the larger or
	 * absolute. The texts of the two exports are not compared here: the C++ golden tests RockSimExportGolden and
	 * RockSimExportExitGolden compare them for every design of the goldens.
	 */
	private static Report checkRockSimExport(Injectors injectors, Input input, Path saved) {
		Report report = new Report(saved.getFileName().toString());
		System.err.println("[interop] " + report.file);
		Injector previous = Application.getInjector();
		Application.setInjector(injectors.of(input.kind()));
		try {
			DeterministicUuids.reseed(input.name() + "/original");
			Loaded original = load(input.source());
			DeterministicUuids.reseed(input.name() + "/qtrocket");
			Loaded qtRocket = load(saved);
			if (qtRocket.warningTexts().isEmpty()) {
				report.checked.add("imported without a warning");
			} else {
				report.failures.add("OpenRocket's import warns: " + qtRocket.warningTexts());
			}
			checkReimportedComponents(input, qtRocket.document(), report);
			checkRockSimResaves(qtRocket.document(), original.document(), report);
		} catch (Exception e) {
			report.failures.add("the check stopped: " + e);
		} finally {
			Application.setInjector(previous);
		}
		return report;
	}

	/**
	 * The components of OpenRocket's import {@code document} of QtRocket's export, each as "depth class name" in the
	 * tree's order, against {@code reimportComponents} of the export.json beside the golden export.
	 */
	private static void checkReimportedComponents(Input input, OpenRocketDocument document, Report report)
			throws IOException {
		Path file = input.source().resolveSibling("export.json");
		JsonObject golden = JsonParser.parseString(Files.readString(file)).getAsJsonObject();
		if (!golden.get("input").getAsString().equals(input.example())) {
			report.failures.add(file + " is of " + golden.get("input") + ", not of " + input.example());
			return;
		}
		List<String> expected = new ArrayList<>();
		for (JsonElement element : golden.getAsJsonArray("reimportComponents")) {
			JsonObject component = element.getAsJsonObject();
			if (component.get("file").getAsString().equals(ROCKSIM_EXPORT_FILE)) {
				expected.add(component.get("depth").getAsInt() + " " + component.get("class").getAsString() + " "
						+ component.get("name").getAsString());
			}
		}
		List<String> components = new ArrayList<>();
		addComponentLines(document.getRocket(), 0, components);
		if (components.equals(expected) && !expected.isEmpty()) {
			report.checked.add(components.size() + " components (depth, class and name) as OpenRocket's import of its "
					+ "own export");
		} else {
			report.failures.add("the components differ from OpenRocket's import of its own export: "
					+ firstDifference(components, expected));
		}
	}

	/** Adds the line "depth class name" of {@code component} and of every component below it to {@code lines}. */
	private static void addComponentLines(RocketComponent component, int depth, List<String> lines) {
		lines.add(depth + " " + component.getClass().getName() + " " + component.getName());
		for (RocketComponent child : component.getChildren()) {
			addComponentLines(child, depth + 1, lines);
		}
	}

	/**
	 * OpenRocket's re-save of its import {@code qtRocket} of QtRocket's export against that of its import {@code own} of
	 * its own export: the same lines, every id numbered and the numbers within {@value #ROCKSIM_NUMBER_TOLERANCE}.
	 */
	private static void checkRockSimResaves(OpenRocketDocument qtRocket, OpenRocketDocument own, Report report)
			throws IOException {
		List<String> ours = lines(withDrawnIdsNumbered(text(GoldenDumper.saveXml(qtRocket, true)), Set.of()));
		List<String> theirs = lines(withDrawnIdsNumbered(text(GoldenDumper.saveXml(own, true)), Set.of()));
		if (ours.size() != theirs.size()) {
			report.failures.add("OpenRocket's re-save of its import of QtRocket's export has " + ours.size()
					+ " lines, that of its own export " + theirs.size() + ": " + firstDifference(ours, theirs));
			return;
		}
		int near = 0;
		int different = 0;
		for (int i = 0; i < ours.size(); i++) {
			if (ours.get(i).equals(theirs.get(i))) {
				continue;
			}
			if (equalButForNearNumbers(ours.get(i), theirs.get(i))) {
				near++;
			} else if (different++ < MAX_SHOWN) {
				report.failures.add("re-save line " + (i + 1) + ": \"" + ours.get(i).strip() + "\", OpenRocket's own \""
						+ theirs.get(i).strip() + "\"");
			}
		}
		if (different > MAX_SHOWN) {
			report.failures.add((different - MAX_SHOWN) + " more differing lines of the re-saves");
		}
		if (different == 0) {
			report.checked.add("OpenRocket's re-save (" + ours.size() + " lines) as of its import of its own export, "
					+ (near == 0 ? "every line alike" : near + " lines with numbers within " + ROCKSIM_NUMBER_TOLERANCE));
		}
	}

	/**
	 * Whether the lines {@code first} and {@code second} are one text but for their numbers, each within
	 * {@value #ROCKSIM_NUMBER_TOLERANCE} of the other's at its place, relative to the larger or absolute.
	 */
	private static boolean equalButForNearNumbers(String first, String second) {
		if (!NUMBER_PATTERN.matcher(first).replaceAll("#").equals(NUMBER_PATTERN.matcher(second).replaceAll("#"))) {
			return false;
		}
		Matcher ours = NUMBER_PATTERN.matcher(first);
		Matcher theirs = NUMBER_PATTERN.matcher(second);
		while (ours.find() && theirs.find()) {
			double a = Double.parseDouble(ours.group());
			double b = Double.parseDouble(theirs.group());
			if (Math.abs(a - b) > ROCKSIM_NUMBER_TOLERANCE * Math.max(1, Math.max(Math.abs(a), Math.abs(b)))) {
				return false;
			}
		}
		return true;
	}

	// ---------------------------------------------------------------------------------------------
	// The report

	/** Prints the reports and a summary; returns the exit status. */
	private static int printReports(List<Report> reports, int inputs) {
		int failed = 0;
		Map<String, Integer> allowed = new TreeMap<>();
		for (Report report : reports) {
			boolean ok = report.failures.isEmpty();
			failed += ok ? 0 : 1;
			System.out.println();
			System.out.println(report.file + ": " + (ok ? "OK" : "FAILED"));
			for (String line : report.checked) {
				System.out.println("  checked: " + line);
			}
			for (Map.Entry<String, String> line : report.allowed.entrySet()) {
				System.out.println("  allowed: " + line.getKey());
				allowed.merge(line.getValue(), 1, Integer::sum);
			}
			for (String line : report.notCompared) {
				System.out.println("  not compared: " + line);
			}
			for (String line : report.failures) {
				System.out.println("  FAILED: " + line);
			}
		}
		System.out.println();
		List<String> wrongCounts = new ArrayList<>();
		Set<String> names = new TreeSet<>(EXPECTED_ALLOWANCES.keySet());
		names.addAll(allowed.keySet());
		for (String name : names) {
			int expected = EXPECTED_ALLOWANCES.getOrDefault(name, 0);
			int found = allowed.getOrDefault(name, 0);
			if (found != expected) {
				wrongCounts.add(name + " " + found + " times, not " + expected);
			}
		}
		for (String line : wrongCounts) {
			System.out.println("FAILED: an allowance used otherwise than expected: " + line);
		}
		System.out.println("InteropCheck: " + inputs + " inputs, " + reports.size() + " files, " + failed
				+ " failed; allowed: " + (allowed.isEmpty() ? "nothing" : allowed)
				+ (wrongCounts.isEmpty() ? "" : "; " + wrongCounts.size() + " allowances used otherwise than expected"));
		return failed == 0 && wrongCounts.isEmpty() ? 0 : 1;
	}
}
