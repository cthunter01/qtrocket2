package probe;

import java.math.BigDecimal;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.TreeMap;

/**
 * The JSON of the gui-pins families of Milestone 6 (figure3d-meshes, figure3d-materials), written in one fixed form so
 * that two runs give the same bytes and the generators (gen_figure3d_mesh_pins.py, gen_figure3d_material_pins.py) pass
 * every number through as the probe wrote it: objects with their keys sorted (String.compareTo, the code point order
 * Python's sorted() uses), no spaces, strings with every character outside printable ASCII escaped, and numbers in the
 * forms of {@link #f32(float)}, {@link #f64(double)} and the integers' decimal digits. (Written for figure3d-meshes,
 * Milestone 6 run 1 part N1; moved here for figure3d-materials, part N2.)
 */
final class CanonicalJson {

	private CanonicalJson() {
	}

	/** A number already written in its JSON form. */
	record Num(String text) {
	}

	/** A new object, whose keys {@link #write} sorts. */
	static Map<String, Object> object() {
		return new TreeMap<>();
	}

	/** The JSON of a NaN: the string "NaN" (OpenRocket's meshes hold NaN normals; an infinity is refused). */
	static final Num NAN = new Num("\"NaN\"");

	/**
	 * A float in the shortest decimal that reads back as the same float both directly (Float.parseFloat) and through
	 * a double ((float) Double.parseDouble: nine significant digits at most but where the double would cross the
	 * middle between two floats), in {@link #decimal}'s notation; 0 for both zeros, {@link #NAN} for a NaN. An
	 * infinity is refused.
	 */
	static Num f32(float value) {
		if (Float.isNaN(value)) {
			return NAN;
		}
		if (Float.isInfinite(value)) {
			throw new IllegalArgumentException("not a finite float: " + value);
		}
		if (value == 0.0f) {
			return new Num("0");
		}
		// A reader that parses the decimal as a double first (nlohmann::json) and rounds that to a float must get the
		// same float: the decimal must not lie so near the middle between two floats that the double crosses it.
		for (int digits = 1; digits <= 17; digits++) {
			String text = String.format(Locale.ROOT, "%." + (digits - 1) + "e", (double) value);
			if (Float.parseFloat(text) == value && (float) Double.parseDouble(text) == value) {
				return new Num(decimal(new BigDecimal(text)));
			}
		}
		throw new IllegalStateException("no decimal of seventeen digits reads back as " + value);
	}

	/**
	 * A double rounded to eight significant digits (Formatter's %.7e, half up), in {@link #decimal}'s notation;
	 * {@link #NAN} for a NaN. An infinity is refused.
	 */
	static Num f64(double value) {
		if (Double.isNaN(value)) {
			return NAN;
		}
		if (Double.isInfinite(value)) {
			throw new IllegalArgumentException("not a finite double: " + value);
		}
		if (value == 0.0) {
			return new Num("0");
		}
		return new Num(decimal(new BigDecimal(String.format(Locale.ROOT, "%.7e", value))));
	}

	/** An integer. */
	static Num integer(long value) {
		return new Num(Long.toString(value));
	}

	/**
	 * A nonzero decimal without trailing zeros: plain (0.0125, 20, -3.5) when its leading digit's exponent lies in
	 * -4 .. 6, else one digit, the others after a point, and the exponent (1.5e-7, -2.25e+8 is written -2.25e8).
	 */
	static String decimal(BigDecimal value) {
		BigDecimal stripped = value.stripTrailingZeros();
		int exponent = stripped.precision() - stripped.scale() - 1;
		if (exponent >= -4 && exponent <= 6) {
			return stripped.toPlainString();
		}
		String digits = stripped.unscaledValue().abs().toString();
		StringBuilder text = new StringBuilder();
		if (stripped.signum() < 0) {
			text.append('-');
		}
		text.append(digits.charAt(0));
		if (digits.length() > 1) {
			text.append('.').append(digits, 1, digits.length());
		}
		return text.append('e').append(exponent).toString();
	}

	/** @p value as JSON: a Map (keys sorted), a List or an array of Objects, a Num, an Integer or Long, a String, a
	 * Boolean, or null. */
	static String write(Object value) {
		StringBuilder out = new StringBuilder();
		write(out, value);
		return out.toString();
	}

	private static void write(StringBuilder out, Object value) {
		if (value == null) {
			out.append("null");
		} else if (value instanceof Num number) {
			out.append(number.text());
		} else if (value instanceof Integer || value instanceof Long) {
			out.append(value);
		} else if (value instanceof Boolean) {
			out.append(value);
		} else if (value instanceof String text) {
			string(out, text);
		} else if (value instanceof Map<?, ?> map) {
			TreeMap<String, Object> sorted = new TreeMap<>();
			for (Map.Entry<?, ?> entry : map.entrySet()) {
				sorted.put((String) entry.getKey(), entry.getValue());
			}
			out.append('{');
			boolean first = true;
			for (Map.Entry<String, Object> entry : sorted.entrySet()) {
				if (!first) {
					out.append(',');
				}
				first = false;
				string(out, entry.getKey());
				out.append(':');
				write(out, entry.getValue());
			}
			out.append('}');
		} else if (value instanceof List<?> list) {
			out.append('[');
			for (int i = 0; i < list.size(); i++) {
				if (i > 0) {
					out.append(',');
				}
				write(out, list.get(i));
			}
			out.append(']');
		} else {
			throw new IllegalArgumentException("cannot write " + value.getClass());
		}
	}

	private static void string(StringBuilder out, String text) {
		out.append('"');
		for (int i = 0; i < text.length(); i++) {
			char c = text.charAt(i);
			if (c == '"' || c == '\\') {
				out.append('\\').append(c);
			} else if (c < 0x20 || c > 0x7e) {
				out.append(String.format(Locale.ROOT, "\\u%04x", (int) c));
			} else {
				out.append(c);
			}
		}
		out.append('"');
	}
}
