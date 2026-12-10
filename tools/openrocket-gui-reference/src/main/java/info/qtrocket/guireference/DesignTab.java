package info.qtrocket.guireference;

import java.awt.BorderLayout;
import java.awt.Color;
import java.awt.Component;
import java.awt.Dialog;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;
import java.util.function.Supplier;
import java.util.prefs.BackingStoreException;
import java.util.prefs.Preferences;
import java.util.stream.Stream;

import javax.swing.Action;
import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JDialog;
import javax.swing.JFormattedTextField;
import javax.swing.JFrame;
import javax.swing.JMenuItem;
import javax.swing.JPanel;
import javax.swing.JSpinner;
import javax.swing.JTabbedPane;
import javax.swing.JTable;
import javax.swing.tree.TreeSelectionModel;

import com.google.gson.JsonArray;
import com.google.gson.JsonNull;
import com.google.gson.JsonObject;
import com.google.gson.JsonPrimitive;

import info.openrocket.core.appearance.Appearance;
import info.openrocket.core.appearance.defaults.DefaultAppearance;
import info.openrocket.core.database.Database;
import info.openrocket.core.database.Databases;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.material.Material;
import info.openrocket.core.preferences.DocumentPreferences;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.FreeformFinSet;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.ORColor;
import info.openrocket.swing.gui.adaptors.MaterialModel;
import info.openrocket.swing.gui.components.ColorChooserButton;
import info.openrocket.swing.gui.configdialog.ComponentConfigDialog;
import info.openrocket.swing.gui.configdialog.RocketComponentConfig;
import info.openrocket.swing.gui.dialogs.DisplaySettingsDialog;
import info.openrocket.swing.gui.dialogs.ScaleDialog;
import info.openrocket.swing.gui.dialogs.preferences.GraphicsPreferencesPanel;
import info.openrocket.swing.gui.dialogs.preferences.MaterialEditPanel;
import info.openrocket.swing.gui.figure3d.scene.properties.GraphicsQualitySettings;
import info.openrocket.swing.gui.main.BasicFrame;
import info.openrocket.swing.gui.main.DocumentSelectionModel;
import info.openrocket.swing.gui.main.ExportDecalAction;
import info.openrocket.swing.gui.main.ExportDecalSelectionDialog;
import info.openrocket.swing.gui.main.UndoRedoAction;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.gui.widgets.DropdownButton;
import info.openrocket.swing.gui.widgets.GroupableAndSearchableComboBox;

/**
 * OpenRocket's Design tab of the window of a version 4 scenario (Milestone 5): the design view (a real RocketPanel,
 * made as BasicFrame makes it after the Motors &amp; Configuration tab, BasicFrame.java:258-260, with the property
 * openrocket.3d.disable and the preference ComputeFlightInBackground off, so that nothing builds a 3D figure or runs a
 * simulation) in a frame on the virtual display, which is the parent of the configuration dialog and of the dialogs of
 * the steps; and the steps of the Design tab that version 4 adds, done by OpenRocket's own code: the real configuration
 * dialog (ComponentConfigDialog.showDialog), its Appearance tab ({@link AppearanceSteps}), a material combo's "Add
 * custom material" and the freeform fin editor's Scale Fin; Edit &gt; Select &gt; Components of same color and Edit
 * &gt; Scale (RocketActions' SelectSameColorAction and ScaleAction, copied: RocketActions cannot be made, see
 * SimulationsTab); Edit &gt; Preferences on its Materials tab (OpenRocket's real MaterialEditPanel in a modal dialog
 * with the Preferences dialog's OK: PreferencesDialog itself needs a BasicFrame made by its constructor as its
 * owner); the design view's View settings (DisplaySettingsDialog through the footer's button); File &gt; Save decal
 * images... (ExportDecalAction.export with its dialogs).
 * <p>
 * The allocated BasicFrame of the window (FlightConfigurationTab.WindowFrame) gets this RocketPanel (its field
 * rocketpanel), which BasicFrame.getAllFrames()'s users read (MaterialEditPanel looks up the designs that use a
 * material through it).
 * <p>
 * Every method runs on the event dispatch thread. The modal dialogs are answered by {@link DesignQuestions}.
 * <p>
 * Version 5 (Milestone 6): the design view is made without openrocket.3d.disable, so that its 3D views are OpenRocket's
 * live 3D view, whose steps {@link DesignView3D} drives; this class adds View settings' 3D controls (displayEdit3D,
 * QtRocket's fix of bug 122 after a Cancel) and the Graphics preference page (graphics).
 */
final class DesignTab {

	private static final Translator trans = Application.getTranslator();

	private final OpenRocketDocument document;
	private final Rocket rocket;
	private final DocumentSelectionModel selectionModel;
	private final RocketPanel rocketPanel;
	private final JFrame window;
	private final DesignQuestions questions;
	/** The scenario's schema version: 4, or 5 (Milestone 6: the live 3D view, View settings' 3D controls). */
	private final int version;
	/**
	 * OpenRocket's state of File &gt; Save decal images..., which BasicFrame sets once when it makes the window (bug 64:
	 * BasicFrame.java:626-635); QtRocket's follows the document's decal list.
	 */
	private final boolean exportDecalsAtCreation;
	private Action undoAction;
	private Action redoAction;
	/** What a user sees of the document's state (undo, redo, saved, the tree), for bug 85's checks. */
	private Supplier<String> visibleState;

	/**
	 * The design view of the window of @p document (BasicFrame.java:258-260: made after the Motors &amp;
	 * Configuration tab, its selection model the component tree's @p treeSelection), registered in the allocated
	 * BasicFrame @p frame; the files of the texture choosers are relative to @p repository, the export saves below
	 * @p exportDirectory; @p version is the scenario's schema version (4, or 5: the design view's 3D view is live,
	 * GuiReference sets openrocket.3d.disable for version 4 only).
	 */
	DesignTab(OpenRocketDocument document, DocumentSelectionModel selectionModel, TreeSelectionModel treeSelection,
			BasicFrame frame, Path repository, Path exportDirectory, int version) throws java.io.IOException {
		// The export's directory, empty, which the save chooser of Save decal images opens.
		Files.createDirectories(exportDirectory);
		this.version = version;
		this.document = document;
		this.rocket = document.getRocket();
		this.selectionModel = selectionModel;
		exportDecalsAtCreation = !document.getDecalList().isEmpty();
		rocketPanel = new RocketPanel(document, frame);
		rocketPanel.setSelectionModel(treeSelection);
		Reflection.set(BasicFrame.class, frame, "rocketpanel", rocketPanel);
		questions = new DesignQuestions(document, repository, exportDirectory);
		window = new JFrame("QtRocket GUI reference: design");
		window.add(rocketPanel);
		window.setSize(1100, 700);
		window.setVisible(true);
	}

	/** The window's undo and redo actions, and what a user sees of the document (bug 85's checks). */
	void connect(Action undo, Action redo, Supplier<String> visible) {
		this.undoAction = undo;
		this.redoAction = redo;
		this.visibleState = visible;
	}

	/** The frame of the design view: the parent of the configuration dialog. */
	JFrame window() {
		return window;
	}

	/** The design view (version 5: its live 3D view is DesignView3D's). */
	RocketPanel rocketPanel() {
		return rocketPanel;
	}

	/** Closes the frame and the configuration dialog. */
	void dispose() {
		ComponentConfigDialog.disposeDialog();
		window.dispose();
	}

	/** The questions the last step asked. */
	List<JsonObject> askedQuestions() {
		return questions.asked();
	}

	/** Where the last step's record shows one of QtRocket's fixes the tool made in OpenRocket's run. */
	List<JsonObject> toolFixes() {
		return questions.toolFixes();
	}

	/** Before a step. */
	void beginStep() {
		questions.clear();
	}

	// ------------------------------------------------------------------ the configuration dialog

	/**
	 * Edit &gt; Edit's dialog (EditAction.editComponents: ComponentConfigDialog.showDialog(parentFrame, document,
	 * component), which adds the undo position "Modify ..."): OpenRocket's real, modeless configuration dialog of
	 * @p component, over the design view's frame.
	 */
	ComponentConfigDialog openConfigDialog(RocketComponent component) {
		ComponentConfigDialog.showDialog(window, document, component);
		SimulationQuestions.flushQueue();
		ComponentConfigDialog dialog = ComponentConfigDialog.getDialog();
		if (dialog == null || !dialog.isVisible() || dialog.getComponent() != component) {
			throw new IllegalStateException("the configuration dialog of " + component.getName() + " did not open");
		}
		return dialog;
	}

	/** OK of the open configuration dialog (RocketComponentConfig's okButton: disposeDialog()). */
	void okConfigDialog(ComponentConfigDialog dialog) {
		RocketComponentConfig configurator = configurator(dialog);
		JButton ok = (JButton) Reflection.get(RocketComponentConfig.class, configurator, "okButton");
		questions.operation(() -> ok.doClick(0), List.of());
		if (dialog.isVisible()) {
			throw new IllegalStateException("OK left the configuration dialog open");
		}
	}

