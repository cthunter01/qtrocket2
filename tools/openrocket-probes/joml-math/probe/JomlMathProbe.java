package probe;

import org.joml.Matrix3f;
import org.joml.Matrix4f;
import org.joml.Vector3f;
import org.joml.Vector4f;

/**
 * Milestone 6 run 1, part C1: what JOML 1.10.9 (the version on OpenRocket's class path, with OpenRocket's options:
 * joml.fastmath, joml.sinLookup and joml.useMathFma all false) computes for the operations QtRocket's figure3d float
 * math ports (include/QtRocket/figure3d: JomlMath, Vector3f, Vector4f, Matrix3f, Matrix4f), for fixed inputs: the
 * chains OpenRocket's 3D view makes (the mesh builder's model matrix, the camera's view and projection, picking's
 * inverse view-projection, the scene's rocket rotation, the texture transform, the light drag) and every formula a
 * matrix's properties select (the identity, translation, orthonormal, affine, perspective and general paths of mul,
 * invert, rotate, scale, lookAt, perspective, ortho, transform, positive and normal).
 *
 * Each line: a label, its kind and its value. Kind E: the value comes from float + - * / and sqrt alone (QtRocket
 * builds with -ffp-contract=off, so it gets the same bits; the test allows 1 ulp); kind T: it depends on sin, cos or
 * tan (libm's last bits, compared within 1e-6 relative); kind B: a boolean. A matrix prints its properties ("p=")
 * and its sixteen values column-major (m00 m01 m02 m03 m10 ...), a Matrix3f its nine, a vector its components:
 * each as the hex of Float.floatToIntBits, then the values in Float.toString after '#'. Headless; no window.
 * tests/core/figure3d/joml_probe_tests.cpp pins what it prints by hand.
 */
public final class JomlMathProbe {

	private static final float[] ANGLES = {0.0f, 0.5f, 1.0f, 1.5707964f, 2.0f, 3.0f, 3.1415927f, 4.0f, 5.5f,
			6.2831855f, 7.0f, 10.0f, -0.5f, -2.0f, -4.0f, -7.0f, 100.0f};

	public static void main(String[] args) {
		math();
		vectors();
		matrices();
	}

	// --- org.joml.Math ---------------------------------------------------------------------------------------------

	private static void math() {
		System.out.println("== math");
		for (int i = 0; i < ANGLES.length; i++) {
			float a = ANGLES[i];
			float sin = org.joml.Math.sin(a);
			scalar("math.sin." + i, 'T', sin);
			scalar("math.cos." + i, 'T', org.joml.Math.cos(a));
			scalar("math.cosFromSin." + i, 'T', org.joml.Math.cosFromSin(sin, a));
			scalar("math.tan." + i, 'T', org.joml.Math.tan(a));
		}
		float[] roots = {2.0f, 0.5f, 3.0f, 1.0e-3f, 12345.678f};
		for (int i = 0; i < roots.length; i++) {
			scalar("math.sqrt." + i, 'E', org.joml.Math.sqrt(roots[i]));
			scalar("math.invsqrt." + i, 'E', org.joml.Math.invsqrt(roots[i]));
		}
	}

	// --- Vector3f and Vector4f -------------------------------------------------------------------------------------

	private static Vector3f a() {
		return new Vector3f(1.5f, -2.25f, 3.125f);
	}

	private static Vector3f b() {
		return new Vector3f(-0.75f, 4.0f, 0.3f);
	}

