package probe;

import static probe.CanonicalJson.f32;
import static probe.CanonicalJson.f64;
import static probe.CanonicalJson.integer;

import info.openrocket.core.util.CoordinateIF;
import info.openrocket.swing.gui.figure3d.geometry.IntList;
import info.openrocket.swing.gui.figure3d.geometry.Mesh;
import info.openrocket.swing.gui.figure3d.geometry.Vertex;
import org.joml.Matrix4f;
import org.joml.Vector3f;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * What the family figure3d-meshes records of a mesh (README.md, "figure3d-meshes", which the C++ reader's
 * Figure3DMeshPinChecks computes the same way): its counts, bounds, the FNV-1a hash of its index list, per surface id
 * the counts, sums, areas and winding checks, and eight sampled vertices; of a fin set's faces their invariants; of an
 * instance its model matrix and world bounds. Every sum is a double, accumulated in the order of the vertices or
 * triangles from the floats of the mesh.
 */
final class MeshDigest {

	/** The surface ids' names (RenderingConstants.SURFACE_ID_*: OUTSIDE 0 to EDGE 5). */
	static final String[] SURFACES = {"OUTSIDE", "INSIDE", "FORE", "AFT", "RIGHT", "EDGE"};
	/**
	 * A triangle whose doubled area (the length of its edges' cross product, in m^2) is below this is degenerate.
	 * The generator checks that no triangle comes within ten times of it either way (the margins below), so that the
	 * classification does not depend on the last bits of a position.
	 */
	static final double DEGENERATE_TWICE_AREA = 1e-14;
	/** How many vertices a digest samples at most. */
	static final int SAMPLES = 8;
	/** FinSetGenerator.TRIANGULATION_WELD_EPSILON: the grid of the fin outline's weld before JTS triangulates it. */
	static final double WELD_EPSILON = 1e-6;

	/** The margins of the classifications over every digest made, which the generator checks. */
	static double smallestTwiceArea = Double.POSITIVE_INFINITY;
	static double largestDegenerateTwiceArea = 0.0;
	static double smallestCosine = Double.POSITIVE_INFINITY;
	static long zeroCosines = 0;
	static long zeroNormalSums = 0;
	static long nanNormalSums = 0;
	static long nanNormals = 0;
	static long fragileTriangles = 0;

	private MeshDigest() {
	}

