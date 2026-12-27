package printgoldens;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import java.util.Map;

/**
 * The family's JSON layout: PrintJson's values (its numbers, its ASCII strings, its key order), with every object
 * or array whose compact text is at most 200 characters on one line, whatever it holds, so that a text, a line or a
 * box of a page is one line of its file; any other is written with one element per line, indented by two spaces per
 * level. Line ends are {@code \n}, and the file ends with one.
 */
final class ReportJson {

	private static final int INLINE_LIMIT = 200;

	private ReportJson() {
	}

	/** Writes {@code root} to {@code file}. */
	static void write(Path file, Object root) throws IOException {
		Files.createDirectories(file.getParent());
		Files.write(file, text(root).getBytes(StandardCharsets.UTF_8));
	}

	/** The text {@link #write} writes for {@code root}. */
	static String text(Object root) {
		StringBuilder sb = new StringBuilder(1 << 16);
		value(sb, root, 0);
		sb.append('\n');
		return sb.toString();
	}

	private static void indent(StringBuilder sb, int level) {
		for (int i = 0; i < level; i++) {
			sb.append("  ");
		}
	}

	private static void value(StringBuilder sb, Object value, int level) {
		if (value instanceof Map<?, ?> map && !map.isEmpty() && !fits(value)) {
			sb.append("{\n");
			int i = 0;
			for (Map.Entry<?, ?> entry : map.entrySet()) {
				indent(sb, level + 1);
				sb.append(PrintJson.compact((String) entry.getKey())).append(": ");
				value(sb, entry.getValue(), level + 1);
				sb.append(++i < map.size() ? ",\n" : "\n");
			}
			indent(sb, level);
			sb.append('}');
		} else if (value instanceof List<?> list && !list.isEmpty() && !fits(value)) {
			sb.append("[\n");
			for (int i = 0; i < list.size(); i++) {
				indent(sb, level + 1);
				value(sb, list.get(i), level + 1);
				sb.append(i + 1 < list.size() ? ",\n" : "\n");
			}
			indent(sb, level);
			sb.append(']');
		} else {
			sb.append(PrintJson.compact(value));
		}
	}

	/** Whether the compact text of {@code value} is short enough for one line. */
	private static boolean fits(Object value) {
		// The estimate first: the compact text of a whole file is not made at every level.
		return size(value, 2 * INLINE_LIMIT) <= 2 * INLINE_LIMIT
				&& PrintJson.compact(value).length() <= INLINE_LIMIT;
	}

	/** About the length of the compact text of {@code value}, or some number above {@code limit} when it is longer. */
	private static int size(Object value, int limit) {
		if (value instanceof Map<?, ?> map) {
			int total = 2;
			for (Map.Entry<?, ?> entry : map.entrySet()) {
				total += PrintJson.compact((String) entry.getKey()).length() + 2 + size(entry.getValue(), limit - total);
				if (total > limit) {
					return total;
				}
			}
			return total;
		}
		if (value instanceof List<?> list) {
			int total = 2;
			for (Object element : list) {
				total += 1 + size(element, limit - total);
				if (total > limit) {
					return total;
				}
			}
			return total;
		}
		return PrintJson.compact(value).length();
	}
}
