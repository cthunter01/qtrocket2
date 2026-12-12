package probe;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collection;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.StringJoiner;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;

import info.openrocket.core.optimization.general.Function;
import info.openrocket.core.optimization.general.FunctionOptimizer;
import info.openrocket.core.optimization.general.OptimizationController;
import info.openrocket.core.optimization.general.OptimizationException;
import info.openrocket.core.optimization.general.ParallelExecutorCache;
import info.openrocket.core.optimization.general.ParallelFunctionCache;
import info.openrocket.core.optimization.general.Point;
import info.openrocket.core.optimization.general.multidim.MultidirectionalSearchOptimizer;
import info.openrocket.core.optimization.general.multidim.SearchPattern;
import info.openrocket.core.optimization.general.onedim.GoldenSectionSearchOptimizer;

/**
 * Milestone 7 run 2, part O1 (from the M7 optimizer scout's OptimizerProbe, part "pure"): the paths of OpenRocket's
 * general optimizers (core optimization/general: GoldenSectionSearchOptimizer and MultidirectionalSearchOptimizer over
 * a ParallelExecutorCache) on pure functions, arranged as OpenRocket's optimization dialog arranges them
 * (OptimizationWorker: a ParallelExecutorCache of ONE thread, a controller that stops once the step size is below
 * 0.005), and the semantics of the cache and its points. Headless; no window, no services.
 *
 * OpenRocket's own count of evaluations depends on timing: its executor runs speculative guesses the golden section
 * search aborts and the points the multidirectional search queues after its last step, or not, as the threads go. This
 * probe records the LAZY evaluation list instead, which is deterministic: a ParallelFunctionCache wrapped around the
 * executor's records every point the optimizer WAITS for that is inside [0, 1] and was not waited for before (by Point's
 * own equals() and hashCode(), as the cache's HashMap compares them), in the order of the waits. QtRocket's optimizers
 * evaluate exactly these points, in this order.
 *
 * Each case prints a header, then a STEP line per call of the controller (the old point and value, the new point and
 * value, the step size), an EVAL line per point of the lazy list with its value, and a RESULT line (the optimum point
 * and value, the number of steps and of lazy evaluations) or what the optimizer threw (an IllegalStateException's
 * message cut after "function cache.", which then lists Futures by their identity hash codes). A double prints as
 * Double.toString. tests/core/optimization/ pins what it prints by hand.
 */
public final class OptimizerPathsProbe {

	/** OptimizationWorker.STEP_SIZE_LIMIT: the dialog's controller stops once the step size is below it. */
	private static final double STEP_SIZE_LIMIT = 0.005;

	/** TestFunctionOptimizerLoop.PRECISION: the developer harness stops within this distance of the optimum. */
	private static final double PRECISION = 0.01;

	public static void main(String[] args) throws Exception {
		System.out.println("java " + System.getProperty("java.version"));
		points();
		patterns();
		cache();
		golden();
		multidirectional();
	}

	// --- helpers ----------------------------------------------------------------------------------------------------

	private static String p(Point point) {
		StringJoiner joiner = new StringJoiner(", ", "(", ")");
		for (int i = 0; i < point.dim(); i++) {
			joiner.add(Double.toString(point.get(i)));
		}
		return joiner.toString();
	}

	private static boolean inRange(Point point) {
		for (int i = 0; i < point.dim(); i++) {
			double d = point.get(i);
			if (!(d >= 0.0 && d <= 1.0)) {
				return false;
			}
		}
		return true;
	}

	/** The squared distance from the optimum, as the scout's and the harness' functions: Point.sub().length2(). */
	private static Function quadratic(Point optimum) {
		return point -> point.sub(optimum).length2();
	}

	/** @p inner, except that its call number @p call (from 1) throws an InterruptedException. */
	private static Function interruptedAt(int call, Function inner) {
		AtomicInteger calls = new AtomicInteger();
		return point -> {
			if (calls.incrementAndGet() == call) {
				throw new InterruptedException("probe interrupt");
			}
			return inner.evaluate(point);
		};
	}

	/** @p inner, except that its call number @p call (from 1) throws an OptimizationException. */
	private static Function failingAt(int call, Function inner) {
		AtomicInteger calls = new AtomicInteger();
		return point -> {
			if (calls.incrementAndGet() == call) {
				throw new OptimizationException("probe failure at evaluation " + call);
			}
			return inner.evaluate(point);
		};
	}

