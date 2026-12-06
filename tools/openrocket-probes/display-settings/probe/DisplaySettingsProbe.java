package probe;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;
import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preferences.DocumentPreferences;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.components.ColorChooserButton;
import info.openrocket.swing.gui.dialogs.DisplaySettingsDialog;
import info.openrocket.swing.gui.main.BasicFrame;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;
import info.openrocket.swing.gui.util.SwingPreferences;

import java.awt.Color;
import java.awt.Component;
import java.awt.Container;
import java.awt.Dialog;
import java.awt.Window;
import java.awt.event.WindowEvent;
import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Collections;
import java.util.IdentityHashMap;
import java.util.List;
import java.util.Set;
import javax.swing.AbstractButton;
import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JComponent;
import javax.swing.JDialog;
import javax.swing.JFileChooser;
import javax.swing.JLabel;
import javax.swing.JOptionPane;
import javax.swing.JTabbedPane;
import javax.swing.SwingUtilities;
import javax.swing.Timer;
import javax.swing.border.TitledBorder;
import javax.swing.filechooser.FileFilter;

/**
 * OpenRocket's design view display settings (swing gui/dialogs/DisplaySettingsDialog.java, "View settings" in the design
 * view's footer) and the capture's save chooser (RocketPanel.saveDesignViewToFile(), RocketPanel.java:2080-2123), for
 * what run 2's F5 (the dialog, OpenRocket bugs 91-93) and F4 (the capture) pin by hand (Milestone 5, run 1, part N4,
 * from the M5 view scout's PreviewProbe). Under xvfb (the dialog and the chooser are windows, shown modally and
 * answered by a timer inside their event loops) with FlatLaf Light, SwingPreferences of a fresh store, the bundled
 * motor database, 3D off and the design estimate off, over the example "A simple model rocket" in a real BasicFrame
 * (made, never shown: its title shows the design's saved state). The 3D rows, "3D Rendering" and the Advanced tab are
 * Milestone 6's; the walk lists them (disabled: no window has a live 3D view here). Live3DProbe, which run.sh runs
 * after this probe, prints them with a live 3D view.
 * <p>
 * It prints:
 * <ul>
 * <li>DIALOG: the dialog's title, modality and default button; WALK: its widgets in order (TABS/TAB, BORDER, LABEL,
 * COLOR (a ColorChooserButton: its colour), BUTTON, COMBO, CHECK, each with its tooltip and " disabled")</li>
 * <li>STATE (after each STEP): the four colour buttons and their reset buttons' enabled states, the document's four
 * colour preferences as stored ("R,G,B", or none), the application's four defaults as stored, the 2D figure's
 * background, the document's saved state and the window's title</li>
 * <li>MESSAGE: an option pane Save as Default shows (title, message, buttons) and the button pressed</li>
 * <li>CHOOSER: the capture's save chooser (its title, filters, directory under the probe's home and the file it
 * proposes) for rocket names and views, cancelled</li>
 * </ul>
 * The scenarios: a saved design without an application default (choices, the theme's own colour, a translucent colour,
 * the resets, OK, Cancel, the close button); with an application default for the 2D background (Reset to factory
 * default: OpenRocket bug 91; the theme's own colour: bug 92); Cancel on a saved design (bug 93: the title keeps its
 * "*"); Save as Default (already at the defaults, three times; after a change, No and Yes).
 */
public class DisplaySettingsProbe {

	static SwingPreferences prefs;
	static BasicFrame frame;
	static RocketPanel panel;
	static OpenRocketDocument doc;

