package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.optimization.rocketoptimization.SimulationModifier;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.swing.gui.dialogs.optimization.GeneralOptimizationDialog;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;

import java.awt.Component;
import java.awt.Font;
import java.awt.Window;
import java.io.File;
import java.util.ArrayList;
import java.util.Enumeration;
import java.util.List;
import javax.swing.AbstractButton;
import javax.swing.JComponent;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JTable;
import javax.swing.JTree;
import javax.swing.SwingUtilities;
import javax.swing.tree.DefaultMutableTreeNode;
import javax.swing.tree.TreePath;

/**
 * OpenRocket's Rocket optimization dialog (swing gui/dialogs/optimization/GeneralOptimizationDialog.java) for QtRocket's
 * gui-pins family optimizer (Milestone 7, run 2, part O4): what the dialog shows of the optimization services on a few
 * example designs, for the dialog of run 3 and the exit OptimizerExitGolden to compare with.
 * <p>
 * Each design given (a file name of data/examples) is loaded and settled as QtRocket's goldens load it
 * (OptimizerEnvironment), and the dialog is made over it as Tools &gt; Rocket optimization makes it
 * (new GeneralOptimizationDialog(document, parent): a JDialog, which a headless AWT refuses, made but never shown, its
 * parent a JFrame never shown). Then:
 * <ol>
 * <li>its walk (SwingFacts' format, the keys asked for while it was made: RecordingTranslator) and its modifier tree:
 * every node of the tree's model in pre-order, whether or not it is shown, with what the tree's renderer gives it;</li>
 * <li>the first, the second and the last modifier node of the tree (pre-order) selected in the tree and the button "Add"
 * clicked, as a user adds them; then the first row of the table selected; the walk again, the table's rows as its
 * renderers show them with their values, and the tree again.</li>
 * </ol>
 * Everything runs on the event dispatch thread; the dialog is disposed after each design.
 * <p>
 * Output: one record per line, its kind, a tab and a JSON object.
 * <ul>
 * <li>DIALOG {"file", "title", "modal"}, then WALK (the entries up to ENDWALK {"entries": count}), TREE
 * {"rootVisible", "rows": the rows shown} (the nodes up to ENDTREE); ADDED {"modifiers": ["component: name"],
 * "selectedRow"}, then WALK, ROWS {"rows"} (the rows up to ENDROWS), TREE again; END {"file"}</li>
 * <li>E {an entry of a walk; "parent" indexes the entries of that walk}</li>
 * <li>N {"depth", "kind": component, group or modifier, "text", "tip", "class" (a component's Java class), "style":
 * plain, bold or italic, "visible", "expanded", "selected", "chosen" (a modifier among the selected ones)}</li>
 * <li>R {"texts": [the four cells as their renderers show them], "values": [the model's values]}</li>
 * </ul>
 * usage: OptimizerDialogProbe REPOSITORY COMPONENTS FILE...
 */
public final class OptimizerDialogProbe {

	/** The dialogs' owner: a window that is never shown. */
	static JFrame owner;

