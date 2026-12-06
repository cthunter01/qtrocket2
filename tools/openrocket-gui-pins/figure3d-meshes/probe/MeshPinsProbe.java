package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.Motor;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.figure3d.geometry.IntList;
import info.openrocket.swing.gui.figure3d.geometry.Mesh;
import info.openrocket.swing.gui.figure3d.geometry.RocketMeshBuilder;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot.ComponentInstance;
import info.openrocket.swing.gui.figure3d.geometry.RocketSceneSnapshot.MotorInstance;
import info.openrocket.swing.gui.figure3d.geometry.Vertex;
import info.openrocket.swing.gui.figure3d.scene.properties.GraphicsQualitySettings.RenderQuality;
import info.openrocket.swing.gui.figure3d.scene.properties.RenderingConfiguration;

import java.io.File;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.IdentityHashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * OpenRocket's 3D geometry (swing gui/figure3d/geometry: RocketMeshBuilder.buildSnapshot() and its generators), for
 * QtRocket's gui-pins family figure3d-meshes (Milestone 6, run 1, part N1; README.md, "figure3d-meshes"): from the M6
 * meshes scout's MeshProbe, made deterministic JSON, with QtRocket's fixes of OpenRocket's bugs 104-114.
 * <p>
 * buildSnapshot() is pure CPU work (no GL, no window): the probe runs headless. It builds each design's snapshot three
 * ways: with OpenRocket's classes ("java"), and with the copies of RocketMeshBuilder and the generators that
 * fixes.py edits (package probe.fixed), with every fix on ("qtrocket": what QtRocket draws) and with each fix alone
 * (variant "&lt;id&gt;", printed only where it differs from Java's: which values that fix changes); the copies with
 * every fix off must give Java's snapshot (the probe checks it), so the copies differ from OpenRocket's code by the
 * fixes alone.
 * <p>
 * The designs come from a list in designs.py's format (name, kind, file; tools/openrocket-gui-pins/open-designs):
 * generate.sh passes the 66 designs of QtRocket's exit suite OpenDesignsExitGolden. Each is loaded in the environment
 * of its kind (shared/probe/DesignInjectors.java: the bundled motors, TestRockets' seven for the test rockets'
 * re-saves, the six presets of the example designs), its UUIDs seeded from its name, and settled as the golden harness
 * settles a design (tools/openrocket-goldens' AutomaticDimensions: the meshes read automatic dimensions, which
 * OpenRocket refreshes lazily). The examples are built at LOW, MEDIUM and HIGH, every other design at HIGH. Then the
 * cases of cases.txt (MeshCases), whose meshes are also dumped vertex by vertex.
 * <p>
 * For each component in tree order (the rocket's iteration order, the rocket 0) that the snapshot draws: its parts
 * (the inside/outside partition of RocketMeshBuilder.partitionComponentMesh(): PRIMARY, then SECONDARY) each with
 * MeshDigest's digest, a fin set's face invariants, its instances (model matrix, world bounds) and its motor (the
 * mount's motor mesh and the motor's instances). Output, one line each, its fields separated by tabs:
 * <ul>
 * <li>D name kind file qualities (a design; qualities comma-separated)</li>
 * <li>Q name quality variant json (a design's snapshot at a quality: {"components", "configuration", "totals"}, or
 * {"error"} where building fails)</li>
 * <li>C name json (a case's inputs: MeshCases.inputs())</li>
 * <li>K name variant json (a case's snapshot: {"components", "dumps", "totals"} or {"error"}; a primitive's
 * {"mesh", "dump"}, of variant java alone)</li>
 * <li>S json (the margins of MeshDigest's classifications over every digest)</li>
 * </ul>
 * usage: MeshPinsProbe DESIGNS COMPONENTS CASES FIXES (FIXES: fixes.txt of fixes.py, the fixes' ids)
 */
public class MeshPinsProbe {

	static List<String> fixIds;

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			DesignInjectors.bootstrap(new File(args[1]), "figure3d-meshes");
			fixIds = Files.readAllLines(Path.of(args[3]), StandardCharsets.UTF_8);
			for (String design : Files.readAllLines(Path.of(args[0]), StandardCharsets.UTF_8)) {
				String[] fields = design.split("\t");
				if (fields.length != 3) {
					throw new IllegalStateException("not a design: " + design);
				}
				design(fields[0], fields[1], new File(fields[2]));
			}
			Application.setInjector(DesignInjectors.forKind("design"));
			for (MeshCases.Case c : MeshCases.read(Path.of(args[2]))) {
				meshCase(c);
			}
			Map<String, Object> stats = CanonicalJson.object();
			stats.put("smallestTwiceArea", CanonicalJson.f64(MeshDigest.smallestTwiceArea));
			stats.put("largestDegenerateTwiceArea", CanonicalJson.f64(MeshDigest.largestDegenerateTwiceArea));
			stats.put("smallestCosine", CanonicalJson.f64(MeshDigest.smallestCosine));
			stats.put("zeroCosines", CanonicalJson.integer(MeshDigest.zeroCosines));
			stats.put("zeroNormalSums", CanonicalJson.integer(MeshDigest.zeroNormalSums));
			stats.put("nanNormalSums", CanonicalJson.integer(MeshDigest.nanNormalSums));
			stats.put("nanNormals", CanonicalJson.integer(MeshDigest.nanNormals));
			stats.put("fragileTriangles", CanonicalJson.integer(MeshDigest.fragileTriangles));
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

	// ------------------------------------------------------------------------------------ the designs

	static void design(String name, String kind, File file) throws Exception {
		Application.setInjector(DesignInjectors.forKind(kind));
		DeterministicUuids.reseed(name);
		OpenRocketDocument document = new GeneralRocketLoader(file).load();
		Rocket rocket = document.getRocket();
		settle(rocket);
		List<RenderQuality> qualities = kind.equals("example")
				? List.of(RenderQuality.LOW, RenderQuality.MEDIUM, RenderQuality.HIGH)
				: List.of(RenderQuality.HIGH);
		List<String> names = new ArrayList<>();
		for (RenderQuality quality : qualities) {
			names.add(quality.name());
		}
		line("D", name, kind, file.getPath(), String.join(",", names));
		for (RenderQuality quality : qualities) {
			for (Map.Entry<String, String> variant : variants(rocket, quality, null).entrySet()) {
				line("Q", name, quality.name(), variant.getKey(), variant.getValue());
			}
		}
	}

	/**
	 * The snapshot's JSON of every variant that is printed: "java", "qtrocket", and each fix's where it differs from
	 * Java's. With @p built (a case's design) the JSON is a case's, else a design's.
	 */
	static Map<String, String> variants(Rocket rocket, RenderQuality quality, MeshCases.Built built) {
		Map<String, String> variants = new LinkedHashMap<>();
		MeshFixes.set(List.of());
		String java = CanonicalJson.write(snapshotJson(rocket, quality, false, built));
		String copied = CanonicalJson.write(snapshotJson(rocket, quality, true, built));
		if (!copied.equals(java)) {
			throw new IllegalStateException("the copies of OpenRocket's sources with every fix off do not build "
					+ "OpenRocket's meshes (" + rocket.getName() + ", " + quality + ")");
		}
		variants.put("java", java);
		MeshFixes.set(fixIds);
		variants.put("qtrocket", CanonicalJson.write(snapshotJson(rocket, quality, true, built)));
		for (String id : fixIds) {
			MeshFixes.set(List.of(id));
			String variant = CanonicalJson.write(snapshotJson(rocket, quality, true, built));
			if (!variant.equals(java)) {
				variants.put(id, variant);
			}
		}
		MeshFixes.set(List.of());
		return variants;
	}

	static Map<String, Object> snapshotJson(Rocket rocket, RenderQuality quality, boolean fixed,
			MeshCases.Built built) {
		RenderingConfiguration configuration = new RenderingConfiguration();
		configuration.getQuality().setQuality(quality);
		RocketSceneSnapshot snapshot;
		try {
			snapshot = fixed ? probe.fixed.RocketMeshBuilder.buildSnapshot(rocket, configuration)
					: RocketMeshBuilder.buildSnapshot(rocket, configuration);
		} catch (RuntimeException e) {
			Map<String, Object> error = CanonicalJson.object();
			error.put("error", describe(e));
			return error;
		}
		Map<RocketComponent, List<ComponentInstance>> instances = new IdentityHashMap<>();
		for (ComponentInstance instance : snapshot.getComponentInstances()) {
			instances.computeIfAbsent(instance.component(), k -> new ArrayList<>()).add(instance);
		}
		Map<RocketComponent, List<MotorInstance>> motors = new IdentityHashMap<>();
		for (MotorInstance motor : snapshot.getMotorInstances()) {
			motors.computeIfAbsent(motor.mountForSelectionGrouping(), k -> new ArrayList<>()).add(motor);
		}
		Map<RocketComponent, Boolean> drawn = new IdentityHashMap<>();
		for (RocketComponent component : instances.keySet()) {
			drawn.put(component, true);
		}
		for (RocketComponent mount : motors.keySet()) {
			drawn.put(mount, true);
		}
		List<Object> components = new ArrayList<>();
		List<Object> dumps = new ArrayList<>();
		int tree = 0;
		int found = 0;
		for (RocketComponent component : rocket) {
			List<ComponentInstance> own = instances.get(component);
			List<MotorInstance> motor = motors.get(component);
			if (own != null || motor != null) {
				found++;
				if (built == null) {
					components.add(component(tree, component, own, motor, null));
				} else if (containsIdentical(built.recorded(), component)) {
					components.add(component(tree, component, own, motor,
							containsIdentical(built.dumped(), component) ? dumps : null));
				}
			}
			tree++;
		}
		if (found != drawn.size()) {
			throw new IllegalStateException("the snapshot draws a component outside the rocket's tree");
		}
		Map<String, Object> json = CanonicalJson.object();
		json.put("components", components);
		if (built != null) {
			json.put("dumps", dumps);
		} else {
			json.put("configuration", rocket.getSelectedConfiguration().getId().toString());
		}
		// What the snapshot draws, every component (a case's too, recorded or not): its objects, and their meshes'
		// vertices and triangles but a fin set's face triangles (the digests' "triangles").
		long vertices = 0;
		long triangles = 0;
		for (ComponentInstance instance : snapshot.getComponentInstances()) {
			vertices += instance.mesh().getVertices().size();
			triangles += MeshDigest.trianglesBut(instance.mesh().getIndices(), 2 * outlinePoints(instance.component()));
		}
		for (MotorInstance motor : snapshot.getMotorInstances()) {
			vertices += motor.motorMesh().getVertices().size();
			triangles += MeshDigest.trianglesBut(motor.motorMesh().getIndices(), 0);
		}
		Map<String, Object> totals = CanonicalJson.object();
		totals.put("objects", CanonicalJson.integer(
				snapshot.getComponentInstances().size() + snapshot.getMotorInstances().size()));
		totals.put("drawnVertices", CanonicalJson.integer(vertices));
		totals.put("drawnTriangles", CanonicalJson.integer(triangles));
		json.put("totals", totals);
		return json;
	}

	/** A fin set's outline points (its faces' vertices 0 .. n - 1), 0 for any other component and a degenerate fin. */
	static int outlinePoints(RocketComponent component) {
		if (component instanceof FinSet fins) {
			int outline = fins.generateContinuousFinAndTabShape().length;
			return outline >= 3 ? outline : 0;
		}
		return 0;
	}

	static boolean containsIdentical(List<RocketComponent> list, RocketComponent component) {
		for (RocketComponent c : list) {
			if (c == component) {
				return true;
			}
		}
		return false;
	}

	/** A component's record; with @p dumps, its parts' and motor's meshes dumped into it too. */
	static Map<String, Object> component(int tree, RocketComponent component, List<ComponentInstance> own,
			List<MotorInstance> motor, List<Object> dumps) {
		Map<String, Object> record = CanonicalJson.object();
		record.put("tree", CanonicalJson.integer(tree));
		record.put("class", component.getClass().getSimpleName());
		record.put("name", component.getName());
		List<Object> parts = new ArrayList<>();
		List<Object> instances = new ArrayList<>();
		if (own != null) {
			// The parts of one instance, in order (collectComponent() gives them the instance's one matrix object);
			// every instance repeats them with its own matrix.
			List<ComponentInstance> first = new ArrayList<>();
			for (ComponentInstance instance : own) {
				if (instance.modelMatrix() != own.get(0).modelMatrix()) {
					break;
				}
				first.add(instance);
			}
			int count = first.size();
			if (own.size() % count != 0) {
				throw new IllegalStateException(component.getName() + ": " + own.size() + " entries of " + count
						+ " parts");
			}
			for (int k = 0; k < own.size(); k++) {
				ComponentInstance expected = first.get(k % count);
				ComponentInstance actual = own.get(k);
				if (actual.mesh() != expected.mesh() || actual.appearanceRole() != expected.appearanceRole()
						|| actual.modelMatrix() != own.get(k - k % count).modelMatrix()) {
					throw new IllegalStateException(component.getName() + ": the instances' parts differ");
				}
			}
			int points = outlinePoints(component);
			List<IntList> partIndices = new ArrayList<>();
			for (ComponentInstance part : first) {
				Map<String, Object> digest = MeshDigest.digest(part.mesh(), 2 * points);
				digest.put("role", part.appearanceRole().name());
				parts.add(digest);
				partIndices.add(part.mesh().getIndices());
				if (dumps != null) {
					dumps.add(dump(tree, part.appearanceRole().name(), part.mesh()));
				}
			}
			if (points > 0) {
				record.put("face", MeshDigest.face(first.get(0).mesh().getVertices(), partIndices, points,
						((FinSet) component).generateContinuousFinAndTabShape()));
			}
			for (int k = 0; k < own.size(); k += count) {
				instances.add(MeshDigest.instance(own.get(k).modelMatrix(), own.get(k).mesh()));
			}
		}
		record.put("parts", parts);
		record.put("instances", instances);
		if (motor != null) {
			Mesh mesh = motor.get(0).motorMesh();
			Motor first = motor.get(0).motor();
			List<Object> motorInstances = new ArrayList<>();
			for (MotorInstance instance : motor) {
				if (instance.motorMesh() != mesh || instance.motor() != first) {
					throw new IllegalStateException(component.getName() + ": the motor instances differ");
				}
				motorInstances.add(MeshDigest.instance(instance.modelMatrix(), mesh));
			}
			Map<String, Object> motorRecord = CanonicalJson.object();
			if (!(first instanceof ThrustCurveMotor thrustCurve)) {
				throw new IllegalStateException(component.getName() + ": a motor that is no ThrustCurveMotor");
			}
			motorRecord.put("manufacturer", thrustCurve.getManufacturer().getSimpleName());
			motorRecord.put("digest", thrustCurve.getDigest());
			motorRecord.put("designation", first.getDesignation());
			motorRecord.put("length", CanonicalJson.f32((float) first.getLength()));
			motorRecord.put("diameter", CanonicalJson.f32((float) first.getDiameter()));
			motorRecord.put("mesh", MeshDigest.digest(mesh, 0));
			motorRecord.put("instances", motorInstances);
			record.put("motor", motorRecord);
			if (dumps != null) {
				dumps.add(dump(tree, "MOTOR", mesh));
			}
		}
		return record;
	}

	/** A mesh vertex by vertex: {"tree", "role", "vertices": [[9 values]...], "indices": [...]}. */
	static Map<String, Object> dump(int tree, String role, Mesh mesh) {
		Map<String, Object> dump = CanonicalJson.object();
		dump.put("tree", CanonicalJson.integer(tree));
		dump.put("role", role);
		List<Object> vertices = new ArrayList<>();
		for (Vertex v : mesh.getVertices()) {
			vertices.add(MeshDigest.vertex(v));
		}
		dump.put("vertices", vertices);
		List<Object> indices = new ArrayList<>();
		IntList list = mesh.getIndices();
		for (int i = 0; i < list.size(); i++) {
			indices.add(CanonicalJson.integer(list.get(i)));
		}
		dump.put("indices", indices);
		return dump;
	}

	static String describe(Throwable e) {
		StringBuilder text = new StringBuilder();
		for (Throwable t = e; t != null; t = t.getCause()) {
			if (text.length() > 0) {
				text.append(" <- ");
			}
			text.append(t.getClass().getSimpleName()).append(": ").append(t.getMessage());
		}
		return text.toString();
	}

	// ------------------------------------------------------------------------------------ the cases

	static void meshCase(MeshCases.Case c) throws Exception {
		line("C", c.name(), CanonicalJson.write(MeshCases.inputs(c)));
		DeterministicUuids.reseed("case " + c.name());
		if (c.kind().equals("primitive")) {
			Mesh mesh = MeshCases.primitive(c);
			Map<String, Object> json = CanonicalJson.object();
			json.put("mesh", MeshDigest.digest(mesh, 0));
			json.put("dump", dump(0, "PRIMITIVE", mesh));
			line("K", c.name(), "java", CanonicalJson.write(json));
			return;
		}
		MeshCases.Built built = MeshCases.build(c);
		settle(built.rocket());
		for (Map.Entry<String, String> variant : variants(built.rocket(), RenderQuality.valueOf(c.quality()),
				built).entrySet()) {
			line("K", c.name(), variant.getKey(), variant.getValue());
		}
	}

	// ------------------------------------------------------------ settling (tools/openrocket-goldens)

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
