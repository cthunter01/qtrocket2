package probe;

import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;

import info.openrocket.swing.gui.figure3d.input.InputState;
import info.openrocket.swing.gui.figure3d.scene.controllers.DefaultSceneInputProcessor;
import info.openrocket.swing.gui.figure3d.scene.controllers.LightController;
import info.openrocket.swing.gui.figure3d.scene.graph.Light;
import info.openrocket.swing.gui.figure3d.scene.graph.Scene;
import info.openrocket.swing.gui.figure3d.scene.properties.RenderingConfiguration;

import org.joml.Vector3f;

/**
 * Milestone 6 run 1, part C4: what OpenRocket's 3D light model (swing gui/figure3d: scene/graph/Light, the
 * LightManager a Scene makes, scene/controllers/LightController, and the light drag of DefaultSceneInputProcessor,
 * its private updateMainLightRadialAngle() called by reflection) gives, headless, for the cases QtRocket's light model
 * (include/QtRocket/figure3d: Light, LightModel) is compared on: the lights Light.directional() and Light.point()
 * make (a direction normalized, zero, tiny, huge), setDirection(), the design view's one light (Scene.java:68-70) and
 * what the light manager does with more lights than MAX_LIGHTS, out-of-range indices, replaced and removed lights; and
 * the right or Alt drag's rotation of the main light for single drags from the design view's light, for sequences of
 * drags, and for lights pointing straight up or down, nearly so, along the axes, and a point light.
 *
 * The scene is made without a rocket and a camera (new Scene(null, null, config)), which the light model never reads
 * while the light visualizers are hidden (their default), and the input processor without a raycaster and a camera
 * controller, which the light drag never reads. No OpenRocket services are needed; no window.
 *
 * Every line is a case: its operation, its inputs and "->" its result. A float prints as the hex of
 * Float.floatToIntBits (every NaN 7fc00000); a value preceded by '^' comes through sin or cos (a rotation) and is
 * compared within 1e-5 of the largest magnitude of its line (at least 1), every other one exactly. Some lines end with
 * " # " and decimals for the reader, which the test ignores. tests/core/figure3d/figure3d_light_probe_tests.cpp
 * compares QtRocket's results with it, line by line.
 */
public final class Figure3DLightProbe {

	/** Single drags from the design view's light: dx, dy. */
	private static final float[][] DRAGS = {
			{0f, 0f},
			{1f, 0f},
			{0f, 1f},
			{-1f, 0f},
			{0f, -1f},
			{10f, -5f},
			{-25f, 35f},
			{25f, -35f},
			{100f, 0f},
			{0f, 100f},
			{0f, 157.07964f},
			{0f, -157.07964f},
			{314.15927f, 0f},
			{628.31854f, 0f},
			{0.5f, 0.25f},
			{2.75f, -1.5f},
			{300f, 300f},
			{-1000f, 2000f},
			{1.0e-3f, 1.0e-3f},
			{Float.NaN, 0f},
			{0f, Float.NaN},
			{Float.POSITIVE_INFINITY, 0f},
			{0f, Float.NEGATIVE_INFINITY},
			{1.0e7f, 0f},
	};

	/** A sequence of drags applied one after another to the design view's light. */
	private static final float[][] SEQUENCE = {
			{3f, -2f}, {7f, 4f}, {-5f, 6f}, {12f, 0f}, {0f, -9f}, {-1.5f, 2.5f}, {40f, 10f}, {-33f, -21f},
			{8f, 8f}, {0.25f, -0.75f}, {-60f, 5f}, {2f, 30f},
	};

	/** Lights pointing elsewhere (setDirection() of the design view's light), each dragged by DRAGS_ELSEWHERE. */
	private static final float[][] DIRECTIONS = {
			{0f, -1f, 0f},
			{0f, 1f, 0f},
			{1.0e-3f, -1f, 0f},
			{1.0e-20f, -1f, 0f},
			{1.0e-30f, -1f, 0f},
			{1f, 0f, 0f},
			{-1f, 0f, 0f},
			{0f, 0f, 1f},
			{0f, 0f, -1f},
			{0.3f, -0.8f, 0.5f},
	};

	private static final float[][] DRAGS_ELSEWHERE = {
			{5f, 7f},
			{0f, 20f},
			{0f, 30f},
			{-12f, -40f},
	};

	public static void main(String[] args) throws Exception {
		lights();
		designView();
		manager();
		drags();
		sequences();
		elsewhere();
		pointLight();
		System.exit(0);
	}

