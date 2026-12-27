package interchange.rocksimexport;

import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;

/**
 * The switches of QtRocket's fixes of OpenRocket's RockSim export (tools/openrocket-interchange, the family
 * rocksim-export; fixes.py says what each one changes and edits the copies of OpenRocket's sources that ask
 * {@link #on}). In the copies' package, so that they need no import.
 * <p>
 * With every switch off the copies are OpenRocket's sources but for their package line, and write the bytes of
 * OpenRocket's own RockSimSaver, which the generator checks for every export.
 */
public final class RockSimExportFixes {

	/** The ids of the fixes, in fixes.py's order. */
	public static final List<String> IDS = List.of("stage-cg", "stage-count", "mass-object-location-mode",
			"shock-cord", "streamer-length", "forbidden-characters", "cluster-radial-place", "cluster-coupler-place",
			"launch-lug-angle");

	private static final Set<String> on = new LinkedHashSet<>();

	private RockSimExportFixes() {
	}

	/** Whether the fix {@code id} is applied. */
	public static boolean on(String id) {
		if (!IDS.contains(id)) {
			throw new IllegalArgumentException("no fix " + id);
		}
		return on.contains(id);
	}

	/** Applies exactly the fixes {@code ids}. */
	public static void set(Set<String> ids) {
		for (String id : ids) {
			if (!IDS.contains(id)) {
				throw new IllegalArgumentException("no fix " + id);
			}
		}
		on.clear();
		on.addAll(ids);
	}

	/** Every fix. */
	public static Set<String> all() {
		return new LinkedHashSet<>(IDS);
	}

	/** Every fix but {@code id}. */
	public static Set<String> allBut(String id) {
		Set<String> ids = all();
		if (!ids.remove(id)) {
			throw new IllegalArgumentException("no fix " + id);
		}
		return ids;
	}

	/**
	 * The text JAXB marshalled, as the export returns it: with the fix forbidden-characters, without the characters
	 * XML 1.0 does not allow in a document (those below U+0020 other than tab, line feed and carriage return, and
	 * the noncharacters U+FFFE and U+FFFF), which JAXB writes as they are. JAXB writes a carriage return of a text
	 * as a character reference, so the marshalled text holds none to keep or to lose.
	 */
	public static String marshalled(String text) {
		if (!on("forbidden-characters")) {
			return text;
		}
		StringBuilder kept = new StringBuilder(text.length());
		for (int i = 0; i < text.length(); i++) {
			char c = text.charAt(i);
			boolean forbidden = (c < 0x20 && c != '\t' && c != '\n' && c != '\r') || c == 0xfffe || c == 0xffff;
			if (!forbidden) {
				kept.append(c);
			}
		}
		return kept.toString();
	}
}
