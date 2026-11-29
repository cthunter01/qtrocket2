package probe;

import java.awt.Font;
import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.text.MessageFormat;
import java.util.ArrayList;
import java.util.List;

import javax.swing.Icon;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.JTextArea;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.appearance.AppearanceBuilder;
import info.openrocket.core.appearance.DecalImage;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.Attachment;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.FileSystemAttachmentFactory;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.InsideColorComponent;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.startup.ExceptionHandler;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.swing.gui.adaptors.DecalModel;
import info.openrocket.swing.gui.adaptors.DecalModel.DecalPreviewData;
import info.openrocket.swing.gui.components.DecalPreviewPopup;
import info.openrocket.swing.gui.configdialog.AppearancePanel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.gui.watcher.WatchService;
import info.openrocket.swing.gui.watcher.WatchServiceImpl;

/**
 * Milestone 5 run 2, part A2: OpenRocket's texture combo box model (DecalModel, swing gui/adaptors/DecalModel.java),
 * its hover preview (DecalPreviewPopup, whose content is filled by its private updateContent(), read back from its
 * private labels by reflection; the popup itself is never shown) and the Appearance tab's TEXTURE_UNIT (the private
 * static field of AppearancePanel), headless on OpenRocket's core with ServicesForTesting and SwingPreferences of a
 * fresh store under FlatLaf Light. The design is the example "A simple model rocket" (data/examples), and the images
 * the decal fixtures of QtRocket's tests (tests/data/decals), copied into temporary directories and registered as
 * Select file registers them (FileSystemAttachmentFactory.getAttachment(file), document.getDecalImage()). Paths are
 * printed from <tmp>. tests/gui/widgets/DecalListModelTests.cpp, DecalPreviewPopupTests.cpp, TextureUnitTests.cpp
 * and tests/gui/configdialog/DecalFileActionsTests.cpp pin what it prints by hand.
 */
public final class DecalModelProbe {

	static final List<String> errors = new ArrayList<>();
	static Path tmp;

