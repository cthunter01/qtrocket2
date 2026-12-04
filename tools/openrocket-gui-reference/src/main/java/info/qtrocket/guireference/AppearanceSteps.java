package info.qtrocket.guireference;

import java.awt.Component;
import java.awt.Container;
import java.util.ArrayList;
import java.util.List;
import java.util.Set;

import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JComponent;
import javax.swing.JSpinner;
import javax.swing.JTabbedPane;
import javax.swing.border.TitledBorder;

import com.google.gson.JsonObject;

import info.openrocket.core.appearance.AppearanceBuilder;
import info.openrocket.core.appearance.DecalImage;
import info.openrocket.core.appearance.Decal.EdgeMode;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.LineStyle;
import info.openrocket.swing.gui.adaptors.BooleanModel;
import info.openrocket.swing.gui.adaptors.DecalModel;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.adaptors.EnumModel;
import info.openrocket.swing.gui.components.ColorChooserButton;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.configdialog.AppearancePanel;
import info.openrocket.swing.gui.configdialog.ComponentConfigDialog;
import info.openrocket.swing.gui.configdialog.RocketComponentConfig;
import info.openrocket.swing.gui.components.TextureComboBox;

/**
 * The edits of a version 4 step "appearance" on the Appearance tab (AppearancePanel) of OpenRocket's real
 * configuration dialog, done on its own widgets as a user does them: the tab selected first (and the Outside or Inside
 * tab of a component with separate inside and outside appearances), a check box clicked, an item chosen in a combo box,
 * a value typed into a spinner after its unit was chosen, a colour button clicked and its colour chooser answered, a
 * button clicked (Save as default style; Select file with its file chooser answered).
 * <p>
 * An edit names its widget by the name OpenRocket's AppearancePanel gives it (a field or a local variable; QtRocket's
 * widgets have these object names) and, for the 3D section's widgets, its side ("outside" or "inside"; the Left Side and
 * Right Side of a fin set), and has exactly one value member (README.md, version 4):
 * <ul>
 * <li>2D Figure Style: {@code colorDefault} (checked: "Use default style"), {@code saveAsDefault} (click: "Save as
 * default style"), {@code figureColorButton} (color: the chooser's answer), {@code LineStyle} (item: a LineStyle
 * constant);</li>
 * <li>3D Appearance: {@code customInside} (checked: separate inside and outside), {@code edgesComboBox} (item:
 * "outside" or "inside": "Appearance for edges"), and per side {@code materialDefault} (checked: "Use default
 * appearance"), {@code textureDropDown} (item: a decal image's name, or null for "&lt;none&gt;"),
 * {@code chooseTextureBtn} (file: the file chooser's answer), {@code colorButton} (color), {@code ScaleX},
 * {@code ScaleY}, {@code Shine}, {@code OffsetU}, {@code OffsetV}, {@code Opacity}, {@code Rotation} (text and unit),
 * {@code OpacityAffectsTexture} (checked) and {@code EdgeMode} (item: an EdgeMode constant: "Repeat").</li>
 * </ul>
 * Refused where QtRocket fixes one of OpenRocket's bugs (plan 12.4) that the edit shows: "Use default style" ticked
 * while the colour button shows another colour than the default (bug 56: the button writes it back as an explicit
 * colour), the line style's "Default style" row (bug 57: blank and inert; no item names it), "Use default appearance"
 * ticked on the Inside side (bug 60: it clears the outside appearance). No edit types into the hex fields (bug 58: a
 * focus loss drops the alpha), and Edit, Create texture and Delete of a texture are no edits (the decal editor, an
 * external program; bugs 62, 63, 101, 102).
 * <p>
 * Every edit in a dialog of several components (the main component with config listeners, Edit of a selection of
 * several) is refused: QtRocket's multi-component edit of the Appearance tab keeps each component's own values (the
 * user's decision U3; the deviations of QtRocket's gui/binding/AppearanceEditing.h), where OpenRocket's panel gives
 * the other components the main component's (bug 59's "Use default appearance", the untick's previous appearance,
 * the opacity's paint, the inside appearance: AppearancePanel.java:250-281, 614-628 and 871-884), so that its record
 * could not be QtRocket's reference.
 */
