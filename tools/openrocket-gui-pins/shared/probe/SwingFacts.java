package probe;

import info.openrocket.swing.gui.adaptors.BooleanModel;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.adaptors.EnumModel;
import info.openrocket.swing.gui.adaptors.IntegerModel;
import info.openrocket.swing.gui.components.ColorChooserButton;
import info.openrocket.swing.gui.components.DescriptionArea;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.widgets.DropdownButton;
import info.openrocket.swing.gui.widgets.GroupableAndSearchableComboBox;
import info.openrocket.swing.gui.widgets.KebabMenu;
import info.openrocket.swing.gui.widgets.PlaceholderTextField;
import net.miginfocom.swing.MigLayout;

import java.awt.Color;
import java.awt.Component;
import java.awt.Container;
import java.awt.LayoutManager;
import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Enumeration;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.ResourceBundle;
import java.util.TreeMap;
import java.util.function.Predicate;
import javax.swing.AbstractButton;
import javax.swing.Action;
import javax.swing.ButtonModel;
import javax.swing.ComboBoxModel;
import javax.swing.JCheckBox;
import javax.swing.JCheckBoxMenuItem;
import javax.swing.JComboBox;
import javax.swing.JComponent;
import javax.swing.JEditorPane;
import javax.swing.JLabel;
import javax.swing.JList;
import javax.swing.JMenu;
import javax.swing.JMenuItem;
import javax.swing.JPopupMenu;
import javax.swing.JRadioButton;
import javax.swing.JRadioButtonMenuItem;
import javax.swing.JScrollBar;
import javax.swing.JScrollPane;
import javax.swing.JSeparator;
import javax.swing.JSlider;
import javax.swing.JSpinner;
import javax.swing.JTabbedPane;
import javax.swing.JTable;
import javax.swing.JTextArea;
import javax.swing.JTextField;
import javax.swing.JToggleButton;
import javax.swing.JTree;
import javax.swing.JViewport;
import javax.swing.KeyStroke;
import javax.swing.ListCellRenderer;
import javax.swing.ListModel;
import javax.swing.border.Border;
import javax.swing.border.CompoundBorder;
import javax.swing.border.TitledBorder;
import javax.swing.plaf.basic.BasicSplitPaneDivider;
import javax.swing.table.TableModel;

/**
 * What OpenRocket's Swing widgets show, as the families design-tab and appearance-panel record it (Milestone 5, run 1,
 * part N3): a walk of a Swing hierarchy into entries, each a small JSON object (the probes print one per line, the
 * generators turn them into the families' tables), and the reverse lookup of a text's keys in OpenRocket's English
 * messages.properties.
 * <p>
 * An entry has a "kind" and the members that apply to it (none is printed at its default):
 * <ul>
 * <li>"parent": the index of the entry it lives in (a menu, a tabbed pane's tab, a titled border, a popup, a combo box
 * whose popup holds extra buttons), among the entries of the same walk; -1 (left out) for the walk's top level</li>
 * <li>"text": the text the widget shows (a label's, button's, menu item's or check box's text, a spinner's or a
 * field's text, a combo box's selected item as its renderer shows it, a unit selector's unit, a tab's title)</li>
 * <li>"keys": the keys of messages.properties whose English text is "text" and that the translator was asked for (none
 * for a text OpenRocket does not translate, such as an example design's title; of a text that is the English of several:
 * those the translator was asked for while the surface was made, else since the probe started, then those whose
 * ".ttip" or ".desc" sibling is the tooltip or accessible description, then those beside the tooltip's one key;
 * several only where none of these tells them apart; left out when there is none, and for the values a widget shows:
 * a field's, text area's or spinner's text)</li>
 * <li>"tip", "tipKeys": the tooltip and its keys</li>
 * <li>"name": the property the widget's OpenRocket model binds (DoubleModel, BooleanModel, EnumModel and
 * IntegerModel's valueName: "Length", "ScaleX", "LineStyle"), which QtRocket gives the widget as its objectName</li>
 * <li>"value": a spinner's or slider's model value in SI units (DoubleModel.getValue(), exact), "unit" its current unit;
 * a JSlider's "min", "max" and "position"</li>
 * <li>"color": a ColorChooserButton's selected colour [r, g, b, a]</li>
 * <li>"placeholder": a PlaceholderTextField's placeholder</li>
 * <li>"items": a combo box's or list's items as their renderer shows them, "selectedIndex" a combo box's</li>
 * <li>"columns", "rows": a table's column names and row count</li>
 * <li>"selected": a check box's, toggle's, radio button's or check menu item's state (true only), a tabbed pane's
 * selected index</li>
 * <li>"enabled": false for a disabled widget; "visible": false for a hidden one (its children are not walked, but for
 * a tab's page, which a tabbed pane hides unless its tab is selected)</li>
 * <li>"editable": false for a text field that is not editable, true for an editable combo box</li>
 * <li>"accelerator" (KeyStroke.toString()) and "mnemonic" (the character) of a menu item, "icon": true when a widget
 * has an icon</li>
 * <li>"cell": the MigLayout constraints of a widget in a container that has them and is marked for it (the ribbon's
 * cells)</li>
 * </ul>
 * The kinds: MENU, ITEM, CHECKITEM, RADIOITEM, SEPARATOR, KEBAB (OpenRocket's kebab menu), BUTTON, DROPDOWN (a
 * DropdownButton; its items follow as ITEMs), TOGGLE, CHECK, RADIO, COMBO, SPINNER, SLIDER, FIELD, TEXTAREA, LABEL,
 * UNIT, COLOR, LIST, TABLE, TREE, DESCRIPTION (a DescriptionArea: no text), TABS, TAB, BORDER (a titled border's
 * panel), POPUP.
 */