	public static void main(String[] args) throws Exception {
		Module swing = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
				bind(WatchService.class).to(WatchServiceImpl.class);
				// The design's motors are not looked up: an empty database, as no preset is.
				bind(ComponentPresetDao.class).toInstance(new ComponentPresetDatabase());
				bind(ThrustCurveMotorSetDatabase.class).toInstance(new ThrustCurveMotorSetDatabase());
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(swing),
				new PluginModule()));
		Application.setExceptionHandler(new ExceptionHandler() {
			@Override
			public void handleErrorCondition(String message) {
				errors.add("message: " + message);
			}

			@Override
			public void handleErrorCondition(String message, Throwable exception) {
				errors.add("message+exception: " + message + " / " + exception.getClass().getSimpleName());
			}

			@Override
			public void handleErrorCondition(Throwable exception) {
				errors.add("exception: " + exception.getClass().getSimpleName());
			}

			@Override
			public void uncaughtException(Thread t, Throwable e) {
				errors.add("uncaught: " + e);
			}
		});
		UITheme.Themes.LIGHT.applyTheme();
		tmp = Files.createTempDirectory("decal-model");

		Path repo = Path.of(System.getProperty("qtrocket.repo"));
		OpenRocketDocument example = new GeneralRocketLoader(
				repo.resolve("data/examples/A simple model rocket.ork").toFile()).load();
		exampleItems(example);
		exampleSelection(example);
		insideUsage(repo);
		registeredFiles(repo, example);
		deletion(repo);
		popup();
		System.out.println("errors reported: " + errors);
		textureUnit();
		texts();
		System.exit(0);
	}

	// ------------------------------------------------------------------------------------------ helpers

	static RocketComponent named(OpenRocketDocument document, String name) {
		for (RocketComponent c : document.getRocket()) {
			if (c.getName().equals(name)) {
				return c;
			}
		}
		throw new IllegalArgumentException(name);
	}

	/** The panel's builder of @p c's outside: its appearance, or its default without one. */
	static AppearanceBuilder builderOf(RocketComponent c) {
		return new AppearanceBuilder(c.getAppearance());
	}

	static String name(Object item) {
		return item == null ? "null" : ((DecalImage) item).getName();
	}

	static String icon(Icon icon) {
		return icon == null ? "null" : icon.getIconWidth() + "x" + icon.getIconHeight();
	}

	static String path(String text) {
		return text.replace(tmp.toString(), "<tmp>");
	}

	static void printItems(String what, DecalModel model) {
		StringBuilder sb = new StringBuilder(what).append(": size=").append(model.getSize()).append(" items=[");
		for (int i = 0; i < model.getSize(); i++) {
			sb.append(i == 0 ? "" : ", ").append(name(model.getElementAt(i)));
		}
		sb.append("] selected=").append(name(model.getSelectedItem()));
		sb.append(" active=").append(name(model.getActiveDecal()));
		System.out.println(sb);
	}

	static void printPreview(String what, DecalModel model, DecalImage item) {
		DecalPreviewData data = model.getPreviewData(item);
		System.out.println(what + ": title='" + data.getDisplayName() + "' placeholder=" + data.isPlaceholder()
				+ " icon=" + icon(data.getPreviewIcon()) + " usage=" + data.getUsage());
	}

	static Path copy(Path repo, String file, String directory) throws Exception {
		Path dir = tmp.resolve(directory);
		Files.createDirectories(dir);
		Path target = dir.resolve(file);
		Files.copy(repo.resolve("tests/data/decals").resolve(file), target, StandardCopyOption.REPLACE_EXISTING);
		return target;
	}

	static DecalImage register(OpenRocketDocument document, Path file) {
		Attachment a = new FileSystemAttachmentFactory().getAttachment(file.toFile());
		return document.getDecalImage(a);
	}

	// ------------------------------------------------------------------------------------------ sections

	static void exampleItems(OpenRocketDocument example) {
		System.out.println("== example items");
		for (String component : new String[] { "Nose cone", "Body tube", "Trapezoidal fin set" }) {
			DecalModel model = new DecalModel(new JPanel(), example, builderOf(named(example, component)));
			printItems(component, model);
		}
		DecalModel model = new DecalModel(new JPanel(), example, builderOf(named(example, "Body tube")));
		for (int i = 0; i < model.getSize(); i++) {
			printPreview("preview " + i, model, model.getElementAt(i));
		}
		printPreview("preview null", model, null);
		model.dispose();
	}

	static void exampleSelection(OpenRocketDocument example) {
		System.out.println("== example selection");
		RocketComponent tube = named(example, "Body tube");
		AppearanceBuilder builder = builderOf(tube);
		DecalModel model = new DecalModel(new JPanel(), example, builder);
		model.setSelectedItem(model.getElementAt(2));
		System.out.println("chosen 2: builder image=" + name(builder.getImage()));
		printItems("after choosing 2", model);
		model.setSelectedItem(model.getElementAt(0));
		System.out.println("chosen 0: builder image=" + name(builder.getImage()));
		printItems("after choosing 0", model);
		model.setSelectedItem(null);
		System.out.println("chosen null: builder image=" + name(builder.getImage()));
		model.dispose();
	}

	static void insideUsage(Path repo) throws Exception {
		System.out.println("== inside usage");
		OpenRocketDocument example = new GeneralRocketLoader(
				repo.resolve("data/examples/A simple model rocket.ork").toFile()).load();
		RocketComponent tube = named(example, "Body tube");
		RocketComponent fins = named(example, "Trapezoidal fin set");
		// The body tube's inside and the fin set's right side (its inside) take the body tube's image too.
		((InsideColorComponent) tube).getInsideColorComponentHandler().setInsideAppearance(tube.getAppearance());
		((InsideColorComponent) fins).getInsideColorComponentHandler().setInsideAppearance(tube.getAppearance());
		DecalModel model = new DecalModel(new JPanel(), example, builderOf(tube));
		printPreview("preview 1", model, model.getElementAt(1));
		System.out.println("countDecalUsage: " + example.countDecalUsage(model.getElementAt(1)));
		model.dispose();
	}

	static void registeredFiles(Path repo, OpenRocketDocument example) throws Exception {
		System.out.println("== registered files");
		AppearanceBuilder builder = builderOf(named(example, "Nose cone"));
		DecalModel model = new DecalModel(new JPanel(), example, builder);
		for (String file : new String[] { "small.png", "wide.png", "tall.png", "photo.jpg", "pattern.gif",
				"broken.png" }) {
			DecalImage image = register(example, copy(repo, file, "a"));
			System.out.println(file + ": name='" + image.getName() + "' decalFile="
					+ (image.getDecalFile() == null ? "null" : path(image.getDecalFile().getPath())));
			printPreview("  preview", model, image);
		}
		printItems("before refresh", model);
		model.refresh();
		printItems("after refresh", model);
		DecalImage again = register(example, tmp.resolve("a/small.png"));
		System.out.println("the same file again: name='" + again.getName() + "' same object="
				+ (again == register(example, tmp.resolve("a/small.png"))));
		DecalImage other = register(example, copy(repo, "small.png", "b"));
		System.out.println("small.png of another directory: name='" + other.getName() + "'");
		DecalImage third = register(example, copy(repo, "small.png", "c"));
		System.out.println("small.png of a third directory: name='" + third.getName() + "'");
		DecalImage missing = register(example, tmp.resolve("gone/missing.png"));
		System.out.println("a missing file: name='" + missing.getName() + "'");
		printPreview("  preview", model, missing);
		System.out.println("  errors reported: " + errors);
		printPreview("  preview again", model, missing);
		System.out.println("  errors reported: " + errors);
		errors.clear();
		model.setSelectedItem(other);
		System.out.println("chosen the second small.png: builder image=" + name(builder.getImage()));
		printItems("after choosing", model);
		model.refresh();
		printItems("after refresh", model);
		model.dispose();
	}

	static void deletion(Path repo) throws Exception {
		System.out.println("== deletion");
		OpenRocketDocument example = new GeneralRocketLoader(
				repo.resolve("data/examples/A simple model rocket.ork").toFile()).load();
		RocketComponent tube = named(example, "Body tube");
		AppearanceBuilder builder = builderOf(tube);
		DecalModel model = new DecalModel(new JPanel(), example, builder);
		printItems("before", model);
		DecalImage body = model.getActiveDecal();
		System.out.println("usage of " + body.getName() + ": " + example.countDecalUsage(body));
		boolean removed = model.deleteDecal(body);
		System.out.println("deleteDecal: " + removed + " builder image=" + name(builder.getImage())
				+ " tube decal=" + (tube.getAppearance().getTexture() == null ? "null"
						: tube.getAppearance().getTexture().getImage().getName()));
		printItems("after", model);
		System.out.println("deleteDecal again: " + model.deleteDecal(body));
		System.out.println("deleteDecal of <none>: " + model.deleteDecal((DecalImage) model.getElementAt(0)));
		System.out.println("isDeletable(<none>): " + model.isDeletable((DecalImage) model.getElementAt(0)));
		// The builder still names an image the document no longer lists (the other section's builder, in the
		// panel): the selected item is <none>.
		AppearanceBuilder stale = builderOf(named(example, "Trapezoidal fin set"));
		DecalModel staleModel = new DecalModel(new JPanel(), example, stale);
		example.removeDecal(staleModel.getActiveDecal());
		System.out.println("builder of a removed image: builder image=" + name(stale.getImage()));
		printItems("its model", staleModel);
		staleModel.dispose();
		model.dispose();
	}

	static void popup() throws Exception {
		System.out.println("== popup");
		OpenRocketDocument document = new GeneralRocketLoader(
				Path.of(System.getProperty("qtrocket.repo")).resolve("data/examples/A simple model rocket.ork")
						.toFile()).load();
		DecalModel model = new DecalModel(new JPanel(), document, builderOf(named(document, "Body tube")));
		DecalImage missing = register(document, tmp.resolve("gone/missing.png"));
		DecalImage unused = register(document, tmp.resolve("a/wide.png"));
		DecalPreviewPopup popup = new DecalPreviewPopup();
		Method update = DecalPreviewPopup.class.getDeclaredMethod("updateContent", DecalPreviewData.class);
		update.setAccessible(true);
		Object[][] cases = { { "<none>", model.getElementAt(0) }, { "used", model.getElementAt(1) },
				{ "unused", unused }, { "missing", missing } };
		for (Object[] c : cases) {
			update.invoke(popup, model.getPreviewData((DecalImage) c[1]));
			System.out.println(c[0] + ": " + popupState(popup));
		}
		model.dispose();
	}

	static String popupState(DecalPreviewPopup popup) throws Exception {
		JLabel title = (JLabel) field(popup, "titleLabel");
		JLabel image = (JLabel) field(popup, "imageLabel");
		JPanel wrapper = (JPanel) field(popup, "imageWrapper");
		JLabel usageLabel = (JLabel) field(popup, "usageLabel");
		JTextArea usageArea = (JTextArea) field(popup, "usageArea");
		Font font = title.getFont();
		return "title='" + title.getText() + "' bold=" + font.isBold() + " wrapper=" + wrapper.isVisible()
				+ " image=" + icon(image.getIcon()) + " imageText='" + image.getText() + "' imagePreferred="
				+ image.getPreferredSize().width + "x" + image.getPreferredSize().height + " usedBy="
				+ usageLabel.isVisible() + ":'" + usageLabel.getText() + "' usage=" + usageArea.isVisible() + ":'"
				+ usageArea.getText().replace("\n", "\\n") + "' rows=" + usageArea.getRows() + " wrap="
				+ usageArea.getLineWrap() + "/" + usageArea.getWrapStyleWord() + " editable="
				+ usageArea.isEditable() + " focusable=" + usageArea.isFocusable();
	}

	static Object field(Object o, String name) throws Exception {
		Field f = o.getClass().getDeclaredField(name);
		f.setAccessible(true);
		return f.get(o);
	}

	static void textureUnit() throws Exception {
		System.out.println("== texture unit");
		Field f = AppearancePanel.class.getDeclaredField("TEXTURE_UNIT");
		f.setAccessible(true);
		UnitGroup group = (UnitGroup) f.get(null);
		System.out.println("units=" + group.getUnitCount() + " default='" + group.getDefaultUnit().getUnit()
				+ "' si='" + group.getSIUnit().getUnit() + "'");
		Unit unit = group.getDefaultUnit();
		for (double v : new double[] { 0, 0.05, 0.1, 0.25, 0.333333, 1, 1.05, 2.5, 9.96, 10, 12.34, 123.456, -0.4,
				-2.5, 1000 }) {
			System.out.println("value " + v + ": toString='" + unit.toString(v) + "' toStringUnit='"
					+ unit.toStringUnit(v) + "' round=" + unit.round(v) + " next=" + unit.getNextValue(v)
					+ " previous=" + unit.getPreviousValue(v));
		}
	}

	static void texts() {
		System.out.println("== texts");
		Translator trans = Application.getTranslator();
		System.out.println("deleteConfirm: '" + trans.get("DecalModel.msg.deleteConfirm", "decals/a b.png")
				.replace("\n", "\\n") + "'");
		for (String key : new String[] { "DecalModel.lbl.select", "DecalModel.lbl.choose",
				"DecalModel.preview.placeholder", "DecalModel.preview.noneSelected", "DecalModel.preview.usedBy",
				"DecalModel.preview.none", "DecalModel.preview.imageUnavailable", "DecalModel.but.delete",
				"DecalModel.msg.deleteTitle", "DecalModel.msg.noSelection", "DecalModel.msg.deleteFailed" }) {
			System.out.println(key + ": '" + trans.get(key) + "'");
		}
		System.out.println("componentOutside: '" + trans.get("DecalModel.preview.componentOutside", "X") + "'");
		System.out.println("componentInside: '" + trans.get("DecalModel.preview.componentInside", "X") + "'");
		// What the three texts would be through MessageFormat (their {0} and ''), as messages.properties
		// writes them; DecalModel and AppearancePanel call Translator.get(base, text) instead, which looks up
		// the key "<base>.<text>" and gives the text itself (above).
		System.out.println("intended deleteConfirm: '" + MessageFormat.format(trans.get("DecalModel.msg.deleteConfirm"),
				"decals/a b.png").replace("\n", "\\n") + "'");
		System.out.println("intended componentOutside: '"
				+ MessageFormat.format(trans.get("DecalModel.preview.componentOutside"), "X") + "'");
		System.out.println("intended componentInside: '"
				+ MessageFormat.format(trans.get("DecalModel.preview.componentInside"), "X") + "'");
	}
}
