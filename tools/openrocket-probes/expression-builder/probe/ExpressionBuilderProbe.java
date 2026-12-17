package probe;

import java.awt.Component;
import java.awt.Container;
import java.awt.event.ActionEvent;
import java.awt.event.FocusEvent;
import java.awt.event.FocusListener;
import java.awt.event.KeyEvent;
import java.awt.event.KeyListener;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;

import javax.swing.Action;
import javax.swing.Icon;
import javax.swing.JButton;
import javax.swing.JComponent;
import javax.swing.JDialog;
import javax.swing.JLabel;
import javax.swing.JTable;
import javax.swing.JTextField;
import javax.swing.KeyStroke;
import javax.swing.SwingUtilities;
import javax.swing.table.TableModel;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.simulation.customexpression.CustomExpression;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.customexpression.ExpressionBuilderDialog;
import info.openrocket.swing.gui.customexpression.OperatorSelector;
import info.openrocket.swing.gui.customexpression.VariableSelector;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * OpenRocket's expression builder (swing gui/customexpression/ExpressionBuilderDialog) with its Operator Selector and
 * Variable Selector (OperatorSelector and OperatorTableModel, VariableSelector and VariableTableModel), made and
 * packed, never shown, under xvfb with FlatLaf Light and SwingPreferences of a fresh store:
 * - "== operators": every row of the operator table (the operator, its description) and the tool tip the selector
 *   gives its Description cell (the private wrap(description, 60) of OperatorSelector.java:173-181, called by
 *   reflection, as its mouseMoved() calls it), then wrap() of made-up texts (a line end within the first 60
 *   characters, a tab or a hyphen as the last break, no break at all, a hyphen first); a newline in a printed text is
 *   "\n", and every character outside printable ASCII is written as a Java escape (\\uXXXX);
 * - "== operator selector" and "== variable selector": the selectors' titles, modality, columns with their preferred
 *   widths, the table's preferred viewport size, the Insert button; the row orders of the tables' row sorters after
 *   header clicks (RowSorter.toggleSortOrder(), as a click on a header does); the Enter key's action (the table's
 *   WHEN_ANCESTOR_OF_FOCUSED_COMPONENT binding) without a selected row, and with one (what it pastes into the builder);
 * - "== variables": every row of the variable table of a document with two custom expressions (the symbols
 *   qtrProbeEk and qtrProbeOdd, which QtRocket's tests use too) and getSymbolAt() of the rows outside it;
 * - "== builder": the builder's walk (labels, fields, LEDs by their icon's description "OK" or "Bad", buttons), the
 *   LEDs and OK after the fields are committed one by one as the dialog commits them (a focus loss, the expression's
 *   key release), pasteIntoExpression() at several caret positions, and a builder of an existing expression.
 */
public class ExpressionBuilderProbe {

	public static void main(String[] args) throws Exception {
		bootstrap();
		UITheme.Themes.LIGHT.applyTheme();
		int status = 0;
		try {
			SwingUtilities.invokeAndWait(() -> {
				try {
					run();
				} catch (Exception e) {
					throw new RuntimeException(e);
				}
			});
		} catch (Exception e) {
			e.printStackTrace();
			status = 1;
		}
		System.out.flush();
		System.exit(status);
	}

	static void run() throws Exception {
		OpenRocketDocument document = OpenRocketDocumentFactory.createNewRocket();
		ExpressionBuilderDialog builder = new ExpressionBuilderDialog(null, document);
		operators(builder);
		operatorSelector(builder);
		OpenRocketDocument withExpressions = OpenRocketDocumentFactory.createNewRocket();
		new CustomExpression(withExpressions, "Builder probe energy", "qtrProbeEk", "J", ".5*m*Vt^2")
				.addToDocument();
		new CustomExpression(withExpressions, "Builder probe odd", "qtrProbeOdd", "furlongs", "h").addToDocument();
		variables(withExpressions);
		variableSelector(withExpressions);
		builderWalk();
		builderEdit(withExpressions);
	}

	// ------------------------------------------------------------------------------------------ operators

