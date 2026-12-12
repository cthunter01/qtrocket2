package info.openrocket.swing.gui.plot;

import java.awt.Color;
import java.awt.Graphics2D;
import java.awt.geom.Rectangle2D;
import java.awt.image.BufferedImage;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.TreeMap;
import java.util.stream.Stream;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.aerodynamics.AerodynamicForces;
import info.openrocket.core.aerodynamics.BarrowmanCalculator;
import info.openrocket.core.aerodynamics.FlightConditions;
import info.openrocket.core.componentanalysis.CADataBranch;
import info.openrocket.core.componentanalysis.CADataType;
import info.openrocket.core.componentanalysis.CADomainDataType;
import info.openrocket.core.componentanalysis.CAParameterSweep;
import info.openrocket.core.componentanalysis.CAParameters;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.logging.WarningSet;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preset.ComponentPreset;
import info.openrocket.core.preset.xml.OpenRocketComponentLoader;
import info.openrocket.core.rocketcomponent.ComponentAssembly;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.util.BuildProperties;
import info.openrocket.core.util.MathUtil;
import info.openrocket.swing.gui.dialogs.componentanalysis.CAPlot;
import info.openrocket.swing.gui.dialogs.componentanalysis.CAPlotConfiguration;
import info.openrocket.swing.gui.dialogs.componentanalysis.CAPlotTypeSelector;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.utils.DecimalFormatter;

import org.jfree.chart.JFreeChart;
import org.jfree.chart.LegendItem;
import org.jfree.chart.LegendItemCollection;
import org.jfree.chart.axis.ValueAxis;
import org.jfree.chart.labels.XYToolTipGenerator;
import org.jfree.chart.plot.XYPlot;
import org.jfree.chart.renderer.xy.XYItemRenderer;
import org.jfree.chart.title.TextTitle;
import org.jfree.data.xy.XYSeriesCollection;

import analysis.AnalysisEnvironment;
import probe.DeterministicUuids;

/**
 * Milestone 7 run 2, part G1 (tools/openrocket-plots): the component analysis plots OpenRocket makes of its example
 * designs, for QtRocket's core plot model (plot/CAPlotConfiguration and plot/CAPlotModel). In OpenRocket's package
 * info.openrocket.swing.gui.plot, for Plot's protected members (filledConfig, data, the legend items); headless, on the
 * core's ServicesForTesting with SwingPreferences (Plot's static initializer casts to it), the bundled motor database
 * and the bundled component presets, so that a design is the one of tools/openrocket-analysis' component analysis
 * goldens: each example loaded, its UUIDs reseeded from its golden input's name and its automatic dimensions settled
 * (that tool's AnalysisEnvironment.settle()).
 * <p>
 * For every example and five plots, each over one parameter sweep of the selected flight configuration at the
 * component analysis goldens' fixed conditions (30 degrees, 5 degrees, Mach 0.8, 60 degrees per second): the plot
 * panel's preset "Total CD vs. Mach number" over the default Mach range, and four custom configurations with several
 * components (the first of those CADataType.calculateComponentsForType() offers, kept by the row selector's
 * retainValidComponentsOrRocket()), units and both axes, an all-negative row and roll rows. It prints what
 * new CAPlot(...) makes: the configuration, the automatic axes and the filled ranges, the titles, the axes' labels and
 * ranges, the series (their points, in the configuration's units, and the swept values in SI), their colours as
 * palette indices, the legend, readout tool tips and whether the chart draws.
 * <p>
 * QtRocket's fixes, applied as tool fixes with OpenRocket's own code (README.md):
 * <ul>
 * <li>Bug 129: the sweep's total roll coefficient is the forcing less the damping. The probe makes the sweep
 * CAParameterSweep makes, line for line, with that sign (FixedSweep), and checks every other column, and the
 * minimum and maximum of every column, against OpenRocket's own sweep, bit for bit.</li>
 * <li>Bug 131 and its NaN case, and the infinite extremes: the configuration is a FixedConfiguration, whose
 * calculateAxisBounds() is QtRocket's: no start value for a row's minimum and maximum, a NaN extreme ignored, an
 * infinite one replaced by the column's smallest or largest finite value.</li>
 * </ul>
 * Where OpenRocket's own plot (its sweep and configuration) differs, the probe also prints its filled ranges and
 * whether its chart draws (JAVA-FILLED, JAVA-DRAW).
 * <p>
 * Output: one record per line, its fields separated by tabs, a field's backslash, tab, line feed and carriage return
 * escaped as \\, \t, \n and \r; doubles with Double.toHexString. gen_ca_plots.py turns it into
 * tests/data/goldens/plots/ca-plots.json.
 * <p>
 * Arguments: the examples, each as {@code <golden input name>=<file>}, in the order of the goldens' manifest. System
 * properties: qtrocket.repo (the QtRocket checkout: data/motors/initial_motors.db and data/components are read).
 */
public class CAPlotsProbe {

