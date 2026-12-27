package printgoldens;

import java.io.IOException;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;

/**
 * What the copy of OpenRocket's Monte Carlo report (fixes.py: FixedMonteCarloReport) tells the generator while it
 * writes: which entry, landing body, flight branch and metric each of its images is a chart of, in the order the
 * report adds them. The copy calls the static hooks; none changes what the report writes.
 * <ul>
 * <li>{@link #number}: every number the report formats. A value whose third decimal a last bit of the arithmetic
 * could round the other way (within {@link #NEAR_TIE}, relative, of the middle between two neighbours of the
 * pattern 0.###) fails the run, whether a recorder was begun or not: QtRocket's statistics equal OpenRocket's only
 * within 1e-12, and no golden may pin a digit that depends on less.</li>
 * <li>{@link #drawsCharts}: false in a pass that only asks whether a switch changes the pages; the copy then puts
 * an image of a chart's size in the chart's place, which lays the page out the same.</li>
 * </ul>
 * The class is also the family's way to ReportJson, the print reports' JSON layout, which is package-private:
 * {@link #write} and {@link #text}.
 */
public final class MonteCarloReportRecorder {

	/** How near a printed number may be to a rounding tie before the generator refuses the case, relative. */
	public static final double NEAR_TIE = 1e-9;

	/**
	 * An image of the report: a landing chart ({@code metric} null, {@code id} the landing body's) or a pair of a
	 * metric's histogram above its box plot ({@code id} the flight branch's), of the entry at {@code entry}.
	 */
	public record Image(int entry, String id, String metric) {
		public boolean isPair() {
			return metric != null;
		}
	}

	private static MonteCarloReportRecorder current;
	private static boolean drawsCharts = true;

	private int entry = -1;
	private final List<Image> images = new ArrayList<>();

	private MonteCarloReportRecorder() {
	}

	/** Begins a recorder; the hooks record into it until {@link #end}. */
	public static MonteCarloReportRecorder begin() {
		current = new MonteCarloReportRecorder();
		return current;
	}

	public static void end() {
		current = null;
	}

	/** Whether the copy draws its charts (true unless a pass says otherwise). */
	public static boolean drawsCharts() {
		return drawsCharts;
	}

	public static void setDrawsCharts(boolean draws) {
		drawsCharts = draws;
	}

	/** The images in the order the report added them. */
	public List<Image> images() {
		return images;
	}

	// ---- the hooks ----

	/** Hook: the sections of the entry at {@code index} follow. */
	public static void entry(int index) {
		if (current != null) {
			current.entry = index;
		}
	}

	/** Hook: the next image is the landing chart of the body {@code bodyId}. */
	public static void landingChart(String bodyId) {
		if (current != null) {
			current.images.add(new Image(current.entry, bodyId, null));
		}
	}

	/** Hook: the next image is the histogram above the box plot of {@code metric} of the branch {@code branchId}. */
	public static void metricChartPair(String branchId, String metric) {
		if (current != null) {
			current.images.add(new Image(current.entry, branchId, metric));
		}
	}

	/** Hook: the report formats {@code value} with the pattern 0.###. */
	public static void number(double value) {
		if (!Double.isFinite(value)) {
			throw new IllegalStateException("the report formats " + value);
		}
		double thousandths = Math.abs(value) * 1000;
		double tie = Math.floor(thousandths) + 0.5;
		if (Math.abs(thousandths - tie) <= NEAR_TIE * tie) {
			throw new IllegalStateException("the report prints " + value
					+ ", whose third decimal is a rounding tie or within " + NEAR_TIE + " of one: change the case");
		}
	}

	// ---- the files ----

	/** Writes {@code root} to {@code file} in the print reports' layout (ReportJson). */
	public static void write(Path file, Object root) throws IOException {
		ReportJson.write(file, root);
	}

	/** The text {@link #write} writes for {@code root}. */
	public static String text(Object root) {
		return ReportJson.text(root);
	}
}
