package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.dialogs.PrintDialog;
import info.openrocket.swing.gui.dialogs.PrintSettingsDialog;
import info.openrocket.swing.gui.print.OpenRocketPrintable;
import info.openrocket.swing.gui.print.PaperOrientation;
import info.openrocket.swing.gui.print.PaperSize;
import info.openrocket.swing.gui.print.PrintSettings;
import info.openrocket.swing.gui.print.PrintableContext;
import info.openrocket.swing.gui.print.components.CheckBoxNode;
import info.openrocket.swing.gui.print.components.CheckTreeManager;
import info.openrocket.swing.gui.print.components.CheckTreeSelectionModel;
import info.openrocket.swing.gui.print.components.RocketPrintTree;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;

import java.awt.Color;
import java.awt.Component;
import java.awt.Container;
import java.awt.Dimension;
import java.awt.Graphics2D;
import java.awt.Window;
import java.awt.event.KeyEvent;
import java.awt.event.MouseListener;
import java.awt.image.BufferedImage;
import java.io.File;
import java.util.ArrayList;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;
import java.util.TreeSet;
import javax.swing.AbstractButton;
import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JComponent;
import javax.swing.JDialog;
import javax.swing.JFrame;
import javax.swing.JPanel;
import javax.swing.JRootPane;
import javax.swing.JScrollPane;
import javax.swing.JTree;
import javax.swing.KeyStroke;
import javax.swing.SwingUtilities;
import javax.swing.tree.DefaultMutableTreeNode;
import javax.swing.tree.TreeNode;
import javax.swing.tree.TreePath;