	/** The component analysis goldens' fixed conditions (tools/openrocket-analysis' ComponentAnalysisGoldens). */
	static final double THETA = Math.toRadians(30);
	static final double AOA = Math.toRadians(5);
	static final double MACH = 0.8;
	static final double ROLL_RATE = Math.toRadians(60);

	/** The relative change of a tool tip's value within which its text must not change (else it is "risky"). */
	static final double TOOLTIP_MARGIN = 1e-11;

	/** A row: its type, its unit (null: the default), its axis (-1 automatic) and how many components to choose. */
	record RowSpec(CADataType type, String unit, int axis, int components) {
	}

	/** A plot: its sweep and its configuration (preset: the plot panel's preset, its components chosen). */
	record PlotSpec(String id, String sweep, CADomainDataType domain, double min, double max, double delta,
			String domainUnit, boolean preset, List<RowSpec> rows) {
	}

	static List<PlotSpec> plots() {
		CADomainDataType mach = CADomainDataType.MACH;
		CADomainDataType aoa = CADomainDataType.AOA;
		CADomainDataType roll = CADomainDataType.ROLL_RATE;
		return List.of(
				new PlotSpec("preset", "mach", mach, mach.getMin(), mach.getMax(), mach.getDelta(), null, true,
						List.of()),
				new PlotSpec("two-axes", "angle-of-attack", aoa, aoa.getMin(), aoa.getMax(), aoa.getDelta(), null,
						false,
						List.of(new RowSpec(CADataType.CP_X, "mm", 0, 3), new RowSpec(CADataType.CNa, null, 1, 3),
								new RowSpec(CADataType.PRESSURE_CD, null, -1, 1))),
				new PlotSpec("negative", "angle-of-attack", aoa, aoa.getMin(), aoa.getMax(), aoa.getDelta(), "rad",
						false, List.of(new RowSpec(CADataType.TOTAL_ROLL_COEFFICIENT, null, 0, 3))),
				new PlotSpec("roll-damping-over-mach", "mach-coarse", mach, 0.0, 2.0, 0.25, null, false,
						List.of(new RowSpec(CADataType.ROLL_DAMPING_COEFFICIENT, null, -1, 3))),
				new PlotSpec("roll-rate", "roll-rate", roll, roll.getMin(), roll.getMax(), roll.getDelta(), null,
						false, List.of(new RowSpec(CADataType.ROLL_FORCING_COEFFICIENT, null, 0, 3),
								new RowSpec(CADataType.TOTAL_ROLL_COEFFICIENT, null, 1, 1))));
	}

	public static void main(String[] args) throws Exception {
		DeterministicUuids.install();
		bootstrap();
		line("META", BuildProperties.getVersion(), System.getProperty("java.version"));
		line("CONDITIONS", THETA, AOA, MACH, ROLL_RATE);
		presets();
		for (String arg : args) {
			String[] parts = arg.split("=", 2);
			String name = parts[0];
			File file = new File(parts[1]);
			DeterministicUuids.reseed(name);
			OpenRocketDocument doc = new GeneralRocketLoader(file).load();
			Rocket rocket = doc.getRocket();
			AnalysisEnvironment.settle(rocket);
			line("INPUT", name, file.getName());
			for (PlotSpec spec : plots()) {
				plot(rocket, spec);
			}
		}
		line("END");
	}

	// ---------------------------------------------------------------------------------------------
	// Output

	static String escape(String s) {
		if (s == null) {
			return "\\0";
		}
		return s.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n").replace("\r", "\\r");
	}

	static void line(String tag, Object... fields) {
		StringBuilder sb = new StringBuilder(tag);
		for (Object f : fields) {
			sb.append('\t');
			if (f instanceof Double d) {
				sb.append(Double.toHexString(d));
			} else {
				sb.append(escape(f == null ? null : String.valueOf(f)));
			}
		}
		System.out.println(sb);
	}

	static String hexList(List<Double> values) {
		StringBuilder sb = new StringBuilder();
		for (Double v : values) {
			sb.append(sb.length() == 0 ? "" : ",").append(Double.toHexString(v));
		}
		return sb.toString();
	}

	// ---------------------------------------------------------------------------------------------
	// The presets

	static void presets() {
		CAPlotConfiguration[] presets = CAPlotConfiguration.DEFAULT_CONFIGURATIONS;
		for (int k = 0; k < presets.length; k++) {
			CAPlotConfiguration p = presets[k];
			line("PRESET", k, p.getName(), typeId(p.getDomainAxisType()), p.getDomainAxisUnit().getUnit());
			for (int i = 0; i < p.getDataCount(); i++) {
				line("PRESET-ROW", i, typeId(p.getType(i)), p.getUnit(i).getUnit(), p.getAxis(i),
						p.getComponents(i) == null ? "null" : String.valueOf(p.getComponents(i).size()));
			}
		}
	}

