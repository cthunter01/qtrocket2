package probe;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;
import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.figure3d.input.InputState;
import info.openrocket.swing.gui.figure3d.scene.controllers.CameraController;
import info.openrocket.swing.gui.figure3d.scene.controllers.DefaultSceneInputProcessor;
import info.openrocket.swing.gui.figure3d.scene.graph.Camera;
import info.openrocket.swing.gui.figure3d.scene.graph.Light;
import info.openrocket.swing.gui.figure3d.scene.graph.LightVisualizer;
import info.openrocket.swing.gui.figure3d.scene.graph.Scene;
import info.openrocket.swing.gui.figure3d.scene.graph.SceneObject;
import info.openrocket.swing.gui.figure3d.scene.properties.RenderingConfiguration;
import info.openrocket.swing.gui.figure3d.scene.properties.ViewportDimensions;
import info.openrocket.swing.gui.util.SwingPreferences;

import org.joml.Matrix4f;
import org.joml.Vector3f;

import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;

/**
 * Milestone 6 run 4, part O2: where OpenRocket's light visualizer (swing gui/figure3d: scene/graph/LightVisualizer)
 * places the parts of the design view's light on a real scene: the example "A simple model rocket" (data/examples,
 * loaded with OpenRocket's services, its automatic dimensions settled), a Scene and a CameraController made as
 * Scene3DOrchestrator.create() makes them for a window of 800 x 400 (field of view 10 degrees, clipping 0.1 to 100,
 * a free centre of interest), the camera listener's refresh of the visualizer (Scene3DOrchestrator.java:353-361).
 * QtRocket's figure3d (LightVisualizer, Scene3DOrchestrator) is compared with it.
 *
 * Java makes a visualizer's parts as scene objects that upload their meshes to OpenGL (SceneObject's public
 * constructor makes a GLRenderableMesh), which needs a context; the probe has none. So the parts are allocated without
 * their constructor (sun.misc.Unsafe.allocateInstance(), the model matrix set to a new Matrix4f by reflection), and
 * placed by the public LightVisualizer.updateVisualsForLight(), which is what createVisualsForLight() does to new
 * parts (each sphere's matrix the translation of its position, each tube's the segment's transform), and what the
 * light manager's refreshVisualizer() does on a camera change and a light drag. The scene keeps its visualizers hidden
 * (the light manager makes none), and the probe places its own parts at each step where the manager would.
 *
 * The steps: made (placed with the camera as the builder made it, before the controller's initialize(), as Scene's
 * constructor makes them; printed after it, with the eye initialize() gives), the fit (focusOnRocket(), the camera listener; then the controller's update()), the right
 * drag of the light by (40, -25) (DefaultSceneInputProcessor.updateMainLightRadialAngle(), private, by reflection;
 * its refreshVisualizer()), an orbit of the camera by (5, 0) (handleOrbit(), the listener), the rocket turned by
 * Scene.orbitRocket(30, 10, 1) (no refresh: the parts stay) and an orbit by (-3, 2), and a point light's two parts.
 *
 * Every line: the step's light direction and the camera's eye, then each part's model matrix in column order (JOML's
 * m00, m01, ...); floats as the hex of Float.floatToIntBits, '^' before every value that may come through sin, cos or
 * pow at some step (the light's direction, the camera's eye and every entry of a part's model matrix, the exact ones
 * such as a point light's translation included: compared within 1e-5 of its magnitude, at least 1e-5); the light's
 * position, the only values without '^', exactly.
 * tests/core/figure3d/figure3d_light_visualizer_probe_tests.cpp compares QtRocket's results with it, line by line.
 */
public final class Figure3DLightVisualizerProbe {

	private static final int WINDOW_WIDTH = 800;
	private static final int WINDOW_HEIGHT = 400;