/**
 * OpenRocket's "Print or export" dialog (swing gui/dialogs/PrintDialog.java) with its tree of what can be printed
 * (gui/print/components/: RocketPrintTree, CheckTreeManager, CheckTreeSelectionModel, CheckTreeCellRenderer,
 * CheckBoxNode) and its "Print settings" dialog (gui/dialogs/PrintSettingsDialog.java) for QtRocket's gui-pins family
 * print-dialog (Milestone 8, run 3, group D): what they show over the 16 example designs, for QtRocket's
 * dialogs/print/ (PrintTreeModel, PrintTreeView, PrintDialog, PrintSettingsDialog) to be compared with.
 * <p>
 * The designs are loaded and settled as QtRocket's goldens load them (the family optimizer's OptimizerEnvironment,
 * compiled with this probe). Everything runs on the event dispatch thread; the dialogs' owner is a JFrame never shown,
 * and no dialog is ever shown.
 * <p>
 * Two forms. A tree, a button and a walk come as OpenRocket has them ("openrocket") and with QtRocket's fixes of
 * OpenRocket's bugs ("fixed"), which this probe makes from OpenRocket's own classes:
 * <ul>
 * <li>246, the ticks to print are read from state that only painting updates: the openrocket selection is
 * getToBePrinted() after the whole tree was painted once into an image, the fixed one is read from the check model
 * (CheckTreeSelectionModel.isPathSelected(path, true));</li>
 * <li>247 and 248, the staged tree of a design whose stages are not all below the rocket, and the stages of the
 * unstaged tree: the openrocket staged tree is made from rocket.getChildren() (PrintDialog.java:121), the fixed one
 * from rocket.getStageList(), and in the fixed selection of the unstaged tree the two stage specific kinds have every
 * stage's number;</li>
 * <li>251, Preview and Save are enabled by the last tree event: the fixed state is "enabled exactly while the shown
 * tree has a tick";</li>
 * <li>249, Reset does not reset the two combo boxes: the fixed walk after Reset is that of a dialog made anew over the
 * settings Reset left.</li>
 * </ul>
 * A click on a box is what CheckTreeManager.mouseClicked() (:70-94) does with the check model: the path removed when
 * it is selected (itself or through a parent), else added.
 * <p>
 * Output: one record per line, its kind, a tab and a JSON object (CanonicalJson's, but for the walks' entries).
 * <ul>
 * <li>DESIGN {"file", "rocket": the rocket's name, "stageCount": getStageCount(), "stages": getStageList()'s
 * [{"number", "name", "class": the Java class}]}, for each of the 16 files of data/examples, then its trees</li>
 * <li>TREE {"shape": "unstaged" (RocketPrintTree.create(name)) or "staged" (create(name, stages), for a design of more
 * than one stage: PrintDialog.java:120), "form": "openrocket" or "fixed", "rows", "selection"}: the rows [{"depth": 0
 * for the first level, "text", "kind": OpenRocketPrintable's Enum.name() or null for the rocket's and a stage's row,
 * "stage": the number of a stage's row and of the kinds below it, else null, "ticked"}], the selection
 * [{"kind", "stages": [numbers, ascending]}] in the kinds' order (PrintableContext's iterator)</li>
 * <li>STEPS {"file", "shape", "rows", "selection"}: a fixed tree as it opens, then its steps, each STEP {"row": its
 * index, "action": "tick" or "untick", "ticks": every row's tick after it, "selection": the fixed selection after it,
 * "painted": getToBePrinted() after a paint, "unpainted": getToBePrinted() before that paint, for the one step that
 * shows bug 246}</li>
 * <li>DIALOG {"file", "title", "modality", "resizable", "defaultButton": its text or null, "escape": whether the root
 * pane binds the key}: the real PrintDialog of a design, then WALK (the entries up to ENDWALK {"entries": count}) and
 * four STATE records</li>
 * <li>STATE {"when": "opened", "nothingTicked" (each ticked box of the shown tree clicked, from the top down),
 * "byStageClicked" ("Show by stage"'s doClick()) and "byStageClickedAgain", "shown": the shape of the shown tree (the
 * JScrollPane's view; its check model is that of the CheckTreeManager among its mouse listeners), "settings":
 * {"enabled"}, "preview" and "save": {"openrocket", "fixed"} whether they are enabled, "updateSimulations" and
 * "showByStage": {"enabled", "selected"}, "openrocket" and "fixed": {"rows": the shown tree's, "highlighted": the
 * indices of the rows the tree's own selection model holds}}. The fixed tree is one of this probe's own, on which the
 * same boxes are clicked</li>
 * <li>SETTINGS {"title", "modality", "resizable", "defaultButton", "escape", "paperSizes" and "orientations": the combo
 * boxes' items [{"name": Enum.name(), "text"}]}: PrintSettingsDialog over the settings red, blue, LEGAL and LANDSCAPE,
 * then three SETTINGSWALK {"when": "opened" or "reset", "form": "openrocket" or "fixed" (opened: "openrocket" alone),
 * "settings": {"templateFillColor", "templateBorderColor": [r, g, b], "paperSize", "paperOrientation": Enum.name()}},
 * each followed by its WALK</li>
 * <li>E {an entry of a walk; "parent" indexes the entries of that walk}</li>
 * </ul>
 * usage: PAPERSIZE=A4 PrintDialogProbe REPOSITORY COMPONENTS (PaperSize.getDefault() reads PAPERSIZE before the
 * machine's PAPERCONF or /etc/papersize: the settings after Reset)
 */
public final class PrintDialogProbe {

	/** The designs of the steps and of the dialogs: one stage; three stages below the rocket; a parallel stage. */
	static final String ONE_STAGE = "A simple model rocket.ork";
	static final String THREE_STAGES = "Three stage low power rocket.ork";
	static final String PARALLEL_STAGE = "Parallel booster staging.ork";

	/** The dialogs' owner: a window that is never shown. */
	static JFrame owner;