	/** QtRocket's CADataTypeId of a type. */
	static String typeId(CADataType type) {
		if (type == CADataType.CP_X) {
			return "CP_X";
		} else if (type == CADataType.CNa) {
			return "CNA";
		} else if (type == CADataType.PRESSURE_CD) {
			return "PRESSURE_CD";
		} else if (type == CADataType.BASE_CD) {
			return "BASE_CD";
		} else if (type == CADataType.FRICTION_CD) {
			return "FRICTION_CD";
		} else if (type == CADataType.PER_INSTANCE_CD) {
			return "PER_INSTANCE_CD";
		} else if (type == CADataType.TOTAL_CD) {
			return "TOTAL_CD";
		} else if (type == CADataType.ROLL_FORCING_COEFFICIENT) {
			return "ROLL_FORCING_COEFFICIENT";
		} else if (type == CADataType.ROLL_DAMPING_COEFFICIENT) {
			return "ROLL_DAMPING_COEFFICIENT";
		} else if (type == CADataType.TOTAL_ROLL_COEFFICIENT) {
			return "TOTAL_ROLL_COEFFICIENT";
		} else if (type == CADomainDataType.WIND_DIRECTION) {
			return "WIND_DIRECTION";
		} else if (type == CADomainDataType.AOA) {
			return "AOA";
		} else if (type == CADomainDataType.MACH) {
			return "MACH";
		} else if (type == CADomainDataType.ROLL_RATE) {
			return "ROLL_RATE";
		}
		throw new IllegalStateException("unknown type " + type);
	}

	// ---------------------------------------------------------------------------------------------
	// One plot

	static Unit unit(UnitGroup group, String symbol) {
		if (symbol == null) {
			return group.getDefaultUnit();
		}
		for (Unit u : group.getUnits()) {
			if (u.getUnit().equals(symbol)) {
				return u;
			}
		}
		throw new IllegalStateException("no unit " + symbol);
	}

	@SuppressWarnings("unchecked")
	static List<RocketComponent> retain(List<RocketComponent> selected, List<RocketComponent> componentsForType)
			throws Exception {
		Method retain = CAPlotTypeSelector.class.getDeclaredMethod("retainValidComponentsOrRocket", List.class,
				List.class);
		retain.setAccessible(true);
		return new ArrayList<>((List<RocketComponent>) retain.invoke(null, selected, componentsForType));
	}

	/** A configuration of @p spec: OpenRocket's own (CAPlotConfiguration) or QtRocket's (FixedConfiguration). */
	static CAPlotConfiguration configuration(Rocket rocket, PlotSpec spec, boolean fixed) throws Exception {
		CAPlotConfiguration config;
		if (spec.preset()) {
			CAPlotConfiguration preset = CAPlotConfiguration.DEFAULT_CONFIGURATIONS[0];
			config = fixed ? new FixedConfiguration(preset.getName(), (CADomainDataType) preset.getDomainAxisType())
					: new CAPlotConfiguration(preset.getName(), (CADomainDataType) preset.getDomainAxisType());
			config.setDomainAxisUnit(preset.getDomainAxisUnit());
			for (int i = 0; i < preset.getDataCount(); i++) {
				config.addPlotDataType(preset.getType(i), preset.getAxis(i));
				config.setPlotDataUnit(i, preset.getType(i).getUnitGroup().getDefaultUnit());
				config.setPlotDataComponents(i, preset.getComponents(i));
			}
		} else {
			String custom = Application.getTranslator().get("simplotpanel.CUSTOM");
			config = fixed ? new FixedConfiguration(custom, spec.domain())
					: new CAPlotConfiguration(custom, spec.domain());
			config.setDomainAxisUnit(unit(spec.domain().getUnitGroup(), spec.domainUnit()));
			for (int i = 0; i < spec.rows().size(); i++) {
				RowSpec row = spec.rows().get(i);
				if (row.axis() < 0) {
					config.addPlotDataType(row.type());
				} else {
					config.addPlotDataType(row.type(), row.axis());
				}
				config.setPlotDataUnit(i, unit(row.type().getUnitGroup(), row.unit()));
			}
		}
		// The row selectors: the first components offered, kept by retainValidComponentsOrRocket() (the preset's
		// none chosen: the rocket).
		for (int i = 0; i < config.getDataCount(); i++) {
			List<RocketComponent> offered = CADataType.calculateComponentsForType(rocket.getSelectedConfiguration(),
					config.getType(i));
			List<RocketComponent> chosen = spec.preset() ? null
					: new ArrayList<>(offered.subList(0, Math.min(spec.rows().get(i).components(), offered.size())));
			config.setPlotDataComponents(i, retain(chosen, offered));
		}
		return config;
	}

	static CAParameters parameters(Rocket rocket) {
		CAParameters parameters = new CAParameters(rocket, 0.0);
		parameters.setTheta(THETA);
		parameters.setAOA(AOA);
		parameters.setMach(MACH);
		parameters.setRollRate(ROLL_RATE);
		parameters.setThetaUnit(UnitGroup.UNITS_ANGLE.getDefaultUnit());
		parameters.setAOAUnit(UnitGroup.UNITS_ANGLE.getDefaultUnit());
		parameters.setMachUnit(UnitGroup.UNITS_COEFFICIENT.getDefaultUnit());
		parameters.setRollRateUnit(UnitGroup.UNITS_ROLL.getDefaultUnit());
		return parameters;
	}