	/** One edit of the open dialog's Appearance tab (AppearanceSteps). */
	void appearance(ComponentConfigDialog dialog, JsonObject edit) {
		questions.operation(() -> AppearanceSteps.edit(dialog, document, edit, questions), List.of());
	}

	/**
	 * The material combo of the property @p field ("Material", "LineMaterial", "FilletMaterial"...) in the open
	 * dialog: "Add custom material" of its popup (MaterialComboBox.createComboBox: SwingUtilities.invokeLater(
	 * MaterialModel.addCustomMaterial())), its CustomMaterialDialog answered with @p answer; the combo's tab brought
	 * into view first.
	 */
	void addCustomMaterial(ComponentConfigDialog dialog, String field, JsonObject answer) {
		RocketComponentConfig configurator = configurator(dialog);
		JComboBox<?> combo = null;
		for (Component c : configDialogComponents(configurator)) {
			if (c instanceof JComboBox<?> box && box.getModel() instanceof MaterialModel model
					&& ("get" + field).equals(materialGetter(model))) {
				combo = box;
			}
		}
		if (!(combo instanceof GroupableAndSearchableComboBox<?, ?> searchable)) {
			throw new IllegalArgumentException("the dialog has no material combo of " + field);
		}
		bringIntoView(configurator, combo);
		if (!combo.isShowing() || !combo.isEnabled()) {
			throw new IllegalStateException("the material combo of " + field + " is not shown or disabled");
		}
		Component[] extras = (Component[]) Reflection.get(GroupableAndSearchableComboBox.class, searchable,
				"extraGroupPopupWidgets");
		JButton add = (JButton) extras[0];
		if (!trans.get("MaterialPanel.but.AddCustomMaterial").equals(add.getText())) {
			throw new IllegalStateException("the material combo's first popup button is " + add.getText());
		}
		questions.operation(() -> add.doClick(0), List.of(questions.customMaterial(answer)));
	}

	/** The getter's name of a MaterialModel ("getMaterial"). */
	private static String materialGetter(MaterialModel model) {
		Object getter = Reflection.get(MaterialModel.class, model, "getMethod");
		java.lang.reflect.Method method = (java.lang.reflect.Method) Reflection.get(getter.getClass(), getter,
				"method");
		return method.getName();
	}

	/**
	 * Point Actions &gt; Scale Fin of the open freeform fin set dialog (FreeformFinSetConfig.java:316-328: the scale
	 * dialog over the fin set alone, onlySelection), its dialog answered with @p answer. Refused for a dialog of several
	 * fin sets (QtRocket scales each by its own values, O-M5-7; OpenRocket's config listeners copy the main one's).
	 */
	void scaleFin(ComponentConfigDialog dialog, JsonObject answer) {
		RocketComponentConfig configurator = configurator(dialog);
		if (!(dialog.getComponent() instanceof FreeformFinSet finset)) {
			throw new IllegalStateException("Scale Fin is the freeform fin set dialog's");
		}
		if (!finset.getConfigListeners().isEmpty()) {
			throw new IllegalStateException("Scale Fin of a dialog of several fin sets: QtRocket scales each by its own"
					+ " values (O-M5-7), OpenRocket's config listeners copy the main fin set's");
		}
		DropdownButton actions = null;
		for (Component c : configDialogComponents(configurator)) {
			if (c instanceof DropdownButton b) {
				actions = b;
			}
		}
		if (actions == null) {
			throw new IllegalStateException("the fin set dialog has no Point Actions button");
		}
		bringIntoView(configurator, actions);
		if (!actions.isShowing() || !actions.isEnabled()) {
			throw new IllegalStateException("the Point Actions button is not shown or disabled");
		}
		JMenuItem item = null;
		for (Component c : actions.getPopupMenu().getComponents()) {
			if (c instanceof JMenuItem m && trans.get("FreeformFinSetConfig.lbl.scaleFin").equals(m.getText())) {
				item = m;
			}
		}
		if (item == null) {
			throw new IllegalStateException("Point Actions has no Scale Fin");
		}
		JMenuItem scaleFin = item;
		String stored = nextUndoDescription();
		questions.operation(() -> scaleFin.doClick(0), List.of(questions.scaleDialog(answer, List.of(finset))));
		fixScaleUndo(stored);
	}

	/** The simple name of the panel class of @p dialog's contents ("BodyTubeConfig", "RocketComponentConfig"). */
	static String panelOf(ComponentConfigDialog dialog) {
		return configurator(dialog).getClass().getSimpleName();
	}

	private static RocketComponentConfig configurator(ComponentConfigDialog dialog) {
		return (RocketComponentConfig) Reflection.get(ComponentConfigDialog.class, dialog, "configurator");
	}

	/** Every component of the configurator, the pages of its tabs included. */
	private static List<Component> configDialogComponents(RocketComponentConfig configurator) {
		List<Component> all = new ArrayList<>(AppearanceSteps.components(configurator));
		JTabbedPane tabs = (JTabbedPane) Reflection.get(RocketComponentConfig.class, configurator, "tabbedPane");
		for (int i = 0; i < tabs.getTabCount(); i++) {
			for (Component c : AppearanceSteps.components(tabs.getComponentAt(i))) {
				if (!all.contains(c)) {
					all.add(c);
				}
			}
		}
		return all;
	}

	/** The configurator's tab that holds @p c selected, as a user selects it. */
	private static void bringIntoView(RocketComponentConfig configurator, Component c) {
		JTabbedPane tabs = (JTabbedPane) Reflection.get(RocketComponentConfig.class, configurator, "tabbedPane");
		for (int i = 0; i < tabs.getTabCount(); i++) {
			if (AppearanceSteps.components(tabs.getComponentAt(i)).contains(c)) {
				if (tabs.getSelectedIndex() != i) {
					tabs.setSelectedIndex(i);
				}
				return;
			}
		}
	}

	// ------------------------------------------------------------------ Edit > Select > Components of same color

	/**
	 * Edit &gt; Select &gt; Components of same color (RocketActions.SelectSameColorAction, :1009-1084, copied): enabled
	 * when one massive component is selected; selects it and every component whose appearance's paint has its RGB,
	 * the default appearance for a component without one, both or neither having an explicit appearance.
	 */
	void selectSameColor() {
		List<RocketComponent> components = selectionModel.getSelectedComponents();
		// SelectSameColorAction.clipboardChanged().
		if (!(components.size() == 1 && components.get(0).isMassive())) {
			throw new IllegalStateException("Select > Components of same color is disabled (it needs one massive"
					+ " component selected)");
		}
		RocketComponent component = components.get(0);
		List<RocketComponent> same = new ArrayList<>();
		same.add(component);
		for (RocketComponent c : rocket) {
			if (c == component) {
				continue;
			}
			if (isAppearanceEqual(component, c)) {
				same.add(c);
			}
		}
		selectionModel.setSelectedComponents(same);
	}

	private static boolean isAppearanceEqual(RocketComponent component1, RocketComponent component2) {
		Appearance appearance1 = component1.getAppearance();
		Appearance appearance2 = component2.getAppearance();
		if ((appearance1 == null && appearance2 != null) || (appearance1 != null && appearance2 == null)) {
			return false;
		}
		appearance1 = appearance1 == null ? DefaultAppearance.getDefaultAppearance(component1) : appearance1;
		appearance2 = appearance2 == null ? DefaultAppearance.getDefaultAppearance(component2) : appearance2;
		ORColor color1 = appearance1.getPaint();
		ORColor color2 = appearance2.getPaint();
		if (color1 == null && color2 == null) {
			return true;
		}
		if (color1 == null || color2 == null) {
			return false;
		}
		return color1.getRed() == color2.getRed() && color1.getGreen() == color2.getGreen()
				&& color1.getBlue() == color2.getBlue();
	}

	// ------------------------------------------------------------------ Edit > Scale

	/**
	 * Edit &gt; Scale... (RocketActions.ScaleAction, :1116-1139, copied: always enabled; new ScaleDialog(document,
	 * the selected components, null), shown and disposed), its dialog answered with @p answer, and QtRocket's fix of
	 * bug 68 (fixScaleUndo).
	 */
	void scale(JsonObject answer) {
		List<RocketComponent> selection = selectionModel.getSelectedComponents();
		String stored = nextUndoDescription();
		questions.operation(() -> {
			ScaleDialog dialog = new ScaleDialog(document, selection, null);
			dialog.setVisible(true);
			dialog.dispose();
		}, List.of(questions.scaleDialog(answer, selection)));
		fixScaleUndo(stored);
	}

	/** The document's description of its next undo position (startUndo keeps it for stopUndo). */
	private String nextUndoDescription() {
		return (String) Reflection.get(OpenRocketDocument.class, document, "nextDescription");
	}

