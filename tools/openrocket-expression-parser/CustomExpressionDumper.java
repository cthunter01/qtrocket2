import java.io.File;
import java.io.IOException;
import java.lang.reflect.Field;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import de.congrace.exp4j.ExpressionBuilder;
import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.rocketcomponent.FlightConfiguration;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.simulation.FlightData;
import info.openrocket.core.simulation.FlightDataBranch;
import info.openrocket.core.simulation.FlightDataType;
import info.openrocket.core.simulation.SimulationConditions;
import info.openrocket.core.simulation.SimulationStatus;
import info.openrocket.core.simulation.customexpression.CustomExpression;
import info.openrocket.core.simulation.customexpression.CustomExpressionSimulationListener;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.TestRockets;

/**
 * Writes the custom-expression goldens of QtRocket from OpenRocket's own custom expressions
 * (info.openrocket.core.simulation.customexpression, on its copy of exp4j), for the inputs of
 * custom-expression-inputs.txt (see README.md):
 * - CustomExpressionParityCases.h (unformatted; generate.sh formats it into
 *   tests/core/simulation/customexpression/): the parity cases (checkExpression() and the value of
 *   evaluateDouble() on a synthetic flight), the check cases (checkName(), checkSymbol(), checkUnit(),
 *   checkExpression() and checkAll() in a document with one expression) and the listener cases (what
 *   CustomExpressionSimulationListener.postStep() leaves in the synthetic flight);
 * - replay-<example>.json (for tests/data/goldens/custom-expressions/): the stored flight of the first
 *   simulation of an example design replayed row by row through the listener with the replay expressions.
 * Run it in en_US with OpenRocket's core on the class path and its test bootstrap class ServicesForTesting
 * compiled beside it.
 *
 * Usage: java CustomExpressionDumper <custom-expression-inputs.txt> <repository> <output directory> <commit>
 */
public class CustomExpressionDumper {

    /** The schema of the replay files (CustomExpressionReplayGoldens.h's kCustomExpressionReplaySchemaVersion). */
    private static final int REPLAY_SCHEMA_VERSION = 1;

    /** The name, symbol and unit of a parity case's expression. */
    private static final String PROBE_NAME = "Probe";
    private static final String PROBE_SYMBOL = "zz";
    private static final String PROBE_UNIT = "";

    /** The expression of the document of the check cases. */
    private static final String[] CHECK_DOCUMENT_EXPRESSION = {"Kinetic energy", "Ek", "J", ".5*m*Vt^2"};

    /** The rows and the time step option of the synthetic flight. */
    private static final int SYNTHETIC_ROWS = 21;
    private static final double SYNTHETIC_TIME_STEP = 0.05;

    /** The number of types of the synthetic flight. */
    private static final int SYNTHETIC_TYPE_COUNT = 5;

    /** The functions whose results Java's Math and a C++ libm may round differently (and '^', Math.pow). */
    private static final String[] TRANSCENDENTAL = {"exp", "log", "sin", "cos", "tan", "cbrt"};

    /** What makes QtRocket's value of a parity case differ from OpenRocket's. */
    private static final Set<String> PARITY_DIFFERENCES = Set.of("142", "143", "156", "hash");
    /** The bugs whose fixed checks refuse a check case OpenRocket accepts. */
    private static final Set<String> CHECK_FIXES = Set.of("144", "145", "146", "147");
    /** The bugs whose fixes change what the listener leaves in the flight. */
    private static final Set<String> LISTENER_DIFFERENCES = Set.of("145");

    /** The tables are written row by row, not with designated initializers. */
    private static final String NOLINT_BEGIN =
            "// NOLINTBEGIN(modernize-use-designated-initializers): a generated table, one entry per row\n";
    private static final String NOLINT_END = "// NOLINTEND(modernize-use-designated-initializers)\n";

    /** An input text: as custom-expression-inputs.txt writes it and as Java reads it. */
    private record Text(String escaped, String value) {
    }

    private static final class ParityCase {
        String comparison;
        Text text;
        int line;
        List<String> differences = List.of();
        Text equivalent;
    }

    private static final class CheckCase {
        List<String> fixes;
        Text[] fields;
        int line;
    }

    private static final class ListenerCase {
        Text[] fields;
        int line;
        List<String> differences = List.of();
        Text equivalentName;
    }

    private static final class ReplayExpression {
        String comparison;
        Text[] fields;
        int line;
    }

    private static final List<ParityCase> parityCases = new ArrayList<>();
    private static final List<CheckCase> checkCases = new ArrayList<>();
    private static final List<ListenerCase> listenerCases = new ArrayList<>();
    private static final List<ReplayExpression> replayExpressions = new ArrayList<>();
    private static final List<String> replayExamples = new ArrayList<>();

    // ------------------------------------------------------------------------------------------- the inputs

    /** The text between the '[' at @p open and the last ']' of @p line, which must end the line. */
    private static Text bracketed(String line, int open, int lineNumber) {
        if (open < 0 || line.charAt(open) != '[' || !line.endsWith("]") || line.length() < open + 2) {
            DumperText.fail("line " + lineNumber + ": no [<text>] at the end");
        }
        String escaped = line.substring(open + 1, line.length() - 1);
        return new Text(escaped, DumperText.unescape(escaped, lineNumber));
    }

