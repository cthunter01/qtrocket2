package probe;

import java.util.ArrayList;
import java.util.List;
import java.util.function.Function;

import de.congrace.exp4j.Calculable;
import de.congrace.exp4j.CustomFunction;
import de.congrace.exp4j.ExpressionBuilder;
import de.congrace.exp4j.InvalidCustomFunctionException;
import de.congrace.exp4j.UnknownFunctionException;
import de.congrace.exp4j.UnparsableExpressionException;
import de.congrace.exp4j.Variable;

/**
 * Milestone 7 run 1, part X1: what OpenRocket's own copy of exp4j (de.congrace.exp4j, the modified copy in
 * core/src/main/java, which OpenRocket's ExpressionParser and custom expressions evaluate with) makes of texts given
 * straight to its ExpressionBuilder, without ExpressionParser's modify(): variables holding a double, an array with a
 * start and a step, a placeholder or nothing at all; the operators and built-in functions on them element by element;
 * custom functions of 0 to 3 arguments (the probe's own, made as OpenRocket's Functions makes its eleven) and the ','
 * between their arguments, among them the texts of OpenRocket bugs 142 (a custom function followed by an operator) and
 * 143 (a minus after ','); the checks of a variable's and a custom function's name; the textual "f(...)=" that build()
 * puts in front of a text, which QtRocket replaces by a list (a deviation). Headless; no window, no services.
 *
 * Each case prints its label and text, then BUILD and the exception's class (and message where Java's own message is
 * not the JVM's) when build() throws, else POSTFIX and Calculable.getExpression(), then RESULT and the Variable that
 * calculate() returns (DOUBLE with its value, ARRAY with its values, start and step, PLACEHOLDER with its name, or
 * null) or CALC and the exception that calculate() throws. A double prints as Double.toString and, unless it is NaN,
 * its raw bits in hex. Text beyond ASCII prints as \\uXXXX escapes. A FUNCTION line says whether a custom function of a
 * name can be made, the REBUILD lines what a second build() of one builder reads. The functions group ends with the
 * texts its bug cases become when written so that Java reads them as QtRocket's fixes do. tests/core/util/Exp4j*Tests.cpp
 * pin what it prints by hand.
 */
public final class Exp4jEngineProbe {

	/** What a case does to the builder before build() and to the Calculable before calculate(). */
	private interface Setup {
		void builder(ExpressionBuilder builder) throws Exception;

		default void calculable(Calculable calculable) {
		}
	}

	private static final Setup NOTHING = builder -> {
	};

	public static void main(String[] args) throws Exception {
		System.out.println("java " + System.getProperty("java.version"));
		plain();
		values();
		functions();
		names();
	}

	// --- printing --------------------------------------------------------------------------------------------------

	private static String text(String s) {
		StringBuilder out = new StringBuilder();
		for (char c : s.toCharArray()) {
			if (c >= 0x20 && c < 0x7F && c != '\\') {
				out.append(c);
			} else if (c == '\\') {
				out.append("\\\\");
			} else {
				out.append(String.format("\\u%04X", (int) c));
			}
		}
		return out.toString();
	}

	private static String number(double d) {
		if (Double.isNaN(d)) {
			return "NaN";
		}
		return d + "/" + Long.toHexString(Double.doubleToRawLongBits(d));
	}

	private static String describe(Variable v) {
		if (v == null) {
			return "null";
		}
		switch (v.getPrimary()) {
			case DOUBLE:
				return "DOUBLE " + number(v.getDoubleValue());
			case ARRAY: {
				StringBuilder out = new StringBuilder("ARRAY [");
				double[] values = v.getArrayValue();
				for (int i = 0; i < values.length; i++) {
					out.append(i == 0 ? "" : ", ").append(number(values[i]));
				}
				return out.append("] start=").append(number(v.getStart())).append(" step=")
						.append(number(v.getStep())).toString();
			}
			default:
				return "PLACEHOLDER " + text(v.getName());
		}
	}

	private static String exception(Throwable e) {
		String name = e.getClass().getSimpleName();
		// IllegalArgumentException includes NumberFormatException.
		if (e instanceof UnparsableExpressionException || e instanceof UnknownFunctionException
				|| e instanceof InvalidCustomFunctionException || e instanceof IllegalArgumentException) {
			return name + ": " + text(String.valueOf(e.getMessage()));
		}
		return name;
	}