	/**
	 * QtRocket's fix of OpenRocket bug 68 after a scale (README.md, version 4): OpenRocket's scale button turns the
	 * rocket's events off before doScale() starts the undo item, so that its stopUndo() finds the document clean and the
	 * events that follow name the undo step after what came before (@p stored, the description before startUndo).
	 * QtRocket's DesignScaling starts the item first and stops it after both events, which gives the state the tool
	 * makes here: the current undo state described as the scale ("Scale rocket", "Scale components", "Scale component"),
	 * then a new undo position of @p stored (OpenRocketDocument.addUndoPosition, as QtRocket's stopUndo() adds it), the
	 * actions refreshed. The record lists the fix where the undo text differs from OpenRocket's.
	 */
	@SuppressWarnings("unchecked")
	private void fixScaleUndo(String stored) {
		String scope = questions.scaledScope();
		if (scope == null) {
			return;
		}
		String before = (String) undoAction.getValue(Action.NAME);
		List<String> descriptions = (List<String>) Reflection.get(OpenRocketDocument.class, document,
				"undoDescription");
		int position = (Integer) Reflection.get(OpenRocketDocument.class, document, "undoPosition");
		descriptions.set(position, DesignQuestions.scaleUndoText(scope));
		document.addUndoPosition(stored);
		((UndoRedoAction) undoAction).setAllValues();
		((UndoRedoAction) redoAction).setAllValues();
		String after = (String) undoAction.getValue(Action.NAME);
		if (!after.equals(before)) {
			questions.addToolFix(68, "the scale's undo item named after the scale: \"" + after + "\" (OpenRocket: \""
					+ before + "\")");
		}
	}

	// ------------------------------------------------------------------ Preferences > Materials

	/**
	 * Edit &gt; Preferences on its Materials tab: OpenRocket's real MaterialEditPanel in a modal dialog of the
	 * Preferences dialog's title over the design view's frame, answered with @p answer ({"actions": [...], "button":
	 * "ok"}); after it closes what PreferencesDialog's OK does (storeAndApplyPreferences: the default units stored, the
	 * design view refreshed). Cancel is no answer (bug 82: OpenRocket's Cancel re-imports the preferences' snapshot).
	 * The other tabs of the dialog are not made.
	 */
	void materials(JsonObject answer) {
		JDialog dialog = new JDialog(window, trans.get("pref.dlg.title.Preferences"), Dialog.ModalityType.APPLICATION_MODAL);
		MaterialEditPanel page = new MaterialEditPanel(document);
		JPanel content = new JPanel(new BorderLayout());
		content.add(page, BorderLayout.CENTER);
		JButton ok = new JButton(trans.get("dlg.but.ok"));
		ok.addActionListener(e -> dialog.dispose());
		JPanel buttons = new JPanel();
		buttons.add(ok);
		content.add(buttons, BorderLayout.SOUTH);
		dialog.setContentPane(content);
		dialog.setSize(900, 600);
		questions.operation(() -> {
			dialog.setVisible(true);
			// PreferencesDialog.storeAndApplyPreferences(preferences, parentFrame) and refreshParentFrame().
			((SwingPreferences) Application.getPreferences()).storeDefaultUnits();
			rocketPanel.updateExtras();
			rocketPanel.updateFigures();
			rocketPanel.updateRulers();
		}, List.of(new DesignQuestions.Pending("the answer to the Materials page",
				d -> materialsPage(d, page, answer))));
	}

	private void materialsPage(JDialog dialog, MaterialEditPanel page, JsonObject answer) {
		Questions.members(answer, Set.of("button"), Set.of("actions", "button"));
		JsonObject question = new JsonObject();
		question.addProperty("question", "materials");
		question.addProperty("title", dialog.getTitle());
		question.add("page", pageState(page));
		questions.asked().add(question);
		if (answer.has("actions")) {
			JsonArray actions = answer.getAsJsonArray("actions");
			for (int i = 0; i < actions.size(); i++) {
				try {
					materialsAction(page, actions.get(i).getAsJsonObject());
				} catch (RuntimeException e) {
					throw new IllegalStateException("action " + i + " of the Materials page failed: " + actions.get(i),
							e);
				}
				SimulationQuestions.flushQueue();
			}
		}
		question.add("answered", pageState(page));
		if (!"ok".equals(Questions.string(answer, "button"))) {
			throw new IllegalArgumentException("the Preferences dialog is closed with ok (bug 82: OpenRocket's Cancel"
					+ " re-imports the preferences' snapshot and loses a user material)");
		}
		Questions.click(dialog, trans.get("dlg.but.ok"));
	}

	/**
	 * One action of the Materials page: {"select": {"material": name, "type": "BULK" | "SURFACE" | "LINE"}} (a click on
	 * its row), {"new": the custom material dialog's answer} (New), {"edit": its answer} (Edit of the selected row),
	 * {"delete": {} or {"message": the in-use message's answer}} (Delete of the selected row), {"revertAll": the
	 * question's answer} (Revert all). Each but select must change the materials (a cancelled dialog or question none);
	 * none may change what a user sees of the design but the materials it uses (bug 85: OpenRocket's page fires a mass
	 * change after every action, which QtRocket's does not).
	 */
	private void materialsAction(MaterialEditPanel page, JsonObject action) {
		if (action.size() != 1) {
			throw new IllegalArgumentException("a Materials page action has exactly one member");
		}
		String kind = action.keySet().iterator().next();
		JTable table = (JTable) Reflection.get(MaterialEditPanel.class, page, "table");
		if (kind.equals("select")) {
			JsonObject row = action.getAsJsonObject("select");
			Questions.members(row, Set.of("material", "type"), Set.of("material", "type"));
			int index = materialRow(page, Questions.string(row, "material"), Questions.string(row, "type"));
			if (table.getSelectedRow() == index) {
				throw new IllegalStateException("the row of " + Questions.string(row, "material") + " is selected"
						+ " already");
			}
			table.changeSelection(index, 0, false, false);
			return;
		}
		String materialsBefore = materialsState().toString();
		String visibleBefore = visibleState.get();
		String treeBefore = treeDigest();
		boolean cancelled;
		switch (kind) {
			case "new" -> {
				JsonObject custom = action.getAsJsonObject("new");
				cancelled = "cancel".equals(Questions.string(custom, "button"));
				questions.clickWith(pageButton(page, "addButton"), List.of(questions.customMaterial(custom)));
			}
			case "edit" -> {
				Material m = selectedMaterial(page);
				if (!m.isUserDefined()) {
					throw new IllegalStateException("bug 74: OpenRocket's Edit of the built-in " + m.getName()
							+ " removes it for the session");
				}
				if (m.isDocumentMaterial() && document.getFile() != null) {
					throw new IllegalStateException("bug 73: OpenRocket's Edit of the document material " + m.getName()
							+ " of a design opened from a file changes one of its components");
				}
				requireNoFilletOnlyUse(m);
				JsonObject custom = action.getAsJsonObject("edit");
				cancelled = "cancel".equals(Questions.string(custom, "button"));
				questions.clickWith(pageButton(page, "editButton"), List.of(questions.customMaterial(custom)));
			}
			case "delete" -> {
				Material m = selectedMaterial(page);
				requireNoFilletOnlyUse(m);
				JsonObject delete = action.getAsJsonObject("delete");
				Questions.members(delete, Set.of(), Set.of("message"));
				List<DesignQuestions.Pending> answers = new ArrayList<>();
				if (delete.has("message")) {
					requirePlainNames(m);
					answers.add(questions.confirm("the answer to the material in use message",
							delete.getAsJsonObject("message"), DesignQuestions.optionButtons("ok")));
				}
				cancelled = false;
				questions.clickWith(pageButton(page, "deleteButton"), answers);
			}
			case "revertAll" -> {
				JsonObject confirm = action.getAsJsonObject("revertAll");
				cancelled = !"yes".equals(Questions.string(confirm, "button"));
				if (!cancelled) {
					requireNoUserMaterialInUse();
				}
				questions.clickWith(pageButton(page, "revertButton"), List.of(questions.confirm(
						"the answer to Revert all", confirm, DesignQuestions.optionButtons("yes", "no"))));
			}
			default -> throw new IllegalArgumentException("no Materials page action " + kind);
		}
		boolean changed = !materialsBefore.equals(materialsState().toString());
		if (cancelled == changed) {
			throw new IllegalStateException("the action " + kind + (cancelled ? " was cancelled but changed the"
					+ " materials" : " left the materials as they were: it checks nothing"));
		}
		if (treeBefore.equals(treeDigest()) && !visibleBefore.equals(visibleState.get())) {
			throw new IllegalStateException("bug 85: OpenRocket's Materials page changed the design's undo, redo or"
					+ " saved state without changing the design (" + visibleBefore + " -> " + visibleState.get()
					+ "); QtRocket's leaves them: act on the page while the design is modified and nothing can be"
					+ " redone");
		}
	}

	private static JButton pageButton(MaterialEditPanel page, String field) {
		return (JButton) Reflection.get(MaterialEditPanel.class, page, field);
	}

	@SuppressWarnings("unchecked")
	private static List<Material> pageRows(MaterialEditPanel page) {
		return (List<Material>) Reflection.get(MaterialEditPanel.class, page, "materialRows");
	}