	public static void main(String[] args) throws Exception {
		bootstrap();
		File examples = new File(System.getProperty("qtrocket.repo"), "data/examples");
		OpenRocketDocument document = new GeneralRocketLoader(new File(examples, "A simple model rocket.ork")).load();
		Rocket rocket = document.getRocket();
		settle(rocket);

		ViewportDimensions viewport = new ViewportDimensions(WINDOW_WIDTH, WINDOW_HEIGHT, WINDOW_WIDTH, WINDOW_HEIGHT);
		Camera camera = Camera.builder()
				.withFieldOfView(Math.toRadians(10))
				.withAspectRatio(viewport.getAspectRatio())
				.withClippingPlanes(0.1f, 100f)
				.withFixedCenterOfInterest(false)
				.build();
		RenderingConfiguration config = new RenderingConfiguration();
		Scene scene = new Scene(rocket, camera, config);
		LightVisualizer visualizer = new LightVisualizer();
		Light light = scene.getLightController().getLight(0);
		List<SceneObject> parts = newParts(13);

		visualizer.updateVisualsForLight(light, parts, scene);

		CameraController controller = new CameraController(rocket, camera, scene, config);
		controller.initialize(rocket, viewport.getAspectRatio());
		controller.addCameraChangeListener(ignored -> visualizer.updateVisualsForLight(light, parts, scene));
		print("made", light, camera, parts);

		controller.focusOnRocket();
		print("fit", light, camera, parts);
		controller.update();

		DefaultSceneInputProcessor processor = new DefaultSceneInputProcessor(new InputState(), null, scene,
				controller, config);
		Method drag = DefaultSceneInputProcessor.class.getDeclaredMethod("updateMainLightRadialAngle", float.class,
				float.class);
		drag.setAccessible(true);
		drag.invoke(processor, 40f, -25f);
		visualizer.updateVisualsForLight(light, parts, scene);
		print("light drag 40 -25", light, camera, parts);
		controller.update();

		controller.handleOrbit(5f, 0f);
		print("orbit 5 0", light, camera, parts);
		controller.update();

		scene.orbitRocket(30f, 10f, 1f);
		print("rocket turned 30 10", light, camera, parts);
		controller.handleOrbit(-3f, 2f);
		print("rocket turned 30 10, orbit -3 2", light, camera, parts);

		Light point = Light.point(new Vector3f(1f, 2f, 3f), new Vector3f(1f, 0.5f, 0.25f));
		List<SceneObject> pointParts = newParts(2);
		visualizer.updateVisualsForLight(point, pointParts, scene);
		print("point light", point, camera, pointParts);
	}

	/** @p count parts without their constructor (no OpenGL), each with the identity as its model matrix. */
	static List<SceneObject> newParts(int count) throws Exception {
		Field unsafeField = sun.misc.Unsafe.class.getDeclaredField("theUnsafe");
		unsafeField.setAccessible(true);
		sun.misc.Unsafe unsafe = (sun.misc.Unsafe) unsafeField.get(null);
		Field model = SceneObject.class.getDeclaredField("modelMatrix");
		model.setAccessible(true);
		List<SceneObject> parts = new ArrayList<>();
		for (int i = 0; i < count; i++) {
			SceneObject part = (SceneObject) unsafe.allocateInstance(SceneObject.class);
			model.set(part, new Matrix4f());
			parts.add(part);
		}
		return parts;
	}

	static void print(String step, Light light, Camera camera, List<SceneObject> parts) {
		System.out.println("== " + step);
		Vector3f eye = camera.getPosition();
		System.out.println("light " + light.getType().ordinal() + " direction " + hex(light.getDirection().x, true)
				+ " " + hex(light.getDirection().y, true) + " " + hex(light.getDirection().z, true) + " position "
				+ hex(light.getPosition().x, false) + " " + hex(light.getPosition().y, false) + " "
				+ hex(light.getPosition().z, false) + " eye " + hex(eye.x, true) + " " + hex(eye.y, true) + " "
				+ hex(eye.z, true));
		for (int i = 0; i < parts.size(); i++) {
			Matrix4f m = parts.get(i).getModelMatrix();
			float[] values = m.get(new float[16]);
			StringBuilder line = new StringBuilder("part " + i);
			for (float value : values) {
				line.append(' ').append(hex(value, true));
			}
			System.out.println(line);
		}
	}

	static String hex(float value, boolean throughTrig) {
		return (throughTrig ? "^" : "") + String.format("%08x", Float.floatToIntBits(value));
	}

	/** MeshPinsProbe.settle(): the automatic dimensions read until they stop changing. */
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
				bind(ApplicationPreferences.class).to(SwingPreferences.class).in(Scopes.SINGLETON);
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
	}
}