    /** The four texts "[<name>] [<symbol>] [<unit>] [<expression>]" from the '[' at @p open to the end of @p line. */
    private static Text[] fourFields(String line, int open, int lineNumber) {
        Text all = bracketed(line, open, lineNumber);
        String[] parts = all.escaped().split("\\] \\[", -1);
        if (parts.length != 4) {
            DumperText.fail("line " + lineNumber + ": not [<name>] [<symbol>] [<unit>] [<expression>]");
        }
        Text[] fields = new Text[4];
        for (int i = 0; i < 4; i++) {
            fields[i] = new Text(parts[i], DumperText.unescape(parts[i], lineNumber));
        }
        return fields;
    }

    /** The words between the prefix of @p length chars and the first " [" of @p line. */
    private static List<String> words(String line, int length, int lineNumber) {
        int open = line.indexOf(" [");
        if (open < length - 1) {
            DumperText.fail("line " + lineNumber + ": no [<text>]");
        }
        String between = line.substring(Math.min(length, open), open).trim();
        return between.isEmpty() ? List.of() : List.of(between.split(" +"));
    }

    private static String comparisonOf(char c, int lineNumber) {
        String comparison = switch (c) {
            case '=' -> "EXACT";
            case '~' -> "TOLERANCE";
            case '?' -> "RANDOM";
            default -> null;
        };
        if (comparison == null) {
            DumperText.fail("line " + lineNumber + ": the comparison is one of = ~ ?");
        }
        return comparison;
    }

    /**
     * Refuses an EXACT comparison of a text that Math.pow ('^') or a transcendental function computes,
     * and a RANDOM one of a text without random().
     */
    private static void checkComparison(String comparison, String text, int lineNumber) {
        String lower = text.toLowerCase(Locale.ROOT);
        boolean inexact = lower.indexOf('^') >= 0;
        for (String name : TRANSCENDENTAL) {
            inexact |= lower.contains(name);
        }
        if (comparison.equals("EXACT") && inexact) {
            DumperText.fail("line " + lineNumber + ": '^' and the transcendental functions compare with ~");
        }
        if (comparison.equals("RANDOM") && !lower.contains("random")) {
            DumperText.fail("line " + lineNumber + ": ? is for random()");
        }
    }

    private static void readInputs(Path path) throws IOException {
        List<String> lines = Files.readAllLines(path, StandardCharsets.UTF_8);
        Set<String> parityTexts = new HashSet<>();
        Set<String> checkTexts = new HashSet<>();
        Object last = null;
        for (int n = 0; n < lines.size(); n++) {
            String line = lines.get(n);
            int number = n + 1;
            if (line.isEmpty() || line.startsWith("#")) {
                continue;
            }
            if (line.length() > 2 && "=~?".indexOf(line.charAt(0)) >= 0 && line.charAt(1) == ' ') {
                ParityCase c = new ParityCase();
                c.comparison = comparisonOf(line.charAt(0), number);
                c.text = bracketed(line, 2, number);
                c.line = number;
                checkComparison(c.comparison, c.text.value(), number);
                if (!parityTexts.add(c.text.value())) {
                    DumperText.fail("line " + number + ": the input [" + c.text.escaped() + "] is there twice");
                }
                parityCases.add(c);
                last = c;
            } else if (line.startsWith("> ")) {
                List<String> differences = words(line, 2, number);
                Text equivalent = bracketed(line, line.indexOf(" [") + 1, number);
                if (differences.isEmpty()) {
                    DumperText.fail("line " + number + ": > needs the reasons of the difference");
                }
                if (last instanceof ParityCase c && c.differences.isEmpty()) {
                    if (!PARITY_DIFFERENCES.containsAll(differences)) {
                        DumperText.fail("line " + number + ": a parity case differs by " + PARITY_DIFFERENCES);
                    }
                    if (equivalent.value().equals(c.text.value())) {
                        DumperText.fail("line " + number + ": the equivalent is the input itself");
                    }
                    checkComparison(c.comparison, equivalent.value(), number);
                    c.differences = differences;
                    c.equivalent = equivalent;
                } else if (last instanceof ListenerCase c && c.differences.isEmpty()) {
                    if (!LISTENER_DIFFERENCES.containsAll(differences)) {
                        DumperText.fail("line " + number + ": a listener case differs by " + LISTENER_DIFFERENCES);
                    }
                    c.differences = differences;
                    c.equivalentName = equivalent;
                } else {
                    DumperText.fail("line " + number + ": > follows a parity or a listener case (once)");
                }
                last = null;
            } else if (line.startsWith("C ")) {
                CheckCase c = new CheckCase();
                c.fixes = words(line, 2, number);
                if (!CHECK_FIXES.containsAll(c.fixes)) {
                    DumperText.fail("line " + number + ": a check case is refused by the fixes of " + CHECK_FIXES);
                }
                c.fields = fourFields(line, line.indexOf(" [") + 1, number);
                c.line = number;
                String key = c.fields[0].value() + "\0" + c.fields[1].value() + "\0" + c.fields[2].value() + "\0"
                        + c.fields[3].value();
                if (!checkTexts.add(key)) {
                    DumperText.fail("line " + number + ": the check case is there twice");
                }
                checkCases.add(c);
                last = null;
            } else if (line.startsWith("L [")) {
                ListenerCase c = new ListenerCase();
                c.fields = fourFields(line, 2, number);
                c.line = number;
                listenerCases.add(c);
                last = c;
            } else if (line.length() > 4 && line.startsWith("E ") && line.charAt(3) == ' ') {
                ReplayExpression e = new ReplayExpression();
                e.comparison = comparisonOf(line.charAt(2), number);
                if (e.comparison.equals("RANDOM")) {
                    DumperText.fail("line " + number + ": a replay expression is no random()");
                }
                e.fields = fourFields(line, 4, number);
                e.line = number;
                checkComparison(e.comparison, e.fields[3].value(), number);
                replayExpressions.add(e);
                last = null;
            } else if (line.startsWith("R [")) {
                replayExamples.add(bracketed(line, 2, number).value());
                last = null;
            } else {
                DumperText.fail("line " + number + ": not a case (see the head of the file)");
            }
        }
    }