	/** The table row of the material @p name of @p type (the table is never sorted: view and model rows agree). */
	private static int materialRow(MaterialEditPanel page, String name, String type) {
		List<Material> rows = pageRows(page);
		int found = -1;
		for (int i = 0; i < rows.size(); i++) {
			if (rows.get(i).getName().equals(name) && rows.get(i).getType().name().equals(type)) {
				if (found >= 0) {
					throw new IllegalStateException("the Materials page lists " + name + " twice");
				}
				found = i;
			}
		}
		if (found < 0) {
			throw new IllegalArgumentException("the Materials page has no row " + name + " (" + type + ")");
		}
		return found;
	}

	private static Material selectedMaterial(MaterialEditPanel page) {
		JTable table = (JTable) Reflection.get(MaterialEditPanel.class, page, "table");
		int row = table.getSelectedRow();
		if (row < 0) {
			throw new IllegalStateException("no row of the Materials page is selected");
		}
		return pageRows(page).get(table.convertRowIndexToModel(row));
	}

	/** Bug 80: OpenRocket does not count a fin set's fillet material as in use. */
	private void requireNoFilletOnlyUse(Material m) {
		for (RocketComponent c : rocket) {
			if (c instanceof FinSet f && m.equals(f.getFilletMaterial()) && !m.equals(f.getMaterial())) {
				throw new IllegalStateException("bug 80: OpenRocket does not see that the fillet of " + c.getName()
						+ " uses " + m.getName());
			}
		}
	}

	/** Bug 84: OpenRocket's in-use messages put the names into HTML unescaped. */
	private void requirePlainNames(Material m) {
		List<String> names = new ArrayList<>();
		names.add(m.getName());
		for (RocketComponent c : rocket) {
			names.add(c.getName());
		}
		if (document.getFile() != null) {
			names.add(document.getFile().getName());
		}
		for (String name : names) {
			if (name.contains("<") || name.contains(">") || name.contains("&")) {
				throw new IllegalStateException("bug 84: OpenRocket's message shows the name " + name + " as HTML");
			}
		}
	}

	/** Bug 81: OpenRocket's Revert all removes the user materials the design uses. */
	private void requireNoUserMaterialInUse() {
		for (RocketComponent c : rocket) {
			List<Material> materials = c.getAllMaterials();
			if (materials == null) {
				continue;
			}
			for (Material m : materials) {
				if (m != null && m.isUserDefined()) {
					throw new IllegalStateException("bug 81: OpenRocket's Revert all removes the user material "
							+ m.getName() + ", which " + c.getName() + " uses");
				}
			}
		}
	}

	/** The Materials page as it shows: its user-defined rows (the table's texts), the selected row, the buttons. */
	private static JsonObject pageState(MaterialEditPanel page) {
		JTable table = (JTable) Reflection.get(MaterialEditPanel.class, page, "table");
		List<Material> rows = pageRows(page);
		JsonObject state = new JsonObject();
		JsonArray userRows = new JsonArray();
		for (int view = 0; view < table.getRowCount(); view++) {
			int model = table.convertRowIndexToModel(view);
			if (!rows.get(model).isUserDefined()) {
				continue;
			}
			JsonArray cells = new JsonArray();
			for (int column = 0; column < table.getColumnCount(); column++) {
				Object value = table.getModel().getValueAt(model, table.convertColumnIndexToModel(column));
				cells.add(value == null ? "" : value.toString());
			}
			userRows.add(cells);
		}
		state.add("userRows", userRows);
		int selected = table.getSelectedRow();
		state.add("selected", selected < 0 ? JsonNull.INSTANCE
				: new JsonPrimitive(rows.get(table.convertRowIndexToModel(selected)).getName()));
		JsonObject buttons = new JsonObject();
		buttons.addProperty("new", pageButton(page, "addButton").isEnabled());
		buttons.addProperty("edit", pageButton(page, "editButton").isEnabled());
		buttons.addProperty("delete", pageButton(page, "deleteButton").isEnabled());
		buttons.addProperty("revertAll", pageButton(page, "revertButton").isEnabled());
		state.add("buttons", buttons);
		return state;
	}

	// ------------------------------------------------------------------ Preferences > Graphics (version 5)

	/**
	 * Edit &gt; Preferences on its Graphics tab (version 5): OpenRocket's real GraphicsPreferencesPanel in a modal
	 * dialog of the Preferences dialog's title over the design view's frame, as {@link #materials} runs the Materials
	 * page, answered with @p answer ({"edits": [...], "button": "ok"}); after it closes what PreferencesDialog's OK does
	 * (storeAndApplyPreferences: the default units stored, the design view refreshed). The page stores each edit as it
	 * is made. Cancel is no answer (OpenRocket bug 123: Preferences' Cancel leaves the open 3D views with the discarded
	 * live settings). An edit, by the page's local variable (GraphicsPreferencesPanel.java:161-311): {"field":
	 * "enableGL" | "enableMSAA" | "enableFXAA" | "enableShadows" | "enableAmbientOcclusion" |
	 * "reduceEffectsDuringInteraction" | "enableRoughness", "checked": ...} (a check box clicked), {"field":
	 * "renderQualityCombo", "item": "LOW" | "MEDIUM" | "HIGH"} (the default level of detail chosen in its popup) or
	 * {"field": "dragSensitivitySpinner", "text": ...} (the 3D drag sensitivity typed and committed: its spinner takes
	 * 0.05 to 5, OpenRocket bug 124 being a stored value above 5).
	 */
	void graphics(JsonObject answer) {
		JDialog dialog = new JDialog(window, trans.get("pref.dlg.title.Preferences"), Dialog.ModalityType.APPLICATION_MODAL);
		GraphicsPreferencesPanel page = new GraphicsPreferencesPanel(dialog);
		JPanel content = new JPanel(new BorderLayout());
		content.add(page, BorderLayout.CENTER);
		JButton ok = new JButton(trans.get("dlg.but.ok"));
		ok.addActionListener(e -> dialog.dispose());
		JPanel buttons = new JPanel();
		buttons.add(ok);
		content.add(buttons, BorderLayout.SOUTH);
		dialog.setContentPane(content);
		dialog.setSize(900, 700);
		questions.operation(() -> {
			dialog.setVisible(true);
			// PreferencesDialog.storeAndApplyPreferences(preferences, parentFrame) and refreshParentFrame().
			((SwingPreferences) Application.getPreferences()).storeDefaultUnits();
			rocketPanel.updateExtras();
			rocketPanel.updateFigures();
			rocketPanel.updateRulers();
		}, List.of(new DesignQuestions.Pending("the answer to the Graphics page", d -> graphicsPage(d, page,
				answer))));
	}

	private void graphicsPage(JDialog dialog, GraphicsPreferencesPanel page, JsonObject answer) throws Exception {
		Questions.members(answer, Set.of("button"), Set.of("edits", "button"));
		JsonObject question = new JsonObject();
		question.addProperty("question", "graphics");
		question.addProperty("title", dialog.getTitle());
		question.add("page", graphicsState(page));
		questions.asked().add(question);
		if (answer.has("edits")) {
			JsonArray edits = answer.getAsJsonArray("edits");
			for (int i = 0; i < edits.size(); i++) {
				try {
					graphicsEdit(page, edits.get(i).getAsJsonObject());
				} catch (RuntimeException e) {
					throw new IllegalStateException("edit " + i + " of the Graphics page failed: " + edits.get(i), e);
				}
				SimulationQuestions.flushQueue();
			}
		}
		question.add("answered", graphicsState(page));
		if (!"ok".equals(Questions.string(answer, "button"))) {
			throw new IllegalArgumentException("the Preferences dialog is closed with ok (bug 123: OpenRocket's Cancel"
					+ " leaves the open 3D views with the discarded live settings)");
		}
		Questions.click(dialog, trans.get("dlg.but.ok"));
	}

	/** The check boxes of the Graphics page's 3D group by the page's local variables, with their texts' keys. */
	private static final Map<String, String> GRAPHICS_BOXES = graphicsBoxes();

	private static Map<String, String> graphicsBoxes() {
		Map<String, String> boxes = new java.util.LinkedHashMap<>();
		boxes.put("enableGL", trans.get("pref.dlg.opengl.but.enableGL"));
		boxes.put("enableMSAA", trans.get("pref.dlg.opengl.but.enableMSAA"));
		boxes.put("enableFXAA", trans.get("pref.dlg.opengl.but.enableAA") + " (FXAA)");
		boxes.put("enableShadows", trans.get("pref.dlg.opengl.but.enableShadows"));
		boxes.put("enableAmbientOcclusion", trans.get("pref.dlg.opengl.but.enableAO"));
		boxes.put("reduceEffectsDuringInteraction", trans.get("pref.dlg.opengl.but.reduceEffectsDuringInteraction"));
		boxes.put("enableRoughness", trans.get("pref.dlg.opengl.but.enableRoughness"));
		return boxes;
	}

