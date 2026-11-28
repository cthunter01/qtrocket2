package probe;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;
import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.aerodynamics.BarrowmanCalculator;
import info.openrocket.core.aerodynamics.FlightConditions;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.logging.WarningSet;
import info.openrocket.core.masscalc.MassCalculator;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.EllipticalFinSet;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.FlightConfiguration;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.Coordinate;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.core.util.MathUtil;
import info.openrocket.core.util.TestRockets;
import info.openrocket.core.util.Transformation;
import info.openrocket.swing.gui.figureelements.RocketInfo;
import info.openrocket.swing.gui.figureelements.RocketInfoContextHelper;
import info.openrocket.swing.gui.scalefigure.RocketFigure;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.scalefigure.caliper.CaliperManager;
import info.openrocket.swing.gui.scalefigure.caliper.snap.CaliperSnapRegistry;
import info.openrocket.swing.gui.scalefigure.caliper.snap.CaliperSnapTarget;
import info.openrocket.swing.gui.scalefigure.caliper.snap.TransitionSnapProvider;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;

import java.awt.Dimension;
import java.awt.Graphics2D;
import java.awt.Point;
import java.awt.geom.AffineTransform;
import java.awt.geom.Point2D;
import java.awt.image.BufferedImage;
import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.function.Function;

/**
 * The family "calipers" (Milestone 5, run 1, part N2; from the M5 calipers scout's CaliperSnapProbe): the snap
 * targets of the design view's calipers, as OpenRocket's CaliperManager.updateSnapTargets() collects them through
 * the CaliperSnapRegistry's providers over RocketFigure.getComponentTransformations(), for designs of data/examples
 * and of TestRockets in the three 2D views, both caliper modes and two rotations; with what CaliperManager's two
 * searches find at each target, and QtRocket's fixes of OpenRocket's bugs 86 and 87 computed here by their rules.
 * <p>
 * Each scenario loads (or builds) its design afresh, settles it as the golden harness does, makes a RocketFigure of
 * it in the view and rotation, fitted to 1000 x 700 and painted once (the projection is made at paint time), and a
 * CaliperManager over it with the CG and CP that RocketPanel.updateExtras() gives it (read from a RocketPanel over
 * the design, with its figure in the view and rotation, and checked against the same computation made here), its
 * state loaded for the view and enabled. Then, for each mode, enterSnapMode(1) makes OpenRocket's own list of
 * targets, in the iteration order of RocketFigure's HashMap keyed by component (README.md, "Reproducibility"),
 * which the probe sorts stably by the component's tree index (the CG and CP, the rocket's, last): QtRocket's tree
 * order (U-M5-7 (10)), since every component's targets are one run of the list, in their instances' and the
 * provider's order.
 * <p>
 * QtRocket's list, the "fixed" one, is the same collection with two of OpenRocket's bugs fixed:
 * <ul>
 * <li>bug 86 (TransitionSnapProvider.java:82-230): the provider transforms (x, +-r, 0) through the instance's
 * transformation, whose rotations (the figure's, a pod or booster set's angle) shorten r to r cos(angle), down to 0
 * in the top view; fixed, the end and shoulder points are the transformed axis point (x, 0, 0) with r added to its
 * y, where TransitionShapes draws the outline. The probe runs OpenRocket's own TransitionSnapProvider with a
 * transformation that applies that rule (AxisOutlineTransformation);</li>
 * <li>bug 87 (FinSetSnapProvider.java:101-114): the elliptical fin set's "Fin top" is the transformed point of the
 * greatest transformed y, the root for fins that do not point up; fixed, it is the transformed point at the index of
 * the greatest y of the untransformed fin points (the first of equal ones).</li>
 * </ul>
 * Both lists are sorted alike and pair up target for target (the same component, orientation and description); a
 * target the fixes change is printed with OpenRocket's own coordinates after the fixed ones, and its bug number.
 * <p>
 * Then, at each target of the fixed list, CaliperManager's own searches over that list (put into its
 * currentSnapTargets by reflection, so that ties go to the first in tree order as QtRocket's go): the target
 * findNearestSnapTarget() finds at the target's anchor pixel (the projection of its position, rounded down; the snap
 * mode's 2D search within 8 px), and the one findNearestSnapTargetForCaliper() (private: by reflection) finds for a
 * caliper of the mode dragged to the model point under that pixel (the drag's 1D search within 20 px). The model
 * point is what the test computes from the pixel, (px - originX) / scale and (py - originY) / -scale: the probe
 * checks that it is RocketFigure.screenToModel()'s to the last bit.
 * <p>
 * Lines (tab-separated; doubles as Java 17's Double.toString, NaN as "NaN"):
 * <pre>
 * D source name                          a design: "example" (a file of EXAMPLEDIR) or "testrocket" (a maker)
 * C index class                          its components in tree order (the rocket first), by simple class name
 * S view rotation                        a scenario: SideView, TopView or BackView; the figure's rotation
 * F scale originX originY width height   the figure: getAbsoluteScale(), getSubjectOrigin(), its size
 * K cgX cgY cpX cpY                      the CG and CP the calipers get (NaN for none)
 * I mode position1 position2 distance text   the calipers' initial positions in the mode, the distance model's
 *                                        value and its text in its unit (the distance field's)
 * B modes...                             a block of targets, for the modes named (one, or both when their lists
 *                                        are the same, as in the back view)
 * T tree orientation description coordinates pixelX pixelY searches [bug openrocketCoordinates]
 *                                        a target: its component's tree index (the rocket's for the CG and CP),
 *                                        VERTICAL, HORIZONTAL or BOTH, its description, x,y,z of a point or
 *                                        x,y,z,x,y,z of a line (start, end), its anchor pixel, and per mode of the
 *                                        block "nearest,drag" (the two searches' answers: target indices in the
 *                                        block, -1 for none) joined by ";"
 * E                                      the end of a scenario
 * </pre>
 * usage: CaliperSnapProbe EXAMPLEDIR
 */