	/**
	 * The cache the optimizers get: OpenRocket's ParallelExecutorCache of one thread, wrapped to record the lazy
	 * evaluation list (the points waited for, inside [0, 1], each once by Point's equals() and hashCode()).
	 */
	private static final class LazyRecordingCache implements ParallelFunctionCache {
		private final ParallelExecutorCache delegate = new ParallelExecutorCache(1);
		private final Map<Point, Boolean> waited = new HashMap<>();
		private final List<Point> lazy = new ArrayList<>();

		List<Point> lazy() {
			return lazy;
		}

		void shutDown() throws InterruptedException {
			delegate.getExecutor().shutdownNow();
			delegate.getExecutor().awaitTermination(10, TimeUnit.SECONDS);
		}

		@Override
		public void compute(Collection<Point> points) {
			delegate.compute(points);
		}

		@Override
		public void compute(Point point) {
			delegate.compute(point);
		}

		@Override
		public void waitFor(Collection<Point> points) throws InterruptedException, OptimizationException {
			for (Point point : points) {
				waitFor(point);
			}
		}

		@Override
		public void waitFor(Point point) throws InterruptedException, OptimizationException {
			delegate.waitFor(point);
			if (inRange(point) && !waited.containsKey(point)) {
				waited.put(point, Boolean.TRUE);
				lazy.add(point);
			}
		}

		@Override
		public List<Point> abort(Collection<Point> points) {
			return delegate.abort(points);
		}

		@Override
		public boolean abort(Point point) {
			return delegate.abort(point);
		}

		@Override
		public void abortAll() {
			delegate.abortAll();
		}

		@Override
		public double getValue(Point point) {
			return delegate.getValue(point);
		}

		@Override
		public void clearCache() {
			delegate.clearCache();
		}

		@Override
		public Function getFunction() {
			return delegate.getFunction();
		}

		@Override
		public void setFunction(Function function) {
			delegate.setFunction(function);
		}
	}

	/** The dialog's controller (OptimizationWorker.stepTaken()), or the developer harness' when @p harness is set. */
	private static OptimizationController controller(List<String> steps, boolean harness, Point optimum) {
		return (oldPoint, oldValue, newPoint, newValue, stepSize) -> {
			steps.add("STEP " + (steps.size() + 1) + " " + p(oldPoint) + " " + oldValue + " -> " + p(newPoint) + " "
					+ newValue + " step=" + stepSize);
			if (harness) {
				return newPoint.sub(optimum).length() >= PRECISION;
			}
			return stepSize >= STEP_SIZE_LIMIT;
		};
	}

	private static String cut(String message) {
		int end = message.indexOf("function cache.");
		return end < 0 ? message : message.substring(0, end + "function cache.".length());
	}

	private static void run(String kind, String title, Point initial, Function function, boolean harness,
			Point optimum) throws Exception {
		System.out.println("== " + kind + " " + title + " initial=" + p(initial));
		LazyRecordingCache cache = new LazyRecordingCache();
		cache.setFunction(function);
		FunctionOptimizer optimizer = kind.equals("GOLDEN") ? new GoldenSectionSearchOptimizer(cache)
				: new MultidirectionalSearchOptimizer(cache);
		List<String> steps = new ArrayList<>();
		String thrown = null;
		try {
			optimizer.optimize(initial, controller(steps, harness, optimum));
		} catch (OptimizationException e) {
			thrown = "OptimizationException: " + e.getMessage();
		} catch (IllegalStateException e) {
			thrown = "IllegalStateException: " + cut(e.getMessage());
		}
		cache.shutDown();
		for (String step : steps) {
			System.out.println(step);
		}
		List<Point> lazy = cache.lazy();
		for (int i = 0; i < lazy.size(); i++) {
			System.out.println("EVAL " + (i + 1) + " " + p(lazy.get(i)) + " = " + cache.getValue(lazy.get(i)));
		}
		if (thrown != null) {
			System.out.println("THROWS " + thrown + " optimum=" + p(optimizer.getOptimumPoint()) + " steps="
					+ steps.size() + " evaluations=" + lazy.size());
		} else {
			System.out.println("RESULT " + p(optimizer.getOptimumPoint()) + " = " + optimizer.getOptimumValue()
					+ " steps=" + steps.size() + " evaluations=" + lazy.size());
		}
	}

	private static void run(String kind, String title, Point initial, Function function) throws Exception {
		run(kind, title, initial, function, false, null);
	}

	// --- Point ------------------------------------------------------------------------------------------------------

	private static void equalsLine(Point a, Point b) {
		System.out.println("EQUALS " + p(a) + " " + p(b) + " " + a.equals(b) + " hashes " + a.hashCode() + " "
				+ b.hashCode());
	}

