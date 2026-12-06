package probe;

import info.openrocket.core.appearance.Appearance;
import info.openrocket.core.appearance.Decal;
import info.openrocket.core.appearance.DecalImage;
import info.openrocket.core.appearance.defaults.DefaultAppearance;
import info.openrocket.core.appearance.defaults.ResourceDecalImage;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.Manufacturer;
import info.openrocket.core.motor.Motor;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.MotorMount;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.Coordinate;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.core.util.ORColor;
import info.openrocket.swing.gui.figure3d.geometry.IntList;
import info.openrocket.swing.gui.figure3d.geometry.Mesh;
import info.openrocket.swing.gui.figure3d.geometry.RocketMeshBuilder;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot.ComponentInstance;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot.MotorInstance;
import info.openrocket.swing.gui.figure3d.materials.Appearance3D;
import info.openrocket.swing.gui.figure3d.materials.AppearanceFactory;
import info.openrocket.swing.gui.figure3d.materials.AppearanceFactory.ComponentAppearanceRole;
import info.openrocket.swing.gui.figure3d.materials.MaterialsAccess;
import info.openrocket.swing.gui.figure3d.materials.Texture;
import info.openrocket.swing.gui.figure3d.rendering.Renderable;
import info.openrocket.swing.gui.figure3d.scene.graph.SceneObject;
import info.openrocket.swing.gui.figure3d.scene.properties.DisplaySettings.RenderMode;
import info.openrocket.swing.gui.figure3d.scene.properties.GraphicsQualitySettings.RenderQuality;
import info.openrocket.swing.gui.figure3d.scene.properties.RenderingConfiguration;
import info.openrocket.swing.gui.figure3d.utils.ColorUtils;
import info.openrocket.swing.gui.util.SwingPreferences;
import org.joml.Matrix4f;
import org.joml.Vector3f;
import probe.fixedmaterials.DefaultMaterialBinder;

import java.io.File;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.IdentityHashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;
import java.util.TreeSet;

/**
 * OpenRocket's 3D materials (swing gui/figure3d: AppearanceFactory's Appearance3D of each object of the scene, the
 * values DefaultMaterialBinder binds for it in each display mode, TransparencyPolicy's classification and
 * GeometryPass's draws), for QtRocket's gui-pins family figure3d-materials (Milestone 6, run 1, part N2; README.md,
 * "figure3d-materials"): from the M6 rendering scout's Material3DProbe, made deterministic JSON, with QtRocket's fixes
 * of OpenRocket's bugs 115-117.
 * <p>
 * Nothing here needs GL, and the probe runs headless: AppearanceFactory's default decal texture cache gets a loader
 * that reads a decal image's bytes and makes a Texture without GL (MaterialsAccess), and the binder is a copy whose
 * GL calls record what they set (figure3d-materials/fixes.py, package probe.fixedmaterials). Each design is bound
 * with every fix off ("java": OpenRocket's values; the copy of TransparencyPolicy is checked against OpenRocket's on
 * every object), every fix on ("qtrocket": what QtRocket binds) and each fix alone (printed only where it differs
 * from Java's: which values that fix changes).
 * <p>
 * The scene's objects are those of RocketMeshBuilder.buildSnapshot() at HIGH: a component's parts (PRIMARY, then a
 * SECONDARY one where the component's inside appearance is separate and the mesh has inside triangles) and a mount's
 * motor, each one material for all its instances, as RocketMeshBuilder.prepareSnapshotObjects() makes them. The
 * designs come from a list in designs.py's format (tools/openrocket-gui-pins/open-designs), each loaded in
 * shared/probe/DesignInjectors.java's environment, its UUIDs seeded from its name, and settled as figure3d-meshes
 * settles it. Then the cases of cases.txt (MaterialCases). Output, one line each, its fields separated by tabs:
 * <ul>
 * <li>A json (the class defaults, the motors' defaults and the constants)</li>
 * <li>D name kind file (a design)</li>
 * <li>Q name variant json (its objects: {"configuration", "objects"})</li>
 * <li>C name json (a case's inputs: MaterialCases.inputs())</li>
 * <li>K name variant json (a case's records: {"records"})</li>
 * <li>S json (statistics: the decals' edge modes, the images that do not load)</li>
 * </ul>
 * usage: MaterialPinsProbe DESIGNS COMPONENTS CASES FIXES (FIXES: fixes.txt of fixes.py, the fixes' ids)
 */