	private PrintDialogProbe() {
	}

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			OptimizerEnvironment.utf8Output();
			if (!"A4".equals(System.getenv("PAPERSIZE"))) {
				throw new IllegalStateException("PAPERSIZE is not A4: the default paper size would be this machine's");
			}
			File repository = new File(args[0]);
			File examples = new File(repository, "data/examples");
			OptimizerEnvironment.bootstrap(new File(args[1]));
			onEdt(() -> {
				GUIUtil.setUITheme(UITheme.Themes.LIGHT);
				owner = new JFrame();
				for (File example : OptimizerEnvironment.examples(repository)) {
					design(example);
				}
				steps(new File(examples, ONE_STAGE), false);
				steps(new File(examples, THREE_STAGES), true);
				steps(new File(examples, PARALLEL_STAGE), true);
				for (String example : new String[] { ONE_STAGE, THREE_STAGES, PARALLEL_STAGE }) {
					printDialog(new File(examples, example));
				}
				settingsDialog();
			});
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

	static void line(String kind, Map<String, Object> value) {
		OptimizerEnvironment.line(kind, CanonicalJson.write(value));
	}

	// ------------------------------------------------------------------------------------ a tree

	/** A tree of RocketPrintTree with its manager, made and expanded as PrintDialog's constructor does. */
	static final class Tree {
		final RocketPrintTree tree;
		/** Whether it was made by create(name, stages). */
		final boolean staged;
		/** The number of every stage of the design, ascending. */
		final List<Integer> stageNumbers;

		private Tree(RocketPrintTree tree, boolean staged, Rocket rocket) {
			this.tree = tree;
			this.staged = staged;
			this.stageNumbers = new ArrayList<>();
			for (AxialStage stage : rocket.getStageList()) {
				stageNumbers.add(stage.getStageNumber());
			}
			// PrintDialog.java:110-124 and :223-226: the manager, the handles, then the whole tree expanded.
			new CheckTreeManager(tree);
			tree.setShowsRootHandles(false);
			expandAll(new TreePath(tree.getModel().getRoot()));
		}

		private void expandAll(TreePath parent) {
			TreeNode node = (TreeNode) parent.getLastPathComponent();
			for (int i = 0; i < node.getChildCount(); i++) {
				expandAll(parent.pathByAddingChild(node.getChildAt(i)));
			}
			tree.expandPath(parent);
		}

		static Tree unstaged(Rocket rocket) {
			return new Tree(RocketPrintTree.create(rocket.getName()), false, rocket);
		}

		/** PrintDialog's staged tree: the rocket's children. */
		static Tree stagedAsOpenRocket(Rocket rocket) {
			return new Tree(RocketPrintTree.create(rocket.getName(), rocket.getChildren()), true, rocket);
		}

		/** The staged tree of every stage (bugs 247 and 248). */
		static Tree stagedFixed(Rocket rocket) {
			List<RocketComponent> stages = new ArrayList<>(rocket.getStageList());
			return new Tree(RocketPrintTree.create(rocket.getName(), stages), true, rocket);
		}
	}

	/** The check model of the CheckTreeManager that listens to @p tree's mouse. */
	static CheckTreeSelectionModel ticksOf(JTree tree) {
		CheckTreeManager manager = null;
		for (MouseListener listener : tree.getMouseListeners()) {
			if (listener instanceof CheckTreeManager found) {
				if (manager != null) {
					throw new IllegalStateException("two managers");
				}
				manager = found;
			}
		}
		if (manager == null) {
			throw new IllegalStateException("a tree without a manager");
		}
		return manager.getSelectionModel();
	}

	static boolean ticked(JTree tree, int row) {
		return ticksOf(tree).isPathSelected(tree.getPathForRow(row), true);
	}

	/** Clicks the box of the row @p row: CheckTreeManager.mouseClicked() (:78-93) on the check model. */
	static void click(JTree tree, int row) {
		TreePath path = tree.getPathForRow(row);
		CheckTreeSelectionModel ticks = ticksOf(tree);
		if (ticks.isPathSelected(path, true)) {
			ticks.removeSelectionPath(path);
		} else {
			ticks.addSelectionPath(path);
		}
		tree.treeDidChange();
	}

	static Object userObject(TreePath path) {
		return ((DefaultMutableTreeNode) path.getLastPathComponent()).getUserObject();
	}

