package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.BoundingBox;
import info.openrocket.swing.gui.figure3d.geometry.IntList;
import info.openrocket.swing.gui.figure3d.geometry.Mesh;
import info.openrocket.swing.gui.figure3d.geometry.RocketMeshBuilder;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot.ComponentInstance;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot.MotorInstance;
import info.openrocket.swing.gui.figure3d.geometry.Vertex;
import info.openrocket.swing.gui.figure3d.input.InputState;
import info.openrocket.swing.gui.figure3d.math.DefaultRaycaster;
import info.openrocket.swing.gui.figure3d.rendering.Renderable;
import info.openrocket.swing.gui.figure3d.scene.controllers.CameraController;
import info.openrocket.swing.gui.figure3d.scene.controllers.DefaultSceneInputProcessor;
import info.openrocket.swing.gui.figure3d.scene.graph.Camera;
import info.openrocket.swing.gui.figure3d.scene.graph.Scene;
import info.openrocket.swing.gui.figure3d.scene.graph.SceneObject;
import info.openrocket.swing.gui.figure3d.scene.graph.SceneView;
import info.openrocket.swing.gui.figure3d.scene.properties.DisplaySettings.RenderMode;
import info.openrocket.swing.gui.figure3d.scene.properties.Figure3DPreferences;
import info.openrocket.swing.gui.figure3d.scene.properties.GraphicsQualitySettings.RenderQuality;
import info.openrocket.swing.gui.figure3d.scene.properties.RenderingConfiguration;
import info.openrocket.swing.gui.figure3d.scene.properties.ViewportDimensions;
import org.joml.Matrix4f;
import org.joml.Vector3f;