final class AppearanceSteps {

	private static final Translator trans = Application.getTranslator();

	/** The spinners of a side, by the properties their DoubleModels bind. */
	private static final Set<String> SPINNERS = Set.of("ScaleX", "ScaleY", "Shine", "OffsetU", "OffsetV", "Opacity",
			"Rotation");

	/** The widgets of a side (the 3D section of the outside or the inside appearance). */
	private static final Set<String> SIDE_FIELDS = Set.of("materialDefault", "textureDropDown", "chooseTextureBtn",
			"colorButton", "ScaleX", "ScaleY", "Shine", "OffsetU", "OffsetV", "Opacity", "Rotation",
			"OpacityAffectsTexture", "EdgeMode");

	/** The widgets of the dialog's whole tab (no side). */
	private static final Set<String> TAB_FIELDS = Set.of("colorDefault", "saveAsDefault", "figureColorButton",
			"LineStyle", "customInside", "edgesComboBox");

	private AppearanceSteps() {
	}

	/**
	 * One edit of the open dialog's Appearance tab (see the class comment); the dialogs it opens are answered through
	 * @p questions.
	 */
	static void edit(ComponentConfigDialog dialog, OpenRocketDocument document, JsonObject edit,
			DesignQuestions questions) {
		if (edit == null) {
			throw new IllegalArgumentException("an appearance step needs \"edit\"");
		}
		String field = Questions.string(edit, "field");
		if (field == null) {
			throw new IllegalArgumentException("an appearance edit names its \"field\"");
		}
		RocketComponentConfig configurator = (RocketComponentConfig) Reflection.get(ComponentConfigDialog.class, dialog,
				"configurator");
		AppearancePanel panel = (AppearancePanel) Reflection.get(RocketComponentConfig.class, configurator,
				"appearancePanel");
		if (panel == null) {
			throw new IllegalStateException("the dialog has no Appearance tab (a component of the selection is not"
					+ " massive)");
		}
		RocketComponent component = dialog.getComponent();
		if (!component.getConfigListeners().isEmpty()) {
			throw new IllegalStateException("an edit of the Appearance tab in a dialog of several components: QtRocket's"
					+ " multi-component edit keeps each component's own values (the user's decision U3, the deviations"
					+ " of gui/binding/AppearanceEditing.h, bug 59 among them), OpenRocket's gives the others the main"
					+ " component's: edit each component in a dialog of its own");
		}
		boolean sided = SIDE_FIELDS.contains(field);
		if (!sided && !TAB_FIELDS.contains(field)) {
			throw new IllegalArgumentException("the Appearance tab has no field " + field + " (" + TAB_FIELDS + ", per"
					+ " side " + SIDE_FIELDS + ")");
		}
		String side = Questions.string(edit, "side");
		Set<String> members = new java.util.HashSet<>(Set.of("field"));
		if (sided) {
			if (!"outside".equals(side) && !"inside".equals(side)) {
				throw new IllegalArgumentException("the field " + field + " needs \"side\": outside or inside");
			}
			members.add("side");
		}
		String value = valueMember(field);
		members.add(value);
		if (value.equals("text")) {
			members.add("unit");
		}
		Questions.members(edit, Set.of("field", value), members);

		// The tab brought into view as a user brings it: the Appearance tab selected.
		JTabbedPane tabs = (JTabbedPane) Reflection.get(RocketComponentConfig.class, configurator, "tabbedPane");
		int index = tabs.indexOfComponent(panel);
		if (tabs.getSelectedIndex() != index) {
			tabs.setSelectedIndex(index);
		}
		Container section = sided ? sideSection(panel, side) : null;
		Component widget = sided ? sideWidget(section, field) : tabWidget(panel, field);
		if (!widget.isShowing()) {
			throw new IllegalStateException("the field " + field + (sided ? " of the " + side : "") + " is not shown"
					+ (sided && side.equals("inside") ? " (the inside appearance shows only with customInside ticked)"
							: ""));
		}
		if (!widget.isEnabled()) {
			throw new IllegalStateException("the field " + field + (sided ? " of the " + side : "") + " is disabled");
		}
		switch (value) {
			case "checked" -> checked(dialog, component, field, side, (JCheckBox) widget,
					edit.get("checked").getAsBoolean());
			case "item" -> item(component, field, (JComboBox<?>) widget, DesignQuestions.optionalString(edit, "item"));
			case "text" -> typed(section, field, (JSpinner) widget, edit);
			case "color" -> questions.clickWith((JButton) widget,
					List.of(questions.colorChooser(edit.getAsJsonObject("color"))));
			case "file" -> questions.clickWith((JButton) widget, List.of(questions.openFile(edit.getAsJsonObject("file"))));
			case "click" -> {
				if (!edit.get("click").getAsBoolean()) {
					throw new IllegalArgumentException("a click is \"click\": true");
				}
				questions.clickWith((JButton) widget, List.of());
			}
			default -> throw new IllegalStateException("no value " + value);
		}
	}

