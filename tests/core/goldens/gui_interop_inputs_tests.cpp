// The inputs of the interop check whose saves the GUI tests write (guiInteropInputs() of
// GuiInteropInputs.h): the names InteropCheck (tools/openrocket-goldens/src/main/java/info/
// qtrocket/goldens/InteropCheck.java: GUI_INPUT, "gui-" and each of GUI_TAB_SCENARIOS, then the
// inputs of GUI_RUNS) gives the GUI's saves, which no manifest lists. The core's writer of the
// interop saves (OrkInteropSaves of ork_interop_saves_tests.cpp) removes the files of these inputs
// as the saves of an earlier run, and InteropCheck fails on an .ork file of no input it knows: the
// two lists have to name the same inputs. CI has no Java and never runs the check, so this test
// reads the three constants from InteropCheck.java's source as it is written there (their string
// literals) and holds guiInteropInputs() to them, and both to the list below.

#include <cstddef>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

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
/// GUI_INPUT, "gui-" and each of GUI_TAB_SCENARIOS, then the inputs of GUI_RUNS.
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
    return inputs;
}

// InteropCheck's inputs of the GUI's saves, in its order: the from-scratch design, the scenarios of
// the tabs (the Motors & Configuration tab's two, the Flight simulations tab's, the Design tab's of
// Milestone 5, plan section 12.6 E8), then the flights QtRocket's GUI ran.
TEST(GuiInteropInputs, AreTheInputsOfInteropCheckInItsOrder)
{
    const std::vector<std::string> expected{"gui-from-scratch",
                                            "gui-flight-configurations",
                                            "gui-multi-stage",
                                            "gui-simulations",
                                            "gui-design-tab-edits",
                                            "gui-run-example-a-simple-model-rocket",
                                            "gui-run-example-clustered-motors"};
    EXPECT_EQ(QtRocket::Test::guiInteropInputs(), expected);
    EXPECT_EQ(interopCheckGuiInputs(), expected);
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
