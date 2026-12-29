package info.openrocket.swing.gui.dialogs;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;

import java.awt.Window;
import java.util.List;
import javax.swing.JPanel;

/**
 * The way of QtRocket's MonteCarloReportOptionsProbe (gui-pins family monte-carlo-report-options) to
 * MonteCarloReportOptionsPanel, which is package-private: makes the panel and calls the methods PrintDialog calls, and
 * nothing more. In OpenRocket's package for that reason alone.
 */
public final class MonteCarloReportOptionsAccess {

	private MonteCarloReportOptionsAccess() {
	}

	/** new MonteCarloReportOptionsPanel(owner, document) (PrintDialog.java:339). */
	public static JPanel make(Window owner, OpenRocketDocument document) {
		return new MonteCarloReportOptionsPanel(owner, document);
	}

	/** getSelectedSimulations() of @p panel (PrintDialog.java:343). */
	public static List<Simulation> selectedSimulations(JPanel panel) {
		return ((MonteCarloReportOptionsPanel) panel).getSelectedSimulations();
	}

	/** refreshStatuses() of @p panel, which its showDialog() calls first. */
	public static void refreshStatuses(JPanel panel) {
		((MonteCarloReportOptionsPanel) panel).refreshStatuses();
	}
}
