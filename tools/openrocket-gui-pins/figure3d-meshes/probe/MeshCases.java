package probe;

import info.openrocket.core.motor.Motor;
import info.openrocket.core.motor.MotorConfiguration;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.FlightConfigurationId;
import info.openrocket.core.rocketcomponent.MotorMount;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.util.Coordinate;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.core.util.TestRockets;
import info.openrocket.swing.gui.figure3d.geometry.Mesh;
import info.openrocket.swing.gui.figure3d.geometry.basic.AxesGenerator;
import info.openrocket.swing.gui.figure3d.geometry.basic.SphereGenerator;
import info.openrocket.swing.gui.figure3d.geometry.components.CGCaretGenerator;
import info.openrocket.swing.gui.figure3d.geometry.components.CPCaretGenerator;
import info.openrocket.swing.gui.figure3d.geometry.components.CameraPointOfInterestGenerator;
import info.openrocket.swing.gui.figure3d.scene.properties.GraphicsQualitySettings.RenderQuality;

import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * The cases of figure3d-meshes/cases.txt (see its head for the format): read, and each case's design built with
 * OpenRocket's classes from its component lines, or a primitive's mesh made.
 */
final class MeshCases {

	private MeshCases() {
	}

	/**
	 * A component line: its stage (0 the case's first), its depth below the stage (1 for a child of the stage), class,
	 * setters, and whether it is recorded (marked * or +) and dumped (marked *).
	 */
	record ComponentLine(int stage, int depth, String className, List<String[]> properties, boolean recorded,
			boolean dumped) {
	}

	/**
	 * A case: a design ("case": its stages' activity in the case's configuration, the first stage's first, and its
	 * component lines) or a primitive's mesh ("primitive").
	 */
	record Case(String kind, String name, String quality, List<Boolean> stages, List<ComponentLine> components,
			String generator, List<String> arguments) {
	}

	static List<Case> read(Path file) throws Exception {
		List<Case> cases = new ArrayList<>();
		List<ComponentLine> components = null;
		List<Boolean> stages = null;
		for (String raw : Files.readAllLines(file, StandardCharsets.UTF_8)) {
			if (raw.isBlank() || raw.startsWith("#")) {
				continue;
			}
			if (raw.startsWith("case ")) {
				String[] fields = raw.trim().split(" +");
				if (fields.length != 3) {
					throw new IllegalArgumentException("not a case: " + raw);
				}
				components = new ArrayList<>();
				stages = new ArrayList<>(List.of(true));
				cases.add(new Case("case", fields[1], quality(fields[2]), stages, components, null, List.of()));
			} else if (raw.startsWith("primitive ")) {
				String[] fields = raw.trim().split(" +");
				if (fields.length < 4) {
					throw new IllegalArgumentException("not a primitive: " + raw);
				}
				components = null;
				stages = null;
				String quality = fields[2].equals("-") ? null : quality(fields[2]);
				cases.add(new Case("primitive", fields[1], quality, List.of(), List.of(), fields[3],
						List.of(fields).subList(4, fields.length)));
			} else if (raw.startsWith("stage")) {
				String[] fields = raw.trim().split(" +");
				if (stages == null || !fields[0].equals("stage") || fields.length > 2
						|| (fields.length == 2 && !fields[1].equals("inactive"))) {
					throw new IllegalArgumentException("not a stage of a case: " + raw);
				}
				stages.add(fields.length == 1);
			} else {
				if (components == null) {
					throw new IllegalArgumentException("a component line outside a case: " + raw);
				}
				int indent = raw.length() - raw.stripLeading().length();
				if (indent % 2 != 0 || indent == 0) {
					throw new IllegalArgumentException("an indentation of " + indent + ": " + raw);
				}
				String[] fields = raw.trim().split(" +");
				List<String[]> properties = new ArrayList<>();
				boolean recorded = false;
				boolean dumped = false;
				for (int i = 1; i < fields.length; i++) {
					if (fields[i].equals("*") || fields[i].equals("+")) {
						if (recorded || i != fields.length - 1) {
							throw new IllegalArgumentException("a mark that is not the last field: " + raw);
						}
						recorded = true;
						dumped = fields[i].equals("*");
						continue;
					}
					int equals = fields[i].indexOf('=');
					if (equals <= 0) {
						throw new IllegalArgumentException("not a property: " + fields[i]);
					}
					properties.add(new String[] {fields[i].substring(0, equals), fields[i].substring(equals + 1)});
				}
				int depth = indent / 2;
				int stage = stages.size() - 1;
				ComponentLine last = components.isEmpty() ? null : components.get(components.size() - 1);
				int previous = last == null || last.stage() != stage ? 0 : last.depth();
				if (depth > previous + 1) {
					throw new IllegalArgumentException("a component below nothing: " + raw);
				}
				components.add(new ComponentLine(stage, depth, fields[0], properties, recorded, dumped));
			}
		}
		return cases;
	}

