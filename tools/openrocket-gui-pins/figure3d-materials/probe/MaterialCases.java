package probe;

import info.openrocket.core.appearance.Appearance;
import info.openrocket.core.appearance.Decal;
import info.openrocket.core.rocketcomponent.InsideColorComponent;
import info.openrocket.core.rocketcomponent.InsideColorComponentHandler;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.ORColor;
import info.openrocket.swing.gui.figure3d.scene.properties.DisplaySettings.RenderMode;
import info.openrocket.swing.gui.figure3d.scene.properties.GraphicsQualitySettings.RenderQuality;
import info.openrocket.swing.gui.util.SwingPreferences;
import probe.fixedmaterials.DefaultMaterialBinder;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;

/**
 * The cases of figure3d-materials/cases.txt (see its head for the format): read, their inputs as JSON, and run on a
 * loaded design.
 */
final class MaterialCases {

	private MaterialCases() {
	}

	/** A step: its operation and arguments, as cases.txt has them. */
	record Step(String op, List<String> arguments) {
	}

	/** A case: its name, design (designs.py's name), what it shows, and its steps. */
	record Case(String name, String design, String about, List<Step> steps) {
	}

	static List<Case> read(Path file) throws Exception {
		List<Case> cases = new ArrayList<>();
		String name = null;
		String design = null;
		StringBuilder about = null;
		List<Step> steps = null;
		for (String raw : Files.readAllLines(file, StandardCharsets.UTF_8)) {
			if (raw.isBlank() || raw.startsWith("#")) {
				continue;
			}
			String[] fields = raw.trim().split(" +");
			if (raw.startsWith("case ")) {
				if (name != null) {
					cases.add(new Case(name, design, about.toString(), steps));
				}
				if (fields.length != 3) {
					throw new IllegalArgumentException("not a case: " + raw);
				}
				name = fields[1];
				design = fields[2];
				about = new StringBuilder();
				steps = new ArrayList<>();
			} else if (name == null || !raw.startsWith("  ")) {
				throw new IllegalArgumentException("a line outside a case: " + raw);
			} else if (fields[0].equals("about")) {
				if (about.length() > 0) {
					about.append(' ');
				}
				about.append(raw.trim().substring("about ".length()));
			} else {
				Step step = new Step(fields[0], List.of(fields).subList(1, fields.length));
				check(step);
				steps.add(step);
			}
		}
		if (name != null) {
			cases.add(new Case(name, design, about.toString(), steps));
		}
		return cases;
	}

	static void check(Step step) {
		int arguments = switch (step.op()) {
			case "record", "setColor", "setDefaultColor", "setPaint", "setOpacityAffectsTexture",
				 "setDecalEdgeMode", "setSeparateInside", "setInsidePaint", "setVisible" ->
					step.op().equals("record") ? 3 : 2;
			default -> throw new IllegalArgumentException("an unknown step " + step.op());
		};
		if (step.arguments().size() != arguments) {
			throw new IllegalArgumentException(step.op() + " takes " + arguments + " arguments: " + step.arguments());
		}
	}

	/** A case's inputs: {"design", "about", "steps"}, each step {"op", and its arguments by name}. */
	static Map<String, Object> inputs(Case c) {
		Map<String, Object> json = CanonicalJson.object();
		json.put("design", c.design());
		json.put("about", c.about());
		List<Object> steps = new ArrayList<>();
		for (Step step : c.steps()) {
			Map<String, Object> item = CanonicalJson.object();
			item.put("op", step.op());
			List<String> a = step.arguments();
			switch (step.op()) {
				case "record" -> {
					item.put("label", a.get(0));
					item.put("quality", RenderQuality.valueOf(a.get(1)).name());
					List<Object> modes = new ArrayList<>();
					for (String mode : a.get(2).split(",")) {
						modes.add(RenderMode.valueOf(mode).name());
					}
					item.put("modes", modes);
				}
				case "setColor", "setPaint", "setInsidePaint" -> {
					item.put("tree", CanonicalJson.integer(Integer.parseInt(a.get(0))));
					item.put("color", a.get(1).equals("-") ? null : MaterialPinsProbe.colorJson(color(a.get(1))));
				}
				case "setDefaultColor" -> {
					item.put("class", a.get(0));
					item.put("color", MaterialPinsProbe.colorJson(color(a.get(1))));
				}
				case "setOpacityAffectsTexture", "setSeparateInside", "setVisible" -> {
					item.put("tree", CanonicalJson.integer(Integer.parseInt(a.get(0))));
					item.put("value", flag(a.get(1)));
				}
				case "setDecalEdgeMode" -> {
					item.put("tree", CanonicalJson.integer(Integer.parseInt(a.get(0))));
					item.put("edgeMode", Decal.EdgeMode.valueOf(a.get(1)).name());
				}
				default -> throw new IllegalArgumentException(step.op());
			}
			steps.add(item);
		}
		json.put("steps", steps);
		return json;
	}

	static boolean flag(String text) {
		if (!text.equals("true") && !text.equals("false")) {
			throw new IllegalArgumentException("not a flag: " + text);
		}
		return Boolean.parseBoolean(text);
	}