	/** The value member of an edit of @p field. */
	private static String valueMember(String field) {
		return switch (field) {
			case "colorDefault", "customInside", "materialDefault", "OpacityAffectsTexture" -> "checked";
			case "LineStyle", "edgesComboBox", "textureDropDown", "EdgeMode" -> "item";
			case "figureColorButton", "colorButton" -> "color";
			case "chooseTextureBtn" -> "file";
			case "saveAsDefault" -> "click";
			default -> "text";
		};
	}

	/** A check box clicked, with the checks of bugs 56 and 60 (bug 59's dialog of several components is refused in edit()). */
	private static void checked(ComponentConfigDialog dialog, RocketComponent component, String field, String side,
			JCheckBox box, boolean checked) {
		if (box.isSelected() == checked) {
			throw new IllegalStateException("the check box " + field + " is " + checked + " already");
		}
		if (field.equals("materialDefault") && checked && side.equals("inside")) {
			throw new IllegalStateException("bug 60: OpenRocket's \"Use default appearance\" of the inside clears the"
					+ " outside appearance");
		}
		box.doClick(0);
		// What the click queued runs before the check (the colour button's listener of bug 56 runs at once).
		SimulationQuestions.flushQueue();
		if (field.equals("colorDefault") && checked && (component.getColor() != null
				|| component.getLineStyle() != null)) {
			throw new IllegalStateException("bug 56: OpenRocket's \"Use default style\" left the explicit colour "
					+ component.getColor() + " (the colour button wrote it back): tick it while the button shows the"
					+ " default colour");
		}
	}

	/** An item chosen in a combo box (bug 57: the line style's "Default style" row has no item name). */
	private static void item(RocketComponent component, String field, JComboBox<?> combo, String item) {
		Object found = null;
		switch (field) {
			case "LineStyle" -> found = enumItem(combo, item, LineStyle.class);
			case "EdgeMode" -> found = enumItem(combo, item, EdgeMode.class);
			case "edgesComboBox" -> {
				boolean finSet = component instanceof FinSet;
				String text = switch (item == null ? "" : item) {
					case "outside" -> trans.get(finSet ? "RocketCompCfg.tab.LeftSide" : "RocketCompCfg.tab.Outside");
					case "inside" -> trans.get(finSet ? "RocketCompCfg.tab.RightSide" : "RocketCompCfg.tab.Inside");
					default -> throw new IllegalArgumentException("the edges box's items are outside and inside");
				};
				for (int i = 0; i < combo.getItemCount(); i++) {
					if (text.equals(combo.getItemAt(i))) {
						found = combo.getItemAt(i);
					}
				}
			}
			case "textureDropDown" -> {
				for (int i = 0; i < combo.getItemCount(); i++) {
					Object element = combo.getItemAt(i);
					if (item == null ? i == 0
							: element instanceof DecalImage image && i > 0 && item.equals(image.getName())) {
						found = element;
					}
				}
			}
			default -> throw new IllegalStateException("no combo box " + field);
		}
		if (found == null) {
			throw new IllegalArgumentException("the combo box " + field + " has no item " + item);
		}
		if (combo.getSelectedItem() == found) {
			throw new IllegalStateException("the combo box " + field + " shows " + item + " already");
		}
		combo.setSelectedItem(found);
	}