	/**
	 * The digest of @p mesh. A triangle whose three indices are all below @p faceLimit (twice the outline's points of
	 * a fin set, 0 otherwise) is a face triangle: left out of "triangles", the surfaces' triangle statistics and the
	 * index hash (JTS and QtRocket's ear clipper triangulate the faces differently, even in number where the outline
	 * repeats a point: the faces are compared by {@link #face}'s invariants).
	 */
	static Map<String, Object> digest(Mesh mesh, int faceLimit) {
		List<Vertex> vertices = mesh.getVertices();
		IntList indices = mesh.getIndices();
		if (indices.size() % 3 != 0) {
			throw new IllegalStateException("an index count that is no multiple of 3: " + indices.size());
		}
		int surfaces = SURFACES.length;
		long[] vertexCount = new long[surfaces];
		double[][] sumPosition = new double[surfaces][3];
		double[][] sumNormal = new double[surfaces][3];
		double[][] sumUv = new double[surfaces][2];
		for (Vertex v : vertices) {
			int s = surface(v);
			if (Float.isNaN(v.position.x) || Float.isNaN(v.position.y) || Float.isNaN(v.position.z)
					|| Float.isNaN(v.texCoords.x) || Float.isNaN(v.texCoords.y)) {
				throw new IllegalStateException("a vertex with a NaN position or texture coordinate");
			}
			if (Float.isNaN(v.normal.x) || Float.isNaN(v.normal.y) || Float.isNaN(v.normal.z)) {
				nanNormals++;
			}
			vertexCount[s]++;
			sumPosition[s][0] += v.position.x;
			sumPosition[s][1] += v.position.y;
			sumPosition[s][2] += v.position.z;
			sumNormal[s][0] += v.normal.x;
			sumNormal[s][1] += v.normal.y;
			sumNormal[s][2] += v.normal.z;
			sumUv[s][0] += v.texCoords.x;
			sumUv[s][1] += v.texCoords.y;
		}
		long[] triangleCount = new long[surfaces];
		double[] area = new double[surfaces];
		double[][] orientedArea = new double[surfaces][3];
		long[] flipped = new long[surfaces];
		long[] degenerate = new long[surfaces];
		long[] fragile = new long[surfaces];
		long triangles = 0;
		long hash = 0xcbf29ce484222325L;
		for (int t = 0; t < indices.size(); t += 3) {
			int i0 = indices.get(t);
			int i1 = indices.get(t + 1);
			int i2 = indices.get(t + 2);
			if (i0 < faceLimit && i1 < faceLimit && i2 < faceLimit) {
				continue;
			}
			hash = fnv(fnv(fnv(hash, i0), i1), i2);
			Vertex a = vertices.get(i0);
			Vertex b = vertices.get(i1);
			Vertex c = vertices.get(i2);
			int s = surface(a);
			if (surface(b) != s || surface(c) != s) {
				throw new IllegalStateException("a triangle of several surfaces: " + i0 + ", " + i1 + ", " + i2);
			}
			triangles++;
			triangleCount[s]++;
			double[] cross = cross(a, b, c);
			double twiceArea = Math.sqrt(cross[0] * cross[0] + cross[1] * cross[1] + cross[2] * cross[2]);
			area[s] += twiceArea / 2;
			orientedArea[s][0] += cross[0] / 2;
			orientedArea[s][1] += cross[1] / 2;
			orientedArea[s][2] += cross[2] / 2;
			double bound = ulpBound(a, b, c);
			if (twiceArea < DEGENERATE_TWICE_AREA) {
				degenerate[s]++;
				largestDegenerateTwiceArea = Math.max(largestDegenerateTwiceArea, twiceArea);
				if (twiceArea + bound >= DEGENERATE_TWICE_AREA) {
					fragile[s]++;
					fragileTriangles++;
				}
				continue;
			}
			smallestTwiceArea = Math.min(smallestTwiceArea, twiceArea);
			double nx = (double) a.normal.x + b.normal.x + c.normal.x;
			double ny = (double) a.normal.y + b.normal.y + c.normal.y;
			double nz = (double) a.normal.z + b.normal.z + c.normal.z;
			double dot = cross[0] * nx + cross[1] * ny + cross[2] * nz;
			double normalLength = Math.sqrt(nx * nx + ny * ny + nz * nz);
			if (Double.isNaN(dot)) {
				// A NaN normal (OpenRocket's fins on a parent of radius 0): the triangle is not flipped, as dot < 0
				// is false.
				nanNormalSums++;
			} else if (normalLength == 0.0) {
				zeroNormalSums++;
			} else if (dot == 0.0) {
				zeroCosines++;
			} else {
				smallestCosine = Math.min(smallestCosine, Math.abs(dot) / (twiceArea * normalLength));
			}
			if (dot < 0) {
				flipped[s]++;
			}
			// A move of a coordinate by one ulp (libm's last bit) could make the triangle degenerate, or turn its
			// winding across its normals' plane (a dot product of exactly 0 is the same in both languages: the
			// flat root patches of fins on a parent of radius 0).
			if (twiceArea - bound < DEGENERATE_TWICE_AREA || (!Double.isNaN(dot) && normalLength != 0.0
					&& dot != 0.0 && Math.abs(dot) <= bound * normalLength)) {
				fragile[s]++;
				fragileTriangles++;
			}
		}

		Map<String, Object> digest = CanonicalJson.object();
		digest.put("vertices", integer(vertices.size()));
		digest.put("triangles", integer(triangles));
		Vector3f min = mesh.getBoundsMin(null);
		Vector3f max = mesh.getBoundsMax(null);
		digest.put("bounds", List.of(f32(min.x), f32(min.y), f32(min.z), f32(max.x), f32(max.y), f32(max.z)));
		digest.put("indexHash", String.format(Locale.ROOT, "%016x", hash));
		Map<String, Object> bySurface = CanonicalJson.object();
		for (int s = 0; s < surfaces; s++) {
			if (vertexCount[s] == 0 && triangleCount[s] == 0) {
				continue;
			}
			Map<String, Object> stats = CanonicalJson.object();
			stats.put("vertices", integer(vertexCount[s]));
			stats.put("triangles", integer(triangleCount[s]));
			stats.put("sumPosition", doubles(sumPosition[s]));
			stats.put("sumNormal", doubles(sumNormal[s]));
			stats.put("sumUv", doubles(sumUv[s]));
			stats.put("area", f64(area[s]));
			stats.put("orientedArea", doubles(orientedArea[s]));
			stats.put("flipped", integer(flipped[s]));
			stats.put("degenerate", integer(degenerate[s]));
			if (fragile[s] != 0) {
				stats.put("fragile", integer(fragile[s]));
			}
			bySurface.put(SURFACES[s], stats);
		}
		digest.put("surfaces", bySurface);
		List<Object> samples = new ArrayList<>();
		for (int k : sampleIndices(vertices.size())) {
			List<Object> sample = new ArrayList<>();
			sample.add(integer(k));
			sample.addAll(vertex(vertices.get(k)));
			samples.add(sample);
		}
		digest.put("samples", samples);
		return digest;
	}

