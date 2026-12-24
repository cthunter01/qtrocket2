package probe;

import java.awt.geom.AffineTransform;
import java.awt.geom.Point2D;

/**
 * java.awt.geom.AffineTransform's translate() and rotate() sequences, as Graphics2D applies them to the print
 * templates (Milestone 8 run 1, part P2): each transform's six terms (getMatrix(): scaleX, shearY, shearX, scaleY,
 * translateX, translateY) and the points it maps, Double.toString. tests/core/figure/AffineTransform2DTests.cpp pins
 * what it prints.
 */
public class AffineTransformProbe {

	static String m(AffineTransform t) {
		double[] f = new double[6];
		t.getMatrix(f);
		StringBuilder b = new StringBuilder();
		for (double d : f) {
			b.append(Double.toString(d)).append(' ');
		}
		return b.append("type=").append(t.getType()).toString();
	}

	static String p(AffineTransform t, double x, double y) {
		Point2D r = t.transform(new Point2D.Double(x, y), null);
		return Double.toString(r.getX()) + "," + Double.toString(r.getY());
	}

	public static void main(String[] a) {
		// 1. The transition "normal boattail" at offset (21, 21): the alignment marks and what follows.
		float theta = 53.40256f;
		AffineTransform t = new AffineTransform();
		t.translate(21, 21);
		System.out.println("1a " + m(t));
		t.translate(382, 35);
		t.rotate(Math.toRadians(-theta));
		System.out.println("1b " + m(t) + " p=" + p(t, -346f, 0f) + " " + p(t, -346f, -8f));
		t.rotate(Math.toRadians(theta));
		System.out.println("1c " + m(t));
		t.translate(-382, -35);
		System.out.println("1d " + m(t) + " p=" + p(t, 0f, 35f) + " " + p(t, 144f, 35f));
		// 2. Quadrant rotations on a translation.
		AffineTransform q = new AffineTransform();
		q.translate(57.5, 21);
		q.rotate(Math.PI / 2);
		System.out.println("2a " + m(q) + " p=" + p(q, 3.25, -7.5));
		q.rotate(-Math.PI / 2);
		System.out.println("2b " + m(q));
		q.rotate(Math.PI);
		System.out.println("2c " + m(q) + " p=" + p(q, 3.25, -7.5));
		q.rotate(Math.PI);
		System.out.println("2d " + m(q));
		// 3. Translations of a rotated transform, and back to the identity.
		AffineTransform r = new AffineTransform();
		r.rotate(Math.toRadians(30));
		System.out.println("3a " + m(r));
		r.translate(10, -4);
		System.out.println("3b " + m(r) + " p=" + p(r, 1, 2));
		r.translate(-10, 4);
		System.out.println("3c " + m(r));
		AffineTransform s = new AffineTransform();
		s.translate(5, 0);
		s.translate(-5, 0);
		System.out.println("3d " + m(s));
		s.rotate(Math.PI / 2);
		System.out.println("3e " + m(s));
		s.translate(2, 3);
		System.out.println("3f " + m(s) + " p=" + p(s, 1, 2));
		s.rotate(0.0);
		System.out.println("3g " + m(s));
		// 4. A rotation that its inverse does not undo exactly (v1.6-boosted-dart.ork's first transition).
		float theta4 = 8.997189f;
		AffineTransform u = new AffineTransform();
		u.translate(2254, 35);
		u.rotate(Math.toRadians(-theta4));
		System.out.println("4a " + m(u) + " p=" + p(u, -2233f, 0f));
		u.rotate(Math.toRadians(theta4));
		System.out.println("4b " + m(u));
		u.translate(-2254, -35);
		System.out.println("4c " + m(u) + " p=" + p(u, 0f, 35f) + " " + p(u, 35f, 0f));
	}
}
