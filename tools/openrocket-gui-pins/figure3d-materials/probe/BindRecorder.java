package probe;

import info.openrocket.swing.gui.figure3d.rendering.TextureBinder;
import org.joml.Matrix3f;
import org.joml.Matrix4f;

import java.util.LinkedHashMap;
import java.util.Map;

/**
 * What the material binder's copy binds (figure3d-materials/fixes.py turns its GL calls into these): the uniforms it
 * sets, by name ({@link ProbeUniforms}), the texture it binds and that texture's parameters. One bind at a time:
 * {@link #reset()} before each.
 */
public final class BindRecorder {

	/** A uniform's value: an Integer, a Float, a float[3], or a matrix's float[16] or float[9] (column-major). */
	static final Map<String, Object> UNIFORMS = new LinkedHashMap<>();

	/** The texture bound on unit 0 (its id), or 0. */
	static int boundTexture;
	/** Its parameters: wrap S, wrap T, min filter, mag filter; null when none were set. */
	static int[] textureParams;
	/** Its border colour (QtRocket's fix of bug 115 for a sticker), or null. */
	static float[] borderColor;

	private BindRecorder() {
	}

	static void reset() {
		UNIFORMS.clear();
		boundTexture = 0;
		textureParams = null;
		borderColor = null;
	}

	private static void put(int location, Object value) {
		String name = ProbeUniforms.nameOf(location);
		if (UNIFORMS.containsKey(name)) {
			throw new IllegalStateException("the binder sets " + name + " twice");
		}
		UNIFORMS.put(name, value);
	}

	public static void glUniform1i(int location, int value) {
		put(location, value);
	}

	public static void glUniform1f(int location, float value) {
		put(location, value);
	}

	public static void glUniform3f(int location, float x, float y, float z) {
		put(location, new float[] {x, y, z});
	}

	public static void setUniformMatrix4f(int location, Matrix4f matrix) {
		put(location, matrix.get(new float[16]));
	}

	public static void setUniformMatrix3f(int location, Matrix3f matrix) {
		put(location, matrix.get(new float[9]));
	}

	public static void textureBorderColor(float r, float g, float b, float a) {
		if (borderColor != null) {
			throw new IllegalStateException("two border colours");
		}
		borderColor = new float[] {r, g, b, a};
	}

	/** The binder's TextureBinder: records the texture of unit 0 and its parameters. */
	static final TextureBinder TEXTURES = new TextureBinder() {
		@Override
		public void bindTexture(int unit, int textureType, int textureId) {
			if (unit != 0 || textureType != MaterialFixes.GL_TEXTURE_2D || boundTexture != 0) {
				throw new IllegalStateException("an unexpected texture bind: unit " + unit + ", type " + textureType);
			}
			boundTexture = textureId;
		}

		@Override
		public void setTextureParams(int textureType, int textureId, int wrapS, int wrapT, int minFilter,
				int magFilter) {
			if (textureType != MaterialFixes.GL_TEXTURE_2D || textureId != boundTexture || textureParams != null) {
				throw new IllegalStateException("unexpected texture parameters of " + textureId);
			}
			textureParams = new int[] {wrapS, wrapT, minFilter, magFilter};
		}

		@Override
		public void reset() {
		}
	};
}