	private static void evaluate(String label, String expression, Setup setup) {
		System.out.println("CASE " + label + " [" + text(expression) + "]");
		Calculable calculable;
		try {
			ExpressionBuilder builder = new ExpressionBuilder(expression);
			setup.builder(builder);
			calculable = builder.build();
		} catch (Throwable e) {
			System.out.println("  BUILD " + exception(e));
			return;
		}
		System.out.println("  POSTFIX [" + text(calculable.getExpression()) + "]");
		setup.calculable(calculable);
		try {
			System.out.println("  RESULT " + describe(calculable.calculate()));
		} catch (Throwable e) {
			System.out.println("  CALC " + exception(e));
		}
	}

	// --- variables and custom functions ----------------------------------------------------------------------------

	private static Variable array(String name, double start, double step, double... values) {
		return new Variable(name, values, start, step);
	}

	/** x = 2, y = -3.5, a = {1, 2, 3} from 0 by 0.5, b = {10, 20} from 1 by 0.25, p a placeholder. */
	private static void withValues(ExpressionBuilder builder) {
		builder.withVariable(new Variable("x", 2.0));
		builder.withVariable(new Variable("y", -3.5));
		builder.withVariable(array("a", 0.0, 0.5, 1.0, 2.0, 3.0));
		builder.withVariable(array("b", 1.0, 0.25, 10.0, 20.0));
		builder.withVariable(new Variable("p"));
	}

	private static CustomFunction function(String name, int argc, Function<List<Variable>, Variable> body)
			throws InvalidCustomFunctionException {
		return new CustomFunction(name, argc) {
			@Override
			public Variable applyFunction(List<Variable> vars) {
				return body.apply(vars);
			}
		};
	}

	/** The probe's custom functions, each catching what Java throws as OpenRocket's Functions do. */
	private static List<CustomFunction> customFunctions() throws InvalidCustomFunctionException {
		List<CustomFunction> functions = new ArrayList<>();
		functions.add(function("sum2", 2, vars -> {
			try {
				return new Variable("sum2", vars.get(0).getDoubleValue() + vars.get(1).getDoubleValue());
			} catch (Exception e) {
				return new Variable("Invalid");
			}
		}));
		functions.add(function("three", 3, vars -> {
			try {
				return new Variable("three", 100 * vars.get(0).getDoubleValue() + 10 * vars.get(1).getDoubleValue()
						+ vars.get(2).getDoubleValue());
			} catch (Exception e) {
				return new Variable("Invalid");
			}
		}));
		functions.add(function("len", 1, vars -> {
			try {
				return new Variable("len", vars.get(0).getArrayValue().length);
			} catch (Exception e) {
				return new Variable("Invalid");
			}
		}));
		functions.add(function("stepof", 1, vars -> {
			try {
				return new Variable("stepof", vars.get(0).getStep());
			} catch (Exception e) {
				return new Variable("Invalid");
			}
		}));
		functions.add(function("startof", 1, vars -> {
			try {
				return new Variable("startof", vars.get(0).getStart());
			} catch (Exception e) {
				return new Variable("Invalid");
			}
		}));
		functions.add(function("zero", 0, vars -> new Variable("zero", 42.0)));
		functions.add(function("pair", 1, vars -> {
			try {
				double u = vars.get(0).getDoubleValue();
				return new Variable("pair", new double[] {u, 2 * u}, 5.0, 0.5);
			} catch (Exception e) {
				return new Variable("Invalid");
			}
		}));
		functions.add(function("kind", 1, vars -> {
			Variable v = vars.get(0);
			if (v == null) {
				return new Variable("kind", -1.0);
			}
			return new Variable("kind", v.getPrimary().ordinal());
		}));
		return functions;
	}

	private static Setup withFunctions() {
		return builder -> {
			withValues(builder);
			builder.withCustomFunctions(customFunctions());
		};
	}

	// --- the cases -------------------------------------------------------------------------------------------------