    // --------------------------------------------------------------------------------- OpenRocket's answers

    /** The bits of @p value as a C++ literal. */
    private static String bits(double value) {
        return String.format("0x%016XULL", Double.doubleToRawLongBits(value));
    }

    /**
     * The types of the synthetic flight, in the order of the tables. Not a constant: FlightDataType takes its
     * names from the translator when it is first used, which must be after setUpOpenRocket().
     */
    private static FlightDataType[] syntheticTypes() {
        return new FlightDataType[] {FlightDataType.TYPE_TIME, FlightDataType.TYPE_ALTITUDE, FlightDataType.TYPE_MASS,
                FlightDataType.TYPE_VELOCITY_Z, FlightDataType.TYPE_VELOCITY_TOTAL};
    }

    /**
     * The synthetic flight of the parity and listener cases: a status over a branch of 21 rows, for i = 0..20
     * t = 0.05 i, h = 3 i + 0.25 i^2, m = 0.1 - 0.001 i, Vz = i - 5 and Vt = |i - 5| + 1, of a simulation whose
     * time step option is 0.05 (the range expressions sample at it).
     */
    private static SimulationStatus syntheticStatus() {
        Rocket rocket = TestRockets.makeEstesAlphaIII();
        FlightConfiguration config = rocket.getFlightConfigurationByIndex(0, false);
        Simulation simulation = new Simulation(OpenRocketDocumentFactory.createDocumentFromRocket(rocket), rocket);
        simulation.getOptions().setTimeStep(SYNTHETIC_TIME_STEP);
        SimulationConditions conditions = new SimulationConditions();
        conditions.setSimulation(simulation);
        SimulationStatus status = new SimulationStatus(config, conditions);
        FlightDataBranch branch = new FlightDataBranch("test", FlightDataType.TYPE_TIME);
        for (int i = 0; i < SYNTHETIC_ROWS; i++) {
            branch.addPoint();
            branch.setValue(FlightDataType.TYPE_TIME, i * 0.05);
            branch.setValue(FlightDataType.TYPE_ALTITUDE, 3 * i + 0.25 * i * i);
            branch.setValue(FlightDataType.TYPE_MASS, 0.1 - 0.001 * i);
            branch.setValue(FlightDataType.TYPE_VELOCITY_Z, i - 5);
            branch.setValue(FlightDataType.TYPE_VELOCITY_TOTAL, Math.abs(i - 5) + 1);
        }
        status.setFlightDataBranch(branch);
        return status;
    }

    private static Object field(Object object, Class<?> c, String name) throws ReflectiveOperationException {
        Field f = c.getDeclaredField(name);
        f.setAccessible(true);
        return f.get(object);
    }

    /**
     * The text the builder of @p e translates, made by setExpression() (subTimeIndexes() then subTimeRanges()):
     * the sub-expressions' hash() names replaced by $0, $1, ... in the order of the list of sub-expressions,
     * one name for each distinct hash. Read before anything builds: build() rewrites the builder's text.
     */
    @SuppressWarnings("unchecked")
    private static String substitutedText(CustomExpression e) throws ReflectiveOperationException {
        ExpressionBuilder builder = (ExpressionBuilder) field(e, CustomExpression.class, "builder");
        String text = (String) field(builder, ExpressionBuilder.class, "expression");
        List<CustomExpression> subs = (List<CustomExpression>) field(e, CustomExpression.class, "subExpressions");
        Map<String, String> names = new LinkedHashMap<>();
        for (CustomExpression sub : subs) {
            names.putIfAbsent(sub.hash(), "$" + names.size());
        }
        List<String> hashes = new ArrayList<>(names.keySet());
        hashes.sort(Comparator.comparingInt(String::length).reversed());
        StringBuilder out = new StringBuilder();
        int i = 0;
        while (i < text.length()) {
            String match = null;
            for (String hash : hashes) {
                if (text.startsWith(hash, i)) {
                    match = hash;
                    break;
                }
            }
            if (match == null) {
                out.append(text.charAt(i++));
            } else {
                out.append(names.get(match));
                i += match.length();
            }
        }
        return out.toString();
    }

    /** What OpenRocket makes of a parity case's text. */
    private record ParityOutcome(boolean check, String substituted, String failure, double value) {
    }