	static void plot(Rocket rocket, PlotSpec spec) throws Exception {
		// OpenRocket's own sweep (bug 128: made right before it runs, from the parameters as they are) and QtRocket's
		// (bug 129), checked against each other.
		CAParameters parameters = parameters(rocket);
		CADataBranch javaBranch = new CAParameterSweep(parameters, new BarrowmanCalculator(), rocket)
				.sweep(spec.domain(), spec.min(), spec.max(), spec.delta(), parameterValue(parameters, spec.domain()));
		List<Double> domainValues = new ArrayList<>(javaBranch.getView(spec.domain()));
		CADataBranch branch = FixedSweep.sweep(rocket, parameters(rocket), spec.domain(), domainValues);
		FixedSweep.check(rocket, javaBranch, branch, spec.domain());

		CAPlotConfiguration config = configuration(rocket, spec, true);
		line("PLOT", spec.id(), spec.sweep(), typeId(spec.domain()), spec.min(), spec.max(), spec.delta(),
				domainValues.size(), config.getName(), config.getDomainAxisUnit().getUnit());
		line("SWEPT", hexList(domainValues));
		for (int i = 0; i < config.getDataCount(); i++) {
			List<Object> fields = new ArrayList<>(List.of(i, typeId(config.getType(i)), config.getUnit(i).getUnit(),
					config.getAxis(i)));
			for (RocketComponent c : config.getComponents(i)) {
				fields.add(AnalysisEnvironment.pathOf(c));
				fields.add(c.getName());
			}
			line("ROW", fields.toArray());
			extremes(config, i, branch);
		}

		CAPlotConfiguration auto = config.fillAutoAxes(branch);
		line("AUTO", axes(auto));
		CAPlot plot = new CAPlot(Application.getTranslator().get("CAPlotPanel.lbl.PlotTitle"), branch, config,
				List.of(branch), false);
		PlotConfiguration<?, ?> filled = plot.filledConfig;
		line("FILLED", axes(filled), filled.getAllAxes().get(0).getMinValue(),
				filled.getAllAxes().get(0).getMaxValue(), filled.getAllAxes().get(1).getMinValue(),
				filled.getAllAxes().get(1).getMaxValue());
		chart(plot, branch, config, domainValues);
		line("DRAW", draw(plot.getJFreeChart()));

		// OpenRocket's own plot: its sweep (bug 129) with its configuration (bug 131, the NaN and infinite extremes).
		CAPlotConfiguration javaConfig = configuration(rocket, spec, false);
		CAPlot javaPlot = new CAPlot(Application.getTranslator().get("CAPlotPanel.lbl.PlotTitle"), javaBranch,
				javaConfig, List.of(javaBranch), false);
		PlotConfiguration<?, ?> javaFilled = javaPlot.filledConfig;
		line("JAVA-FILLED", axes(javaFilled), javaFilled.getAllAxes().get(0).getMinValue(),
				javaFilled.getAllAxes().get(0).getMaxValue(), javaFilled.getAllAxes().get(1).getMinValue(),
				javaFilled.getAllAxes().get(1).getMaxValue());
		line("JAVA-DRAW", draw(javaPlot.getJFreeChart()));
	}

	static double parameterValue(CAParameters parameters, CADomainDataType type) {
		if (type == CADomainDataType.MACH) {
			return parameters.getMach();
		} else if (type == CADomainDataType.AOA) {
			return parameters.getAOA();
		} else if (type == CADomainDataType.ROLL_RATE) {
			return parameters.getRollRate();
		}
		return parameters.getTheta();
	}

	/**
	 * The extremes of row @p i's components in @p branch, and which of QtRocket's rules they meet: EXTREME with the
	 * component, its running minimum and maximum and the smallest and largest finite values of its column, all in SI.
	 */
	static void extremes(CAPlotConfiguration config, int i, CADataBranch branch) {
		CADataType type = config.getType(i);
		for (RocketComponent c : config.getComponents(i)) {
			double finiteMin = Double.NaN;
			double finiteMax = Double.NaN;
			for (double v : branch.get(type, c)) {
				if (Double.isFinite(v)) {
					finiteMin = Double.isNaN(finiteMin) ? v : Math.min(finiteMin, v);
					finiteMax = Double.isNaN(finiteMax) ? v : Math.max(finiteMax, v);
				}
			}
			line("EXTREME", i, AnalysisEnvironment.pathOf(c), branch.getMinimum(type, c), branch.getMaximum(type, c),
					finiteMin, finiteMax);
		}
	}

	static String axes(PlotConfiguration<?, ?> c) {
		StringBuilder sb = new StringBuilder();
		for (int i = 0; i < c.getDataCount(); i++) {
			sb.append(i == 0 ? "" : ",").append(c.getAxis(i));
		}
		return sb.toString();
	}