	public static void main(String[] args) throws Exception {
		System.setProperty("openrocket.3d.disable", "true");
		bootstrap();
		int status = 0;
		try {
			SwingUtilities.invokeAndWait(() -> {
				try {
					GUIUtil.setUITheme(UITheme.Themes.LIGHT);
					prefs = (SwingPreferences) Application.getPreferences();
					prefs.setComputeFlightInBackground(false);
					run();
				} catch (Exception e) {
					throw new RuntimeException(e);
				}
			});
		} catch (Exception e) {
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

	interface Answer {
		void answer(Window dialog) throws Exception;
	}

	// ------------------------------------------------------------------------------------ helpers

	static Object field(Object o, Class<?> type, String name) throws Exception {
		Field f = type.getDeclaredField(name);
		f.setAccessible(true);
		return f.get(o);
	}

	static Object call(Object o, Class<?> type, String name) throws Exception {
		Method m = type.getDeclaredMethod(name);
		m.setAccessible(true);
		try {
			return m.invoke(o);
		} catch (InvocationTargetException e) {
			throw (Exception) e.getCause();
		}
	}

	static String hex(Color c) {
		return c == null ? "none" : String.format("%08x", c.getRGB());
	}

	static String clean(String s) {
		return s == null ? "" : s.replace("\n", "\\n");
	}

	/** How many whileModal() calls are running: only the innermost one's timer answers. */
	static int depth;

	/**
	 * Runs @p action, which shows modal dialogs one after the other, and answers them in turn with @p answers from a
	 * timer inside the dialogs' event loops (as tools/openrocket-probes' SimulationOptionsProbe); an answer may itself
	 * run whileModal() for the dialogs it opens.
	 */
	static void whileModal(Body action, Answer... answers) throws Exception {
		int[] next = { 0 };
		Exception[] thrown = new Exception[1];
		// The dialogs already showing (an enclosing whileModal()'s) are not this call's.
		Set<Window> seen = Collections.newSetFromMap(new IdentityHashMap<>());
		for (Window w : Window.getWindows()) {
			if (w.isShowing()) {
				seen.add(w);
			}
		}
		Timer timer = new Timer(50, null);
		int level = ++depth;
		timer.addActionListener(e -> {
			if (level != depth) {
				return;
			}
			for (Window w : Window.getWindows()) {
				if (!seen.contains(w) && w.isShowing() && w instanceof Dialog d && d.isModal()) {
					seen.add(w);
					if (next[0] >= answers.length) {
						thrown[0] = new IllegalStateException("an unexpected dialog: " + d.getTitle());
						w.dispose();
						return;
					}
					try {
						answers[next[0]++].answer(w);
					} catch (Exception ex) {
						thrown[0] = ex;
						w.dispose();
					}
					return;
				}
			}
		});
		timer.start();
		try {
			action.run();
		} finally {
			timer.stop();
			--depth;
		}
		if (thrown[0] != null) {
			throw thrown[0];
		}
		if (next[0] != answers.length) {
			throw new IllegalStateException(next[0] + " of " + answers.length + " dialogs shown");
		}
	}

	static <T extends Component> List<T> find(Container c, Class<T> type) {
		List<T> out = new ArrayList<>();
		for (Component child : c.getComponents()) {
			if (type.isInstance(child)) {
				out.add(type.cast(child));
			} else if (child instanceof Container k && !(child instanceof JComboBox)) {
				out.addAll(find(k, type));
			}
		}
		return out;
	}

	static JButton button(Container c, String text) {
		for (JButton b : find(c, JButton.class)) {
			if (text.equals(b.getText())) {
				return b;
			}
		}
		throw new IllegalStateException("no button " + text);
	}

	static String tr(String key) {
		return Application.getTranslator().get(key);
	}

	// ------------------------------------------------------------------------------------ the dialog

	static final String[] COLOR_BUTTONS = { "color2DButton", "textColor2DButton", "color3DButton",
			"textColor3DButton" };
	static final String[] RESET_BUTTONS = { "reset2DBgButton", "reset2DTextButton", "reset3DBgButton",
			"reset3DTextButton" };
	static final String[] DOC_KEYS = { DocumentPreferences.PREF_2D_BACKGROUND_COLOR,
			DocumentPreferences.PREF_2D_TEXT_COLOR, DocumentPreferences.PREF_3D_BACKGROUND_COLOR,
			DocumentPreferences.PREF_3D_TEXT_COLOR };
	static final String[] APP_KEYS = { SwingPreferences.DEFAULT_2D_BACKGROUND_COLOR,
			SwingPreferences.DEFAULT_2D_TEXT_COLOR, SwingPreferences.DEFAULT_3D_BACKGROUND_COLOR,
			SwingPreferences.DEFAULT_3D_TEXT_COLOR };

	static ColorChooserButton colorButton(DisplaySettingsDialog d, int i) throws Exception {
		return (ColorChooserButton) field(d, DisplaySettingsDialog.class, COLOR_BUTTONS[i]);
	}

	static JButton resetButton(DisplaySettingsDialog d, int i) throws Exception {
		return (JButton) field(d, DisplaySettingsDialog.class, RESET_BUTTONS[i]);
	}

	static String stored() {
		StringBuilder sb = new StringBuilder("document");
		for (String key : DOC_KEYS) {
			String value = doc.getDocumentPreferences().getString(key, null);
			sb.append(' ').append(key).append('=').append(value == null ? "none" : value);
		}
		sb.append(" | application");
		for (String key : APP_KEYS) {
			String value = prefs.getPreferences().get(key, null);
			sb.append(' ').append(key).append('=').append(value == null ? "none" : value);
		}
		return sb.toString();
	}

	static String window() {
		return "figure background=" + hex(panel.getFigure().getBackground()) + " saved=" + doc.isSaved() + " title=["
				+ frame.getTitle() + "]";
	}

	static void state(String step, DisplaySettingsDialog d) throws Exception {
		System.out.println("STEP " + step);
		StringBuilder sb = new StringBuilder("STATE");
		if (d != null) {
			sb.append(" buttons");
			for (int i = 0; i < 4; i++) {
				sb.append(' ').append(hex(colorButton(d, i).getSelectedColor()))
						.append(resetButton(d, i).isEnabled() ? "/reset" : "/-");
			}
			sb.append(" |");
		}
		System.out.println(sb + " " + stored() + " | " + window());
	}

	/** The dialog over the window's panel, shown modally; @p steps run inside its event loop, then it closes. */
	static void withDialog(String name, Body... steps) throws Exception {
		System.out.println("DIALOG " + name);
		whileModal(() -> {
			DisplaySettingsDialog dialog = new DisplaySettingsDialog(frame, panel);
			current = dialog;
			dialog.setVisible(true);
			// What RocketPanel.showDisplaySettingsDialog() does after the dialog.
			panel.updateBackgroundColors();
			panel.updateTextColors();
			current = null;
		}, w -> {
			for (Body step : steps) {
				step.run();
			}
		});
		state("after the dialog (RocketPanel.updateBackgroundColors(), updateTextColors())", null);
	}

	static DisplaySettingsDialog current;

	static Body pick(int i, Color color) {
		return () -> {
			colorButton(current, i).setSelectedColor(color);
			state("choose " + COLOR_BUTTONS[i] + " " + color.getRed() + "," + color.getGreen() + "," + color.getBlue()
					+ "," + color.getAlpha(), current);
		};
	}

	static Body reset(int i) {
		return () -> {
			resetButton(current, i).doClick();
			state("click " + RESET_BUTTONS[i], current);
		};
	}

	static Body opened() {
		return () -> state("opened", current);
	}

	static Body ok() {
		return () -> {
			button(current.getContentPane(), tr("button.ok")).doClick();
			state("click OK", null);
		};
	}

	static Body cancel() {
		return () -> {
			button(current.getContentPane(), tr("button.cancel")).doClick();
			state("click Cancel", null);
		};
	}

	static Body close() {
		return () -> {
			current.dispatchEvent(new WindowEvent(current, WindowEvent.WINDOW_CLOSING));
			state("close button (WINDOW_CLOSING)", null);
		};
	}

	static Body saveAsDefault(Answer... answers) {
		return () -> {
			whileModal(() -> button(current.getContentPane(), tr("RocketPanel.btn.saveAsDefault")).doClick(), answers);
			state("click Save as Default", current);
		};
	}

	static Answer message(String press) {
		return w -> {
			JDialog d = (JDialog) w;
			JOptionPane p = find(d.getContentPane(), JOptionPane.class).get(0);
			List<String> buttons = new ArrayList<>();
			for (JButton b : find(p, JButton.class)) {
				buttons.add(b.getText());
			}
			System.out.println("MESSAGE title=[" + d.getTitle() + "] message=[" + clean(String.valueOf(p.getMessage()))
					+ "] type=" + messageType(p.getMessageType()) + " buttons=" + buttons + " pressed=" + press);
			button(p, press).doClick();
		};
	}

	static String messageType(int type) {
		return switch (type) {
		case JOptionPane.ERROR_MESSAGE -> "ERROR";
		case JOptionPane.INFORMATION_MESSAGE -> "INFORMATION";
		case JOptionPane.WARNING_MESSAGE -> "WARNING";
		case JOptionPane.QUESTION_MESSAGE -> "QUESTION";
		default -> "PLAIN";
		};
	}

	// ------------------------------------------------------------------------------------ the walk

	static String state(Component c) {
		String tip = c instanceof JComponent j && j.getToolTipText() != null ? " tip=" + clean(j.getToolTipText()) : "";
		return (c.isEnabled() ? "" : " disabled") + tip;
	}

	static void walk(Component c, String indent) {
		if (!c.isVisible()) {
			return;
		}
		String line = null;
		if (c instanceof ColorChooserButton b) {
			line = "COLOR " + hex(b.getSelectedColor()) + state(c);
		} else if (c instanceof JCheckBox b) {
			line = "CHECK " + b.getText() + " selected=" + b.isSelected() + state(c);
		} else if (c instanceof AbstractButton b) {
			line = "BUTTON " + clean(b.getText()) + (b.getIcon() != null ? " icon" : "") + state(c);
		} else if (c instanceof JComboBox<?> b) {
			line = "COMBO selected=" + b.getSelectedItem() + " items=" + b.getItemCount() + state(c);
		} else if (c instanceof JLabel l) {
			line = "LABEL " + clean(l.getText()) + (l.getIcon() != null ? " icon" : "") + state(c);
		}
		if (line != null) {
			System.out.println("WALK " + indent + line);
			return;
		}
		if (c instanceof JTabbedPane tabs) {
			System.out.println("WALK " + indent + "TABS selected=" + tabs.getSelectedIndex());
			for (int i = 0; i < tabs.getTabCount(); i++) {
				System.out.println("WALK " + indent + "TAB " + tabs.getTitleAt(i)
						+ (tabs.isEnabledAt(i) ? "" : " disabled"));
				walk(tabs.getComponentAt(i), indent + "  ");
			}
			return;
		}
		if (c instanceof Container k) {
			String inner = indent;
			if (c instanceof JComponent j && j.getBorder() instanceof TitledBorder t) {
				System.out.println("WALK " + indent + "BORDER " + t.getTitle());
				inner = indent + "  ";
			}
			for (Component child : k.getComponents()) {
				walk(child, inner);
			}
		}
	}

	// ------------------------------------------------------------------------------------ the scenarios

	static void open(String design) throws Exception {
		if (frame != null) {
			BasicFrame.getAllFrames().remove(frame);
			frame.dispose();
		}
		prefs.setDefault2DBackgroundColor(null);
		prefs.setDefault2DTextColor(null);
		prefs.setDefault3DBackgroundColor(null);
		prefs.setDefault3DTextColor(null);
		File examples = new File(System.getProperty("qtrocket.repo"), "data/examples");
		File file = new File(examples, "A simple model rocket.ork");
		doc = new GeneralRocketLoader(file).load();
		doc.setFile(file);
		doc.setSaved(true);
		frame = new BasicFrame(doc);
		panel = frame.getRocketPanel();
		System.out.println("DESIGN " + design);
		state("the window made", null);
	}

	static void run() throws Exception {
		System.out.println("THEME background=" + hex(UITheme.getColor(UITheme.Keys.BACKGROUND)) + " text="
				+ hex(UITheme.getColor(UITheme.Keys.TEXT)));
		open("walk");
		whileModal(() -> new DisplaySettingsDialog(frame, panel).setVisible(true), w -> {
			DisplaySettingsDialog d = (DisplaySettingsDialog) w;
			System.out.println("DIALOG title=[" + d.getTitle() + "] modality=" + d.getModalityType() + " default="
					+ (d.getRootPane().getDefaultButton() == null ? "none" : d.getRootPane().getDefaultButton().getText())
					+ " closeOperation=" + d.getDefaultCloseOperation());
			walk(d.getContentPane(), "");
			button(d.getContentPane(), tr("button.cancel")).doClick();
		});

		open("no application default");
		withDialog("choices", opened(), pick(0, new Color(1, 2, 3)), pick(0, UITheme.getColor(UITheme.Keys.BACKGROUND)),
				pick(0, new Color(10, 20, 30, 128)), reset(0), pick(1, new Color(200, 0, 200)), reset(1),
				pick(1, new Color(0, 0, 0)), pick(0, new Color(40, 50, 60)), ok());
		withDialog("reopened", opened(), cancel());
		open("cancel on a saved design");
		withDialog("change then Cancel", opened(), pick(0, new Color(1, 2, 3)), pick(1, new Color(4, 5, 6)), cancel());
		withDialog("change then the close button", opened(), pick(0, new Color(7, 8, 9)), close());

		open("application default");
		prefs.setDefault2DBackgroundColor(new Color(255, 0, 0));
		panel.updateBackgroundColors();
		state("application default 255,0,0 set, RocketPanel.updateBackgroundColors()", null);
		withDialog("reset to factory default, OK", opened(), reset(0), ok());
		withDialog("reopened, the theme's colour", opened(), pick(0, new Color(1, 2, 3)),
				pick(0, UITheme.getColor(UITheme.Keys.BACKGROUND)), cancel());

		open("save as default");
		withDialog("at the defaults", opened(), saveAsDefault(message("OK")), saveAsDefault(message("OK")),
				saveAsDefault(message("OK")), saveAsDefault(message("OK")), cancel());
		withDialog("after a change", opened(), pick(0, new Color(1, 2, 3)), saveAsDefault(message("No")),
				saveAsDefault(message("Yes"), message("OK")), cancel());
		withDialog("the theme's colours with application defaults", opened(),
				pick(0, UITheme.getColor(UITheme.Keys.BACKGROUND)), saveAsDefault(message("Yes"), message("OK")),
				cancel());

		captures();
	}

	// ------------------------------------------------------------------------------------ the capture

	static void captures() throws Exception {
		open("capture");
		String home = new File(System.getProperty("user.home")).getCanonicalPath();
		String[] names = { null, "", "Crêpe/Rocket: v2.0*", "rocket.with-dots_and_underscores" };
		for (String name : names) {
			if (name != null) {
				doc.getRocket().setName(name);
			}
			for (RocketPanel.VIEW_TYPE view : new RocketPanel.VIEW_TYPE[] { RocketPanel.VIEW_TYPE.SideView,
					RocketPanel.VIEW_TYPE.TopView, RocketPanel.VIEW_TYPE.BackView }) {
				panel.setViewType(view);
				String rocket = doc.getRocket().getName();
				whileModal(() -> call(panel, RocketPanel.class, "saveDesignViewToFile"), w -> {
					JFileChooser chooser = find((Container) w, JFileChooser.class).get(0);
					List<String> filters = new ArrayList<>();
					for (FileFilter f : chooser.getChoosableFileFilters()) {
						filters.add(f.getDescription());
					}
					String dir = chooser.getCurrentDirectory().getCanonicalPath();
					System.out.println("CHOOSER rocket=[" + rocket + "] view=" + view.name() + " title=["
							+ chooser.getDialogTitle() + "] dialogTitle=[" + ((Dialog) w).getTitle() + "] filters="
							+ filters + " selected filter=[" + chooser.getFileFilter().getDescription()
							+ "] directory=[" + (dir.startsWith(home) ? "<home>" + dir.substring(home.length()) : dir)
							+ "] file=[" + chooser.getSelectedFile().getName() + "]");
					chooser.cancelSelection();
				});
			}
		}
		panel.setViewType(RocketPanel.VIEW_TYPE.SideView);
	}

	static void bootstrap() throws Exception {
		Path bundledDb = Path.of(System.getProperty("qtrocket.repo"), "data", "motors", "initial_motors.db");
		Path dbCopy = Files.createTempFile("probe-motors", ".db");
		Files.copy(bundledDb, dbCopy, StandardCopyOption.REPLACE_EXISTING);
		dbCopy.toFile().deleteOnExit();
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase.readDatabase(dbCopy.toFile())) {
			motors.addMotor(motor);
		}
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class).in(Scopes.SINGLETON);
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
	}
}