public final class SwingFacts {

	private SwingFacts() {
	}

	// ------------------------------------------------------------------------------------ the keys

	private static Map<String, List<String>> keysByText;
	private static ResourceBundle bundle;

	/** OpenRocket's English messages.properties (the bundle OpenRocket's translator reads in en_US). */
	static synchronized ResourceBundle bundle() {
		if (bundle == null) {
			bundle = ResourceBundle.getBundle("l10n.messages", Locale.US);
		}
		return bundle;
	}

	private static synchronized Map<String, List<String>> keysByText() {
		if (keysByText == null) {
			keysByText = new TreeMap<>();
			ResourceBundle b = bundle();
			for (Enumeration<String> e = b.getKeys(); e.hasMoreElements();) {
				String key = e.nextElement();
				keysByText.computeIfAbsent(b.getString(key), k -> new ArrayList<>()).add(key);
			}
			for (List<String> keys : keysByText.values()) {
				Collections.sort(keys);
			}
		}
		return keysByText;
	}

	/** The text of @p key, or null. */
	static String message(String key) {
		ResourceBundle b = bundle();
		return b.containsKey(key) ? b.getString(key) : null;
	}

	/**
	 * The keys the translator was asked for while the surface being walked was made (RecordingTranslator.since()), or
	 * null: keysOf() keeps those of a text's keys that are among them, when any is.
	 */
	public static java.util.Set<String> window;

	/**
	 * The keys the translator was asked for since the probe started (RecordingTranslator.since(0)), or null: where
	 * none of a text's keys is in window (a text an object made before the surface shows, such as an action's),
	 * keysOf() keeps those that are among them, when any is.
	 */
	public static java.util.Set<String> asked;