	/** Draws @p chart into an image: "ok", or the message of what it threw. */
	static String draw(JFreeChart chart) {
		try {
			BufferedImage image = new BufferedImage(600, 400, BufferedImage.TYPE_INT_ARGB);
			Graphics2D g = image.createGraphics();
			chart.draw(g, new Rectangle2D.Double(0, 0, 600, 400));
			g.dispose();
			return "ok";
		} catch (RuntimeException e) {
			return e.getClass().getSimpleName() + ": " + e.getMessage();
		}
	}

	// ---------------------------------------------------------------------------------------------
	// The chart

	static void chart(CAPlot plot, CADataBranch branch, CAPlotConfiguration config, List<Double> domainValues)
			throws Exception {
		JFreeChart chart = plot.getJFreeChart();
		XYPlot xy = chart.getXYPlot();
		ValueAxis domain = xy.getDomainAxis();
		line("TITLE", chart.getTitle().getText(), ((TextTitle) chart.getSubtitle(0)).getText());
		line("DOMAIN", domain.getLabel(), domain.getLowerBound(), domain.getUpperBound());
		Unit domainUnit = plot.filledConfig.getDomainAxisUnit();
		List<Double> x = new ArrayList<>();
		for (double v : domainValues) {
			x.add(domainUnit.toUnit(v));
		}
		line("X", hexList(x));
		int offset = 0;
		for (int a = 0; a < plot.data.length; a++) {
			XYSeriesCollection col = plot.data[a];
			ValueAxis ra = col.getSeriesCount() > 0 ? xy.getRangeAxis(a) : null;
			line("Y-AXIS", a, col.getSeriesCount(), ra == null ? "-" : ra.getLabel(),
					ra == null ? Double.NaN : ra.getLowerBound(), ra == null ? Double.NaN : ra.getUpperBound());
			XYItemRenderer r = col.getSeriesCount() > 0 ? xy.getRenderer(a) : null;
			for (int s = 0; s < col.getSeriesCount(); s++) {
				Plot.MetadataXYSeries ser = (Plot.MetadataXYSeries) col.getSeries(s);
				int row = ser.getDataIdx();
				String legendKey = String.valueOf(ser.getLegendKey());
				int componentIndex = Integer.parseInt(legendKey.substring(legendKey.indexOf(':') + 1));
				RocketComponent component = config.getComponents(row).get(componentIndex);
				int colorIndex = offset + s;
				Color paint = (Color) r.getSeriesPaint(s);
				if (!Util.getPlotColor(colorIndex).equals(paint) || config.getPlotDataColor(row) != null) {
					throw new IllegalStateException("series " + (offset + s) + " is not in palette colour " + colorIndex);
				}
				List<Double> sx = new ArrayList<>();
				List<Double> sy = new ArrayList<>();
				for (int i = 0; i < ser.getItemCount(); i++) {
					sx.add(ser.getX(i).doubleValue());
					sy.add(ser.getY(i).doubleValue());
				}
				if (!sx.equals(x)) {
					throw new IllegalStateException("series " + (offset + s) + " is not over the domain's values");
				}
				line("SERIES", offset + s, a, ser.getDescription(), legendKey, row, componentIndex,
						AnalysisEnvironment.pathOf(component), ser.getUnit(), colorIndex, ser.getItemCount());
				line("Y", hexList(sy));
				line("RAW", hexList(branch.get(config.getType(row), component)));
			}
			if (r != null) {
				XYToolTipGenerator tg = r.getDefaultToolTipGenerator();
				for (int s = 0; s < col.getSeriesCount(); s++) {
					Plot.MetadataXYSeries ser = (Plot.MetadataXYSeries) col.getSeries(s);
					int n = ser.getItemCount();
					for (int item : new int[] { 0, n / 2, n - 1 }) {
						double vx = ser.getX(item).doubleValue();
						double vy = ser.getY(item).doubleValue();
						boolean risky = risky(vx) || risky(vy);
						line("TOOLTIP", offset + s, item, tg.generateToolTip(col, s, item), risky ? "risky" : "-");
					}
				}
			}
			offset += col.getSeriesCount();
		}
		LegendItemCollection li = plot.legendItems.getLegendItems();
		List<Object> legend = new ArrayList<>();
		for (int i = 0; i < li.getItemCount(); i++) {
			LegendItem item = li.get(i);
			legend.add(item.getLabel());
			legend.add(String.valueOf(item.getSeriesKey()));
		}
		line("LEGEND", legend.toArray());
	}

	/**
	 * Whether the text DecimalFormatter.df(v, 2, false) gives @p v could differ for a value computed within a relative
	 * TOOLTIP_MARGIN of it (QtRocket's sweep is within about 1e-14 of OpenRocket's: a rounding tie at the last decimal
	 * shown), or could depend on the libm (SimulationPlotsProbe.risky(): the digits of a value below 0.1 are counted
	 * with Math.floor(Math.log10(1 / v))).
	 */
	static boolean risky(double v) {
		if (!Double.isFinite(v)) {
			return false;
		}
		String text = DecimalFormatter.df(v, 2, false).format(v);
		for (double w : new double[] { v * (1 + TOOLTIP_MARGIN), v * (1 - TOOLTIP_MARGIN) }) {
			if (!DecimalFormatter.df(w, 2, false).format(w).equals(text)) {
				return true;
			}
		}
		double a = Math.abs(v);
		if (!(a < 0.1 && a > 0)) {
			return false;
		}
		double l = Math.log10(1 / a);
		if (Math.abs(l - Math.rint(l)) >= 1e-12) {
			return false;
		}
		int k = (int) Math.rint(l);
		String below = new java.text.DecimalFormat("#." + "#".repeat(k + 1)).format(v);
		String above = new java.text.DecimalFormat("#." + "#".repeat(k + 2)).format(v);
		return !below.equals(above);
	}

