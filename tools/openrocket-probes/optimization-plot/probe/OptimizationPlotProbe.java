package probe;

import java.awt.Color;
import java.awt.Component;
import java.awt.Container;
import java.awt.Paint;
import java.io.File;
import java.io.PrintStream;
import java.lang.reflect.Field;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

import javax.swing.JDialog;
import javax.swing.SwingUtilities;

import org.jfree.chart.ChartPanel;
import org.jfree.chart.JFreeChart;
import org.jfree.chart.LegendItem;
import org.jfree.chart.LegendItemCollection;
import org.jfree.chart.annotations.XYAnnotation;
import org.jfree.chart.annotations.XYBoxAnnotation;
import org.jfree.chart.annotations.XYLineAnnotation;
import org.jfree.chart.annotations.XYPointerAnnotation;
import org.jfree.chart.labels.XYToolTipGenerator;
import org.jfree.chart.plot.XYPlot;
import org.jfree.chart.renderer.PaintScale;
import org.jfree.chart.renderer.xy.XYItemRenderer;
import org.jfree.chart.renderer.xy.XYShapeRenderer;
import org.jfree.chart.title.PaintScaleLegend;
import org.jfree.chart.title.Title;
import org.jfree.data.xy.XYDataset;
import org.jfree.data.xy.XYZDataset;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.optimization.general.OptimizationController;
import info.openrocket.core.optimization.general.ParallelExecutorCache;
import info.openrocket.core.optimization.general.Point;
import info.openrocket.core.optimization.general.multidim.MultidirectionalSearchOptimizer;
import info.openrocket.core.optimization.rocketoptimization.OptimizableParameter;
import info.openrocket.core.optimization.rocketoptimization.RocketOptimizationFunction;
import info.openrocket.core.optimization.rocketoptimization.SimulationModifier;
import info.openrocket.core.optimization.rocketoptimization.domains.IdentitySimulationDomain;
import info.openrocket.core.optimization.rocketoptimization.goals.MinimizationGoal;
import info.openrocket.core.optimization.rocketoptimization.modifiers.GenericComponentModifier;
import info.openrocket.core.optimization.rocketoptimization.parameters.MaximumAltitudeParameter;
import info.openrocket.core.optimization.rocketoptimization.parameters.StabilityParameter;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.unit.Value;
import info.openrocket.swing.gui.dialogs.optimization.FunctionEvaluationData;
import info.openrocket.swing.gui.dialogs.optimization.OptimizationPlotDialog;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * Milestone 7 run 3, part P1: OpenRocket's OptimizationPlotDialog (swing gui/dialogs/optimization), made as the
 * Rocket optimization dialog's "Plot path" makes it (under SwingPreferences of a fresh store, FlatLaf Light), on
 * hand-made optimization paths and evaluation histories (the cases QtRocket's tests name), and read back: the chart's
 * title, axes (labels, ranges after JFreeChart's automatic range), datasets, the tool tip of every item (OpenRocket
 * bug 166: the 1D tool tips stay in the history's order while the series sorts its points), annotations, paint scale
 * with its colours and legend. And whether a 2D plot of a path none of whose points was evaluated fails (OpenRocket
 * bug 169, OptimizationPlotDialog.java:331-333: it does, IndexOutOfBoundsException), on hand-made paths and on the
 * path of a real MultidirectionalSearchOptimizer run (over RocketOptimizationFunction, "A simple model rocket" of
 * data/examples, as OptimizationWorker arranges it) whose start lies outside the unit square. The dialogs are made on
 * the EDT and disposed, never shown.
 */
public final class OptimizationPlotProbe {

	static final PrintStream out = new PrintStream(System.out, true, StandardCharsets.UTF_8);

	static NoseCone nose;
	static BodyTube tube;

	static SimulationModifier modifier(String name, RocketComponent related, Class<? extends RocketComponent> type,
			String method, UnitGroup group, double min, double max) {
		SimulationModifier m = new GenericComponentModifier(name, name + " desc", related, group, 1.0, type,
				related.getID(), method);
		m.setMaxValue(max);
		m.setMinValue(min);
		m.setMaxValue(max);
		return m;
	}

	static Value v(double si, UnitGroup group) {
		return new Value(si, group);
	}

	/** One evaluation of a 1D optimization with a value (or none: null) and a stability. */
	static FunctionEvaluationData eval1(double scaled, double xSi, Double ySi, Double stability) {
		return new FunctionEvaluationData(new Point(scaled), new Value[] { v(xSi, UnitGroup.UNITS_LENGTH) },
				stability == null ? null : v(stability, UnitGroup.UNITS_STABILITY_CALIBERS),
				ySi == null ? null : v(ySi, UnitGroup.UNITS_DISTANCE), 0.0);
	}

	static FunctionEvaluationData eval2(double sx, double sy, double xSi, double ySi, Double value, Double stability,
			UnitGroup valueGroup) {
		return new FunctionEvaluationData(new Point(sx, sy),
				new Value[] { v(xSi, UnitGroup.UNITS_LENGTH), v(ySi, UnitGroup.UNITS_LENGTH) },
				stability == null ? null : v(stability, UnitGroup.UNITS_STABILITY_CALIBERS),
				value == null ? null : v(value, valueGroup), 0.0);
	}

	static ChartPanel findChart(Container c) {
		for (Component child : c.getComponents()) {
			if (child instanceof ChartPanel) {
				return (ChartPanel) child;
			}
			if (child instanceof Container) {
				ChartPanel found = findChart((Container) child);
				if (found != null) {
					return found;
				}
			}
		}
		return null;
	}

	static Object field(Object o, String name) throws Exception {
		Class<?> c = o.getClass();
		while (c != null) {
			try {
				Field f = c.getDeclaredField(name);
				f.setAccessible(true);
				return f.get(o);
			} catch (NoSuchFieldException e) {
				c = c.getSuperclass();
			}
		}
		throw new NoSuchFieldException(name);
	}

	static String color(Paint p) {
		if (p instanceof Color) {
			Color c = (Color) p;
			return String.format("#%02x%02x%02x%02x", c.getRed(), c.getGreen(), c.getBlue(), c.getAlpha());
		}
		return String.valueOf(p);
	}

	static void dumpChart(String name, JDialog dialog) throws Exception {
		out.println("CASE " + name);
		out.println("  dialog title=" + dialog.getTitle() + " modality=" + dialog.getModalityType());
		ChartPanel panel = findChart(dialog.getContentPane());
		JFreeChart chart = panel.getChart();
		XYPlot plot = chart.getXYPlot();
		out.println("  title=" + chart.getTitle().getText() + " legend=" + (chart.getLegend() != null));
		out.println("  x label=" + plot.getDomainAxis().getLabel() + " range=" + plot.getDomainAxis().getRange()
				+ " auto=" + plot.getDomainAxis().isAutoRange());
		out.println("  y label=" + plot.getRangeAxis().getLabel() + " range=" + plot.getRangeAxis().getRange()
				+ " auto=" + plot.getRangeAxis().isAutoRange());
		out.println("  renderingOrder=" + plot.getDatasetRenderingOrder() + " seriesRenderingOrder="
				+ plot.getSeriesRenderingOrder());
		for (int d = 0; d < plot.getDatasetCount(); d++) {
			XYDataset dataset = plot.getDataset(d);
			if (dataset == null) {
				continue;
			}
			XYItemRenderer renderer = plot.getRenderer(d);
			XYToolTipGenerator generator = renderer.getDefaultToolTipGenerator();
			out.println("  dataset " + d + " " + dataset.getClass().getSimpleName() + " renderer "
					+ renderer.getClass().getSimpleName());
			for (int s = 0; s < dataset.getSeriesCount(); s++) {
				out.println("   series " + s + " key=" + dataset.getSeriesKey(s) + " items=" + dataset.getItemCount(s));
				for (int i = 0; i < dataset.getItemCount(s); i++) {
					String z = "";
					if (dataset instanceof XYZDataset) {
						double zv = ((XYZDataset) dataset).getZValue(s, i);
						z = " z=" + zv;
						if (renderer instanceof XYShapeRenderer) {
							z += " paint=" + color(((XYShapeRenderer) renderer).getPaintScale().getPaint(zv));
						}
					}
					out.println("    item " + i + " x=" + dataset.getXValue(s, i) + " y=" + dataset.getYValue(s, i) + z
							+ " ttip=" + (generator == null ? "-" : generator.generateToolTip(dataset, s, i)));
				}
			}
			if (renderer instanceof XYShapeRenderer) {
				PaintScale scale = ((XYShapeRenderer) renderer).getPaintScale();
				out.println("   paintScale lower=" + scale.getLowerBound() + " upper=" + scale.getUpperBound());
				double lo = scale.getLowerBound();
				double hi = scale.getUpperBound();
				for (double t : new double[] { -0.5, 0.0, 0.25, 0.5, 1.0, 1.5 }) {
					out.println("    paint(" + t + ")=" + color(scale.getPaint(lo + t * (hi - lo))));
				}
				out.println("    paint(NaN)=" + color(scale.getPaint(Double.NaN)));
			}
		}
		for (Object a : plot.getAnnotations()) {
			XYAnnotation annotation = (XYAnnotation) a;
			if (annotation instanceof XYPointerAnnotation) {
				XYPointerAnnotation p = (XYPointerAnnotation) annotation;
				out.println("  pointer text=" + p.getText() + " x=" + p.getX() + " y=" + p.getY() + " angle="
						+ p.getAngle() + " anchor=" + p.getTextAnchor());
			} else if (annotation instanceof XYLineAnnotation) {
				out.println("  line x1=" + field(annotation, "x1") + " y1=" + field(annotation, "y1") + " x2="
						+ field(annotation, "x2") + " y2=" + field(annotation, "y2"));
			} else if (annotation instanceof XYBoxAnnotation) {
				out.println("  box x0=" + field(annotation, "x0") + " y0=" + field(annotation, "y0") + " x1="
						+ field(annotation, "x1") + " y1=" + field(annotation, "y1"));
			} else {
				out.println("  annotation " + annotation.getClass().getSimpleName());
			}
		}
		for (int i = 0; i < chart.getSubtitleCount(); i++) {
			Title t = chart.getSubtitle(i);
			if (t instanceof PaintScaleLegend) {
				PaintScaleLegend legend = (PaintScaleLegend) t;
				out.println("  scale legend label=" + legend.getAxis().getLabel() + " position=" + legend.getPosition()
						+ " lower=" + legend.getScale().getLowerBound() + " upper="
						+ legend.getScale().getUpperBound());
			}
		}
		LegendItemCollection items = plot.getLegendItems();
		for (int i = 0; i < items.getItemCount(); i++) {
			LegendItem item = items.get(i);
			out.println("  legend item " + i + " label=" + item.getLabel());
		}
	}

	interface Maker {
		JDialog make() throws Exception;
	}

	static void attempt(String name, Maker maker) throws Exception {
		SwingUtilities.invokeAndWait(() -> {
			try {
				JDialog dialog = maker.make();
				dumpChart(name, dialog);
				dialog.dispose();
			} catch (Throwable t) {
				out.println("CASE " + name);
				out.println("  FAILED " + t.getClass().getName() + ": " + t.getMessage());
			}
		});
	}

	static Map<Point, FunctionEvaluationData> history(FunctionEvaluationData... data) {
		Map<Point, FunctionEvaluationData> map = new LinkedHashMap<>();
		for (FunctionEvaluationData d : data) {
			map.put(d.getPoint(), d);
		}
		return map;
	}

	static void cases1D() throws Exception {
		Unit meters = UnitGroup.UNITS_DISTANCE.getUnit("m");
		OptimizableParameter apogee = new MaximumAltitudeParameter();
		SimulationModifier length = modifier("Length", nose, NoseCone.class, "Length", UnitGroup.UNITS_LENGTH, 0.05,
				0.15);
		// Golden section's order: the ends, then the golden points; the values not sorted by x.
		FunctionEvaluationData e0 = eval1(0.0, 0.05, 90.0, 1.1);
		FunctionEvaluationData e1 = eval1(1.0, 0.15, 120.0, 2.25);
		FunctionEvaluationData e2 = eval1(0.381966, 0.0881966, 110.0, 1.5);
		FunctionEvaluationData e3 = eval1(0.618034, 0.1118034, 115.5, 1.75);
		FunctionEvaluationData e4 = eval1(0.236068, 0.0736068, null, 0.9);
		FunctionEvaluationData e5 = eval1(0.4, 0.09, 110.0, 1.52);
		List<Point> path = Arrays.asList(e0.getPoint(), e2.getPoint(), e3.getPoint());
		attempt("1d-sorted-tooltips", () -> new OptimizationPlotDialog(path, history(e0, e1, e2, e3, e4, e5),
				List.of(length), apogee, meters, UnitGroup.UNITS_STABILITY, null));

		// The goal in feet; the optimum out of the domain: no Optimum.
		Unit feet = UnitGroup.UNITS_DISTANCE.getUnit("ft");
		List<Point> pathOut = Arrays.asList(e0.getPoint(), e4.getPoint());
		attempt("1d-feet-optimum-outside-domain", () -> new OptimizationPlotDialog(pathOut,
				history(e0, e1, e2, e3, e4), List.of(length), apogee, feet, UnitGroup.UNITS_STABILITY, null));

		// The optimum never evaluated.
		List<Point> pathMissing = Arrays.asList(new Point(0.5));
		attempt("1d-optimum-not-evaluated", () -> new OptimizationPlotDialog(pathMissing, history(e0, e1),
				List.of(length), apogee, meters, UnitGroup.UNITS_STABILITY, null));

		// No evaluation within the domain.
		attempt("1d-no-value", () -> new OptimizationPlotDialog(List.of(e4.getPoint()), history(e4), List.of(length),
				apogee, meters, UnitGroup.UNITS_STABILITY, null));

		// A singular range: the x axis fits the data.
		SimulationModifier singular = modifier("Length", nose, NoseCone.class, "Length", UnitGroup.UNITS_LENGTH, 0.1,
				0.1);
		FunctionEvaluationData s0 = eval1(0.0, 0.1, 100.0, 1.0);
		FunctionEvaluationData s1 = eval1(1.0, 0.1, 101.0, 1.0);
		attempt("1d-singular", () -> new OptimizationPlotDialog(List.of(s0.getPoint()), history(s0, s1),
				List.of(singular), apogee, meters, UnitGroup.UNITS_STABILITY, null));
		// Nearly singular (below 1e-4 in the unit).
		SimulationModifier nearly = modifier("Length", nose, NoseCone.class, "Length", UnitGroup.UNITS_LENGTH, 0.1,
				0.1000005);
		FunctionEvaluationData n0 = eval1(0.0, 0.1, 100.0, 1.0);
		FunctionEvaluationData n1 = eval1(1.0, 0.1000005, 101.0, 1.0);
		attempt("1d-nearly-singular", () -> new OptimizationPlotDialog(List.of(n0.getPoint()), history(n0, n1),
				List.of(nearly), apogee, meters, UnitGroup.UNITS_STABILITY, null));
		// A range of zero (a current value of zero).
		SimulationModifier zero = modifier("Length", nose, NoseCone.class, "Length", UnitGroup.UNITS_LENGTH, 0.0, 0.0);
		FunctionEvaluationData z0 = eval1(0.0, 0.0, 100.0, 1.0);
		attempt("1d-zero-range", () -> new OptimizationPlotDialog(List.of(z0.getPoint()), history(z0),
				List.of(zero), apogee, meters, UnitGroup.UNITS_STABILITY, null));

		// An evaluation outside the x range (a clamped state): the y range sees only the visible x.
		FunctionEvaluationData c0 = eval1(0.2, 0.07, 100.0, 1.0);
		FunctionEvaluationData c1 = eval1(0.9, 0.30, 500.0, 1.0);
		FunctionEvaluationData c2 = eval1(0.5, 0.10, -20.0, 1.0);
		attempt("1d-outside-x", () -> new OptimizationPlotDialog(List.of(c0.getPoint()), history(c0, c1, c2),
				List.of(length), apogee, meters, UnitGroup.UNITS_STABILITY, null));

		// Duplicate x values: the auto-sorted series puts a later one after the earlier ones.
		FunctionEvaluationData d0 = eval1(0.5, 0.10, 100.0, 1.0);
		FunctionEvaluationData d1 = eval1(0.2, 0.07, 101.0, 1.1);
		FunctionEvaluationData d2 = eval1(0.50000001, 0.10, 102.0, 1.2);
		FunctionEvaluationData d3 = eval1(0.1, 0.06, Double.NaN, 1.3);
		FunctionEvaluationData d4 = eval1(0.50000003, 0.10, 103.0, 1.4);
		attempt("1d-duplicate-x", () -> new OptimizationPlotDialog(List.of(d0.getPoint()),
				history(d0, d1, d2, d3, d4), List.of(length), apogee, meters, UnitGroup.UNITS_STABILITY, null));

		// No stability reference, a negative value.
		FunctionEvaluationData r0 = eval1(0.5, 0.10, -5.0, null);
		FunctionEvaluationData r1 = eval1(0.7, 0.12, -9.0, null);
		attempt("1d-no-reference", () -> new OptimizationPlotDialog(List.of(r0.getPoint()), history(r0, r1),
				List.of(length), apogee, meters, UnitGroup.UNITS_STABILITY, null));
	}

	static void cases2D() throws Exception {
		OptimizableParameter stability = new StabilityParameter(false);
		Unit cal = UnitGroup.UNITS_STABILITY_CALIBERS.getDefaultUnit();
		SimulationModifier noseLength = modifier("Length", nose, NoseCone.class, "Length", UnitGroup.UNITS_LENGTH,
				0.05, 0.15);
		SimulationModifier tubeLength = modifier("Length", tube, BodyTube.class, "Length", UnitGroup.UNITS_LENGTH, 0.2,
				0.4);
		UnitGroup g = UnitGroup.UNITS_STABILITY_CALIBERS;
		FunctionEvaluationData a0 = eval2(0.5, 0.5, 0.10, 0.30, 1.5, 1.5, g);
		FunctionEvaluationData a1 = eval2(1.0, 0.5, 0.15, 0.30, 2.0, 2.0, g);
		FunctionEvaluationData a2 = eval2(0.5, 1.0, 0.10, 0.40, 2.5, 2.5, g);
		FunctionEvaluationData a3 = eval2(0.0, 0.5, 0.05, 0.30, null, 0.5, g);
		FunctionEvaluationData a4 = eval2(1.0, 1.0, 0.15, 0.40, 3.0, 3.0, g);
		FunctionEvaluationData a5 = eval2(0.75, 0.75, 0.125, 0.35, 2.25, 2.25, g);
		List<Point> path = Arrays.asList(a0.getPoint(), a1.getPoint(), a4.getPoint(), a5.getPoint());
		attempt("2d-path", () -> new OptimizationPlotDialog(path, history(a0, a1, a2, a3, a4, a5),
				List.of(noseLength, tubeLength), stability, cal, UnitGroup.UNITS_STABILITY, null));

		// Some path points never evaluated (outside the unit square): left out of the path series.
		List<Point> partly = Arrays.asList(new Point(-0.5, 0.5), a0.getPoint(), new Point(1.5, 0.5), a1.getPoint(),
				new Point(2.0, 2.0));
		attempt("2d-path-partly-evaluated", () -> new OptimizationPlotDialog(partly, history(a0, a1, a2, a3),
				List.of(noseLength, tubeLength), stability, cal, UnitGroup.UNITS_STABILITY, null));

		// No point of the path evaluated: OpenRocket bug 169.
		List<Point> none = Arrays.asList(new Point(-0.5, 1.5), new Point(-0.25, 1.25));
		attempt("2d-path-not-evaluated", () -> new OptimizationPlotDialog(none, history(a0, a1, a2),
				List.of(noseLength, tubeLength), stability, cal, UnitGroup.UNITS_STABILITY, null));
		attempt("2d-path-not-evaluated-no-evaluations", () -> new OptimizationPlotDialog(none, history(),
				List.of(noseLength, tubeLength), stability, cal, UnitGroup.UNITS_STABILITY, null));

		// Every value equal, and singular x and y ranges.
		SimulationModifier sx = modifier("Length", nose, NoseCone.class, "Length", UnitGroup.UNITS_LENGTH, 0.1, 0.1);
		SimulationModifier sy = modifier("Length", tube, BodyTube.class, "Length", UnitGroup.UNITS_LENGTH, 0.3, 0.3);
		FunctionEvaluationData b0 = eval2(0.5, 0.5, 0.10, 0.30, 1.5, 1.5, g);
		FunctionEvaluationData b1 = eval2(1.0, 0.5, 0.10, 0.30, 1.50001, 1.5, g);
		attempt("2d-singular", () -> new OptimizationPlotDialog(List.of(b0.getPoint()), history(b0, b1),
				List.of(sx, sy), stability, cal, UnitGroup.UNITS_STABILITY, null));

		// No value at all: the colour range (0, 1).
		FunctionEvaluationData c0 = eval2(0.5, 0.5, 0.10, 0.30, null, 0.5, g);
		FunctionEvaluationData c1 = eval2(0.25, 0.5, 0.075, 0.30, Double.NaN, 0.6, g);
		attempt("2d-no-value", () -> new OptimizationPlotDialog(List.of(c0.getPoint()), history(c0, c1),
				List.of(noseLength, tubeLength), stability, cal, UnitGroup.UNITS_STABILITY, null));

		// The apogee in feet, for the colour key's label and the tool tip's unit.
		OptimizableParameter apogee = new MaximumAltitudeParameter();
		Unit feet = UnitGroup.UNITS_DISTANCE.getUnit("ft");
		FunctionEvaluationData f0 = eval2(0.5, 0.5, 0.10, 0.30, 100.0, 1.5, UnitGroup.UNITS_DISTANCE);
		FunctionEvaluationData f1 = eval2(0.25, 0.5, 0.075, 0.30, 200.0, 1.6, UnitGroup.UNITS_DISTANCE);
		attempt("2d-feet", () -> new OptimizationPlotDialog(List.of(f0.getPoint(), f1.getPoint()), history(f0, f1),
				List.of(noseLength, tubeLength), apogee, feet, UnitGroup.UNITS_STABILITY, null));
	}

	/**
	 * A real 2D run whose start lies outside the unit square: OpenRocket's MultidirectionalSearchOptimizer over its
	 * RocketOptimizationFunction ("A simple model rocket", its nose cone and body tube lengths with ranges above
	 * their current values, the stability minimized), its path recorded as GeneralOptimizationDialog records it
	 * (optimizationStepTaken()) and its evaluations as it does (functionEvaluated()), stopped as OptimizationWorker
	 * stops (a step below 0.005); then Plot path's dialog.
	 */
	static void realRun(File examples) throws Exception {
		OpenRocketDocument document = new GeneralRocketLoader(new File(examples, "A simple model rocket.ork")).load();
		Simulation simulation = document.getSimulation(0);
		RocketComponent simNose = null;
		RocketComponent simTube = null;
		for (RocketComponent c : simulation.getRocket()) {
			if (c instanceof NoseCone && simNose == null) {
				simNose = c;
			}
			if (c instanceof BodyTube && simTube == null) {
				simTube = c;
			}
		}
		double noseCurrent = ((NoseCone) simNose).getLength();
		double tubeCurrent = ((BodyTube) simTube).getLength();
		SimulationModifier m1 = modifier("Length", simNose, NoseCone.class, "Length", UnitGroup.UNITS_LENGTH,
				2 * noseCurrent, 3 * noseCurrent);
		SimulationModifier m2 = modifier("Length", simTube, BodyTube.class, "Length", UnitGroup.UNITS_LENGTH,
				2 * tubeCurrent, 3 * tubeCurrent);
		OptimizableParameter stability = new StabilityParameter(false);
		RocketOptimizationFunction function = new RocketOptimizationFunction(simulation, stability,
				new MinimizationGoal(), new IdentitySimulationDomain(), m1, m2);
		Map<Point, FunctionEvaluationData> evaluations = new LinkedHashMap<>();
		function.addRocketOptimizationListener((point, state, domainReference, parameterValue, goalValue) -> {
			synchronized (evaluations) {
				evaluations.put(point, new FunctionEvaluationData(point, state, domainReference, parameterValue,
						goalValue));
			}
		});
		ParallelExecutorCache cache = new ParallelExecutorCache(1);
		cache.setFunction(function);
		MultidirectionalSearchOptimizer optimizer = new MultidirectionalSearchOptimizer(cache);
		List<Point> path = new ArrayList<>();
		OptimizationController controller = (oldPoint, oldValue, newPoint, newValue, stepSize) -> {
			if (path.isEmpty()) {
				path.add(oldPoint);
			}
			path.add(newPoint);
			return !(stepSize < 0.005);
		};
		Point initial = new Point(m1.getCurrentScaledValue(simulation), m2.getCurrentScaledValue(simulation));
		optimizer.optimize(initial, controller);
		cache.getExecutor().shutdownNow();
		out.println("REAL RUN start=" + initial + " stats=" + optimizer.getStatistics() + " path="
				+ path.size() + " first=" + path.get(0) + " last=" + path.get(path.size() - 1) + " evaluations="
				+ evaluations.size() + " pathEvaluated="
				+ path.stream().filter(evaluations::containsKey).count());
		Unit cal = UnitGroup.UNITS_STABILITY_CALIBERS.getDefaultUnit();
		attempt("2d-real-run-start-outside", () -> new OptimizationPlotDialog(path, evaluations, List.of(m1, m2),
				stability, cal, UnitGroup.UNITS_STABILITY, null));
	}

	public static void main(String[] args) throws Exception {
		Module swingPrefs = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(new ThrustCurveMotorSetDatabase());
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
				bind(ComponentPresetDao.class).toInstance(new ComponentPresetDatabase());
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(swingPrefs),
				new PluginModule()));
		UITheme.Themes.LIGHT.applyTheme();

		nose = new NoseCone();
		nose.setName("Nose cone");
		tube = new BodyTube();
		tube.setName("Body tube");

		cases1D();
		cases2D();
		realRun(new File(System.getProperty("qtrocket.repo"), "data/examples"));
		System.exit(0);
	}
}