	/** The kind of a CheckBoxNode, by its text as RocketPrintTree.add() finds it; null for another node. */
	static OpenRocketPrintable kindOf(TreePath path) {
		if (userObject(path) instanceof CheckBoxNode node) {
			OpenRocketPrintable kind = OpenRocketPrintable.findByDescription(node.getText());
			if (kind == null) {
				throw new IllegalStateException("no kind " + node.getText());
			}
			return kind;
		}
		return null;
	}

	/** The stage number of a NamedVector, a class of its package. */
	static int stageNumber(Object namedVector) {
		return (Integer) SwingFacts.field(namedVector, "stageNumber");
	}

	/** The stage a row of the staged tree belongs to: a stage's own and those of the kinds below it, else null. */
	static Integer stageOf(boolean staged, TreePath path) {
		if (!staged) {
			return null;
		}
		OpenRocketPrintable kind = kindOf(path);
		if (kind != null) {
			return kind.isStageSpecific() ? stageNumber(userObject(path.getParentPath())) : null;
		}
		// A stage's row holds the two stage specific kinds, the rocket's row the stages.
		DefaultMutableTreeNode node = (DefaultMutableTreeNode) path.getLastPathComponent();
		TreePath child = path.pathByAddingChild(node.getChildAt(0));
		return kindOf(child) == null ? null : stageNumber(userObject(path));
	}

	static List<Object> rows(JTree tree, boolean staged) {
		List<Object> rows = new ArrayList<>();
		for (int r = 0; r < tree.getRowCount(); r++) {
			TreePath path = tree.getPathForRow(r);
			OpenRocketPrintable kind = kindOf(path);
			Map<String, Object> row = CanonicalJson.object();
			// The root, a node of JTree(Vector), is not shown.
			row.put("depth", path.getPathCount() - 2);
			row.put("text", userObject(path).toString());
			row.put("kind", kind == null ? null : kind.name());
			row.put("stage", stageOf(staged, path));
			row.put("ticked", ticked(tree, r));
			rows.add(row);
		}
		return rows;
	}

	static List<Object> ticks(JTree tree) {
		List<Object> ticks = new ArrayList<>();
		for (int r = 0; r < tree.getRowCount(); r++) {
			ticks.add(ticked(tree, r));
		}
		return ticks;
	}

	static boolean anyTick(JTree tree) {
		return ticks(tree).contains(true);
	}

	static List<Object> selection(Map<OpenRocketPrintable, TreeSet<Integer>> chosen) {
		List<Object> selection = new ArrayList<>();
		for (Map.Entry<OpenRocketPrintable, TreeSet<Integer>> entry : chosen.entrySet()) {
			Map<String, Object> item = CanonicalJson.object();
			item.put("kind", entry.getKey().name());
			item.put("stages", new ArrayList<Object>(entry.getValue()));
			selection.add(item);
		}
		return selection;
	}

	/** RocketPrintTree.getToBePrinted(), as it answers now: from the CheckBoxNodes. */
	static List<Object> toBePrinted(RocketPrintTree tree) {
		Map<OpenRocketPrintable, TreeSet<Integer>> chosen = new TreeMap<>();
		for (Iterator<PrintableContext> it = tree.getToBePrinted(); it.hasNext();) {
			PrintableContext context = it.next();
			if (chosen.put(context.getPrintable(), new TreeSet<>(context.getStageNumber())) != null) {
				throw new IllegalStateException("two entries " + context.getPrintable());
			}
		}
		return selection(chosen);
	}

	/** What the ticks of @p tree choose (bug 246), in the unstaged tree for every stage (bug 248). */
	static List<Object> fixedSelection(Tree tree) {
		Map<OpenRocketPrintable, TreeSet<Integer>> chosen = new TreeMap<>();
		for (int r = 0; r < tree.tree.getRowCount(); r++) {
			TreePath path = tree.tree.getPathForRow(r);
			OpenRocketPrintable kind = kindOf(path);
			if (kind == null || !ticked(tree.tree, r)) {
				continue;
			}
			TreeSet<Integer> stages = chosen.computeIfAbsent(kind, k -> new TreeSet<>());
			if (kind.isStageSpecific()) {
				if (tree.staged) {
					stages.add(stageNumber(userObject(path.getParentPath())));
				} else {
					stages.addAll(tree.stageNumbers);
				}
			}
		}
		return selection(chosen);
	}

