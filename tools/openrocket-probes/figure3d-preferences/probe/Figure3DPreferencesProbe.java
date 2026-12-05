package probe;

import java.util.Arrays;
import java.util.HashMap;
import java.util.Map;
import java.util.TreeMap;
import java.util.prefs.AbstractPreferences;
import java.util.prefs.BackingStoreException;
import java.util.prefs.Preferences;

import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preferences.DocumentPreferences;
import info.openrocket.swing.gui.figure3d.scene.properties.DisplaySettings;
import info.openrocket.swing.gui.figure3d.scene.properties.DisplaySettings.RenderMode;
import info.openrocket.swing.gui.figure3d.scene.properties.Figure3DPreferences;
import info.openrocket.swing.gui.figure3d.scene.properties.Figure3DPreferences.Values;
import info.openrocket.swing.gui.figure3d.scene.properties.GraphicsQualitySettings;
import info.openrocket.swing.gui.figure3d.scene.properties.GraphicsQualitySettings.RenderQuality;
import info.openrocket.swing.gui.figure3d.scene.properties.RenderingConfiguration;
import info.openrocket.swing.gui.figure3d.scene.properties.ViewportDimensions;
import info.openrocket.swing.gui.figure3d.scene.properties.VisualEffectsSettings;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * Milestone 6 run 1, part C2 (from the M6 settings scout's SettingsProbe): what OpenRocket's 3D view settings model
 * (swing gui/figure3d/scene/properties: GraphicsQualitySettings, VisualEffectsSettings, DisplaySettings,
 * ViewportDimensions, RenderingConfiguration and Figure3DPreferences) gives and stores, headless, for the cases
 * QtRocket's figure3d settings model (include/QtRocket/figure3d: GraphicsQualitySettings, VisualEffectsSettings,
 * DisplaySettings, ViewportDimensions, RenderingConfiguration, View3DPreferences) is compared on.
 *
 * The application preferences are a SwingPreferences whose typed accessors read and write an in-memory node of
 * their own without storing the default on a read, as swing's ServicesForTesting.PreferencesForTesting (the store
 * Figure3DPreferencesTest uses) and QtRocket's InMemoryPreferences do. The document preferences are OpenRocket's
 * own DocumentPreferences, always holding values of the types the getters cast to (a value of another type is a
 * ClassCastException in Java and the default in QtRocket, a documented deviation pinned by hand).
 *
 * Every line is a case: its operation, its inputs and "->" its result. An application store prints as app{...},
 * its keys sorted, each key="stored text", except that a store a save wrote prints the drag sensitivity as the hex of
 * Double.doubleToLongBits of its getDouble() (the text of a double is Double.toString here and the shortest digits
 * in QtRocket). A document store prints as doc{...}, its keys sorted, each key=type:value (a double as the hex of
 * its bits, a string quoted). A float prints as the hex of Float.floatToIntBits; a value preceded by '~' instead of
 * '=' comes through Math.pow and is compared within 1 ulp, every other one exactly. Some lines end with " # " and
 * decimals for the reader, which the test ignores. tests/core/figure3d/figure3d_preferences_probe_tests.cpp
 * compares QtRocket's results with it, line by line.
 */
public final class Figure3DPreferencesProbe {

	private static final String QUALITY = ApplicationPreferences.OPENGL_RENDER_QUALITY;
	private static final String AA = ApplicationPreferences.OPENGL_ENABLE_AA;
	private static final String MSAA = ApplicationPreferences.OPENGL_ENABLE_MSAA;
	private static final String SHADOWS = ApplicationPreferences.OPENGL_ENABLE_SHADOWS;
	private static final String AO = ApplicationPreferences.OPENGL_ENABLE_AMBIENT_OCCLUSION;
	private static final String REDUCE = ApplicationPreferences.OPENGL_REDUCE_EFFECTS_DURING_INTERACTION;
	private static final String ROUGHNESS = ApplicationPreferences.OPENGL_ENABLE_ROUGHNESS_BUMP;
	private static final String AXES = ApplicationPreferences.OPENGL_SHOW_ORIGIN_AXES;
	private static final String LIGHTS = ApplicationPreferences.OPENGL_SHOW_LIGHT_VISUALIZERS;
	private static final String PIVOT = ApplicationPreferences.OPENGL_SHOW_CAMERA_POINT_OF_INTEREST;
	private static final String DRAG = ApplicationPreferences.OPENGL_DRAG_ROTATION_SENSITIVITY;
	private static final String ROTATE = ApplicationPreferences.OPENGL_ROTATE_ROCKET_ON_DRAG;
	private static final String CARETS = ApplicationPreferences.OPENGL_SCALE_CARETS_WITH_VIEW;

