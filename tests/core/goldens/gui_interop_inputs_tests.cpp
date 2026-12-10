// The inputs of the interop check whose saves the GUI tests write (guiInteropInputs() of
// GuiInteropInputs.h): the names InteropCheck (tools/openrocket-goldens/src/main/java/info/
// qtrocket/goldens/InteropCheck.java: GUI_INPUT, "gui-" and each of GUI_TAB_SCENARIOS, then the
// inputs of GUI_RUNS, then GUI_DOCPREFS_INPUT) gives the GUI's saves, which no manifest lists. The
// core's writer of the interop saves (OrkInteropSaves of ork_interop_saves_tests.cpp) removes the
// files of these inputs as the saves of an earlier run, and InteropCheck fails on an .ork file of
// no input it knows: the two lists have to name the same inputs. CI has no Java and never runs the
// check, so this test reads the four constants from InteropCheck.java's source as it is written
// there (their string literals) and holds guiInteropInputs() to them, and both to the list below.
// The same for the table of the 3D document preferences that the GUI's writer of
// GUI_DOCPREFS_INPUT sets and InteropCheck expects in its save (kGuiDocprefs,
// InteropCheck.GUI_DOCPREFS) and for the example it opens (kGuiDocprefsExample,
// GUI_DOCPREFS_EXAMPLE); and the table's values are away from their defaults, so that View
// settings stores each one.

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
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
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

/// The inputs of GUI_RUNS's initializer @p runs: the first string literal of each "new GuiRun(".
[[nodiscard]] std::vector<std::string> javaGuiRunInputs(std::string_view runs)
{
    constexpr std::string_view kRun = "new GuiRun(";
    std::vector<std::string>   inputs;
    std::size_t                at = runs.find(kRun);
    while (at != std::string_view::npos)
    {
        // Its arguments up to the first ')' (that of Set.of(...)): the input comes first.
        const std::size_t              from = at + kRun.size();
        const std::vector<std::string> literals =
            javaStringLiterals(runs.substr(from, runs.find(')', from) - from));
        if (literals.empty())
        {
            ADD_FAILURE() << "a GuiRun of InteropCheck.java names no input";
        }
        else
        {
            inputs.push_back(literals.front());
        }
        at = runs.find(kRun, from);
    }
    return inputs;
}

/// The GUI's inputs as InteropCheck.java names them, in its order (InteropCheck.inputs()):
/// GUI_INPUT, "gui-" and each of GUI_TAB_SCENARIOS, then the inputs of GUI_RUNS, then
/// GUI_DOCPREFS_INPUT.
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
    return inputs;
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
// section 13.6 E7), the flights QtRocket's GUI ran, then the design whose 3D document preferences
// its GUI set (Milestone 6, plan section 13.6 E6).
TEST(GuiInteropInputs, AreTheInputsOfInteropCheckInItsOrder)
{
    const std::vector<std::string> expected{"gui-from-scratch",
                                            "gui-flight-configurations",
                                            "gui-multi-stage",
                                            "gui-simulations",
                                            "gui-design-tab-edits",
                                            "gui-design-view-3d",
                                            "gui-run-example-a-simple-model-rocket",
                                            "gui-run-example-clustered-motors",
                                            "gui-3d-docprefs"};
    EXPECT_EQ(QtRocket::Test::guiInteropInputs(), expected);
    EXPECT_EQ(interopCheckGuiInputs(), expected);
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

// The reading of the Java source: a declaration's initializer and its string literals.
TEST(GuiInteropInputs, ReadsTheJavaConstants)
{
    constexpr std::string_view kSource =
        R"(private static final String GUI_INPUT = "a"; static List<String> GUI_TAB_SCENARIOS =)"
        R"( List.of("b",
            "c"); List<GuiRun> GUI_RUNS = List.of(new GuiRun("d", "e", Set.of(0)),
            new GuiRun("f", "g", Set.of(1, 2)));)";
    EXPECT_EQ(javaStringLiterals(javaInitializer(kSource, "List<String> GUI_TAB_SCENARIOS")),
              (std::vector<std::string>{"b", "c"}));
    EXPECT_EQ(javaGuiRunInputs(javaInitializer(kSource, "List<GuiRun> GUI_RUNS")),
              (std::vector<std::string>{"d", "f"}));
    EXPECT_EQ(javaStringLiterals(javaInitializer(kSource, "private static final String GUI_INPUT")),
              std::vector<std::string>{"a"});
}

}  // namespace

}  // namespace QtRocket