public class CaliperSnapProbe {

	private static final RocketPanel.VIEW_TYPE SIDE = RocketPanel.VIEW_TYPE.SideView;
	private static final RocketPanel.VIEW_TYPE TOP = RocketPanel.VIEW_TYPE.TopView;
	private static final RocketPanel.VIEW_TYPE BACK = RocketPanel.VIEW_TYPE.BackView;
	private static final double ROTATED = Math.PI / 6;

	/** A scenario: a view and a rotation. */
	record Scenario(RocketPanel.VIEW_TYPE view, double rotation) {
	}

	/** A design and its scenarios. */
	record Design(String source, String name, List<Scenario> scenarios) {
	}

	/** The designs, in the order of the table. */
	static List<Design> designs(File examples) {
		String[] names = examples.list((d, n) -> n.endsWith(".ork"));
		java.util.Arrays.sort(names);
		// The top view, where bug 86 collapses every nose cone's targets onto the axis: a plain design, the
		// elliptical fins at 120 and 240 degrees (bug 87), the boosters and the pods at angles.
		List<String> top = List.of("A simple model rocket.ork", "Clustered motors.ork", "Parallel booster staging.ork",
				"Pods--airframes and winglets.ork");
		// Rotated by 30 degrees: the transitions (bug 86), the rail button and the pods follow the rotation.
		List<String> rotated = List.of("A simple model rocket.ork", "Chute release.ork",
				"Pods--airframes and winglets.ork");
		List<Design> designs = new ArrayList<>();
		for (String name : names) {
			List<Scenario> scenarios = new ArrayList<>();
			scenarios.add(new Scenario(SIDE, 0.0));
			if (top.contains(name)) {
				scenarios.add(new Scenario(TOP, 0.0));
			}
			scenarios.add(new Scenario(BACK, 0.0));
			if (rotated.contains(name)) {
				scenarios.add(new Scenario(SIDE, ROTATED));
				scenarios.add(new Scenario(BACK, ROTATED));
			}
			designs.add(new Design("example", name, scenarios));
		}
		// No example has a body transition: makeBeta's boattail, makeFalcon9Heavy's payload fairing and its
		// boosters' nose cones at angles.
		designs.add(new Design("testrocket", "makeBeta",
				List.of(new Scenario(SIDE, 0.0), new Scenario(TOP, 0.0), new Scenario(BACK, 0.0))));
		designs.add(new Design("testrocket", "makeFalcon9Heavy",
				List.of(new Scenario(SIDE, 0.0), new Scenario(BACK, 0.0), new Scenario(SIDE, ROTATED))));
		return designs;
	}