public class MaterialPinsProbe {

	static List<String> fixIds;

	/** The display modes in OpenRocket's order (the design view's 3D Finished, 3D Unfinished, 3D Figure). */
	static final List<RenderMode> MODES = List.of(RenderMode.FINISHED, RenderMode.UNFINISHED, RenderMode.XRAY);

	/** The component classes whose defaults index.json holds: every class the 3D view draws. */
	static final List<String> CLASSES = List.of("NoseCone", "Transition", "BodyTube", "InnerTube", "TubeCoupler",
			"EngineBlock", "CenteringRing", "Bulkhead", "LaunchLug", "RailButton", "TrapezoidFinSet",
			"EllipticalFinSet", "FreeformFinSet", "TubeFinSet", "Parachute", "Streamer", "ShockCord", "MassComponent");

	/** The manufacturers whose motor defaults index.json holds: DefaultAppearance's three and one other. */
	static final List<String> MANUFACTURERS = List.of("Estes", "AeroTech", "Klima", "Cesaroni Technology Inc.");

	// ------------------------------------------------------------------------ the textures without GL

	/** The fake textures by id: the decal image each was made of. */
	static final Map<Integer, DecalImage> TEXTURES = new TreeMap<>();
	/** The decal edge mode of every Appearance3D the probe made (the binder's wrap of QtRocket's fix 115). */
	static final Map<Appearance3D, Decal.EdgeMode> EDGE_MODES = new IdentityHashMap<>();
	/** The images whose bytes could not be read: "<design>: <name>", sorted. */
	static final Set<String> missingImages = new TreeSet<>();
	/** How many decals of each edge mode the designs' own appearances hold. */
	static final Map<String, Integer> edgeModes = new TreeMap<>();
	static String currentDesign = "";

	static Texture loadTexture(DecalImage image) {
		try (InputStream stream = image.getBytes()) {
			if (stream == null || stream.readAllBytes().length == 0) {
				missingImages.add(currentDesign + ": " + image.getName());
				return null;
			}
		} catch (Exception e) {
			missingImages.add(currentDesign + ": " + image.getName() + " (" + e.getClass().getSimpleName() + ")");
			return null;
		}
		try {
			int id = TEXTURES.size() + 1;
			TEXTURES.put(id, image);
			return MaterialsAccess.fakeTexture(id);
		} catch (ReflectiveOperationException e) {
			throw new IllegalStateException(e);
		}
	}

	/** Records the edge mode of @p appearance's decal (when it has an image) for @p made. */
	static Appearance3D registered(Appearance3D made, Appearance appearance) {
		Decal decal = appearance.getTexture();
		if (decal != null && decal.getImage() != null) {
			EDGE_MODES.put(made, decal.getEdgeMode());
		}
		return made;
	}

	/** The binder copy's unfinished-mode class default (fixes.py's instrument): AppearanceFactory's, registered. */
	public static Appearance3D defaultAppearance(RocketComponent component) {
		return registered(AppearanceFactory.createDefaultFrom(component),
				DefaultAppearance.getDefaultAppearance(component));
	}

	/** The decal edge mode of @p appearance (QtRocket's fix of bug 115 binds its wrap). */
	public static Decal.EdgeMode edgeModeOf(Appearance3D appearance) {
		Decal.EdgeMode mode = EDGE_MODES.get(appearance);
		if (mode == null) {
			throw new IllegalStateException("a textured material of no known edge mode");
		}
		return mode;
	}

