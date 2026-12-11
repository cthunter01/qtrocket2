package probe;

import java.awt.Color;
import java.awt.Component;
import java.awt.Container;
import java.awt.Rectangle;
import java.awt.event.InputEvent;
import java.awt.event.MouseEvent;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

import javax.swing.Icon;
import javax.swing.ImageIcon;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.table.DefaultTableModel;
import javax.swing.table.JTableHeader;
import javax.swing.tree.TreePath;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.util.ChangeSource;
import info.openrocket.core.util.StateChangeListener;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.adaptors.IntegerModel;
import info.openrocket.swing.gui.components.BasicSlider;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.main.componenttree.SelectableComponentTree;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.gui.widgets.HeaderToolTipTable;

/**
 * Milestone 7 run 1, part K4: the Swing helpers QtRocket's shared widgets port, headless under FlatLaf Light with
 * SwingPreferences of a fresh store:
 * - SELECTOR: UnitSelector(DoubleModel, true), its showValue: the label's text as the model's value and unit
 *   change (the component analysis' "Reference length:" and "Reference area:"), and a plain UnitSelector's;
 * - SLIDER: BasicSlider over IntegerModel.getSliderModel() (the Stop Simulation configurator's rows): its range,
 *   value and manners, what setValue() writes, and a value beyond the bounds when the slider is made;
 * - HEADER: HeaderToolTipTable's header tool tips at points of the header, before and after a column moves;
 * - TREE: SelectableComponentTree over a new design (the stage, a nose cone, a body tube with a fin set, and a
 *   booster stage with a body tube, inactive in the selected configuration), the stages not offered: its initial selection, its drag and drop (OpenRocket bug 134), what the selection model
 *   does with setSelectionPath(), addSelectionPath() and Ctrl+A's setSelectionInterval(), the presses of a click
 *   and a double-click (without drag and drop, as QtRocket's), and the renderer's labels for each row.
 */
public final class SharedWidgetsProbe {

	/** A ChangeSource with one integer, its setter calls counted. */
	public static final class Bean implements ChangeSource {
		private int count;
		private int sets;

		public int getCount() {
			return count;
		}

		public void setCount(int count) {
			this.count = count;
			sets++;
		}

		@Override
		public void addChangeListener(StateChangeListener listener) {
		}

		@Override
		public void removeChangeListener(StateChangeListener listener) {
		}
	}

	private static String ascii(String text) {
		if (text == null) {
			return "null";
		}
		StringBuilder sb = new StringBuilder();
		for (char c : text.toCharArray()) {
			sb.append(c < 128 ? String.valueOf(c) : String.format("\\u%04x", (int) c));
		}
		return sb.toString();
	}

	static void selector() {
		DoubleModel length = new DoubleModel(0.3, UnitGroup.UNITS_LENGTH);
		UnitSelector selector = new UnitSelector(length, true);
		System.out.println("SELECTOR length 0.3: '" + ascii(selector.getText()) + "'");
		length.setCurrentUnit(UnitGroup.UNITS_LENGTH.getUnit("mm"));
		System.out.println("SELECTOR model unit mm: '" + ascii(selector.getText()) + "'");
		length.setValue(0.025);
		System.out.println("SELECTOR value 0.025: '" + ascii(selector.getText()) + "'");
		selector.setSelectedUnit(UnitGroup.UNITS_LENGTH.getUnit("in"));
		System.out.println("SELECTOR setSelectedUnit(in): '" + ascii(selector.getText()) + "' model unit="
				+ length.getCurrentUnit().getUnit());
		length.setValue(Double.NaN);
		System.out.println("SELECTOR NaN: '" + ascii(selector.getText()) + "'");
		DoubleModel area = new DoubleModel(0.00125, UnitGroup.UNITS_AREA);
		System.out.println("SELECTOR area 0.00125: '" + ascii(new UnitSelector(area, true).getText()) + "'");
		System.out.println("SELECTOR without showValue: '"
				+ ascii(new UnitSelector(new DoubleModel(0.3, UnitGroup.UNITS_LENGTH)).getText()) + "'");
	}