	/**
	 * The keys whose English text is @p text, sorted, but only those the translator was asked for (window or asked,
	 * when the probe records them: none when it was asked for none of them, as for a text OpenRocket does not
	 * translate, such as an example design's title); where there are several, those asked for while the surface was
	 * made (window) when any is, else those asked for at all (asked) when any is, then those whose ".ttip" or ".desc"
	 * sibling is @p hint (the widget's tooltip or accessible description) when any is.
	 */
	public static List<String> keysOf(String text, String hint) {
		if (text == null || text.isEmpty()) {
			return List.of();
		}
		List<String> keys = keysByText().get(text);
		if (keys == null && text.startsWith("<html>")) {
			// A text OpenRocket wraps in HTML (a component button's two lines): its words.
			String plain = text.replaceAll("(?i)<br\\s*/?>", " ").replaceAll("<[^>]*>", "").replace("&nbsp;", " ")
					.replaceAll("\\s+", " ").trim();
			keys = keysByText().get(plain);
		}
		if (keys == null) {
			return List.of();
		}
		if (window != null || asked != null) {
			List<String> requested = new ArrayList<>();
			for (String key : keys) {
				if (window != null && window.contains(key) || asked != null && asked.contains(key)) {
					requested.add(key);
				}
			}
			if (requested.isEmpty()) {
				return List.of();
			}
			keys = requested;
		}
		for (java.util.Set<String> record : java.util.Arrays.asList(window, asked)) {
			if (keys.size() > 1 && record != null) {
				List<String> kept = new ArrayList<>();
				for (String key : keys) {
					if (record.contains(key)) {
						kept.add(key);
					}
				}
				if (!kept.isEmpty()) {
					keys = kept;
					break;
				}
			}
		}
		if (keys.size() > 1 && hint != null) {
			List<String> matching = new ArrayList<>();
			for (String key : keys) {
				if (hint.equals(message(key + ".ttip")) || hint.equals(message(key + ".desc"))) {
					matching.add(key);
				}
			}
			if (!matching.isEmpty()) {
				return matching;
			}
		}
		return keys;
	}

	// ------------------------------------------------------------------------------------ JSON

	/** A JSON object written in the order its members are put. */
	public static final class Json {
		private final StringBuilder sb = new StringBuilder("{");
		private boolean first = true;

		private Json key(String key) {
			if (!first) {
				sb.append(", ");
			}
			first = false;
			string(sb, key);
			sb.append(": ");
			return this;
		}

		public Json put(String key, String value) {
			if (value == null) {
				return this;
			}
			key(key);
			string(sb, value);
			return this;
		}

		public Json put(String key, boolean value) {
			key(key);
			sb.append(value);
			return this;
		}

		public Json put(String key, long value) {
			key(key);
			sb.append(value);
			return this;
		}

		/** A double as Java 17's Double.toString() writes it (a string for NaN and the infinities). */
		public Json put(String key, double value) {
			key(key);
			if (Double.isNaN(value) || Double.isInfinite(value)) {
				string(sb, Double.toString(value));
			} else {
				sb.append(Double.toString(value));
			}
			return this;
		}

		public Json putStrings(String key, List<String> values) {
			if (values == null) {
				return this;
			}
			key(key);
			sb.append('[');
			for (int i = 0; i < values.size(); i++) {
				if (i > 0) {
					sb.append(", ");
				}
				if (values.get(i) == null) {
					sb.append("null");
				} else {
					string(sb, values.get(i));
				}
			}
			sb.append(']');
			return this;
		}

		public Json putInts(String key, int... values) {
			key(key);
			sb.append('[');
			for (int i = 0; i < values.length; i++) {
				sb.append(i > 0 ? ", " : "").append(values[i]);
			}
			sb.append(']');
			return this;
		}

		/** A member holding another object. */
		public Json put(String key, Json value) {
			if (value == null) {
				return this;
			}
			key(key);
			sb.append(value);
			return this;
		}

		@Override
		public String toString() {
			return sb + "}";
		}

		static void string(StringBuilder out, String s) {
			out.append('"');
			for (int i = 0; i < s.length(); i++) {
				char c = s.charAt(i);
				switch (c) {
				case '"' -> out.append("\\\"");
				case '\\' -> out.append("\\\\");
				case '\n' -> out.append("\\n");
				case '\r' -> out.append("\\r");
				case '\t' -> out.append("\\t");
				default -> {
					if (c < 0x20 || c > 0x7e) {
						out.append(String.format(Locale.ROOT, "\\u%04x", (int) c));
					} else {
						out.append(c);
					}
				}
				}
			}
			out.append('"');
		}
	}

	// ------------------------------------------------------------------------------------ reflection