	private static final String DOC_QUALITY = DocumentPreferences.PREF_3D_RENDER_QUALITY;
	private static final String DOC_SHADOWS = DocumentPreferences.PREF_3D_SHADOWS_ENABLED;
	private static final String DOC_AO = DocumentPreferences.PREF_3D_AMBIENT_OCCLUSION_ENABLED;
	private static final String DOC_ROUGHNESS = DocumentPreferences.PREF_3D_ROUGHNESS_BUMP_ENABLED;
	private static final String DOC_AXES = DocumentPreferences.PREF_3D_ORIGIN_AXES_VISIBLE;
	private static final String DOC_LIGHTS = DocumentPreferences.PREF_3D_LIGHT_VISUALIZERS_VISIBLE;
	private static final String DOC_PIVOT = DocumentPreferences.PREF_3D_CAMERA_POINT_OF_INTEREST_VISIBLE;
	private static final String DOC_ROTATE = DocumentPreferences.PREF_3D_ROTATE_ROCKET_ON_DRAG;
	private static final String DOC_CARETS = DocumentPreferences.PREF_3D_CARET_SCALE_WITH_VIEW;

	// --- the application stores -------------------------------------------------------------------------------------

	private static final String[] APP_EMPTY = {};
	private static final String[] APP_DEFAULTS = {QUALITY, "2", AA, "true", MSAA, "true", SHADOWS, "false", AO, "false",
			ROUGHNESS, "true", AXES, "false", LIGHTS, "false", PIVOT, "false", ROTATE, "true", DRAG, "1.0", CARETS,
			"false"};
	private static final String[] APP_OTHERS = {QUALITY, "0", AA, "false", MSAA, "false", SHADOWS, "true", AO, "true",
			ROUGHNESS, "false", AXES, "true", LIGHTS, "true", PIVOT, "true", ROTATE, "false", DRAG, "2.5", CARETS,
			"true"};
	private static final String[] APP_QUALITY_SEVEN = {QUALITY, "7"};
	private static final String[] APP_OTHERS_REDUCED = {QUALITY, "0", AA, "false", MSAA, "false", SHADOWS, "true", AO,
			"true", REDUCE, "true", ROUGHNESS, "false", AXES, "true", LIGHTS, "true", PIVOT, "true", ROTATE, "false",
			DRAG, "2.5", CARETS, "true"};

	private static final String[] QUALITY_TEXTS = {"0", "1", "2", "3", "7", "-1", "+1", "-0", "2.0", "abc", "", " 1",
			"2147483648", "-2147483648"};
	private static final String[] SHADOWS_TEXTS = {"true", "TRUE", "True", "tRuE", "yes", "1", "", " true", "false",
			"FALSE"};
	private static final String[] MSAA_TEXTS = {"false", "FALSE", "no", "0", ""};
	private static final String[] ROTATE_TEXTS = {"False", "off"};
	private static final String[] DRAG_TEXTS = {"1.0", "9.0", "5.0", "5.000001", "0.01", "0.05", "0.049999999",
			"0.05000000074505806", "0", "-0.0", "-3", "abc", "NaN", "-NaN", "Infinity", "-Infinity", "", " 2.5 ",
			"1.100000023841858", "1.1", "1e-400", "1E2", "+0.25", ".5", "5."};

	// --- the document stores (key, value pairs: Boolean, Integer, Double or String) ------------------------------------

	private static final Object[] DOC_EMPTY = {};
	private static final Object[] DOC_OTHERS = {DOC_QUALITY, 0, DOC_SHADOWS, true, DOC_AO, true, DOC_ROUGHNESS, false,
			DOC_AXES, true, DOC_LIGHTS, true, DOC_PIVOT, true, DOC_ROTATE, false, DOC_CARETS, true};
	private static final Object[] DOC_DEFAULTS = {DOC_QUALITY, 2, DOC_SHADOWS, false, DOC_AO, false, DOC_ROUGHNESS,
			true, DOC_AXES, false, DOC_LIGHTS, false, DOC_PIVOT, false, DOC_ROTATE, true, DOC_CARETS, false};
	private static final Object[] DOC_UNRELATED = {DocumentPreferences.PREF_3D_BACKGROUND_COLOR, "1,2,3",
			DocumentPreferences.PREF_SHOW_WARNINGS, false, "RocketPanel.3DDragRotationSensitivity", 3.5, MSAA, false};
	private static final Object[] DOC_SCOUT = {DOC_SHADOWS, false, DOC_QUALITY, 2, DOC_ROUGHNESS, true, DOC_AXES,
			true};
	private static final Object[] DOC_SHADOWS_TEXT = {DOC_SHADOWS, "true"};
	private static final int[] DOC_QUALITIES = {0, 1, 2, 3, 9, -1, -3, Integer.MIN_VALUE, Integer.MAX_VALUE};

	// --- the values ---------------------------------------------------------------------------------------------------

	private static final Values DEFAULTS = new Values(RenderQuality.HIGH, true, true, false, false, true, false, false,
			false, true, 1.0f, false);
	private static final Values OTHERS = new Values(RenderQuality.LOW, false, false, true, true, false, true, true, true,
			false, 2.5f, true);
	private static final float[] DRAGS = {1.1f, 0.01f, 0.05f, 0.049999997f, 9.0f, 5.0f, 0.0f, -0.0f, -2.0f,
			Float.NaN, Float.POSITIVE_INFINITY, Float.NEGATIVE_INFINITY, 1.0e-30f, 3.4028235e38f};