	// ------------------------------------------------------------------------ main

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			DesignInjectors.bootstrap(new File(args[1]), "figure3d-materials");
			fixIds = Files.readAllLines(Path.of(args[3]), StandardCharsets.UTF_8);
			MaterialsAccess.installTextureLoader(MaterialPinsProbe::loadTexture);
			Map<String, String[]> designs = new LinkedHashMap<>();
			for (String design : Files.readAllLines(Path.of(args[0]), StandardCharsets.UTF_8)) {
				String[] fields = design.split("\t");
				if (fields.length != 3) {
					throw new IllegalStateException("not a design: " + design);
				}
				designs.put(fields[0], fields);
			}
			currentDesign = "(defaults)";
			line("A", CanonicalJson.write(defaults()));
			for (String[] fields : designs.values()) {
				design(fields[0], fields[1], new File(fields[2]));
			}
			for (MaterialCases.Case c : MaterialCases.read(Path.of(args[2]))) {
				String[] fields = designs.get(c.design());
				if (fields == null) {
					throw new IllegalStateException("case " + c.name() + ": no design " + c.design());
				}
				materialCase(c, fields[1], new File(fields[2]));
			}
			Map<String, Object> stats = CanonicalJson.object();
			Map<String, Object> modes = CanonicalJson.object();
			for (Map.Entry<String, Integer> entry : edgeModes.entrySet()) {
				modes.put(entry.getKey(), CanonicalJson.integer(entry.getValue()));
			}
			stats.put("edgeModes", modes);
			stats.put("missingImages", new ArrayList<Object>(missingImages));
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

	// ------------------------------------------------------------------------ the defaults

	static Map<String, Object> defaults() throws Exception {
		Map<String, Object> json = CanonicalJson.object();
		SwingPreferences preferences = (SwingPreferences) Application.getPreferences();
		List<Object> classes = new ArrayList<>();
		for (String name : CLASSES) {
			@SuppressWarnings("unchecked")
			Class<? extends RocketComponent> type = (Class<? extends RocketComponent>) Class.forName(
					"info.openrocket.core.rocketcomponent." + name);
			RocketComponent component = type.getDeclaredConstructor().newInstance();
			Map<String, Object> item = CanonicalJson.object();
			item.put("class", name);
			boolean fromTop = !(component instanceof FinSet);
			item.put("unfinished", material(defaultAppearance(component), fromTop));
			AppearanceFactory.ComponentAppearanceSnapshot snapshot =
					AppearanceFactory.captureComponentAppearance(component);
			item.put("finished", material(registered(AppearanceFactory.createFrom(snapshot), snapshot.appearance()),
					snapshot.scaleTextureFromTop()));
			ORColor color = preferences.getDefaultColor(type);
			item.put("figureColor", colorJson(color));
			item.put("figureLinear", vector(ColorUtils.srgbToLinear(new Vector3f(color.getRed() / 255.0f,
					color.getGreen() / 255.0f, color.getBlue() / 255.0f))));
			item.put("figureTransparent", info.openrocket.swing.gui.figure3d.rendering.TransparencyPolicy
					.isFigureTransparentComponent(component));
			item.put("bodyShell", info.openrocket.swing.gui.figure3d.rendering.TransparencyPolicy
					.isTransparentBodyComponent(component));
			classes.add(item);
		}
		json.put("classDefaults", classes);
		List<Object> motors = new ArrayList<>();
		for (String manufacturer : MANUFACTURERS) {
			Motor motor = new ThrustCurveMotor.Builder()
					.setManufacturer(Manufacturer.getManufacturer(manufacturer))
					.setDesignation("X1")
					.setDescription("")
					.setMotorType(Motor.Type.SINGLE)
					.setStandardDelays(new double[] {0})
					.setDiameter(0.018)
					.setLength(0.07)
					.setTimePoints(new double[] {0, 1})
					.setThrustPoints(new double[] {1, 0})
					.setCGPoints(new CoordinateIF[] {new Coordinate(0.035, 0, 0, 0.02), new Coordinate(0.035, 0, 0,
							0.01)})
					.setDigest("figure3d-materials " + manufacturer)
					.build();
			Map<String, Object> item = CanonicalJson.object();
			item.put("manufacturer", ((ThrustCurveMotor) motor).getManufacturer().getSimpleName());
			item.put("material", material(motorAppearance(motor), true));
			motors.add(item);
		}
		json.put("motorDefaults", motors);
		// The values every object's binding shares (the probe checks the binder's against them).
		RenderingConfiguration unfinished = new RenderingConfiguration();
		unfinished.getDisplay().setMode(RenderMode.UNFINISHED);
		Map<String, Object> constants = CanonicalJson.object();
		constants.put("quality", unfinished.getQuality().getQuality().name());
		constants.put("backfaceCulling", unfinished.getQuality().isBackfaceCullingEnabled());
		constants.put("renderInternalSurfaces", unfinished.getDisplay().isRenderInternalSurfaces());
		constants.put("xrayOpacity", CanonicalJson.f32(unfinished.getQuality().getXrayOpacity()));
		constants.put("unfinishedBodyTubeOpacity", CanonicalJson.f32(info.openrocket.swing.gui.figure3d.rendering
				.TransparencyPolicy.getEffectiveOpacity(new BodyTube(), new Appearance3D(), unfinished)));
		constants.put("minFilter", MaterialFixes.glName(MaterialFixes.GL_LINEAR_MIPMAP_LINEAR));
		constants.put("magFilter", MaterialFixes.glName(MaterialFixes.GL_NEAREST));
		json.put("constants", constants);
		return json;
	}