import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.HexFormat;
import java.util.IdentityHashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * OpenRocket's 3D scene without OpenGL (swing gui/figure3d: Camera, CameraController, Scene,
 * DefaultSceneInputProcessor, DefaultRaycaster, CameraPointOfInterestPass.getMarkerPosition()), for QtRocket's
 * gui-pins family figure3d-scene (Milestone 6, run 1, part N3; README.md, "figure3d-scene"): from the M6 scene scout's
 * ScenePickProbe, made deterministic JSON, with QtRocket's fixes of OpenRocket's bugs 104-114 in the picks.
 * <p>
 * The camera, the controller, the input processor and the raycaster are pure CPU code: the probe runs headless. For
 * each design it makes the design view's scene as Scene3DOrchestrator.create() and GLScenePanel.createScene() do
 * (FOV 10 degrees, clip 0.1-100, a free centre of interest, the design's 3D settings by Figure3DPreferences, the
 * snapshot's objects as RocketMeshBuilder.prepareSnapshotObjects() makes them, with a renderable that draws nothing),
 * in a window of 800 x 400, then drives it through the scripted steps of {@link #STEPS} as the frames of GLScenePanel
 * do (the input processor, then the camera's update()), recording the camera after each (a CAMERA record) and, after
 * three of them, the component the raycaster picks at the centre of each of 40 x 20 cells, the rays of three cells and
 * a sample of each component picked robustly, with the distance of its hit (a PICK record).
 * <p>
 * The camera never reads a mesh, but the picks do: like figure3d-meshes' MeshPinsProbe, the probe builds the snapshot
 * three ways, with OpenRocket's RocketMeshBuilder ("java"), with the copies that figure3d-meshes/fixes.py edits
 * (package probe.fixed) with every fix on ("qtrocket") and with each fix alone (variant "&lt;id&gt;", printed only where
 * it differs from Java's). The copies with every fix off must give Java's geometry exactly (every position, index and
 * model matrix: {@link #fingerprint}, checked). A single fix whose snapshot has Java's shape (the positions, the
 * matrices and each triangle's set of corners: the fixes of normals, winding and order change none) has Java's picks,
 * and its run is not made. The scene's objects and their meshes do not depend on the display mode (the snapshot reads
 * none, the raycaster only the objects' selectable flag): the probe checks that each mode's snapshot has the same
 * geometry and that the first pick is the same in all three.
 * <p>
 * The designs come from a list in designs.py's format (name, kind, file): the 66 designs of OpenDesignsExitGolden,
 * each loaded in the environment of its kind (shared/probe/DesignInjectors.java), its UUIDs seeded from its name, and
 * settled as figure3d-meshes settles it (MeshPinsProbe.settle()). Then the cases of cases.txt (figure3d-meshes'
 * format, MeshCases: a design of one component of interest, the first four each made to show one fix in the picks,
 * then a hidden component and an inactive stage), "A simple model rocket" in a framebuffer of 1000 x 500 (a display
 * scale of 1.25: ViewportDimensions' rounding; a resize keeps the scale) and with the drag sensitivities 2.5 and 0.3
 * (the Graphics page's "3D drag sensitivity"), each through every step, and the two scenes of
 * CameraPointOfInterestPassTest. Output, one line each, its fields separated by tabs:
 * <ul>
 * <li>D name kind file (a design)</li>
 * <li>R name variant json (a design's run: {"configuration", "settings", "bounds", "components", "steps", "picks"})</li>
 * <li>C name json (a case's inputs: MeshCases.inputs())</li>
 * <li>K name variant json (a case's run, the same without "configuration")</li>
 * <li>H name kind design json (a design's run with other settings, a case's run: kind "scaled" in a framebuffer of
 * 1000 x 500, kind "sensitivity" with another drag sensitivity)</li>
 * <li>M name json (a scene of CameraPointOfInterestPassTest: its camera and its marker positions)</li>
 * <li>S json (what every run shares, checked: the steps' names, the grid, the modes compared)</li>
 * </ul>
 * usage: ScenePinsProbe DESIGNS COMPONENTS CASES FIXES (FIXES: fixes.txt of figure3d-meshes/fixes.py)
 */
public class ScenePinsProbe {

	/** The window of the design view (logical pixels). */
	static final int WIDTH = 800;
	static final int HEIGHT = 400;
	/** The pick grid: COLUMNS x ROWS cells of CELL logical pixels, picked at their centres. */
	static final int COLUMNS = 40;
	static final int ROWS = 20;
	static final int CELL = 20;
	/** The cells whose rays are recorded (row, column). */
	static final int[][] RAY_CELLS = {{0, 0}, {10, 20}, {19, 39}};
	/** The code of each component in a pick row, in tree order; '.' is no hit. */
	static final String CODES = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
			+ "!#$%&()*+,-/:;<=>?@[]^_{|}~";
	/** The design scaled to a framebuffer of 1000 x 500, and run with other drag sensitivities. */
	static final String SCALED_DESIGN = "example_a_simple_model_rocket";
	static final int SCALED_WIDTH = 1000;
	static final int SCALED_HEIGHT = 500;
	/** The drag sensitivities of the runs of kind "sensitivity" (the Graphics page's range is 0.05 to 5). */
	static final float[] SENSITIVITIES = {2.5f, 0.3f};

	/** The steps in their order; those in PICKED also pick. */
	static final List<String> STEPS = List.of("initial", "rocket-drag", "light-drag", "wheel-out", "wheel-in-3", "pan",
			"rocket-drag-zoomed", "zoom-2", "zoom-0.01", "zoom-100", "wheel-in-at-limit", "zoom-to-fit", "camera-orbit",
			"camera-orbit-pole", "focus-F", "zoom-1.5", "resize-600x400-unfitted", "zoom-1", "resize-400x400");
	static final List<String> PICKED = List.of("initial", "rocket-drag", "camera-orbit");

	static List<String> fixIds;
	static int largestComponentCount;
	static int modesCompared;

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			DesignInjectors.bootstrap(new File(args[1]), "figure3d-scene");
			fixIds = Files.readAllLines(Path.of(args[3]), StandardCharsets.UTF_8);
			Map<String, File> files = new LinkedHashMap<>();
			Map<String, String> kinds = new LinkedHashMap<>();
			for (String design : Files.readAllLines(Path.of(args[0]), StandardCharsets.UTF_8)) {
				String[] fields = design.split("\t");
				if (fields.length != 3) {
					throw new IllegalStateException("not a design: " + design);
				}
				files.put(fields[0], new File(fields[2]));
				kinds.put(fields[0], fields[1]);
				design(fields[0], fields[1], new File(fields[2]));
			}
			Application.setInjector(DesignInjectors.forKind("design"));
			for (MeshCases.Case c : MeshCases.read(Path.of(args[2]))) {
				sceneCase(c);
			}
			scaled(SCALED_DESIGN, kinds.get(SCALED_DESIGN), files.get(SCALED_DESIGN));
			for (float sensitivity : SENSITIVITIES) {
				sensitivity(SCALED_DESIGN, kinds.get(SCALED_DESIGN), files.get(SCALED_DESIGN), sensitivity);
			}
			markerCases();
			Map<String, Object> stats = CanonicalJson.object();
			stats.put("steps", new ArrayList<Object>(STEPS));
			stats.put("picked", new ArrayList<Object>(PICKED));
			stats.put("window", List.of(CanonicalJson.integer(WIDTH), CanonicalJson.integer(HEIGHT)));
			stats.put("grid", List.of(CanonicalJson.integer(COLUMNS), CanonicalJson.integer(ROWS),
					CanonicalJson.integer(CELL)));
			stats.put("codes", CODES);
			List<Object> rayCells = new ArrayList<>();
			for (int[] cell : RAY_CELLS) {
				rayCells.add(List.of(CanonicalJson.integer(cell[0]), CanonicalJson.integer(cell[1])));
			}
			stats.put("rayCells", rayCells);
			stats.put("sampleMargin", CanonicalJson.integer(SAMPLE_MARGIN));
			stats.put("sampleDepthGap", CanonicalJson.f32(SAMPLE_DEPTH_GAP));
			stats.put("largestComponentCount", CanonicalJson.integer(largestComponentCount));
			stats.put("modesCompared", CanonicalJson.integer(modesCompared));
			line("S", CanonicalJson.write(stats));
		} catch (Throwable e) {
			e.printStackTrace();
			status = 1;
		}
		System.out.flush();
		System.exit(status);
	}

	static void line(Object... fields) {
		StringBuilder sb = new StringBuilder();
		for (int i = 0; i < fields.length; i++) {
			if (i > 0) {
				sb.append('\t');
			}
			String field = String.valueOf(fields[i]);
			if (field.contains("\t") || field.contains("\n")) {
				throw new IllegalStateException("a field with a tab or a line break: " + field);
			}
			sb.append(field);
		}
		System.out.println(sb);
	}

	// ------------------------------------------------------------------------------------ the designs and cases

	static void design(String name, String kind, File file) throws Exception {
		Application.setInjector(DesignInjectors.forKind(kind));
		DeterministicUuids.reseed(name);
		OpenRocketDocument document = new GeneralRocketLoader(file).load();
		Rocket rocket = document.getRocket();
		MeshPinsProbe.settle(rocket);
		line("D", name, kind, file.getPath());
		RenderingConfiguration settings = designConfiguration(document);
		checkModes(rocket, settings, name);
		for (Map.Entry<String, String> variant : variants(rocket, settings, true).entrySet()) {
			line("R", name, variant.getKey(), variant.getValue());
		}
	}

	static void sceneCase(MeshCases.Case c) throws Exception {
		if (!c.kind().equals("case")) {
			throw new IllegalArgumentException("figure3d-scene has no primitive cases: " + c.name());
		}
		line("C", c.name(), CanonicalJson.write(MeshCases.inputs(c)));
		DeterministicUuids.reseed("case " + c.name());
		MeshCases.Built built = MeshCases.build(c);
		MeshPinsProbe.settle(built.rocket());
		RenderingConfiguration settings = caseConfiguration(RenderQuality.valueOf(c.quality()));
		checkModes(built.rocket(), settings, c.name());
		for (Map.Entry<String, String> variant : variants(built.rocket(), settings, false).entrySet()) {
			line("K", c.name(), variant.getKey(), variant.getValue());
		}
	}

	/** The design view's settings of a design: Scene3DOrchestrator.create()'s. */
	static RenderingConfiguration designConfiguration(OpenRocketDocument document) {
		RenderingConfiguration config = new RenderingConfiguration();
		config.getVisualEffects().setParticleEffectsEnabled(false);
		Figure3DPreferences.applyDefaults(config, document.getDocumentPreferences(), Application.getPreferences());
		if (config.getVisualEffects().areLightVisualizersVisible()) {
			throw new IllegalStateException("a design shows the light visualizers, which are scene objects");
		}
		return config;
	}

	/** A case's settings: the preferences' defaults at the case's quality. */
	static RenderingConfiguration caseConfiguration(RenderQuality quality) {
		RenderingConfiguration config = new RenderingConfiguration();
		config.getVisualEffects().setParticleEffectsEnabled(false);
		Figure3DPreferences.applyDefaults(config, Application.getPreferences());
		config.getQuality().setQuality(quality);
		return config;
	}

	/** A copy of @p settings (the steps change a run's own). */
	static RenderingConfiguration copy(RenderingConfiguration settings) {
		RenderingConfiguration config = new RenderingConfiguration();
		config.getVisualEffects().setParticleEffectsEnabled(false);
		config.getQuality().setQuality(settings.getQuality().getQuality());
		config.getVisualEffects().setRotateRocketOnDrag(settings.getVisualEffects().isRotateRocketOnDrag());
		config.getVisualEffects().setDragRotationSensitivity(settings.getVisualEffects().getDragRotationSensitivity());
		config.getVisualEffects().setLightVisualizersVisible(false);
		config.getVisualEffects().setOriginAxesVisible(settings.getVisualEffects().isOriginAxesVisible());
		config.getDisplay().setMode(settings.getDisplay().getMode());
		return config;
	}

	/**
	 * The run's JSON of every variant that is printed: "java", "qtrocket", and each fix's where it differs from Java's.
	 */
	static Map<String, String> variants(Rocket rocket, RenderingConfiguration settings, boolean design)
			throws Exception {
		Map<String, String> variants = new LinkedHashMap<>();
		MeshFixes.set(List.of());
		RocketSceneSnapshot javaSnapshot = RocketMeshBuilder.buildSnapshot(rocket, copy(settings));
		String javaGeometry = fingerprint(javaSnapshot, rocket, true);
		if (!fingerprint(probe.fixed.RocketMeshBuilder.buildSnapshot(rocket, copy(settings)), rocket, true)
				.equals(javaGeometry)) {
			throw new IllegalStateException("the copies of OpenRocket's sources with every fix off do not build "
					+ "OpenRocket's geometry (" + rocket.getName() + ")");
		}
		String javaShape = fingerprint(javaSnapshot, rocket, false);
		Codes codes = codes(rocket, javaSnapshot);
		String java = CanonicalJson.write(run(rocket, settings, javaSnapshot, codes, design, WIDTH, HEIGHT, false));
		variants.put("java", java);
		MeshFixes.set(fixIds);
		variants.put("qtrocket", fixedRun(rocket, settings, codes, design));
		for (String id : fixIds) {
			MeshFixes.set(List.of(id));
			if (fingerprint(probe.fixed.RocketMeshBuilder.buildSnapshot(rocket, copy(settings)), rocket, false)
					.equals(javaShape)) {
				// The fix changes no position, no matrix and no triangle's set of corners: the picks are Java's.
				continue;
			}
			String variant = fixedRun(rocket, settings, codes, design);
			if (!variant.equals(java)) {
				variants.put(id, variant);
			}
		}
		MeshFixes.set(List.of());
		return variants;
	}

	/** The run of the copies' snapshot with MeshFixes' current switches. */
	static String fixedRun(Rocket rocket, RenderingConfiguration settings, Codes codes, boolean design)
			throws Exception {
		RocketSceneSnapshot snapshot = probe.fixed.RocketMeshBuilder.buildSnapshot(rocket, copy(settings));
		Codes own = codes(rocket, snapshot);
		if (!own.legend.equals(codes.legend)) {
			// No fix removes or adds a selectable component (107 removes a motor, whose mount stays drawn).
			throw new IllegalStateException(rocket.getName() + ": a fix changes the selectable components");
		}
		return CanonicalJson.write(run(rocket, settings, snapshot, codes, design, WIDTH, HEIGHT, false));
	}

	/**
	 * Each display mode's snapshot has the geometry of the first's, and the first pick of each mode's scene is the
	 * same (OpenRocket's snapshots, every fix off).
	 */
	static void checkModes(Rocket rocket, RenderingConfiguration settings, String name) throws Exception {
		MeshFixes.set(List.of());
		String first = null;
		Object firstPick = null;
		for (RenderMode mode : RenderMode.values()) {
			RenderingConfiguration config = copy(settings);
			config.getDisplay().setMode(mode);
			RocketSceneSnapshot snapshot = RocketMeshBuilder.buildSnapshot(rocket, config);
			String geometry = fingerprint(snapshot, rocket, true);
			Map<String, Object> runJson = run(rocket, config, snapshot, codes(rocket, snapshot), true, WIDTH, HEIGHT,
					true);
			Object pick = CanonicalJson.write(runJson.get("picks"));
			if (first == null) {
				first = geometry;
				firstPick = pick;
			} else if (!first.equals(geometry) || !firstPick.equals(pick)) {
				throw new IllegalStateException(name + ": the scene of " + mode + " is not the scene of "
						+ RenderMode.values()[0]);
			}
			modesCompared++;
		}
	}

	/** The design @p name in a framebuffer of 1000 x 500 through every step: case "scaled-1.25". */
	static void scaled(String name, String kind, File file) throws Exception {
		OpenRocketDocument document = loadSettled(name, kind, file);
		otherRun("scaled-1.25", "scaled", name, document, designConfiguration(document), SCALED_WIDTH,
				SCALED_HEIGHT);
	}

	/** The design @p name with the drag sensitivity @p sensitivity through every step: case "sensitivity-<s>". */
	static void sensitivity(String name, String kind, File file, float sensitivity) throws Exception {
		OpenRocketDocument document = loadSettled(name, kind, file);
		RenderingConfiguration settings = designConfiguration(document);
		settings.getVisualEffects().setDragRotationSensitivity(sensitivity);
		otherRun("sensitivity-" + sensitivity, "sensitivity", name, document, settings, WIDTH, HEIGHT);
	}

	static OpenRocketDocument loadSettled(String name, String kind, File file) throws Exception {
		Application.setInjector(DesignInjectors.forKind(kind));
		DeterministicUuids.reseed(name);
		OpenRocketDocument document = new GeneralRocketLoader(file).load();
		MeshPinsProbe.settle(document.getRocket());
		return document;
	}

	/**
	 * A run of a design with other settings, printed as an H line; no fix may change its picks (the design is one
	 * whose meshes no fix moves).
	 */
	static void otherRun(String caseName, String kind, String name, OpenRocketDocument document,
			RenderingConfiguration settings, int framebufferWidth, int framebufferHeight) throws Exception {
		Rocket rocket = document.getRocket();
		MeshFixes.set(List.of());
		RocketSceneSnapshot java = RocketMeshBuilder.buildSnapshot(rocket, copy(settings));
		Codes codes = codes(rocket, java);
		Map<String, Object> runJson = run(rocket, settings, java, codes, false, framebufferWidth, framebufferHeight,
				false);
		MeshFixes.set(fixIds);
		RocketSceneSnapshot fixed = probe.fixed.RocketMeshBuilder.buildSnapshot(rocket, copy(settings));
		MeshFixes.set(List.of());
		if (!CanonicalJson.write(run(rocket, settings, fixed, codes, false, framebufferWidth, framebufferHeight,
				false)).equals(CanonicalJson.write(runJson))) {
			throw new IllegalStateException("a fix changes the picks of " + caseName);
		}
		line("H", caseName, kind, name, CanonicalJson.write(runJson));
	}

	// ------------------------------------------------------------------------------------ the codes

	/** The selectable components of a snapshot in tree order (the rocket 0), each with its code. */
	static final class Codes {
		final Map<RocketComponent, Character> code = new IdentityHashMap<>();
		final Map<RocketComponent, Integer> tree = new IdentityHashMap<>();
		final List<Object> legend = new ArrayList<>();
	}

	static Codes codes(Rocket rocket, RocketSceneSnapshot snapshot) {
		Map<RocketComponent, Boolean> selectable = new IdentityHashMap<>();
		for (ComponentInstance instance : snapshot.getComponentInstances()) {
			selectable.put(instance.component(), true);
		}
		for (MotorInstance motor : snapshot.getMotorInstances()) {
			selectable.put(motor.mountForSelectionGrouping(), true);
		}
		Codes codes = new Codes();
		int index = 0;
		for (RocketComponent component : rocket) {
			if (selectable.containsKey(component)) {
				if (codes.code.size() >= CODES.length()) {
					throw new IllegalStateException(rocket.getName() + ": more components than codes");
				}
				char c = CODES.charAt(codes.code.size());
				codes.code.put(component, c);
				codes.tree.put(component, index);
				Map<String, Object> entry = CanonicalJson.object();
				entry.put("code", String.valueOf(c));
				entry.put("tree", CanonicalJson.integer(index));
				entry.put("class", component.getClass().getSimpleName());
				entry.put("name", component.getName());
				codes.legend.add(entry);
			}
			index++;
		}
		if (codes.code.size() != selectable.size()) {
			throw new IllegalStateException(rocket.getName() + ": a selectable component outside the rocket's tree");
		}
		largestComponentCount = Math.max(largestComponentCount, codes.code.size());
		return codes;
	}

	/**
	 * The geometry the picks read, as a SHA-256: per scene object in the snapshot's order, its selection component's
	 * tree index, its mesh's positions, its triangles and its model matrix (the floats' bits). With @p exact the index
	 * list as it is; else each triangle's corners sorted and the triangles sorted (its shape: the winding and the order of
	 * the triangles, which bugs 110 and decision O-M6-13 change, are no part of it).
	 */
	static String fingerprint(RocketSceneSnapshot snapshot, Rocket rocket, boolean exact) throws Exception {
		Map<RocketComponent, Integer> tree = new IdentityHashMap<>();
		int index = 0;
		for (RocketComponent component : rocket) {
			tree.put(component, index++);
		}
		MessageDigest digest = MessageDigest.getInstance("SHA-256");
		ByteBuffer buffer = ByteBuffer.allocate(4);
		for (ComponentInstance instance : snapshot.getComponentInstances()) {
			digestObject(digest, buffer, tree.get(instance.component()), instance.mesh(), instance.modelMatrix(), exact);
		}
		digest.update((byte) 0x7f);
		for (MotorInstance motor : snapshot.getMotorInstances()) {
			digestObject(digest, buffer, tree.get(motor.mountForSelectionGrouping()), motor.motorMesh(),
					motor.modelMatrix(), exact);
		}
		return HexFormat.of().formatHex(digest.digest());
	}

	static void digestObject(MessageDigest digest, ByteBuffer buffer, int tree, Mesh mesh, Matrix4f model,
			boolean exact) {
		digestInt(digest, buffer, tree);
		digestInt(digest, buffer, mesh.getVertices().size());
		for (Vertex v : mesh.getVertices()) {
			digestInt(digest, buffer, Float.floatToRawIntBits(v.position.x));
			digestInt(digest, buffer, Float.floatToRawIntBits(v.position.y));
			digestInt(digest, buffer, Float.floatToRawIntBits(v.position.z));
		}
		IntList indices = mesh.getIndices();
		digestInt(digest, buffer, indices.size());
		if (exact) {
			for (int i = 0; i < indices.size(); i++) {
				digestInt(digest, buffer, indices.get(i));
			}
		} else {
			List<int[]> triangles = new ArrayList<>();
			for (int i = 0; i + 2 < indices.size(); i += 3) {
				int[] corners = {indices.get(i), indices.get(i + 1), indices.get(i + 2)};
				java.util.Arrays.sort(corners);
				triangles.add(corners);
			}
			triangles.sort(java.util.Arrays::compare);
			for (int[] corners : triangles) {
				for (int corner : corners) {
					digestInt(digest, buffer, corner);
				}
			}
		}
		for (float value : model.get(new float[16])) {
			digestInt(digest, buffer, Float.floatToRawIntBits(value));
		}
	}

	static void digestInt(MessageDigest digest, ByteBuffer buffer, int value) {
		buffer.clear();
		buffer.putInt(value);
		digest.update(buffer.array());
	}

	// ------------------------------------------------------------------------------------ a run

	/** The design view's scene of one run: GLScenePanel's orchestrator, without a renderer. */
	static final class View {
		ViewportDimensions viewport;
		Camera camera;
		RenderingConfiguration config;
		Scene scene;
		CameraController controller;
		InputState input;
		DefaultSceneInputProcessor processor;
		Codes codes;
		/** The run's framebuffer at the window of WIDTH x HEIGHT (its display scale). */
		int framebufferWidth;
		int framebufferHeight;
		final List<Object> steps = new ArrayList<>();
		final List<Object> picks = new ArrayList<>();
	}

	/**
	 * Runs the steps on a fresh scene of @p snapshot's objects (only the first with @p firstOnly) and returns {"bounds",
	 * "components", "settings", "steps", "picks", "viewport", "configuration" (a design's)}.
	 */
	static Map<String, Object> run(Rocket rocket, RenderingConfiguration settings, RocketSceneSnapshot snapshot,
			Codes codes, boolean design, int framebufferWidth, int framebufferHeight, boolean firstOnly)
			throws Exception {
		View v = new View();
		v.codes = codes;
		v.config = copy(settings);
		v.framebufferWidth = framebufferWidth;
		v.framebufferHeight = framebufferHeight;
		// Scene3DOrchestrator.create(): the viewport, the camera, the scene; the orchestrator's constructor initializes
		// the controller and the input processor.
		v.viewport = new ViewportDimensions(WIDTH, HEIGHT, framebufferWidth, framebufferHeight);
		v.camera = Camera.builder().withFieldOfView(Math.toRadians(10)).withAspectRatio(v.viewport.getAspectRatio())
				.withClippingPlanes(0.1f, 100f).withFixedCenterOfInterest(false).build();
		v.scene = new Scene(rocket, v.camera, v.config);
		v.controller = new CameraController(rocket, v.camera, v.scene, v.config);
		v.controller.initialize(rocket, v.viewport.getAspectRatio());
		v.input = new InputState();
		v.processor = new DefaultSceneInputProcessor(v.input, new DefaultRaycaster(), v.scene, v.controller, v.config);
		v.processor.updateDimensions(v.viewport);
		// GLScenePanel.createScene(): rebuildRocketScene(false) (the snapshot's objects, the rocket rotation applied),
		// then focusOnRocket(); then the first frame.
		Renderable none = new Renderable() {
			@Override
			public void render() {
			}

			@Override
			public void cleanup() {
			}
		};
		for (ComponentInstance ci : snapshot.getComponentInstances()) {
			SceneObject object = SceneObject.withRenderable(ci.component(), ci.mesh(), none, new Vector3f(0, 0, 0),
					null, ci.appearanceRole());
			object.getModelMatrix().set(ci.modelMatrix());
			v.scene.addObject(object);
		}
		for (MotorInstance mi : snapshot.getMotorInstances()) {
			SceneObject object = SceneObject.withIndependentAppearance(mi.mountForSelectionGrouping(), mi.motorMesh(),
					none, new Vector3f(0, 0, 0), null);
			object.getModelMatrix().set(mi.modelMatrix());
			v.scene.addObject(object);
		}
		v.scene.applyRocketRotationToRocketObjects();
		v.controller.focusOnRocket();
		frame(v);
		record(v, "initial");
		if (!firstOnly) {
			steps(v);
		}

		Map<String, Object> json = CanonicalJson.object();
		if (design) {
			json.put("configuration", rocket.getSelectedConfiguration().getId().toString());
		}
		Map<String, Object> applied = CanonicalJson.object();
		applied.put("quality", settings.getQuality().getQuality().name());
		applied.put("rotateRocketOnDrag", settings.getVisualEffects().isRotateRocketOnDrag());
		applied.put("dragSensitivity", CanonicalJson.f32(settings.getVisualEffects().getDragRotationSensitivity()));
		json.put("settings", applied);
		BoundingBox bounds = rocket.getBoundingBox();
		json.put("bounds", List.of(CanonicalJson.f64(bounds.min.getX()), CanonicalJson.f64(bounds.min.getY()),
				CanonicalJson.f64(bounds.min.getZ()), CanonicalJson.f64(bounds.max.getX()),
				CanonicalJson.f64(bounds.max.getY()), CanonicalJson.f64(bounds.max.getZ())));
		json.put("components", codes.legend);
		json.put("viewport", List.of(CanonicalJson.integer(WIDTH), CanonicalJson.integer(HEIGHT),
				CanonicalJson.integer(framebufferWidth), CanonicalJson.integer(framebufferHeight)));
		json.put("steps", v.steps);
		json.put("picks", v.picks);
		return json;
	}

	/** One frame of Scene3DOrchestrator.update(): the queued input, then the camera's update(). */
	static void frame(View v) {
		v.processor.processInput();
		v.controller.update();
	}

	/** A drag past GLScenePanel's 5 pixel threshold, consumed by one frame. */
	static void drag(View v, float dx, float dy) {
		v.input.dragJustStarted = true;
		v.input.addDrag(dx, dy);
		frame(v);
	}

	/** The steps after "initial", in STEPS' order. */
	static void steps(View v) throws Exception {
		// A left drag with "Rotate rocket when dragging" (the default): the rocket turns about the pivot.
		drag(v, 120f, 40f);
		record(v, "rocket-drag");
		// A right (or Alt) drag: the main light turns.
		v.input.isLightDragging = true;
		drag(v, 80f, -40f);
		v.input.isLightDragging = false;
		record(v, "light-drag");
		// The wheel at (600, 200): one notch towards the user (getWheelRotation() 1 gives -1), then three away, which
		// one frame consumes together.
		v.input.addScroll(-1f, 600, 200);
		frame(v);
		record(v, "wheel-out");
		v.input.addScroll(3f, 600, 200);
		frame(v);
		record(v, "wheel-in-3");
		// A pan (a middle drag, Ctrl+drag or the pan mode).
		v.input.isPanning = true;
		drag(v, 50f, -30f);
		v.input.isPanning = false;
		record(v, "pan");
		// A second rotation, zoomed in (the sensitivity's zoom factor) and past a yaw of pi/2 (the roll flips).
		drag(v, 60f, 25f);
		record(v, "rocket-drag-zoomed");
		// The zoom selector: 200 %, then past both limits.
		v.controller.setZoomScale(2.0);
		frame(v);
		record(v, "zoom-2");
		v.controller.setZoomScale(0.01);
		frame(v);
		record(v, "zoom-0.01");
		v.controller.setZoomScale(100.0);
		frame(v);
		record(v, "zoom-100");
		// A notch in at the nearest distance: the distance stays, so the centre of interest does.
		v.input.addScroll(1f, 200, 100);
		frame(v);
		record(v, "wheel-in-at-limit");
		// Zoom to fit (RocketFigure3d.zoomToFit(): Scene3DOrchestrator.resetViewAndFocusOnRocket()).
		v.scene.resetRocketRotation();
		v.controller.resetView();
		v.controller.focusOnRocket();
		frame(v);
		record(v, "zoom-to-fit");
		// "Rotate rocket when dragging" off: the camera orbits, then across the pole (no pitch clamp).
		v.config.getVisualEffects().setRotateRocketOnDrag(false);
		drag(v, 100f, 50f);
		record(v, "camera-orbit");
		drag(v, -30f, 120f);
		record(v, "camera-orbit-pole");
		// F: focusOnRocket() keeps the angles.
		v.controller.focusOnRocket();
		frame(v);
		record(v, "focus-F");
		// A resize while not fitted changes the aspect alone; at 100 % the camera fits again, and a resize refits.
		v.controller.setZoomScale(1.5);
		frame(v);
		record(v, "zoom-1.5");
		resize(v, 600, 400);
		record(v, "resize-600x400-unfitted");
		v.controller.setZoomScale(1.0);
		frame(v);
		record(v, "zoom-1");
		resize(v, 400, 400);
		record(v, "resize-400x400");
		if (v.steps.size() != STEPS.size()) {
			throw new IllegalStateException("the steps are not STEPS");
		}
	}

	/**
	 * Scene3DOrchestrator.resize() at the run's display scale (the framebuffer the window's size times the run's
	 * framebuffer width over WIDTH: exact for the sizes here), then a frame.
	 */
	static void resize(View v, int width, int height) {
		boolean wasZoomFitting = v.controller.isZoomFitting();
		if ((width * v.framebufferWidth) % WIDTH != 0 || (height * v.framebufferHeight) % HEIGHT != 0) {
			throw new IllegalStateException("a framebuffer of no whole size");
		}
		v.viewport.update(width, height, width * v.framebufferWidth / WIDTH, height * v.framebufferHeight / HEIGHT);
		v.controller.resize(v.viewport.getAspectRatio());
		if (wasZoomFitting) {
			v.controller.focusOnRocket();
		}
		v.processor.updateDimensions(v.viewport);
		frame(v);
	}

	// ------------------------------------------------------------------------------------ the records

	static void record(View v, String step) throws Exception {
		if (!STEPS.get(v.steps.size()).equals(step)) {
			throw new IllegalStateException("step " + step + " out of order");
		}
		Camera camera = v.camera;
		Map<String, Object> json = CanonicalJson.object();
		json.put("step", step);
		json.put("viewport", List.of(CanonicalJson.integer(v.viewport.getWindowWidth()),
				CanonicalJson.integer(v.viewport.getWindowHeight()),
				CanonicalJson.integer(v.viewport.getFramebufferWidth()),
				CanonicalJson.integer(v.viewport.getFramebufferHeight())));
		json.put("angleX", CanonicalJson.f32(camera.getAngleX()));
		json.put("angleY", CanonicalJson.f32(camera.getAngleY()));
		json.put("distance", CanonicalJson.f32(camera.getDistance()));
		json.put("fov", CanonicalJson.f32(camera.getFieldOfView()));
		json.put("aspect", CanonicalJson.f32((Float) field(Camera.class, "aspectRatio").get(camera)));
		json.put("near", CanonicalJson.f32((Float) method(Camera.class, "getEffectiveNearPlane").invoke(camera)));
		json.put("far", CanonicalJson.f32((Float) method(Camera.class, "getEffectiveFarPlane").invoke(camera)));
		json.put("minZoom", CanonicalJson.f32((Float) field(Camera.class, "minZoom").get(camera)));
		json.put("maxZoom", CanonicalJson.f32((Float) field(Camera.class, "maxZoom").get(camera)));
		json.put("centerOfInterest", vector(camera.getCenterOfInterest()));
		json.put("viewOffset", vector((Vector3f) field(Camera.class, "viewOffset").get(camera)));
		json.put("lookAt", vector(camera.getEffectiveLookAt()));
		json.put("position", vector(camera.getPosition()));
		json.put("view", matrix(camera.getViewMatrix()));
		json.put("projection", matrix(camera.getProjectionMatrix()));
		// getZoomScale(): focusedDistance / distance in float, widened.
		json.put("zoomScale", CanonicalJson.f32((float) v.controller.getZoomScale()));
		json.put("focusedDistance",
				CanonicalJson.f32((Float) field(CameraController.class, "focusedDistance").get(v.controller)));
		json.put("fitting", v.controller.isZoomFitting());
		boolean rotateRocket = v.config.getVisualEffects().isRotateRocketOnDrag();
		json.put("rotateRocketOnDrag", rotateRocket);
		json.put("rocketYaw", CanonicalJson.f32((Float) field(Scene.class, "rocketDragYaw").get(v.scene)));
		json.put("rocketRoll", CanonicalJson.f32((Float) field(Scene.class, "rocketDragRoll").get(v.scene)));
		json.put("rocketTransform", matrix(v.scene.getRocketRotationTransform(new Matrix4f())));
		json.put("pivot", vector(v.scene.getRocketRotationPivot(new Vector3f())));
		// CameraPointOfInterestPass.getMarkerPosition(): the rotation pivot marker of the active drag mode.
		Method marker = method(Class.forName("info.openrocket.swing.gui.figure3d.rendering.passes"
				+ ".CameraPointOfInterestPass"), "getMarkerPosition", SceneView.class, boolean.class);
		json.put("marker", vector((Vector3f) marker.invoke(null, v.scene, rotateRocket)));
		json.put("light", vector(v.scene.getLightController().getLight(0).getDirection()));
		v.steps.add(json);
		if (PICKED.contains(step)) {
			v.picks.add(pick(v, step));
		}
	}

	/** The component picked at each cell's centre, the rays of RAY_CELLS and a sample of each component. */
	static Map<String, Object> pick(View v, String step) throws Exception {
		DefaultRaycaster ray = new DefaultRaycaster();
		Map<SceneObject, float[]> boxes = worldBoxes(v);
		char[][] grid = new char[ROWS][COLUMNS];
		List<Object> rows = new ArrayList<>();
		for (int r = 0; r < ROWS; r++) {
			for (int c = 0; c < COLUMNS; c++) {
				cast(v, ray, r, c);
				SceneObject hit = ray.getIntersectedObject(candidates(v, ray, boxes));
				grid[r][c] = hit == null ? '.' : code(v, hit);
			}
			rows.add(new String(grid[r]));
		}
		List<Object> rays = new ArrayList<>();
		for (int[] cell : RAY_CELLS) {
			cast(v, ray, cell[0], cell[1]);
			Map<String, Object> json = CanonicalJson.object();
			json.put("cell", List.of(CanonicalJson.integer(cell[0]), CanonicalJson.integer(cell[1])));
			json.put("origin", vector(ray.getRayOrigin()));
			json.put("direction", vector(ray.getRayDirection()));
			rays.add(json);
		}
		List<Object> samples = new ArrayList<>();
		for (int i = 0; i < CODES.length(); i++) {
			Map<String, Object> sample = sample(v, ray, boxes, grid, CODES.charAt(i));
			if (sample != null) {
				samples.add(sample);
			}
		}
		Map<String, Object> json = CanonicalJson.object();
		json.put("step", step);
		json.put("rows", rows);
		json.put("rays", rays);
		json.put("samples", samples);
		return json;
	}

	/**
	 * The world bounds of each selectable object (min x, y, z, max x, y, z of its vertices under its model matrix, by
	 * JOML's transformPosition() as the raycaster transforms them), widened by a thousandth of their largest
	 * coordinate plus one.
	 */
	static Map<SceneObject, float[]> worldBoxes(View v) {
		Map<SceneObject, float[]> boxes = new IdentityHashMap<>();
		Vector3f p = new Vector3f();
		for (SceneObject object : v.scene.getObjects()) {
			float[] box = {Float.MAX_VALUE, Float.MAX_VALUE, Float.MAX_VALUE, -Float.MAX_VALUE, -Float.MAX_VALUE,
					-Float.MAX_VALUE};
			for (Vertex vertex : object.getMesh().getVertices()) {
				object.getModelMatrix().transformPosition(p.set(vertex.position));
				box[0] = Math.min(box[0], p.x);
				box[1] = Math.min(box[1], p.y);
				box[2] = Math.min(box[2], p.z);
				box[3] = Math.max(box[3], p.x);
				box[4] = Math.max(box[4], p.y);
				box[5] = Math.max(box[5], p.z);
			}
			float largest = 0;
			for (float value : box) {
				largest = Math.max(largest, Math.abs(value));
			}
			float margin = 1e-3f * (1 + largest);
			for (int i = 0; i < 3; i++) {
				box[i] -= margin;
				box[i + 3] += margin;
			}
			boxes.put(object, box);
		}
		return boxes;
	}

	/**
	 * The objects, in the scene's order, whose widened world bounds the raycaster's ray meets: what
	 * getIntersectedObject() over every object would pick it picks over these (an object outside them has no triangle
	 * the ray meets, and the order, which decides between equal distances, is kept). Only a shortcut: with
	 * -Dprobe.allObjects=true every object is given (the tables are the same).
	 */
	static List<SceneObject> candidates(View v, DefaultRaycaster ray, Map<SceneObject, float[]> boxes) {
		if (Boolean.getBoolean("probe.allObjects")) {
			return v.scene.getObjects();
		}
		Vector3f o = ray.getRayOrigin();
		Vector3f d = ray.getRayDirection();
		double[] origin = {o.x, o.y, o.z};
		double[] direction = {d.x, d.y, d.z};
		List<SceneObject> candidates = new ArrayList<>();
		for (SceneObject object : v.scene.getObjects()) {
			float[] box = boxes.get(object);
			double near = Double.NEGATIVE_INFINITY;
			double far = Double.POSITIVE_INFINITY;
			boolean meets = true;
			for (int i = 0; i < 3 && meets; i++) {
				if (Math.abs(direction[i]) < 1e-12) {
					meets = origin[i] >= box[i] && origin[i] <= box[i + 3];
				} else {
					double t1 = (box[i] - origin[i]) / direction[i];
					double t2 = (box[i + 3] - origin[i]) / direction[i];
					near = Math.max(near, Math.min(t1, t2));
					far = Math.min(far, Math.max(t1, t2));
				}
			}
			if (meets && far >= Math.max(near, 0.0)) {
				candidates.add(object);
			}
		}
		return candidates;
	}

	/** The raycaster set to the centre of cell (@p r, @p c), as processClickInput() sets it. */
	static DefaultRaycaster cast(View v, DefaultRaycaster ray, int r, int c) {
		return castAt(v, ray, CELL / 2 + CELL * c, CELL / 2 + CELL * r);
	}

	/** The raycaster set to the window point (@p x, @p y), as processClickInput() sets it. */
	static DefaultRaycaster castAt(View v, DefaultRaycaster ray, int x, int y) {
		ray.update(v.viewport.windowToFramebufferX(x), v.viewport.windowToFramebufferY(y),
				v.viewport.getFramebufferWidth(), v.viewport.getFramebufferHeight(), v.camera);
		return ray;
	}

	static char code(View v, SceneObject hit) {
		Character code = v.codes.code.get(hit.getRocketComponent());
		if (code == null) {
			throw new IllegalStateException("a hit on an object of no component");
		}
		return code;
	}

	/** The margin (window pixels) around a sample's cell centre that picks its component too. */
	static final int SAMPLE_MARGIN = 2;
	/** The least relative gap between a sample's distance and any other object's along its ray. */
	static final float SAMPLE_DEPTH_GAP = 1e-3f;

	/**
	 * The sample of the component of @p code: the first of its cells in row-major order where the component is picked
	 * robustly (the rays SAMPLE_MARGIN window pixels left of, right of, above and below the centre pick it too, and no
	 * other object lies along the centre's ray within a relative SAMPLE_DEPTH_GAP of its distance), with the distance
	 * of its hit along the ray (DefaultRaycaster.intersects() of the picked object; the nearest object checked
	 * against getIntersectedObject()); null where no cell is robust.
	 */
	static Map<String, Object> sample(View v, DefaultRaycaster ray, Map<SceneObject, float[]> boxes, char[][] grid,
			char code) throws Exception {
		Method intersects = method(DefaultRaycaster.class, "intersects", Mesh.class, Matrix4f.class);
		for (int r = 0; r < ROWS; r++) {
			for (int c = 0; c < COLUMNS; c++) {
				if (grid[r][c] != code || !robustAround(v, ray, boxes, r, c, code)) {
					continue;
				}
				cast(v, ray, r, c);
				SceneObject nearest = null;
				float distance = Float.MAX_VALUE;
				List<Float> others = new ArrayList<>();
				for (SceneObject object : v.scene.getObjects()) {
					if (!object.isSelectable()) {
						continue;
					}
					float t = (Float) intersects.invoke(ray, object.getMesh(), object.getModelMatrix());
					if (t >= 0 && t < distance) {
						if (nearest != null) {
							others.add(distance);
						}
						distance = t;
						nearest = object;
					} else if (t >= 0) {
						others.add(t);
					}
				}
				if (nearest == null || nearest != ray.getIntersectedObject(v.scene.getObjects())
						|| code(v, nearest) != code) {
					throw new IllegalStateException("the sample's nearest object is not the raycaster's");
				}
				boolean apart = true;
				for (float other : others) {
					apart &= other > distance * (1 + SAMPLE_DEPTH_GAP);
				}
				if (!apart) {
					continue;
				}
				Map<String, Object> json = CanonicalJson.object();
				json.put("tree", CanonicalJson.integer(v.codes.tree.get(nearest.getRocketComponent())));
				json.put("cell", List.of(CanonicalJson.integer(r), CanonicalJson.integer(c)));
				json.put("distance", CanonicalJson.f32(distance));
				return json;
			}
		}
		return null;
	}

	/** Whether the rays SAMPLE_MARGIN pixels around cell (@p r, @p c)'s centre pick the component of @p code. */
	static boolean robustAround(View v, DefaultRaycaster ray, Map<SceneObject, float[]> boxes, int r, int c,
			char code) {
		int x = CELL / 2 + CELL * c;
		int y = CELL / 2 + CELL * r;
		int[][] offsets = {{-SAMPLE_MARGIN, 0}, {SAMPLE_MARGIN, 0}, {0, -SAMPLE_MARGIN}, {0, SAMPLE_MARGIN}};
		for (int[] offset : offsets) {
			castAt(v, ray, x + offset[0], y + offset[1]);
			SceneObject hit = ray.getIntersectedObject(candidates(v, ray, boxes));
			if (hit == null || code(v, hit) != code) {
				return false;
			}
		}
		return true;
	}

	static List<Object> vector(Vector3f v) {
		return List.of(CanonicalJson.f32(v.x), CanonicalJson.f32(v.y), CanonicalJson.f32(v.z));
	}

	/** The 16 floats in column-major order (JOML's get(float[]), OpenGL's order: m00 m01 m02 m03 m10 ...). */
	static List<Object> matrix(Matrix4f m) {
		List<Object> values = new ArrayList<>();
		for (float value : m.get(new float[16])) {
			values.add(CanonicalJson.f32(value));
		}
		return values;
	}

	static Field field(Class<?> type, String name) throws Exception {
		Field field = type.getDeclaredField(name);
		field.setAccessible(true);
		return field;
	}

	static Method method(Class<?> type, String name, Class<?>... parameters) throws Exception {
		Method method = type.getDeclaredMethod(name, parameters);
		method.setAccessible(true);
		return method;
	}

	// ------------------------------------------------------------------------------------ CameraPointOfInterestPassTest

	/**
	 * The two scenes of CameraPointOfInterestPassTest (rocketRotationModeUsesScenePivot,
	 * cameraOrbitModeUsesEffectiveLookAtTarget): Camera.builder()'s defaults with an aspect of 1.6 and a free centre of
	 * interest, the centre of interest (5, 0, 0), the pivot taken from the camera in the first, a pan of (0, 100) in a
	 * viewport of 1000 x 500, and the camera updated in the first. The third test (the Photo Studio's pivot override)
	 * is not ported.
	 */
	static void markerCases() throws Exception {
		DeterministicUuids.reseed("marker cases");
		for (String name : List.of("rocket-rotation-mode-uses-scene-pivot",
				"camera-orbit-mode-uses-effective-look-at-target")) {
			boolean rotation = name.startsWith("rocket-rotation");
			Camera camera = Camera.builder().withAspectRatio(1.6f).withFixedCenterOfInterest(false).build();
			Scene scene = new Scene(new Rocket(), camera, new RenderingConfiguration());
			camera.setCenterOfInterest(new Vector3f(5.0f, 0.0f, 0.0f));
			if (rotation) {
				scene.updateRocketPivotFromCamera();
			}
			camera.pan(0.0f, 100.0f, 1000, 500);
			if (rotation) {
				camera.update();
			}
			Method marker = method(Class.forName("info.openrocket.swing.gui.figure3d.rendering.passes"
					+ ".CameraPointOfInterestPass"), "getMarkerPosition", SceneView.class, boolean.class);
			Map<String, Object> json = CanonicalJson.object();
			json.put("pivot", vector(scene.getRocketRotationPivot(new Vector3f())));
			json.put("lookAt", vector(camera.getEffectiveLookAt()));
			json.put("viewOffset", vector((Vector3f) field(Camera.class, "viewOffset").get(camera)));
			json.put("centerOfInterest", vector(camera.getCenterOfInterest()));
			json.put("position", vector(camera.getPosition()));
			json.put("view", matrix(camera.getViewMatrix()));
			json.put("markerRotateRocket", vector((Vector3f) marker.invoke(null, scene, true)));
			json.put("markerOrbitCamera", vector((Vector3f) marker.invoke(null, scene, false)));
			line("M", name, CanonicalJson.write(json));
		}
	}
}
