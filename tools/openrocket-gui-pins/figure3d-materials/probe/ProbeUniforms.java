package probe;

import java.lang.reflect.Field;
import java.lang.reflect.Modifier;
import java.util.Map;
import java.util.TreeMap;

/**
 * The uniform "locations" of the material binder's copy (figure3d-materials/fixes.py replaces its MainShaderUniforms
 * by this class): the main shader's uniforms of OpenRocket's MainShaderUniforms, each a distinct number by which
 * {@link BindRecorder} knows what the binder set. The fields' names are MainShaderUniforms' (without its lights): the
 * copy fails to compile should the binder ever read another.
 */
public final class ProbeUniforms {

	public final int projection = 1;
	public final int view = 2;
	public final int model = 3;
	public final int normalMatrix = 4;
	public final int viewPos = 5;
	public final int lightSpaceMatrix = 6;
	public final int numLights = 7;
	public final int fogColor = 8;
	public final int fogEnabled = 9;
	public final int fogDensity = 10;
	public final int isUnlit = 11;
	public final int ambientLightFactor = 12;
	public final int objectColor = 13;
	public final int materialSpecular = 14;
	public final int renderStyle = 15;
	public final int shine = 16;
	public final int roughnessScale = 17;
	public final int roughnessStrength = 18;
	public final int opacity = 19;
	public final int textureOpacityAffectsAlpha = 20;
	public final int shadowMap = 21;
	public final int shadowsEnabled = 22;
	public final int shadowLightIndex = 23;
	public final int shadowStrength = 24;
	public final int textureTransformMatrix = 25;
	public final int textureSampler = 26;
	public final int hasTexture = 27;
	public final int forceWhite = 28;
	public final int enableRoughnessBump = 29;
	public final int hideInnerSurfaces = 30;
	public final int xrayMode = 31;
	public final int transparencyOutputMode = 32;

	private static final Map<Integer, String> NAMES = new TreeMap<>();

	static {
		ProbeUniforms uniforms = new ProbeUniforms();
		try {
			for (Field field : ProbeUniforms.class.getDeclaredFields()) {
				if (!Modifier.isStatic(field.getModifiers()) && field.getType() == int.class) {
					if (NAMES.put(field.getInt(uniforms), field.getName()) != null) {
						throw new IllegalStateException("two uniforms of location " + field.getInt(uniforms));
					}
				}
			}
		} catch (IllegalAccessException e) {
			throw new IllegalStateException(e);
		}
	}

	/** The name of the uniform at @p location. */
	static String nameOf(int location) {
		String name = NAMES.get(location);
		if (name == null) {
			throw new IllegalArgumentException("no uniform at " + location);
		}
		return name;
	}
}
