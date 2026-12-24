package printgoldens;

import java.util.Set;
import java.util.TreeSet;

/**
 * The switches of QtRocket's fixes of OpenRocket's printing bugs (the family's {@code fixes.py}: each fix is an edit
 * of a copy of OpenRocket's source behind {@code PrintFixes.on("<bug>")}, or a branch of the family's own driver
 * code). With every switch off, the copies and the driver are OpenRocket's code; the generator runs them with every
 * switch off (OpenRocket's output), with each switch alone (which fix changes what) and with every switch on
 * (QtRocket's output, the golden data).
 */
public final class PrintFixes {

	private static final Set<String> ON = new TreeSet<>();

	private PrintFixes() {
	}

	/** Whether the fix of OpenRocket bug {@code bug} is on. */
	public static boolean on(String bug) {
		return ON.contains(bug);
	}

	/** Turns on exactly the fixes {@code bugs} (none: OpenRocket's own code). */
	public static void set(Set<String> bugs) {
		ON.clear();
		ON.addAll(bugs);
	}

	/** The fixes that are on, in order. */
	public static Set<String> current() {
		return new TreeSet<>(ON);
	}
}