	/** The check box of the Graphics page whose local variable is @p field (found by its text). */
	private static JCheckBox graphicsBox(GraphicsPreferencesPanel page, String field) {
		String text = GRAPHICS_BOXES.get(field);
		JCheckBox found = null;
		for (Component c : AppearanceSteps.components(page)) {
			if (c instanceof JCheckBox box && text.equals(box.getText())) {
				if (found != null) {
					throw new IllegalStateException("the Graphics page has two check boxes " + text);
				}
				found = box;
			}
		}
		if (found == null) {
			throw new IllegalStateException("the Graphics page has no check box " + text);
		}
		return found;
	}

	/** The Graphics page's level of detail (the combo box of GraphicsQualitySettings.RenderQuality). */
	private static JComboBox<?> graphicsQuality(GraphicsPreferencesPanel page) {
		for (Component c : AppearanceSteps.components(page)) {
			if (c instanceof JComboBox<?> combo && combo.getItemCount() > 0
					&& combo.getItemAt(0) instanceof GraphicsQualitySettings.RenderQuality) {
				return combo;
			}
		}
		throw new IllegalStateException("the Graphics page has no level of detail");
	}

	/** The Graphics page's 3D drag sensitivity (its only spinner). */
	private static JSpinner graphicsSensitivity(GraphicsPreferencesPanel page) {
		JSpinner found = null;
		for (Component c : AppearanceSteps.components(page)) {
			if (c instanceof JSpinner spinner) {
				if (found != null) {
					throw new IllegalStateException("the Graphics page has two spinners");
				}
				found = spinner;
			}
		}
		if (found == null) {
			throw new IllegalStateException("the Graphics page has no drag sensitivity spinner");
		}
		return found;
	}

	private void graphicsEdit(GraphicsPreferencesPanel page, JsonObject edit) throws Exception {
		String field = Questions.string(edit, "field");
		if (GRAPHICS_BOXES.containsKey(field)) {
			Questions.members(edit, Set.of("field", "checked"), Set.of("field", "checked"));
			DesignQuestions.check(graphicsBox(page, field), edit.get("checked").getAsBoolean(), field);
		} else if ("renderQualityCombo".equals(field)) {
			Questions.members(edit, Set.of("field", "item"), Set.of("field", "item"));
			JComboBox<?> combo = graphicsQuality(page);
			if (!combo.isEnabled() || !combo.isShowing()) {
				throw new IllegalStateException("the level of detail is disabled or not shown");
			}
			GraphicsQualitySettings.RenderQuality item = GraphicsQualitySettings.RenderQuality.valueOf(
					Questions.string(edit, "item"));
			if (item == combo.getSelectedItem()) {
				throw new IllegalStateException("the level of detail shows " + item + " already");
			}
			combo.setSelectedItem(item);
		} else if ("dragSensitivitySpinner".equals(field)) {
			Questions.members(edit, Set.of("field", "text"), Set.of("field", "text"));
			JSpinner spinner = graphicsSensitivity(page);
			if (!spinner.isEnabled() || !spinner.isShowing()) {
				throw new IllegalStateException("the drag sensitivity is disabled or not shown");
			}
			JFormattedTextField text = ((JSpinner.DefaultEditor) spinner.getEditor()).getTextField();
			Object typed;
			try {
				typed = text.getFormatter().stringToValue(Questions.string(edit, "text"));
			} catch (java.text.ParseException e) {
				throw new IllegalArgumentException("the drag sensitivity takes 0.05 to 5, not " + edit.get("text")
						+ " (a stored value above 5 stops OpenRocket's Preferences from opening: bug 124)", e);
			}
			if (((Number) typed).doubleValue() == ((Number) spinner.getValue()).doubleValue()) {
				throw new IllegalStateException("the drag sensitivity shows " + edit.get("text") + " already");
			}
			text.setText(Questions.string(edit, "text"));
			text.commitEdit();
		} else {
			throw new IllegalArgumentException("the Graphics page has no edit " + field);
		}
	}

	/**
	 * The Graphics page's 3D group as it shows: each check box's state and whether it is enabled (by the page's local
	 * variables), the level of detail's item (a RenderQuality constant) and the drag sensitivity's value (Java's
	 * Double.toString), each with its enabled state.
	 */
	private static JsonObject graphicsState(GraphicsPreferencesPanel page) {
		JsonObject state = new JsonObject();
		for (String field : GRAPHICS_BOXES.keySet()) {
			JCheckBox box = graphicsBox(page, field);
			JsonObject value = new JsonObject();
			value.addProperty("checked", box.isSelected());
			value.addProperty("enabled", box.isEnabled());
			state.add(field, value);
		}
		JComboBox<?> quality = graphicsQuality(page);
		JsonObject item = new JsonObject();
		item.addProperty("item", ((Enum<?>) quality.getSelectedItem()).name());
		item.addProperty("enabled", quality.isEnabled());
		state.add("renderQualityCombo", item);
		JSpinner sensitivity = graphicsSensitivity(page);
		JsonObject value = new JsonObject();
		value.addProperty("value", Double.toString(((Number) sensitivity.getValue()).doubleValue()));
		value.addProperty("enabled", sensitivity.isEnabled());
		state.add("dragSensitivitySpinner", value);
		return state;
	}

	// ------------------------------------------------------------------ View settings

	/**
	 * The design view's View settings (RocketPanel.showDisplaySettingsDialog() through the footer's button): the
	 * display settings dialog answered with @p answer: {"edits": [...], "button": "ok" | "cancel"}; an edit is
	 * {"field": "color2DButton" | "textColor2DButton", "color": the colour chooser's answer}, {"field":
	 * "reset2DBgButton" | "reset2DTextButton", "click": true} or {"field": "saveAsDefault", "confirm": the question's
	 * answer (yes or no), "message": the confirmation's answer (ok; with yes only)}. Refused: a reset while the
	 * application has a default of that colour (bug 91), the theme's own colour chosen while it has one (bug 92), Save as
	 * Default with the settings at their defaults (its "already" message weighs the 3D settings, Milestone 6's).
	 * <p>
	 * Version 5 (Milestone 6) adds the 3D rows, the "3D Rendering" box and the Advanced tab (displayEdit3D), and
	 * QtRocket's fix of OpenRocket bug 122 after a Cancel: OpenRocket's Cancel writes the design's 3D settings back
	 * through Figure3DPreferences.saveToDocument(), which removes every one equal to this computer's default
	 * (DisplaySettingsDialog.cancelAndDispose, restoreDocument3DPreferences); QtRocket's Cancel leaves them as the design
	 * held them. The tool puts back the design's 3D document preferences as they were when the dialog opened, and the
	 * record lists the fix ({"bug": 122}) where they differed.
	 */
	void viewSettings(JsonObject answer) {
		JButton button = null;
		for (Component c : AppearanceSteps.components(rocketPanel)) {
			if (c instanceof JButton b && trans.get("RocketPanel.btn.configureDisplay").equals(b.getText())) {
				button = b;
			}
		}
		if (button == null) {
			throw new IllegalStateException("the design view has no View settings button");
		}
		JButton viewSettings = button;
		Map<String, Object> stored3D = version >= 5 ? stored3DPreferences() : null;
		questions.operation(() -> viewSettings.doClick(0), List.of(new DesignQuestions.Pending(
				"the answer to the display settings", d -> displaySettings(d, answer))));
		if (stored3D != null && "cancel".equals(Questions.string(answer, "button"))) {
			fixViewSettingsCancel(stored3D);
		}
	}

	/** The design's 3D document preferences (DesignView3D.DOCUMENT_KEYS) as stored: their values by key. */
	private Map<String, Object> stored3DPreferences() {
		Map<String, Object> stored = new TreeMap<>();
		Map<String, DocumentPreferences.DocumentPreference> map = document.getDocumentPreferences().getPreferencesMap();
		for (String key : DesignView3D.DOCUMENT_KEYS) {
			if (map.containsKey(key)) {
				stored.put(key, map.get(key).getValue());
			}
		}
		return stored;
	}

	/**
	 * QtRocket's fix of OpenRocket bug 122 after View settings' Cancel (see viewSettings): the design's 3D document
	 * preferences put back as @p stored holds them, the record's fix listed where OpenRocket's Cancel changed them. The
	 * values go back into the preferences' map as they were (DocumentPreferences.putBoolean, putInt and putString
	 * store them so; a key the design did not hold is removed), and the design's saved state is the one OpenRocket's
	 * Cancel left (saved again when it was saved before the dialog opened).
	 */
	private void fixViewSettingsCancel(Map<String, Object> stored) {
		Map<String, Object> after = stored3DPreferences();
		if (after.equals(stored)) {
			return;
		}
		boolean saved = document.isSaved();
		DocumentPreferences preferences = document.getDocumentPreferences();
		List<String> changed = new ArrayList<>();
		for (String key : DesignView3D.DOCUMENT_KEYS) {
			Object value = stored.get(key);
			if (java.util.Objects.equals(value, after.get(key))) {
				continue;
			}
			changed.add(key);
			if (value == null) {
				preferences.removePreference(key);
			} else if (value instanceof Boolean b) {
				preferences.putBoolean(key, b);
			} else if (value instanceof Integer i) {
				preferences.putInt(key, i);
			} else if (value instanceof Double d) {
				preferences.putDouble(key, d);
			} else {
				preferences.putString(key, (String) value);
			}
		}
		document.setSaved(saved);
		questions.addToolFix(122, "View settings' Cancel left the design's 3D settings as the design held them: "
				+ changed + " (OpenRocket's Cancel removes those equal to this computer's defaults)");
	}