	private static String quality(String text) {
		return RenderQuality.valueOf(text).name();
	}

	/** The JSON of a case's inputs, as cases.json records them. */
	static Map<String, Object> inputs(Case c) {
		Map<String, Object> inputs = CanonicalJson.object();
		inputs.put("kind", c.kind());
		inputs.put("quality", c.quality());
		if (c.kind().equals("case")) {
			List<Object> stages = new ArrayList<>();
			for (boolean active : c.stages()) {
				Map<String, Object> stage = CanonicalJson.object();
				stage.put("active", active);
				stages.add(stage);
			}
			inputs.put("stages", stages);
			List<Object> lines = new ArrayList<>();
			for (ComponentLine line : c.components()) {
				Map<String, Object> component = CanonicalJson.object();
				component.put("stage", line.stage());
				component.put("depth", line.depth());
				component.put("class", line.className());
				component.put("recorded", line.recorded());
				component.put("dumped", line.dumped());
				List<Object> properties = new ArrayList<>();
				for (String[] property : line.properties()) {
					properties.add(List.of(property[0], property[1]));
				}
				component.put("properties", properties);
				lines.add(component);
			}
			inputs.put("components", lines);
		} else {
			inputs.put("generator", c.generator());
			List<Object> arguments = new ArrayList<>();
			for (String argument : c.arguments()) {
				arguments.add(CanonicalJson.f32(Float.parseFloat(argument)));
			}
			inputs.put("arguments", arguments);
		}
		return inputs;
	}

	/** A case's design, and its recorded and dumped components in the order of their lines. */
	record Built(Rocket rocket, List<RocketComponent> recorded, List<RocketComponent> dumped) {
	}

	static Built build(Case c) throws Exception {
		Rocket rocket = new Rocket();
		List<AxialStage> stages = new ArrayList<>();
		for (int i = 0; i < c.stages().size(); i++) {
			AxialStage stage = new AxialStage();
			rocket.addChild(stage);
			stages.add(stage);
		}
		FlightConfigurationId fcid = rocket.createFlightConfiguration(new FlightConfigurationId())
				.getFlightConfigurationID();
		rocket.setSelectedConfiguration(fcid);
		List<RocketComponent> parents = new ArrayList<>();
		List<RocketComponent> recorded = new ArrayList<>();
		List<RocketComponent> dumped = new ArrayList<>();
		int stageOfParents = -1;
		for (ComponentLine line : c.components()) {
			RocketComponent component = (RocketComponent) Class
					.forName("info.openrocket.core.rocketcomponent." + line.className()).getConstructor().newInstance();
			if (line.stage() != stageOfParents) {
				parents.clear();
				parents.add(stages.get(line.stage()));
				stageOfParents = line.stage();
			}
			while (parents.size() > line.depth()) {
				parents.remove(parents.size() - 1);
			}
			parents.get(parents.size() - 1).addChild(component);
			parents.add(component);
			for (String[] property : line.properties()) {
				set(component, property[0], property[1], fcid);
			}
			if (line.recorded()) {
				recorded.add(component);
			}
			if (line.dumped()) {
				dumped.add(component);
			}
		}
		rocket.enableEvents();
		rocket.getSelectedConfiguration().update();
		for (int i = 0; i < stages.size(); i++) {
			if (!c.stages().get(i)) {
				// The stage (and its sub-stages) inactive in the case's configuration, as the flight configuration
				// table's stage toggles make it.
				rocket.getSelectedConfiguration()._setStageActive(stages.get(i).getStageNumber(), false);
			}
		}
		rocket.getSelectedConfiguration().update();
		if (recorded.isEmpty()) {
			throw new IllegalArgumentException("case " + c.name() + " records no component");
		}
		return new Built(rocket, recorded, dumped);
	}