	static void operators(ExpressionBuilderDialog builder) throws Exception {
		System.out.println("== operators");
		OperatorSelector selector = new OperatorSelector(null, builder);
		Method wrap = OperatorSelector.class.getDeclaredMethod("wrap", String.class, int.class);
		wrap.setAccessible(true);
		JTable table = (JTable) field(selector, "table");
		TableModel model = table.getModel();
		System.out.println("rows " + model.getRowCount());
		for (int row = 0; row < model.getRowCount(); row++) {
			String description = String.valueOf(model.getValueAt(row, 1));
			System.out.println("OP " + row + " [" + esc(String.valueOf(model.getValueAt(row, 0))) + "] ["
					+ esc(description) + "]");
			System.out.println("  tip [" + esc((String) wrap.invoke(selector, description, 60)) + "]");
		}
		String[] texts = {
				"",
				"short",
				"   padded and short   ",
				"exactly sixty characters long, which is not less than sixty",
				"exactly sixty characters long, which is not less than sixty!",
				"a first line\nand a second one that is long enough to be wrapped somewhere after sixty",
				"a text whose last break before sixty is a\ttab, followed by enough words to wrap it",
				"a text whose last break before the sixtieth character is a-hyphen and more words",
				"abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz",
				"-abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz",
				"Gives the fraction of values in a given range (1st parameter) inside a bin with given lower",
		};
		for (String text : texts) {
			String result;
			try {
				result = "[" + esc((String) wrap.invoke(selector, text, 60)) + "]";
			} catch (java.lang.reflect.InvocationTargetException e) {
				result = "throws " + e.getCause().getClass().getSimpleName();
			}
			System.out.println("WRAP [" + esc(text) + "] " + result);
		}
		selector.dispose();
	}

	static void operatorSelector(ExpressionBuilderDialog builder) throws Exception {
		System.out.println("== operator selector");
		OperatorSelector selector = new OperatorSelector(null, builder);
		JTable table = (JTable) field(selector, "table");
		describeSelector(selector, table);
		printOrder(table, 0, "OP order");
		table.getRowSorter().toggleSortOrder(0);
		printOrder(table, 0, "OP after click 0");
		table.getRowSorter().toggleSortOrder(0);
		printOrder(table, 0, "OP after click 0 again");
		table.getRowSorter().toggleSortOrder(1);
		printOrder(table, 0, "OP after click 1");
		table.getRowSorter().toggleSortOrder(1);
		printOrder(table, 0, "OP after click 1 again");
		selector.dispose();

		// Enter without a selected row, then with one, pasting into the builder's expression field.
		JTextField expression = (JTextField) field(builder, "expressionField");
		OperatorSelector fresh = new OperatorSelector(null, builder);
		JTable freshTable = (JTable) field(fresh, "table");
		pressEnter("OP", fresh, freshTable);
		expression.setText("h");
		expression.setCaretPosition(1);
		freshTable.setRowSelectionInterval(1, 1);
		System.out.println("OP insert enabled with row 1 selected: " + insertButton(fresh).isEnabled());
		pressEnter("OP", fresh, freshTable);
		System.out.println("OP pasted [" + esc(expression.getText()) + "] caret " + expression.getCaretPosition());
		fresh.dispose();
	}

	// ------------------------------------------------------------------------------------------ variables

	static void variables(OpenRocketDocument document) throws Exception {
		System.out.println("== variables");
		info.openrocket.swing.gui.customexpression.VariableTableModel model =
				new info.openrocket.swing.gui.customexpression.VariableTableModel(document);
		System.out.println("rows " + model.getRowCount() + " columns " + model.getColumnCount() + " ["
				+ model.getColumnName(0) + "] [" + model.getColumnName(1) + "] [" + model.getColumnName(2) + "]");
		for (int row = 0; row < model.getRowCount(); row++) {
			System.out.println("VAR " + row + " [" + esc(String.valueOf(model.getValueAt(row, 0))) + "] ["
					+ esc(String.valueOf(model.getValueAt(row, 1))) + "] ["
					+ esc(String.valueOf(model.getValueAt(row, 2))) + "]");
		}
		System.out.println("getSymbolAt(-1) [" + model.getSymbolAt(-1) + "] getSymbolAt(rows) ["
				+ model.getSymbolAt(model.getRowCount()) + "] getSymbolAt(0) [" + model.getSymbolAt(0) + "]");
	}