	// --- the sections ------------------------------------------------------------------------------------------------

	private static void lights() {
		System.out.println("== light");
		float[][] directions = {
				{-0.5f, -1.0f, -0.5f},
				{1f, 0f, 0f},
				{3f, 4f, 0f},
				{-2f, 0.5f, 7.25f},
				{0f, 0f, 0f},
				{1.0e-30f, 0f, 0f},
				{1.0e-20f, 0f, 0f},
				{Float.MAX_VALUE, 0f, 0f},
				{Float.NaN, 1f, 0f},
				{Float.POSITIVE_INFINITY, 0f, 0f},
		};
		for (float[] d : directions) {
			System.out.println("directional " + hex(d) + " -> " + describe(Light.directional(d[0], d[1], d[2])));
		}
		Light point = Light.point(new Vector3f(1f, -2f, 3.5f), new Vector3f(0.5f, 0.25f, 2f));
		System.out.println("point " + hex(new float[] {1f, -2f, 3.5f}) + " " + hex(new float[] {0.5f, 0.25f, 2f})
				+ " -> " + describe(point));

		for (float[] d : directions) {
			Light light = Light.directional(0f, -1f, 0f);
			light.setDirection(d[0], d[1], d[2]);
			System.out.println("setDirection " + hex(d) + " -> " + describe(light));
		}
		Light moved = Light.directional(0f, -1f, 0f);
		moved.setPosition(4f, 5f, -6f);
		moved.setColor(0.1f, 0.2f, 3f);
		System.out.println("setPosition setColor " + hex(new float[] {4f, 5f, -6f}) + " "
				+ hex(new float[] {0.1f, 0.2f, 3f}) + " -> " + describe(moved));
		Light pointMoved = Light.point(new Vector3f(1f, 2f, 3f), new Vector3f(1f));
		pointMoved.setDirection(3f, 4f, 0f);
		System.out.println("point setDirection " + hex(new float[] {3f, 4f, 0f}) + " -> " + describe(pointMoved));
	}

	private static void designView() {
		System.out.println("== design view");
		Scene scene = newScene();
		LightController lights = scene.getLightController();
		System.out.println("lights -> " + lights.getLights().size() + " visualizers " + lights.areVisualizersVisible());
		System.out.println("light 0 -> " + describe(lights.getLight(0)));
	}

	private static void manager() {
		System.out.println("== light manager");
		Scene scene = newScene();
		LightController lights = scene.getLightController();
		List<Light> added = new ArrayList<>();
		for (int i = 1; i <= 11; i++) {
			Light light = Light.directional(i, -1f, 0f);
			added.add(light);
			lights.addLight(light);
			System.out.println("addLight " + i + " -> " + lights.getLights().size());
		}
		System.out.println("getLight 9 -> " + describe(lights.getLight(9)));
		System.out.println("getLight 10 -> " + outcome(() -> lights.getLight(10)));
		System.out.println("getLight -1 -> " + outcome(() -> lights.getLight(-1)));
		System.out.println("setLight 10 -> " + outcome(() -> {
			lights.setLight(Light.directional(0f, 0f, 1f), 10);
			return null;
		}));
		lights.setLight(Light.point(new Vector3f(1f, 2f, 3f), new Vector3f(1f)), 3);
		System.out.println("setLight 3 point -> " + lights.getLights().size() + " " + describe(lights.getLight(3)));
		lights.removeLight(added.get(10));
		System.out.println("removeLight never added -> " + lights.getLights().size());
		lights.removeLight(added.get(0));
		System.out.println("removeLight 1 -> " + lights.getLights().size() + " first "
				+ describe(lights.getLight(1)));
		lights.removeLight(lights.getLight(0));
		System.out.println("removeLight design view's -> " + lights.getLights().size() + " first "
				+ describe(lights.getLight(0)));
		lights.addLight(Light.directional(0f, 0f, -1f));
		System.out.println("addLight after remove -> " + lights.getLights().size() + " last "
				+ describe(lights.getLight(lights.getLights().size() - 1)));
		int[] events = {0};
		lights.addLightChangeListener(light -> events[0]++);
		lights.fireLightChanged(lights.getLight(0));
		lights.fireLightChanged(lights.getLight(1));
		System.out.println("fireLightChanged twice -> " + events[0]);
		lights.setVisualizersVisible(false);
		System.out.println("setVisualizersVisible false -> " + lights.areVisualizersVisible());
	}