	/** No variables and no custom functions: ExpressionParser's path without modify(). */
	private static void plain() {
		System.out.println("== plain");
		String[] texts = {"1+2*3", "2^3^2", "-2^2", "2*-3", "2--3", "+5", "5%3", "-5%3", "1/0", "0/0", "2(3)",
				"(2)(3)", "1 2", "1\t2", " -5", "[2}", "#3", "2#3", "", " ", "1,2", "(1,2)", "(1,2,3)", "sqrt(1,2)",
				"sqrt()", "sqrt(16)(4)", "1.5.2", ".", "1.", ".5", "007", "٣", "٣٤", "1٣", "x",
				"f(x)=x+1", "f(x)=(x)(2)", "x=5", "=5", "f)(=1", "f()=5", "f(sin)=1", "f(SIN)=1",
				"f(round)=round(2.5)", "f(a,sin)=1", "f(a,b)=(a)(b)(7)", "f(a,b,)=7", "(1", "1)", "1)(", "((1)",
				"SQRT(16)", "Sqrt(16)", "ſqrt(16)", "round(2.5)", "round(-2.5)", "abs(-3)", "foo(1)", "1e3", "$",
				"1=2", "1:2", "1?2", "(-2)", "[-2]", "{-2}"};
		for (int i = 0; i < texts.length; i++) {
			evaluate("plain." + i, texts[i], NOTHING);
		}
	}

	/** The variables x, y, a, b and p, and three with names beyond ASCII. */
	private static void values() {
		System.out.println("== values");
		Setup setup = builder -> {
			withValues(builder);
			builder.withVariable(new Variable("x٣", 7.0));
			builder.withVariable(new Variable("α", 0.5));
			builder.withVariable(new Variable("_v$1", 1.25));
		};
		String[] texts = {"x+y", "x-y*2", "a", "b", "p", "a+x", "x+a", "a+b", "b+a", "a-b", "a*b", "a/b", "-a",
				"a^2", "2^a", "a%2", "abs(-a)", "sqrt(a)", "sqrt(b)+a", "a+p", "p+a", "x+p", "p+x", "-p", "sqrt(p)",
				"p+p", "x٣*2", "α*4", "_v$1*2", "SQRT(x)", "Sqrt(a)", "f(x)=x*10", "f(q)=q+1",
				"f(q)=(q)(2)", "f(q)=q", "f(q)=-q", "f(q)=sqrt(q)", "f(q)=a+q", "x y", "xy", "x=5", "(x", "x)",
				"a(1)", "round(x)", "a[1]"};
		for (int i = 0; i < texts.length; i++) {
			evaluate("values." + i, texts[i], setup);
		}
		evaluate("values.set.0", "x*2", new Setup() {
			@Override
			public void builder(ExpressionBuilder builder) {
				builder.withVariable(new Variable("x"));
			}

			@Override
			public void calculable(Calculable calculable) {
				calculable.setVariable(new Variable("x", 3.0));
			}
		});
		evaluate("values.set.1", "f(q)=q+1", new Setup() {
			@Override
			public void builder(ExpressionBuilder builder) {
				withValues(builder);
			}

			@Override
			public void calculable(Calculable calculable) {
				calculable.setVariable(new Variable("q", 1.0));
			}
		});
		evaluate("values.set.2", "a+1", new Setup() {
			@Override
			public void builder(ExpressionBuilder builder) {
				withValues(builder);
			}

			@Override
			public void calculable(Calculable calculable) {
				calculable.setVariable(new Variable("a", 5.0));
			}
		});
		evaluate("values.set.3", "x+1", new Setup() {
			@Override
			public void builder(ExpressionBuilder builder) {
				withValues(builder);
			}

			@Override
			public void calculable(Calculable calculable) {
				calculable.setVariable(array("x", 0.0, 1.0, 1.0, 2.0));
			}
		});
		evaluate("values.twice", "x", builder -> {
			builder.withVariable(new Variable("x", 1.0));
			builder.withVariable(new Variable("x", 5.0));
		});
	}