    /**
     * The expression @p text named PROBE_NAME (symbol PROBE_SYMBOL, unit PROBE_UNIT) in a new document, as the
     * scout's probe asked: made, checkExpression(), then evaluateDouble() on the synthetic flight (its exception's
     * simple name when it throws).
     */
    private static ParityOutcome parityOutcome(String text, SimulationStatus status)
            throws ReflectiveOperationException {
        OpenRocketDocument doc = OpenRocketDocumentFactory.createNewRocket();
        CustomExpression e = new CustomExpression(doc, PROBE_NAME, PROBE_SYMBOL, PROBE_UNIT, text);
        String substituted = substitutedText(e);
        boolean check = e.checkExpression();
        try {
            return new ParityOutcome(check, substituted, "", e.evaluateDouble(status));
        } catch (Exception exception) {
            return new ParityOutcome(check, substituted, exception.getClass().getSimpleName(), 0.0);
        }
    }

    private static String parityRows() throws ReflectiveOperationException {
        SimulationStatus status = syntheticStatus();
        StringBuilder rows = new StringBuilder();
        for (ParityCase c : parityCases) {
            ParityOutcome o = parityOutcome(c.text.value(), status);
            boolean noValue = !o.failure().isEmpty() || c.comparison.equals("RANDOM");
            rows.append("    {").append(DumperText.cppUtf8Literal(c.text.value())).append(", ")
                    .append(DumperText.cppAsciiLiteral(c.text.escaped())).append(", CustomExpressionComparison::")
                    .append(c.comparison).append(", ").append(o.check()).append(", ")
                    .append(DumperText.cppUtf8Literal(o.substituted())).append(", \"").append(o.failure())
                    .append("\", ").append(noValue ? "0x0ULL" : bits(o.value())).append(", \"")
                    .append(String.join(" ", c.differences)).append("\", ");
            if (c.equivalent == null) {
                rows.append("\"\", 0x0ULL");
            } else {
                ParityOutcome e = parityOutcome(c.equivalent.value(), status);
                if (!e.failure().isEmpty()) {
                    DumperText.fail("line " + c.line + ": the equivalent throws " + e.failure());
                }
                rows.append(DumperText.cppUtf8Literal(c.equivalent.value())).append(", ").append(bits(e.value()));
            }
            rows.append("},\n");
        }
        return rows.toString();
    }

    private static String checkRows() {
        OpenRocketDocument doc = OpenRocketDocumentFactory.createNewRocket();
        CustomExpression ek = new CustomExpression(doc, CHECK_DOCUMENT_EXPRESSION[0], CHECK_DOCUMENT_EXPRESSION[1],
                CHECK_DOCUMENT_EXPRESSION[2], CHECK_DOCUMENT_EXPRESSION[3]);
        ek.addToDocument();
        if (doc.getCustomExpressions().size() != 1) {
            DumperText.fail("the expression of the check document was not added");
        }
        StringBuilder rows = new StringBuilder();
        for (CheckCase c : checkCases) {
            CustomExpression e = new CustomExpression(doc, c.fields[0].value(), c.fields[1].value(),
                    c.fields[2].value(), c.fields[3].value());
            boolean name = e.checkName();
            boolean symbol = e.checkSymbol();
            boolean unit = e.checkUnit();
            boolean expression = e.checkExpression();
            boolean all = e.checkAll();
            for (String fix : c.fixes) {
                boolean accepted = fix.equals("145") ? name : symbol;
                if (!accepted) {
                    DumperText.fail("line " + c.line + ": OpenRocket already refuses what the fix of bug " + fix
                            + " refuses");
                }
            }
            rows.append("    {");
            for (Text f : c.fields) {
                rows.append(DumperText.cppUtf8Literal(f.value())).append(", ");
            }
            rows.append(name).append(", ").append(symbol).append(", ").append(unit).append(", ").append(expression)
                    .append(", ").append(all).append(", \"").append(String.join(" ", c.fixes)).append("\"},\n");
        }
        return rows.toString();
    }

    /** What the listener leaves in the synthetic flight. */
    private record ListenerOutcome(String failure, double[] last, double value, int typeCount) {
    }

    private static ListenerOutcome listenerOutcome(String name, Text[] fields) {
        SimulationStatus status = syntheticStatus();
        OpenRocketDocument doc = OpenRocketDocumentFactory.createNewRocket();
        CustomExpression e = new CustomExpression(doc, name, fields[1].value(), fields[2].value(), fields[3].value());
        String failure = "";
        try {
            new CustomExpressionSimulationListener(List.of(e)).postStep(status);
        } catch (Exception exception) {
            failure = exception.getClass().getSimpleName();
        }
        FlightDataBranch branch = status.getFlightDataBranch();
        double[] last = new double[SYNTHETIC_TYPE_COUNT];
        for (int i = 0; i < last.length; i++) {
            last[i] = branch.getLast(syntheticTypes()[i]);
        }
        return new ListenerOutcome(failure, last, branch.getLast(e.getType()), branch.getTypes().length);
    }

    private static String bitsArray(double[] values) {
        StringBuilder s = new StringBuilder("{{");
        for (int i = 0; i < values.length; i++) {
            s.append(i == 0 ? "" : ", ").append(bits(values[i]));
        }
        return s.append("}}").toString();
    }