	private void displaySettings(JDialog d, JsonObject answer) {
		if (!(d instanceof DisplaySettingsDialog dialog)) {
			throw new IllegalStateException("not the display settings dialog: " + d.getTitle());
		}
		Questions.members(answer, Set.of("button"), Set.of("edits", "button"));
		JsonObject question = DesignQuestions.question("displaySettings", dialog.getTitle(), displayState(dialog));
		questions.asked().add(question);
		if (answer.has("edits")) {
			JsonArray edits = answer.getAsJsonArray("edits");
			for (int i = 0; i < edits.size(); i++) {
				try {
					JsonObject edit = edits.get(i).getAsJsonObject();
					if (version >= 5 && DISPLAY_3D_FIELDS.contains(Questions.string(edit, "field"))) {
						displayEdit3D(dialog, edit);
					} else {
						displayEdit(dialog, edit);
					}
				} catch (RuntimeException e) {
					throw new IllegalStateException("edit " + i + " of the display settings failed: " + edits.get(i), e);
				}
				SimulationQuestions.flushQueue();
			}
		}
		question.add("answered", displayState(dialog));
		switch (Questions.string(answer, "button")) {
			case "ok" -> Questions.click(dialog, trans.get("button.ok"));
			case "cancel" -> Questions.click(dialog, trans.get("button.cancel"));
			default -> throw new IllegalArgumentException("the display settings' buttons are ok and cancel");
		}
	}

	private void displayEdit(DisplaySettingsDialog dialog, JsonObject edit) {
		String field = Questions.string(edit, "field");
		SwingPreferences prefs = (SwingPreferences) Application.getPreferences();
		switch (field == null ? "" : field) {
			case "color2DButton", "textColor2DButton" -> {
				Questions.members(edit, Set.of("field", "color"), Set.of("field", "color"));
				JsonObject chooser = edit.getAsJsonObject("color");
				boolean background = field.equals("color2DButton");
				Color theme = UITheme.getColor(background ? UITheme.Keys.BACKGROUND : UITheme.Keys.TEXT);
				Color appDefault = background ? prefs.getDefault2DBackgroundColor() : prefs.getDefault2DTextColor();
				if (chooser.has("rgb") && appDefault != null && DesignQuestions.rgb(chooser).equals(theme)) {
					throw new IllegalStateException("bug 92: OpenRocket stores nothing for the theme's own colour while the"
							+ " application has a default");
				}
				ColorChooserButton button = (ColorChooserButton) Reflection.get(DisplaySettingsDialog.class, dialog, field);
				questions.clickWith(button, List.of(questions.colorChooser(chooser)));
			}
			case "reset2DBgButton", "reset2DTextButton" -> {
				Questions.members(edit, Set.of("field", "click"), Set.of("field", "click"));
				boolean background = field.equals("reset2DBgButton");
				Color appDefault = background ? prefs.getDefault2DBackgroundColor() : prefs.getDefault2DTextColor();
				if (appDefault != null) {
					throw new IllegalStateException("bug 91: OpenRocket's reset shows the theme's colour until OK while the"
							+ " application has a default");
				}
				questions.clickWith((JButton) Reflection.get(DisplaySettingsDialog.class, dialog, field), List.of());
			}
			case "saveAsDefault" -> {
				Questions.members(edit, Set.of("field", "confirm"), Set.of("field", "confirm", "message"));
				if ((Boolean) Reflection.invoke(dialog, "areSettingsAtDefault")) {
					throw new IllegalStateException("Save as Default with the settings at their defaults: OpenRocket's"
							+ " message weighs the 3D settings (Milestone 6)");
				}
				JsonObject confirm = edit.getAsJsonObject("confirm");
				boolean yes = "yes".equals(Questions.string(confirm, "button"));
				if (yes != edit.has("message")) {
					throw new IllegalArgumentException("Save as Default's message is answered exactly after yes");
				}
				List<DesignQuestions.Pending> answers = new ArrayList<>();
				answers.add(questions.confirm("the answer to Save as Default", confirm,
						DesignQuestions.optionButtons("yes", "no")));
				if (yes) {
					answers.add(questions.confirm("the answer to Save as Default's message",
							edit.getAsJsonObject("message"), DesignQuestions.optionButtons("ok")));
				}
				JButton save = null;
				for (JButton b : Questions.of(dialog, JButton.class)) {
					if (trans.get("RocketPanel.btn.saveAsDefault").equals(b.getText())) {
						save = b;
					}
				}
				if (save == null) {
					throw new IllegalStateException("the display settings have no Save as Default");
				}
				questions.clickWith(save, answers);
			}
			default -> throw new IllegalArgumentException("the display settings have no edit " + field);
		}
	}

	/**
	 * The display settings dialog's 2D rows: the colours its buttons show and whether their resets are enabled; in
	 * version 5 also the 3D rows ("background3D", "text3D", "resetBackground3D", "resetText3D"), the "3D Rendering" box
	 * ("rendering": its controls' "enabled" state, live once the design view's 3D view exists, and "quality", "shadows",
	 * "ambientOcclusion", "roughness") and the Advanced tab ("advanced": "enabled", "originAxes", "lightVisualizers",
	 * "cameraPointOfInterest", "rotateRocketOnDrag", "scaleCarets"); each "enabled" is its group's, whose controls must
	 * agree (groupEnabled()).
	 */
	private JsonObject displayState(DisplaySettingsDialog dialog) {
		JsonObject state = new JsonObject();
		state.add("background", DesignQuestions.rgba(((ColorChooserButton) Reflection.get(DisplaySettingsDialog.class,
				dialog, "color2DButton")).getSelectedColor()));
		state.add("text", DesignQuestions.rgba(((ColorChooserButton) Reflection.get(DisplaySettingsDialog.class,
				dialog, "textColor2DButton")).getSelectedColor()));
		state.addProperty("resetBackground", ((JButton) Reflection.get(DisplaySettingsDialog.class, dialog,
				"reset2DBgButton")).isEnabled());
		state.addProperty("resetText", ((JButton) Reflection.get(DisplaySettingsDialog.class, dialog,
				"reset2DTextButton")).isEnabled());
		if (version < 5) {
			return state;
		}
		state.add("background3D", DesignQuestions.rgba(((ColorChooserButton) Reflection.get(
				DisplaySettingsDialog.class, dialog, "color3DButton")).getSelectedColor()));
		state.add("text3D", DesignQuestions.rgba(((ColorChooserButton) Reflection.get(DisplaySettingsDialog.class,
				dialog, "textColor3DButton")).getSelectedColor()));
		state.addProperty("resetBackground3D", ((JButton) Reflection.get(DisplaySettingsDialog.class, dialog,
				"reset3DBgButton")).isEnabled());
		state.addProperty("resetText3D", ((JButton) Reflection.get(DisplaySettingsDialog.class, dialog,
				"reset3DTextButton")).isEnabled());
		JComboBox<?> quality = (JComboBox<?>) Reflection.get(DisplaySettingsDialog.class, dialog, "renderQualityCombo");
		JsonObject rendering = new JsonObject();
		rendering.addProperty("enabled", groupEnabled(dialog, "3D Rendering box", quality.isEnabled(),
				"renderShadowsCheckBox", "ambientOcclusionCheckBox", "roughnessCheckBox"));
		rendering.addProperty("quality", String.valueOf(((Enum<?>) quality.getSelectedItem()).name()));
		rendering.addProperty("shadows", displayBox(dialog, "renderShadowsCheckBox").isSelected());
		rendering.addProperty("ambientOcclusion", displayBox(dialog, "ambientOcclusionCheckBox").isSelected());
		rendering.addProperty("roughness", displayBox(dialog, "roughnessCheckBox").isSelected());
		state.add("rendering", rendering);
		JsonObject advanced = new JsonObject();
		advanced.addProperty("enabled", groupEnabled(dialog, "Advanced tab",
				displayBox(dialog, "originAxesCheckBox").isEnabled(), "lightVisualizersCheckBox",
				"cameraPointOfInterestCheckBox", "rotateRocketOnDragCheckBox", "scaleCaretsCheckBox"));
		advanced.addProperty("originAxes", displayBox(dialog, "originAxesCheckBox").isSelected());
		advanced.addProperty("lightVisualizers", displayBox(dialog, "lightVisualizersCheckBox").isSelected());
		advanced.addProperty("cameraPointOfInterest", displayBox(dialog, "cameraPointOfInterestCheckBox").isSelected());
		advanced.addProperty("rotateRocketOnDrag", displayBox(dialog, "rotateRocketOnDragCheckBox").isSelected());
		advanced.addProperty("scaleCarets", displayBox(dialog, "scaleCaretsCheckBox").isSelected());
		state.add("advanced", advanced);
		return state;
	}