	private static final float[] AMOUNTS = {-1.0f, -0.0f, 0.0f, 1.0e-3f, 0.0625f, 0.125f, 0.3f, 0.5f, 0.75f, 0.999f,
			1.0f, 1.5f, Float.NaN, Float.POSITIVE_INFINITY, Float.NEGATIVE_INFINITY};
	private static final float[] EFFECT_DRAGS = {1.0f, 0.0f, 0.01f, 0.05f, 0.049999997f, 9.0f, -1.0f, -0.0f,
			Float.NaN, Float.POSITIVE_INFINITY, Float.NEGATIVE_INFINITY};
	private static final float[] AMBIENTS = {0.1f, 0.5f, 0.0f, -0.0f, -1.0f, 2.0f, Float.NaN,
			Float.NEGATIVE_INFINITY};

	private static final int[][] VIEWPORTS = {{800, 600, 800, 600}, {800, 600, 1600, 1200}, {801, 601, 1001, 751},
			{640, 480, 960, 720}, {1280, 720, 1600, 900}, {100, 100, 175, 175}, {3, 7, 4, 9}, {0, 0, 0, 0},
			{640, 0, 800, 0}, {0, 480, 0, 600}, {1, 1, 0, 0}};
	private static final int[] WINDOW_COORDINATES = {0, 1, 2, 3, 5, 7, 10, 99, 100, 333, 1000, -1, -3, -5, -7};

	public static void main(String[] args) throws Exception {
		qualitySettings();
		visualEffects();
		displaySettings();
		viewports();
		applicationLoad();
		documentLoad();
		save();
		saveToDocument();
		apply();
		listeners();
	}

	// --- GraphicsQualitySettings ------------------------------------------------------------------------------------

	private static void qualitySettings() {
		System.out.println("== quality settings");
		GraphicsQualitySettings settings = new GraphicsQualitySettings();
		System.out.println("quality.defaults -> " + quality(settings));
		settings.setQuality(RenderQuality.LOW);
		settings.setXrayOpacity(0.5f);
		settings.setBackfaceCullingEnabled(false);
		settings.setRoughnessBumpEnabled(false);
		settings.setFXAAEnabled(false);
		settings.setMSAAEnabled(false);
		settings.setShadowsEnabled(true);
		settings.setAmbientOcclusionEnabled(true);
		settings.setReduceEffectsDuringInteraction(true);
		System.out.println("quality.set -> " + quality(settings));
		settings.resetToDefaults();
		System.out.println("quality.reset -> " + quality(settings));
		for (RenderQuality level : RenderQuality.values()) {
			for (boolean msaa : new boolean[] {true, false}) {
				for (boolean roughness : new boolean[] {true, false}) {
					GraphicsQualitySettings q = new GraphicsQualitySettings();
					q.setQuality(level);
					q.setMSAAEnabled(msaa);
					q.setRoughnessBumpEnabled(roughness);
					System.out.println("quality " + level + " msaa=" + msaa + " roughness=" + roughness + " -> samples="
							+ q.getSceneSampleCount() + " bump=" + q.isRoughnessBumpRendered() + " shadowScale="
							+ hex(q.getShadowResolutionScale()) + " aoSamples=" + q.getAmbientOcclusionSampleCount()
							+ " aoRadius=" + hex(q.getAmbientOcclusionRadius()) + " aoStrength="
							+ hex(q.getAmbientOcclusionStrength()) + " aoBias=" + hex(q.getAmbientOcclusionBias())
							+ " # " + q.getShadowResolutionScale() + " " + q.getAmbientOcclusionRadius() + " "
							+ q.getAmbientOcclusionStrength() + " " + q.getAmbientOcclusionBias());
				}
			}
		}
		for (RenderQuality level : RenderQuality.values()) {
			GraphicsQualitySettings q = new GraphicsQualitySettings();
			q.setQuality(level);
			for (float amount : AMOUNTS) {
				float strength = q.getRoughnessStrength(amount);
				float frequency = q.getRoughnessFrequency(amount);
				System.out.println("roughness " + level + " amount=" + hex(amount) + " -> strength"
						+ (level == RenderQuality.HIGH ? "=" : "~") + hex(strength) + " frequency=" + hex(frequency)
						+ " # " + amount + " " + strength + " " + frequency);
			}
		}
	}

	// --- VisualEffectsSettings --------------------------------------------------------------------------------------

