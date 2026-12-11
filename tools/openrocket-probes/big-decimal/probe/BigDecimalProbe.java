package probe;

import java.lang.reflect.Method;
import java.math.BigDecimal;
import java.math.RoundingMode;
import java.nio.ByteBuffer;
import java.security.MessageDigest;
import java.util.List;

import com.google.inject.Guice;
import com.google.inject.Injector;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.componentanalysis.CAParameterSweep;
import info.openrocket.core.componentanalysis.CAParameters;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.startup.Application;

/**
 * Milestone 7 run 1, part A1: what JDK 17's java.math.BigDecimal gives for the operations QtRocket's
 * util/BigDecimal ports for the component analysis' parameter sweep (setScale(n, HALF_UP),
 * stripTrailingZeros(), doubleValue(), on BigDecimal.valueOf(double) and on parsed texts), and the sweep
 * values OpenRocket's own CAParameterSweep makes (its private generateSweepValues() and determineScale(),
 * called by reflection). tests/core/util/BigDecimalTests.cpp pins what it prints by hand (expected.txt; see
 * ../README.md).
 */
public class BigDecimalProbe {
	static String bits(double value) {
		return String.format("%016x", Double.doubleToRawLongBits(value));
	}

	static String describe(BigDecimal value) {
		return value.toString() + " unscaled=" + value.unscaledValue() + " scale=" + value.scale();
	}

	static void strip(String text) {
		try {
			BigDecimal stripped = new BigDecimal(text).stripTrailingZeros();
			System.out.println("STRIP \"" + text + "\" -> " + describe(stripped));
		} catch (ArithmeticException e) {
			System.out.println("STRIP \"" + text + "\" -> ArithmeticException: " + e.getMessage());
		}
	}

	static void setScale(String text, int scale) {
		try {
			BigDecimal result = new BigDecimal(text).setScale(scale, RoundingMode.HALF_UP);
			System.out.println("SETSCALE \"" + text + "\" " + scale + " -> " + describe(result)
					+ " double=" + bits(result.doubleValue()));
		} catch (ArithmeticException e) {
			System.out.println("SETSCALE \"" + text + "\" " + scale + " -> ArithmeticException: " + e.getMessage());
		}
	}

	static void valueOfSetScale(double value, int scale) {
		BigDecimal decimal = BigDecimal.valueOf(value);
		BigDecimal result = decimal.setScale(scale, RoundingMode.HALF_UP);
		System.out.println("VALUEOF " + bits(value) + " (" + Double.toString(value) + ") valueOf=" + describe(decimal)
				+ " setScale(" + scale + ")=" + describe(result) + " double=" + bits(result.doubleValue()));
	}

	static void valueOfStrip(double value) {
		BigDecimal stripped = BigDecimal.valueOf(value).stripTrailingZeros();
		System.out.println("VALUEOFSTRIP " + bits(value) + " (" + Double.toString(value) + ") -> " + describe(stripped));
	}

	static void doubleValue(String text) {
		System.out.println("DOUBLEVALUE \"" + text + "\" -> " + bits(new BigDecimal(text).doubleValue()));
	}

	@SuppressWarnings("unchecked")
	static void sweep(String name, CAParameterSweep sweep, Method generate, Method determineScale, double min,
			double max, double delta) throws Exception {
		List<Double> values = (List<Double>) generate.invoke(sweep, min, max, delta);
		int scale = (Integer) determineScale.invoke(sweep, delta);
		MessageDigest digest = MessageDigest.getInstance("SHA-256");
		ByteBuffer buffer = ByteBuffer.allocate(8);
		for (double value : values) {
			buffer.clear();
			buffer.putLong(Double.doubleToRawLongBits(value));
			digest.update(buffer.array());
		}
		StringBuilder hex = new StringBuilder();
		for (byte b : digest.digest()) {
			hex.append(String.format("%02x", b));
		}
		System.out.println("SWEEP " + name + " min=" + bits(min) + " max=" + bits(max) + " delta=" + bits(delta)
				+ " scale=" + scale + " count=" + values.size() + " sha256=" + hex);
		int n = values.size();
		for (int i = 0; i < n; i++) {
			if (i < 3 || i >= n - 3) {
				System.out.println("SWEEP " + name + " [" + i + "] " + bits(values.get(i)) + " (" + values.get(i) + ")");
			}
		}
	}

