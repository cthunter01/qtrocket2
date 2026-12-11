package probe;

import java.math.BigDecimal;
import java.math.RoundingMode;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.text.DecimalFormat;
import java.text.DecimalFormatSymbols;
import java.text.NumberFormat;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * Milestone 7 run 1, part K2: java.text.DecimalFormat's grouping, which QtRocket's util/DecimalFormat ports for
 * the pattern "#,##0.###" (NumberFormat.getNumberInstance(Locale.US): the numbers of the Monte Carlo landing
 * chart's tool tips, JFreeChart's StandardXYToolTipGenerator, and of the Stop Simulation configurator). Plain JDK
 * 17, no OpenRocket class:
 * <ul>
 * <li>NUMBER_INSTANCE: what NumberFormat.getNumberInstance(Locale.US) is (its class, pattern, digit counts,
 * grouping and rounding mode);</li>
 * <li>PATTERN: for patterns with grouping separators (and a few without), what DecimalFormat (with the symbols of
 * Locale.US) reads from them: toPattern(), the grouping size and whether grouping is used, the digit counts, or
 * the exception Java throws for the pattern;</li>
 * <li>FORMAT: what each pattern Java reads makes of a list of doubles, and what the number instance makes of
 * them;</li>
 * <li>FAST: the values that tell JDK 17's fast path of DecimalFormat.format(double) (exact rounding of the double)
 * from its general one (rounding the digits of Double.toString, where 5.0E-4 has the digits "50": a tie), for
 * patterns that might take it;</li>
 * <li>DIGEST: the SHA-256 of what a pattern makes of 25000 doubles drawn by SplitMix64 (seed 20261211; a fifth of
 * magnitudes 10^-6 to 10^9, a fifth near the ties of 3 decimals, a fifth near those of 2, a fifth below 10^-3, a
 * fifth of one digit times 10^-3 to 10^-6; see values()), each text followed by a line feed, which
 * DecimalFormatTests computes the same way;</li>
 * <li>CORRECT_ROUNDING: how many of those doubles a pattern formats otherwise than their exact values (BigDecimal)
 * rounded half to even, with the first few.</li>
 * </ul>
 * The texts are printed with every character outside printable ASCII as a Java escape (\\uXXXX).
 */
public class DecimalFormatGroupingProbe {

	public static void main(String[] args) {
		NumberFormat instance = NumberFormat.getNumberInstance(Locale.US);
		if (instance instanceof DecimalFormat) {
			DecimalFormat df = (DecimalFormat) instance;
			System.out.println("NUMBER_INSTANCE class=" + df.getClass().getName() + " pattern=" + escape(df.toPattern())
					+ " " + describe(df) + " rounding=" + df.getRoundingMode());
		} else {
			System.out.println("NUMBER_INSTANCE class=" + instance.getClass().getName());
		}

		List<String> patterns = new ArrayList<>(List.of(
				"#,##0.###", "#,##0", "#,##0.00", "#,##0.0#", "#,###.##", "0,000", "00,000.0", "#,##,###,####",
				"######,####", "##,####,####", "#,#", "#,##", "##,#0", "#,#,#", ",##0", "#,##0,", "#,##0,.0", ",",
				"#,", "0,", ",0", "#,##0.", "#,##0.###E0", "#,##0E0", "##,##0.##E0", "0.#,#", "0.0,", "#,##0;(#,##0)",
				"#,##0%", "0.###", "#"));
		patterns.add("#," + "#".repeat(126) + "0");
		patterns.add("#," + "#".repeat(127) + "0");
		patterns.add("#," + "#".repeat(128) + "0");
		List<DecimalFormat> formats = new ArrayList<>();
		List<String> readPatterns = new ArrayList<>();
		for (String pattern : patterns) {
			try {
				DecimalFormat df = new DecimalFormat(pattern, DecimalFormatSymbols.getInstance(Locale.US));
				System.out.println("PATTERN " + escape(pattern) + " -> " + escape(df.toPattern()) + " " + describe(df));
				formats.add(df);
				readPatterns.add(pattern);
			} catch (RuntimeException e) {
				System.out.println("PATTERN " + escape(pattern) + " -> ERROR " + e.getClass().getName() + ": "
						+ escape(String.valueOf(e.getMessage())));
			}
		}

		double[] values = {
				0.0, -0.0, 0.5, 1, 7, 12, 123, 999, 1000, 1234, 9999, 12345, 99999, 123456, 999999, 1000000, 1234567,
				12345678, 123456789, 1234567890, 12345678901.0, -1234.5, 1234.5, 1234.5678, 1234.5675, 1234.5665,
				999.9995, 999.9994, 999999.9996, 9999.9999, 100000.0005, 0.0001234, 0.0005, 0.0015, 0.12345, 12.3456789,
				1234567.891, -0.0004, -1234567.891, 1e15, 1e20, 1e23, Math.scalb(1.0, 69), 9.223372036854775807e18,
				Double.MAX_VALUE, Double.MIN_VALUE, Double.NaN, Double.POSITIVE_INFINITY, Double.NEGATIVE_INFINITY };
		for (int i = 0; i < formats.size(); i++) {
			String pattern = readPatterns.get(i);
			if (pattern.length() > 20) {
				continue;
			}
			for (double value : values) {
				System.out.println("FORMAT " + escape(pattern) + " " + value + " -> " + escape(formats.get(i).format(value)));
			}
		}
		for (double value : values) {
			System.out.println("FORMAT NUMBER_INSTANCE " + value + " -> " + escape(instance.format(value)));
		}

		for (String pattern : List.of("#,##0.###", "#,###.###", "##,##0.###", "0,000.###", "#,####.###", "#,##0.0##",
				"#,##0.####", "#,##0.##", "#,##0.00", "0.###")) {
			DecimalFormat df = new DecimalFormat(pattern, DecimalFormatSymbols.getInstance(Locale.US));
			for (double value : new double[] { 5.0E-4, -5.0E-4, 5.0E-5, 0.005, 2147483646.0005, 2147483647.0005 }) {
				System.out.println("FAST " + escape(pattern) + " " + value + " -> " + escape(df.format(value)));
			}
		}

		double[] drawn = values();
		for (String pattern : List.of("#,##0.###", "#,##0.00", "#,##0", "00,000.0", "0.###")) {
			DecimalFormat df = new DecimalFormat(pattern, DecimalFormatSymbols.getInstance(Locale.US));
			StringBuilder texts = new StringBuilder();
			List<String> mismatches = new ArrayList<>();
			for (double value : drawn) {
				String text = df.format(value);
				texts.append(text).append('\n');
				String exact = df.format(new BigDecimal(value));
				if (value < 0 || (value == 0 && 1 / value < 0)) {
					exact = exact.startsWith("-") ? exact : "-" + exact;
				}
				if (!text.equals(exact)) {
					mismatches.add(value + " " + text + " (exact " + exact + ")");
				}
			}
			System.out.println("DIGEST " + escape(pattern) + " " + drawn.length + " " + sha256(texts.toString()));
			System.out.println("CORRECT_ROUNDING " + escape(pattern) + " mismatches=" + mismatches.size() + " first="
					+ String.join("; ", mismatches.subList(0, Math.min(5, mismatches.size()))));
		}
	}