	/** The field @p name of @p o (its class or a superclass), or null when there is none. */
	public static Object field(Object o, String name) {
		Class<?> c = o.getClass();
		while (c != null) {
			try {
				Field f = c.getDeclaredField(name);
				f.setAccessible(true);
				return f.get(o);
			} catch (NoSuchFieldException e) {
				c = c.getSuperclass();
			} catch (IllegalAccessException e) {
				throw new IllegalStateException(e);
			}
		}
		return null;
	}

	/** The outer instance of an inner class's object (javac's this$0), or null. */
	static Object outer(Object o) {
		return o == null ? null : field(o, "this$0");
	}

	/** The DoubleModel behind a spinner's, slider's or unit selector's model, or null. */
	static DoubleModel doubleModel(Component c) {
		Object model = null;
		if (c instanceof JSpinner s) {
			model = outer(s.getModel());
		} else if (c instanceof JSlider s) {
			model = outer(s.getModel());
		} else if (c instanceof UnitSelector u) {
			model = field(u, "model");
		}
		return model instanceof DoubleModel d ? d : null;
	}

	/** The property the widget's model binds (its valueName), or null. */
	public static String modelName(Component c) {
		Object model = null;
		DoubleModel d = doubleModel(c);
		if (d != null) {
			model = d;
		} else if (c instanceof JSpinner s) {
			model = outer(s.getModel());
		} else if (c instanceof AbstractButton b) {
			Action action = b.getAction();
			model = action instanceof BooleanModel ? action : null;
		} else if (c instanceof JComboBox<?> b) {
			model = b.getModel();
		}
		if (model instanceof DoubleModel || model instanceof BooleanModel || model instanceof EnumModel<?>
				|| model instanceof IntegerModel) {
			Object name = field(model, "valueName");
			// A DoubleModel of a value, bound to no property, is named "Constant value".
			return name instanceof String s && !s.equals("Constant value") ? s : null;
		}
		return null;
	}

	// ------------------------------------------------------------------------------------ the entries

	/** What DropdownButton appends to its text (DropdownButton.DROPDOWN_INDICATOR). */
	static final String DROPDOWN_INDICATOR = "  \u007C \u25BC ";

	/** The text a combo box's or list's renderer shows for @p value. */
	@SuppressWarnings({ "unchecked", "rawtypes" })
	static String rendered(ListCellRenderer renderer, Object value, int index) {
		if (renderer == null) {
			return String.valueOf(value);
		}
		Component r = renderer.getListCellRendererComponent(new JList(), value, index, false, false);
		if (r instanceof JLabel l) {
			return l.getText();
		}
		if (r instanceof AbstractButton b) {
			return b.getText();
		}
		return String.valueOf(value);
	}

	static List<String> comboItems(JComboBox<?> combo) {
		List<String> items = new ArrayList<>();
		ComboBoxModel<?> model = combo.getModel();
		for (int i = 0; i < model.getSize(); i++) {
			items.add(rendered(combo.getRenderer(), model.getElementAt(i), i));
		}
		return items;
	}

	@SuppressWarnings("rawtypes")
	static List<String> listItems(JList<?> list) {
		List<String> items = new ArrayList<>();
		ListModel model = list.getModel();
		for (int i = 0; i < model.getSize(); i++) {
			items.add(rendered(list.getCellRenderer(), model.getElementAt(i), i));
		}
		return items;
	}

	static String tip(Component c) {
		return c instanceof JComponent j ? j.getToolTipText() : null;
	}

	static String accessibleDescription(Component c) {
		return c.getAccessibleContext() == null ? null : c.getAccessibleContext().getAccessibleDescription();
	}

	/** Adds "text" and its keys, and "tip" and its keys, to @p e. */
	static void texts(Json e, Component c, String text) {
		texts(e, c, text, true);
	}

	/**
	 * Adds "text" and, when @p lookUp (a text from OpenRocket's messages, not a value the user types), its keys, and
	 * "tip" and its keys, to @p e.
	 */
	static void texts(Json e, Component c, String text, boolean lookUp) {
		String tip = tip(c);
		List<String> tipKeys = tip == null || tip.isEmpty() ? List.of() : keysOf(tip, null);
		if (text != null && !text.isEmpty()) {
			e.put("text", text);
			List<String> keys = lookUp ? keysOf(text, tip != null ? tip : accessibleDescription(c)) : List.of();
			keys = besideTipKey(keys, tipKeys);
			if (!keys.isEmpty()) {
				e.putStrings("keys", keys);
			}
		}
		if (tip != null && !tip.isEmpty()) {
			e.put("tip", tip);
			if (!tipKeys.isEmpty()) {
				e.putStrings("tipKeys", tipKeys);
			}
		}
	}

