package probe;

import java.io.File;
import java.lang.reflect.Field;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.awt.Component;
import java.awt.Container;
import java.util.ArrayList;
import java.util.List;
import javax.swing.JFrame;
import javax.swing.JToggleButton;
import javax.swing.SwingUtilities;
import javax.swing.tree.DefaultTreeSelectionModel;
import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;
import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.componentanalysis.CAParameters;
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
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.dialogs.componentanalysis.ComponentAnalysisDialog;
import info.openrocket.swing.gui.dialogs.componentanalysis.ComponentAnalysisGeneralPanel;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * OpenRocket's one component analysis dialog (ComponentAnalysisDialog's statics singletonDialog, retainedDocument,
 * retainedSettings) through showDialog() and hideDialog(), as BasicFrame's Tools item and closeAction() call them,
 * for two designs A and B. Each step runs in its own SwingUtilities.invokeAndWait(), so that the events it posts
 * (dispose()'s WINDOW_CLOSED) are dispatched before the next step; "now" lines are printed inside a step, before
 * those events. A dialog is named D1, D2, ... in the order it was made; its theta is its parameters' and "worst" its
 * Worst toggle.
 */
public class ComponentAnalysisRequestsProbe {

	static OpenRocketDocument documentA;
	static OpenRocketDocument documentB;
	static RocketPanel panelA;
	static RocketPanel panelB;
	static JFrame frameA;
	static JFrame frameB;
	static final List<ComponentAnalysisDialog> dialogs = new ArrayList<>();

	public static void main(String[] args) throws Exception {
		System.setProperty("openrocket.3d.disable", "true");
		bootstrap();
		UITheme.Themes.LIGHT.applyTheme();
		((SwingPreferences) Application.getPreferences()).setComputeFlightInBackground(false);
		int status = 0;
		try {
			step("setup", () -> {
				File examples = new File(System.getProperty("qtrocket.repo"), "data/examples");
				documentA = new GeneralRocketLoader(new File(examples, "A simple model rocket.ork")).load();
				documentB = new GeneralRocketLoader(new File(examples, "A simple model rocket.ork")).load();
				frameA = new JFrame("A");
				frameB = new JFrame("B");
				panelA = new RocketPanel(documentA);
				panelA.setSelectionModel(new DefaultTreeSelectionModel());
				panelB = new RocketPanel(documentB);
				panelB.setSelectionModel(new DefaultTreeSelectionModel());
				frameA.add(panelA);
				frameB.add(panelB);
			});
			step("1 showDialog(A)", () -> ComponentAnalysisDialog.showDialog(documentA, panelA));
			step("2 D1: Worst off, theta 1.0", () -> {
				ComponentAnalysisGeneralPanel general = general(dialogs.get(0));
				((JToggleButton) field(general, "worstToggle")).setSelected(false);
				((DoubleModel) field(general, "theta")).setValue(1.0);
			});
			step("3 showDialog(A) again", () -> ComponentAnalysisDialog.showDialog(documentA, panelA));
			step("4 showDialog(A) a third time", () -> ComponentAnalysisDialog.showDialog(documentA, panelA));
			step("5 showDialog(B)", () -> ComponentAnalysisDialog.showDialog(documentB, panelB));
			step("6 hideDialog() (a window closes)", ComponentAnalysisDialog::hideDialog);
			step("7 frame A disposed", () -> frameA.dispose());
			step("8 frame B disposed", () -> frameB.dispose());
		} catch (Exception e) {
			e.printStackTrace();
			status = 1;
		}
		System.out.flush();
		System.exit(status);
	}

	interface Step {
		void run() throws Exception;
	}

	/** Runs the step on the event dispatch thread, printing the state just after it, then once its events ran. */
	static void step(String name, Step step) throws Exception {
		SwingUtilities.invokeAndWait(() -> {
			try {
				step.run();
				System.out.println("STEP " + name);
				System.out.println("  now:   " + state());
			} catch (Exception e) {
				throw new RuntimeException(e);
			}
		});
		SwingUtilities.invokeAndWait(() -> {
			try {
				System.out.println("  later: " + state());
			} catch (Exception e) {
				throw new RuntimeException(e);
			}
		});
	}

	static String state() throws Exception {
		Object singleton = staticField("singletonDialog");
		if (singleton != null && !dialogs.contains(singleton)) {
			dialogs.add((ComponentAnalysisDialog) singleton);
		}
		StringBuilder out = new StringBuilder();
		out.append("singleton=").append(singleton == null ? "null" : name(singleton));
		Object retainedDocument = staticField("retainedDocument");
		out.append(" retainedDocument=").append(retainedDocument == null ? "null"
				: retainedDocument == documentA ? "A" : retainedDocument == documentB ? "B" : "other");
		Object retained = staticField("retainedSettings");
		if (retained != null) {
			Object general = field(retained, "generalSettings");
			out.append(" retained(theta=").append(field(general, "theta")).append(" worst=")
					.append(field(general, "worstSelected")).append(")");
		}
		for (ComponentAnalysisDialog dialog : dialogs) {
			out.append(" | ").append(name(dialog)).append(dialog.isDisplayable() ? " open" : " disposed");
			if (dialog.isDisplayable()) {
				ComponentAnalysisGeneralPanel general = general(dialog);
				CAParameters parameters = general.getParameters();
				out.append(" theta=").append(parameters.getTheta()).append(" worst=")
						.append(((JToggleButton) field(general, "worstToggle")).isSelected());
			}
		}
		return out.toString();
	}

	static String name(Object dialog) {
		return "D" + (dialogs.indexOf(dialog) + 1);
	}

	static ComponentAnalysisGeneralPanel general(Container container) {
		for (Component child : container.getComponents()) {
			if (child instanceof ComponentAnalysisGeneralPanel panel) {
				return panel;
			}
			if (child instanceof Container inner) {
				ComponentAnalysisGeneralPanel found = general(inner);
				if (found != null) {
					return found;
				}
			}
		}
		return null;
	}

	static Object staticField(String name) throws Exception {
		Field f = ComponentAnalysisDialog.class.getDeclaredField(name);
		f.setAccessible(true);
		return f.get(null);
	}

	static Object field(Object o, String name) throws Exception {
		Field f = o.getClass().getDeclaredField(name);
		f.setAccessible(true);
		return f.get(o);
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