	public static void main(String[] args) {
		// The RocketPanels leave Swing's threads running: the probe ends the JVM itself, also when it fails.
		int status = 0;
		try {
			run(args);
		} catch (Throwable e) {
			e.printStackTrace();
			status = 1;
		}
		System.out.flush();
		System.exit(status);
	}

	static void run(String[] args) throws Exception {
		// The RocketPanels that give the CG and CP make no 3D figure.
		System.setProperty("openrocket.3d.disable", "true");
		bootstrap();
		UITheme.Themes.LIGHT.applyTheme();
		// Nor do they run the design's flight in the background (updateExtras()).
		((SwingPreferences) Application.getPreferences()).setComputeFlightInBackground(false);
		File examples = new File(args[0]);
		for (Design design : designs(examples)) {
			System.out.println("D\t" + design.source() + "\t" + design.name());
			boolean first = true;
			for (Scenario scenario : design.scenarios()) {
				DeterministicUuids.reseed(design.source() + " " + design.name() + " " + scenario.view() + " "
						+ scenario.rotation());
				OpenRocketDocument document = load(examples, design);
				if (first) {
					List<RocketComponent> order = treeOrder(document.getRocket());
					for (int i = 0; i < order.size(); i++) {
						System.out.println("C\t" + i + "\t" + order.get(i).getClass().getSimpleName());
					}
					first = false;
				}
				scenario(document, scenario.view(), scenario.rotation());
			}
		}
	}

	static OpenRocketDocument load(File examples, Design design) throws Exception {
		OpenRocketDocument document;
		if (design.source().equals("example")) {
			document = new GeneralRocketLoader(new File(examples, design.name())).load();
		} else {
			Rocket rocket = (Rocket) TestRockets.class.getMethod(design.name()).invoke(null);
			document = OpenRocketDocumentFactory.createDocumentFromRocket(rocket);
		}
		settle(document.getRocket());
		return document;
	}

	static String number(double v) {
		return Double.toString(v);
	}

	static String coordinates(CaliperSnapTarget t) {
		if (t.getType() == CaliperSnapTarget.SnapType.POINT) {
			return xyz(t.getPosition());
		}
		return xyz(t.getLineStart()) + "," + xyz(t.getLineEnd());
	}

	static String xyz(Coordinate c) {
		return number(c.getX()) + "," + number(c.getY()) + "," + number(c.getZ());
	}

	static List<RocketComponent> treeOrder(Rocket rocket) {
		List<RocketComponent> order = new ArrayList<>();
		for (RocketComponent c : rocket) {
			order.add(c);
		}
		return order;
	}

	static int treeIndex(List<RocketComponent> order, RocketComponent c) {
		for (int i = 0; i < order.size(); i++) {
			if (order.get(i) == c) {
				return i;
			}
		}
		throw new IllegalStateException("not in the tree: " + c);
	}

	/** The sort key of a target: its component's tree index, the CG and CP (the rocket's) after every component. */
	static int key(List<RocketComponent> order, CaliperSnapTarget t) {
		String d = t.getDescription();
		if (t.getComponent() instanceof Rocket && "Center of Gravity".equals(d)) {
			return Integer.MAX_VALUE - 1;
		}
		if (t.getComponent() instanceof Rocket && "Center of Pressure".equals(d)) {
			return Integer.MAX_VALUE;
		}
		return treeIndex(order, t.getComponent());
	}