	/** Paints the whole tree into an image: CheckTreeCellRenderer then copies every tick into its CheckBoxNode. */
	static void paint(JTree tree) {
		Dimension size = tree.getPreferredSize();
		tree.setSize(size);
		BufferedImage image = new BufferedImage(size.width, size.height, BufferedImage.TYPE_INT_ARGB);
		Graphics2D graphics = image.createGraphics();
		tree.paint(graphics);
		graphics.dispose();
	}

	// ------------------------------------------------------------------------------------ the designs' trees

	static void design(File example) throws Exception {
		Rocket rocket = OptimizerEnvironment.loadSettled(example).getRocket();
		List<Object> stages = new ArrayList<>();
		for (AxialStage stage : rocket.getStageList()) {
			Map<String, Object> entry = CanonicalJson.object();
			entry.put("number", stage.getStageNumber());
			entry.put("name", stage.getName());
			entry.put("class", stage.getClass().getName());
			stages.add(entry);
		}
		Map<String, Object> design = CanonicalJson.object();
		design.put("file", example.getName());
		design.put("rocket", rocket.getName());
		design.put("stageCount", rocket.getStageCount());
		design.put("stages", stages);
		line("DESIGN", design);
		openRocketTree(Tree.unstaged(rocket));
		fixedTree(Tree.unstaged(rocket));
		if (rocket.getStageCount() > 1) {
			openRocketTree(Tree.stagedAsOpenRocket(rocket));
			fixedTree(Tree.stagedFixed(rocket));
		}
	}

	static void openRocketTree(Tree tree) {
		paint(tree.tree);
		tree(tree, "openrocket", toBePrinted(tree.tree));
	}

	static void fixedTree(Tree tree) {
		tree(tree, "fixed", fixedSelection(tree));
	}

	static void tree(Tree tree, String form, List<Object> selection) {
		Map<String, Object> record = CanonicalJson.object();
		record.put("shape", shape(tree.staged));
		record.put("form", form);
		record.put("rows", rows(tree.tree, tree.staged));
		record.put("selection", selection);
		line("TREE", record);
	}

	static String shape(boolean staged) {
		return staged ? "staged" : "unstaged";
	}

	// ------------------------------------------------------------------------------------ the steps

	/** The row of @p kind, below the stage @p stage when given. */
	static int row(Tree tree, Integer stage, OpenRocketPrintable kind) {
		for (int r = 0; r < tree.tree.getRowCount(); r++) {
			TreePath path = tree.tree.getPathForRow(r);
			if (kindOf(path) == kind && java.util.Objects.equals(stageOf(tree.staged, path), stage)) {
				return r;
			}
		}
		throw new IllegalStateException("no row " + kind + " of stage " + stage);
	}

	static void steps(File example, boolean staged) throws Exception {
		Rocket rocket = OptimizerEnvironment.loadSettled(example).getRocket();
		Tree tree = staged ? Tree.stagedFixed(rocket) : Tree.unstaged(rocket);
		Map<String, Object> start = CanonicalJson.object();
		start.put("file", example.getName());
		start.put("shape", shape(staged));
		start.put("rows", rows(tree.tree, staged));
		start.put("selection", fixedSelection(tree));
		line("STEPS", start);
		paint(tree.tree);
		switch (example.getName()) {
		case ONE_STAGE -> {
			step(tree, 0, false); // the rocket's row: everything
			step(tree, 0, false); // and nothing
			step(tree, row(tree, null, OpenRocketPrintable.values()[0]), false);
			step(tree, row(tree, null, OpenRocketPrintable.MONTE_CARLO_REPORT), false);
		}
		case THREE_STAGES -> {
			int finTemplates = row(tree, 1, OpenRocketPrintable.FIN_TEMPLATE);
			step(tree, finTemplates, true);
			step(tree, finTemplates, false);
			int firstStage = stageRow(tree, 0);
			step(tree, firstStage, false);
			step(tree, firstStage, false);
			step(tree, 0, false); // the rocket's row: everything
			step(tree, 0, false); // and nothing
		}
		case PARALLEL_STAGE -> step(tree, stageRow(tree, 1), false);
		default -> throw new IllegalStateException(example.getName());
		}
	}