	static Appearance3D motorAppearance(Motor motor) {
		return registered(AppearanceFactory.createFrom(motor), DefaultAppearance.getDefaultAppearance(motor));
	}

	// ------------------------------------------------------------------------ the designs

	static void design(String name, String kind, File file) throws Exception {
		currentDesign = name;
		Rocket rocket = load(name, kind, file);
		line("D", name, kind, file.getPath());
		List<SceneMaterial> objects = collect(rocket, true);
		for (Map.Entry<String, String> variant : variants(() -> {
			Map<String, Object> json = CanonicalJson.object();
			json.put("configuration", rocket.getSelectedConfiguration().getId().toString());
			json.put("objects", objectsJson(objects, MODES, RenderQuality.HIGH, new DefaultMaterialBinder()));
			return json;
		}).entrySet()) {
			line("Q", name, variant.getKey(), variant.getValue());
		}
	}

	static Rocket load(String name, String kind, File file) throws Exception {
		Application.setInjector(DesignInjectors.forKind(kind));
		DeterministicUuids.reseed(name);
		OpenRocketDocument document = new GeneralRocketLoader(file).load();
		Rocket rocket = document.getRocket();
		settle(rocket);
		return rocket;
	}

	interface Binding {
		Map<String, Object> json() throws Exception;
	}

	/**
	 * The JSON of every variant that is printed: "java", "qtrocket", and each fix's where it differs from Java's.
	 * Each variant starts with the binder copy's static x-ray colour cache empty.
	 */
	static Map<String, String> variants(Binding binding) throws Exception {
		Map<String, String> variants = new LinkedHashMap<>();
		MaterialFixes.set(List.of());
		DefaultMaterialBinder.clearFigureDefaultColorCache();
		String java = CanonicalJson.write(binding.json());
		variants.put("java", java);
		MaterialFixes.set(fixIds);
		DefaultMaterialBinder.clearFigureDefaultColorCache();
		variants.put("qtrocket", CanonicalJson.write(binding.json()));
		for (String id : fixIds) {
			MaterialFixes.set(List.of(id));
			DefaultMaterialBinder.clearFigureDefaultColorCache();
			String variant = CanonicalJson.write(binding.json());
			if (!variant.equals(java)) {
				variants.put(id, variant);
			}
		}
		MaterialFixes.set(List.of());
		return variants;
	}

	/** One material of the scene: a component's part (its role), or a mount's motor. */
	record SceneMaterial(int tree, RocketComponent component, String role, int instances, Motor motor,
			SceneObject object, boolean scaleFromTop) {
	}

	static final Renderable NO_RENDERABLE = new Renderable() {
		@Override
		public void render() {
		}

		@Override
		public void cleanup() {
		}
	};