	static List<CaliperSnapTarget> sorted(List<RocketComponent> order, List<CaliperSnapTarget> targets) {
		List<CaliperSnapTarget> list = new ArrayList<>(targets);
		// List.sort is stable: a component's targets keep their order.
		list.sort((a, b) -> Integer.compare(key(order, a), key(order, b)));
		return list;
	}

	/**
	 * The transformation of QtRocket's fix of bug 86: a point (x, y, z) of the transition's frame (z is 0 wherever
	 * TransitionSnapProvider transforms one) is the instance's transformation of the axis point (x, 0, 0) with y
	 * added to its y, where Java takes the transformation of (x, y, 0) itself.
	 */
	static final class AxisOutlineTransformation extends Transformation {
		private final Transformation base;

		AxisOutlineTransformation(Transformation base) {
			super(0, 0, 0);
			this.base = base;
		}

		@Override
		public CoordinateIF transform(CoordinateIF orig) {
			if (orig.getZ() != 0) {
				throw new IllegalStateException("TransitionSnapProvider transformed a point off the plane z = 0");
			}
			CoordinateIF center = base.transform(new Coordinate(orig.getX(), 0, 0));
			if (orig.getY() == 0) {
				return center;
			}
			return new Coordinate(center.getX(), center.getY() + orig.getY(), center.getZ());
		}
	}

	/** QtRocket's targets of a component's instance: OpenRocket's, with bugs 86 and 87 fixed. */
	static List<CaliperSnapTarget> fixedTargets(RocketComponent component, RocketPanel.VIEW_TYPE view,
			CaliperManager.CaliperMode mode, Transformation transform) {
		if (component instanceof Transition) {
			return new TransitionSnapProvider().getSnapTargets(component, view, mode,
					new AxisOutlineTransformation(transform));
		}
		List<CaliperSnapTarget> targets = CaliperSnapRegistry.getInstance().getSnapTargets(component, view, mode,
				transform);
		if (component instanceof EllipticalFinSet fins && view != BACK) {
			// As FinSetSnapProvider transforms the points; then the point at the greatest untransformed y.
			CoordinateIF[] points = fins.getFinPoints();
			int tip = 0;
			for (int i = 1; i < points.length; i++) {
				if (points[i].getY() > points[tip].getY()) {
					tip = i;
				}
			}
			CoordinateIF[] transformed = transform.applyTransformation(fins.getCantRotation())
					.transform(fins.getFinPoints());
			CoordinateIF t = transformed[tip];
			for (int i = 0; i < targets.size(); i++) {
				if (targets.get(i).getDescription().equals("Fin top")) {
					targets.set(i, new CaliperSnapTarget(new Coordinate(t.getX(), t.getY(), t.getZ()),
							CaliperManager.CaliperMode.BOTH, fins, "Fin top"));
				}
			}
		}
		return targets;
	}

	/**
	 * QtRocket's list in OpenRocket's collection order: updateSnapTargets() over the figure's transformations with
	 * fixedTargets(), then the CG and CP as OpenRocket added them (the last targets of its list).
	 */
	static List<CaliperSnapTarget> fixedList(RocketFigure fig, RocketPanel.VIEW_TYPE view,
			CaliperManager.CaliperMode mode, List<CaliperSnapTarget> openRocket) {
		List<CaliperSnapTarget> list = new ArrayList<>();
		for (Map.Entry<RocketComponent, List<Transformation>> entry : fig.getComponentTransformations().entrySet()) {
			for (Transformation transform : entry.getValue()) {
				list.addAll(fixedTargets(entry.getKey(), view, mode, transform));
			}
		}
		for (CaliperSnapTarget t : openRocket) {
			if (t.getComponent() instanceof Rocket) {
				list.add(t);
			}
		}
		return list;
	}