	/** The row of the stage @p stage itself (its kind is null). */
	static int stageRow(Tree tree, int stage) {
		return row(tree, stage, null);
	}

	/** A click on the box of @p row; @p unpainted also reads getToBePrinted() before the tree is painted again. */
	static void step(Tree tree, int row, boolean unpainted) {
		Map<String, Object> step = CanonicalJson.object();
		step.put("row", row);
		step.put("action", ticked(tree.tree, row) ? "untick" : "tick");
		click(tree.tree, row);
		step.put("ticks", ticks(tree.tree));
		step.put("selection", fixedSelection(tree));
		if (unpainted) {
			step.put("unpainted", toBePrinted(tree.tree));
		}
		paint(tree.tree);
		step.put("painted", toBePrinted(tree.tree));
		line("STEP", step);
	}

	// ------------------------------------------------------------------------------------ the dialogs

	/** The components of the class @p type below @p root, those inside another one too, depth first. */
	static <T> void collect(Container root, Class<T> type, List<T> found) {
		for (Component child : root.getComponents()) {
			if (type.isInstance(child)) {
				found.add(type.cast(child));
			}
			if (child instanceof Container container) {
				collect(container, type, found);
			}
		}
	}

	/** The one component of the class @p type below @p root. */
	static <T> T only(Container root, Class<T> type) {
		List<T> found = new ArrayList<>();
		collect(root, type, found);
		if (found.size() != 1) {
			throw new IllegalStateException(found.size() + " " + type.getSimpleName() + " in the dialog");
		}
		return found.get(0);
	}

	/** The one button or check box of the class @p type below @p root with the text of the key @p key. */
	static <T extends AbstractButton> T button(Container root, Class<T> type, String key) {
		String text = Application.getTranslator().get(key);
		List<T> all = new ArrayList<>();
		collect(root, type, all);
		all.removeIf(button -> !text.equals(button.getText()));
		if (all.size() != 1) {
			throw new IllegalStateException(all.size() + " buttons " + text);
		}
		return all.get(0);
	}

	/** Whether @p root binds the Escape key in any of its three input maps. */
	static boolean bindsEscape(JRootPane root) {
		KeyStroke escape = KeyStroke.getKeyStroke(KeyEvent.VK_ESCAPE, 0);
		for (int condition : new int[] { JComponent.WHEN_FOCUSED, JComponent.WHEN_ANCESTOR_OF_FOCUSED_COMPONENT,
				JComponent.WHEN_IN_FOCUSED_WINDOW }) {
			if (root.getInputMap(condition).get(escape) != null) {
				return true;
			}
		}
		return root.getActionForKeyStroke(escape) != null;
	}

	static Map<String, Object> facts(JDialog dialog) {
		JButton defaultButton = dialog.getRootPane().getDefaultButton();
		Map<String, Object> facts = CanonicalJson.object();
		facts.put("title", dialog.getTitle());
		facts.put("modality", dialog.getModalityType().name());
		facts.put("resizable", dialog.isResizable());
		facts.put("defaultButton", defaultButton == null ? null : defaultButton.getText());
		facts.put("escape", bindsEscape(dialog.getRootPane()));
		return facts;
	}