	/**
	 * How far the length of the cross product (b - a) x (c - a) of the triangle (@p a, @p b, @p c) can move when every
	 * coordinate that is not 0 moves by one ulp of itself (Math.ulp of the float: libm's last bit, the most by which
	 * QtRocket's floats differ from Java's) and a coordinate of 0 stays: e1 = b - a and e2 = c - a move by at most
	 * d1 = |da| + |db| and d2 = |da| + |dc| in each axis, so each component of the cross product, e.g. its x, e1y e2z -
	 * e1z e2y, by at most d1y |e2z| + d1z |e2y| + |e1y| d2z + |e1z| d2y + d1y d2z + d1z d2y; the bound is the length of
	 * those three bounds, every operation in double in this order. 0 for a triangle with two identical vertices (a
	 * repeated vertex stays repeated: computed alike, it moves alike). A triangle whose classification this can change
	 * is "fragile".
	 */
	static double ulpBound(Vertex a, Vertex b, Vertex c) {
		if (samePlace(a, b) || samePlace(a, c) || samePlace(b, c)) {
			return 0.0;
		}
		double[] da = moves(a);
		double[] db = moves(b);
		double[] dc = moves(c);
		double[] e1 = {(double) b.position.x - a.position.x, (double) b.position.y - a.position.y,
				(double) b.position.z - a.position.z};
		double[] e2 = {(double) c.position.x - a.position.x, (double) c.position.y - a.position.y,
				(double) c.position.z - a.position.z};
		double[] d1 = {da[0] + db[0], da[1] + db[1], da[2] + db[2]};
		double[] d2 = {da[0] + dc[0], da[1] + dc[1], da[2] + dc[2]};
		double[] bound = new double[3];
		for (int k = 0; k < 3; k++) {
			int i = (k + 1) % 3;
			int j = (k + 2) % 3;
			bound[k] = d1[i] * Math.abs(e2[j]) + d1[j] * Math.abs(e2[i]) + Math.abs(e1[i]) * d2[j]
					+ Math.abs(e1[j]) * d2[i] + d1[i] * d2[j] + d1[j] * d2[i];
		}
		return Math.sqrt(bound[0] * bound[0] + bound[1] * bound[1] + bound[2] * bound[2]);
	}

	/** Whether @p a and @p b lie at the same place (their floats equal: 0 equals -0). */
	static boolean samePlace(Vertex a, Vertex b) {
		return a.position.x == b.position.x && a.position.y == b.position.y && a.position.z == b.position.z;
	}

	/** How far each coordinate of @p v can move: one ulp of it, 0 for a coordinate of 0. */
	static double[] moves(Vertex v) {
		return new double[] {move(v.position.x), move(v.position.y), move(v.position.z)};
	}