	/** The bug whose fix changes a target, or 0 when OpenRocket's and QtRocket's are the same. */
	static int pair(List<RocketComponent> order, CaliperSnapTarget openRocket, CaliperSnapTarget fixed) {
		if (openRocket.getComponent() != fixed.getComponent() || openRocket.getType() != fixed.getType()
				|| openRocket.getOrientation() != fixed.getOrientation()
				|| !openRocket.getDescription().equals(fixed.getDescription())) {
			throw new IllegalStateException("the lists do not pair up: " + openRocket + " / " + fixed);
		}
		if (coordinates(openRocket).equals(coordinates(fixed))) {
			return 0;
		}
		if (fixed.getComponent() instanceof Transition) {
			return 86;
		}
		if (fixed.getComponent() instanceof EllipticalFinSet && fixed.getDescription().equals("Fin top")) {
			return 87;
		}
		throw new IllegalStateException("a target changed by no fix: " + openRocket + " / " + fixed);
	}

	/** A block: the targets of a mode, OpenRocket's and QtRocket's, sorted, and the searches' answers. */
	record Block(List<CaliperSnapTarget> openRocket, List<CaliperSnapTarget> fixed, List<String> searches) {
	}

	static Block block(RocketFigure fig, CaliperManager cm, List<RocketComponent> order, RocketPanel.VIEW_TYPE view,
			CaliperManager.CaliperMode mode, AffineTransform projection) throws Exception {
		cm.setMode(mode);
		cm.enterSnapMode(1);
		List<CaliperSnapTarget> openRocket = sorted(order, cm.getCurrentSnapTargets());
		List<CaliperSnapTarget> fixed = sorted(order, fixedList(fig, view, mode, cm.getCurrentSnapTargets()));
		if (openRocket.size() != fixed.size()) {
			throw new IllegalStateException(openRocket.size() + " targets, fixed " + fixed.size());
		}
		// The searches run over QtRocket's list, in its order.
		Field field = CaliperManager.class.getDeclaredField("currentSnapTargets");
		field.setAccessible(true);
		@SuppressWarnings("unchecked")
		List<CaliperSnapTarget> current = (List<CaliperSnapTarget>) field.get(cm);
		current.clear();
		current.addAll(fixed);
		Method drag = CaliperManager.class.getDeclaredMethod("findNearestSnapTargetForCaliper", int.class, int.class,
				Function.class, CaliperManager.CaliperMode.class, double.class, double.class);
		drag.setAccessible(true);
		Function<Point, Point2D.Double> screenToModel = p -> fig.screenToModel(p.x, p.y);
		double scale = fig.getAbsoluteScale();
		Point origin = fig.getSubjectOrigin();
		List<String> searches = new ArrayList<>();
		for (CaliperSnapTarget t : fixed) {
			int[] pixel = anchor(t, view, projection);
			Point2D.Double model = fig.screenToModel(pixel[0], pixel[1]);
			double modelX = (pixel[0] - origin.x) / scale;
			double modelY = (pixel[1] - origin.y) / -scale;
			if (Double.doubleToRawLongBits(model.x) != Double.doubleToRawLongBits(modelX)
					|| Double.doubleToRawLongBits(model.y) != Double.doubleToRawLongBits(modelY)) {
				throw new IllegalStateException("screenToModel(" + pixel[0] + ", " + pixel[1] + ") = " + model
						+ ", not (" + modelX + ", " + modelY + ")");
			}
			CaliperSnapTarget nearest = cm.findNearestSnapTarget(pixel[0], pixel[1], screenToModel);
			CaliperSnapTarget dragged = (CaliperSnapTarget) drag.invoke(cm, pixel[0], pixel[1], screenToModel, mode,
					model.x, model.y);
			searches.add(indexOf(fixed, nearest) + "," + indexOf(fixed, dragged));
		}
		cm.exitSnapMode();
		return new Block(openRocket, fixed, searches);
	}

