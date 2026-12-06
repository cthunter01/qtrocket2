package probe;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.io.File;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.prefs.AbstractPreferences;
import java.util.prefs.Preferences;

import com.google.inject.Guice;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.appearance.Appearance;
import info.openrocket.core.appearance.Decal;
import info.openrocket.core.appearance.DecalImage;
import info.openrocket.core.motor.Manufacturer;
import info.openrocket.core.motor.Motor;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.*;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.Coordinate;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.core.util.ORColor;
import info.openrocket.core.util.StateChangeListener;
import info.openrocket.swing.gui.figure3d.materials.Appearance3D;
import info.openrocket.swing.gui.figure3d.materials.AppearanceFactory;
import info.openrocket.swing.gui.figure3d.materials.AppearanceFactory.ComponentAppearanceRole;
import info.openrocket.swing.gui.figure3d.materials.AppearanceFactory.ComponentAppearancesSnapshot;
import info.openrocket.swing.gui.figure3d.materials.Texture;
import info.openrocket.swing.gui.figure3d.materials.TextureTransform;
import info.openrocket.swing.gui.figure3d.rendering.TransparencyPolicy;
import info.openrocket.swing.gui.figure3d.scene.properties.DisplaySettings.RenderMode;
import info.openrocket.swing.gui.figure3d.scene.properties.RenderingConfiguration;
import info.openrocket.swing.gui.figure3d.utils.ColorUtils;
import info.openrocket.swing.gui.util.SwingPreferences;

import org.joml.Matrix4f;
import org.joml.Vector3f;
import org.joml.Vector4f;

/**
 * Milestone 6 run 1, part C3: what OpenRocket's 3D material model (swing gui/figure3d: materials/Appearance3D,
 * AppearanceFactory without its GL texture cache, TextureTransform, utils/ColorUtils, rendering/TransparencyPolicy and
 * the private colour rules of rendering/DefaultMaterialBinder, read by reflection) computes, headless, for the cases
 * QtRocket's figure3d material model (include/QtRocket/figure3d: ColorSpace, TextureTransform, Material3D,
 * Material3DFactory, TransparencyPolicy, MaterialBinding) is compared on.
 *
 * AppearanceFactory loads decal textures through its package-private TextureLoader, which the probe replaces (by
 * reflection) with one that gives a Texture made without a constructor (Unsafe.allocateInstance, never uploaded) for
 * every image but those whose name starts with "missing", for which it gives null (a texture that failed to load).
 * The application preferences are a SwingPreferences over an in-memory node (the default colours of the light theme;
 * DefaultMaterialBinder's x-ray colour reads them).
 *
 * Every line is a case: its operation, its inputs and "->" its result. A float prints as the hex of
 * Float.floatToIntBits, a double as the hex of Double.doubleToLongBits; a value preceded by '~' comes through Math.pow
 * and is compared within 1 ulp, one preceded by '^' through sin or cos (a rotation) and is compared within 1e-6 of the
 * largest magnitude of its line (at least 1), every other one exactly. Some lines end with " # " and decimals for the
 * reader, which the test ignores. tests/core/figure3d/figure3d_material_model_probe_tests.cpp compares QtRocket's
 * results with it, line by line; the sections on OpenRocket bugs 116 and 117 show Java's behaviour, which QtRocket
 * fixes (the test checks both).
 */
public final class Figure3DMaterialModelProbe {

	private static Texture fakeTexture;

	private static final float[] SRGB_SPECIALS = {-0.5f, -0.0f, 0.04045f, Math.nextUp(0.04045f), 1.5f, 2.0f, 1.0e-30f,
			Float.MAX_VALUE, Float.NaN, Float.POSITIVE_INFINITY, Float.NEGATIVE_INFINITY};
	private static final float[] LINEAR_INPUTS = {0.0f, -0.0f, 0.0031308f, Math.nextUp(0.0031308f), 0.001f, 0.01f,
			0.18f, 0.5f, 0.9f, 1.0f, 1.5f, -0.1f, 1.0e-30f, Float.NaN, Float.POSITIVE_INFINITY,
			Float.NEGATIVE_INFINITY};

