// The inputs of the interop check whose saves the GUI tests write (guiInteropInputs() of
// GuiInteropInputs.h): the names InteropCheck (tools/openrocket-goldens/src/main/java/info/
// qtrocket/goldens/InteropCheck.java: GUI_INPUT, "gui-" and each of GUI_TAB_SCENARIOS, then the
// inputs of GUI_RUNS, then GUI_DOCPREFS_INPUT, then the inputs of GUI_EDITS, then GUI_IMPORT_INPUT
// and GUI_EXPORT_INPUT) gives the GUI's saves, which no manifest lists. The
// core's writer of the interop saves (OrkInteropSaves of ork_interop_saves_tests.cpp) removes the
// files of these inputs as the saves of an earlier run, and InteropCheck fails on an .ork or .rkt
// file of no input it knows: the two lists have to name the same inputs. CI has no Java and never
// runs the check, so this test reads the constants from InteropCheck.java's source as it is written
// there (their string literals) and holds guiInteropInputs() to them, and both to the list below.
// The same for the table of the 3D document preferences that the GUI's writer of
// GUI_DOCPREFS_INPUT sets and InteropCheck expects in its save (kGuiDocprefs,
// InteropCheck.GUI_DOCPREFS) and for the example it opens (kGuiDocprefsExample,
// GUI_DOCPREFS_EXAMPLE); and the table's values are away from their defaults, so that View
// settings stores each one. And for Milestone 7's examples the GUI changes (kGuiEdits,
// InteropCheck.GUI_EDITS): each one's input, example and run (runsFirstSimulation against the
// Set.of() of GuiEdit's "ran"), the custom expressions the writer of
// gui-run-custom-expressions makes (kGuiCustomExpressions, GUI_CUSTOM_EXPRESSIONS), the
// optimizer golden whose optimum the writer of gui-optimized applies (kGuiOptimizedCase,
// GUI_OPTIMIZED_CASE) and the Monte Carlo settings the writer of gui-landing-dispersion types
// (kGuiLandingDispersionRuns, kGuiLandingDispersionSeed and kGuiLandingDispersionSpreads;
// GUI_LANDING_DISPERSION_RUNS, GUI_LANDING_DISPERSION_SEED and GUI_LANDING_DISPERSION_SPREADS),
// which are settings OpenRocket's dialog can make. And for Milestone 8's two of the RockSim format:
// the file the GUI imports and the example it exports (kGuiRockSimImportFile and
// kGuiRockSimExportExample; GUI_IMPORT_FILE and GUI_EXPORT_EXAMPLE).

#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GuiInteropInputs.h"