	/** The index of the very target @p t in @p list (identity), -1 for null. */
	static int indexOf(List<CaliperSnapTarget> list, CaliperSnapTarget t) {
		if (t == null) {
			return -1;
		}
		for (int i = 0; i < list.size(); i++) {
			if (list.get(i) == t) {
				return i;
			}
		}
		throw new IllegalStateException("a search found a target not in the list: " + t);
	}

	/** The pixel of a target's position (rounded down), as the figure projects it: (z, y) in the back view. */
	static int[] anchor(CaliperSnapTarget t, RocketPanel.VIEW_TYPE view, AffineTransform projection) {
		Coordinate a = t.getPosition();
		Point2D.Double m = view == BACK ? new Point2D.Double(a.getZ(), a.getY()) : new Point2D.Double(a.getX(), a.getY());
		Point2D.Double s = new Point2D.Double();
		projection.transform(m, s);
		return new int[] {(int) Math.floor(s.x), (int) Math.floor(s.y)};
	}

	/** Whether two blocks hold the same targets (OpenRocket's and QtRocket's), coordinates and all. */
	static boolean sameTargets(List<RocketComponent> order, Block a, Block b) {
		return lines(order, a.openRocket()).equals(lines(order, b.openRocket()))
				&& lines(order, a.fixed()).equals(lines(order, b.fixed()));
	}

	static List<String> lines(List<RocketComponent> order, List<CaliperSnapTarget> targets) {
		List<String> lines = new ArrayList<>();
		for (CaliperSnapTarget t : targets) {
			lines.add(key(order, t) + " " + t.getType() + " " + t.getOrientation() + " " + t.getDescription() + " "
					+ coordinates(t));
		}
		return lines;
	}

	static void printBlock(List<RocketComponent> order, List<CaliperManager.CaliperMode> modes, List<Block> blocks,
			RocketPanel.VIEW_TYPE view, AffineTransform projection) {
		StringBuilder head = new StringBuilder("B");
		for (CaliperManager.CaliperMode mode : modes) {
			head.append('\t').append(mode);
		}
		System.out.println(head);
		Block block = blocks.get(0);
		for (int i = 0; i < block.fixed().size(); i++) {
			CaliperSnapTarget t = block.fixed().get(i);
			CaliperSnapTarget o = block.openRocket().get(i);
			int bug = pair(order, o, t);
			int[] pixel = anchor(t, view, projection);
			StringBuilder searches = new StringBuilder();
			for (Block b : blocks) {
				if (searches.length() > 0) {
					searches.append(';');
				}
				searches.append(b.searches().get(i));
			}
			int tree = t.getComponent() instanceof Rocket ? 0 : key(order, t);
			StringBuilder line = new StringBuilder("T\t").append(tree).append('\t').append(t.getOrientation())
					.append('\t').append(t.getDescription()).append('\t').append(coordinates(t)).append('\t')
					.append(pixel[0]).append('\t').append(pixel[1]).append('\t').append(searches);
			if (bug != 0) {
				line.append('\t').append(bug).append('\t').append(coordinates(o));
			}
			System.out.println(line);
		}
	}