	/**
	 * The scene's materials, in tree order (a component's parts in the snapshot's order, then its motor), each made
	 * as RocketMeshBuilder.prepareSnapshotObjects() makes it. With @p countEdgeModes the decals' edge modes are
	 * counted (a design's first collection).
	 */
	static List<SceneMaterial> collect(Rocket rocket, boolean countEdgeModes) {
		RenderingConfiguration configuration = new RenderingConfiguration();
		configuration.getQuality().setQuality(RenderQuality.HIGH);
		RocketSceneSnapshot snapshot = RocketMeshBuilder.buildSnapshot(rocket, configuration);
		Map<RocketComponent, Map<ComponentAppearanceRole, List<ComponentInstance>>> parts = new IdentityHashMap<>();
		for (ComponentInstance instance : snapshot.getComponentInstances()) {
			parts.computeIfAbsent(instance.component(), k -> new LinkedHashMap<>())
					.computeIfAbsent(instance.appearanceRole(), k -> new ArrayList<>()).add(instance);
		}
		Map<RocketComponent, List<MotorInstance>> motors = new IdentityHashMap<>();
		for (MotorInstance motor : snapshot.getMotorInstances()) {
			motors.computeIfAbsent(motor.mountForSelectionGrouping(), k -> new ArrayList<>()).add(motor);
		}
		Mesh empty = new Mesh(new ArrayList<>(), new IntList(0));
		List<SceneMaterial> materials = new ArrayList<>();
		int tree = 0;
		int found = 0;
		for (RocketComponent component : rocket) {
			Map<ComponentAppearanceRole, List<ComponentInstance>> roles = parts.get(component);
			if (roles != null) {
				found++;
				for (Map.Entry<ComponentAppearanceRole, List<ComponentInstance>> role : roles.entrySet()) {
					List<ComponentInstance> instances = role.getValue();
					AppearanceFactory.ComponentAppearanceSnapshot appearance = instances.get(0).appearance();
					for (ComponentInstance instance : instances) {
						if (instance.appearance() != appearance) {
							throw new IllegalStateException(component.getName() + ": the instances' appearances differ");
						}
					}
					Appearance3D made = registered(AppearanceFactory.createFrom(appearance), appearance.appearance());
					if (countEdgeModes) {
						countEdgeMode(appearance.appearance());
					}
					materials.add(new SceneMaterial(tree, component, role.getKey().name(), instances.size(), null,
							SceneObject.withRenderable(component, empty, NO_RENDERABLE, new Vector3f(), made,
									role.getKey()),
							appearance.scaleTextureFromTop()));
				}
			}
			List<MotorInstance> motor = motors.get(component);
			if (motor != null) {
				if (roles == null) {
					found++;
				}
				if (!(component instanceof MotorMount mount) || !mount.isMotorMount()) {
					// QtRocket draws no motor in a mount that is not a motor mount (fix of OpenRocket bug 107, the
					// figure3d-meshes family): no design has one, so the pins hold OpenRocket's objects as they are.
					throw new IllegalStateException(component.getName() + ": a motor in a mount that is no motor mount");
				}
				Motor first = motor.get(0).motor();
				for (MotorInstance instance : motor) {
					if (instance.motor() != first) {
						throw new IllegalStateException(component.getName() + ": the motor instances differ");
					}
				}
				// RocketMeshBuilder.prepareSnapshotObjects() makes an Appearance3D per instance, all alike: one here.
				materials.add(new SceneMaterial(tree, component, "MOTOR", motor.size(), first,
						SceneObject.withIndependentAppearance(component, empty, NO_RENDERABLE, new Vector3f(),
								motorAppearance(first)),
						true));
			}
			tree++;
		}
		Map<RocketComponent, Boolean> drawn = new IdentityHashMap<>();
		for (RocketComponent component : parts.keySet()) {
			drawn.put(component, true);
		}
		for (RocketComponent mount : motors.keySet()) {
			drawn.put(mount, true);
		}
		if (found != drawn.size()) {
			throw new IllegalStateException("the snapshot draws a component outside the rocket's tree");
		}
		return materials;
	}

	static void countEdgeMode(Appearance appearance) {
		Decal decal = appearance.getTexture();
		if (decal != null && decal.getImage() != null && !(decal.getImage() instanceof ResourceDecalImage)) {
			edgeModes.merge(decal.getEdgeMode().name(), 1, Integer::sum);
		}
	}

