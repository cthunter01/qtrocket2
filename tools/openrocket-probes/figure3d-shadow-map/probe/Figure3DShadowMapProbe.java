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
import info.openrocket.swing.gui.figure3d.geometry.RocketMeshBuilder;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot.ComponentInstance;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot.MotorInstance;
import info.openrocket.swing.gui.figure3d.materials.Appearance3D;
import info.openrocket.swing.gui.figure3d.rendering.Renderable;
import info.openrocket.swing.gui.figure3d.rendering.passes.ShadowPass;
import info.openrocket.swing.gui.figure3d.scene.graph.Camera;
import info.openrocket.swing.gui.figure3d.scene.graph.Scene;
import info.openrocket.swing.gui.figure3d.scene.graph.SceneObject;
import info.openrocket.swing.gui.figure3d.scene.graph.SceneView;
import info.openrocket.swing.gui.figure3d.scene.properties.GraphicsQualitySettings.RenderQuality;
import info.openrocket.swing.gui.figure3d.scene.properties.RenderingConfiguration;
import info.openrocket.swing.gui.util.SwingPreferences;

import org.joml.Matrix4f;
import org.joml.Vector3f;

import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;

/**
 * Milestone 6 run 4, group O (the fixer of O1's review): the light-space matrix OpenRocket's shadow pass (swing
 * gui/figure3d: rendering/passes/ShadowPass, its private buildLightSpaceMatrix(), ShadowPass.java:238-285, with
 * snapProjectionCenter(), :557-564) fits over the design view's scene of four examples (data/examples, loaded with
 * OpenRocket's services and the bundled motors, their automatic dimensions settled): the scene of a window of 800 x
 * 400 (field of view 10 degrees, clipping 0.1 to 100, a free centre of interest) at LOW quality, the light
 * visualizers hidden, the objects of RocketMeshBuilder.buildSnapshot() (each component and motor instance with its
 * model matrix, the rocket's rotation applied: Scene.applyRocketRotationToRocketObjects()), the scene's main light's
 * direction (the design view's oblique default: lookAt with the up vector +y), for shadow maps of 1024 and 2048
 * texels (the projection's centre snapped to whole texels).
 *
 * Java's pass makes its framebuffer and depth texture in its constructor (OpenGL), so the probe allocates one without
 * it (sun.misc.Unsafe.allocateInstance(), its final Matrix4f and Vector3f fields set to new ones by reflection) and
 * sets its map's size by reflection; the scene's objects get a renderable that draws nothing (no OpenGL).
 *
 * One line per design and map size: the design, the map's size, whether a matrix was built, the scene's object count,
 * then the light-space matrix in column order (JOML's m00, m01, ...), each float as the hex of
 * Float.floatToIntBits. tests/core/figure3d/figure3d_shadow_map_probe_tests.cpp compares QtRocket's
 * ShadowPassState::fitLightSpaceMatrix() with it (the matrix within 1e-5 of each value's magnitude, at least 1e-5:
 * the meshes' vertices come through sin and cos).
 */
public final class Figure3DShadowMapProbe {

	private static final int WINDOW_WIDTH = 800;
	private static final int WINDOW_HEIGHT = 400;

	private static final String[][] DESIGNS = {
			{ "example_a_simple_model_rocket", "A simple model rocket.ork" },
			{ "example_parallel_booster_staging", "Parallel booster staging.ork" },
			{ "example_pods_airframes_and_winglets", "Pods--airframes and winglets.ork" },
			{ "example_three_stage_low_power_rocket", "Three stage low power rocket.ork" } };

	private static final int[] MAP_SIZES = { 1024, 2048 };

	public static void main(String[] args) throws Exception {
		bootstrap();
		File examples = new File(System.getProperty("qtrocket.repo"), "data/examples");
		for (String[] design : DESIGNS) {
			design(design[0], new File(examples, design[1]));
		}
	}

	static void design(String name, File file) throws Exception {
		OpenRocketDocument document = new GeneralRocketLoader(file).load();
		Rocket rocket = document.getRocket();
		settle(rocket);

		RenderingConfiguration config = new RenderingConfiguration();
		config.getVisualEffects().setLightVisualizersVisible(false);
		config.getQuality().setQuality(RenderQuality.LOW);
		Camera camera = Camera.builder()
				.withFieldOfView(Math.toRadians(10))
				.withAspectRatio((float) WINDOW_WIDTH / WINDOW_HEIGHT)
				.withClippingPlanes(0.1f, 100f)
				.withFixedCenterOfInterest(false)
				.build();
		Scene scene = new Scene(rocket, camera, config);
		RocketSceneSnapshot snapshot = RocketMeshBuilder.buildSnapshot(rocket, config);
		Renderable none = new Renderable() {
			@Override
			public void render() {
			}

			@Override
			public void cleanup() {
			}
		};
		for (ComponentInstance instance : snapshot.getComponentInstances()) {
			SceneObject object = SceneObject.withRenderable(instance.component(), instance.mesh(), none,
					new Vector3f(0, 0, 0), new Appearance3D(), instance.appearanceRole());
			object.getModelMatrix().set(instance.modelMatrix());
			scene.addObject(object);
		}
		for (MotorInstance instance : snapshot.getMotorInstances()) {
			SceneObject object = SceneObject.withIndependentAppearance(instance.mountForSelectionGrouping(),
					instance.motorMesh(), none, new Vector3f(0, 0, 0), new Appearance3D());
			object.getModelMatrix().set(instance.modelMatrix());
			scene.addObject(object);
		}
		scene.applyRocketRotationToRocketObjects();
		Vector3f direction = new Vector3f(scene.getLightController().getLights().get(0).getDirection());

		ShadowPass pass = bare();
		Method build = ShadowPass.class.getDeclaredMethod("buildLightSpaceMatrix", SceneView.class, Vector3f.class);
		build.setAccessible(true);
		Field mapSize = ShadowPass.class.getDeclaredField("shadowMapSize");
		mapSize.setAccessible(true);
		for (int size : MAP_SIZES) {
			mapSize.setInt(pass, size);
			boolean built = (Boolean) build.invoke(pass, scene, direction);
			float[] values = pass.getLightSpaceMatrix().get(new float[16]);
			StringBuilder line = new StringBuilder(name).append(' ').append(size).append(' ').append(built)
					.append(' ').append(scene.getObjects().size());
			for (float value : values) {
				line.append(' ').append(String.format("%08x", Float.floatToIntBits(value)));
			}
			System.out.println(line);
		}
	}

	/** A ShadowPass without its constructor (no OpenGL), its final matrices and vectors made. */
	static ShadowPass bare() throws Exception {
		Field unsafeField = sun.misc.Unsafe.class.getDeclaredField("theUnsafe");
		unsafeField.setAccessible(true);
		sun.misc.Unsafe unsafe = (sun.misc.Unsafe) unsafeField.get(null);
		ShadowPass pass = (ShadowPass) unsafe.allocateInstance(ShadowPass.class);
		for (Field field : ShadowPass.class.getDeclaredFields()) {
			if (Modifier.isStatic(field.getModifiers())) {
				continue;
			}
			field.setAccessible(true);
			if (field.getType() == Matrix4f.class) {
				field.set(pass, new Matrix4f());
			} else if (field.getType() == Vector3f.class) {
				field.set(pass, new Vector3f());
			}
		}
		return pass;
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

	/** OpenRocket's services for testing, with SwingPreferences and the bundled motors (a copy of the database). */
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