    private static String listenerRows() {
        StringBuilder rows = new StringBuilder();
        for (ListenerCase c : listenerCases) {
            ListenerOutcome o = listenerOutcome(c.fields[0].value(), c.fields);
            rows.append("    {");
            for (Text f : c.fields) {
                rows.append(DumperText.cppUtf8Literal(f.value())).append(", ");
            }
            rows.append("\"").append(o.failure()).append("\", ").append(bitsArray(o.last())).append(", ")
                    .append(bits(o.value())).append(", ").append(o.typeCount()).append(", \"")
                    .append(String.join(" ", c.differences)).append("\", ");
            if (c.equivalentName == null) {
                rows.append("\"\", {}");
            } else {
                ListenerOutcome e = listenerOutcome(c.equivalentName.value(), c.fields);
                if (!e.failure().isEmpty()) {
                    DumperText.fail("line " + c.line + ": the equivalent throws " + e.failure());
                }
                rows.append(DumperText.cppUtf8Literal(c.equivalentName.value())).append(", ")
                        .append(bitsArray(e.last()));
            }
            rows.append("},\n");
        }
        return rows.toString();
    }

    private static String syntheticRows() {
        SimulationStatus status = syntheticStatus();
        FlightDataBranch branch = status.getFlightDataBranch();
        StringBuilder rows = new StringBuilder();
        for (int row = 0; row < SYNTHETIC_ROWS; row++) {
            double[] values = new double[SYNTHETIC_TYPE_COUNT];
            for (int i = 0; i < values.length; i++) {
                values[i] = branch.getByIndex(syntheticTypes()[i], row);
            }
            rows.append("    ").append(bitsArray(values)).append(",\n");
        }
        return rows.toString();
    }

    // ------------------------------------------------------------------------------------------- the header

    /** The initializer of a std::string_view constant: {"text"}, or {} for no text (clang-tidy refuses ""). */
    private static String braced(String text) {
        return text.isEmpty() ? "{}" : "{" + DumperText.cppUtf8Literal(text) + "}";
    }