	private static void visualEffects() {
		System.out.println("== visual effects");
		VisualEffectsSettings settings = new VisualEffectsSettings();
		System.out.println("effects.defaults -> " + effects(settings));
		settings.setOriginAxesVisible(true);
		settings.setLightVisualizersVisible(true);
		settings.setCameraPointOfInterestVisible(true);
		settings.setCaretsVisible(false);
		settings.setRotateRocketOnDrag(false);
		settings.setDragRotationSensitivity(3.0f);
		settings.setCaretScaleWithView(true);
		settings.setAmbientLightFactor(0.3f);
		System.out.println("effects.set -> " + effects(settings));
		settings.resetToDefaults();
		System.out.println("effects.reset -> " + effects(settings));
		for (float drag : EFFECT_DRAGS) {
			VisualEffectsSettings e = new VisualEffectsSettings();
			e.setDragRotationSensitivity(drag);
			System.out.println("effects.drag " + hex(drag) + " -> " + hex(e.getDragRotationSensitivity()) + " # " + drag
					+ " " + e.getDragRotationSensitivity());
		}
		for (float ambient : AMBIENTS) {
			VisualEffectsSettings e = new VisualEffectsSettings();
			e.setAmbientLightFactor(ambient);
			System.out.println("effects.ambient " + hex(ambient) + " -> " + hex(e.getAmbientLightFactor()) + " # "
					+ ambient + " " + e.getAmbientLightFactor());
		}
	}

	// --- DisplaySettings --------------------------------------------------------------------------------------------

	private static void displaySettings() {
		System.out.println("== display settings");
		DisplaySettings settings = new DisplaySettings();
		System.out.println("display.defaults -> " + display(settings));
		for (RenderMode mode : RenderMode.values()) {
			settings.setMode(mode);
			settings.setRenderInternalSurfaces(mode != RenderMode.XRAY);
			System.out.println("display.set " + mode + " " + (mode != RenderMode.XRAY) + " -> " + display(settings));
		}
		settings.resetToDefaults();
		System.out.println("display.reset -> " + display(settings));
	}

	// --- ViewportDimensions -----------------------------------------------------------------------------------------

	private static void viewports() {
		System.out.println("== viewports");
		for (int[] size : VIEWPORTS) {
			ViewportDimensions viewport = new ViewportDimensions(size[0], size[1], size[2], size[3]);
			System.out.println(viewport(viewport));
		}
		ViewportDimensions viewport = new ViewportDimensions(800, 600, 800, 600);
		viewport.update(801, 601, 1001, 751);
		System.out.println("viewport.update 801x601 1001x751 -> " + viewport(viewport));
		System.out.println("viewport.equals 801x601 1001x751 -> "
				+ viewport.equals(new ViewportDimensions(801, 601, 1001, 751)));
		System.out.println("viewport.equals 801x601 1001x750 -> "
				+ viewport.equals(new ViewportDimensions(801, 601, 1001, 750)));
		System.out.println("viewport.equals 800x601 1001x751 -> "
				+ viewport.equals(new ViewportDimensions(800, 601, 1001, 751)));
	}

	private static String viewport(ViewportDimensions viewport) {
		StringBuilder x = new StringBuilder();
		StringBuilder y = new StringBuilder();
		for (int coordinate : WINDOW_COORDINATES) {
			x.append(x.length() == 0 ? "" : " ").append(coordinate).append('>')
					.append(viewport.windowToFramebufferX(coordinate));
			y.append(y.length() == 0 ? "" : " ").append(coordinate).append('>')
					.append(viewport.windowToFramebufferY(coordinate));
		}
		return "viewport window=" + viewport.getWindowWidth() + "x" + viewport.getWindowHeight() + " framebuffer="
				+ viewport.getFramebufferWidth() + "x" + viewport.getFramebufferHeight() + " -> aspect="
				+ hex(viewport.getAspectRatio()) + " hscale=" + hex(viewport.getHorizontalScale()) + " vscale="
				+ hex(viewport.getVerticalScale()) + " x=[" + x + "] y=[" + y + "] # " + viewport.getAspectRatio() + " "
				+ viewport.getHorizontalScale() + " " + viewport.getVerticalScale();
	}

	// --- Figure3DPreferences.load(preferences) -----------------------------------------------------------------------

	private static void applicationLoad() throws BackingStoreException {
		System.out.println("== application load");
		load(APP_EMPTY);
		load(APP_DEFAULTS);
		load(APP_OTHERS);
		load(APP_OTHERS_REDUCED);
		for (String text : QUALITY_TEXTS) {
			load(new String[] {QUALITY, text});
		}
		for (String text : SHADOWS_TEXTS) {
			load(new String[] {SHADOWS, text});
		}
		for (String text : MSAA_TEXTS) {
			load(new String[] {MSAA, text});
		}
		for (String text : ROTATE_TEXTS) {
			load(new String[] {ROTATE, text});
		}
		for (String text : DRAG_TEXTS) {
			load(new String[] {DRAG, text});
		}
	}

	private static void load(String[] stored) throws BackingStoreException {
		ProbePreferences preferences = application(stored);
		System.out.println("load " + app(preferences, false) + " -> " + values(Figure3DPreferences.load(preferences)));
	}

	// --- Figure3DPreferences.load(documentPreferences, preferences) --------------------------------------------------