	/** offset u, v, center u, v, scale u, v, rotation, scaleFromTop (1 or 0). */
	private static final float[][] TRANSFORMS = {
			{0f, 0f, 0f, 0f, 1f, 1f, 0f, 1},
			{0f, 0f, 0f, 0f, 1f, 1f, 0f, 0},
			{0.1f, 0.2f, 0.5f, 0.5f, 2f, 3f, 0.3f, 1},
			{0.1f, 0.2f, 0.5f, 0.5f, 2f, 3f, 0.3f, 0},
			{0.25f, -0.5f, 0f, 0f, 1f, 1f, 0f, 1},
			{0f, 0f, 0.5f, 0.5f, 0.5f, 4f, 0f, 1},
			{0f, 0f, 0.5f, 0.5f, 1f, 1f, (float) (Math.PI / 2), 1},
			{0.3f, 0f, 0.2f, 0.7f, -1f, 2f, -1f, 1},
			{0f, 0f, 0f, 0f, 0f, 1f, 0f, 1},
			{10.5f, -3.25f, 0f, 0f, 3f, 3f, 2.5f, 0},
			{0f, 0f, 0f, 0f, 1f, 1f, (float) 0.7853981633974483, 1},
			{0f, -0.7f, 0f, 0f, 1f, 10f, 0f, 1},
			{0f, 0f, 0f, 0f, 1f, 1f, (float) Math.PI, 1},
			{-0.125f, 0.375f, 1f, -1f, 0.001f, 1000f, -3f, 0},
	};