	/** SplitMix64 (the constants of Vigna's splitmix64.c), as QtRocket's util/GaussianRandom.nextBits(). */
	private static long state;

	private static long nextBits() {
		state += 0x9e3779b97f4a7c15L;
		long z = state;
		z = (z ^ (z >>> 30)) * 0xbf58476d1ce4e5b9L;
		z = (z ^ (z >>> 27)) * 0x94d049bb133111ebL;
		return z ^ (z >>> 31);
	}

	private static final double[] POWERS = { 1e-6, 1e-5, 1e-4, 1e-3, 1e-2, 1e-1, 1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6,
			1e7, 1e8, 1e9 };

	/** The value @p value moved by @p steps units in the last place (up for a positive count). */
	private static double nudged(double value, int steps) {
		double result = value;
		for (int i = 0; i < steps; i++) {
			result = Math.nextUp(result);
		}
		for (int i = 0; i > steps; i--) {
			result = Math.nextDown(result);
		}
		return result;
	}

	/**
	 * The drawn doubles: for each, 64 bits b; by the index modulo 5, the next double of the generator (the upper 53
	 * bits of the next 64 times 2^-53) times 10^(b & 15 - 6); (b >>> 33 + 0.5) / 1000 moved by (b & 7) - 3 units in
	 * the last place; the same over 100; (b >>> 54 + 0.5) / 1e6 moved alike; 1 + (b >>> 60) % 9 over 10^(3 + (b >>>
	 * 56 & 3)); negative when bit 32 of b is set.
	 */
	private static double[] values() {
		state = 20261211L;
		double[] values = new double[25000];
		for (int i = 0; i < values.length; i++) {
			long bits = nextBits();
			int steps = (int) (bits & 7) - 3;
			double value;
			switch (i % 5) {
				case 0:
					value = ((nextBits() >>> 11) * 0x1.0p-53) * POWERS[(int) (bits & 15)];
					break;
				case 1:
					value = nudged(((bits >>> 33) + 0.5) / 1000.0, steps);
					break;
				case 2:
					value = nudged(((bits >>> 33) + 0.5) / 100.0, steps);
					break;
				case 3:
					value = nudged(((bits >>> 54) + 0.5) / 1e6, steps);
					break;
				default:
					value = (1 + (bits >>> 60) % 9) / POWERS[(int) (9 + ((bits >>> 56) & 3))];
					break;
			}
			values[i] = ((bits >>> 32) & 1) != 0 ? -value : value;
		}
		return values;
	}

	private static String sha256(String text) {
		try {
			byte[] digest = MessageDigest.getInstance("SHA-256").digest(text.getBytes(StandardCharsets.UTF_8));
			StringBuilder hex = new StringBuilder();
			for (byte b : digest) {
				hex.append(String.format("%02x", b & 0xff));
			}
			return hex.toString();
		} catch (java.security.NoSuchAlgorithmException e) {
			throw new IllegalStateException(e);
		}
	}

	private static String describe(DecimalFormat df) {
		return "grouping=" + df.getGroupingSize() + " used=" + df.isGroupingUsed() + " int=" + df.getMinimumIntegerDigits()
				+ ".." + df.getMaximumIntegerDigits() + " fraction=" + df.getMinimumFractionDigits() + ".."
				+ df.getMaximumFractionDigits() + " shown=" + df.isDecimalSeparatorAlwaysShown();
	}

	private static String escape(String text) {
		StringBuilder out = new StringBuilder();
		for (char c : text.toCharArray()) {
			if (c >= 0x20 && c < 0x7f) {
				out.append(c);
			} else {
				out.append(String.format("\\u%04X", (int) c));
			}
		}
		return out.toString();
	}
}