	static void slider() {
		Bean bean = new Bean();
		bean.count = 500;
		IntegerModel model = new IntegerModel(bean, "Count", 0, 1000);
		BasicSlider slider = new BasicSlider(model.getSliderModel());
		System.out.println("SLIDER [0, 1000] at 500: min=" + slider.getMinimum() + " max=" + slider.getMaximum()
				+ " value=" + slider.getValue() + " extent=" + slider.getExtent() + " horizontal="
				+ (slider.getOrientation() == BasicSlider.HORIZONTAL) + " focusable=" + slider.isFocusable()
				+ " paintLabels=" + slider.getPaintLabels() + " paintTicks=" + slider.getPaintTicks());
		slider.setValue(250);
		System.out.println("SLIDER setValue(250): count=" + bean.count + " sets=" + bean.sets + " value="
				+ slider.getValue());
		slider.setValue(250);
		System.out.println("SLIDER setValue(250) again: sets=" + bean.sets);
		bean.count = 700;
		System.out.println("SLIDER count set to 700 elsewhere: value=" + slider.getValue());
		bean.count = 60000;
		try {
			new BasicSlider(new IntegerModel(bean, "Count", 0, 50000).getSliderModel());
			System.out.println("SLIDER [0, 50000] at 60000: made");
		} catch (IllegalArgumentException e) {
			System.out.println("SLIDER [0, 50000] at 60000: IllegalArgumentException: " + e.getMessage());
		}
	}

	static String tip(JTableHeader header, int x) {
		MouseEvent event = new MouseEvent(header, MouseEvent.MOUSE_MOVED, 0, 0, x, 5, 0, false);
		return header.getToolTipText(event);
	}

	static void header() {
		HeaderToolTipTable table = new HeaderToolTipTable(
				new DefaultTableModel(new Object[0][0], new Object[] { "First", "Second", "Third" }),
				column -> column == 0 ? "First tooltip" : column == 1 ? "Second tooltip" : null);
		JTableHeader header = table.getTableHeader();
		for (int i = 0; i < 3; i++) {
			header.getColumnModel().getColumn(i).setWidth(75);
		}
		System.out.println("HEADER at 10: " + tip(header, 10) + "; at 100: " + tip(header, 100) + "; at 160: "
				+ tip(header, 160) + "; at 400: " + tip(header, 400));
		header.getColumnModel().moveColumn(0, 1);
		System.out.println("HEADER column 0 moved to 1: at 10: " + tip(header, 10) + "; at 100: " + tip(header, 100));
		HeaderToolTipTable none = new HeaderToolTipTable(new DefaultTableModel(new Object[0][0], new Object[] { "A" }),
				null);
		none.getTableHeader().getColumnModel().getColumn(0).setWidth(75);
		System.out.println("HEADER without a provider at 10: " + tip(none.getTableHeader(), 10));
	}

	/** The selected components in selection order (getSelectionPaths(): the order of addition, until a path is
	 * removed, after which DefaultTreeSelectionModel takes them from a Hashtable: no stable order). */
	static String names(TreePath[] paths) {
		if (paths == null) {
			return "[]";
		}
		List<String> names = new ArrayList<>();
		for (TreePath path : paths) {
			names.add(((RocketComponent) path.getLastPathComponent()).getName());
		}
		return names.toString();
	}

	/** The selected components in the order of the tree's rows (stable after a removal too). */
	static String rows(SelectableComponentTree tree) {
		int[] rows = tree.getSelectionRows();
		if (rows == null) {
			return "rows []";
		}
		Arrays.sort(rows);
		List<String> names = new ArrayList<>();
		for (int row : rows) {
			names.add(((RocketComponent) tree.getPathForRow(row).getLastPathComponent()).getName());
		}
		return "rows " + names;
	}

	static TreePath pathOf(RocketComponent component) {
		List<Object> path = new ArrayList<>();
		for (RocketComponent c = component; c != null; c = c.getParent()) {
			path.add(0, c);
		}
		return new TreePath(path.toArray());
	}

	static void press(SelectableComponentTree tree, RocketComponent component, int clickCount, int modifiers) {
		Rectangle bounds = tree.getPathBounds(pathOf(component));
		int x = bounds.x + 2;
		int y = bounds.y + bounds.height / 2;
		tree.dispatchEvent(new MouseEvent(tree, MouseEvent.MOUSE_PRESSED, 0, modifiers | InputEvent.BUTTON1_DOWN_MASK,
				x, y, clickCount, false, MouseEvent.BUTTON1));
		tree.dispatchEvent(new MouseEvent(tree, MouseEvent.MOUSE_RELEASED, 0, modifiers, x, y, clickCount, false,
				MouseEvent.BUTTON1));
	}