	/**
	 * Of several @p keys of a text, those beside the one key of its tooltip (whose prefix, all but its last two
	 * dot-separated parts, they share: RocketActions.EditAct.Edit beside RocketActions.EditAct.ttip.Edit), when any is.
	 */
	static List<String> besideTipKey(List<String> keys, List<String> tipKeys) {
		if (keys.size() < 2 || tipKeys.size() != 1) {
			return keys;
		}
		String[] parts = tipKeys.get(0).split("\\.");
		if (parts.length < 3) {
			return keys;
		}
		String prefix = String.join(".", java.util.Arrays.copyOf(parts, parts.length - 2)) + ".";
		List<String> kept = new ArrayList<>();
		for (String key : keys) {
			if (key.startsWith(prefix)) {
				kept.add(key);
			}
		}
		return kept.isEmpty() ? keys : kept;
	}

	/** The title of a component's titled border (also inside a compound border), or null. */
	static String titledBorder(Component c) {
		if (!(c instanceof JComponent j)) {
			return null;
		}
		Border b = j.getBorder();
		while (b instanceof CompoundBorder cb) {
			if (cb.getOutsideBorder() instanceof TitledBorder t) {
				return t.getTitle();
			}
			b = cb.getInsideBorder();
		}
		return b instanceof TitledBorder t ? t.getTitle() : null;
	}

	static String kindOf(Component c) {
		if (c instanceof KebabMenu) {
			return "KEBAB";
		}
		if (c instanceof JMenu) {
			return "MENU";
		}
		if (c instanceof JCheckBoxMenuItem) {
			return "CHECKITEM";
		}
		if (c instanceof JRadioButtonMenuItem) {
			return "RADIOITEM";
		}
		if (c instanceof JMenuItem) {
			return "ITEM";
		}
		if (c instanceof JSeparator || c instanceof JPopupMenu.Separator) {
			return "SEPARATOR";
		}
		if (c instanceof ColorChooserButton) {
			return "COLOR";
		}
		if (c instanceof DropdownButton) {
			return "DROPDOWN";
		}
		if (c instanceof JCheckBox) {
			return "CHECK";
		}
		if (c instanceof JRadioButton) {
			return "RADIO";
		}
		if (c instanceof JToggleButton) {
			return "TOGGLE";
		}
		if (c instanceof AbstractButton) {
			return "BUTTON";
		}
		if (c instanceof JComboBox<?>) {
			return "COMBO";
		}
		if (c instanceof JSpinner) {
			return "SPINNER";
		}
		if (c instanceof JSlider) {
			return "SLIDER";
		}
		if (c instanceof UnitSelector) {
			return "UNIT";
		}
		if (c instanceof JLabel) {
			return "LABEL";
		}
		if (c instanceof JTextArea) {
			return "TEXTAREA";
		}
		if (c instanceof JTextField) {
			return "FIELD";
		}
		if (c instanceof JList<?>) {
			return "LIST";
		}
		if (c instanceof JTable) {
			return "TABLE";
		}
		if (c instanceof JTree) {
			return "TREE";
		}
		if (c instanceof DescriptionArea) {
			return "DESCRIPTION";
		}
		return null;
	}