	static void walk(JDialog dialog, int mark) {
		SwingFacts.window = RecordingTranslator.INSTANCE.since(mark);
		SwingFacts.asked = RecordingTranslator.INSTANCE.since(0);
		OptimizerEnvironment.line("WALK", "{}");
		int[] count = new int[1];
		SwingFacts.Options options = new SwingFacts.Options();
		// Every panel's widgets with their MigLayout constraints.
		List<JPanel> panels = new ArrayList<>();
		collect(dialog.getContentPane(), JPanel.class, panels);
		options.cellContainers.addAll(panels);
		SwingFacts.Walk walk = new SwingFacts.Walk(entry -> {
			OptimizerEnvironment.line("E", entry);
			return count[0]++;
		}, options);
		walk.children(dialog.getContentPane(), -1);
		Map<String, Object> end = CanonicalJson.object();
		end.put("entries", count[0]);
		line("ENDWALK", end);
	}

	/** QtRocket's two trees beside a dialog's: the boxes clicked in the dialog are clicked in the shown one. */
	static final class FixedTrees {
		final Tree unstaged;
		/** The staged tree, or the unstaged one of a design of one stage (PrintDialog.java:126). */
		final Tree staged;
		/** The one shown now. */
		Tree shown;

		FixedTrees(Rocket rocket) {
			unstaged = Tree.unstaged(rocket);
			staged = rocket.getStageCount() > 1 ? Tree.stagedFixed(rocket) : unstaged;
			shown = staged;
		}
	}

	static void printDialog(File example) throws Exception {
		OpenRocketDocument document = OptimizerEnvironment.loadSettled(example);
		int mark = RecordingTranslator.INSTANCE.mark();
		// As BasicFrame.printAction() makes it, with the figure's rotation (unused here).
		PrintDialog dialog = new PrintDialog(owner, document, 0.0);
		Map<String, Object> facts = facts(dialog);
		facts.put("file", example.getName());
		line("DIALOG", facts);
		walk(dialog, mark);

		FixedTrees fixed = new FixedTrees(document.getRocket());
		JCheckBox byStage = button(dialog.getContentPane(), JCheckBox.class, "PrintDialog.checkbox.showByStage");
		state(dialog, fixed, "opened");
		untickEverything(shownTree(dialog));
		untickEverything(fixed.shown.tree);
		state(dialog, fixed, "nothingTicked");
		for (String when : new String[] { "byStageClicked", "byStageClickedAgain" }) {
			byStage.doClick();
			fixed.shown = byStage.isSelected() ? fixed.staged : fixed.unstaged;
			state(dialog, fixed, when);
		}
		dialog.dispose();
	}

	/** Clicks each ticked box, from the top down: a parent's click takes the ticks below it too. */
	static void untickEverything(JTree tree) {
		for (int r = 0; r < tree.getRowCount(); r++) {
			if (ticked(tree, r)) {
				click(tree, r);
			}
		}
		if (anyTick(tree)) {
			throw new IllegalStateException("a tick is left");
		}
	}

	static RocketPrintTree shownTree(PrintDialog dialog) {
		return (RocketPrintTree) only(dialog.getContentPane(), JScrollPane.class).getViewport().getView();
	}

	static Map<String, Object> treeState(JTree tree, boolean staged) {
		List<Object> highlighted = new ArrayList<>();
		for (int r = 0; r < tree.getRowCount(); r++) {
			if (tree.isRowSelected(r)) {
				highlighted.add(r);
			}
		}
		Map<String, Object> state = CanonicalJson.object();
		state.put("rows", rows(tree, staged));
		state.put("highlighted", highlighted);
		return state;
	}

	static Map<String, Object> boxState(JCheckBox box) {
		Map<String, Object> state = CanonicalJson.object();
		state.put("enabled", box.isEnabled());
		state.put("selected", box.isSelected());
		return state;
	}