	static String rgb(Color color) {
		return color == null ? "null" : String.format("#%06x", color.getRGB() & 0xffffff);
	}

	static void row(SelectableComponentTree tree, RocketComponent component) {
		int row = tree.getRowForPath(pathOf(component));
		Component rendered = tree.getCellRenderer().getTreeCellRendererComponent(tree, component, false, true, false,
				row, false);
		List<String> labels = new ArrayList<>();
		for (Component c : ((Container) rendered).getComponents()) {
			JLabel label = (JLabel) c;
			Icon icon = label.getIcon();
			labels.add("{text='" + ascii(label.getText()) + "' italic=" + label.getFont().isItalic() + " fg="
					+ rgb(label.getForeground()) + " icon="
					+ (icon == null ? "none" : icon instanceof ImageIcon ? "ImageIcon" : icon.getClass().getName()) + "}");
		}
		System.out.println("TREE row " + component.getName() + ": enabled=" + ((JPanel) rendered).isEnabled() + " "
				+ labels);
	}

	static void tree() {
		OpenRocketDocument document = OpenRocketDocumentFactory.createNewRocket();
		RocketComponent stage = document.getRocket().getChild(0);
		NoseCone nose = new NoseCone();
		stage.addChild(nose);
		BodyTube tube = new BodyTube();
		stage.addChild(tube);
		TrapezoidFinSet fins = new TrapezoidFinSet();
		tube.addChild(fins);
		AxialStage booster = new AxialStage();
		booster.setName("Booster");
		document.getRocket().addChild(booster);
		BodyTube boosterTube = new BodyTube();
		boosterTube.setName("Booster tube");
		booster.addChild(boosterTube);
		document.getRocket().getSelectedConfiguration().setOnlyStage(0);
		List<RocketComponent> offered = Arrays.asList(document.getRocket(), nose, tube, fins, boosterTube);
		SelectableComponentTree tree = new SelectableComponentTree(document, offered, Arrays.asList(fins, stage, nose));
		System.out.println("TREE initial selection: " + names(tree.getSelectionPaths()) + " rows=" + tree.getRowCount());
		System.out.println("TREE dragEnabled=" + tree.getDragEnabled() + " dropMode=" + tree.getDropMode()
				+ " transferHandler=" + tree.getTransferHandler().getClass().getSimpleName() + " toggleClickCount="
				+ tree.getToggleClickCount());
		tree.setSelectionPath(pathOf(tube));
		System.out.println("TREE setSelectionPath(Body tube): " + names(tree.getSelectionPaths()));
		tree.setSelectionPath(pathOf(fins));
		System.out.println("TREE setSelectionPath(Trapezoidal fin set): " + rows(tree));
		tree.setSelectionPath(pathOf(stage));
		tree.addSelectionPath(pathOf(stage));
		System.out.println("TREE setSelectionPath and addSelectionPath(Sustainer): " + rows(tree));
		tree.setSelectionInterval(1, tree.getRowCount());
		System.out.println("TREE Ctrl+A, setSelectionInterval(1, rows): " + rows(tree));
		tree.clearSelection();

		tree.setSize(400, 400);
		tree.doLayout();
		tree.setDragEnabled(false);
		press(tree, tube, 1, 0);
		System.out.println("TREE (no drag and drop) click Body tube: " + names(tree.getSelectionPaths()));
		press(tree, nose, 1, 0);
		System.out.println("TREE click Nose cone: " + names(tree.getSelectionPaths()));
		press(tree, tube, 1, 0);
		press(tree, tube, 2, 0);
		System.out.println("TREE double-click Body tube: " + rows(tree));
		press(tree, tube, 1, InputEvent.CTRL_DOWN_MASK);
		System.out.println("TREE Ctrl+click Body tube: " + rows(tree));
		press(tree, stage, 1, 0);
		System.out.println("TREE click Sustainer: " + rows(tree));
		press(tree, fins, 1, InputEvent.SHIFT_DOWN_MASK);
		System.out.println("TREE Shift+click Trapezoidal fin set: " + rows(tree));

		tree.clearSelection();
		for (RocketComponent component : Arrays.asList(document.getRocket(), stage, nose, tube, fins, booster,
				boosterTube)) {
			row(tree, component);
		}
	}

	public static void main(String[] args) throws Exception {
		Module swingPrefs = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(swingPrefs),
				new PluginModule()));
		UITheme.Themes.LIGHT.applyTheme();

		selector();
		slider();
		header();
		tree();
	}
}
