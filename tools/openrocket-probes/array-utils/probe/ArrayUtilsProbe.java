package probe;

import java.util.StringJoiner;

import info.openrocket.core.util.ArrayUtils;

/**
 * Milestone 7 run 1, part X2: what OpenRocket's info.openrocket.core.util.ArrayUtils computes, the statistics and
 * ranges behind the functions of its custom expressions (mean, min, max, var, stdev, rms, trapz, tnear and the samples
 * of a range expression): range() with its "x = x + step" accumulation, its empty results and the sizes its (int) cast
 * makes of a huge count (an OutOfMemoryError beyond what the heap holds, at -Xmx2g as run.sh starts it); the NaN rules of
 * the statistics (mean and variance skip NaN, max and min propagate it as Math.max and Math.min do, with their signed
 * zeros); the order of every sum; trapz() and tnear() on degenerate inputs. Headless; no window, no services.
 *
 * Each RANGE line prints the arguments, then the length and the values (or only the length and the last value for a long
 * one), or THROWS and the error's class and message. Each STATS line prints an array, then mean, max, min, variance,
 * stdev and rms; each TRAPZ and TNEAR line its arguments and the result. A double prints as Double.toString, a result
 * also with its raw bits in hex unless it is NaN. tests/core/util/ArrayUtilsTests.cpp pins what it prints by hand.
 */
public final class ArrayUtilsProbe {

	public static void main(String[] args) {
		System.out.println("java " + System.getProperty("java.version"));
		ranges();
		statistics();
		trapz();
		tnear();
	}

	private static String bits(double d) {
		if (Double.isNaN(d)) {
			return "NaN";
		}
		return d + " 0x" + Long.toHexString(Double.doubleToRawLongBits(d));
	}

	private static String list(double[] values) {
		StringJoiner joiner = new StringJoiner(", ", "[", "]");
		for (double v : values) {
			joiner.add(Double.toString(v));
		}
		return joiner.toString();
	}

	// --- range ------------------------------------------------------------------------------------------------------

	private static void range(double start, double stop, double step) {
		String head = "RANGE " + start + " " + stop + " " + step + ": ";
		try {
			double[] values = ArrayUtils.range(start, stop, step);
			if (values.length > 64) {
				System.out.println(head + values.length + " last " + bits(values[values.length - 1]));
			} else {
				System.out.println(head + values.length + " " + list(values));
			}
		} catch (Throwable e) {
			System.out.println(head + "THROWS " + e.getClass().getName() + ": " + e.getMessage());
		}
	}

	private static void ranges() {
		// ArrayUtilsTest's
		range(0.0, 0.0, 1.0);
		range(0.0, 0.5, 1.0);
		range(0.0, 1.0, 0.5);
		range(0.0, 1.0, 0.4);
		range(0.0, 10.0, 0.5);
		range(0.0, 10.0, 20.0);
		range(-1.0, 1.0, 0.25);
		range(5.0, 0.0, 0.05);
		range(1.0e9, 5.0, 0.05);
		range(0.0, 10.0, 0.0);
		range(0.0, 10.0, -1.0);
		range(Double.NaN, 10.0, 1.0);
		range(0.0, Double.NaN, 1.0);
		// the accumulation and the multiple of the step at or below the stop
		range(0.0, 1.0, 0.1);
		range(0.1, 0.7, 0.1);
		range(0.0, 0.3, 0.1);
		range(1.0, 2.0, 0.05);
		range(1.0e16, 1.0e16 + 2.0, 1.0);
		range(-0.0, 1.0, 0.5);
		range(0.0, 0.0, 0.05);
		// the step and the bounds at their limits
		range(0.0, 10.0, Double.NaN);
		range(0.0, 10.0, Double.POSITIVE_INFINITY);
		range(Double.POSITIVE_INFINITY, Double.POSITIVE_INFINITY, 1.0);
		range(Double.NEGATIVE_INFINITY, Double.NEGATIVE_INFINITY, 1.0);
		range(0.0, 1.0e-300, 1.0e300);
		range(0.0, 10.0, Double.MIN_VALUE);
		// the sizes: 2^24 samples and one more, then counts beyond the heap and beyond (int)
		range(0.0, 16777215.0, 1.0);
		range(0.0, 16777216.0, 1.0);
		range(0.0, 1.0e9, 1.0);
		range(0.0, 3.0e9, 1.0);
		range(0.0, Double.POSITIVE_INFINITY, 1.0);
		range(Double.NEGATIVE_INFINITY, 0.0, 1.0);
		range(0.0, 1.0e300, 1.0e-300);
		range(-1.0e308, 1.0e308, 1.0);
	}

	// --- the statistics ---------------------------------------------------------------------------------------------