	static InsideColorComponentHandler insideOf(RocketComponent component) {
		if (!(component instanceof InsideColorComponent inside)) {
			throw new IllegalArgumentException(component.getName() + " has no inside appearance");
		}
		return inside.getInsideColorComponentHandler();
	}

	static ORColor color(String text) {
		String[] parts = text.split(",");
		if (parts.length != 4) {
			throw new IllegalArgumentException("not r,g,b,a: " + text);
		}
		return new ORColor(Integer.parseInt(parts[0]), Integer.parseInt(parts[1]), Integer.parseInt(parts[2]),
				Integer.parseInt(parts[3]));
	}

	static RocketComponent component(Rocket rocket, String tree) {
		int index = Integer.parseInt(tree);
		int i = 0;
		for (RocketComponent component : rocket) {
			if (i++ == index) {
				return component;
			}
		}
		throw new IllegalArgumentException("no component " + tree);
	}

	static Appearance appearanceOf(RocketComponent component) {
		Appearance appearance = component.getAppearance();
		if (appearance == null) {
			throw new IllegalArgumentException(component.getName() + " has no appearance of its own");
		}
		return appearance;
	}

	/** Runs @p c's steps on @p rocket, the binder @p binder kept for all; the records, in order. */
	static List<Object> run(Case c, Rocket rocket, DefaultMaterialBinder binder) {
		SwingPreferences preferences = (SwingPreferences) Application.getPreferences();
		List<Object> records = new ArrayList<>();
		for (Step step : c.steps()) {
			List<String> a = step.arguments();
			switch (step.op()) {
				case "record" -> {
					List<RenderMode> modes = new ArrayList<>();
					for (String mode : a.get(2).split(",")) {
						modes.add(RenderMode.valueOf(mode));
					}
					Map<String, Object> record = CanonicalJson.object();
					record.put("label", a.get(0));
					record.put("objects", MaterialPinsProbe.objectsJson(MaterialPinsProbe.collect(rocket, false), modes,
							RenderQuality.valueOf(a.get(1)), binder));
					records.add(record);
				}
				case "setColor" -> component(rocket, a.get(0)).setColor(a.get(1).equals("-") ? null : color(a.get(1)));
				case "setDefaultColor" -> {
					@SuppressWarnings("unchecked")
					Class<? extends RocketComponent> type = classNamed(a.get(0));
					if (preferences.getString("componentColors", a.get(0), null) != null) {
						throw new IllegalStateException("a stored default colour of " + a.get(0) + " before the case");
					}
					preferences.setDefaultColor(type, color(a.get(1)));
				}
				case "setPaint" -> {
					RocketComponent component = component(rocket, a.get(0));
					Appearance appearance = appearanceOf(component);
					component.setAppearance(new Appearance(color(a.get(1)), appearance.getShine(),
							appearance.getTexture(), appearance.isOpacityAffectsTexture()));
				}
				case "setOpacityAffectsTexture" -> {
					RocketComponent component = component(rocket, a.get(0));
					Appearance appearance = appearanceOf(component);
					component.setAppearance(new Appearance(appearance.getPaint(), appearance.getShine(),
							appearance.getTexture(), flag(a.get(1))));
				}
				case "setSeparateInside" -> insideOf(component(rocket, a.get(0)))
						.setSeparateInsideOutside(flag(a.get(1)));
				case "setInsidePaint" -> insideOf(component(rocket, a.get(0)))
						.setInsideAppearance(a.get(1).equals("-") ? null : new Appearance(color(a.get(1)), 0.0));
				case "setVisible" -> component(rocket, a.get(0)).setVisible(flag(a.get(1)));
				case "setDecalEdgeMode" -> {
					RocketComponent component = component(rocket, a.get(0));
					Appearance appearance = appearanceOf(component);
					Decal decal = appearance.getTexture();
					if (decal == null) {
						throw new IllegalArgumentException(component.getName() + " has no decal");
					}
					component.setAppearance(new Appearance(appearance.getPaint(), appearance.getShine(),
							new Decal(decal.getOffset(), decal.getCenter(), decal.getScale(), decal.getRotation(),
									decal.getImage(), Decal.EdgeMode.valueOf(a.get(1))),
							appearance.isOpacityAffectsTexture()));
				}
				default -> throw new IllegalArgumentException(step.op());
			}
		}
		return records;
	}

	@SuppressWarnings("unchecked")
	static Class<? extends RocketComponent> classNamed(String name) {
		try {
			return (Class<? extends RocketComponent>) Class.forName("info.openrocket.core.rocketcomponent." + name);
		} catch (ClassNotFoundException e) {
			throw new IllegalArgumentException("no component class " + name, e);
		}
	}

	/** Removes the default colours @p c stored (the preferences had none before it: checked). */
	static void restorePreferences(Case c) {
		SwingPreferences preferences = (SwingPreferences) Application.getPreferences();
		for (Step step : c.steps()) {
			if (step.op().equals("setDefaultColor")) {
				preferences.putString("componentColors", step.arguments().get(0), null);
			}
		}
	}
}