	private static void vectors() {
		System.out.println("== vectors");
		vector("vec.normalize", 'E', a().normalize());
		scalar("vec.length", 'E', a().length());
		scalar("vec.lengthSquared", 'E', a().lengthSquared());
		scalar("vec.dot", 'E', a().dot(b()));
		vector("vec.cross", 'E', a().cross(b()));
		vector("vec.crossXyz", 'E', a().cross(0.0f, 1.0f, 0.0f));
		vector("vec.add", 'E', a().add(b()));
		vector("vec.addXyz", 'E', a().add(0.1f, 0.2f, 0.3f));
		vector("vec.sub", 'E', a().sub(b()));
		vector("vec.mulScalar", 'E', a().mul(0.3f));
		vector("vec.mulVector", 'E', a().mul(b()));
		vector("vec.div", 'E', a().div(3.0f));
		vector("vec.negate", 'E', a().negate());
		vector("vec.lerp", 'E', a().lerp(b(), 0.37f));
		vector("vec.fma", 'E', a().fma(0.6f, b()));
		vector("vec.min", 'E', a().min(b()));
		vector("vec.max", 'E', a().max(b()));
		vector("vec.normalizeZero", 'E', new Vector3f().normalize());
		vector("vec.rotateX", 'T', a().rotateX(0.7f));
		vector("vec.rotateY", 'T', a().rotateY(-1.2f));
		vector("vec.rotateZ", 'T', a().rotateZ(2.5f));
		Vector3f axis = new Vector3f(0.1f, 0.2f, 0.7f).normalize();
		vector("vec.rotateAxis", 'T', a().rotateAxis(0.9f, axis.x, axis.y, axis.z));
		vector("vec.rotateAxisX", 'T', a().rotateAxis(0.9f, 1.0f, 0.0f, 0.0f));
		vector("vec.rotateAxisNegY", 'T', a().rotateAxis(0.9f, 0.0f, -1.0f, 0.0f));
		vector("vec.rotateAxisZ", 'T', a().rotateAxis(0.9f, 0.0f, 0.0f, 1.0f));
		bool("vec.equalsWithin", a().equals(new Vector3f(1.5f + 1.0e-7f, -2.25f, 3.125f), 1.0e-6f));
		bool("vec.equalsOutside", a().equals(new Vector3f(1.5f + 1.0e-5f, -2.25f, 3.125f), 1.0e-6f));
		bool("vec.equalsSignedZero", new Vector3f(0.0f, 0.0f, 0.0f).equals(new Vector3f(-0.0f, 0.0f, 0.0f), 0.0f));
		bool("vec.equalsNaN", new Vector3f(Float.NaN, 0.0f, 0.0f).equals(new Vector3f(Float.NaN, 0.0f, 0.0f), 0.0f));
		bool("vec.equalsNaNDelta", new Vector3f(Float.NaN, 0.0f, 0.0f).equals(new Vector3f(1.0f, 0.0f, 0.0f), 1.0e9f));

		// DefaultSceneInputProcessor.updateMainLightRadialAngle with dx 25, dy -35.
		Vector3f direction = new Vector3f(0.3f, -0.8f, 0.5f).normalize();
		direction.rotateY(25.0f * 0.01f);
		Vector3f rotationAxis = new Vector3f(direction).cross(new Vector3f(0, 1, 0)).normalize();
		vector("vec.lightAxis", 'T', rotationAxis);
		direction.rotateAxis(-35.0f * 0.01f, rotationAxis.x, rotationAxis.y, rotationAxis.z);
		vector("vec.lightDirection", 'T', direction);

		Vector4f v4 = new Vector4f(1.5f, -2.25f, 3.125f, 0.75f);
		vector4("vec4.div", 'E', new Vector4f(v4).div(0.3f));
	}

	// --- Matrix4f --------------------------------------------------------------------------------------------------

	/** RocketMeshBuilder.computeComponentModelMatrix's chain. */
	private static Matrix4f model(float x, float y, float z, float ax, float ay, float az) {
		Matrix4f rotation = new Matrix4f().rotateX(-ax).rotateY(-ay).rotateZ(-az);
		return new Matrix4f().translate(new Vector3f(x, y, z)).mul(rotation).scale(20.0f);
	}

	/** Camera.updateViewMatrix's lookAt for an orbit. */
	private static Matrix4f view() {
		return new Matrix4f().identity().lookAt(new Vector3f(37.3f, 5.2f, 28.1f), new Vector3f(7.46f, 0.1f, -0.2f),
				new Vector3f(0.0f, 1.0f, 0.0f));
	}

	/** Camera.updateProjectionMatrix: 10 degrees, 2:1. */
	private static Matrix4f projection() {
		return new Matrix4f().identity().perspective(0.17453292f, 2.0f, 0.59215f, 740.19f);
	}

	/** An affine matrix whose values come from + - * / alone. */
	private static Matrix4f affine() {
		return new Matrix4f().translate(1.0f, 2.0f, 3.0f).scale(2.0f, 3.0f, 4.0f);
	}

	private static Matrix4f translationOnly() {
		return new Matrix4f().translation(1.5f, -2.0f, 0.25f);
	}