	private static JCheckBox displayBox(DisplaySettingsDialog dialog, String field) {
		return (JCheckBox) Reflection.get(DisplaySettingsDialog.class, dialog, field);
	}

	/**
	 * The enabled state of a group of View settings' 3D controls, which the record holds once per group (rendering's and
	 * advanced's "enabled"): @p enabled is the first control's (the level of detail's combo box, the origin axes' box),
	 * and every check box of @p boxes must have the same, as OpenRocket enables each group together
	 * (DisplaySettingsDialog.setRenderingControlsEnabled(), setAdvancedControlsEnabled()); else the run fails.
	 */
	private static boolean groupEnabled(DisplaySettingsDialog dialog, String group, boolean enabled, String... boxes) {
		for (String box : boxes) {
			if (displayBox(dialog, box).isEnabled() != enabled) {
				throw new IllegalStateException("View settings' " + group + " has " + box
						+ (enabled ? " disabled" : " enabled") + " where its first control is "
						+ (enabled ? "enabled" : "disabled"));
			}
		}
		return enabled;
	}

	/** The edits of View settings that version 5 adds (displayEdit3D), by the dialog's field names. */
	private static final Set<String> DISPLAY_3D_FIELDS = Set.of("color3DButton", "textColor3DButton",
			"reset3DBgButton", "reset3DTextButton", "renderQualityCombo", "renderShadowsCheckBox",
			"ambientOcclusionCheckBox", "roughnessCheckBox", "originAxesCheckBox", "lightVisualizersCheckBox",
			"cameraPointOfInterestCheckBox", "rotateRocketOnDragCheckBox", "scaleCaretsCheckBox");

	/**
	 * An edit of View settings' 3D controls (version 5), each control brought into view first (its tab selected, as a
	 * user clicks it: General or Advanced): {"field": "color3DButton" | "textColor3DButton", "color": the colour
	 * chooser's answer} (the 3D background and text colours), {"field": "reset3DBgButton" | "reset3DTextButton",
	 * "click": true} (their resets to the factory default), {"field": "renderQualityCombo", "item": "LOW" | "MEDIUM" |
	 * "HIGH"} (the level of detail, a RenderQuality constant chosen in its popup) or {"field": &lt;a check box of the
	 * "3D Rendering" box or the Advanced tab&gt;, "checked": ...}. A control must be shown and enabled (the "3D
	 * Rendering" box and the Advanced tab are live once the design view's 3D view exists) and the edit must change it.
	 * Refused as for the 2D rows: a reset while the application has a default of that colour (bug 91), the theme's own
	 * colour chosen while it has one (bug 92).
	 */
	private void displayEdit3D(DisplaySettingsDialog dialog, JsonObject edit) {
		String field = Questions.string(edit, "field");
		SwingPreferences prefs = (SwingPreferences) Application.getPreferences();
		Component control = (Component) Reflection.get(DisplaySettingsDialog.class, dialog, field);
		bringIntoView(dialog, control);
		switch (field) {
			case "color3DButton", "textColor3DButton" -> {
				Questions.members(edit, Set.of("field", "color"), Set.of("field", "color"));
				JsonObject chooser = edit.getAsJsonObject("color");
				boolean background = field.equals("color3DButton");
				Color theme = UITheme.getColor(background ? UITheme.Keys.BACKGROUND : UITheme.Keys.TEXT);
				Color appDefault = background ? prefs.getDefault3DBackgroundColor() : prefs.getDefault3DTextColor();
				if (chooser.has("rgb") && appDefault != null && DesignQuestions.rgb(chooser).equals(theme)) {
					throw new IllegalStateException("bug 92: OpenRocket stores nothing for the theme's own colour while the"
							+ " application has a default");
				}
				questions.clickWith((ColorChooserButton) control, List.of(questions.colorChooser(chooser)));
			}
			case "reset3DBgButton", "reset3DTextButton" -> {
				Questions.members(edit, Set.of("field", "click"), Set.of("field", "click"));
				boolean background = field.equals("reset3DBgButton");
				Color appDefault = background ? prefs.getDefault3DBackgroundColor() : prefs.getDefault3DTextColor();
				if (appDefault != null) {
					throw new IllegalStateException("bug 91: OpenRocket's reset shows the theme's colour until OK while the"
							+ " application has a default");
				}
				questions.clickWith((JButton) control, List.of());
			}
			case "renderQualityCombo" -> {
				Questions.members(edit, Set.of("field", "item"), Set.of("field", "item"));
				JComboBox<?> combo = (JComboBox<?>) control;
				if (!combo.isEnabled() || !combo.isShowing()) {
					throw new IllegalStateException("the level of detail is disabled or not shown");
				}
				Object item = null;
				for (int i = 0; i < combo.getItemCount(); i++) {
					if (((Enum<?>) combo.getItemAt(i)).name().equals(Questions.string(edit, "item"))) {
						item = combo.getItemAt(i);
					}
				}
				if (item == null) {
					throw new IllegalArgumentException("the level of detail has no item " + edit.get("item"));
				}
				if (item == combo.getSelectedItem()) {
					throw new IllegalStateException("the level of detail shows " + edit.get("item") + " already");
				}
				combo.setSelectedItem(item);
			}
			default -> {
				Questions.members(edit, Set.of("field", "checked"), Set.of("field", "checked"));
				DesignQuestions.check((JCheckBox) control, edit.get("checked").getAsBoolean(), field);
			}
		}
	}

	/** The tab of @p dialog that holds @p control selected, as a user clicks it (when another one shows). */
	private static void bringIntoView(DisplaySettingsDialog dialog, Component control) {
		for (JTabbedPane tabs : Questions.of(dialog, JTabbedPane.class)) {
			for (int i = 0; i < tabs.getTabCount(); i++) {
				if (AppearanceSteps.components(tabs.getComponentAt(i)).contains(control)) {
					if (tabs.getSelectedIndex() != i) {
						tabs.setSelectedIndex(i);
					}
					return;
				}
			}
		}
		throw new IllegalStateException("no tab of the display settings holds the control");
	}

	// ------------------------------------------------------------------ File > Save decal images...

	/**
	 * QtRocket's state of File &gt; Save decal images...: enabled while the document lists a decal image (OpenRocket bug
	 * 64 fixed; OpenRocket keeps the state the window was made with).
	 */
	boolean exportDecalsEnabled() {
		return !document.getDecalList().isEmpty();
	}

	/** OpenRocket's own state of File &gt; Save decal images... (BasicFrame.java:626, the window's creation). */
	boolean exportDecalsEnabledInOpenRocket() {
		return exportDecalsAtCreation;
	}

	/**
	 * File &gt; Save decal images... (BasicFrame.exportDecalAction(): ExportDecalAction.export(window, document)),
	 * enabled by QtRocket's rule (bug 64), its dialogs answered with @p answer: {"decals": [the names ticked in the
	 * selection dialog] (optional: it opens with every image ticked), "button": "ok" | "cancel", "chooser": the save
	 * chooser's answer (after ok), "overwrite": [the overwrite questions' answers, in order]: for one image FileHelper's
	 * question ({"button": "yes" | "no"}), for several OverwritePrompter's ({"button": "overwrite" | "overwriteAll" |
	 * "cancel"})}. Refused: several images of one base name (bug 66: OpenRocket writes them to one file).
	 */
	void exportDecals(JsonObject answer) {
		if (!exportDecalsEnabled()) {
			throw new IllegalStateException("File > Save decal images... is disabled: the document lists no decal image");
		}
		Questions.members(answer, Set.of("button"), Set.of("decals", "button", "chooser", "overwrite"));
		boolean ok = "ok".equals(Questions.string(answer, "button"));
		if (ok != answer.has("chooser")) {
			throw new IllegalArgumentException("the save chooser is answered exactly after ok");
		}
		List<String> exported = new ArrayList<>();
		if (answer.has("decals")) {
			answer.getAsJsonArray("decals").forEach(e -> exported.add(e.getAsString()));
		} else {
			document.getDecalList().forEach(d -> exported.add(d.getName()));
		}
		List<String> baseNames = new ArrayList<>();
		for (String name : exported) {
			String base = new java.io.File(name).getName();
			if (exported.size() > 1 && baseNames.contains(base)) {
				throw new IllegalStateException("bug 66: OpenRocket writes the images of the base name " + base
						+ " to one file");
			}
			baseNames.add(base);
		}
		List<DesignQuestions.Pending> answers = new ArrayList<>();
		answers.add(new DesignQuestions.Pending("the answer to the decal selection", d -> exportSelection(d, answer)));
		if (ok) {
			answers.add(questions.saveChooser(answer.getAsJsonObject("chooser")));
			if (answer.has("overwrite")) {
				Map<String, String> buttons = exported.size() == 1 ? DesignQuestions.optionButtons("yes", "no")
						: Map.of("overwrite", trans.get("FileChooser.overwrite"), "overwriteAll",
								trans.get("FileChooser.overwriteAll"), "cancel", trans.get("dlg.but.cancel"));
				for (var overwrite : answer.getAsJsonArray("overwrite")) {
					answers.add(questions.confirm("the answer to the overwrite question", overwrite.getAsJsonObject(),
							buttons));
				}
			}
		} else if (answer.has("overwrite")) {
			throw new IllegalArgumentException("a cancelled selection asks no overwrite question");
		}
		questions.operation(() -> ExportDecalAction.export(window, document), answers);
	}