	private static Object enumItem(JComboBox<?> combo, String item, Class<? extends Enum<?>> type) {
		for (int i = 0; i < combo.getItemCount(); i++) {
			if (type.isInstance(combo.getItemAt(i)) && ((Enum<?>) combo.getItemAt(i)).name().equals(item)) {
				return combo.getItemAt(i);
			}
		}
		if (item == null || item.isEmpty()) {
			throw new IllegalArgumentException("bug 57: OpenRocket's \"Default style\" row is blank and does nothing:"
					+ " name a " + type.getSimpleName() + " constant");
		}
		return null;
	}

	/** {"text", "unit"} typed into a spinner of a side, the unit chosen in its unit selector first. */
	private static void typed(Container section, String field, JSpinner spinner, JsonObject edit) {
		DoubleModel model = Questions.spinnerModel(spinner);
		UnitSelector selector = null;
		for (Component c : components(section)) {
			if (c instanceof UnitSelector s && s.getModel() == model) {
				selector = s;
			}
		}
		String unit = Questions.string(edit, "unit");
		if (selector != null) {
			if (unit == null) {
				throw new IllegalArgumentException("the field " + field + " has a unit selector: give the unit");
			}
			info.openrocket.core.unit.Unit chosen = Questions.unit(model.getUnitGroup(), unit);
			if (selector.getSelectedUnit() != chosen) {
				selector.setSelectedUnit(chosen);
			}
		} else if (unit != null && !model.getCurrentUnit().getUnit().equals(unit)) {
			throw new IllegalArgumentException("the field " + field + " shows '" + model.getCurrentUnit().getUnit()
					+ "', not '" + unit + "' (it has no unit selector)");
		}
		String text = Questions.string(edit, "text");
		double typed;
		try {
			typed = model.getCurrentUnit().fromUnit(new info.openrocket.core.util.ExpressionParser().parse(text));
		} catch (info.openrocket.core.util.InvalidExpressionException e) {
			throw new IllegalArgumentException("the field " + field + " does not take '" + text + "'", e);
		}
		if (typed == model.getValue()) {
			throw new IllegalStateException("the field " + field + " shows that value already");
		}
		spinner.getModel().setValue(text);
	}

	// ------------------------------------------------------------------ the widgets

	/** A widget of the whole tab: the 2D Figure Style's and the 3D Appearance's own. */
	private static Component tabWidget(AppearancePanel panel, String field) {
		switch (field) {
			case "figureColorButton":
				return (Component) Reflection.get(AppearancePanel.class, panel, "figureColorButton");
			case "customInside": {
				Component box = (Component) Reflection.get(AppearancePanel.class, panel, "customInside");
				if (box == null) {
					throw new IllegalStateException("the component has no separate inside appearance");
				}
				return box;
			}
			default:
				break;
		}
		Container figure = titled(panel, trans.get("AppearanceCfg.TitledBorder.2DFigureStyle"));
		Container appearance = titled(panel, trans.get("AppearanceCfg.TitledBorder.3DAppearance"));
		List<Component> candidates = field.equals("edgesComboBox") ? List.of(appearance.getComponents())
				: components(figure);
		for (Component c : candidates) {
			switch (field) {
				case "colorDefault" -> {
					if (c instanceof JCheckBox b && trans.get("RocketCompCfg.checkbox.Usedefaultcolor").equals(b.getText())) {
						return c;
					}
				}
				case "saveAsDefault" -> {
					if (c instanceof JButton b && trans.get("RocketCompCfg.but.Saveasdefstyle").equals(b.getText())) {
						return c;
					}
				}
				case "LineStyle" -> {
					if (c instanceof JComboBox<?> combo && combo.getModel() instanceof EnumModel<?> m
							&& "LineStyle".equals(Reflection.get(EnumModel.class, m, "valueName"))) {
						return c;
					}
				}
				case "edgesComboBox" -> {
					if (c instanceof JComboBox<?> combo && !(combo.getModel() instanceof EnumModel<?>)
							&& !(combo instanceof TextureComboBox)) {
						return c;
					}
				}
				default -> throw new IllegalStateException("no field " + field);
			}
		}
		throw new IllegalStateException("the Appearance tab has no " + field);
	}