	static void variableSelector(OpenRocketDocument document) throws Exception {
		System.out.println("== variable selector");
		ExpressionBuilderDialog builder = new ExpressionBuilderDialog(null, document);
		VariableSelector selector = new VariableSelector(null, builder, document);
		JTable table = (JTable) field(selector, "table");
		describeSelector(selector, table);
		printOrder(table, 1, "VAR order");
		table.getRowSorter().toggleSortOrder(0);
		printOrder(table, 1, "VAR after click 0");
		table.getRowSorter().toggleSortOrder(0);
		printOrder(table, 1, "VAR after click 0 again");
		table.getRowSorter().toggleSortOrder(1);
		printOrder(table, 1, "VAR after click 1");
		table.getRowSorter().toggleSortOrder(2);
		printOrder(table, 1, "VAR after click 2");
		selector.dispose();

		JTextField expression = (JTextField) field(builder, "expressionField");
		VariableSelector fresh = new VariableSelector(null, builder, document);
		JTable freshTable = (JTable) field(fresh, "table");
		pressEnter("VAR", fresh, freshTable);
		expression.setText("2*");
		expression.setCaretPosition(2);
		freshTable.setRowSelectionInterval(1, 1);
		pressEnter("VAR", fresh, freshTable);
		System.out.println("VAR pasted [" + esc(expression.getText()) + "] caret " + expression.getCaretPosition());
		fresh.dispose();
		builder.dispose();
	}

	// ------------------------------------------------------------------------------------------ the builder

	static void builderWalk() throws Exception {
		System.out.println("== builder");
		OpenRocketDocument document = OpenRocketDocumentFactory.createNewRocket();
		ExpressionBuilderDialog builder = new ExpressionBuilderDialog(null, document);
		System.out.println("title [" + builder.getTitle() + "] modality " + builder.getModalityType()
				+ " defaultClose " + builder.getDefaultCloseOperation());
		List<Component> all = new ArrayList<>();
		collect(builder.getContentPane(), all);
		for (Component c : all) {
			if (c instanceof JLabel) {
				JLabel l = (JLabel) c;
				System.out.println("  LABEL [" + l.getText() + "] icon " + iconName(l.getIcon()) + " tip ["
						+ l.getToolTipText() + "]");
			} else if (c instanceof JTextField) {
				JTextField f = (JTextField) c;
				System.out.println("  FIELD [" + f.getText() + "] columns " + f.getColumns());
			} else if (c instanceof JButton) {
				JButton b = (JButton) c;
				System.out.println("  BUTTON [" + b.getText() + "] enabled " + b.isEnabled());
			}
		}
		List<JTextField> fields = textFields(builder);
		JTextField name = fields.get(0);
		JTextField symbol = fields.get(1);
		JTextField unit = fields.get(2);
		JTextField expression = fields.get(3);
		commit(builder, "name Average mass", name, "Average mass");
		commit(builder, "symbol Mavg", symbol, "Mavg");
		commit(builder, "unit kg", unit, "kg");
		type(builder, "expression mean(m[0:t])", expression, "mean(m[0:t])");
		commit(builder, "name with (", name, "Average (mass");
		commit(builder, "name Average mass", name, "Average mass");
		commit(builder, "symbol with 1", symbol, "Mavg1");
		commit(builder, "symbol empty", symbol, "");
		commit(builder, "symbol Mavg", symbol, "Mavg");
		commit(builder, "unit empty", unit, "");
		type(builder, "expression h)(", expression, "h)(");
		type(builder, "expression mean(m[0:t])", expression, "mean(m[0:t])");

		paste(builder, expression, "h", 1, "*");
		paste(builder, expression, "h", 0, "*");
		paste(builder, expression, "h", 1, "mean([:])");
		paste(builder, expression, "", 0, "lclip(,)");
		paste(builder, expression, "2*", 2, "h");
		paste(builder, expression, "ab", 1, "Vz");
		builder.dispose();
	}

	static void builderEdit(OpenRocketDocument document) throws Exception {
		System.out.println("== builder of an existing expression");
		CustomExpression existing = document.getCustomExpressions().get(0);
		ExpressionBuilderDialog builder = new ExpressionBuilderDialog(null, document, existing);
		List<JTextField> fields = textFields(builder);
		System.out.println("fields [" + fields.get(0).getText() + "] [" + fields.get(1).getText() + "] ["
				+ fields.get(2).getText() + "] [" + fields.get(3).getText() + "]");
		System.out.println("  " + leds(builder));
		builder.dispose();
	}

	// ------------------------------------------------------------------------------------------ helpers

	static void describeSelector(JDialog selector, JTable table) {
		System.out.println("title [" + selector.getTitle() + "] modality " + selector.getModalityType()
				+ " defaultClose " + selector.getDefaultCloseOperation());
		for (int column = 0; column < table.getColumnCount(); column++) {
			System.out.println("  column " + column + " [" + table.getColumnName(column) + "] preferred width "
					+ table.getColumnModel().getColumn(column).getPreferredWidth());
		}
		System.out.println("  viewport " + table.getPreferredScrollableViewportSize().width + "x"
				+ table.getPreferredScrollableViewportSize().height + " autoResize " + table.getAutoResizeMode()
				+ " selectionMode " + table.getSelectionModel().getSelectionMode());
		JButton insert = insertButton(selector);
		System.out.println("  insert [" + insert.getText() + "] enabled " + insert.isEnabled());
	}