	/** The entry of a widget @p c of the kind @p kind (kindOf()), without "parent". */
	public static Json describe(Component c, String kind) {
		Json e = new Json().put("kind", kind);
		String name = modelName(c);
		e.put("name", name);
		switch (kind) {
		case "MENU", "ITEM", "CHECKITEM", "RADIOITEM", "KEBAB" -> {
			JMenuItem item = (JMenuItem) c;
			texts(e, c, item.getText());
			if (!(c instanceof JMenu)) {
				KeyStroke k = item.getAccelerator();
				if (k != null) {
					e.put("accelerator", k.toString());
				}
			}
			if (item.getMnemonic() != 0) {
				e.put("mnemonic", String.valueOf((char) item.getMnemonic()));
			}
			if (c instanceof JCheckBoxMenuItem || c instanceof JRadioButtonMenuItem) {
				if (item.isSelected()) {
					e.put("selected", true);
				}
			}
			if (item.getIcon() != null) {
				e.put("icon", true);
			}
		}
		case "SEPARATOR" -> {
		}
		case "COLOR" -> {
			Color color = ((ColorChooserButton) c).getSelectedColor();
			if (color != null) {
				e.putInts("color", color.getRed(), color.getGreen(), color.getBlue(), color.getAlpha());
			}
			texts(e, c, ((AbstractButton) c).getText());
		}
		case "BUTTON", "DROPDOWN", "TOGGLE", "CHECK", "RADIO" -> {
			AbstractButton b = (AbstractButton) c;
			texts(e, c, b.getText());
			if (kind.equals("DROPDOWN") && b.getText() != null && b.getText().endsWith(DROPDOWN_INDICATOR)) {
				// The keys of the text without the indicator DropdownButton appends.
				String plain = b.getText().substring(0, b.getText().length() - DROPDOWN_INDICATOR.length());
				List<String> keys = keysOf(plain, tip(c));
				if (!keys.isEmpty()) {
					e.putStrings("keys", keys);
				}
			}
			if (!kind.equals("BUTTON") && !kind.equals("DROPDOWN")) {
				ButtonModel m = b.getModel();
				if (m != null && m.isSelected()) {
					e.put("selected", true);
				}
			}
			if (b.getIcon() != null) {
				e.put("icon", true);
			}
		}
		case "COMBO" -> {
			JComboBox<?> combo = (JComboBox<?>) c;
			int index = combo.getSelectedIndex();
			Object selected = combo.getSelectedItem();
			texts(e, c, selected == null ? null : rendered(combo.getRenderer(), selected, index));
			e.putStrings("items", comboItems(combo));
			e.put("selectedIndex", index);
			if (combo.isEditable()) {
				e.put("editable", true);
			}
		}
		case "SPINNER" -> {
			JSpinner s = (JSpinner) c;
			String text = s.getEditor() instanceof JSpinner.DefaultEditor d ? d.getTextField().getText()
					: String.valueOf(s.getValue());
			texts(e, c, text, false);
			DoubleModel d = doubleModel(c);
			if (d != null) {
				e.put("value", d.getValue());
				e.put("unit", d.getCurrentUnit().getUnit());
			}
		}
		case "SLIDER" -> {
			JSlider s = (JSlider) c;
			texts(e, c, null);
			e.put("min", s.getMinimum()).put("max", s.getMaximum()).put("position", s.getValue());
			DoubleModel d = doubleModel(c);
			if (d != null) {
				e.put("value", d.getValue());
			}
		}
		case "UNIT", "LABEL" -> {
			JLabel l = (JLabel) c;
			texts(e, c, l.getText());
			if (l.getIcon() != null) {
				e.put("icon", true);
			}
		}
		case "FIELD", "TEXTAREA" -> {
			javax.swing.text.JTextComponent t = (javax.swing.text.JTextComponent) c;
			texts(e, c, t.getText(), false);
			if (c instanceof PlaceholderTextField p && p.getPlaceholder() != null) {
				e.put("placeholder", p.getPlaceholder());
			}
			if (!t.isEditable()) {
				e.put("editable", false);
			}
		}
		case "LIST" -> {
			texts(e, c, null);
			e.putStrings("items", listItems((JList<?>) c));
		}
		case "TABLE" -> {
			JTable t = (JTable) c;
			texts(e, c, null);
			TableModel model = t.getModel();
			List<String> columns = new ArrayList<>();
			for (int i = 0; i < t.getColumnCount(); i++) {
				columns.add(t.getColumnName(i));
			}
			e.putStrings("columns", columns);
			e.put("rows", model.getRowCount());
		}
		case "TREE", "DESCRIPTION" -> texts(e, c, null);
		default -> throw new IllegalStateException(kind);
		}
		if (!c.isEnabled()) {
			e.put("enabled", false);
		}
		if (!c.isVisible()) {
			e.put("visible", false);
		}
		return e;
	}