	static List<Object> objectsJson(List<SceneMaterial> materials, List<RenderMode> modes, RenderQuality quality,
			DefaultMaterialBinder binder) {
		List<Object> objects = new ArrayList<>();
		for (SceneMaterial material : materials) {
			Map<String, Object> object = CanonicalJson.object();
			object.put("tree", CanonicalJson.integer(material.tree()));
			object.put("class", material.component().getClass().getSimpleName());
			object.put("name", material.component().getName());
			object.put("role", material.role());
			object.put("instances", CanonicalJson.integer(material.instances()));
			if (material.motor() != null) {
				ThrustCurveMotor motor = (ThrustCurveMotor) material.motor();
				Map<String, Object> motorJson = CanonicalJson.object();
				motorJson.put("manufacturer", motor.getManufacturer().getSimpleName());
				motorJson.put("designation", motor.getDesignation());
				motorJson.put("digest", motor.getDigest());
				object.put("motor", motorJson);
			}
			object.put("material", material(material.object().getAppearance(), material.scaleFromTop()));
			Map<String, Object> binds = CanonicalJson.object();
			for (RenderMode mode : modes) {
				binds.put(mode.name(), bind(binder, material.object(), mode, quality));
			}
			object.put("modes", binds);
			objects.add(object);
		}
		return objects;
	}

	// ------------------------------------------------------------------------ the values

	/** An Appearance3D: what the material model computes of an appearance. */
	static Map<String, Object> material(Appearance3D appearance, boolean scaleFromTop) {
		Map<String, Object> json = CanonicalJson.object();
		json.put("color", vector(appearance.getColor()));
		json.put("opacity", CanonicalJson.f32(appearance.getOpacity()));
		json.put("shine", CanonicalJson.f32(appearance.getShine()));
		json.put("roughness", CanonicalJson.f32(appearance.getRoughnessAmount()));
		json.put("opacityAffectsTexture", appearance.isOpacityAffectsTexture());
		json.put("style", appearance.getStyle().name());
		if (appearance.getTexture() != null) {
			if (appearance.getStyle() != Appearance3D.RenderStyle.TEXTURED) {
				throw new IllegalStateException("a texture of a SOLID material");
			}
			Map<String, Object> texture = source(appearance.getTextureSourceImage());
			texture.put("edgeMode", edgeModeOf(appearance).name());
			texture.put("scaleFromTop", scaleFromTop);
			texture.put("transform", matrix(appearance.getTextureTransform().getTransformMatrix(new Matrix4f())));
			json.put("texture", texture);
		} else {
			if (appearance.getStyle() != Appearance3D.RenderStyle.SOLID) {
				throw new IllegalStateException("a TEXTURED material without a texture");
			}
			if (appearance.getTextureSourceImage() != null) {
				// A decal whose image's bytes the loader could not read: no texture (AppearanceFactory.java:230-237).
				json.put("missingImage", appearance.getTextureSourceImage().getName());
			}
		}
		return json;
	}

	static Map<String, Object> source(DecalImage image) {
		Map<String, Object> json = CanonicalJson.object();
		json.put("source", image instanceof ResourceDecalImage ? "builtin" : "document");
		json.put("name", image.getName());
		return json;
	}