	// ---------------------------------------------------------------------------------------------
	// Bug 129's fix: the sweep with the total roll coefficient as the forcing less the damping

	static final class FixedSweep {
		private FixedSweep() {
		}

		/**
		 * CAParameterSweep.sweep() over @p values, line for line (its createFlightConditions(), addDomainData(),
		 * addComponentData(), addStabilityData(), addDragData() and addRollData()), with the total roll coefficient
		 * written as the forcing less the damping (CAParameterSweep.java:154 and :192 add them: bug 129).
		 */
		static CADataBranch sweep(Rocket rocket, CAParameters parameters, CADomainDataType sweepParameter,
				List<Double> values) {
			BarrowmanCalculator calculator = new BarrowmanCalculator();
			CADataBranch dataBranch = new CADataBranch("Parameter Sweep");
			dataBranch.addType(sweepParameter);
			for (Double value : values) {
				setParameterValue(parameters, sweepParameter, value);
				FlightConditions conditions = new FlightConditions(rocket.getSelectedConfiguration());
				conditions.setAOA(parameters.getAOA());
				conditions.setTheta(parameters.getTheta());
				conditions.setMach(parameters.getMach());
				conditions.setRollRate(parameters.getRollRate());
				Map<RocketComponent, AerodynamicForces> aeroData = calculator
						.getForceAnalysis(rocket.getSelectedConfiguration(), conditions, new WarningSet());

				dataBranch.addPoint();
				dataBranch.setDomainValue(sweepParameter, value);
				addComponentData(dataBranch, aeroData);
				addStabilityData(rocket, dataBranch, aeroData);
				addDragData(rocket, dataBranch, aeroData);
				addRollData(rocket, dataBranch, aeroData);
			}
			return dataBranch;
		}

		static void setParameterValue(CAParameters parameters, CADomainDataType parameterType, double value) {
			if (parameterType.equals(CADomainDataType.MACH)) {
				parameters.setMach(value);
			} else if (parameterType.equals(CADomainDataType.AOA)) {
				parameters.setAOA(value);
			} else if (parameterType.equals(CADomainDataType.ROLL_RATE)) {
				parameters.setRollRate(value);
			} else if (parameterType.equals(CADomainDataType.WIND_DIRECTION)) {
				parameters.setTheta(value);
			} else {
				throw new IllegalArgumentException("Unsupported parameter type: " + parameterType);
			}
		}

		static void addComponentData(CADataBranch dataBranch, Map<RocketComponent, AerodynamicForces> aeroData) {
			for (Map.Entry<RocketComponent, AerodynamicForces> entry : aeroData.entrySet()) {
				RocketComponent component = entry.getKey();
				AerodynamicForces forces = entry.getValue();

				if (forces == null) {
					dataBranch.setValue(CADataType.CP_X, component, 0.0);
					dataBranch.setValue(CADataType.CNa, component, 0.0);
					continue;
				}

				if (forces.getCP() != null) {
					double cpx = (component instanceof Rocket && forces.getCP().getWeight() < MathUtil.EPSILON)
							? Double.NaN : forces.getCP().getX();
					dataBranch.setValue(CADataType.CP_X, component, cpx);
					dataBranch.setValue(CADataType.CNa, component, forces.getCP().getWeight());
				}

				if (!Double.isNaN(forces.getCD())) {
					dataBranch.setValue(CADataType.PRESSURE_CD, component, forces.getPressureCD());
					dataBranch.setValue(CADataType.BASE_CD, component, forces.getBaseCD());
					dataBranch.setValue(CADataType.FRICTION_CD, component, forces.getFrictionCD());
					dataBranch.setValue(CADataType.PER_INSTANCE_CD, component, forces.getCD());
					dataBranch.setValue(CADataType.TOTAL_CD, component, forces.getCDTotal());
				}

				if (component instanceof FinSet || component instanceof ComponentAssembly) {
					dataBranch.setValue(CADataType.ROLL_FORCING_COEFFICIENT, component, forces.getCrollForce());
					dataBranch.setValue(CADataType.ROLL_DAMPING_COEFFICIENT, component, forces.getCrollDamp());
					// Bug 129: the forcing less the damping.
					dataBranch.setValue(CADataType.TOTAL_ROLL_COEFFICIENT, component,
							forces.getCrollForce() - forces.getCrollDamp());
				}
			}
		}