	// ------------------------------------------------------------------------------------ the walk

	/** Receives the entries of a walk: one printed line each. */
	public interface Sink {
		/** Adds @p entry (its "parent" already put) and returns its index. */
		int add(Json entry);
	}

	/** A walk's options. */
	public static final class Options {
		/** The containers whose children get their MigLayout constraints as "cell". */
		public final List<Container> cellContainers = new ArrayList<>();
		/** Skips a component (and its children) when it holds. */
		public Predicate<Component> skip = c -> false;
		/** Walks the pages of every tab of a tabbed pane when it holds for the pane (else only the selected one). */
		public Predicate<JTabbedPane> allPages = t -> true;
		/**
		 * Walks the page of a tab in summary when it holds for the pane and the tab's index: only the widgets that
		 * hold a menu or extra entries (menuBearing()), with those entries and the titled borders around them.
		 */
		public java.util.function.BiPredicate<JTabbedPane, Integer> summaryPage = (t, i) -> false;
	}

	/** Whether @p c holds a menu or extra entries a walk lists below it: a menu, a dropdown, a combo box's buttons. */
	static boolean menuBearing(Component c) {
		if (c instanceof JMenu || c instanceof DropdownButton) {
			return true;
		}
		return c instanceof GroupableAndSearchableComboBox<?, ?> combo
				&& field(combo, "extraGroupPopupWidgets") instanceof Component[] widgets && widgets.length > 0;
	}

	/** Whether @p c or a widget below it is menuBearing(). */
	static boolean holdsMenuBearing(Component c) {
		if (menuBearing(c)) {
			return true;
		}
		if (c instanceof JComboBox<?> || c instanceof JSpinner) {
			return false;
		}
		if (c instanceof JTabbedPane t) {
			for (int i = 0; i < t.getTabCount(); i++) {
				if (t.getComponentAt(i) != null && holdsMenuBearing(t.getComponentAt(i))) {
					return true;
				}
			}
			return false;
		}
		if (c instanceof Container k) {
			for (Component child : k.getComponents()) {
				if (holdsMenuBearing(child)) {
					return true;
				}
			}
		}
		return false;
	}

	/** A walk that adds the entries of the widgets below a container to a sink, in the order Swing holds them. */
	public static final class Walk {
		private final Sink sink;
		private final Options options;
		/** Inside a page walked in summary (Options.summaryPage). */
		private boolean summary;

		public Walk(Sink sink, Options options) {
			this.sink = sink;
			this.options = options;
		}

		private int add(Json entry, int parent, Component c) {
			if (parent >= 0) {
				entry.put("parent", parent);
			}
			if (c != null && c.getParent() != null && options.cellContainers.contains(c.getParent())) {
				LayoutManager layout = c.getParent().getLayout();
				if (layout instanceof MigLayout mig && mig.getComponentConstraints(c) instanceof String s) {
					entry.put("cell", s);
				}
			}
			return sink.add(entry);
		}

		/** Walks the children of @p container under the entry @p parent. */
		public void children(Container container, int parent) {
			for (Component child : container.getComponents()) {
				component(child, parent);
			}
		}