	static void scenario(OpenRocketDocument document, RocketPanel.VIEW_TYPE view, double rotation) throws Exception {
		Rocket rocket = document.getRocket();
		List<RocketComponent> order = treeOrder(rocket);
		RocketFigure fig = new RocketFigure(rocket);
		fig.setType(view);
		fig.setRotation(rotation);
		Dimension renderBounds = new Dimension(1000, 700);
		fig.scaleTo(renderBounds);
		fig.updateFigure();
		Dimension canvasSize = fig.getPreferredSize();
		if (canvasSize.width <= 0 || canvasSize.height <= 0) {
			canvasSize = renderBounds;
		}
		fig.setSize(canvasSize);
		fig.doLayout();
		// The projection is made at paint time: paint once into an image.
		BufferedImage image = new BufferedImage(canvasSize.width, canvasSize.height, BufferedImage.TYPE_INT_ARGB);
		Graphics2D g = image.createGraphics();
		fig.paintComponent(g);
		g.dispose();
		AffineTransform projection = projectionOf(fig);

		// The CG and CP, as RocketPanel.updateExtras() gives them to the CaliperManager: read from a real
		// RocketPanel over the design (headless, never shown; its figure in the view and rotation), and checked
		// against the same computation done here (RocketPanel.java:1473-1546), which must agree to the last bit.
		double[] panelCarets = rocketPanelCarets(document, view, rotation);
		FlightConfiguration config = rocket.getSelectedConfiguration();
		RocketInfo info = new RocketInfo(config);
		FlightConditions conditions = new FlightConditions(config);
		double mach = Application.getPreferences().getDefaultMach();
		conditions.setMach(mach);
		info.setMach(mach);
		conditions.setAOA(0);
		info.setAOA(Double.NaN);
		conditions.setRollRate(0);
		info.setTheta(Double.NaN);
		RocketInfoContextHelper.RocketPhysics physics = RocketInfoContextHelper.computePhysics(config, conditions,
				new WarningSet(), new BarrowmanCalculator(), true, info);
		double rot = fig.getRotation(true);
		CoordinateIF cpc = physics.cp();
		CoordinateIF cgc = physics.cg();
		double cpx = Double.NaN, cpy = Double.NaN, cgx = Double.NaN, cgy = Double.NaN;
		if (cpc.getWeight() > MathUtil.EPSILON) {
			cpx = cpc.getX();
			cpy = cpc.getY() * Math.cos(rot) + cpc.getZ() * Math.sin(rot);
		}
		if (cgc.getWeight() > MassCalculator.MIN_MASS) {
			cgx = cgc.getX();
			cgy = cgc.getY() * Math.cos(rot) + cgc.getZ() * Math.sin(rot);
		}
		if (view == TOP) {
			cgy = -cgy;
		}
		if (!(physics.length() > 0 && view != BACK)) {
			cgx = cgy = cpx = cpy = Double.NaN;
		}
		double[] computed = { cgx, cgy, cpx, cpy };
		for (int i = 0; i < computed.length; i++) {
			if (Double.compare(computed[i], panelCarets[i]) != 0) {
				throw new IllegalStateException("RocketPanel.updateExtras() gives " + java.util.Arrays.toString(
						panelCarets) + ", the probe's computation " + java.util.Arrays.toString(computed));
			}
		}
		cgx = panelCarets[0];
		cgy = panelCarets[1];
		cpx = panelCarets[2];
		cpy = panelCarets[3];

		CaliperManager cm = new CaliperManager(fig, document, () -> view, () -> {
		}, () -> {
		});
		cm.setCGPosition(cgx, cgy);
		cm.setCPPosition(cpx, cpy);
		cm.loadCaliperStateForView(view);
		cm.setEnabled(true);

		Point origin = fig.getSubjectOrigin();
		System.out.println("S\t" + view.name() + "\t" + number(rotation));
		System.out.println("F\t" + number(fig.getAbsoluteScale()) + "\t" + origin.x + "\t" + origin.y + "\t"
				+ canvasSize.width + "\t" + canvasSize.height);
		System.out.println("K\t" + number(cgx) + "\t" + number(cgy) + "\t" + number(cpx) + "\t" + number(cpy));
		List<CaliperManager.CaliperMode> modes = List.of(CaliperManager.CaliperMode.VERTICAL,
				CaliperManager.CaliperMode.HORIZONTAL);
		for (CaliperManager.CaliperMode mode : modes) {
			cm.setMode(mode);
			System.out.println("I\t" + mode + "\t" + number(cm.getCaliperPosition(1)) + "\t"
					+ number(cm.getCaliperPosition(2)) + "\t" + number(cm.getCurrentDistanceModel().getValue()) + "\t"
					+ cm.getCurrentDistanceModel().getCurrentUnit().toString(cm.getCurrentDistanceModel().getValue()));
		}
		List<Block> blocks = new ArrayList<>();
		for (CaliperManager.CaliperMode mode : modes) {
			blocks.add(block(fig, cm, order, view, mode, projection));
		}
		if (sameTargets(order, blocks.get(0), blocks.get(1))) {
			printBlock(order, modes, blocks, view, projection);
		} else {
			for (int i = 0; i < modes.size(); i++) {
				printBlock(order, List.of(modes.get(i)), List.of(blocks.get(i)), view, projection);
			}
		}
		System.out.println("E");
	}