		static void addStabilityData(Rocket rocket, CADataBranch dataBranch,
				Map<RocketComponent, AerodynamicForces> aeroData) {
			AerodynamicForces totalForces = aeroData.get(rocket);
			if (totalForces != null && totalForces.getCP() != null) {
				dataBranch.setValue(CADataType.CP_X, rocket, totalForces.getCP().getX());
				dataBranch.setValue(CADataType.CNa, rocket, totalForces.getCP().getWeight());
			}
		}

		static void addDragData(Rocket rocket, CADataBranch dataBranch,
				Map<RocketComponent, AerodynamicForces> aeroData) {
			AerodynamicForces totalForces = aeroData.get(rocket);
			if (totalForces != null) {
				dataBranch.setValue(CADataType.PRESSURE_CD, rocket, totalForces.getPressureCD());
				dataBranch.setValue(CADataType.BASE_CD, rocket, totalForces.getBaseCD());
				dataBranch.setValue(CADataType.FRICTION_CD, rocket, totalForces.getFrictionCD());
				dataBranch.setValue(CADataType.PER_INSTANCE_CD, rocket, totalForces.getCD());
				dataBranch.setValue(CADataType.TOTAL_CD, rocket, totalForces.getCDTotal());
			}
		}

		static void addRollData(Rocket rocket, CADataBranch dataBranch,
				Map<RocketComponent, AerodynamicForces> aeroData) {
			double totalRollForce = 0;
			double totalRollDamping = 0;

			for (Map.Entry<RocketComponent, AerodynamicForces> entry : aeroData.entrySet()) {
				if (entry.getKey() instanceof FinSet) {
					AerodynamicForces forces = entry.getValue();
					totalRollForce += forces.getCrollForce();
					totalRollDamping += forces.getCrollDamp();
				}
			}

			dataBranch.setValue(CADataType.ROLL_FORCING_COEFFICIENT, rocket, totalRollForce);
			dataBranch.setValue(CADataType.ROLL_DAMPING_COEFFICIENT, rocket, totalRollDamping);
			// Bug 129: the forcing less the damping.
			dataBranch.setValue(CADataType.TOTAL_ROLL_COEFFICIENT, rocket, totalRollForce - totalRollDamping);
		}

		/**
		 * Checks @p fixed against OpenRocket's own sweep @p java: the same domain values, and every column of every
		 * component the same, values, minimum and maximum, bit for bit, except the total roll coefficient, which must
		 * be the forcing less the damping where OpenRocket's is the forcing plus the damping.
		 */
		static void check(Rocket rocket, CADataBranch java, CADataBranch fixed, CADomainDataType domain) {
			same("the domain", java.getView(domain), fixed.getView(domain));
			for (RocketComponent c : AnalysisEnvironment.components(rocket)) {
				for (CADataType type : CADataType.ALL_TYPES) {
					List<Double> javaValues = java.getClone(type, c);
					List<Double> fixedValues = fixed.getClone(type, c);
					if ((javaValues == null) != (fixedValues == null)) {
						throw new IllegalStateException("the column " + type + " of " + c.getName());
					}
					if (javaValues == null) {
						continue;
					}
					String what = type + " of " + c.getName();
					if (type != CADataType.TOTAL_ROLL_COEFFICIENT) {
						same(what, javaValues, fixedValues);
						same(what + " (minimum)", List.of(java.getMinimum(type, c)), List.of(fixed.getMinimum(type, c)));
						same(what + " (maximum)", List.of(java.getMaximum(type, c)), List.of(fixed.getMaximum(type, c)));
						continue;
					}
					List<Double> forcing = fixed.getClone(CADataType.ROLL_FORCING_COEFFICIENT, c);
					List<Double> damping = fixed.getClone(CADataType.ROLL_DAMPING_COEFFICIENT, c);
					List<Double> plus = new ArrayList<>();
					List<Double> minus = new ArrayList<>();
					for (int i = 0; i < forcing.size(); i++) {
						plus.add(forcing.get(i) + damping.get(i));
						minus.add(forcing.get(i) - damping.get(i));
					}
					same(what + " (OpenRocket's sum)", plus, javaValues);
					same(what + " (the difference)", minus, fixedValues);
				}
			}
		}

		static void same(String what, List<Double> expected, List<Double> actual) {
			if (expected.size() != actual.size()) {
				throw new IllegalStateException(what + ": " + expected.size() + " values, " + actual.size());
			}
			for (int i = 0; i < expected.size(); i++) {
				if (Double.compare(expected.get(i), actual.get(i)) != 0) {
					throw new IllegalStateException(what + "[" + i + "]: " + expected.get(i) + " against "
							+ actual.get(i));
				}
			}
		}
	}

	// ---------------------------------------------------------------------------------------------
	// Bug 131's fix, its NaN case and the infinite extremes