	private static void documentLoad() throws BackingStoreException {
		System.out.println("== document load");
		for (String[] stored : new String[][] {APP_EMPTY, APP_OTHERS, APP_QUALITY_SEVEN}) {
			for (Object[] document : new Object[][] {DOC_EMPTY, DOC_OTHERS, DOC_DEFAULTS, DOC_UNRELATED, DOC_SCOUT}) {
				load(document, stored);
			}
			for (int quality : DOC_QUALITIES) {
				load(new Object[] {DOC_QUALITY, quality}, stored);
			}
		}
	}

	private static void load(Object[] document, String[] stored) throws BackingStoreException {
		ProbePreferences preferences = application(stored);
		DocumentPreferences documentPreferences = document(document);
		System.out.println("load " + doc(documentPreferences) + " " + app(preferences, false) + " -> "
				+ values(Figure3DPreferences.load(documentPreferences, preferences)));
	}

	// --- Figure3DPreferences.save(preferences, values) ---------------------------------------------------------------

	private static void save() throws BackingStoreException {
		System.out.println("== save");
		save(DEFAULTS, APP_EMPTY);
		save(OTHERS, APP_EMPTY);
		save(DEFAULTS, APP_OTHERS);
		save(OTHERS, APP_OTHERS);
		save(OTHERS, APP_OTHERS_REDUCED);
		save(withQuality(DEFAULTS, RenderQuality.MEDIUM), APP_QUALITY_SEVEN);
		for (float drag : DRAGS) {
			save(withDrag(DEFAULTS, drag), APP_EMPTY);
		}
	}

	private static void save(Values values, String[] stored) throws BackingStoreException {
		ProbePreferences preferences = application(stored);
		String before = app(preferences, false);
		int[] events = {0};
		preferences.addChangeListener(event -> events[0]++);
		Figure3DPreferences.save(preferences, values);
		System.out.println("save " + values(values) + " over " + before + " -> " + app(preferences, true) + " events="
				+ events[0] + " load=" + values(Figure3DPreferences.load(preferences)));
	}

	// --- Figure3DPreferences.saveToDocument(documentPreferences, preferences, values) --------------------------------

	private static void saveToDocument() throws BackingStoreException {
		System.out.println("== save to document");
		ProbePreferences empty = application(APP_EMPTY);
		saveToDocument(Figure3DPreferences.load(document(DOC_SCOUT), empty), APP_EMPTY, DOC_SCOUT);
		saveToDocument(OTHERS, APP_EMPTY, DOC_EMPTY);
		saveToDocument(DEFAULTS, APP_EMPTY, DOC_OTHERS);
		saveToDocument(Figure3DPreferences.load(document(DOC_OTHERS), empty), APP_EMPTY, DOC_OTHERS);
		saveToDocument(DEFAULTS, APP_EMPTY, DOC_DEFAULTS);
		saveToDocument(OTHERS, APP_EMPTY, DOC_UNRELATED);
		saveToDocument(DEFAULTS, APP_EMPTY, DOC_UNRELATED);
		ProbePreferences others = application(APP_OTHERS);
		saveToDocument(Figure3DPreferences.load(others), APP_OTHERS, DOC_EMPTY);
		saveToDocument(DEFAULTS, APP_OTHERS, DOC_EMPTY);
		saveToDocument(OTHERS, APP_OTHERS, DOC_OTHERS);
		saveToDocument(DEFAULTS, APP_QUALITY_SEVEN, DOC_EMPTY);
		saveToDocument(withQuality(DEFAULTS, RenderQuality.LOW), APP_QUALITY_SEVEN, DOC_EMPTY);
		saveToDocument(withQuality(DEFAULTS, RenderQuality.MEDIUM), APP_EMPTY, DOC_OTHERS);
		saveToDocument(withShadows(DEFAULTS, true), APP_EMPTY, DOC_SHADOWS_TEXT);
		saveToDocument(withShadows(DEFAULTS, false), APP_EMPTY, DOC_SHADOWS_TEXT);
		saveToDocument(withShadows(DEFAULTS, true), APP_OTHERS, DOC_SHADOWS_TEXT);
		saveToDocument(withDrag(OTHERS, 9.0f), APP_EMPTY, DOC_EMPTY);
	}

	private static void saveToDocument(Values values, String[] stored, Object[] document)
			throws BackingStoreException {
		ProbePreferences preferences = application(stored);
		DocumentPreferences documentPreferences = document(document);
		String before = doc(documentPreferences);
		int[] events = {0};
		documentPreferences.addChangeListener(event -> events[0]++);
		Figure3DPreferences.saveToDocument(documentPreferences, preferences, values);
		System.out.println("saveToDocument " + values(values) + " " + app(preferences, false) + " over " + before
				+ " -> " + doc(documentPreferences) + " events=" + events[0]);
	}

	// --- applyDefaults, apply, applyVisualDefaults, applyQualityDefaults ---------------------------------------------

