package analysis;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * The deterministic, compact JSON writer of tools/openrocket-analysis (see its README.md, "The tables").
 * <ul>
 * <li>Objects keep their insertion order ({@link LinkedHashMap}).</li>
 * <li>Finite doubles are written with {@link Double#toString(double)}, which reads back as the same double (as
 * tools/openrocket-goldens' Json writes them); NaN and the infinities, which JSON cannot hold, as the strings
 * {@code "NaN"}, {@code "Infinity"} and {@code "-Infinity"}. Integers ({@link Integer}, {@link Long}) as
 * integers.</li>
 * <li>Strings with every character outside printable ASCII escaped as {@code \}{@code uXXXX} (UTF-16 code units),
 * so the files are ASCII.</li>
 * <li>Layout: the top-level object has one key per line; a top-level value that is a list of objects or lists has
 * one element per line; everything else is written on one line, without spaces. Line ends are {@code \n}, and the
 * file ends with one.</li>
 * </ul>
 */
public final class AnalysisJson {

	private AnalysisJson() {
	}

	/** A new, insertion-ordered JSON object. */
	public static Map<String, Object> object() {
		return new LinkedHashMap<>();
	}

	/** A new JSON array. */
	public static List<Object> array() {
		return new ArrayList<>();
	}

	/** A JSON array of {@code values}. */
	public static List<Object> list(Object... values) {
		List<Object> list = new ArrayList<>(values.length);
		for (Object value : values) {
			list.add(value);
		}
		return list;
	}

	/** Writes the top-level object {@code root} to {@code file}. */
	public static void write(Path file, Map<String, Object> root) throws IOException {
		Files.createDirectories(file.getParent());
		Files.write(file, text(root).getBytes(StandardCharsets.UTF_8));
	}

	/** The text {@link #write} writes for {@code root}. */
	public static String text(Map<String, Object> root) {
		StringBuilder sb = new StringBuilder(1 << 16);
		sb.append("{\n");
		int i = 0;
		for (Map.Entry<String, Object> entry : root.entrySet()) {
			sb.append(' ');
			string(sb, entry.getKey());
			sb.append(": ");
			Object value = entry.getValue();
			if (value instanceof List<?> list && !list.isEmpty() && list.stream().allMatch(AnalysisJson::isComposite)) {
				sb.append("[\n");
				for (int j = 0; j < list.size(); j++) {
					sb.append("  ");
					compact(sb, list.get(j));
					sb.append(j + 1 < list.size() ? ",\n" : "\n");
				}
				sb.append(" ]");
			} else {
				compact(sb, value);
			}
			sb.append(++i < root.size() ? ",\n" : "\n");
		}
		sb.append("}\n");
		return sb.toString();
	}

	/** The JSON text of a double (see the class comment). */
	public static String number(double d) {
		if (Double.isNaN(d)) {
			return "\"NaN\"";
		}
		if (Double.isInfinite(d)) {
			return d > 0 ? "\"Infinity\"" : "\"-Infinity\"";
		}
		return Double.toString(d);
	}

	private static boolean isComposite(Object value) {
		return value instanceof Map || value instanceof List;
	}

	private static void compact(StringBuilder sb, Object value) {
		if (value == null) {
			sb.append("null");
		} else if (value instanceof Map<?, ?> map) {
			sb.append('{');
			boolean first = true;
			for (Map.Entry<?, ?> entry : map.entrySet()) {
				if (!first) {
					sb.append(',');
				}
				first = false;
				string(sb, (String) entry.getKey());
				sb.append(':');
				compact(sb, entry.getValue());
			}
			sb.append('}');
		} else if (value instanceof List<?> list) {
			sb.append('[');
			for (int i = 0; i < list.size(); i++) {
				if (i > 0) {
					sb.append(',');
				}
				compact(sb, list.get(i));
			}
			sb.append(']');
		} else if (value instanceof String s) {
			string(sb, s);
		} else if (value instanceof Double d) {
			sb.append(number(d));
		} else if (value instanceof Integer || value instanceof Long) {
			sb.append(value);
		} else if (value instanceof Boolean b) {
			sb.append(b ? "true" : "false");
		} else {
			throw new IllegalArgumentException("not a JSON value: " + value.getClass().getName());
		}
	}

	private static void string(StringBuilder sb, String s) {
		sb.append('"');
		for (int i = 0; i < s.length(); i++) {
			char c = s.charAt(i);
			switch (c) {
				case '"' -> sb.append("\\\"");
				case '\\' -> sb.append("\\\\");
				case '\n' -> sb.append("\\n");
				default -> {
					if (c < 0x20 || c > 0x7e) {
						sb.append(String.format("\\u%04x", (int) c));
					} else {
						sb.append(c);
					}
				}
			}
		}
		sb.append('"');
	}
}