    private static String header() throws ReflectiveOperationException {
        String java = System.getProperty("java.version");
        StringBuilder symbols = new StringBuilder();
        for (FlightDataType type : syntheticTypes()) {
            symbols.append(symbols.length() == 0 ? "" : ", ").append(DumperText.cppUtf8Literal(type.getSymbol()));
        }
        StringBuilder out = new StringBuilder();
        out.append("#pragma once\n\n");
        out.append("// GENERATED by tools/openrocket-expression-parser/CustomExpressionDumper.java from\n");
        out.append("// tools/openrocket-expression-parser/custom-expression-inputs.txt: do not edit by hand (README.md\n");
        out.append("// there says how to regenerate it). What OpenRocket's custom expressions (its\n");
        out.append("// simulation/customexpression on its copy of exp4j; commit of tests/data/goldens/manifest.json,\n");
        out.append("// Java ").append(java).append(", en_US) make of each input. Test-only.\n");
        out.append("//\n");
        out.append("// Three tables:\n");
        out.append("// - kCustomExpressionParityCases: an expression named kCustomExpressionProbeName, with the symbol\n");
        out.append("//   kCustomExpressionProbeSymbol and the unit kCustomExpressionProbeUnit, made in a new document\n");
        out.append("//   (OpenRocketDocumentFactory.createNewRocket(): its flight data types are the 71 built-in ones),\n");
        out.append("//   then checkExpression(), then evaluateDouble() of a status whose flight data branch is the\n");
        out.append("//   synthetic flight (kCustomExpressionSyntheticFlight) of a simulation whose time step option is\n");
        out.append("//   kCustomExpressionSyntheticTimeStep.\n");
        out.append("// - kCustomExpressionCheckCases: an expression made in a new document that holds one expression,\n");
        out.append("//   kCustomExpressionCheckDocumentExpression, then checkName(), checkSymbol(), checkUnit(),\n");
        out.append("//   checkExpression() and checkAll(), in that order.\n");
        out.append("// - kCustomExpressionListenerCases: an expression made in a new document, then one postStep() of a\n");
        out.append("//   CustomExpressionSimulationListener of that expression alone over a fresh synthetic flight.\n");
        out.append("//\n");
        out.append("// Where a fix of QtRocket makes its answer differ from OpenRocket's, a case says why and, for a\n");
        out.append("// value, what OpenRocket answers for an equivalent input: QtRocket's fixed answer of the input is\n");
        out.append("// OpenRocket's answer of the equivalent. A failure is the simple name of the exception OpenRocket\n");
        out.append("// throws where QtRocket gives NaN (OpenRocket bug 152).\n\n");
        out.append("#include <array>\n#include <cstddef>\n#include <cstdint>\n#include <string_view>\n\n");
        out.append("namespace QtRocket::Test\n{\n\n");
        out.append("/// How a case compares QtRocket's value with OpenRocket's.\n");
        out.append("enum class CustomExpressionComparison\n{\n");
        out.append("    EXACT,      ///< bit for bit, a NaN as any NaN: only + - * / % and sqrt are involved\n");
        out.append("    TOLERANCE,  ///< within a tolerance: Math.pow ('^') or a transcendental function is involved\n");
        out.append("    RANDOM,     ///< only whether the input checks: random()\n");
        out.append("};\n\n");
        out.append("/// The name, symbol and unit of the expression of a parity case.\n");
        out.append("inline constexpr std::string_view kCustomExpressionProbeName").append(braced(PROBE_NAME))
                .append(";\n");
        out.append("inline constexpr std::string_view kCustomExpressionProbeSymbol").append(braced(PROBE_SYMBOL))
                .append(";\n");
        out.append("inline constexpr std::string_view kCustomExpressionProbeUnit").append(braced(PROBE_UNIT))
                .append(";\n\n");
        out.append("/// The time step option of the synthetic flight's simulation, at which a range samples.\n");
        out.append("inline constexpr double kCustomExpressionSyntheticTimeStep = ").append(SYNTHETIC_TIME_STEP)
                .append(";\n\n");
        out.append("/// The symbols of the synthetic flight's types, in the order of its rows: time, altitude, mass,\n");
        out.append("/// vertical velocity and total velocity.\n");
        out.append("inline constexpr std::array<std::string_view, ").append(SYNTHETIC_TYPE_COUNT)
                .append("> kCustomExpressionSyntheticSymbols{").append(symbols).append("};\n\n");
        out.append("/// The synthetic flight, as Double.doubleToRawLongBits() of its values: for i = 0..20, t = 0.05 i,\n");
        out.append("/// h = 3 i + 0.25 i^2, m = 0.1 - 0.001 i, Vz = i - 5 and Vt = |i - 5| + 1 (in Java's arithmetic).\n");
        out.append("// clang-format off\n");
        out.append("inline constexpr std::array<std::array<std::uint64_t, ").append(SYNTHETIC_TYPE_COUNT).append(">, ")
                .append(SYNTHETIC_ROWS).append("> kCustomExpressionSyntheticFlight{{\n");
        out.append(syntheticRows());
        out.append("}};\n// clang-format on\n\n");

        out.append("/// An input and what OpenRocket makes of it.\n");
        out.append("struct CustomExpressionParityCase\n{\n");
        out.append("    /// The expression, UTF-8.\n    std::string_view expression;\n");
        out.append("    /// The expression as custom-expression-inputs.txt writes it (escapes for anything but printable\n");
        out.append("    /// ASCII).\n    std::string_view escaped;\n");
        out.append("    CustomExpressionComparison comparison;\n");
        out.append("    /// checkExpression().\n    bool check;\n");
        out.append("    /// The text OpenRocket translates after it replaced the index and range sub-expressions\n");
        out.append("    /// (\"h[0.5]\", \"h[0:t]\") with their hash() names, here named $0, $1, ... in the order it made\n");
        out.append("    /// them (the index expressions first), one name for each distinct hash.\n");
        out.append("    std::string_view substituted;\n");
        out.append("    /// The simple name of the exception evaluateDouble() throws, or empty.\n");
        out.append("    std::string_view failure;\n");
        out.append("    /// Double.doubleToRawLongBits() of evaluateDouble() (0 when it throws or for RANDOM).\n");
        out.append("    std::uint64_t bits;\n");
        out.append("    /// Why QtRocket's value differs, or empty: the numbers of the OpenRocket bugs QtRocket fixes\n");
        out.append("    /// (142: a custom function followed by an operator; 143: a sign after ','; 156: an operator or\n");
        out.append("    /// a function keeps a range's start and step), \"hash\" (QtRocket names the sub-expressions $0,\n");
        out.append("    /// $1, ... where two of OpenRocket's hash() names are equal), separated by spaces.\n");
        out.append("    std::string_view differences;\n");
        out.append("    /// With differences: an input OpenRocket evaluates as QtRocket evaluates this one.\n");
        out.append("    std::string_view equivalent;\n");
        out.append("    /// Double.doubleToRawLongBits() of OpenRocket's evaluateDouble() of the equivalent.\n");
        out.append("    std::uint64_t equivalentBits;\n};\n\n");
        out.append("/// The parity cases of custom-expression-inputs.txt, in its order.\n");
        out.append("// clang-format off\n").append(NOLINT_BEGIN);
        out.append("inline constexpr std::array<CustomExpressionParityCase, ").append(parityCases.size())
                .append("> kCustomExpressionParityCases{{\n");
        out.append(parityRows());
        out.append("}};\n").append(NOLINT_END).append("// clang-format on\n\n");

        out.append("/// The expression (name, symbol, unit, expression) of the check cases' document.\n");
        out.append("inline constexpr std::array<std::string_view, 4> kCustomExpressionCheckDocumentExpression{");
        for (int i = 0; i < 4; i++) {
            out.append(i == 0 ? "" : ", ").append(DumperText.cppUtf8Literal(CHECK_DOCUMENT_EXPRESSION[i]));
        }
        out.append("};\n\n");
        out.append("/// An expression and OpenRocket's checks of it.\n");
        out.append("struct CustomExpressionCheckCase\n{\n");
        out.append("    std::string_view name;\n    std::string_view symbol;\n    std::string_view unit;\n");
        out.append("    std::string_view expression;\n");
        out.append("    bool             checkName;\n    bool             checkSymbol;\n    bool             checkUnit;\n");
        out.append("    bool             checkExpression;\n    bool             checkAll;\n");
        out.append("    /// The numbers of the OpenRocket bugs whose fixes refuse what OpenRocket accepts here,\n");
        out.append("    /// separated by spaces, or empty: 144 (a symbol another type of the document has), 146 (a\n");
        out.append("    /// symbol named like a function, ignoring case) and 147 (a symbol that is not one name of\n");
        out.append("    /// exp4j) refuse the symbol, 145 (a name another type of the document has, ignoring case) the\n");
        out.append("    /// name; checkAll() then refuses too.\n");
        out.append("    std::string_view fixes;\n};\n\n");
        out.append("/// The check cases of custom-expression-inputs.txt, in its order.\n");
        out.append("// clang-format off\n").append(NOLINT_BEGIN);
        out.append("inline constexpr std::array<CustomExpressionCheckCase, ").append(checkCases.size())
                .append("> kCustomExpressionCheckCases{{\n");
        out.append(checkRows());
        out.append("}};\n").append(NOLINT_END).append("// clang-format on\n\n");

        out.append("/// An expression and what the listener leaves in the synthetic flight.\n");
        out.append("struct CustomExpressionListenerCase\n{\n");
        out.append("    std::string_view name;\n    std::string_view symbol;\n    std::string_view unit;\n");
        out.append("    std::string_view expression;\n");
        out.append("    /// The simple name of the exception postStep() throws, or empty.\n");
        out.append("    std::string_view failure;\n");
        out.append("    /// The bits of the last value of the synthetic flight's types after postStep(), in the order\n");
        out.append("    /// of kCustomExpressionSyntheticSymbols.\n");
        out.append("    std::array<std::uint64_t, ").append(SYNTHETIC_TYPE_COUNT).append("> last;\n");
        out.append("    /// The bits of the last value of the expression's type (getType()) after postStep().\n");
        out.append("    std::uint64_t value;\n");
        out.append("    /// How many types the flight has after postStep().\n");
        out.append("    std::size_t typeCount;\n");
        out.append("    /// Why QtRocket's flight differs, or empty: 145 (the expression is named like a built-in\n");
        out.append("    /// type, ignoring case, and OpenRocket writes its values into that type's column).\n");
        out.append("    std::string_view differences;\n");
        out.append("    /// With differences: a name with which OpenRocket leaves the synthetic flight's types as\n");
        out.append("    /// QtRocket leaves them for this case, and the bits of their last values then.\n");
        out.append("    std::string_view equivalentName;\n");
        out.append("    std::array<std::uint64_t, ").append(SYNTHETIC_TYPE_COUNT).append("> equivalentLast;\n};\n\n");
        out.append("/// The listener cases of custom-expression-inputs.txt, in its order.\n");
        out.append("// clang-format off\n").append(NOLINT_BEGIN);
        out.append("inline constexpr std::array<CustomExpressionListenerCase, ").append(listenerCases.size())
                .append("> kCustomExpressionListenerCases{{\n");
        out.append(listenerRows());
        out.append("}};\n").append(NOLINT_END).append("// clang-format on\n\n");
        out.append("}  // namespace QtRocket::Test\n");
        return out.toString();
    }