	public static void main(String[] args) throws Exception {
		ProbePreferences preferences = new ProbePreferences();
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting(), new PluginModule())
				.with(binder -> binder.bind(ApplicationPreferences.class).toInstance(preferences))));
		installTextureLoader();

		srgbToLinear();
		linearToSrgb();
		textureTransforms();
		materials();
		appearances();
		defaults();
		snapshots();
		transparency();
		binder();
		motors();
		figureColourCache(preferences);
		System.exit(0);
	}

	// --- the sections ------------------------------------------------------------------------------------------------

	private static void srgbToLinear() {
		System.out.println("== srgb to linear");
		for (int i = 0; i <= 255; i++) {
			float srgb = i / 255.0f;
			System.out.println("srgb " + i + " " + hex(srgb) + " -> " + linearWord(srgb));
		}
		for (float srgb : SRGB_SPECIALS) {
			System.out.println("srgb special " + hex(srgb) + " -> " + linearWord(srgb));
		}
		Vector3f three = ColorUtils.srgbToLinear(new Vector3f(0.2f, 0.5f, 0.9f));
		System.out.println("srgb vector3 " + hex(0.2f) + " " + hex(0.5f) + " " + hex(0.9f) + " -> ~" + hex(three.x)
				+ " ~" + hex(three.y) + " ~" + hex(three.z));
		Vector4f four = ColorUtils.srgbToLinear(new Vector4f(0.01f, 0.6f, 1.0f, 0.25f));
		System.out.println("srgb vector4 " + hex(0.01f) + " " + hex(0.6f) + " " + hex(1.0f) + " " + hex(0.25f)
				+ " -> ~" + hex(four.x) + " ~" + hex(four.y) + " ~" + hex(four.z) + " " + hex(four.w));
	}

	private static String linearWord(float srgb) {
		float linear = ColorUtils.srgbChannelToLinear(srgb);
		return (srgb <= 0.04045f ? "=" : "~") + hex(linear) + " # " + linear;
	}

	private static void linearToSrgb() {
		System.out.println("== linear to srgb");
		for (float linear : LINEAR_INPUTS) {
			System.out.println("linear " + hex(linear) + " -> " + srgbWord(linear));
		}
		for (int i = 0; i <= 255; i += 5) {
			float linear = ColorUtils.srgbChannelToLinear(i / 255.0f);
			System.out.println("roundtrip " + i + " -> " + srgbWord(linear));
		}
	}

	private static String srgbWord(float linear) {
		float srgb = ColorUtils.linearChannelToSrgb(linear);
		return (linear <= 0.0031308f ? "=" : "~") + hex(srgb) + " # " + srgb;
	}

	private static void textureTransforms() {
		System.out.println("== texture transform");
		for (float[] c : TRANSFORMS) {
			TextureTransform transform = new TextureTransform();
			transform.offset.set(c[0], c[1]);
			transform.center.set(c[2], c[3]);
			transform.scale.set(c[4], c[5]);
			transform.rotation = c[6];
			transform.setScaleFromTop(c[7] != 0);
			boolean trigonometric = c[6] != 0.0f || c[7] == 0;
			System.out.println("transform offset=" + hex(c[0]) + "," + hex(c[1]) + " center=" + hex(c[2]) + ","
					+ hex(c[3]) + " scale=" + hex(c[4]) + "," + hex(c[5]) + " rotation=" + hex(c[6]) + " top="
					+ (c[7] != 0) + " -> " + matrix(transform.getTransformMatrix(new Matrix4f()), trigonometric));
		}
		// The scout's pin: rows [m00 m10 m30 | m01 m11 m31] of the decal transform and of a fin's.
		TextureTransform scout = new TextureTransform();
		scout.offset.set(0.1f, 0.2f);
		scout.center.set(0.5f, 0.5f);
		scout.scale.set(2.0f, 3.0f);
		scout.rotation = 0.3f;
		Matrix4f top = scout.getTransformMatrix(new Matrix4f());
		System.out.println("scout top -> " + rows(top));
		scout.setScaleFromTop(false);
		System.out.println("scout fin -> " + rows(scout.getTransformMatrix(new Matrix4f())));
		// A transform reused: getTransformMatrix() keeps no state between calls.
		Matrix4f again = scout.getTransformMatrix(new Matrix4f());
		scout.setScaleFromTop(true);
		System.out.println("scout again -> " + rows(scout.getTransformMatrix(again)));
	}

	private static String rows(Matrix4f m) {
		return String.format(java.util.Locale.ROOT, "[%.6f %.6f %.6f | %.6f %.6f %.6f]", m.m00(), m.m10(), m.m30(),
				m.m01(), m.m11(), m.m31());
	}

	private static void materials() {
		System.out.println("== material");
		System.out.println("material new -> " + describe(new Appearance3D()));
		System.out.println("material white -> " + describe(new Appearance3D(new Vector3f(1.0f, 1.0f, 1.0f))));
		System.out.println("material color " + hex(1.0f) + " " + hex(0.3f) + " " + hex(0.3f) + " -> "
				+ describe(new Appearance3D(new Vector3f(1.0f, 0.3f, 0.3f))));
		float[] values = {-1.0f, -0.0f, 0.0f, 0.25f, 1.0f, 1.5f, Float.NaN, Float.POSITIVE_INFINITY,
				Float.NEGATIVE_INFINITY};
		for (float v : values) {
			Appearance3D a = new Appearance3D();
			a.setShine(v);
			a.setRoughnessAmount(v);
			a.setOpacity(v);
			System.out.println("material clamps " + hex(v) + " -> shine=" + hex(a.getShine()) + " roughness="
					+ hex(a.getRoughnessAmount()) + " opacity=" + hex(a.getOpacity()));
		}
	}

	/** paint r, g, b, a; shine (double); opacityAffectsTexture; decal (or null); finish (or null); scaleFromTop. */
	private static void appearances() {
		System.out.println("== appearance");
		Decal stripe = decal("decals/stripe.png", 0.1, 0.2, 0.5, 0.5, 2.0, 3.0, 0.3, Decal.EdgeMode.CLAMP);
		appearance(new ORColor(0, 0, 0, 255), 0.0, false, null, null, true);
		appearance(new ORColor(255, 255, 255, 255), 1.0, false, null, null, true);
		appearance(new ORColor(212, 185, 145, 128), 0.3, true, null, null, true);
		appearance(new ORColor(12, 34, 56, 0), 1.5, false, null, null, true);
		appearance(new ORColor(1, 1, 1, 255), -0.2, false, null, null, true);
		appearance(new ORColor(100, 150, 200, 255), Double.NaN, false, null, null, true);
		appearance(new ORColor(77, 66, 55, 254), 0.7000000000000001, false, null, null, true);
		for (ExternalComponent.Finish finish : ExternalComponent.Finish.values()) {
			appearance(new ORColor(200, 200, 200, 255), 0.3, false, null, finish, true);
		}
		for (Decal.EdgeMode mode : Decal.EdgeMode.values()) {
			appearance(new ORColor(255, 255, 255, 255), 0.0, false,
					decal("decals/stripe.png", 0.1, 0.2, 0.5, 0.5, 2.0, 3.0, 0.3, mode), ExternalComponent.Finish.NORMAL,
					true);
		}
		appearance(new ORColor(10, 20, 30, 40), 0.5, true, stripe, ExternalComponent.Finish.SMOOTH, false);
		appearance(new ORColor(10, 20, 30, 255), 0.5, false,
				decal("decals/thirds.png", 1.0 / 3.0, -2.0 / 3.0, 0.1, 0.9, 1.0e-3, 1.0e6, -Math.PI, Decal.EdgeMode.STICKER),
				null, true);
		appearance(new ORColor(10, 20, 30, 255), 0.5, false,
				decal("missing.png", 0.1, 0.2, 0.5, 0.5, 2.0, 3.0, 0.3, Decal.EdgeMode.REPEAT), null, true);
	}

	private static void appearance(ORColor paint, double shine, boolean oat, Decal decal,
			ExternalComponent.Finish finish, boolean top) {
		Appearance appearance = new Appearance(paint, shine, decal, oat);
		AppearanceFactory.ComponentAppearanceSnapshot snapshot = new AppearanceFactory.ComponentAppearanceSnapshot(
				appearance, finish, top);
		System.out.println("appearance paint=" + color(paint) + " shine=" + hexD(shine) + " oat=" + oat + " decal="
				+ decalText(decal) + " finish=" + (finish == null ? "null" : finish.name()) + " top=" + top + " -> "
				+ describe(AppearanceFactory.createFrom(snapshot)));
	}

	private static void defaults() throws Exception {
		System.out.println("== defaults");
		for (RocketComponent c : components()) {
			System.out.println("default " + c.getClass().getSimpleName() + " -> "
					+ describe(AppearanceFactory.createDefaultFrom(c)));
		}
		for (String name : new String[] {"Estes", "AeroTech", "Klima", "Cesaroni"}) {
			System.out.println("motor " + name + " -> " + describe(AppearanceFactory.createFrom(motorOf(name))));
		}
	}

	private static void snapshots() {
		System.out.println("== snapshots");
		Appearance outside = new Appearance(new ORColor(20, 40, 60, 255), 0.25,
				decal("decals/outside.png", 0.0, 0.5, 0.0, 0.0, 1.0, 2.0, 0.0, Decal.EdgeMode.CLAMP));
		Appearance inside = new Appearance(new ORColor(200, 100, 50, 200), 0.75,
				decal("decals/inside.png", 0.25, 0.0, 0.5, 0.5, 1.0, 1.0, 1.0, Decal.EdgeMode.STICKER), true);
		Appearance plain = new Appearance(new ORColor(90, 90, 90, 255), 0.4);
		Appearance mirror = new Appearance(new ORColor(255, 255, 255, 255), 0.1,
				decal("decals/fin.png", 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 0.0, Decal.EdgeMode.MIRROR));

		snapshot("bodytube-default", new BodyTube(), null, null, false, false);
		snapshot("bodytube-outside", new BodyTube(), outside, null, true, false);
		snapshot("bodytube-both", new BodyTube(), outside, inside, true, true);
		snapshot("bodytube-joined", new BodyTube(), outside, inside, false, true);
		TrapezoidFinSet fins = new TrapezoidFinSet();
		snapshot("finset", fins, mirror, inside, true, false);
		NoseCone nose = new NoseCone();
		nose.setFinish(ExternalComponent.Finish.POLISHED);
		snapshot("nosecone-polished", nose, plain, null, false, false);
		snapshot("launchlug-default", new LaunchLug(), null, null, true, true);
		snapshot("innertube", new InnerTube(), plain, null, false, false);
		snapshot("tubefinset", new TubeFinSet(), mirror, null, false, false);
		snapshot("masscomponent", new MassComponent(), plain, null, false, false);
		snapshot("parachute-default", new Parachute(), null, null, false, false);
		RailButton button = new RailButton();
		button.setFinish(ExternalComponent.Finish.ROUGH);
		snapshot("railbutton-rough", button, plain, null, false, false);
		snapshot("transition-inside-default", new Transition(), plain, null, true, false);
	}

	private static void snapshot(String label, RocketComponent component, Appearance outside, Appearance inside,
			boolean separate, boolean edges) {
		component.setAppearance(outside);
		if (component instanceof InsideColorComponent icc) {
			icc.getInsideColorComponentHandler().setInsideAppearance(inside);
			icc.getInsideColorComponentHandler().setSeparateInsideOutside(separate);
			icc.getInsideColorComponentHandler().setEdgesSameAsInside(edges);
		}
		ComponentAppearancesSnapshot snapshot = AppearanceFactory.captureComponentAppearances(component);
		System.out.println("snapshot " + label + " -> separate=" + snapshot.separateInsideOutside() + " edges="
				+ snapshot.edgesSameAsInside() + " finish="
				+ (snapshot.primary().finish() == null ? "null" : snapshot.primary().finish().name()));
		for (ComponentAppearanceRole role : ComponentAppearanceRole.values()) {
			System.out.println("snapshot " + label + " " + role + " -> "
					+ describe(AppearanceFactory.createFrom(snapshot.forRole(role))));
		}
	}

	private static void transparency() {
		System.out.println("== transparency");
		RocketComponent[] subjects = {new BodyTube(), new Transition(), new NoseCone(), new InnerTube(),
				new TrapezoidFinSet(), new LaunchLug(), new RailButton(), null};
		for (RocketComponent c : subjects) {
			System.out.println("class " + name(c) + " -> figure=" + TransparencyPolicy.isFigureTransparentComponent(c)
					+ " body=" + TransparencyPolicy.isTransparentBodyComponent(c));
		}
		for (RocketComponent c : subjects) {
			for (String m : new String[] {"solid1", "solid042", "textured042", "textured042oat", "textured1",
					"solid0"}) {
				for (RenderMode mode : RenderMode.values()) {
					for (float xray : new float[] {0.1f, 0.15f}) {
						if (mode != RenderMode.XRAY && xray != 0.1f) {
							continue;
						}
						RenderingConfiguration config = config(mode, xray);
						Appearance3D a = transparencyMaterial(m);
						System.out.println("transparency " + name(c) + " " + m + " " + mode + " xray=" + hex(xray)
								+ " -> opacity=" + hex(TransparencyPolicy.getEffectiveOpacity(c, a, config))
								+ " opaqueTexels=" + TransparencyPolicy.mayProduceOpaqueTextureFragments(c, a, config));
					}
				}
			}
		}
	}

	private static Appearance3D transparencyMaterial(String which) {
		Appearance3D a = new Appearance3D();
		switch (which) {
			case "solid1" -> {
			}
			case "solid042" -> a.setOpacity(0.42f);
			case "textured042" -> {
				a.setRenderStyle(Appearance3D.RenderStyle.TEXTURED);
				a.setOpacity(0.42f);
			}
			case "textured042oat" -> {
				a.setRenderStyle(Appearance3D.RenderStyle.TEXTURED);
				a.setOpacity(0.42f);
				a.setOpacityAffectsTexture(true);
			}
			case "textured1" -> a.setRenderStyle(Appearance3D.RenderStyle.TEXTURED);
			case "solid0" -> a.setOpacity(0.0f);
			default -> throw new IllegalArgumentException(which);
		}
		return a;
	}

	private static void binder() throws Exception {
		System.out.println("== binder");
		Class<?> binderClass = Class.forName("info.openrocket.swing.gui.figure3d.rendering.DefaultMaterialBinder");
		Method xrayBase = binderClass.getDeclaredMethod("getFigureXrayBaseColor", ORColor.class);
		xrayBase.setAccessible(true);
		Method xraySpecular = binderClass.getDeclaredMethod("toFigureXraySpecular", Vector3f.class, float.class);
		xraySpecular.setAccessible(true);
		Method unfinishedSpecular = binderClass.getDeclaredMethod("getUnfinishedSpecularColor", Appearance3D.class);
		unfinishedSpecular.setAccessible(true);
		Method figureSource = binderClass.getDeclaredMethod("getFigureSourceColor", RocketComponent.class);
		figureSource.setAccessible(true);

		System.out.println("xrayBase null -> " + vector((Vector3f) xrayBase.invoke(null, (Object) null)));
		for (ORColor c : new ORColor[] {new ORColor(0, 0, 240), new ORColor(255, 0, 0), new ORColor(12, 200, 99, 128),
				new ORColor(255, 255, 255), new ORColor(0, 0, 0), new ORColor(0, 0, 200), new ORColor(0, 0, 0, 0)}) {
			System.out.println("xrayBase " + color(c) + " -> " + vector((Vector3f) xrayBase.invoke(null, c)));
		}
		Vector3f[] colours = {new Vector3f(0.0f, 0.0f, 0.8713672f), new Vector3f(1.0f, 0.5f, 0.25f),
				new Vector3f(0.95f, 0.9f, 0.85f), new Vector3f(0.0f, 0.0f, 0.0f)};
		float[] shines = {0.0f, 0.1f, 0.15f, 0.3f, 0.5f, 1.0f, Float.NaN};
		for (Vector3f c : colours) {
			for (float shine : shines) {
				System.out.println("xraySpecular " + hex(c.x) + " " + hex(c.y) + " " + hex(c.z) + " shine=" + hex(shine)
						+ " -> " + exactVector((Vector3f) xraySpecular.invoke(null, c, shine)));
			}
		}
		System.out.println("unfinishedSpecular null -> "
				+ exactVector((Vector3f) unfinishedSpecular.invoke(null, (Object) null)));
		for (float shine : new float[] {0.0f, 0.1f, 0.3f, 1.0f}) {
			Appearance3D a = new Appearance3D();
			a.setShine(shine);
			System.out.println("unfinishedSpecular " + hex(shine) + " -> "
					+ exactVector((Vector3f) unfinishedSpecular.invoke(null, a)));
		}
		BodyTube coloured = new BodyTube();
		coloured.setColor(new ORColor(10, 20, 30, 40));
		System.out.println("figureSource BodyTube color=10,20,30,40 -> " + colorOrNull(figureSource.invoke(null,
				coloured)));
		for (RocketComponent c : components()) {
			System.out.println("figureSource " + c.getClass().getSimpleName() + " -> "
					+ colorOrNull(figureSource.invoke(null, c)));
		}
		System.out.println("figureSource null -> " + colorOrNull(figureSource.invoke(null, (Object) null)));
	}

	/** OpenRocket bug 116: what a motor's scene object (grouped with its mount) gets from the policy. */
	private static void motors() {
		System.out.println("== motors (OpenRocket bug 116)");
		Appearance3D estes = AppearanceFactory.createFrom(motorOf("Estes"));
		RocketComponent[] mounts = {new BodyTube(), new InnerTube(), new Transition()};
		for (RocketComponent mount : mounts) {
			for (RenderMode mode : RenderMode.values()) {
				RenderingConfiguration config = config(mode, 0.1f);
				System.out.println("motor in " + name(mount) + " " + mode + " -> opacity="
						+ hex(TransparencyPolicy.getEffectiveOpacity(mount, estes, config)) + " figure="
						+ (mode == RenderMode.XRAY && TransparencyPolicy.isFigureTransparentComponent(mount))
						+ " unfinishedMaterial=" + (mode == RenderMode.UNFINISHED
						? describe(AppearanceFactory.createDefaultFrom(mount)) : "-"));
			}
		}
	}

	/** OpenRocket bug 117: the x-ray colour of a class's default is cached for the process. */
	private static void figureColourCache(ProbePreferences preferences) throws Exception {
		System.out.println("== figure colour cache (OpenRocket bug 117)");
		Class<?> binderClass = Class.forName("info.openrocket.swing.gui.figure3d.rendering.DefaultMaterialBinder");
		Method figureSource = binderClass.getDeclaredMethod("getFigureSourceColor", RocketComponent.class);
		figureSource.setAccessible(true);
		// Every class's default colour was asked for above (== binder), so each is in the cache now.
		System.out.println("before BodyTube -> " + colorOrNull(figureSource.invoke(null, new BodyTube())));
		preferences.setDefaultColor(BodyTube.class, new ORColor(10, 20, 30));
		System.out.println("preferences BodyTube -> " + color(preferences.getDefaultColor(BodyTube.class)));
		System.out.println("after BodyTube -> " + colorOrNull(figureSource.invoke(null, new BodyTube())));
		preferences.setDefaultColor(SymmetricComponent.class, new ORColor(40, 50, 60));
		System.out.println("preferences NoseCone -> " + color(preferences.getDefaultColor(NoseCone.class)));
		System.out.println("after NoseCone -> " + colorOrNull(figureSource.invoke(null, new NoseCone())));
	}

	// --- inputs -----------------------------------------------------------------------------------------------------

	private static List<RocketComponent> components() {
		List<RocketComponent> components = new ArrayList<>();
		components.add(new Rocket());
		components.add(new AxialStage());
		components.add(new ParallelStage());
		components.add(new PodSet());
		components.add(new BodyTube());
		components.add(new Transition());
		components.add(new NoseCone());
		components.add(new TrapezoidFinSet());
		components.add(new EllipticalFinSet());
		components.add(new FreeformFinSet());
		components.add(new TubeFinSet());
		components.add(new LaunchLug());
		components.add(new RailButton());
		components.add(new InnerTube());
		components.add(new TubeCoupler());
		components.add(new EngineBlock());
		components.add(new CenteringRing());
		components.add(new Bulkhead());
		components.add(new MassComponent());
		components.add(new ShockCord());
		components.add(new Parachute());
		components.add(new Streamer());
		return components;
	}

	private static Motor motorOf(String manufacturer) {
		return new ThrustCurveMotor.Builder()
				.setManufacturer(Manufacturer.getManufacturer(manufacturer))
				.setDesignation("X6")
				.setMotorType(Motor.Type.SINGLE)
				.setStandardDelays(new double[] {0})
				.setDiameter(0.018)
				.setLength(0.07)
				.setTimePoints(new double[] {0, 1})
				.setThrustPoints(new double[] {1, 0})
				.setCGPoints(new CoordinateIF[] {new Coordinate(0.035, 0, 0, 0.01), new Coordinate(0.035, 0, 0, 0.008)})
				.setDigest("digest")
				.build();
	}

	private static Decal decal(String image, double offsetU, double offsetV, double centerU, double centerV,
			double scaleU, double scaleV, double rotation, Decal.EdgeMode mode) {
		return new Decal(new Coordinate(offsetU, offsetV), new Coordinate(centerU, centerV),
				new Coordinate(scaleU, scaleV), rotation, new NamedImage(image), mode);
	}

	private static RenderingConfiguration config(RenderMode mode, float xray) {
		RenderingConfiguration config = new RenderingConfiguration();
		config.getDisplay().setMode(mode);
		config.getQuality().setXrayOpacity(xray);
		return config;
	}

	// --- printing ---------------------------------------------------------------------------------------------------

	private static String describe(Appearance3D a) {
		Vector3f c = a.getColor();
		TextureTransform t = a.getTextureTransform();
		return "color ~" + hex(c.x) + " ~" + hex(c.y) + " ~" + hex(c.z) + " unlit=" + a.isUnlit() + " style="
				+ a.getStyle() + " shine=" + hex(a.getShine()) + " roughness=" + hex(a.getRoughnessAmount())
				+ " opacity=" + hex(a.getOpacity()) + " oat=" + a.isOpacityAffectsTexture() + " source="
				+ (a.getTextureSourceImage() == null ? "-" : a.getTextureSourceImage().getName()) + " mode="
				+ a.getTextureMode() + " offset=" + hex(t.offset.x) + "," + hex(t.offset.y) + " center="
				+ hex(t.center.x) + "," + hex(t.center.y) + " scale=" + hex(t.scale.x) + "," + hex(t.scale.y)
				+ " rotation=" + hex(t.rotation) + " top=" + scaleFromTop(t);
	}

	private static boolean scaleFromTop(TextureTransform t) {
		try {
			Field f = TextureTransform.class.getDeclaredField("scaleFromTop");
			f.setAccessible(true);
			return f.getBoolean(t);
		} catch (ReflectiveOperationException e) {
			throw new IllegalStateException(e);
		}
	}

	private static String matrix(Matrix4f m, boolean trigonometric) {
		StringBuilder s = new StringBuilder("props=" + m.properties());
		String mark = trigonometric ? " ^" : " =";
		float[] values = m.get(new float[16]);
		for (float v : values) {
			s.append(mark).append(hex(v));
		}
		return s.toString();
	}

	private static String vector(Vector3f v) {
		return "~" + hex(v.x) + " ~" + hex(v.y) + " ~" + hex(v.z);
	}

	private static String exactVector(Vector3f v) {
		return hex(v.x) + " " + hex(v.y) + " " + hex(v.z);
	}

	private static String color(ORColor c) {
		return c.getRed() + "," + c.getGreen() + "," + c.getBlue() + "," + c.getAlpha();
	}

	private static String colorOrNull(Object c) {
		return c == null ? "null" : color((ORColor) c);
	}

	private static String decalText(Decal d) {
		if (d == null) {
			return "null";
		}
		return d.getImage().getName() + "|" + d.getEdgeMode().name() + "|" + hexD(d.getOffset().getX()) + ","
				+ hexD(d.getOffset().getY()) + "|" + hexD(d.getCenter().getX()) + "," + hexD(d.getCenter().getY()) + "|"
				+ hexD(d.getScale().getX()) + "," + hexD(d.getScale().getY()) + "|" + hexD(d.getRotation());
	}

	private static String name(RocketComponent c) {
		return c == null ? "null" : c.getClass().getSimpleName();
	}

	private static String hex(float f) {
		return String.format("%08x", Float.floatToIntBits(f));
	}

	private static String hexD(double d) {
		return String.format("%016x", Double.doubleToLongBits(d));
	}

	// --- the stubs --------------------------------------------------------------------------------------------------

	/** AppearanceFactory's TextureLoader replaced: a fake texture for every image but "missing*", which gives null. */
	private static void installTextureLoader() throws Exception {
		Field f = Class.forName("sun.misc.Unsafe").getDeclaredField("theUnsafe");
		f.setAccessible(true);
		Object unsafe = f.get(null);
		Method allocate = unsafe.getClass().getMethod("allocateInstance", Class.class);
		fakeTexture = (Texture) allocate.invoke(unsafe, Texture.class);
		Class<?> loaderType = Class.forName(
				"info.openrocket.swing.gui.figure3d.materials.AppearanceFactory$TextureLoader");
		Object loader = Proxy.newProxyInstance(loaderType.getClassLoader(), new Class<?>[] {loaderType},
				(proxy, method, args) -> {
					switch (method.getName()) {
						case "load":
							return ((DecalImage) args[0]).getName().startsWith("missing") ? null : fakeTexture;
						case "hashCode":
							return System.identityHashCode(proxy);
						case "equals":
							return proxy == args[0];
						case "toString":
							return "probe texture loader";
						default:
							throw new UnsupportedOperationException(method.getName());
					}
				});
		Method set = AppearanceFactory.class.getDeclaredMethod("setTextureLoaderForTesting", loaderType);
		set.setAccessible(true);
		set.invoke(null, loader);
	}

	/** A decal image of a design: a name and nothing else. */
	private static final class NamedImage implements DecalImage {
		private final String name;

		NamedImage(String name) {
			this.name = name;
		}

		@Override
		public String getName() {
			return name;
		}

		@Override
		public InputStream getBytes() {
			return null;
		}

		@Override
		public void exportImage(File file) {
		}

		@Override
		public void fireChangeEvent(Object source) {
		}

		@Override
		public File getDecalFile() {
			return null;
		}

		@Override
		public void setDecalFile(File file) {
		}

		@Override
		public boolean isIgnored() {
			return false;
		}

		@Override
		public void setIgnored(boolean ignored) {
		}

		@Override
		public void addChangeListener(StateChangeListener listener) {
		}

		@Override
		public void removeChangeListener(StateChangeListener listener) {
		}

		@Override
		public int compareTo(DecalImage o) {
			return name.compareTo(o.getName());
		}
	}

	/** A java.util.prefs node held in memory, as swing's ServicesForTesting.InMemoryPreferences. */
	private static final class MemoryNode extends AbstractPreferences {
		private final Map<String, String> values = new HashMap<>();
		private final Map<String, MemoryNode> children = new HashMap<>();

		MemoryNode(MemoryNode parent, String name) {
			super(parent, name);
		}

		@Override
		protected void putSpi(String key, String value) {
			values.put(key, value);
		}

		@Override
		protected String getSpi(String key) {
			return values.get(key);
		}

		@Override
		protected void removeSpi(String key) {
			values.remove(key);
		}

		@Override
		protected void removeNodeSpi() {
			values.clear();
			children.clear();
		}

		@Override
		protected String[] keysSpi() {
			return values.keySet().toArray(new String[0]);
		}

		@Override
		protected String[] childrenNamesSpi() {
			return children.keySet().toArray(new String[0]);
		}

		@Override
		protected AbstractPreferences childSpi(String name) {
			return children.computeIfAbsent(name, n -> new MemoryNode(this, n));
		}

		@Override
		protected void syncSpi() {
		}

		@Override
		protected void flushSpi() {
		}
	}

	/**
	 * SwingPreferences whose typed accessors read and write a fresh node of their own and store nothing on a read, as
	 * swing's ServicesForTesting.PreferencesForTesting (the probe figure3d-preferences' store).
	 */
	private static final class ProbePreferences extends SwingPreferences {
		private final MemoryNode node = new MemoryNode(null, "");

		@Override
		public boolean getBoolean(String key, boolean defaultValue) {
			return node.getBoolean(key, defaultValue);
		}

		@Override
		public void putBoolean(String key, boolean value) {
			node.putBoolean(key, value);
		}

		@Override
		public int getInt(String key, int defaultValue) {
			return node.getInt(key, defaultValue);
		}

		@Override
		public void putInt(String key, int value) {
			node.putInt(key, value);
		}

		@Override
		public double getDouble(String key, double defaultValue) {
			return node.getDouble(key, defaultValue);
		}

		@Override
		public void putDouble(String key, double value) {
			node.putDouble(key, value);
		}

		@Override
		public String getString(String key, String defaultValue) {
			return node.get(key, defaultValue);
		}

		@Override
		public void putString(String key, String value) {
			if (value == null) {
				node.remove(key);
			} else {
				node.put(key, value);
			}
		}

		@Override
		public String getString(String directory, String key, String defaultValue) {
			return node.node(directory).get(key, defaultValue);
		}

		@Override
		public void putString(String directory, String key, String value) {
			if (value == null) {
				node.node(directory).remove(key);
			} else {
				node.node(directory).put(key, value);
			}
		}

		@Override
		public Preferences getNode(String nodeName) {
			return node.node(nodeName);
		}

		@Override
		public Preferences getPreferences() {
			return node;
		}
	}
}