	private static void points() {
		Point[] hashed = {
				new Point(0.5), new Point(0.5, 0.5), new Point(0.1), new Point(0.0015), new Point(-0.0001),
				new Point(-0.0015), new Point(Double.NaN), new Point(1.0E7), new Point(-1.0E7),
				new Point(Double.POSITIVE_INFINITY), new Point(2.5, -3.75, 1.0E7, 0.123456),
				new Point(1000.0, 1000.0, 1000.0, 1000.0), new Point(0.2, 0.4, 0.6, 0.8, 1.0, 0.3, 0.7),
		};
		for (Point point : hashed) {
			System.out.println("HASH " + p(point) + " " + point.hashCode());
		}
		equalsLine(new Point(0.1), new Point(0.1 - 1.0E-12));
		equalsLine(new Point(0.3), new Point(0.3 + 1.0E-10));
		equalsLine(new Point(0.3), new Point(0.3 + 1.0E-8));
		equalsLine(new Point(0.0), new Point(4.0E-9));
		equalsLine(new Point(4.0E-9), new Point(0.0));
		equalsLine(new Point(0.0), new Point(6.0E-9));
		equalsLine(new Point(6.0E-9), new Point(0.0));
		equalsLine(new Point(0.0), new Point(-0.0));
		equalsLine(new Point(1.0, 2.0), new Point(1.0, 2.0 + 1.0E-9));
		equalsLine(new Point(1.0, 2.0), new Point(1.0));
		equalsLine(new Point(Double.NaN), new Point(Double.NaN));
		Point nan = new Point(Double.NaN, 0.5);
		System.out.println("EQUALS itself " + p(nan) + " " + nan.equals(nan));
		Point a = new Point(0.25, 0.75);
		Point b = new Point(0.125, -0.5);
		System.out.println("ARITHMETIC add " + p(a.add(b)) + " sub " + p(a.sub(b)) + " mul " + p(a.mul(2))
				+ " set " + p(a.set(1, 0.5)) + " length2 " + a.length2() + " length " + a.length());
		System.out.println("LENGTH " + new Point(3.0, 4.0).length() + " " + new Point(0.1, 0.2, 0.3).length() + " "
				+ new Point(0.1, 0.2, 0.3).length2());
		for (int dim : new int[] { 0, -1 }) {
			try {
				new Point(dim);
				System.out.println("DIM " + dim + " accepted");
			} catch (IllegalArgumentException e) {
				System.out.println("DIM " + dim + " THROWS IllegalArgumentException: " + e.getMessage());
			}
		}
		System.out.println("FILLED " + p(new Point(3, 0.5)) + " ZERO " + p(new Point(2)) + " TOSTRING "
				+ new Point(0.5, 1.0E-9));
	}

	// --- SearchPattern ----------------------------------------------------------------------------------------------

	private static void patterns() {
		for (int dim = 1; dim <= 3; dim++) {
			StringJoiner joiner = new StringJoiner(" ");
			for (Point point : SearchPattern.square(dim)) {
				joiner.add(p(point));
			}
			System.out.println("SQUARE " + dim + " " + joiner);
		}
		for (int dim = 1; dim <= 4; dim++) {
			StringJoiner joiner = new StringJoiner(" ");
			for (Point point : SearchPattern.regularSimplex(dim)) {
				joiner.add(p(point));
			}
			System.out.println("SIMPLEX " + dim + " " + joiner);
		}
		try {
			SearchPattern.regularSimplex(0);
			System.out.println("SIMPLEX 0 accepted");
		} catch (IllegalArgumentException e) {
			System.out.println("SIMPLEX 0 THROWS IllegalArgumentException: " + e.getMessage());
		}
	}

	// --- ParallelExecutorCache ------------------------------------------------------------------------------------------

