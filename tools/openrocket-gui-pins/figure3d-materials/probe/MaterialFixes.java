package probe;

import info.openrocket.core.appearance.Decal;

import java.util.Collection;
import java.util.HashSet;
import java.util.Set;

/**
 * The switches of QtRocket's fixes in the copies of OpenRocket's DefaultMaterialBinder and TransparencyPolicy that
 * figure3d-materials/fixes.py patches (package probe.fixedmaterials): each fix's code runs where {@link #on(String)}
 * answers true for its id ("115" to "117"). The probe sets them before each binding: none (Java's values), all
 * (QtRocket's), or one at a time (which values each fix changes). Also the GL constants the probe names, and fix
 * 115's wrap of each edge mode.
 */
public final class MaterialFixes {

	public static final int GL_TEXTURE_2D = 0x0DE1;
	public static final int GL_NEAREST = 0x2600;
	public static final int GL_LINEAR_MIPMAP_LINEAR = 0x2703;
	public static final int GL_REPEAT = 0x2901;
	public static final int GL_CLAMP_TO_BORDER = 0x812D;
	public static final int GL_CLAMP_TO_EDGE = 0x812F;
	public static final int GL_MIRRORED_REPEAT = 0x8370;

	private static final Set<String> ENABLED = new HashSet<>();

	private MaterialFixes() {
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

	/** QtRocket's fix of OpenRocket bug 115: the GL wrap of a decal's edge mode. */
	public static int wrapOf(Decal.EdgeMode mode) {
		return switch (mode) {
			case REPEAT -> GL_REPEAT;
			case MIRROR -> GL_MIRRORED_REPEAT;
			case CLAMP -> GL_CLAMP_TO_EDGE;
			case STICKER -> GL_CLAMP_TO_BORDER;
		};
	}

	/** The name of a wrap or filter the binder sets. */
	static String glName(int value) {
		return switch (value) {
			case GL_REPEAT -> "REPEAT";
			case GL_MIRRORED_REPEAT -> "MIRRORED_REPEAT";
			case GL_CLAMP_TO_EDGE -> "CLAMP_TO_EDGE";
			case GL_CLAMP_TO_BORDER -> "CLAMP_TO_BORDER";
			case GL_NEAREST -> "NEAREST";
			case GL_LINEAR_MIPMAP_LINEAR -> "LINEAR_MIPMAP_LINEAR";
			default -> throw new IllegalArgumentException("an unknown GL value 0x" + Integer.toHexString(value));
		};
	}
}