	static double move(float value) {
		return value == 0.0f ? 0.0 : Math.ulp(value);
	}

	/** The triangles of @p indices but those whose three indices are below @p faceLimit (a fin set's faces). */
	static long trianglesBut(IntList indices, int faceLimit) {
		long count = 0;
		for (int t = 0; t < indices.size(); t += 3) {
			if (indices.get(t) >= faceLimit || indices.get(t + 1) >= faceLimit || indices.get(t + 2) >= faceLimit) {
				count++;
			}
		}
		return count;
	}

	/** The vertices a digest samples: floor(i (n - 1) / 7) for i = 0..7 when n > 8, every vertex otherwise. */
	static List<Integer> sampleIndices(int n) {
		List<Integer> result = new ArrayList<>();
		if (n <= SAMPLES) {
			for (int k = 0; k < n; k++) {
				result.add(k);
			}
			return result;
		}
		for (int i = 0; i < SAMPLES; i++) {
			result.add((int) ((long) i * (n - 1) / (SAMPLES - 1)));
		}
		return result;
	}

	/** A vertex: its position, normal and texture coordinates (floats) and its surface id. */
	static List<Object> vertex(Vertex v) {
		return List.of(f32(v.position.x), f32(v.position.y), f32(v.position.z), f32(v.normal.x), f32(v.normal.y),
				f32(v.normal.z), f32(v.texCoords.x), f32(v.texCoords.y), integer(v.surfaceID));
	}

	/**
	 * The invariants of a fin set's faces, over the triangles of @p parts' index lists (in their order) whose three
	 * indices are below @p points (the front face; the back face, indices points .. 2 points - 1, must mirror it: its
	 * k-th triangle (a + n, c + n, b + n) of the front's (a, b, c), which this checks): their number, the sum of their
	 * signed areas (the z of the cross product, halved: positive when counter-clockwise seen from +z), how many are
	 * clockwise or degenerate, the outline's point count, its welded points (the distinct keys of FinSetGenerator's
	 * weld of @p outline, the points generateContinuousFinAndTabShape() gives: what JTS triangulates) and its
	 * perimeter (the closed polyline of the front face's vertices 0 .. points - 1, in x and y). The front triangles
	 * that are not degenerate number the welded points less two (any triangulation of the welded outline), or none
	 * for an outline without area (bug 105's): checked.
	 */
	static Map<String, Object> face(List<Vertex> vertices, List<IntList> parts, int points, CoordinateIF[] outline) {
		List<int[]> front = new ArrayList<>();
		List<int[]> back = new ArrayList<>();
		for (IntList indices : parts) {
			for (int t = 0; t < indices.size(); t += 3) {
				int[] tri = {indices.get(t), indices.get(t + 1), indices.get(t + 2)};
				if (tri[0] < points && tri[1] < points && tri[2] < points) {
					front.add(tri);
				} else if (tri[0] < 2 * points && tri[1] < 2 * points && tri[2] < 2 * points) {
					if (tri[0] < points || tri[1] < points || tri[2] < points) {
						throw new IllegalStateException("a face triangle of both faces");
					}
					back.add(tri);
				}
			}
		}
		if (front.size() != back.size()) {
			throw new IllegalStateException("front and back faces of " + front.size() + " and " + back.size()
					+ " triangles");
		}
		for (int k = 0; k < front.size(); k++) {
			int[] f = front.get(k);
			int[] b = back.get(k);
			if (b[0] != f[0] + points || b[1] != f[2] + points || b[2] != f[1] + points) {
				throw new IllegalStateException("the back face does not mirror the front face at triangle " + k);
			}
		}
		double area = 0.0;
		long clockwise = 0;
		long degenerate = 0;
		for (int[] tri : front) {
			double z = cross(vertices.get(tri[0]), vertices.get(tri[1]), vertices.get(tri[2]))[2];
			area += z / 2;
			if (Math.abs(z) < DEGENERATE_TWICE_AREA) {
				degenerate++;
			} else if (z < 0) {
				clockwise++;
			}
		}
		double perimeter = 0.0;
		for (int i = 0; i < points; i++) {
			Vector3f p = vertices.get(i).position;
			Vector3f q = vertices.get((i + 1) % points).position;
			double dx = (double) q.x - p.x;
			double dy = (double) q.y - p.y;
			perimeter += Math.sqrt(dx * dx + dy * dy);
		}
		if (outline.length != points) {
			throw new IllegalStateException("an outline of " + outline.length + " points for a face of " + points);
		}
		java.util.Set<Long> keys = new java.util.HashSet<>();
		double outlineArea = 0.0;
		for (int i = 0; i < outline.length; i++) {
			keys.add(weldKey(outline[i].getX(), outline[i].getY()));
			CoordinateIF p = outline[i];
			CoordinateIF q = outline[(i + 1) % outline.length];
			outlineArea += p.getX() * q.getY() - q.getX() * p.getY();
		}
		int welded = keys.size();
		long solid = front.size() - degenerate;
		if (solid != welded - 2 && !(solid == 0 && outlineArea == 0.0)) {
			throw new IllegalStateException("a face of " + solid + " triangles that are not degenerate for "
					+ welded + " welded points");
		}
		Map<String, Object> face = CanonicalJson.object();
		face.put("points", integer(points));
		face.put("welded", integer(welded));
		face.put("triangles", integer(front.size()));
		face.put("area", f64(area));
		face.put("clockwise", integer(clockwise));
		face.put("degenerate", integer(degenerate));
		face.put("perimeter", f64(perimeter));
		return face;
	}