	private static void cache() throws Exception {
		List<String> calls = new ArrayList<>();
		ParallelExecutorCache cache = new ParallelExecutorCache(1);
		cache.setFunction(point -> {
			synchronized (calls) {
				calls.add(p(point));
			}
			return 10.0 * point.get(0);
		});
		Point a = new Point(0.1);
		Point a2 = new Point(0.1 - 1.0E-12);
		Point b = new Point(0.3);
		Point b2 = new Point(0.3 + 1.0E-10);
		cache.compute(a);
		cache.compute(a2);
		cache.compute(b);
		cache.compute(b2);
		cache.waitFor(Arrays.asList(a, a2, b2));
		cache.compute(b);
		cache.compute(Arrays.asList(new Point(1.5), new Point(-0.25), new Point(Double.NaN), new Point(0.5, 1.0000001),
				new Point(-0.0), new Point(1.0), new Point(1.0000000000000002)));
		cache.waitFor(Arrays.asList(new Point(1.5), new Point(-0.0), new Point(1.0)));
		System.out.println("CACHE values " + cache.getValue(a) + " " + cache.getValue(a2) + " " + cache.getValue(b)
				+ " " + cache.getValue(b2) + " outside " + cache.getValue(new Point(1.5)) + " "
				+ cache.getValue(new Point(Double.NaN)) + " " + cache.getValue(new Point(1.0000000000000002)));
		System.out.println("CACHE abort cached " + cache.abort(b) + " outside " + cache.abort(new Point(-0.25)));
		String[] failures = new String[3];
		try {
			cache.getValue(new Point(0.7));
		} catch (IllegalStateException e) {
			failures[0] = cut(e.getMessage());
		}
		try {
			cache.waitFor(new Point(0.7));
		} catch (IllegalStateException e) {
			failures[1] = e.getMessage();
		}
		try {
			cache.abort(new Point(0.7));
		} catch (IllegalStateException e) {
			failures[2] = e.getMessage();
		}
		System.out.println("CACHE getValue THROWS " + failures[0]);
		System.out.println("CACHE waitFor THROWS " + failures[1]);
		System.out.println("CACHE abort THROWS " + failures[2]);
		cache.getExecutor().shutdownNow();
		cache.getExecutor().awaitTermination(10, TimeUnit.SECONDS);
		synchronized (calls) {
			System.out.println("CACHE calls " + calls);
		}
	}

	// --- the optimizers ---------------------------------------------------------------------------------------------

	private static void golden() throws Exception {
		Point half = new Point(0.5);
		run("GOLDEN", "quadratic (0.3)", half, quadratic(new Point(0.3)));
		run("GOLDEN", "quadratic (0.3)", new Point(0.9), quadratic(new Point(0.3)));
		run("GOLDEN", "quadratic (0.85)", half, quadratic(new Point(0.85)));
		run("GOLDEN", "constant", half, point -> 1.0);
		run("GOLDEN", "NaN above 0.7, quadratic (0.3)", half,
				point -> point.get(0) > 0.7 ? Double.NaN : point.sub(new Point(0.3)).length2());
		run("GOLDEN", "NaN", half, point -> Double.NaN);
		run("GOLDEN", "quadratic (0.3) interrupted at evaluation 1", half, interruptedAt(1, quadratic(new Point(0.3))));
		run("GOLDEN", "quadratic (0.3) interrupted at evaluation 3", half, interruptedAt(3, quadratic(new Point(0.3))));
		run("GOLDEN", "quadratic (0.3) failing at evaluation 2", half, failingAt(2, quadratic(new Point(0.3))));
	}

	private static void multidirectional() throws Exception {
		Point optimum2 = new Point(0.2, 0.4);
		Point half2 = new Point(2, 0.5);
		run("MDS", "quadratic (0.3)", new Point(0.5), quadratic(new Point(0.3)));
		run("MDS", "quadratic (0.2, 0.4)", half2, quadratic(optimum2));
		run("MDS", "quadratic (0.2, 0.3, 0.85)", new Point(3, 0.5), quadratic(new Point(0.2, 0.3, 0.85)));
		run("MDS", "quadratic (1.0, 0.0)", half2, quadratic(new Point(1.0, 0.0)));
		run("MDS", "quadratic (0.2, 0.4)", new Point(1.2, 0.5), quadratic(optimum2));
		run("MDS", "quadratic (0.3) in x", half2, point -> {
			double d = point.get(0) - 0.3;
			return d * d;
		});
		run("MDS", "signed zeros", half2, point -> 0.0 * (point.get(0) - 0.6));
		run("MDS", "NaN above x 0.75, quadratic (0.2, 0.4)", half2,
				point -> point.get(0) > 0.75 ? Double.NaN : point.sub(optimum2).length2());
		run("MDS", "NaN", half2, point -> Double.NaN);
		run("MDS", "quadratic (0.2, 0.4) interrupted at evaluation 1", half2, interruptedAt(1, quadratic(optimum2)));
		run("MDS", "quadratic (0.2, 0.4) interrupted at evaluation 5", half2, interruptedAt(5, quadratic(optimum2)));
		run("MDS", "quadratic (0.2, 0.4) failing at evaluation 4", half2, failingAt(4, quadratic(optimum2)));
		run("MDS", "harness quadratic (0.2, 0.4)", half2, quadratic(optimum2), true, optimum2);
	}
}