	/** What the binder's copy binds for @p object in @p mode at @p quality, and the draws of GeometryPass. */
	static Map<String, Object> bind(DefaultMaterialBinder binder, SceneObject object, RenderMode mode,
			RenderQuality quality) {
		RenderingConfiguration config = new RenderingConfiguration();
		config.getDisplay().setMode(mode);
		config.getQuality().setQuality(quality);
		BindRecorder.reset();
		binder.bind(object, null, new ProbeUniforms(), config, BindRecorder.TEXTURES);
		Map<String, Object> u = new TreeMap<>(BindRecorder.UNIFORMS);
		Map<String, Object> json = CanonicalJson.object();
		json.put("color", floats((float[]) take(u, "objectColor")));
		json.put("specular", floats((float[]) take(u, "materialSpecular")));
		int style = (Integer) take(u, "renderStyle");
		json.put("style", style == Appearance3D.RenderStyle.TEXTURED.getShaderValue() ? "TEXTURED" : "SOLID");
		json.put("shine", CanonicalJson.f32((Float) take(u, "shine")));
		json.put("roughnessScale", CanonicalJson.f32((Float) take(u, "roughnessScale")));
		json.put("roughnessStrength", CanonicalJson.f32((Float) take(u, "roughnessStrength")));
		json.put("opacityAffectsTexture", flag(take(u, "textureOpacityAffectsAlpha")));
		json.put("opacity", CanonicalJson.f32((Float) take(u, "opacity")));
		json.put("xray", flag(take(u, "xrayMode")));
		float[] transform = (float[]) take(u, "textureTransformMatrix");
		take(u, "model");
		take(u, "normalMatrix");
		if (flag(take(u, "isUnlit"))) {
			throw new IllegalStateException("an unlit rocket object");
		}
		boolean hideInner = flag(take(u, "hideInnerSurfaces"));
		if (hideInner != !config.getDisplay().isRenderInternalSurfaces()) {
			throw new IllegalStateException("hideInnerSurfaces is not the display's");
		}
		if (flag(take(u, "hasTexture"))) {
			if ((Integer) take(u, "textureSampler") != 0 || BindRecorder.textureParams == null) {
				throw new IllegalStateException("a texture not on unit 0, or without parameters");
			}
			int[] params = BindRecorder.textureParams;
			if (params[0] != params[1] || params[2] != MaterialFixes.GL_LINEAR_MIPMAP_LINEAR
					|| params[3] != MaterialFixes.GL_NEAREST) {
				throw new IllegalStateException("unexpected texture parameters");
			}
			Map<String, Object> texture = source(TEXTURES.get(BindRecorder.boundTexture));
			texture.put("wrap", MaterialFixes.glName(params[0]));
			if (BindRecorder.borderColor != null) {
				texture.put("border", floats(BindRecorder.borderColor));
			}
			texture.put("transform", floats(transform));
			json.put("texture", texture);
		} else if (BindRecorder.boundTexture != 0 || BindRecorder.borderColor != null) {
			throw new IllegalStateException("a texture bound without hasTexture");
		}
		if (!u.isEmpty()) {
			throw new IllegalStateException("uniforms the probe does not know: " + u.keySet());
		}
		json.put("draws", draws(object, config));
		return json;
	}

	static Object take(Map<String, Object> uniforms, String name) {
		if (!uniforms.containsKey(name)) {
			throw new IllegalStateException("the binder did not set " + name);
		}
		return uniforms.remove(name);
	}

	static boolean flag(Object value) {
		int v = (Integer) value;
		if (v != 0 && v != 1) {
			throw new IllegalStateException("a flag of " + v);
		}
		return v == 1;
	}

	/**
	 * GeometryPass's draws of @p object (GeometryPass.java:66-92, 98-143, 202-240; no rocket object renders on top):
	 * the opaque pass for an opaque object; the opaque texels' pass (TransparencyOutputMode OPAQUE_TEXTURE_FRAGMENTS)
	 * and the weighted blended transparency's (both its passes alike) as renderTransparentObject() draws them: a body
	 * shell (TransparencyPolicy.isTransparentBodyComponent) with culling off and, unless its role is SECONDARY, the
	 * inside surfaces hidden. Each draw's culling is the frame's (RealisticRenderer.prepareFrameGLState(): back faces
	 * unless the mode is XRAY) but where the shell turns it off. The component the rules read is the binder copy's
	 * policyComponent() (QtRocket's fix of bug 116 reads the appearance source).
	 */
	static List<Object> draws(SceneObject object, RenderingConfiguration config) {
		RocketComponent component = DefaultMaterialBinder.policyComponent(object);
		boolean transparent = probe.fixedmaterials.TransparencyPolicy.isTransparent(object, config);
		boolean texels = probe.fixedmaterials.TransparencyPolicy.mayProduceOpaqueTextureFragments(component,
				object.getAppearance(), config);
		boolean shell = probe.fixedmaterials.TransparencyPolicy.isTransparentBodyComponent(component);
		checkPolicy(object, config);
		boolean frameCull = config.getQuality().isBackfaceCullingEnabled()
				&& config.getDisplay().getMode() != RenderMode.XRAY;
		boolean hide = !config.getDisplay().isRenderInternalSurfaces();
		List<Object> draws = new ArrayList<>();
		if (!transparent) {
			draws.add(draw("OPAQUE", frameCull, hide));
		}
		boolean shellCull = shell ? false : frameCull;
		boolean shellHide = shell ? object.getAppearanceRole() != ComponentAppearanceRole.SECONDARY || hide : hide;
		if (texels) {
			draws.add(draw("OPAQUE_TEXELS", shellCull, shellHide));
		}
		if (transparent) {
			draws.add(draw("TRANSPARENT", shellCull, shellHide));
		}
		return draws;
	}