    // ----------------------------------------------------------------------------------------- the replays

    /** A JSON string of @p s: the escapes of JSON, anything beyond printable ASCII as \\uXXXX. */
    private static String jsonString(String s) {
        StringBuilder out = new StringBuilder("\"");
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (c == '"' || c == '\\') {
                out.append('\\').append(c);
            } else if (c >= 0x20 && c < 0x7F) {
                out.append(c);
            } else {
                out.append(String.format("\\u%04x", (int) c));
            }
        }
        return out.append('"').toString();
    }

    /**
     * A JSON number of @p value as Double.toString() writes it, or the string "NaN", "Infinity" or "-Infinity".
     * Fails unless the text reads back to the same bits (as a correctly rounded reader reads it).
     */
    private static String jsonNumber(double value) {
        if (Double.isNaN(value)) {
            return "\"NaN\"";
        }
        if (Double.isInfinite(value)) {
            return value > 0 ? "\"Infinity\"" : "\"-Infinity\"";
        }
        String text = Double.toString(value);
        if (Double.doubleToRawLongBits(Double.parseDouble(text)) != Double.doubleToRawLongBits(value)) {
            DumperText.fail("Double.toString(" + bits(value) + ") does not read back");
        }
        return text;
    }

    /** The name of the replay file of @p example: "A simple model rocket.ork" -> "a-simple-model-rocket". */
    private static String slug(String example) {
        String base = example.endsWith(".ork") ? example.substring(0, example.length() - 4) : example;
        return base.toLowerCase(Locale.ROOT).replaceAll("[^a-z0-9]+", "-").replaceAll("^-|-$", "");
    }

    private static String replay(File repo, String example, String commit) throws Exception {
        OpenRocketDocument doc = new GeneralRocketLoader(new File(repo, "data/examples/" + example)).load();
        Simulation sim = doc.getSimulations().get(0);
        FlightData data = sim.getSimulatedData();
        if (data == null || data.getBranchCount() == 0) {
            DumperText.fail(example + ": the first simulation has no stored flight");
        }
        List<CustomExpression> expressions = new ArrayList<>();
        for (ReplayExpression r : replayExpressions) {
            CustomExpression e = new CustomExpression(doc, r.fields[0].value(), r.fields[1].value(),
                    r.fields[2].value(), r.fields[3].value());
            if (!e.checkAll()) {
                DumperText.fail("line " + r.line + ": OpenRocket refuses the replay expression in " + example);
            }
            int before = doc.getCustomExpressions().size();
            e.addToDocument();
            if (doc.getCustomExpressions().size() != before + 1) {
                DumperText.fail("line " + r.line + ": the replay expression was not added to " + example);
            }
            expressions.add(e);
        }
        // As after a reload: each expression knows the symbols of all the others.
        for (CustomExpression e : expressions) {
            e.setExpression(e.getExpressionString());
        }
        double timeStep = sim.getOptions().getTimeStep();

        StringBuilder out = new StringBuilder("{\n");
        out.append("  \"schemaVersion\": ").append(REPLAY_SCHEMA_VERSION).append(",\n");
        out.append("  \"generator\": \"tools/openrocket-expression-parser/CustomExpressionDumper.java\",\n");
        out.append("  \"openrocket\": {\"commit\": ").append(jsonString(commit)).append(", \"java\": ")
                .append(jsonString(System.getProperty("java.version"))).append("},\n");
        out.append("  \"example\": ").append(jsonString(example)).append(",\n");
        out.append("  \"simulation\": {\"index\": 0, \"name\": ").append(jsonString(sim.getName()))
                .append(", \"timeStep\": ").append(jsonNumber(timeStep)).append("},\n");
        out.append("  \"expressions\": [\n");
        for (int i = 0; i < replayExpressions.size(); i++) {
            ReplayExpression r = replayExpressions.get(i);
            out.append("    {\"name\": ").append(jsonString(r.fields[0].value())).append(", \"symbol\": ")
                    .append(jsonString(r.fields[1].value())).append(", \"unit\": ")
                    .append(jsonString(r.fields[2].value())).append(", \"expression\": ")
                    .append(jsonString(r.fields[3].value())).append(", \"comparison\": ")
                    .append(jsonString(r.comparison)).append("}").append(i + 1 < replayExpressions.size() ? ",\n" : "\n");
        }
        out.append("  ],\n");
        out.append("  \"branches\": [\n");
        for (int b = 0; b < data.getBranchCount(); b++) {
            FlightDataBranch stored = data.getBranch(b);
            FlightDataType[] types = stored.getTypes();
            SimulationConditions conditions = new SimulationConditions();
            conditions.setSimulation(sim);
            SimulationStatus status = new SimulationStatus(sim.getActiveConfiguration(), conditions);
            FlightDataBranch branch = new FlightDataBranch("replay", FlightDataType.TYPE_TIME);
            status.setFlightDataBranch(branch);
            CustomExpressionSimulationListener listener = new CustomExpressionSimulationListener(expressions);

            out.append("    {\n");
            out.append("      \"name\": ").append(jsonString(stored.getName())).append(",\n");
            out.append("      \"types\": [");
            for (int i = 0; i < types.length; i++) {
                out.append(i == 0 ? "" : ", ").append(jsonString(types[i].getName()));
            }
            out.append("],\n");
            out.append("      \"columns\": [").append(jsonString(FlightDataType.TYPE_TIME.getSymbol()));
            for (ReplayExpression r : replayExpressions) {
                out.append(", ").append(jsonString(r.fields[1].value()));
            }
            out.append("],\n");
            out.append("      \"rows\": [\n");
            int rows = stored.getLength();
            for (int row = 0; row < rows; row++) {
                branch.addPoint();
                for (FlightDataType type : types) {
                    branch.setValue(type, stored.getByIndex(type, row));
                }
                listener.postStep(status);
                out.append("        [").append(jsonNumber(branch.getLast(FlightDataType.TYPE_TIME)));
                for (CustomExpression e : expressions) {
                    out.append(", ").append(jsonNumber(branch.getLast(e.getType())));
                }
                out.append(row + 1 < rows ? "],\n" : "]\n");
            }
            out.append("      ]\n");
            out.append(b + 1 < data.getBranchCount() ? "    },\n" : "    }\n");
            System.err.println(example + ": branch " + b + " '" + stored.getName() + "' " + rows + " rows replayed");
        }
        out.append("  ]\n}\n");
        return out.toString();
    }

    // ---------------------------------------------------------------------------------------------- main

    private static void setUpOpenRocket(File repo) throws Exception {
        System.setProperty("openrocket.3d.disable", "true");
        ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
        for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase
                .readDatabase(new File(repo, "data/motors/initial_motors.db"))) {
            motors.addMotor(motor);
        }
        ComponentPresetDatabase presets = new ComponentPresetDatabase();
        Module overrides = new AbstractModule() {
            @Override
            protected void configure() {
                bind(ComponentPresetDao.class).toInstance(presets);
                bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
                bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
            }
        };
        Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
                new PluginModule()));
    }

    public static void main(String[] args) throws Exception {
        if (args.length != 4) {
            DumperText.fail("usage: CustomExpressionDumper <custom-expression-inputs.txt> <repository> "
                    + "<output directory> <commit>");
        }
        if (!Locale.getDefault().equals(Locale.US)) {
            DumperText.fail("run in en_US (-Duser.language=en -Duser.country=US), not " + Locale.getDefault());
        }
        readInputs(Path.of(args[0]));
        File repo = new File(args[1]);
        Path outDir = Path.of(args[2]);
        String commit = args[3];
        if (replayExpressions.isEmpty() || replayExamples.isEmpty()) {
            DumperText.fail("no replay expressions or examples");
        }
        setUpOpenRocket(repo);

        long start = System.nanoTime();
        Files.writeString(outDir.resolve("CustomExpressionParityCases.h"), header(), StandardCharsets.UTF_8);
        System.err.println(parityCases.size() + " parity cases, " + checkCases.size() + " check cases, "
                + listenerCases.size() + " listener cases in " + (System.nanoTime() - start) / 1000000 + " ms");
        for (String example : replayExamples) {
            start = System.nanoTime();
            Files.writeString(outDir.resolve("replay-" + slug(example) + ".json"), replay(repo, example, commit),
                    StandardCharsets.UTF_8);
            System.err.println(example + " replayed in " + (System.nanoTime() - start) / 1000000 + " ms");
        }
        System.exit(0);
    }
}