	private static void matrices() {
		System.out.println("== matrices");
		Matrix4f identity = new Matrix4f();
		matrix("mat.identity", 'E', identity);

		Matrix4f model = model(149.2f, 0.25f, -0.5f, 0.3f, 0.2f, 0.1f);
		matrix("mat.model", 'T', model);
		matrix("mat.modelUnrotated", 'E', model(7.46f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f));
		Matrix4f view = view();
		matrix("mat.view", 'E', view);
		Matrix4f projection = projection();
		matrix("mat.projection", 'T', projection);
		matrix("mat.projectionZeroToOne",
				'T', new Matrix4f().perspective(0.17453292f, 2.0f, 0.59215f, 740.19f, true));
		matrix("mat.projectionFarInfinite",
				'T', new Matrix4f().perspective(0.17453292f, 2.0f, 0.59215f, Float.POSITIVE_INFINITY));
		matrix("mat.projectionNearInfinite",
				'T', new Matrix4f().perspective(0.17453292f, 2.0f, Float.POSITIVE_INFINITY, 0.59215f));
		matrix("mat.perspectiveGeneric", 'T', new Matrix4f(view).perspective(0.6f, 1.5f, 0.1f, 100.0f));
		Matrix4f affine = affine();
		matrix("mat.affine", 'E', affine);
		Matrix4f translation = translationOnly();
		matrix("mat.translation", 'E', translation);

		// Products by the properties of both sides.
		Matrix4f viewProjection = new Matrix4f(projection).mul(view);
		matrix("mat.mulPerspectiveAffine", 'T', viewProjection);
		Matrix4f inverseViewProjection = new Matrix4f(viewProjection).invert();
		matrix("mat.invertGeneric", 'T', inverseViewProjection);
		matrix("mat.mulGeneric", 'T', new Matrix4f(inverseViewProjection).mul(projection));
		matrix("mat.mulAffineR", 'T', new Matrix4f(inverseViewProjection).mul(affine));
		matrix("mat.mulAffine", 'E', new Matrix4f(affine).mul(view));
		matrix("mat.mulTranslationAffine", 'E', new Matrix4f(translation).mul(affine));
		matrix("mat.mulIdentityLeft", 'E', new Matrix4f().mul(affine));
		matrix("mat.mulIdentityRight", 'E', new Matrix4f(affine).mul(new Matrix4f()));
		Matrix4f self = new Matrix4f(affine);
		matrix("mat.mulSelf", 'E', self.mul(self));
		Matrix4f destination = new Matrix4f(view);
		matrix("mat.mulIntoRight", 'E', new Matrix4f(affine).mul(destination, destination));

		// Inverses by the properties.
		matrix("mat.invertIdentity", 'E', new Matrix4f().invert());
		matrix("mat.invertTranslation", 'E', new Matrix4f(translation).invert());
		matrix("mat.invertOrthonormal", 'E', view.invert(new Matrix4f()));
		matrix("mat.invertAffine", 'E', new Matrix4f(affine).invert());
		matrix("mat.invertAffineModel", 'T', new Matrix4f(model).invert());
		matrix("mat.invertPerspective", 'T', projection.invert(new Matrix4f()));
		matrix("mat.invertAffineExplicit", 'E', new Matrix4f(view).invertAffine());
		matrix("mat.transposeGeneric", 'T', new Matrix4f(inverseViewProjection).transpose());
		matrix("mat.transposeIdentity", 'E', new Matrix4f().transpose());
		matrix("mat.transposeInto", 'E', affine.transpose(new Matrix4f()));

		// Scene.applyRocketRotation and getRocketTransformMatrix.
		Matrix4f previous = new Matrix4f().rotateY(0.3f).rotateX(-0.1f);
		Matrix4f rotation = new Matrix4f().identity().rotateY(0.8f).rotateX(-0.4f);
		matrix("mat.rocketRotation", 'T', rotation);
		Matrix4f inversePrevious = new Matrix4f().set(previous).invert();
		matrix("mat.rocketInversePrevious", 'T', inversePrevious);
		Matrix4f incremental = new Matrix4f().set(rotation).mul(inversePrevious);
		matrix("mat.rocketIncremental", 'T', incremental);
		Vector3f pivot = new Vector3f(7.46f, 0.0f, 0.0f);
		Matrix4f rocketTransform = new Matrix4f().identity().translate(pivot).mul(incremental)
				.translate(-pivot.x, -pivot.y, -pivot.z);
		matrix("mat.rocketTransform", 'T', rocketTransform);
		matrix("mat.rocketModel", 'T', new Matrix4f().set(rocketTransform).mul(model));

		// TextureTransform.getTransformMatrix: centre (0.5, 0.5), rotation 0.6, scale (2, 0.5), offset (0.1, -0.2).
		Matrix4f legacy = new Matrix4f().identity().translate(-0.5f, -0.5f, 0.0f).rotate(0.6f, 0, 0, 1)
				.translate(0.5f, 0.5f, 0.0f).scale(2.0f, 0.5f, 1.0f).translate(0.1f, -0.2f, 0.0f);
		matrix("mat.textureLegacy", 'T', legacy);
		Matrix4f flip = new Matrix4f().identity().translate(1.0f, 1.0f, 0.0f).scale(-1.0f, -1.0f, 1.0f);
		matrix("mat.textureFlip", 'E', flip);
		Matrix4f texture = new Matrix4f().set(flip).mul(legacy).mul(flip);
		matrix("mat.texture", 'T', texture);
		Matrix4f halfTurn = new Matrix4f().identity().translate(0.5f, 0.5f, 0.0f).rotate((float) Math.PI, 0, 0, 1)
				.translate(-0.5f, -0.5f, 0.0f);
		matrix("mat.textureHalfTurn", 'T', halfTurn);
		matrix("mat.textureFromBottom", 'T', texture.mul(halfTurn));

		// Rotations by the properties and the axis.
		Vector3f axis = new Vector3f(0.1f, 0.2f, 0.7f).normalize();
		matrix("mat.rotation", 'T', new Matrix4f().rotate(0.9f, axis.x, axis.y, axis.z));
		matrix("mat.rotationX", 'T', new Matrix4f().rotate(0.9f, -1.0f, 0.0f, 0.0f));
		matrix("mat.rotationY", 'T', new Matrix4f().rotate(0.9f, 0.0f, 1.0f, 0.0f));
		matrix("mat.rotationZ", 'T', new Matrix4f().rotate(0.9f, 0.0f, 0.0f, -1.0f));
		matrix("mat.rotateTranslation", 'T', new Matrix4f(translation).rotate(0.9f, axis.x, axis.y, axis.z));
		matrix("mat.rotateTranslationZ", 'T', new Matrix4f(translation).rotate(0.9f, 0.0f, 0.0f, 1.0f));
		matrix("mat.rotateAffine", 'T', new Matrix4f(affine).rotate(0.9f, axis.x, axis.y, axis.z));
		matrix("mat.rotateAffineZ", 'T', new Matrix4f(affine).rotate((float) Math.toRadians(90), 0, 0, 1));
		matrix("mat.rotateAffineY", 'T', new Matrix4f(affine).rotate((float) Math.toRadians(90), 0, 1, 0));
		matrix("mat.rotateAffineX", 'T', new Matrix4f(affine).rotate((float) Math.toRadians(-90), 1, 0, 0));
		matrix("mat.rotateGeneric", 'T', new Matrix4f(projection).rotate(0.9f, axis.x, axis.y, axis.z));
		matrix("mat.rotateGenericZ", 'T', new Matrix4f(projection).rotate(0.9f, 0.0f, 0.0f, 1.0f));
		matrix("mat.rotateXGeneric", 'T', new Matrix4f(projection).rotateX(0.4f));
		matrix("mat.rotateYGeneric", 'T', new Matrix4f(projection).rotateY(0.4f));
		matrix("mat.rotateZGeneric", 'T', new Matrix4f(projection).rotateZ(0.4f));
		matrix("mat.rotateXTranslation", 'T', new Matrix4f(translation).rotateX(0.4f));
		matrix("mat.rotateYTranslation", 'T', new Matrix4f(translation).rotateY(0.4f));
		matrix("mat.rotateZTranslation", 'T', new Matrix4f(translation).rotateZ(0.4f));
		matrix("mat.rotateXInto", 'T', affine.rotateX(0.4f, new Matrix4f()));
		matrix("mat.rotationTowards",
				'E', new Matrix4f().rotationTowards(new Vector3f(0.3f, -0.4f, 0.8f), new Vector3f(0.0f, 1.0f, 0.0f)));
		matrix("mat.rotationTowardsGeneral", 'E', new Matrix4f(affine).rotationTowards(new Vector3f(-0.2f, 0.9f,
				0.1f), new Vector3f(0.0f, 0.0f, 1.0f)));

		// Scales, translations.
		matrix("mat.scaling", 'E', new Matrix4f().scale(2.0f, 3.0f, 4.0f));
		matrix("mat.scalingOnes", 'E', new Matrix4f().scale(-1.0f, 1.0f, -1.0f));
		matrix("mat.scaleUniform", 'E', new Matrix4f(view).scale(20.0f));
		matrix("mat.scaleOnes", 'E', new Matrix4f(view).scale(1.0f, -1.0f, 1.0f));
		matrix("mat.scaleGeneric", 'T', new Matrix4f(projection).scale(0.5f, 2.0f, 3.0f));
		matrix("mat.translateGeneric", 'E', new Matrix4f(view).translate(-7.46f, 0.25f, 3.0f));
		matrix("mat.translateInto", 'E', view.translate(1.0f, 2.0f, 3.0f, new Matrix4f()));
		matrix("mat.translatePerspective", 'T', new Matrix4f(projection).translate(0.5f, -1.0f, 2.0f));
		matrix("mat.setTranslation", 'E', new Matrix4f(view).setTranslation(new Vector3f(1.0f, 2.0f, 3.0f)));

		// lookAt, perspective and ortho on other matrices.
		Vector3f eye = new Vector3f(-3.0f, 4.5f, 12.0f);
		Vector3f center = new Vector3f(1.0f, 0.5f, -2.0f);
		Vector3f up = new Vector3f(0.0f, 1.0f, 0.0f);
		matrix("mat.lookAtGeneric", 'E', new Matrix4f(affine).lookAt(eye, center, up));
		matrix("mat.lookAtPerspective", 'T', new Matrix4f(projection).lookAt(eye, center, up));
		matrix("mat.ortho", 'E', new Matrix4f().ortho(-3.5f, 4.25f, -2.0f, 2.5f, 0.1f, 300.0f));
		matrix("mat.orthoZeroToOne", 'E', new Matrix4f().ortho(-3.5f, 4.25f, -2.0f, 2.5f, 0.1f, 300.0f, true));
		matrix("mat.orthoGeneric", 'E', new Matrix4f(affine).ortho(-3.5f, 4.25f, -2.0f, 2.5f, 0.1f, 300.0f));
		matrix("mat.orthoGenericZeroToOne",
				'E', new Matrix4f(affine).ortho(-3.5f, 4.25f, -2.0f, 2.5f, 0.1f, 300.0f, true));

		// determineProperties through set(float[]).
		matrix("mat.setIdentity", 'E', new Matrix4f().set(new float[] {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}));
		matrix("mat.setTranslationShape",
				'E', new Matrix4f().set(new float[] {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, 6, 7, 1}));
		matrix("mat.setAffineShape",
				'E', new Matrix4f().set(new float[] {2, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, 6, 7, 1}));
		matrix("mat.setPerspectiveShape",
				'E', new Matrix4f().set(new float[] {2, 0, 0, 0, 0, 3, 0, 0, 0, 0, -1.5f, -1, 0, 0, -0.2f, 0}));
		matrix("mat.setGeneral",
				'E', new Matrix4f().set(new float[] {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}));

		// Vectors through matrices.
		Vector3f p = new Vector3f(0.37f, -1.25f, 2.5f);
		vector("mat.transformPositionModel", 'T', model.transformPosition(new Vector3f(p)));
		vector("mat.transformPositionAffine", 'E', affine.transformPosition(new Vector3f(p)));
		vector("mat.transformPositionTranslation", 'E', translation.transformPosition(new Vector3f(p)));
		vector("mat.transformPositionIdentity", 'E', identity.transformPosition(new Vector3f(p)));
		vector("mat.transformPositionInto", 'E', affine.transformPosition(p, new Vector3f()));
		vector("mat.transformDirectionModel", 'T', model.transformDirection(new Vector3f(p)));
		vector("mat.transformDirectionAffine", 'E', affine.transformDirection(new Vector3f(p)));
		vector("mat.transformProjectGeneric", 'T', viewProjection.transformProject(new Vector3f(p)));
		vector("mat.transformProjectAffine", 'E', affine.transformProject(new Vector3f(p)));
		vector("mat.transformProjectTranslation", 'E', translation.transformProject(new Vector3f(p)));
		vector("mat.transformProjectIdentity", 'E', identity.transformProject(new Vector3f(p)));
		// CameraController.unprojectToCoIPlane at (300, 140) in 800 x 400.
		float ndcX = (2.0f * 300 / 800) - 1.0f;
		float ndcY = 1.0f - (2.0f * 140 / 400);
		Vector4f nearH = inverseViewProjection.transform(new Vector4f(ndcX, ndcY, -1.0f, 1.0f));
		vector4("mat.transformNear", 'T', nearH);
		vector4("mat.transformNearDivided", 'T', nearH.div(nearH.w));
		vector4("mat.transformAffine", 'E', affine.transform(new Vector4f(0.37f, -1.25f, 2.5f, 0.5f)));
		vector4("mat.transformTranslation", 'E', translation.transform(new Vector4f(0.37f, -1.25f, 2.5f, 0.5f)));
		vector4("mat.transformIdentity", 'E', identity.transform(new Vector4f(0.37f, -1.25f, 2.5f, 0.5f)));
		vector4("mat.transformInto", 'E', affine.transform(new Vector4f(0.37f, -1.25f, 2.5f, 0.5f), new Vector4f()));
		// DefaultRaycaster.update at (300, 140) in 800 x 400.
		Vector4f eyeCoords = projection.invert(new Matrix4f()).transform(new Vector4f(ndcX, ndcY, -1.0f, 1.0f));
		eyeCoords.z = -1.0f;
		eyeCoords.w = 0.0f;
		Vector4f worldCoords = view.invert(new Matrix4f()).transform(new Vector4f(eyeCoords));
		vector4("mat.rayWorld", 'T', worldCoords);
		vector("mat.positiveXOrthonormal", 'E', view.positiveX(new Vector3f()));
		vector("mat.positiveYOrthonormal", 'E', view.positiveY(new Vector3f()));
		vector("mat.positiveZOrthonormal", 'E', view.positiveZ(new Vector3f()));
		vector("mat.positiveXGeneric", 'E', affine.positiveX(new Vector3f()));
		vector("mat.positiveYGeneric", 'E', affine.positiveY(new Vector3f()));
		vector("mat.positiveZGeneric", 'E', affine.positiveZ(new Vector3f()));
		vector("mat.positiveXModel", 'T', model.positiveX(new Vector3f()));
		matrix3("mat.normalOrthonormal", 'E', view.normal(new Matrix3f()));
		matrix3("mat.normalAffine", 'E', affine.normal(new Matrix3f()));
		matrix3("mat.normalModel", 'T', model.normal(new Matrix3f()));
	}