	private static void stats(double... values) {
		System.out.println("STATS " + list(values) + ": mean " + bits(ArrayUtils.mean(values)) + "; max "
				+ bits(ArrayUtils.max(values)) + "; min " + bits(ArrayUtils.min(values)) + "; variance "
				+ bits(ArrayUtils.variance(values)) + "; stdev " + bits(ArrayUtils.stdev(values)) + "; rms "
				+ bits(ArrayUtils.rms(values)));
	}

	private static void statistics() {
		// ArrayUtilsTest's
		stats(1.0, 2.0, 3.0, 4.0);
		stats(1.0, Double.NaN, 3.0);
		stats();
		// NaN
		stats(Double.NaN);
		stats(Double.NaN, Double.NaN);
		stats(Double.NaN, 1.0, 2.0);
		stats(1.0, Double.NaN, 2.0);
		stats(1.0, 2.0, Double.NaN);
		// the order of the sums
		stats(0.1, 0.2, 0.3);
		stats(0.3, 0.2, 0.1);
		stats(1.0e16, 1.0, -1.0e16);
		stats(0.05, 0.1, 0.15, 0.2, 0.25, 0.3, 0.35);
		stats(3.0, -1.5, 7.25, 2.0, -0.5);
		// signed zeros
		stats(-0.0, 0.0);
		stats(0.0, -0.0);
		stats(-0.0);
		stats(-0.0, -0.0);
		// one value; infinities and overflow
		stats(2.5);
		stats(Double.POSITIVE_INFINITY, Double.NEGATIVE_INFINITY);
		stats(Double.POSITIVE_INFINITY, 1.0);
		stats(1.0e308, 1.0e308);
		stats(1.0e200, 1.0e200);
	}

	// --- trapz ------------------------------------------------------------------------------------------------------

	private static void trapz(double dt, double... y) {
		System.out.println("TRAPZ " + list(y) + " " + dt + ": " + bits(ArrayUtils.trapz(y, dt)));
	}

	private static void trapz() {
		// ArrayUtilsTest's
		trapz(0.0, 0.0, 1.0, 2.0, 3.0);
		trapz(1.0, 0.0, 1.0, 2.0, 3.0);
		trapz(1.0, 0.0, Double.NaN, 2.0);
		trapz(1.0, 1.0);
		trapz(-1.0, 1.0, 2.0);
		// more
		trapz(1.0);
		trapz(Double.NaN, 1.0, 2.0);
		trapz(Double.POSITIVE_INFINITY, 1.0, 2.0, 3.0);
		trapz(-0.0, 1.0, 2.0);
		trapz(0.05, 0.1, 0.2, 0.3, 0.4);
		trapz(0.01, 0.3, 0.2, 0.1, 0.7);
		trapz(1.0, Double.POSITIVE_INFINITY, Double.NEGATIVE_INFINITY, 1.0);
		trapz(1.0, Double.NaN, Double.NaN);
		trapz(0.1, 1.0e308, 1.0e308);
		// (sum * 0.5) * dt: half the smallest subnormal rounds to zero before dt multiplies it
		trapz(4.0, Double.MIN_VALUE, 0.0);
	}

	// --- tnear ------------------------------------------------------------------------------------------------------

	private static void tnear(double[] range, double near, double start, double step) {
		System.out.println("TNEAR " + list(range) + " " + near + " " + start + " " + step + ": "
				+ bits(ArrayUtils.tnear(range, near, start, step)));
	}

	private static void tnear() {
		// ArrayUtilsTest's (with the two cases it comments out)
		double[] single = ArrayUtils.range(0.0, 10.0, 20.0);
		tnear(single, 3.1, 0.0, 2.0);
		tnear(single, -1.0, 0.0, 2.0);
		tnear(single, 9.9, 0.0, 2.0);
		tnear(single, 100, 0.0, 2.0);
		// more
		tnear(new double[] { 1.0, 5.0, 3.0, 5.0 }, 5.0, 0.0, 1.0);
		tnear(new double[] { 4.0, 3.0, 2.0 }, 2.4, 1.0, 0.5);
		tnear(new double[] { 1.0, 3.0 }, 2.0, 0.0, 1.0);
		tnear(new double[] { Double.NaN, 2.0 }, 2.0, 0.0, 1.0);
		tnear(new double[] { 1.0, 2.0 }, Double.NaN, 0.5, 1.0);
		tnear(new double[] {}, 1.0, 0.5, 1.0);
		tnear(new double[] { 1.0, 2.0 }, 2.0, 0.0, Double.NaN);
		tnear(new double[] {}, 1.0, 0.0, Double.POSITIVE_INFINITY);
		tnear(new double[] { 1.0, 2.0 }, Double.POSITIVE_INFINITY, 3.0, 1.0);
		tnear(new double[] { 0.1, 0.2, 0.30000000000000004 }, 0.3, 0.1, 0.1);
		tnear(new double[] { 5.0, 6.0, 7.0 }, 7.0, -0.0, 0.25);
	}
}