	static void state(PrintDialog dialog, FixedTrees fixed, String when) {
		Container content = dialog.getContentPane();
		// PrintDialog keeps two trees; the design of one stage has one.
		RocketPrintTree shown = shownTree(dialog);
		boolean staged = shown == SwingFacts.field(dialog, "stagedTree")
				&& shown != SwingFacts.field(dialog, "noStagedTree");
		if (staged != fixed.shown.staged) {
			throw new IllegalStateException("the two forms show different trees");
		}
		Map<String, Object> state = CanonicalJson.object();
		state.put("when", when);
		state.put("shown", shape(staged));
		Map<String, Object> settings = CanonicalJson.object();
		settings.put("enabled", button(content, JButton.class, "printdlg.but.settings").isEnabled());
		state.put("settings", settings);
		for (String[] output : new String[][] { { "preview", "PrintDialog.but.previewAndPrint" },
				{ "save", "printdlg.but.saveaspdf" } }) {
			Map<String, Object> enabled = CanonicalJson.object();
			enabled.put("openrocket", button(content, JButton.class, output[1]).isEnabled());
			enabled.put("fixed", anyTick(fixed.shown.tree));
			state.put(output[0], enabled);
		}
		state.put("updateSimulations",
				boxState(button(content, JCheckBox.class, "PrintDialog.checkbox.updateSimulations")));
		state.put("showByStage", boxState(button(content, JCheckBox.class, "PrintDialog.checkbox.showByStage")));
		state.put("openrocket", treeState(shown, staged));
		state.put("fixed", treeState(fixed.shown.tree, staged));
		line("STATE", state);
	}

	// ------------------------------------------------------------------------------------ the settings dialog

	static List<Object> rgb(Color color) {
		return List.of(color.getRed(), color.getGreen(), color.getBlue());
	}

	/** The items of the @p index-th combo box: each enum constant's name and the text it shows. */
	static List<Object> items(JDialog dialog, int index) {
		@SuppressWarnings("rawtypes")
		List<JComboBox> combos = new ArrayList<>();
		collect(dialog.getContentPane(), JComboBox.class, combos);
		if (combos.size() != 2) {
			throw new IllegalStateException(combos.size() + " combo boxes");
		}
		List<Object> items = new ArrayList<>();
		for (int i = 0; i < combos.get(index).getItemCount(); i++) {
			Object value = combos.get(index).getItemAt(i);
			Map<String, Object> item = CanonicalJson.object();
			item.put("name", ((Enum<?>) value).name());
			item.put("text", value.toString());
			items.add(item);
		}
		return items;
	}

	static void settingsWalk(PrintSettingsDialog dialog, int mark, PrintSettings settings, String when, String form) {
		Map<String, Object> values = CanonicalJson.object();
		values.put("templateFillColor", rgb(settings.getTemplateFillColor()));
		values.put("templateBorderColor", rgb(settings.getTemplateBorderColor()));
		values.put("paperSize", settings.getPaperSize().name());
		values.put("paperOrientation", settings.getPaperOrientation().name());
		Map<String, Object> record = CanonicalJson.object();
		record.put("when", when);
		record.put("form", form);
		record.put("settings", values);
		line("SETTINGSWALK", record);
		walk(dialog, mark);
	}

	static void settingsDialog() {
		PrintSettings settings = new PrintSettings();
		settings.setTemplateFillColor(new Color(255, 0, 0));
		settings.setTemplateBorderColor(new Color(0, 0, 255));
		settings.setPaperSize(PaperSize.LEGAL);
		settings.setPaperOrientation(PaperOrientation.LANDSCAPE);
		int mark = RecordingTranslator.INSTANCE.mark();
		PrintSettingsDialog dialog = new PrintSettingsDialog(owner, settings);
		Map<String, Object> facts = facts(dialog);
		facts.put("paperSizes", items(dialog, 0));
		facts.put("orientations", items(dialog, 1));
		line("SETTINGS", facts);
		settingsWalk(dialog, mark, settings, "opened", "openrocket");
		button(dialog.getContentPane(), JButton.class, "PrintSettingsDialog.but.Reset").doClick();
		settingsWalk(dialog, mark, settings, "reset", "openrocket");
		dialog.dispose();
		// Bug 249's fix: the four controls show the settings, as a new dialog's do.
		mark = RecordingTranslator.INSTANCE.mark();
		PrintSettingsDialog anew = new PrintSettingsDialog(owner, settings);
		settingsWalk(anew, mark, settings, "reset", "fixed");
		anew.dispose();
	}
}
