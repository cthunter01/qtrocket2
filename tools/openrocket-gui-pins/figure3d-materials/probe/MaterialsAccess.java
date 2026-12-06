package info.openrocket.swing.gui.figure3d.materials;

import info.openrocket.core.appearance.DecalImage;

import java.lang.reflect.Field;
import java.util.function.Function;

/**
 * The figure3d-materials probe's way into AppearanceFactory's package-private test hooks (this class is compiled
 * into OpenRocket's package, as OpenRocket's own AppearanceFactoryTest is): the texture loader of the default decal
 * texture cache, which the probe replaces by one that makes no GL texture, and a Texture object without GL.
 */
public final class MaterialsAccess {

	private MaterialsAccess() {
	}

	/** Makes AppearanceFactory's default cache load each decal image through @p loader (null: no texture). */
	public static void installTextureLoader(Function<DecalImage, Texture> loader) {
		AppearanceFactory.setTextureLoaderForTesting(loader::apply);
	}

	/**
	 * A Texture of the id @p id that holds no GL object: made without its constructors (which upload to a GL
	 * context), its id set, never cleaned up.
	 */
	public static Texture fakeTexture(int id) throws ReflectiveOperationException {
		Field unsafeField = Class.forName("sun.misc.Unsafe").getDeclaredField("theUnsafe");
		unsafeField.setAccessible(true);
		Object unsafe = unsafeField.get(null);
		Texture texture = (Texture) unsafe.getClass().getMethod("allocateInstance", Class.class)
				.invoke(unsafe, Texture.class);
		Field idField = Texture.class.getDeclaredField("textureId");
		idField.setAccessible(true);
		idField.setInt(texture, id);
		return texture;
	}
}