	private static void drags() throws Exception {
		System.out.println("== drag");
		for (float[] drag : DRAGS) {
			Scene scene = newScene();
			int events = drag(scene, drag[0], drag[1]);
			System.out.println("drag " + hex(drag) + " -> " + rotated(scene.getLightController().getLight(0))
					+ " events " + events + decimals(scene.getLightController().getLight(0).getDirection()));
		}
	}

	private static void sequences() throws Exception {
		System.out.println("== drag sequence");
		Scene scene = newScene();
		for (int i = 0; i < SEQUENCE.length; i++) {
			float[] drag = SEQUENCE[i];
			int events = drag(scene, drag[0], drag[1]);
			System.out.println("step " + i + " " + hex(drag) + " -> " + rotated(scene.getLightController().getLight(0))
					+ " events " + events + decimals(scene.getLightController().getLight(0).getDirection()));
		}
		Scene pole = newScene();
		for (int i = 0; i < 12; i++) {
			int events = drag(pole, 0f, 15f);
			System.out.println("pole " + i + " " + hex(new float[] {0f, 15f}) + " -> "
					+ rotated(pole.getLightController().getLight(0)) + " events " + events
					+ decimals(pole.getLightController().getLight(0).getDirection()));
		}
	}

	private static void elsewhere() throws Exception {
		System.out.println("== drag elsewhere");
		for (float[] direction : DIRECTIONS) {
			for (float[] drag : DRAGS_ELSEWHERE) {
				Scene scene = newScene();
				Light light = scene.getLightController().getLight(0);
				light.setDirection(direction[0], direction[1], direction[2]);
				int events = drag(scene, drag[0], drag[1]);
				System.out.println("from " + hex(direction) + " drag " + hex(drag) + " -> " + rotated(light)
						+ " events " + events + decimals(light.getDirection()));
			}
		}
	}

	private static void pointLight() throws Exception {
		System.out.println("== point light");
		Scene scene = newScene();
		scene.getLightController().setLight(Light.point(new Vector3f(1f, 2f, 3f), new Vector3f(0.5f)), 0);
		int events = drag(scene, 10f, -5f);
		System.out.println("drag " + hex(new float[] {10f, -5f}) + " -> "
				+ describe(scene.getLightController().getLight(0)) + " events " + events);
	}

	// --- helpers -------------------------------------------------------------------------------------------------------

	/** The design view's scene (Scene.java:68-70): its light manager with the one directional light. */
	private static Scene newScene() {
		return new Scene(null, null, new RenderingConfiguration());
	}

	/** DefaultSceneInputProcessor.updateMainLightRadialAngle(dx, dy) on @p scene; the light change events. */
	private static int drag(Scene scene, float dx, float dy) throws Exception {
		int[] events = {0};
		scene.getLightController().addLightChangeListener(light -> events[0]++);
		DefaultSceneInputProcessor processor = new DefaultSceneInputProcessor(new InputState(), null, scene, null,
				new RenderingConfiguration());
		Method method = DefaultSceneInputProcessor.class.getDeclaredMethod("updateMainLightRadialAngle", float.class,
				float.class);
		method.setAccessible(true);
		method.invoke(processor, dx, dy);
		return events[0];
	}

	private interface Call {
		Object run();
	}

	private static String outcome(Call call) {
		try {
			Object result = call.run();
			return result instanceof Light light ? describe(light) : "returned";
		} catch (RuntimeException e) {
			return e.getClass().getSimpleName();
		}
	}

	private static String describe(Light light) {
		return "type " + light.getType().getShaderValue() + " direction " + hex(light.getDirection()) + " position "
				+ hex(light.getPosition()) + " color " + hex(light.getColor());
	}

	/** The direction of a dragged light, through sin and cos ('^'). */
	private static String rotated(Light light) {
		Vector3f d = light.getDirection();
		return "type " + light.getType().getShaderValue() + " direction ^" + hex(d.x) + " ^" + hex(d.y) + " ^"
				+ hex(d.z);
	}

	private static String decimals(Vector3f v) {
		return " # " + v.x + " " + v.y + " " + v.z;
	}

	private static String hex(Vector3f v) {
		return hex(v.x) + " " + hex(v.y) + " " + hex(v.z);
	}

	private static String hex(float[] values) {
		StringBuilder text = new StringBuilder();
		for (int i = 0; i < values.length; i++) {
			if (i > 0) {
				text.append(' ');
			}
			text.append(hex(values[i]));
		}
		return text.toString();
	}

	private static String hex(float value) {
		return String.format("%08x", Float.floatToIntBits(value));
	}
}