	/** The panel of @p root whose titled border has the title @p title. */
	private static Container titled(Container root, String title) {
		for (Component c : components(root)) {
			if (c instanceof JComponent j && j.getBorder() instanceof TitledBorder t && title.equals(t.getTitle())) {
				return j;
			}
		}
		throw new IllegalStateException("the Appearance tab has no section " + title);
	}

	/**
	 * The section of @p side: the panel that holds the texture box over the panel's outside (ab) or inside (insideAb)
	 * appearance builder, brought into view (the Outside or Inside tab of a component with separate appearances
	 * selected).
	 */
	private static Container sideSection(AppearancePanel panel, String side) {
		AppearanceBuilder builder = (AppearanceBuilder) Reflection.get(AppearancePanel.class, panel,
				side.equals("outside") ? "ab" : "insideAb");
		if (builder == null) {
			throw new IllegalStateException("the component has no inside appearance");
		}
		List<Component> roots = new ArrayList<>(components(panel));
		JTabbedPane sides = (JTabbedPane) Reflection.get(AppearancePanel.class, panel, "outsideInsidePane");
		if (sides != null) {
			roots.addAll(components(sides));
		}
		for (Component c : roots) {
			if (c instanceof TextureComboBox box && box.getModel() instanceof DecalModel model
					&& Reflection.get(DecalModel.class, model, "ab") == builder) {
				Container section = box.getParent().getParent();
				if (sides != null && sides.indexOfComponent(section) >= 0 && sides.isShowing()) {
					int index = sides.indexOfComponent(section);
					if (sides.getSelectedIndex() != index) {
						sides.setSelectedIndex(index);
					}
				}
				return section;
			}
		}
		throw new IllegalStateException("the Appearance tab has no section of the " + side);
	}

	/** A widget of a side's section. */
	private static Component sideWidget(Container section, String field) {
		for (Component c : components(section)) {
			boolean found = switch (field) {
				case "materialDefault" -> c instanceof JCheckBox b
						&& trans.get("AppearanceCfg.lbl.Usedefault").equals(b.getText());
				case "textureDropDown" -> c instanceof TextureComboBox;
				case "chooseTextureBtn" -> c instanceof JButton b && trans.get("DecalModel.lbl.choose").equals(b.getText());
				case "colorButton" -> c instanceof ColorChooserButton;
				case "OpacityAffectsTexture" -> c instanceof JCheckBox b && b.getAction() instanceof BooleanModel m
						&& "OpacityAffectsTexture".equals(Reflection.get(BooleanModel.class, m, "valueName"));
				case "EdgeMode" -> c instanceof JComboBox<?> combo && combo.getModel() instanceof EnumModel<?> m
						&& "EdgeMode".equals(Reflection.get(EnumModel.class, m, "valueName"));
				default -> SPINNERS.contains(field) && c instanceof JSpinner s
						&& s.getModel().getClass().getEnclosingClass() == DoubleModel.class
						&& field.equals(Reflection.get(DoubleModel.class, Questions.spinnerModel(s), "valueName"));
			};
			if (found) {
				return c;
			}
		}
		throw new IllegalStateException("the section has no field " + field);
	}

	/** Every component below @p root, depth first (not into spinners, combo boxes and the inner tabbed pane's pages). */
	static List<Component> components(Component root) {
		List<Component> out = new ArrayList<>();
		out.add(root);
		if (root instanceof Container k && !(root instanceof JSpinner) && !(root instanceof JComboBox)) {
			for (Component c : k.getComponents()) {
				out.addAll(components(c));
			}
		}
		return out;
	}
}