	private static void set(RocketComponent component, String property, String value, FlightConfigurationId fcid)
			throws Exception {
		if (property.equals("motor")) {
			Method generator = TestRockets.class.getDeclaredMethod("generateMotor_" + value);
			generator.setAccessible(true);
			MotorMount mount = (MotorMount) component;
			MotorConfiguration configuration = new MotorConfiguration(mount, fcid);
			configuration.setMotor((Motor) generator.invoke(null));
			mount.setMotorConfig(configuration, fcid);
			return;
		}
		Object target = component;
		String name = property;
		int dot;
		while ((dot = name.indexOf('.')) >= 0) {
			Method getter = target.getClass().getMethod("get" + capitalized(name.substring(0, dot)));
			target = getter.invoke(target);
			name = name.substring(dot + 1);
		}
		Method setter = setter(target.getClass(), "set" + capitalized(name), value);
		setter.invoke(target, argument(setter.getParameterTypes()[0], value));
	}

	/** The public one-argument setter @p name of @p type that takes @p value (a point list: CoordinateIF[]). */
	private static Method setter(Class<?> type, String name, String value) {
		Method found = null;
		for (Method method : type.getMethods()) {
			if (!method.getName().equals(name) || method.getParameterCount() != 1
					|| Modifier.isStatic(method.getModifiers())) {
				continue;
			}
			Class<?> parameter = method.getParameterTypes()[0];
			boolean points = value.contains(":");
			if (points != parameter.isArray()) {
				continue;
			}
			if (parameter != double.class && parameter != int.class && parameter != boolean.class
					&& !parameter.isEnum() && parameter != CoordinateIF[].class) {
				continue;
			}
			if (found != null) {
				throw new IllegalStateException("two setters " + name + " of " + type.getSimpleName());
			}
			found = method;
		}
		if (found == null) {
			throw new IllegalStateException("no setter " + name + " of " + type.getSimpleName() + " for " + value);
		}
		return found;
	}

	@SuppressWarnings({"unchecked", "rawtypes"})
	private static Object argument(Class<?> type, String value) {
		if (type == double.class) {
			return Double.parseDouble(value);
		}
		if (type == int.class) {
			return Integer.parseInt(value);
		}
		if (type == boolean.class) {
			if (!value.equals("true") && !value.equals("false")) {
				throw new IllegalArgumentException("not a boolean: " + value);
			}
			return Boolean.parseBoolean(value);
		}
		if (type.isEnum()) {
			return Enum.valueOf((Class<? extends Enum>) type, value);
		}
		String[] pairs = value.split(",");
		CoordinateIF[] points = new CoordinateIF[pairs.length];
		for (int i = 0; i < pairs.length; i++) {
			String[] xy = pairs[i].split(":");
			points[i] = new Coordinate(Double.parseDouble(xy[0]), Double.parseDouble(xy[1]));
		}
		return points;
	}

	private static String capitalized(String name) {
		return name.substring(0, 1).toUpperCase(Locale.ROOT) + name.substring(1);
	}

	/** A primitive's mesh. */
	static Mesh primitive(Case c) {
		List<String> a = c.arguments();
		return switch (c.generator()) {
			case "CGCaretGenerator.create" -> CGCaretGenerator.create(RenderQuality.valueOf(c.quality()));
			case "CPCaretGenerator.create" -> CPCaretGenerator.create(RenderQuality.valueOf(c.quality()));
			case "CameraPointOfInterestGenerator.create" -> CameraPointOfInterestGenerator.create();
			case "AxesGenerator.createArrowMesh" -> AxesGenerator.createArrowMesh(Float.parseFloat(a.get(0)),
					Float.parseFloat(a.get(1)), Float.parseFloat(a.get(2)), Float.parseFloat(a.get(3)));
			case "SphereGenerator.create" -> SphereGenerator.create(Float.parseFloat(a.get(0)),
					Integer.parseInt(a.get(1)), Integer.parseInt(a.get(2)));
			default -> throw new IllegalArgumentException("unknown generator " + c.generator());
		};
	}
}
