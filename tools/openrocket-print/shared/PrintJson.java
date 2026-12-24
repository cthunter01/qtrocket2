package printgoldens;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * The deterministic JSON writer of tools/openrocket-print (its README.md, "The files").
 * <ul>
 * <li>Objects keep their insertion order ({@link LinkedHashMap}).</li>
 * <li>Finite doubles are written with {@link Double#toString(double)}, which reads back as the same double; NaN and
 * the infinities, which JSON cannot hold, as the strings {@code "NaN"}, {@code "Infinity"} and {@code "-Infinity"}.
 * Integers ({@link Integer}, {@link Long}) as integers.</li>
 * <li>Strings with every character outside printable ASCII escaped as {@code \}{@code uXXXX} (UTF-16 code units),
 * so the files are ASCII.</li>
 * <li>Layout: an object or array whose elements are all scalars and whose text is at most 100 characters is written
 * on one line, without spaces; any other is written with one element per line, indented by two spaces per level.
 * Line ends are {@code \n}, and the file ends with one.</li>
 * </ul>
 */
public final class PrintJson {

	private static final int INLINE_LIMIT = 100;

	private PrintJson() {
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

	/** Writes {@code root} to {@code file}. */
	public static void write(Path file, Object root) throws IOException {
		Files.createDirectories(file.getParent());
		Files.write(file, text(root).getBytes(StandardCharsets.UTF_8));
	}

	/** The text {@link #write} writes for {@code root}. */
	public static String text(Object root) {
		StringBuilder sb = new StringBuilder(1 << 16);
		value(sb, root, 0);
		sb.append('\n');
		return sb.toString();
	}

	/** The compact text of {@code value} (one line, no spaces): what the files hold for a scalar. */
	public static String compact(Object value) {
		StringBuilder sb = new StringBuilder();
		compact(sb, value);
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

	private static boolean inline(Object value) {
		if (value instanceof Map<?, ?> map) {
			if (map.values().stream().anyMatch(PrintJson::isComposite)) {
				return false;
			}
		} else if (value instanceof List<?> list) {
			if (list.stream().anyMatch(PrintJson::isComposite)) {
				return false;
			}
		} else {
			return true;
		}
		return compact(value).length() <= INLINE_LIMIT;
	}

	private static void indent(StringBuilder sb, int level) {
		for (int i = 0; i < level; i++) {
			sb.append("  ");
		}
	}

	private static void value(StringBuilder sb, Object value, int level) {
		if (inline(value)) {
			compact(sb, value);
		} else if (value instanceof Map<?, ?> map) {
			sb.append("{\n");
			int i = 0;
			for (Map.Entry<?, ?> entry : map.entrySet()) {
				indent(sb, level + 1);
				string(sb, (String) entry.getKey());
				sb.append(": ");
				value(sb, entry.getValue(), level + 1);
				sb.append(++i < map.size() ? ",\n" : "\n");
			}
			indent(sb, level);
			sb.append('}');
		} else {
			List<?> list = (List<?>) value;
			sb.append("[\n");
			for (int i = 0; i < list.size(); i++) {
				indent(sb, level + 1);
				value(sb, list.get(i), level + 1);
				sb.append(i + 1 < list.size() ? ",\n" : "\n");
			}
			indent(sb, level);
			sb.append(']');
		}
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
		} else if (value instanceof Float f) {
			sb.append(number(f.doubleValue()));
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