namespace QtRocket
{

namespace
{

/// InteropCheck.java, relative to the repository's root.
constexpr std::string_view kInteropCheckSource =
    "tools/openrocket-goldens/src/main/java/info/qtrocket/goldens/InteropCheck.java";

/// The text of InteropCheck.java; a test failure and "" when it cannot be read.
[[nodiscard]] std::string interopCheckText()
{
    const Result<std::filesystem::path> file =
        QtRocket::Test::guiRepositoryFile(kInteropCheckSource);
    if (!file)
    {
        ADD_FAILURE() << file.error().toString();
        return {};
    }
    Result<std::string> text = readTextFile(*file);
    if (!text)
    {
        ADD_FAILURE() << text.error().toString();
        return {};
    }
    return std::move(*text);
}

/// The initializer of the Java declaration @p declaration ("List<String> GUI_TAB_SCENARIOS") in
/// @p source: the text after its " = " up to the ";" that ends it; a test failure and "" when the
/// source has no such declaration.
[[nodiscard]] std::string_view javaInitializer(std::string_view source,
                                               std::string_view declaration)
{
    const std::string start = std::format("{} = ", declaration);
    const std::size_t at    = source.find(start);
    const std::size_t from  = at == std::string_view::npos ? at : at + start.size();
    const std::size_t end   = from == std::string_view::npos ? from : source.find(';', from);
    if (end == std::string_view::npos)
    {
        ADD_FAILURE() << "InteropCheck.java declares no " << declaration;
        return {};
    }
    return source.substr(from, end - from);
}

/// The string literals of the Java text @p text, in order (none of them holds a quote).
[[nodiscard]] std::vector<std::string> javaStringLiterals(std::string_view text)
{
    std::vector<std::string> literals;
    std::size_t              open = text.find('"');
    while (open != std::string_view::npos)
    {
        const std::size_t close = text.find('"', open + 1);
        if (close == std::string_view::npos)
        {
            ADD_FAILURE() << "an unterminated string literal in " << text;
            break;
        }
        literals.emplace_back(text.substr(open + 1, close - open - 1));
        open = text.find('"', close + 1);
    }
    return literals;
}

/// The value of InteropCheck's constant @p name ("private static final String GUI_IMPORT_FILE"),
/// one string literal; a test failure and "" when the source has no such constant.
[[nodiscard]] std::string javaStringConstant(std::string_view source, std::string_view name)
{
    std::vector<std::string> literals = javaStringLiterals(
        javaInitializer(source, std::format("private static final String {}", name)));
    if (literals.size() != 1)
    {
        ADD_FAILURE() << "InteropCheck." << name << " is not one string literal";
        return {};
    }
    return std::move(literals.front());
}

/// The string literals of each call of @p constructor ("new GuiRun(") in the Java text @p list, in
/// order: those of its arguments up to the first ')' (that of Set.of(...), which follows the
/// literals of GuiRun and GuiEdit).
[[nodiscard]] std::vector<std::vector<std::string>> javaConstructorLiterals(
    std::string_view list, std::string_view constructor)
{
    std::vector<std::vector<std::string>> calls;
    std::size_t                           at = list.find(constructor);
    while (at != std::string_view::npos)
    {
        const std::size_t from = at + constructor.size();
        calls.push_back(javaStringLiterals(list.substr(from, list.find(')', from) - from)));
        at = list.find(constructor, from);
    }
    return calls;
}

/// The elements of the first "Set.of(...)" of each call of @p constructor ("new GuiEdit(") in the
/// Java text @p list, in order, as written between its parentheses ("0", "1, 2"; "" for an empty
/// set); a test failure and "?" for a call without one.
[[nodiscard]] std::vector<std::string> javaConstructorSets(std::string_view list,
                                                           std::string_view constructor)
{
    constexpr std::string_view kSetOf = "Set.of(";
    std::vector<std::string>   sets;
    std::size_t                at = list.find(constructor);
    while (at != std::string_view::npos)
    {
        const std::size_t from = at + constructor.size();
        const std::size_t next = list.find(constructor, from);
        const std::size_t set  = list.find(kSetOf, from);
        if (set == std::string_view::npos || (next != std::string_view::npos && set > next))
        {
            ADD_FAILURE() << "a call of InteropCheck.java has no Set.of()";
            sets.emplace_back("?");
        }
        else
        {
            const std::size_t open = set + kSetOf.size();
            sets.emplace_back(list.substr(open, list.find(')', open) - open));
        }
        at = next;
    }
    return sets;
}

/// The literal @p index of each of @p calls (javaConstructorLiterals()); a test failure for a call
/// with fewer, named @p what.
[[nodiscard]] std::vector<std::string> javaLiteralsAt(
    const std::vector<std::vector<std::string>>& calls, std::size_t index, std::string_view what)
{
    std::vector<std::string> literals;
    for (const std::vector<std::string>& call : calls)
    {
        if (index >= call.size())
        {
            ADD_FAILURE() << "a call of InteropCheck.java names no " << what;
            continue;
        }
        literals.push_back(call[index]);
    }
    return literals;
}

/// The inputs of GUI_RUNS's initializer @p runs: the first string literal of each "new GuiRun(".
[[nodiscard]] std::vector<std::string> javaGuiRunInputs(std::string_view runs)
{
    return javaLiteralsAt(javaConstructorLiterals(runs, "new GuiRun("), 0, "input");
}

/// The calls "new GuiEdit(" of InteropCheck.GUI_EDITS, each with its literals (the input, then
/// the example).
[[nodiscard]] std::vector<std::vector<std::string>> javaGuiEdits(std::string_view source)
{
    return javaConstructorLiterals(javaInitializer(source, "List<GuiEdit> GUI_EDITS"),
                                   "new GuiEdit(");
}

/// The simulations each edit of InteropCheck.GUI_EDITS ran (its "ran": the elements of its
/// Set.of()), in order.
[[nodiscard]] std::vector<std::string> javaGuiEditRuns(std::string_view source)
{
    return javaConstructorSets(javaInitializer(source, "List<GuiEdit> GUI_EDITS"), "new GuiEdit(");
}

/// The simulations each edit of kGuiEdits runs, as InteropCheck's GuiEdit writes its "ran": "0"
/// for one that runs the first simulation (runsFirstSimulation), "" for none.
[[nodiscard]] std::vector<std::string> guiEditRuns()
{
    std::vector<std::string> runs;
    runs.reserve(QtRocket::Test::kGuiEdits.size());
    for (const QtRocket::Test::GuiEdit& edit : QtRocket::Test::kGuiEdits)
    {
        runs.emplace_back(edit.runsFirstSimulation ? "0" : "");
    }
    return runs;
}

/// The kinds of the GUI's inputs in the order in which InteropCheck.inputs() adds them in
/// @p source: the word after "Kind." of every "inputs.add(new Input(" of the method that begins
/// with "GUI".
[[nodiscard]] std::vector<std::string> guiKindsAdded(std::string_view source)
{
    constexpr std::string_view kMethod = "private static List<Input> inputs(";
    constexpr std::string_view kAdd    = "inputs.add(new Input(";
    constexpr std::string_view kKind   = "Kind.";
    const std::size_t          begin   = source.find(kMethod);
    if (begin == std::string_view::npos)
    {
        ADD_FAILURE() << "InteropCheck.java has no method inputs()";
        return {};
    }
    // The method's end: the first closing brace at its own indentation.
    const std::string_view   method = source.substr(begin, source.find("\n\t}", begin) - begin);
    std::vector<std::string> kinds;
    for (std::size_t add = method.find(kAdd); add != std::string_view::npos;
         add             = method.find(kAdd, add + kAdd.size()))
    {
        const std::size_t at = method.find(kKind, add);
        if (at == std::string_view::npos)
        {
            break;
        }
        const std::size_t      start = at + kKind.size();
        const std::string_view kind =
            method.substr(start, method.find_first_of(", ", start) - start);
        if (kind.starts_with("GUI"))
        {
            kinds.emplace_back(kind);
        }
    }
    return kinds;
}

/// The GUI's inputs as InteropCheck.java names them, in its order (InteropCheck.inputs()):
/// GUI_INPUT, "gui-" and each of GUI_TAB_SCENARIOS, then the inputs of GUI_RUNS, then
/// GUI_DOCPREFS_INPUT, then the inputs of GUI_EDITS, then GUI_IMPORT_INPUT and GUI_EXPORT_INPUT.
[[nodiscard]] std::vector<std::string> interopCheckGuiInputs()
{
    const std::string        source = interopCheckText();
    std::vector<std::string> inputs =
        javaStringLiterals(javaInitializer(source, "private static final String GUI_INPUT"));
    for (const std::string& scenario :
         javaStringLiterals(javaInitializer(source, "List<String> GUI_TAB_SCENARIOS")))
    {
        inputs.push_back("gui-" + scenario);
    }
    for (std::string& run : javaGuiRunInputs(javaInitializer(source, "List<GuiRun> GUI_RUNS")))
    {
        inputs.push_back(std::move(run));
    }
    for (std::string& input : javaStringLiterals(
             javaInitializer(source, "private static final String GUI_DOCPREFS_INPUT")))
    {
        inputs.push_back(std::move(input));
    }
    for (std::string& input : javaLiteralsAt(javaGuiEdits(source), 0, "input"))
    {
        inputs.push_back(std::move(input));
    }
    inputs.push_back(javaStringConstant(source, "GUI_IMPORT_INPUT"));
    inputs.push_back(javaStringConstant(source, "GUI_EXPORT_INPUT"));
    return inputs;
}

/// The examples of kGuiEdits, in its order.
[[nodiscard]] std::vector<std::string> guiEditExamples()
{
    std::vector<std::string> examples;
    examples.reserve(QtRocket::Test::kGuiEdits.size());
    for (const QtRocket::Test::GuiEdit& edit : QtRocket::Test::kGuiEdits)
    {
        examples.emplace_back(edit.example);
    }
    return examples;
}

/// Whether findGuiEdit() finds each edit of kGuiEdits by its input.
[[nodiscard]] testing::AssertionResult findsEachGuiEdit()
{
    for (const QtRocket::Test::GuiEdit& edit : QtRocket::Test::kGuiEdits)
    {
        if (QtRocket::Test::findGuiEdit(edit.input) != &edit)
        {
            return testing::AssertionFailure() << edit.input << " is not found";
        }
    }
    return testing::AssertionSuccess();
}

/// kGuiCustomExpressions as InteropCheck.GUI_CUSTOM_EXPRESSIONS writes it: each expression's name,
/// symbol, unit and expression, one after the other.
[[nodiscard]] std::vector<std::string> guiCustomExpressionTexts()
{
    constexpr std::size_t    kTextsPerExpression = 4;
    std::vector<std::string> texts;
    texts.reserve(QtRocket::Test::kGuiCustomExpressions.size() * kTextsPerExpression);
    for (const QtRocket::Test::GuiCustomExpression& expression :
         QtRocket::Test::kGuiCustomExpressions)
    {
        texts.emplace_back(expression.name);
        texts.emplace_back(expression.symbol);
        texts.emplace_back(expression.unit);
        texts.emplace_back(expression.expression);
    }
    return texts;
}

/// kGuiLandingDispersionSpreads as InteropCheck.GUI_LANDING_DISPERSION_SPREADS writes it: each
/// row's parameter, distribution and spread, one after the other.
[[nodiscard]] std::vector<std::string> guiLandingDispersionSpreadTexts()
{
    constexpr std::size_t    kTextsPerRow = 3;
    std::vector<std::string> texts;
    texts.reserve(QtRocket::Test::kGuiLandingDispersionSpreads.size() * kTextsPerRow);
    for (const QtRocket::Test::GuiLandingDispersionSpread& spread :
         QtRocket::Test::kGuiLandingDispersionSpreads)
    {
        texts.emplace_back(spread.parameter);
        texts.emplace_back(spread.distribution);
        texts.emplace_back(spread.spread);
    }
    return texts;
}

/// Whether each row of kGuiLandingDispersionSpreads names a parameter, after that of the row
/// before it (the table's order, each parameter once), and a distribution the parameter can take
/// (isDistributionAvailable(): a log-normal only on a relative parameter), and has a spread that
/// is not typed ("") or that Java's Double reads as a finite, non-negative number (the dialog
/// refuses any other).
[[nodiscard]] testing::AssertionResult isAValidSpreadTable()
{
    std::optional<std::size_t> previous;
    for (const QtRocket::Test::GuiLandingDispersionSpread& spread :
         QtRocket::Test::kGuiLandingDispersionSpreads)
    {
        const std::optional<MonteCarloParameter> parameter =
            QtRocket::Test::guiLandingDispersionParameter(spread);
        const std::optional<MonteCarloDistribution> distribution =
            QtRocket::Test::guiLandingDispersionDistribution(spread);
        if (!parameter.has_value() || !distribution.has_value())
        {
            return testing::AssertionFailure() << spread.parameter << " " << spread.distribution
                                               << " names no row or distribution";
        }
        if (previous.has_value() && ordinal(*parameter) <= *previous)
        {
            return testing::AssertionFailure()
                   << spread.parameter << " is out of the table's order";
        }
        previous = ordinal(*parameter);
        if (!isDistributionAvailable(*distribution, *parameter))
        {
            return testing::AssertionFailure()
                   << spread.parameter << " cannot take " << spread.distribution;
        }
        const std::optional<double> value = Strings::javaParseDouble(spread.spread);
        if (!spread.spread.empty() && (!value.has_value() || !std::isfinite(*value) || *value < 0))
        {
            return testing::AssertionFailure()
                   << spread.parameter << "'s spread '" << spread.spread << "' is refused";
        }
    }
    return testing::AssertionSuccess();
}

/// The keys of kGuiDocprefs, in its order.
[[nodiscard]] std::vector<std::string_view> guiDocprefKeys()
{
    std::vector<std::string_view> keys;
    keys.reserve(QtRocket::Test::kGuiDocprefs.size());
    for (const QtRocket::Test::GuiDocpref& docpref : QtRocket::Test::kGuiDocprefs)
    {
        keys.push_back(docpref.key);
    }
    return keys;
}

/// kGuiDocprefs as InteropCheck.GUI_DOCPREFS writes it: each entry's key, the name of its kind
/// (guiDocprefKindName()) and its value, one after the other.
[[nodiscard]] std::vector<std::string> guiDocprefsTableTexts()
{
    constexpr std::size_t    kTextsPerEntry = 3;
    std::vector<std::string> texts;
    texts.reserve(QtRocket::Test::kGuiDocprefs.size() * kTextsPerEntry);
    for (const QtRocket::Test::GuiDocpref& docpref : QtRocket::Test::kGuiDocprefs)
    {
        texts.emplace_back(docpref.key);
        texts.emplace_back(QtRocket::Test::guiDocprefKindName(docpref.kind));
        texts.emplace_back(docpref.value);
    }
    return texts;
}

/// Stores @p value under @p key in @p document with the putter of its type.
struct PutDocumentValue
{
    DocumentPreferences* document;
    std::string_view     key;