	/**
	 * A CAPlotConfiguration whose calculateAxisBounds() is QtRocket's (plot/CAPlotConfiguration.cpp): a row's
	 * minimum and maximum start with no value (Java: Double.MAX_VALUE and Double.MIN_VALUE, bug 131), a NaN extreme of
	 * a component is ignored (bug 131's NaN case, as M4's bug 46), and an infinite one is replaced by the smallest
	 * (largest) finite value of the component's column, or ignored when it has none (JFreeChart cannot draw an axis
	 * with an infinite bound). Otherwise CAPlotConfiguration.calculateAxisBounds(), line for line. Its clones
	 * (Object.clone() keeps the class: fillAutoAxes()'s candidates, Plot's filled configuration) fit their axes the
	 * same way.
	 */
	static final class FixedConfiguration extends CAPlotConfiguration {
		FixedConfiguration(String name, CADomainDataType domainType) {
			super(name, domainType);
		}

		@Override
		protected void calculateAxisBounds(List<CADataBranch> data) {
			int length = plotDataTypes.size();
			for (int i = 0; i < length; i++) {
				CADataType type = plotDataTypes.get(i);
				Unit unit = plotDataUnits.get(i);
				int index = plotDataAxes.get(i);
				if (index < 0) {
					throw new IllegalStateException("fitAxes called with auto-selected axis");
				}
				Axis axis = allAxes.get(index);

				double min = Double.NaN;
				double max = Double.NaN;
				List<RocketComponent> components = getComponents(i);
				if (components != null) {
					for (RocketComponent c : components) {
						List<Double> values = data.get(0).get(type, c);
						min = combinedMinimum(min, unit.toUnit(drawable(data.get(0).getMinimum(type, c), values, true)));
						max = combinedMaximum(max, unit.toUnit(drawable(data.get(0).getMaximum(type, c), values, false)));
					}
				}

				for (int j = 1; j < data.size(); j++) {
					// Ignore empty data
					if (data.get(j).getLength() == 0) {
						continue;
					}
					List<Double> values = data.get(j).get(type);
					if (values == null) {
						values = List.of();
					}
					min = combinedMinimum(min, unit.toUnit(drawable(data.get(j).getMinimum(type), values, true)));
					max = combinedMaximum(max, unit.toUnit(drawable(data.get(j).getMaximum(type), values, false)));
				}

				axis.addBound(min);
				axis.addBound(max);
			}
		}

		/** The running extreme, or, when it is infinite, the column's smallest (largest) finite value (NaN: none). */
		static double drawable(double extreme, List<Double> values, boolean minimum) {
			if (!Double.isInfinite(extreme)) {
				return extreme;
			}
			double result = Double.NaN;
			for (double v : values) {
				if (!Double.isFinite(v)) {
					continue;
				}
				result = Double.isNaN(result) ? v : (minimum ? Math.min(result, v) : Math.max(result, v));
			}
			return result;
		}

		static double combinedMinimum(double current, double value) {
			if (Double.isNaN(value)) {
				return current;
			}
			if (Double.isNaN(current)) {
				return value;
			}
			return Math.min(current, value);
		}

		static double combinedMaximum(double current, double value) {
			if (Double.isNaN(value)) {
				return current;
			}
			if (Double.isNaN(current)) {
				return value;
			}
			return Math.max(current, value);
		}
	}

	// ---------------------------------------------------------------------------------------------
	// The environment

	/**
	 * tools/openrocket-analysis' AnalysisEnvironment.bootstrap() (the goldens' harness: the core's ServicesForTesting,
	 * the bundled component presets and motor database) with SwingPreferences, which Plot needs.
	 */
	static void bootstrap() throws Exception {
		Path repo = Path.of(System.getProperty("qtrocket.repo"));
		AbstractModule swingPrefs = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
			}
		};
		Application.setInjector(
				Guice.createInjector(Modules.override(new ServicesForTesting()).with(swingPrefs), new PluginModule()));

		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		OpenRocketComponentLoader presetLoader = new OpenRocketComponentLoader();
		for (Map.Entry<String, Path> entry : presetFiles(repo.resolve("data/components")).entrySet()) {
			try (InputStream is = Files.newInputStream(entry.getValue())) {
				List<ComponentPreset> loaded = new ArrayList<>(
						presetLoader.load(is, entry.getValue().getFileName().toString()));
				presets.addAll(loaded);
			}
		}

		Path dbCopy = Files.createTempFile("probe-motors", ".db");
		Files.copy(repo.resolve("data/motors/initial_motors.db"), dbCopy, StandardCopyOption.REPLACE_EXISTING);
		dbCopy.toFile().deleteOnExit();
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase.readDatabase(dbCopy.toFile())) {
			motors.addMotor(motor);
		}

		AbstractModule dbOverrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(
				Guice.createInjector(Modules.override(new ServicesForTesting()).with(dbOverrides), new PluginModule()));
	}

	/** The .orc files under @p components, by their path relative to it, sorted (AnalysisEnvironment's). */
	static Map<String, Path> presetFiles(Path components) throws IOException {
		TreeMap<String, Path> files = new TreeMap<>();
		try (Stream<Path> walk = Files.walk(components)) {
			walk.filter(p -> Files.isRegularFile(p)
					&& p.getFileName().toString().toLowerCase(Locale.ROOT).endsWith(".orc"))
					.forEach(p -> files.put(components.relativize(p).toString().replace('\\', '/'), p));
		}
		return files;
	}
}