	/**
	 * The CG and CP carets' positions (cgX, cgY, cpX, cpY; NaN for none) of a RocketPanel over @p document after
	 * updateExtras(), with its figure in @p view and @p rotation: what the panel gives its CaliperManager
	 * (setCGPosition(), setCPPosition()). The panel computes no flight in the background (main() turns it off).
	 */
	static double[] rocketPanelCarets(OpenRocketDocument document, RocketPanel.VIEW_TYPE view, double rotation) {
		RocketPanel panel = new RocketPanel(document);
		panel.getFigure().setType(view);
		panel.getFigure().setRotation(rotation);
		panel.updateExtras();
		return new double[] { panel.getExtraCG().getX(), panel.getExtraCG().getY(), panel.getExtraCP().getX(),
				panel.getExtraCP().getY() };
	}

	static AffineTransform projectionOf(RocketFigure fig) throws Exception {
		Field f = info.openrocket.swing.gui.scalefigure.AbstractScaleFigure.class.getDeclaredField("projection");
		f.setAccessible(true);
		return (AffineTransform) f.get(fig);
	}

	static void bootstrap() throws Exception {
		// Before anything makes a UUID: each scenario's design gets the same UUIDs on every run.
		DeterministicUuids.install();
		Path bundledDb = Path.of(System.getProperty("probe.motors"));
		Path dbCopy = Files.createTempFile("probe-motors", ".db");
		Files.copy(bundledDb, dbCopy, StandardCopyOption.REPLACE_EXISTING);
		dbCopy.toFile().deleteOnExit();
		Module swingPrefs = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
			}
		};
		Application.setInjector(Guice.createInjector(
				Modules.override(new ServicesForTesting()).with(swingPrefs), new PluginModule()));
		List<ThrustCurveMotor> motorList = ThrustCurveMotorSQLiteDatabase.readDatabase(dbCopy.toFile());
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor m : motorList) {
			motors.addMotor(m);
		}
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		Module dbOverrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(dbOverrides),
				new PluginModule()));
	}

	// ------------------------------------------------------------ settling (tools/openrocket-goldens)

	static void settle(Rocket rocket) {
		List<RocketComponent> comps = new ArrayList<>();
		for (RocketComponent c : rocket) {
			comps.add(c);
		}
		List<Object> previous = snapshot(comps);
		for (int pass = 0; pass < 20; pass++) {
			List<Object> current = snapshot(comps);
			if (current.equals(previous)) {
				return;
			}
			previous = current;
		}
		throw new IllegalStateException("did not settle: " + rocket.getName());
	}

	static List<Object> snapshot(List<RocketComponent> comps) {
		List<Object> values = new ArrayList<>();
		for (RocketComponent c : comps) {
			if (c instanceof BodyTube tube) {
				values.add(tube.getOuterRadius());
				values.add(tube.getInnerRadius());
			}
			if (c instanceof SymmetricComponent s) {
				values.add(s.getForeRadius());
				values.add(s.getAftRadius());
				values.add(s.usesPreviousCompAutomatic());
				values.add(s.usesNextCompAutomatic());
			}
			if (c instanceof RingComponent ring) {
				values.add(ring.getOuterRadius());
				values.add(ring.getInnerRadius());
			}
			if (c instanceof MassObject m) {
				values.add(m.getRadius());
				values.add(m.getLength());
			}
		}
		return values;
	}
}