	private OptimizerDialogProbe() {
	}

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			OptimizerEnvironment.utf8Output();
			File repo = new File(args[0]);
			OptimizerEnvironment.bootstrap(new File(args[1]));
			onEdt(() -> {
				GUIUtil.setUITheme(UITheme.Themes.LIGHT);
				owner = new JFrame();
			});
			for (int i = 2; i < args.length; i++) {
				File file = new File(repo, "data/examples/" + args[i]);
				onEdt(() -> dialog(file));
			}
		} catch (Throwable e) {
			e.printStackTrace();
			status = 1;
		} finally {
			SwingUtilities.invokeAndWait(() -> {
				for (Window window : Window.getWindows()) {
					window.dispose();
				}
			});
		}
		System.out.flush();
		System.exit(status);
	}

	interface Body {
		void run() throws Exception;
	}

	static void onEdt(Body body) throws Exception {
		Exception[] thrown = new Exception[1];
		SwingUtilities.invokeAndWait(() -> {
			try {
				body.run();
			} catch (Exception e) {
				thrown[0] = e;
			}
		});
		if (thrown[0] != null) {
			throw thrown[0];
		}
	}

	static void dialog(File file) throws Exception {
		OpenRocketDocument document = OptimizerEnvironment.loadSettled(file);
		int mark = RecordingTranslator.INSTANCE.mark();
		GeneralOptimizationDialog dialog = new GeneralOptimizationDialog(document, owner);
		SwingFacts.window = RecordingTranslator.INSTANCE.since(mark);
		SwingFacts.asked = RecordingTranslator.INSTANCE.since(0);
		OptimizerEnvironment.line("DIALOG", new SwingFacts.Json().put("file", file.getName())
				.put("title", dialog.getTitle()).put("modal", dialog.isModal()));
		JTree tree = (JTree) SwingFacts.field(dialog, "availableModifierTree");
		JTable table = (JTable) SwingFacts.field(dialog, "selectedModifierTable");
		@SuppressWarnings("unchecked")
		List<SimulationModifier> chosen = (List<SimulationModifier>) SwingFacts.field(dialog, "selectedModifiers");
		walk(dialog);
		tree(tree, chosen);

		// The first, the second and the last modifier of the tree, added as a user adds them.
		List<DefaultMutableTreeNode> modifiers = new ArrayList<>();
		DefaultMutableTreeNode root = (DefaultMutableTreeNode) tree.getModel().getRoot();
		for (Enumeration<?> e = root.preorderEnumeration(); e.hasMoreElements();) {
			DefaultMutableTreeNode node = (DefaultMutableTreeNode) e.nextElement();
			if (node.getUserObject() instanceof SimulationModifier) {
				modifiers.add(node);
			}
		}
		if (modifiers.size() < 3) {
			throw new IllegalStateException(file.getName() + ": fewer than three modifiers");
		}
		List<DefaultMutableTreeNode> picked = List.of(modifiers.get(0), modifiers.get(1),
				modifiers.get(modifiers.size() - 1));
		TreePath[] paths = new TreePath[picked.size()];
		List<String> names = new ArrayList<>();
		for (int i = 0; i < picked.size(); i++) {
			paths[i] = new TreePath(picked.get(i).getPath());
			SimulationModifier m = (SimulationModifier) picked.get(i).getUserObject();
			names.add(m.getRelatedObject() + ": " + m.getName());
		}
		tree.setSelectionPaths(paths);
		AbstractButton add = (AbstractButton) SwingFacts.field(dialog, "addButton");
		if (!add.isEnabled()) {
			throw new IllegalStateException(file.getName() + ": Add is disabled with three modifiers selected");
		}
		add.doClick();
		table.setRowSelectionInterval(0, 0);
		OptimizerEnvironment.line("ADDED", new SwingFacts.Json().putStrings("modifiers", names)
				.put("selectedRow", table.getSelectedRow()));
		walk(dialog);
		rows(table);
		tree(tree, chosen);
		OptimizerEnvironment.line("END", new SwingFacts.Json().put("file", file.getName()));
		dialog.dispose();
	}

	static void walk(GeneralOptimizationDialog dialog) {
		OptimizerEnvironment.line("WALK", new SwingFacts.Json());
		int[] count = new int[1];
		SwingFacts.Walk walk = new SwingFacts.Walk(entry -> {
			OptimizerEnvironment.line("E", entry);
			return count[0]++;
		}, new SwingFacts.Options());
		walk.children(dialog.getContentPane(), -1);
		OptimizerEnvironment.line("ENDWALK", new SwingFacts.Json().put("entries", count[0]));
	}

	static String style(Font font) {
		if (font.isBold()) {
			return "bold";
		}
		return font.isItalic() ? "italic" : "plain";
	}

	static void tree(JTree tree, List<SimulationModifier> chosen) {
		OptimizerEnvironment.line("TREE", new SwingFacts.Json().put("rootVisible", tree.isRootVisible())
				.put("rows", tree.getRowCount()));
		DefaultMutableTreeNode root = (DefaultMutableTreeNode) tree.getModel().getRoot();
		for (Enumeration<?> e = root.preorderEnumeration(); e.hasMoreElements();) {
			DefaultMutableTreeNode node = (DefaultMutableTreeNode) e.nextElement();
			TreePath path = new TreePath(node.getPath());
			Object object = node.getUserObject();
			boolean selected = tree.isPathSelected(path);
			boolean expanded = tree.isExpanded(path);
			Component rendered = tree.getCellRenderer().getTreeCellRendererComponent(tree, node, selected, expanded,
					node.isLeaf(), tree.getRowForPath(path), false);
			String kind = object instanceof RocketComponent ? "component"
					: object instanceof SimulationModifier ? "modifier" : "group";
			SwingFacts.Json json = new SwingFacts.Json().put("depth", node.getLevel()).put("kind", kind)
					.put("text", ((JLabel) rendered).getText())
					.put("tip", ((JComponent) rendered).getToolTipText());
			if (object instanceof RocketComponent c) {
				json.put("class", c.getClass().getSimpleName());
			}
			json.put("style", style(rendered.getFont())).put("visible", tree.isVisible(path))
					.put("expanded", expanded).put("selected", selected);
			if (object instanceof SimulationModifier m) {
				json.put("chosen", chosen.contains(m));
			}
			OptimizerEnvironment.line("N", json);
		}
		OptimizerEnvironment.line("ENDTREE", new SwingFacts.Json());
	}

	static void rows(JTable table) {
		OptimizerEnvironment.line("ROWS", new SwingFacts.Json().put("rows", table.getRowCount()));
		for (int r = 0; r < table.getRowCount(); r++) {
			List<String> texts = new ArrayList<>();
			List<String> values = new ArrayList<>();
			for (int c = 0; c < table.getColumnCount(); c++) {
				Object value = table.getValueAt(r, c);
				Component rendered = table.getCellRenderer(r, c).getTableCellRendererComponent(table, value, false,
						false, r, c);
				texts.add(((JLabel) rendered).getText());
				values.add(String.valueOf(value));
			}
			OptimizerEnvironment.line("R", new SwingFacts.Json().putStrings("texts", texts)
					.putStrings("values", values));
		}
		OptimizerEnvironment.line("ENDROWS", new SwingFacts.Json());
	}
}