	// --- printing --------------------------------------------------------------------------------------------------

	private static void scalar(String label, char kind, float value) {
		System.out.println(label + " " + kind + " " + hex(value) + " # " + value);
	}

	private static void bool(String label, boolean value) {
		System.out.println(label + " B " + value);
	}

	private static void vector(String label, char kind, Vector3f v) {
		print(label, kind, null, new float[] {v.x, v.y, v.z});
	}

	private static void vector4(String label, char kind, Vector4f v) {
		print(label, kind, null, new float[] {v.x, v.y, v.z, v.w});
	}

	private static void matrix(String label, char kind, Matrix4f m) {
		print(label, kind, "p=" + m.properties(), m.get(new float[16]));
	}

	private static void matrix3(String label, char kind, Matrix3f m) {
		print(label, kind, null, m.get(new float[9]));
	}

	private static void print(String label, char kind, String properties, float[] values) {
		StringBuilder line = new StringBuilder(label).append(' ').append(kind);
		if (properties != null) {
			line.append(' ').append(properties);
		}
		for (float value : values) {
			line.append(' ').append(hex(value));
		}
		line.append(" #");
		for (float value : values) {
			line.append(' ').append(value);
		}
		System.out.println(line);
	}

	private static String hex(float value) {
		return String.format("%08x", Float.floatToIntBits(value));
	}
}
