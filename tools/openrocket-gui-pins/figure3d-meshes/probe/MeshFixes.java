package probe;

import java.util.Collection;
import java.util.HashSet;
import java.util.Set;

/**
 * The switches of QtRocket's fixes in the copies of OpenRocket's geometry sources that figure3d-meshes/fixes.py
 * patches (package probe.fixed): each fix's code runs where {@link #on(String)} answers true for its id (a bug
 * number, "104" to "114", or the decision "O-M6-13"). The probe sets them before each build: none (the copies then
 * build exactly Java's meshes, which the probe checks), all (QtRocket's meshes), or one at a time (which values each
 * fix changes).
 */
public final class MeshFixes {

	private static final Set<String> ENABLED = new HashSet<>();

	private MeshFixes() {
	}

	/** Whether the fix @p id is on. */
	public static boolean on(String id) {
		return ENABLED.contains(id);
	}

	/** Turns on exactly the fixes @p ids. */
	static void set(Collection<String> ids) {
		ENABLED.clear();
		ENABLED.addAll(ids);
	}
}