	/** An instance: its model matrix (column-major, JOML's get(float[])) and the world bounds of @p mesh under it
	 * (JOML's transformAab of the mesh's bounds). */
	static Map<String, Object> instance(Matrix4f model, Mesh mesh) {
		float[] entries = new float[16];
		model.get(entries);
		List<Object> matrix = new ArrayList<>();
		for (float entry : entries) {
			matrix.add(f32(entry));
		}
		Vector3f min = new Vector3f();
		Vector3f max = new Vector3f();
		model.transformAab(mesh.getBoundsMin(null), mesh.getBoundsMax(null), min, max);
		Map<String, Object> instance = CanonicalJson.object();
		instance.put("model", matrix);
		instance.put("worldAabb", List.of(f32(min.x), f32(min.y), f32(min.z), f32(max.x), f32(max.y), f32(max.z)));
		return instance;
	}

	/** FinSetGenerator.quantizedCoordinateKey(): the weld's key of the point (@p x, @p y). */
	static long weldKey(double x, double y) {
		long quantizedX = Math.round(x / WELD_EPSILON);
		long quantizedY = Math.round(y / WELD_EPSILON);
		return (quantizedX << 32) ^ (quantizedY & 0xffffffffL);
	}

	/** The cross product (b - a) x (c - a), in double from the floats. */
	static double[] cross(Vertex a, Vertex b, Vertex c) {
		double abx = (double) b.position.x - a.position.x;
		double aby = (double) b.position.y - a.position.y;
		double abz = (double) b.position.z - a.position.z;
		double acx = (double) c.position.x - a.position.x;
		double acy = (double) c.position.y - a.position.y;
		double acz = (double) c.position.z - a.position.z;
		return new double[] {aby * acz - abz * acy, abz * acx - abx * acz, abx * acy - aby * acx};
	}

	private static int surface(Vertex v) {
		if (v.surfaceID < 0 || v.surfaceID >= SURFACES.length) {
			throw new IllegalStateException("an unknown surface id " + v.surfaceID);
		}
		return v.surfaceID;
	}

	private static List<Object> doubles(double[] values) {
		List<Object> result = new ArrayList<>();
		for (double value : values) {
			result.add(f64(value));
		}
		return result;
	}

	/** FNV-1a over the four bytes of @p value, least significant first. */
	static long fnv(long hash, int value) {
		for (int b = 0; b < 4; b++) {
			hash ^= (value >>> (8 * b)) & 0xff;
			hash *= 0x100000001b3L;
		}
		return hash;
	}
}