	public static void main(String[] args) throws Exception {
		Injector injector = Guice.createInjector(Modules.override(new ServicesForTesting()).with(new PluginModule()));
		Application.setInjector(injector);

		// stripTrailingZeros() of parsed texts
		for (String text : new String[] { "0", "0.000", "-0.00", "0E+5", "100", "100.0", "1.0E-5", "1E+3", "-1.2300",
				"0.025", "0.10471975511965977", "123456789000", "1E-10", "1.000000000000000000000000000000",
				"-120.00", "10E+2147483646", "100E+2147483646", "1000E+2147483646" }) {
			strip(text);
		}
		// stripTrailingZeros() of BigDecimal.valueOf(double): the step sizes of the sweep and others
		for (double value : new double[] { Math.PI / 30, Math.PI / 1800, 0.025, 0.001, Math.PI, Math.PI / 10, 0.25,
				0.05, 1.0, 100.0, 1e-5, 1.5e-12, 0.1 + 0.2, 1e22, 1e23, 2e23, Double.MIN_VALUE, Double.MIN_NORMAL,
				123456.789, Math.pow(2, 60), 0.0, -0.0, 0.5 * Math.PI / 180, Math.PI / 180, 2.5 }) {
			valueOfStrip(value);
		}
		// setScale(n, HALF_UP) of parsed texts
		String[][] scaleCases = {
				{ "2.5", "0" }, { "-2.5", "0" }, { "2.4999", "0" }, { "3.5", "0" }, { "0.125", "2" }, { "-0.125", "2" },
				{ "9.995", "2" }, { "-9.995", "2" }, { "0.0004", "2" }, { "-0.0004", "2" }, { "0.005", "2" },
				{ "-0.005", "2" }, { "0.0049999", "2" }, { "1.5", "5" }, { "-1.5", "5" }, { "0", "3" }, { "0.000", "0" },
				{ "0.000", "-2" }, { "1250", "-2" }, { "1249", "-2" }, { "-1250", "-2" }, { "999", "-3" }, { "999", "-4" },
				{ "5000", "-4" }, { "4999", "-4" }, { "1E+3", "2" }, { "123.456", "-1" }, { "123.456", "1" },
				{ "99.96", "1" }, { "0.05", "1" }, { "0.95", "0" }, { "0.45", "0" }, { "5", "-1" }, { "1.23", "2" },
				{ "12345678901234567890.123456789", "3" }, { "-0.999999999999", "10" }, { "0.99999999995", "10" },
				{ "0.99999999994999", "10" } };
		for (String[] scaleCase : scaleCases) {
			setScale(scaleCase[0], Integer.parseInt(scaleCase[1]));
		}
		// setScale(n, HALF_UP) of BigDecimal.valueOf(double)
		double[] doubles = { 0.1, 0.15, 0.25, 0.35, 2.675, 1.005, 0.1 + 0.2, Math.PI, -Math.PI, Math.PI / 30 * 7,
				7 * (Math.PI / 30), 1e-11, 5e-11, 4.9999999999e-11, -5e-11, 1e22, 1e23, Math.pow(2, 60),
				123456789.123456789, -0.0, 0.0, Double.MIN_VALUE, 0.30000000000000004, 0.7250000000000001,
				-125.66370614359172, 1.0471975511965976 };
		int[] scales = { 0, 1, 2, 3, 10 };
		for (double value : doubles) {
			for (int scale : scales) {
				valueOfSetScale(value, scale);
			}
		}
		// doubleValue() of parsed texts (the existing port; one exact division for a short unscaled value)
		for (String text : new String[] { "0.1047197551", "1.3", "-125.6637061436", "0.0000000001", "5E-324",
				"1.7976931348623157E+308", "9007199254740993", "4503599627370497.5", "0.3000000000",
				"123456789012345678901234567890E-10" }) {
			doubleValue(text);
		}

		// The sweep values of OpenRocket's own CAParameterSweep (its private methods, by reflection)
		Rocket rocket = OpenRocketDocumentFactory.createNewRocket().getRocket();
		CAParameterSweep parameterSweep = new CAParameterSweep(new CAParameters(rocket, 0.0), null, rocket);
		Method generate = CAParameterSweep.class.getDeclaredMethod("generateSweepValues", double.class, double.class,
				double.class);
		generate.setAccessible(true);
		Method determineScale = CAParameterSweep.class.getDeclaredMethod("determineScale", double.class);
		determineScale.setAccessible(true);
		sweep("wind-direction", parameterSweep, generate, determineScale, 0.0, 2 * Math.PI, Math.PI / 30);
		sweep("mach", parameterSweep, generate, determineScale, 0, 5.0, 0.025);
		sweep("aoa", parameterSweep, generate, determineScale, 0.0, Math.PI, Math.PI / 30);
		sweep("roll-rate", parameterSweep, generate, determineScale, -20 * 2 * Math.PI, 20 * 2 * Math.PI, Math.PI);
		sweep("wind-direction-fine", parameterSweep, generate, determineScale, 0.0, 2 * Math.PI, Math.PI / 1800);
		sweep("mach-fine", parameterSweep, generate, determineScale, 0, 5.0, 0.001);
		sweep("roll-rate-fine", parameterSweep, generate, determineScale, -20 * 2 * Math.PI, 20 * 2 * Math.PI,
				Math.PI / 10);
		sweep("mach-quarter", parameterSweep, generate, determineScale, 0, 2.0, 0.25);
		sweep("aoa-half-degree", parameterSweep, generate, determineScale, 0.0, 10 * Math.PI / 180,
				0.5 * Math.PI / 180);
		sweep("wind-degree", parameterSweep, generate, determineScale, 0.0, Math.PI / 2, Math.PI / 180);
		sweep("step-1.5", parameterSweep, generate, determineScale, 0.3, 4.8, 1.5);
		sweep("tiny-step", parameterSweep, generate, determineScale, 0.0, 1e-11, 1e-12);
		sweep("symmetric", parameterSweep, generate, determineScale, -1.05, 1.05, 0.15);
		sweep("step-0.1", parameterSweep, generate, determineScale, 0.0, 3.0, 0.1);
		sweep("step-0.3", parameterSweep, generate, determineScale, 0.1, 2.0, 0.3);
		sweep("empty-delta", parameterSweep, generate, determineScale, 0.0, 1.0, 0.0);
		sweep("empty-range", parameterSweep, generate, determineScale, 1.0, 0.0, 0.1);
		sweep("one-point", parameterSweep, generate, determineScale, 0.5, 0.5, 0.1);
	}
}