	private static void apply() throws BackingStoreException {
		System.out.println("== apply");
		for (String[] stored : new String[][] {APP_EMPTY, APP_OTHERS, APP_OTHERS_REDUCED}) {
			RenderingConfiguration config = new RenderingConfiguration();
			ProbePreferences preferences = application(stored);
			Figure3DPreferences.applyDefaults(config, preferences);
			System.out.println("applyDefaults " + app(preferences, false) + " -> " + config(config));
			for (Object[] document : new Object[][] {DOC_EMPTY, DOC_OTHERS}) {
				RenderingConfiguration documentConfig = new RenderingConfiguration();
				DocumentPreferences documentPreferences = document(document);
				Figure3DPreferences.applyDefaults(documentConfig, documentPreferences, preferences);
				System.out.println("applyDefaults " + doc(documentPreferences) + " " + app(preferences, false) + " -> "
						+ config(documentConfig));
			}
			RenderingConfiguration changed = changedConfiguration();
			String before = config(changed);
			Figure3DPreferences.applyDefaults(changed, preferences);
			System.out.println("applyDefaults " + app(preferences, false) + " over " + before + " -> "
					+ config(changed));
			RenderingConfiguration visual = changedConfiguration();
			Figure3DPreferences.applyVisualDefaults(visual, preferences);
			System.out.println("applyVisualDefaults " + app(preferences, false) + " over " + before + " -> "
					+ config(visual));
			RenderingConfiguration qualityDefaults = changedConfiguration();
			Figure3DPreferences.applyQualityDefaults(qualityDefaults, preferences);
			System.out.println("applyQualityDefaults " + app(preferences, false) + " over " + before + " -> "
					+ config(qualityDefaults));
		}
		for (Values values : new Values[] {DEFAULTS, OTHERS, withDrag(OTHERS, 0.01f), withDrag(DEFAULTS, Float.NaN)}) {
			RenderingConfiguration changed = changedConfiguration();
			String before = config(changed);
			Figure3DPreferences.apply(changed, values);
			System.out.println("apply " + values(values) + " over " + before + " -> " + config(changed));
		}
	}

	/** A configuration with every value the probe prints changed from its default. */
	private static RenderingConfiguration changedConfiguration() {
		RenderingConfiguration config = new RenderingConfiguration();
		GraphicsQualitySettings quality = config.getQuality();
		quality.setQuality(RenderQuality.MEDIUM);
		quality.setXrayOpacity(0.5f);
		quality.setBackfaceCullingEnabled(false);
		quality.setRoughnessBumpEnabled(false);
		quality.setFXAAEnabled(false);
		quality.setMSAAEnabled(false);
		quality.setShadowsEnabled(true);
		quality.setAmbientOcclusionEnabled(true);
		quality.setReduceEffectsDuringInteraction(true);
		VisualEffectsSettings effects = config.getVisualEffects();
		effects.setOriginAxesVisible(true);
		effects.setLightVisualizersVisible(true);
		effects.setCameraPointOfInterestVisible(true);
		effects.setCaretsVisible(false);
		effects.setRotateRocketOnDrag(false);
		effects.setDragRotationSensitivity(3.0f);
		effects.setCaretScaleWithView(true);
		effects.setAmbientLightFactor(0.3f);
		config.getDisplay().setMode(RenderMode.XRAY);
		config.getDisplay().setRenderInternalSurfaces(false);
		return config;
	}

	// --- the change events of the two interaction setters ------------------------------------------------------------

	private static void listeners() throws BackingStoreException {
		System.out.println("== listeners");
		for (String[] stored : new String[][] {APP_EMPTY, APP_OTHERS_REDUCED}) {
			for (boolean enabled : new boolean[] {true, false}) {
				ProbePreferences preferences = application(stored);
				String before = app(preferences, false);
				int[] events = {0};
				preferences.addChangeListener(event -> events[0]++);
				Figure3DPreferences.setReduceEffectsDuringInteraction(preferences, enabled);
				Figure3DPreferences.setReduceEffectsDuringInteraction(preferences, enabled);
				System.out.println("setReduceEffectsDuringInteraction " + enabled + " twice over " + before + " -> "
						+ app(preferences, true) + " events=" + events[0] + " reduce="
						+ Figure3DPreferences.shouldReduceEffectsDuringInteraction(preferences));
			}
			for (boolean enabled : new boolean[] {true, false}) {
				ProbePreferences preferences = application(stored);
				String before = app(preferences, false);
				int[] events = {0};
				preferences.addChangeListener(event -> events[0]++);
				Figure3DPreferences.setMSAAEnabled(preferences, enabled);
				Figure3DPreferences.setMSAAEnabled(preferences, enabled);
				System.out.println("setMSAAEnabled " + enabled + " twice over " + before + " -> "
						+ app(preferences, true) + " events=" + events[0] + " msaa="
						+ Figure3DPreferences.isMSAAEnabled(preferences));
			}
			ProbePreferences preferences = application(stored);
			String before = app(preferences, false);
			int[] events = {0};
			preferences.addChangeListener(event -> events[0]++);
			Figure3DPreferences.setDefaultRenderQuality(preferences, RenderQuality.MEDIUM);
			Figure3DPreferences.setAntiAliasingEnabled(preferences, false);
			Figure3DPreferences.setShadowsEnabled(preferences, true);
			Figure3DPreferences.setAmbientOcclusionEnabled(preferences, true);
			Figure3DPreferences.setRoughnessBumpEnabled(preferences, false);
			Figure3DPreferences.setOriginAxesVisible(preferences, true);
			Figure3DPreferences.setLightVisualizersVisible(preferences, true);
			Figure3DPreferences.setCameraPointOfInterestVisible(preferences, true);
			Figure3DPreferences.setRotateRocketOnDrag(preferences, false);
			Figure3DPreferences.setDragRotationSensitivity(preferences, 0.3f);
			Figure3DPreferences.setCaretScaleWithView(preferences, true);
			System.out.println("the other setters over " + before + " -> " + app(preferences, true) + " events="
					+ events[0]);
		}
	}