	/** The probe's custom functions with the variables x, y, a, b and p. */
	private static void functions() {
		System.out.println("== functions");
		String[] texts = {"sum2(x,y)", "sum2(x,-1)", "sum2(x,(-1))", "sum2(x,0-1)", "sum2(x,+1)", "sum2(x,y)*2",
				"(sum2(x,y))*2", "sum2(x,y)^2", "1+sum2(x,y)", "sum2(x,y)+sum2(1,2)", "sum2(x,y)-1", "-sum2(x,y)",
				"sqrt(16)*2", "three(1,2,3)", "three(1,2)", "three(1,2,3,4)", "three(1,2,three(4,5,6))",
				"three(1,-2,-3)", "zero()", "zero()+1", "(zero())+1", "zero", "1+zero()", "len(a)", "len(b)",
				"len(x)", "len(p)", "len(a+x)", "len(a+b)", "stepof(a)", "startof(a)", "stepof(a*1)", "stepof(-a)",
				"stepof(abs(a))", "stepof(x)", "pair(x)", "pair(x)+1", "(pair(x))+1", "stepof(pair(x))", "kind(x)",
				"kind(a)", "kind(p)", "kind(a+p)", "kind(p+x)", "kind(x+p)", "f(q)=kind(q)", "f(q)=sum2(q,1)",
				"sum2(x,y),3", "SUM2(x,y)", "sum2 (x , y)", "sum2(x y)", "kind(1,2)", "sum2(len(a),stepof(b))",
				"sum2(x,y)*sum2(1,2)", "sum2(x,y)%3", "sum2[x,y}*2",
				// What QtRocket's fixes of bugs 142 and 143 make of the texts above, written so that Java reads
				// them so: the call in brackets, the sign in brackets.
				"(sum2(x,y))^2", "(sum2(x,y))+sum2(1,2)", "(sum2(x,y))-1", "(sum2(x,y))*sum2(1,2)",
				"(sum2(x,y))%3", "(sum2[x,y})*2", "sum2(x,(+1))", "three(1,(-2),(-3))"};
		for (int i = 0; i < texts.length; i++) {
			evaluate("functions." + i, texts[i], withFunctions());
		}
	}

	/** The checks of a variable's and a custom function's name, and the textual "f(...)=". */
	private static void names() throws Exception {
		System.out.println("== names");
		String[] variableNames = {"sin", "SIN", "Sin", "ſin", "round", "random", "log10", "sum2", "Sum2",
				"ſum2", "SUM٢", "mean"};
		for (int i = 0; i < variableNames.length; i++) {
			String name = variableNames[i];
			evaluate("names.variable." + i + " " + text(name), "round(2.5)", builder -> {
				builder.withVariable(new Variable(name, 9.0));
				builder.withCustomFunctions(customFunctions());
			});
		}
		String[] functionNames = {"Sqrt", "ſqrt", "log10", "LOG10", "random", "round", "mean", "expm1",
				"Expm١"};
		for (String name : functionNames) {
			try {
				function(name, 1, vars -> new Variable("f", 1.0));
				System.out.println("FUNCTION " + text(name) + " made");
			} catch (InvalidCustomFunctionException e) {
				System.out.println("FUNCTION " + text(name) + " " + exception(e));
			}
		}
		// build() writes the names of the builder's variables in front of a text that has no '=': a name with ','
		// or '=' in it changes what that text says.
		evaluate("names.prefix.0", "c+1", builder -> builder.withVariable(new Variable("c,d", 1.0)));
		evaluate("names.prefix.1", "2*3", builder -> builder.withVariable(new Variable("e=f", 1.0)));
		evaluate("names.prefix.2", "g+1", builder -> builder.withVariable(new Variable("g)", 1.0)));
		evaluate("names.prefix.3", "x=5", builder -> builder.withVariable(new Variable("x", 1.0)));
		evaluate("names.prefix.4", "f(x)=x*10", builder -> builder.withVariable(new Variable("x", 2.0)));
		// build() keeps the text it wrote, so a second build() reads only the variables of the first.
		ExpressionBuilder builder = new ExpressionBuilder("z+1");
		builder.withVariable(new Variable("x", 2.0));
		for (int i = 0; i < 2; i++) {
			try {
				Calculable calculable = builder.build();
				System.out.println("REBUILD " + i + " POSTFIX [" + text(calculable.getExpression()) + "] RESULT "
						+ describe(calculable.calculate()));
			} catch (Throwable e) {
				System.out.println("REBUILD " + i + " BUILD " + exception(e));
			}
			builder.withVariable(new Variable("z", 3.0));
		}
	}
}
