package probe;

import static probe.CanonicalJson.f32;
import static probe.CanonicalJson.f64;
import static probe.CanonicalJson.integer;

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

	/** The margins of the classifications over every digest made, which the generator checks. */
	static double smallestTwiceArea = Double.POSITIVE_INFINITY;
	static double largestDegenerateTwiceArea = 0.0;
	static double smallestCosine = Double.POSITIVE_INFINITY;
	static long zeroCosines = 0;
	static long zeroNormalSums = 0;
	static long nanNormalSums = 0;
	static long nanNormals = 0;

	private MeshDigest() {
	}

	/**
	 * The digest of @p mesh. A triangle whose three indices are all below @p faceLimit (twice the outline's points of
	 * a fin set, 0 otherwise) is a face triangle: counted in "triangles" but left out of the surfaces' triangle
	 * statistics and the index hash (the faces are compared by {@link #face}'s invariants).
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
			triangleCount[s]++;
			double[] cross = cross(a, b, c);
			double twiceArea = Math.sqrt(cross[0] * cross[0] + cross[1] * cross[1] + cross[2] * cross[2]);
			area[s] += twiceArea / 2;
			orientedArea[s][0] += cross[0] / 2;
			orientedArea[s][1] += cross[1] / 2;
			orientedArea[s][2] += cross[2] / 2;
			if (twiceArea < DEGENERATE_TWICE_AREA) {
				degenerate[s]++;
				largestDegenerateTwiceArea = Math.max(largestDegenerateTwiceArea, twiceArea);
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
		}

		Map<String, Object> digest = CanonicalJson.object();
		digest.put("vertices", integer(vertices.size()));
		digest.put("triangles", integer(indices.size() / 3));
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
	 * clockwise or degenerate, the outline's point count and its perimeter (the closed polyline of the front face's
	 * vertices 0 .. points - 1, in x and y).
	 */
	static Map<String, Object> face(List<Vertex> vertices, List<IntList> parts, int points) {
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
		Map<String, Object> face = CanonicalJson.object();
		face.put("points", integer(points));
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