	// --- the stores ---------------------------------------------------------------------------------------------------

	private static ProbePreferences application(String[] stored) {
		ProbePreferences preferences = new ProbePreferences();
		for (int i = 0; i < stored.length; i += 2) {
			preferences.putString(stored[i], stored[i + 1]);
		}
		return preferences;
	}

	private static DocumentPreferences document(Object[] stored) {
		DocumentPreferences preferences = new DocumentPreferences();
		for (int i = 0; i < stored.length; i += 2) {
			String key = (String) stored[i];
			Object value = stored[i + 1];
			if (value instanceof Boolean) {
				preferences.putBoolean(key, (Boolean) value);
			} else if (value instanceof Integer) {
				preferences.putInt(key, (Integer) value);
			} else if (value instanceof Double) {
				preferences.putDouble(key, (Double) value);
			} else {
				preferences.putString(key, (String) value);
			}
		}
		return preferences;
	}

	private static Values withQuality(Values v, RenderQuality quality) {
		return new Values(quality, v.antiAliasingEnabled(), v.msaaEnabled(), v.shadowsEnabled(),
				v.ambientOcclusionEnabled(), v.roughnessBumpEnabled(), v.originAxesVisible(), v.lightVisualizersVisible(),
				v.cameraPointOfInterestVisible(), v.rotateRocketOnDrag(), v.dragRotationSensitivity(),
				v.caretScaleWithView());
	}

	private static Values withShadows(Values v, boolean shadows) {
		return new Values(v.renderQuality(), v.antiAliasingEnabled(), v.msaaEnabled(), shadows,
				v.ambientOcclusionEnabled(), v.roughnessBumpEnabled(), v.originAxesVisible(), v.lightVisualizersVisible(),
				v.cameraPointOfInterestVisible(), v.rotateRocketOnDrag(), v.dragRotationSensitivity(),
				v.caretScaleWithView());
	}

	private static Values withDrag(Values v, float drag) {
		return new Values(v.renderQuality(), v.antiAliasingEnabled(), v.msaaEnabled(), v.shadowsEnabled(),
				v.ambientOcclusionEnabled(), v.roughnessBumpEnabled(), v.originAxesVisible(), v.lightVisualizersVisible(),
				v.cameraPointOfInterestVisible(), v.rotateRocketOnDrag(), drag, v.caretScaleWithView());
	}

	// --- printing -----------------------------------------------------------------------------------------------------

	private static String hex(float value) {
		return String.format("%08x", Float.floatToIntBits(value));
	}

	private static String hex(double value) {
		return String.format("%016x", Double.doubleToLongBits(value));
	}

	/**
	 * The application store: every key sorted, with its stored text; when @p saved, the drag sensitivity as the bits
	 * of what getDouble() reads (a save writes it with Double.toString, which QtRocket does not reproduce).
	 */
	private static String app(ProbePreferences preferences, boolean saved) throws BackingStoreException {
		Preferences node = preferences.getPreferences();
		String[] keys = node.keys();
		Arrays.sort(keys);
		StringBuilder text = new StringBuilder("app{");
		for (int i = 0; i < keys.length; i++) {
			text.append(i == 0 ? "" : " ").append(keys[i]).append('=');
			if (saved && keys[i].equals(DRAG)) {
				text.append("d:").append(hex(node.getDouble(keys[i], Double.NaN)));
			} else {
				text.append('"').append(node.get(keys[i], null)).append('"');
			}
		}
		return text.append('}').toString();
	}

	private static String doc(DocumentPreferences preferences) {
		StringBuilder text = new StringBuilder("doc{");
		for (Map.Entry<String, DocumentPreferences.DocumentPreference> entry : new TreeMap<>(
				preferences.getPreferencesMap()).entrySet()) {
			text.append(text.length() == 4 ? "" : " ").append(entry.getKey()).append('=');
			Object value = entry.getValue().getValue();
			if (value instanceof Boolean) {
				text.append("boolean:").append(value);
			} else if (value instanceof Integer) {
				text.append("integer:").append(value);
			} else if (value instanceof Double) {
				text.append("double:").append(hex((Double) value));
			} else {
				text.append("string:\"").append(value).append('"');
			}
		}
		return text.append('}').toString();
	}