		/** Walks @p c under the entry @p parent. */
		public void component(Component c, int parent) {
			if (options.skip.test(c) || c instanceof JScrollBar || c instanceof BasicSplitPaneDivider) {
				return;
			}
			if (summary && !holdsMenuBearing(c)) {
				return;
			}
			if (c instanceof JViewport v) {
				if (v.getView() != null) {
					component(v.getView(), parent);
				}
				return;
			}
			if (c instanceof JScrollPane s && !(c instanceof DescriptionArea)) {
				int index = parent;
				String title = titledBorder(c);
				if (title != null) {
					index = add(border(c, title), parent, c);
				}
				if (s.getViewport() != null && s.getViewport().getView() != null) {
					component(s.getViewport().getView(), index);
				}
				return;
			}
			if (c instanceof JEditorPane) {
				return;
			}
			if (c instanceof JTabbedPane tabs) {
				tabs(tabs, parent);
				return;
			}
			String kind = kindOf(c);
			if (kind != null) {
				int index = add(describe(c, kind), parent, c);
				// What a menu-bearing widget holds is listed whole, also in a summary.
				boolean outer = summary;
				summary = false;
				if (c instanceof JMenu menu && c.isVisible()) {
					popup(menu.getPopupMenu(), index);
				} else if (c instanceof DropdownButton d && c.isVisible()) {
					popup(d.getPopupMenu(), index);
				} else if (c instanceof GroupableAndSearchableComboBox<?, ?> combo && c.isVisible()) {
					Object extras = field(combo, "extraGroupPopupWidgets");
					if (extras instanceof Component[] widgets) {
						for (Component w : widgets) {
							component(w, index);
						}
					}
				}
				summary = outer;
				return;
			}
			if (c instanceof Container k) {
				int index = parent;
				String title = titledBorder(c);
				if (title != null) {
					index = add(border(c, title), parent, c);
				}
				if (c.isVisible()) {
					children(k, index);
				}
			}
		}

		private Json border(Component c, String title) {
			Json e = new Json().put("kind", "BORDER");
			texts(e, c, title);
			if (!c.isVisible()) {
				e.put("visible", false);
			}
			return e;
		}

		/**
		 * A tab's page under the entry @p parent: walked whether or not it is the selected one (a tabbed pane hides
		 * the pages of the other tabs; their widgets' own visibility counts).
		 */
		public void page(Component page, int parent) {
			if (page == null || options.skip.test(page) || (summary && !holdsMenuBearing(page))) {
				return;
			}
			if (page instanceof JScrollPane s && !(page instanceof DescriptionArea)) {
				if (s.getViewport() != null && s.getViewport().getView() != null) {
					page(s.getViewport().getView(), parent);
				}
				return;
			}
			if (kindOf(page) == null && !(page instanceof JTabbedPane) && page instanceof Container k) {
				String title = titledBorder(page);
				children(k, title == null ? parent : add(border(page, title), parent, page));
				return;
			}
			component(page, parent);
		}

		/** The items of @p popup under the entry @p parent. */
		public void popup(JPopupMenu popup, int parent) {
			for (Component child : popup.getComponents()) {
				component(child, parent);
			}
		}

		/** A tabbed pane: its entry, then each tab with its page. */
		public void tabs(JTabbedPane tabs, int parent) {
			Json e = new Json().put("kind", "TABS").put("selected", tabs.getSelectedIndex());
			if (!tabs.isEnabled()) {
				e.put("enabled", false);
			}
			if (!tabs.isVisible()) {
				e.put("visible", false);
			}
			int index = add(e, parent, tabs);
			if (!tabs.isVisible()) {
				return;
			}
			boolean pages = options.allPages.test(tabs);
			for (int i = 0; i < tabs.getTabCount(); i++) {
				Json tab = new Json().put("kind", "TAB");
				String title = tabs.getTitleAt(i);
				String tip = tabs.getToolTipTextAt(i);
				tab.put("text", title);
				List<String> tipKeys = tip == null || tip.isEmpty() ? List.of() : keysOf(tip, null);
				List<String> keys = besideTipKey(keysOf(title, tip), tipKeys);
				if (!keys.isEmpty()) {
					tab.putStrings("keys", keys);
				}
				if (tip != null && !tip.isEmpty()) {
					tab.put("tip", tip);
					if (!tipKeys.isEmpty()) {
						tab.putStrings("tipKeys", tipKeys);
					}
				}
				if (!tabs.isEnabledAt(i)) {
					tab.put("enabled", false);
				}
				if (tabs.getIconAt(i) != null) {
					tab.put("icon", true);
				}
				int tabIndex = add(tab, index, null);
				if (pages || i == tabs.getSelectedIndex()) {
					boolean outer = summary;
					summary = summary || options.summaryPage.test(tabs, i);
					page(tabs.getComponentAt(i), tabIndex);
					summary = outer;
				}
			}
		}
	}
}