	static JButton insertButton(JDialog selector) {
		List<Component> all = new ArrayList<>();
		collect(selector.getContentPane(), all);
		for (Component c : all) {
			if (c instanceof JButton && ((JButton) c).getText().startsWith("Insert")) {
				return (JButton) c;
			}
		}
		throw new IllegalStateException("no Insert button");
	}

	static void printOrder(JTable table, int column, String title) {
		StringBuilder line = new StringBuilder(title).append(':');
		for (int row = 0; row < table.getRowCount(); row++) {
			line.append(' ').append(esc(String.valueOf(table.getValueAt(row, column))));
		}
		System.out.println(line);
	}

	static void pressEnter(String title, JDialog selector, JTable table) {
		Object key = table.getInputMap(JComponent.WHEN_ANCESTOR_OF_FOCUSED_COMPONENT)
				.get(KeyStroke.getKeyStroke(KeyEvent.VK_ENTER, 0));
		Action action = table.getActionMap().get(key);
		try {
			action.actionPerformed(new ActionEvent(table, ActionEvent.ACTION_PERFORMED, "select"));
			System.out.println(title + " Enter with selected row " + table.getSelectedRow() + ": no exception");
		} catch (RuntimeException e) {
			System.out.println(title + " Enter with selected row " + table.getSelectedRow() + ": "
					+ e.getClass().getSimpleName() + " " + e.getMessage());
		}
	}

	static void commit(ExpressionBuilderDialog builder, String title, JTextField field, String text) throws Exception {
		field.setText(text);
		for (FocusListener l : field.getFocusListeners()) {
			l.focusLost(new FocusEvent(field, FocusEvent.FOCUS_LOST));
		}
		System.out.println("after " + title + ": " + leds(builder));
	}

	static void type(ExpressionBuilderDialog builder, String title, JTextField field, String text) throws Exception {
		field.setText(text);
		for (KeyListener l : field.getKeyListeners()) {
			l.keyReleased(new KeyEvent(field, KeyEvent.KEY_RELEASED, 0, 0, KeyEvent.VK_A, 'a'));
		}
		System.out.println("after " + title + ": " + leds(builder));
	}

	static void paste(ExpressionBuilderDialog builder, JTextField expression, String text, int caret, String inserted) {
		expression.setText(text);
		expression.setCaretPosition(caret);
		builder.pasteIntoExpression(inserted);
		System.out.println("PASTE [" + text + "] caret " + caret + " [" + inserted + "] -> [" + expression.getText()
				+ "] caret " + expression.getCaretPosition());
	}

	static String leds(ExpressionBuilderDialog builder) throws Exception {
		return "name " + iconName(((JLabel) field(builder, "nameCheck")).getIcon()) + " unit "
				+ iconName(((JLabel) field(builder, "unitCheck")).getIcon()) + " expression "
				+ iconName(((JLabel) field(builder, "expressionCheck")).getIcon()) + " ok "
				+ ((JButton) field(builder, "okButton")).isEnabled();
	}

	static List<JTextField> textFields(Container container) {
		List<Component> all = new ArrayList<>();
		collect(container, all);
		List<JTextField> fields = new ArrayList<>();
		for (Component c : all) {
			if (c instanceof JTextField) {
				fields.add((JTextField) c);
			}
		}
		return fields;
	}

	static String iconName(Icon icon) {
		return icon == null ? "-" : icon.toString();
	}

	static void collect(Container c, List<Component> all) {
		for (Component child : c.getComponents()) {
			all.add(child);
			if (child instanceof Container) {
				collect((Container) child, all);
			}
		}
	}

	static Object field(Object owner, String name) throws Exception {
		Field f = owner.getClass().getDeclaredField(name);
		f.setAccessible(true);
		return f.get(owner);
	}

	/** @p text with "\n" for a line end and a Java escape for any other character outside printable ASCII. */
	static String esc(String text) {
		StringBuilder out = new StringBuilder();
		for (char c : text.toCharArray()) {
			if (c == '\n') {
				out.append("\\n");
			} else if (c == '\t') {
				out.append("\\t");
			} else if (c < 0x20 || c > 0x7e) {
				out.append(String.format("\\u%04X", (int) c));
			} else {
				out.append(c);
			}
		}
		return out.toString();
	}

	static void bootstrap() {
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class).in(Scopes.SINGLETON);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
	}
}