	private static String values(Values v) {
		return "Values{quality=" + v.renderQuality() + " aa=" + v.antiAliasingEnabled() + " msaa=" + v.msaaEnabled()
				+ " shadows=" + v.shadowsEnabled() + " ao=" + v.ambientOcclusionEnabled() + " roughness="
				+ v.roughnessBumpEnabled() + " axes=" + v.originAxesVisible() + " lights=" + v.lightVisualizersVisible()
				+ " pivot=" + v.cameraPointOfInterestVisible() + " rotate=" + v.rotateRocketOnDrag() + " drag="
				+ hex(v.dragRotationSensitivity()) + " carets=" + v.caretScaleWithView() + "}";
	}

	private static String quality(GraphicsQualitySettings q) {
		return "quality=" + q.getQuality() + " xray=" + hex(q.getXrayOpacity()) + " backface="
				+ q.isBackfaceCullingEnabled() + " roughness=" + q.isRoughnessBumpEnabled() + " fxaa="
				+ q.isFXAAEnabled() + " msaa=" + q.isMSAAEnabled() + " shadows=" + q.isShadowsEnabled() + " ao="
				+ q.isAmbientOcclusionEnabled() + " reduce=" + q.shouldReduceEffectsDuringInteraction();
	}

	private static String effects(VisualEffectsSettings e) {
		return "axes=" + e.isOriginAxesVisible() + " lights=" + e.areLightVisualizersVisible() + " pivot="
				+ e.isCameraPointOfInterestVisible() + " carets=" + e.areCaretsVisible() + " rotate="
				+ e.isRotateRocketOnDrag() + " drag=" + hex(e.getDragRotationSensitivity()) + " caretScale="
				+ e.isCaretScaleWithView() + " ambient=" + hex(e.getAmbientLightFactor());
	}

	private static String display(DisplaySettings d) {
		return "mode=" + d.getMode() + " internal=" + d.isRenderInternalSurfaces();
	}

	private static String config(RenderingConfiguration c) {
		return "Config{" + quality(c.getQuality()) + " | " + effects(c.getVisualEffects()) + " | "
				+ display(c.getDisplay()) + "}";
	}

	// --- the stores' classes ------------------------------------------------------------------------------------------

	/** A java.util.prefs node held in memory, as swing's ServicesForTesting.InMemoryPreferences. */
	private static final class MemoryNode extends AbstractPreferences {
		private final Map<String, String> values = new HashMap<>();
		private final Map<String, MemoryNode> children = new HashMap<>();

		MemoryNode(MemoryNode parent, String name) {
			super(parent, name);
		}

		@Override
		protected void putSpi(String key, String value) {
			values.put(key, value);
		}

		@Override
		protected String getSpi(String key) {
			return values.get(key);
		}

		@Override
		protected void removeSpi(String key) {
			values.remove(key);
		}

		@Override
		protected void removeNodeSpi() {
			values.clear();
			children.clear();
		}

		@Override
		protected String[] keysSpi() {
			return values.keySet().toArray(new String[0]);
		}

		@Override
		protected String[] childrenNamesSpi() {
			return children.keySet().toArray(new String[0]);
		}

		@Override
		protected AbstractPreferences childSpi(String name) {
			return children.computeIfAbsent(name, n -> new MemoryNode(this, n));
		}

		@Override
		protected void syncSpi() {
		}

		@Override
		protected void flushSpi() {
		}
	}

	/**
	 * SwingPreferences whose typed accessors read and write a fresh node of their own and store nothing on a read, as
	 * swing's ServicesForTesting.PreferencesForTesting.
	 */
	private static final class ProbePreferences extends SwingPreferences {
		private final MemoryNode node = new MemoryNode(null, "");

		@Override
		public boolean getBoolean(String key, boolean defaultValue) {
			return node.getBoolean(key, defaultValue);
		}

		@Override
		public void putBoolean(String key, boolean value) {
			node.putBoolean(key, value);
		}

		@Override
		public int getInt(String key, int defaultValue) {
			return node.getInt(key, defaultValue);
		}

		@Override
		public void putInt(String key, int value) {
			node.putInt(key, value);
		}

		@Override
		public double getDouble(String key, double defaultValue) {
			return node.getDouble(key, defaultValue);
		}

		@Override
		public void putDouble(String key, double value) {
			node.putDouble(key, value);
		}

		@Override
		public String getString(String key, String defaultValue) {
			return node.get(key, defaultValue);
		}

		@Override
		public void putString(String key, String value) {
			if (value == null) {
				node.remove(key);
			} else {
				node.put(key, value);
			}
		}

		@Override
		public String getString(String directory, String key, String defaultValue) {
			return node.node(directory).get(key, defaultValue);
		}

		@Override
		public void putString(String directory, String key, String value) {
			if (value == null) {
				node.node(directory).remove(key);
			} else {
				node.node(directory).put(key, value);
			}
		}

		@Override
		public Preferences getNode(String nodeName) {
			return node.node(nodeName);
		}

		@Override
		public Preferences getPreferences() {
			return node;
		}
	}
}