	static Map<String, Object> draw(String pass, boolean cull, boolean hideInnerSurfaces) {
		Map<String, Object> json = CanonicalJson.object();
		json.put("pass", pass);
		json.put("cull", cull);
		json.put("hideInnerSurfaces", hideInnerSurfaces);
		return json;
	}

	/** With every fix off, the copy of TransparencyPolicy must answer as OpenRocket's own. */
	static void checkPolicy(SceneObject object, RenderingConfiguration config) {
		if (!MaterialFixes.on("116")) {
			RocketComponent component = object.getRocketComponent();
			Appearance3D appearance = object.getAppearance();
			boolean same = info.openrocket.swing.gui.figure3d.rendering.TransparencyPolicy.isTransparent(object, config)
					== probe.fixedmaterials.TransparencyPolicy.isTransparent(object, config)
					&& info.openrocket.swing.gui.figure3d.rendering.TransparencyPolicy.getEffectiveOpacity(component,
					appearance, config) == probe.fixedmaterials.TransparencyPolicy.getEffectiveOpacity(component,
					appearance, config)
					&& info.openrocket.swing.gui.figure3d.rendering.TransparencyPolicy.mayProduceOpaqueTextureFragments(
					component, appearance, config) == probe.fixedmaterials.TransparencyPolicy
					.mayProduceOpaqueTextureFragments(component, appearance, config)
					&& info.openrocket.swing.gui.figure3d.rendering.TransparencyPolicy.isTransparentBodyComponent(
					component) == probe.fixedmaterials.TransparencyPolicy.isTransparentBodyComponent(component)
					&& info.openrocket.swing.gui.figure3d.rendering.TransparencyPolicy.isFigureTransparentComponent(
					component) == probe.fixedmaterials.TransparencyPolicy.isFigureTransparentComponent(component);
			if (!same) {
				throw new IllegalStateException("the copy of TransparencyPolicy differs from OpenRocket's");
			}
		}
	}

	static List<Object> vector(Vector3f v) {
		return floats(new float[] {v.x, v.y, v.z});
	}

	static List<Object> floats(float[] values) {
		List<Object> list = new ArrayList<>();
		for (float value : values) {
			list.add(CanonicalJson.f32(value));
		}
		return list;
	}

	/** A matrix's 16 floats in column-major order (JOML's get(float[])). */
	static List<Object> matrix(Matrix4f matrix) {
		return floats(matrix.get(new float[16]));
	}

	static List<Object> colorJson(ORColor color) {
		return List.of(CanonicalJson.integer(color.getRed()), CanonicalJson.integer(color.getGreen()),
				CanonicalJson.integer(color.getBlue()), CanonicalJson.integer(color.getAlpha()));
	}

	// ------------------------------------------------------------------------ the cases

	static void materialCase(MaterialCases.Case c, String kind, File file) throws Exception {
		currentDesign = "case " + c.name();
		line("C", c.name(), CanonicalJson.write(MaterialCases.inputs(c)));
		for (Map.Entry<String, String> variant : variants(() -> {
			Rocket rocket = load(c.design(), kind, file);
			try {
				Map<String, Object> json = CanonicalJson.object();
				json.put("records", MaterialCases.run(c, rocket, new DefaultMaterialBinder()));
				return json;
			} finally {
				MaterialCases.restorePreferences(c);
			}
		}).entrySet()) {
			line("K", c.name(), variant.getKey(), variant.getValue());
		}
	}

	// ------------------------------------------------------------ settling (figure3d-meshes' MeshPinsProbe)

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
}