    void operator()(bool value) const { document->putBoolean(key, value); }
    void operator()(int value) const { document->putInt(key, value); }
    void operator()(double value) const { document->putDouble(key, value); }
    void operator()(const std::string& value) const { document->putString(key, value); }
};

/// A document's preferences holding the values of kGuiDocprefs as View settings stores them
/// (guiDocprefStoredValue()); a test failure for a value that its kind cannot have.
[[nodiscard]] DocumentPreferences guiDocprefsDocument()
{
    DocumentPreferences document;
    for (const QtRocket::Test::GuiDocpref& docpref : QtRocket::Test::kGuiDocprefs)
    {
        const std::optional<DocumentPreferences::Value> value =
            QtRocket::Test::guiDocprefStoredValue(docpref);
        if (!value.has_value())
        {
            ADD_FAILURE() << docpref.key << ": " << docpref.value << " is no value of its kind";
            continue;
        }
        std::visit(PutDocumentValue{.document = &document, .key = docpref.key}, *value);
    }
    return document;
}

/// What View3DPreferences::saveToDocument() stores of the nine 3D values (the colours aside) that
/// @p document gives over an application store without preferences (its defaults): each as
/// "<key>=as the table's", "<key>=another value", or "<key>=none" when it is not stored (it equals
/// the default, View settings would remove it).
[[nodiscard]] std::vector<std::string> storedThreeDValues(const DocumentPreferences& document)
{
    const InMemoryPreferences application;
    DocumentPreferences       saved;
    View3DPreferences::saveToDocument(saved, application,
                                      View3DPreferences::load(document, application));
    std::vector<std::string> lines;
    for (const QtRocket::Test::GuiDocpref& docpref : QtRocket::Test::kGuiDocprefs)
    {
        if (docpref.kind == QtRocket::Test::GuiDocprefKind::COLOR)
        {
            continue;
        }
        const DocumentPreferences::DocumentPreference* const stored  = saved.find(docpref.key);
        const DocumentPreferences::DocumentPreference* const wanted  = document.find(docpref.key);
        std::string_view                                     verdict = "=none";
        if (stored != nullptr)
        {
            verdict =
                wanted != nullptr && *stored == *wanted ? "=as the table's" : "=another value";
        }
        lines.push_back(std::string(docpref.key) + std::string(verdict));
    }
    return lines;
}

// InteropCheck's inputs of the GUI's saves, in its order: the from-scratch design, the scenarios of
// the tabs (the Motors & Configuration tab's two, the Flight simulations tab's, the Design tab's of
// Milestone 5, plan section 12.6 E8, the Design tab's design view in 3D of Milestone 6, plan
// section 13.6 E7, the analysis tools' of Milestone 7, plan section 14.6 "Interop"), the flights
// QtRocket's GUI ran, the design whose 3D document preferences its GUI set (Milestone 6, plan
// section 13.6 E6), then the examples its GUI changed with the analysis tools (Milestone 7, plan
// section 14.6: extensions, custom expressions with a run, an applied optimization, the Monte
// Carlo settings), then the RockSim design its GUI imported and the RockSim file it exported
// (Milestone 8).
TEST(GuiInteropInputs, AreTheInputsOfInteropCheckInItsOrder)
{
    const std::vector<std::string> expected{"gui-from-scratch",
                                            "gui-flight-configurations",
                                            "gui-multi-stage",
                                            "gui-simulations",
                                            "gui-design-tab-edits",
                                            "gui-design-view-3d",
                                            "gui-analysis-tools",
                                            "gui-run-example-a-simple-model-rocket",
                                            "gui-run-example-clustered-motors",
                                            "gui-3d-docprefs",
                                            "gui-extensions",
                                            "gui-run-custom-expressions",
                                            "gui-optimized",
                                            "gui-landing-dispersion",
                                            "gui-rocksim-import",
                                            "gui-rocksim-export"};
    EXPECT_EQ(QtRocket::Test::guiInteropInputs(), expected);
    EXPECT_EQ(interopCheckGuiInputs(), expected);
}

// The examples the GUI's writers of Milestone 7 change are InteropCheck's, each found by its input,
// each with the simulations InteropCheck expects it to have run (GuiEdit's "ran": the first
// simulation exactly where runsFirstSimulation says so); the custom expressions one of them makes
// are InteropCheck's table, entry for entry, and the optimizer golden whose optimum another
// applies is its case.
TEST(GuiInteropInputs, TheChangedExamplesAreInteropChecks)
{
    const std::string source = interopCheckText();
    EXPECT_EQ(javaLiteralsAt(javaGuiEdits(source), 1, "example"), guiEditExamples());
    EXPECT_EQ(javaGuiEditRuns(source), guiEditRuns());
    EXPECT_EQ(
        javaStringLiterals(javaInitializer(source, "List<GuiExpression> GUI_CUSTOM_EXPRESSIONS")),
        guiCustomExpressionTexts());
    EXPECT_EQ(javaStringLiterals(
                  javaInitializer(source, "private static final String GUI_OPTIMIZED_CASE")),
              std::vector<std::string>{std::string(QtRocket::Test::kGuiOptimizedCase)});
    EXPECT_TRUE(findsEachGuiEdit());
    EXPECT_EQ(QtRocket::Test::findGuiEdit("gui-from-scratch"), nullptr);
}

// The RockSim file the GUI's writer of gui-rocksim-import imports and the example the writer of
// gui-rocksim-export exports are InteropCheck's, as their inputs are.
TEST(GuiInteropInputs, TheRockSimFilesAreInteropChecks)
{
    const std::string source = interopCheckText();
    EXPECT_EQ(javaStringConstant(source, "GUI_IMPORT_INPUT"),
              QtRocket::Test::kGuiRockSimImportInput);
    EXPECT_EQ(javaStringConstant(source, "GUI_IMPORT_FILE"), QtRocket::Test::kGuiRockSimImportFile);
    EXPECT_EQ(javaStringConstant(source, "GUI_EXPORT_INPUT"),
              QtRocket::Test::kGuiRockSimExportInput);
    EXPECT_EQ(javaStringConstant(source, "GUI_EXPORT_EXAMPLE"),
              QtRocket::Test::kGuiRockSimExportExample);
    // The export's file among the saves: InteropCheck looks for the input's name with this suffix.
    EXPECT_EQ(javaStringConstant(source, "GUI_EXPORT_INPUT") +
                  javaStringConstant(source, "ROCKSIM_SUFFIX"),
              QtRocket::Test::guiRockSimExportFile());
}

// InteropCheck.inputs() adds the kinds of the GUI's inputs in the order guiInteropInputs() names
// them and interopCheckGuiInputs() writes down by hand.
TEST(GuiInteropInputs, InteropCheckAddsTheInputsInThatOrder)
{
    EXPECT_EQ(guiKindsAdded(interopCheckText()),
              (std::vector<std::string>{"GUI", "GUI_TAB", "GUI_RUN", "GUI_DOCPREFS", "GUI_EDIT",
                                        "GUI_IMPORT", "GUI_EXPORT"}));
}

// The Monte Carlo settings the GUI's writer of gui-landing-dispersion types are InteropCheck's: the
// run count, the seed and the rows of the parameter table, entry for entry.
TEST(GuiInteropInputs, TheMonteCarloSettingsAreInteropChecks)
{
    const std::string source = interopCheckText();
    EXPECT_EQ(javaStringLiterals(javaInitializer(
                  source, "private static final String GUI_LANDING_DISPERSION_RUNS")),
              std::vector<std::string>{std::string(QtRocket::Test::kGuiLandingDispersionRuns)});
    EXPECT_EQ(javaStringLiterals(javaInitializer(
                  source, "private static final String GUI_LANDING_DISPERSION_SEED")),
              std::vector<std::string>{std::string(QtRocket::Test::kGuiLandingDispersionSeed)});
    EXPECT_EQ(javaStringLiterals(
                  javaInitializer(source, "List<GuiSpread> GUI_LANDING_DISPERSION_SPREADS")),
              guiLandingDispersionSpreadTexts());
}

// The Monte Carlo settings the writer types are settings OpenRocket's setup dialog makes: a run
// count it takes (away from its default of 500), a seed Integer.parseInt() reads, and rows of its
// table, in its order, each with a distribution the row can take and a spread it takes.
TEST(GuiInteropInputs, TheMonteCarloSettingsAreTheDialogs)
{
    const std::optional<int> runs = Strings::parseInt(QtRocket::Test::kGuiLandingDispersionRuns);
    ASSERT_TRUE(runs.has_value());
    EXPECT_TRUE(MonteCarloSettings::isValidRunCount(runs.value_or(0)));
    EXPECT_NE(runs, MonteCarloSettings::kDefaultRunCount);
    EXPECT_TRUE(
        Strings::parseInt(Strings::trim(QtRocket::Test::kGuiLandingDispersionSeed)).has_value());
    EXPECT_TRUE(isAValidSpreadTable());
}

// The 3D document preferences of the GUI's save "gui-3d-docprefs" are InteropCheck's table, entry
// for entry, and so is the example it opens.
TEST(GuiInteropInputs, TheThreeDDocprefsAreInteropChecksTable)
{
    const std::string source = interopCheckText();
    EXPECT_EQ(guiDocprefsTableTexts(),
              javaStringLiterals(javaInitializer(source, "List<GuiDocpref> GUI_DOCPREFS")));
    EXPECT_EQ(javaStringLiterals(
                  javaInitializer(source, "private static final String GUI_DOCPREFS_EXAMPLE")),
              std::vector<std::string>{std::string(QtRocket::Test::kGuiDocprefsExample)});
}

// The table names OpenRocket's eleven 3D document preferences in their order, each with a value
// of its kind, and View settings stores each one: the nine 3D values differ from the application's
// defaults, so that View3DPreferences::saveToDocument() keeps them all.
TEST(GuiInteropInputs, TheThreeDDocprefsAreStoredAwayFromTheirDefaults)
{
    const std::vector<std::string_view> expectedKeys{
        DocumentPreferences::kPref3DBackgroundColor,
        DocumentPreferences::kPref3DTextColor,
        DocumentPreferences::kPref3DRenderQuality,
        DocumentPreferences::kPref3DShadowsEnabled,
        DocumentPreferences::kPref3DAmbientOcclusionEnabled,
        DocumentPreferences::kPref3DRoughnessBumpEnabled,
        DocumentPreferences::kPref3DOriginAxesVisible,
        DocumentPreferences::kPref3DLightVisualizersVisible,
        DocumentPreferences::kPref3DCameraPointOfInterestVisible,
        DocumentPreferences::kPref3DRotateRocketOnDrag,
        DocumentPreferences::kPref3DCaretScaleWithView};
    EXPECT_EQ(guiDocprefKeys(), expectedKeys);
    const DocumentPreferences document = guiDocprefsDocument();
    EXPECT_EQ(document.size(), QtRocket::Test::kGuiDocprefs.size());
    const std::vector<std::string> expected{
        "RocketPanel.3DRenderQuality=as the table's",
        "RocketPanel.3DShadowsEnabled=as the table's",
        "RocketPanel.3DAmbientOcclusionEnabled=as the table's",
        "RocketPanel.3DRoughnessBumpEnabled=as the table's",
        "RocketPanel.3DOriginAxesVisible=as the table's",
        "RocketPanel.3DLightVisualizersVisible=as the table's",
        "RocketPanel.3DCameraPointOfInterestVisible=as the table's",
        "RocketPanel.3DRotateRocketOnDrag=as the table's",
        "RocketPanel.3DCaretScaleWithView=as the table's"};
    EXPECT_EQ(storedThreeDValues(document), expected);
}

// The value View settings stores for an entry of the table, by its kind, and none for a value that
// its kind cannot have.
TEST(GuiInteropInputs, StoresATableValueAsItsKind)
{
    using QtRocket::Test::GuiDocpref;
    using QtRocket::Test::GuiDocprefKind;
    using QtRocket::Test::guiDocprefStoredValue;
    using Value = DocumentPreferences::Value;
    EXPECT_EQ(guiDocprefStoredValue(
                  GuiDocpref{.key = "k", .kind = GuiDocprefKind::COLOR, .value = "1,2,3"}),
              Value(std::string("1,2,3")));
    EXPECT_EQ(guiDocprefStoredValue(
                  GuiDocpref{.key = "k", .kind = GuiDocprefKind::QUALITY, .value = "MEDIUM"}),
              Value(1));
    EXPECT_EQ(guiDocprefStoredValue(
                  GuiDocpref{.key = "k", .kind = GuiDocprefKind::BOOLEAN, .value = "false"}),
              Value(false));
    EXPECT_EQ(guiDocprefStoredValue(
                  GuiDocpref{.key = "k", .kind = GuiDocprefKind::COLOR, .value = "1, 2,3"}),
              std::nullopt);
    EXPECT_EQ(guiDocprefStoredValue(
                  GuiDocpref{.key = "k", .kind = GuiDocprefKind::COLOR, .value = "300,2,3"}),
              std::nullopt);
    EXPECT_EQ(guiDocprefStoredValue(
                  GuiDocpref{.key = "k", .kind = GuiDocprefKind::QUALITY, .value = "1"}),
              std::nullopt);
    EXPECT_EQ(guiDocprefStoredValue(
                  GuiDocpref{.key = "k", .kind = GuiDocprefKind::BOOLEAN, .value = "True"}),
              std::nullopt);
}

// The reading of the Java source: a declaration's initializer, its string literals and the sets of
// its constructors' calls.
TEST(GuiInteropInputs, ReadsTheJavaConstants)
{
    constexpr std::string_view kSource =
        R"(private static final String GUI_INPUT = "a"; static List<String> GUI_TAB_SCENARIOS =)"
        R"( List.of("b",
            "c"); List<GuiRun> GUI_RUNS = List.of(new GuiRun("d", "e", Set.of(0)),
            new GuiRun("f", "g", Set.of(1, 2))); List<GuiEdit> GUI_EDITS = List.of(new GuiEdit("h",)"
        R"( "i", Set.of(), InteropCheck::hEdit), new GuiEdit("j", "k", Set.of(0), X::k));)";
    EXPECT_EQ(javaStringLiterals(javaInitializer(kSource, "List<String> GUI_TAB_SCENARIOS")),
              (std::vector<std::string>{"b", "c"}));
    EXPECT_EQ(javaGuiRunInputs(javaInitializer(kSource, "List<GuiRun> GUI_RUNS")),
              (std::vector<std::string>{"d", "f"}));
    EXPECT_EQ(javaGuiEdits(kSource),
              (std::vector<std::vector<std::string>>{{"h", "i"}, {"j", "k"}}));
    EXPECT_EQ(javaGuiEditRuns(kSource), (std::vector<std::string>{"", "0"}));
    EXPECT_EQ(javaConstructorSets(javaInitializer(kSource, "List<GuiRun> GUI_RUNS"), "new GuiRun("),
              (std::vector<std::string>{"0", "1, 2"}));
    EXPECT_EQ(javaStringLiterals(javaInitializer(kSource, "private static final String GUI_INPUT")),
              std::vector<std::string>{"a"});
}

}  // namespace

}  // namespace QtRocket