	@SuppressWarnings("unchecked")
	private void exportSelection(JDialog d, JsonObject answer) {
		if (!(d instanceof ExportDecalSelectionDialog dialog)) {
			throw new IllegalStateException("not the decal selection dialog: " + d.getTitle());
		}
		javax.swing.DefaultListModel<info.openrocket.core.appearance.DecalImage> list =
				(javax.swing.DefaultListModel<info.openrocket.core.appearance.DecalImage>) Reflection.get(
						ExportDecalSelectionDialog.class, dialog, "decalListModel");
		Set<info.openrocket.core.appearance.DecalImage> selected =
				(Set<info.openrocket.core.appearance.DecalImage>) Reflection.get(ExportDecalSelectionDialog.class,
						dialog, "selectedDecals");
		JsonObject question = new JsonObject();
		question.addProperty("question", "exportDecals");
		question.addProperty("title", dialog.getTitle());
		JsonArray names = new JsonArray();
		for (int i = 0; i < list.size(); i++) {
			names.add(list.get(i).getName());
		}
		question.add("decals", names);
		question.add("selected", selectedNames(list, selected));
		questions.asked().add(question);
		if (answer.has("decals")) {
			List<String> wanted = new ArrayList<>();
			answer.getAsJsonArray("decals").forEach(e -> wanted.add(e.getAsString()));
			for (String name : wanted) {
				boolean listed = false;
				for (int i = 0; i < list.size(); i++) {
					listed |= list.get(i).getName().equals(name);
				}
				if (!listed) {
					throw new IllegalArgumentException("the selection dialog lists no decal " + name);
				}
			}
			boolean changed = false;
			for (int i = 0; i < list.size(); i++) {
				boolean want = wanted.contains(list.get(i).getName());
				if (selected.contains(list.get(i)) != want) {
					// A click on the row's check box (its first 24 pixels): ExportDecalSelectionDialog.toggleSelection.
					Reflection.invoke(dialog, "toggleSelection", new Class<?>[] { int.class }, i);
					changed = true;
				}
			}
			if (!changed) {
				throw new IllegalStateException("the selection dialog ticks those decals already: \"decals\" checks"
						+ " nothing");
			}
		}
		JsonObject answered = new JsonObject();
		answered.add("selected", selectedNames(list, selected));
		question.add("answered", answered);
		switch (Questions.string(answer, "button")) {
			case "ok" -> DesignQuestions.button(dialog, trans.get("dlg.but.ok")).doClick(0);
			case "cancel" -> DesignQuestions.button(dialog, trans.get("dlg.but.cancel")).doClick(0);
			default -> throw new IllegalArgumentException("the selection dialog's buttons are ok and cancel");
		}
	}

	private static JsonArray selectedNames(javax.swing.DefaultListModel<info.openrocket.core.appearance.DecalImage> list,
			Set<info.openrocket.core.appearance.DecalImage> selected) {
		JsonArray names = new JsonArray();
		for (int i = 0; i < list.size(); i++) {
			if (selected.contains(list.get(i))) {
				names.add(list.get(i).getName());
			}
		}
		return names;
	}

	// ------------------------------------------------------------------ the record

	/**
	 * The record's members of version 4 (README.md, "state.json", version 4): "materials" (the document's materials
	 * and the application's user-defined ones, as storable strings), "defaultStyles" (the stored componentColors and
	 * componentStyle preferences), "display" (the document's 2D display preferences and the application's 2D
	 * defaults), "exportDecals" (QtRocket's state of the menu item and the files below the export directory).
	 */
	void record(JsonObject object) throws Exception {
		object.add("materials", materialsState());
		object.add("defaultStyles", defaultStyles());
		object.add("display", display());
		JsonObject export = new JsonObject();
		export.addProperty("enabled", exportDecalsEnabled());
		export.add("files", exportedFiles());
		object.add("exportDecals", export);
	}

	/** The document's materials and the application's user-defined materials, as Material.toStorableString(). */
	JsonObject materialsState() {
		JsonObject state = new JsonObject();
		JsonArray documentMaterials = new JsonArray();
		for (Material m : document.getDocumentPreferences().getAllMaterials()) {
			documentMaterials.add(m.toStorableString());
		}
		state.add("document", documentMaterials);
		JsonArray user = new JsonArray();
		for (Database<Material> database : List.of(Databases.BULK_MATERIAL, Databases.SURFACE_MATERIAL,
				Databases.LINE_MATERIAL)) {
			for (Material m : database) {
				if (m.isUserDefined()) {
					user.add(m.toStorableString());
				}
			}
		}
		state.add("user", user);
		return state;
	}

	/** The stored default styles: the preference nodes componentColors and componentStyle, by class name. */
	private static JsonObject defaultStyles() throws BackingStoreException {
		Preferences root = ((SwingPreferences) Application.getPreferences()).getPreferences();
		JsonObject styles = new JsonObject();
		for (String node : List.of("componentColors", "componentStyle")) {
			JsonObject values = new JsonObject();
			if (root.nodeExists(node)) {
				Preferences prefs = root.node(node);
				Map<String, String> sorted = new TreeMap<>();
				for (String key : prefs.keys()) {
					sorted.put(key, prefs.get(key, null));
				}
				sorted.forEach(values::addProperty);
			}
			styles.add(node, values);
		}
		return styles;
	}

	/**
	 * The 2D display settings: the document's preferences (DocumentPreferences.PREF_2D_BACKGROUND_COLOR and
	 * PREF_2D_TEXT_COLOR) and the application's defaults (SwingPreferences.DEFAULT_2D_BACKGROUND_COLOR and
	 * DEFAULT_2D_TEXT_COLOR), as stored (null when absent). The 3D ones, which Save as Default stores too, are version
	 * 5's (DesignView3D.record: "designView").
	 */
	private JsonObject display() {
		DocumentPreferences docPrefs = document.getDocumentPreferences();
		Preferences root = ((SwingPreferences) Application.getPreferences()).getPreferences();
		JsonObject state = new JsonObject();
		JsonObject doc = new JsonObject();
		doc.add("background", jsonString(docPrefs.getString(DocumentPreferences.PREF_2D_BACKGROUND_COLOR, null)));
		doc.add("text", jsonString(docPrefs.getString(DocumentPreferences.PREF_2D_TEXT_COLOR, null)));
		state.add("document", doc);
		JsonObject app = new JsonObject();
		app.add("background", jsonString(root.get(SwingPreferences.DEFAULT_2D_BACKGROUND_COLOR, null)));
		app.add("text", jsonString(root.get(SwingPreferences.DEFAULT_2D_TEXT_COLOR, null)));
		state.add("application", app);
		return state;
	}

	private static com.google.gson.JsonElement jsonString(String value) {
		return value == null ? JsonNull.INSTANCE : new JsonPrimitive(value);
	}

	/** The files below the export directory: {"file": relative path, "size", "sha256"}, sorted by path. */
	private JsonArray exportedFiles() throws Exception {
		JsonArray files = new JsonArray();
		Path directory = questions.exportDirectory();
		if (!Files.isDirectory(directory)) {
			return files;
		}
		List<Path> paths;
		try (Stream<Path> walk = Files.walk(directory)) {
			paths = walk.filter(Files::isRegularFile).sorted().toList();
		}
		List<JsonObject> sorted = new ArrayList<>();
		for (Path p : paths) {
			JsonObject file = new JsonObject();
			file.addProperty("file", questions.exportName(p.toFile()));
			byte[] bytes = Files.readAllBytes(p);
			file.addProperty("size", bytes.length);
			file.addProperty("sha256", sha256(bytes));
			sorted.add(file);
		}
		sorted.sort((a, b) -> a.get("file").getAsString().compareTo(b.get("file").getAsString()));
		sorted.forEach(files::add);
		return files;
	}

	private static String sha256(byte[] bytes) throws Exception {
		StringBuilder hex = new StringBuilder();
		for (byte b : MessageDigest.getInstance("SHA-256").digest(bytes)) {
			hex.append(String.format("%02x", b));
		}
		return hex.toString();
	}

	/** The digest of the tree lines (the record's treeSha256). */
	private String treeDigest() {
		try {
			return sha256(String.join("\n", RocketState.dump(document, java.util.Collections.emptySet())).getBytes(
					java.nio.charset.StandardCharsets.UTF_8));
		} catch (Exception e) {
			throw new IllegalStateException(e);
		}
	}
}
