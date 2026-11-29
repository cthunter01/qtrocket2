// The Graphics page of the preferences dialog (OpenRocket's GraphicsPreferencesPanel): its group
// "Graphics Editor", against what the preferences family's probe shows and does on OpenRocket's
// (PreferencesProbe.java, PreferencesPagePins.h: kGraphicsPage*). QtRocket offers "Use Default
// Editor" on every platform (the user's decision U-M5-1), where the headless probe's OpenRocket
// offers it nowhere: the pins gain its line, chosen while "<SYSTEM>" is stored. The group "3D
// Graphics" is Milestone 6's (the walk's marks "M6").

#include "QtRocket/gui/dialogs/GraphicsPreferencesPanel.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QGroupBox>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/settings/DecalEditorPreferences.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/EditorCommandLine.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "dialogs/PreferencesPagePins.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "dialogs/simulation/SimulationDialogWalk.h"

namespace QtRocket::Gui
{

namespace
{

using GraphicsPreferencesPanelTest = Gui::Test::GuiTest;
namespace Pins                     = Gui::Test::PreferencesPagePins;
namespace Keys                     = GuiPreferenceKeys;

/// The page over a store of its own, its chooser answered by scripted prompts.
class GraphicsPage
{
public:
    GraphicsPage()
    {
        m_page = std::make_unique<GraphicsPreferencesPanel>(m_preferences, m_prompts, &m_root);
    }

    [[nodiscard]] GraphicsPreferencesPanel&       page() const noexcept { return *m_page; }
    [[nodiscard]] InMemoryPreferences&            preferences() noexcept { return m_preferences; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return m_prompts; }
    /// The page made again over the store as it is now.
    void remake()
    {
        m_page.reset();
        m_page = std::make_unique<GraphicsPreferencesPanel>(m_preferences, m_prompts, &m_root);
    }

private:
    InMemoryPreferences                       m_preferences;
    Gui::Test::ScriptedUserPrompts            m_prompts;
    QWidget                                   m_root;
    std::unique_ptr<GraphicsPreferencesPanel> m_page;
};

/// The lines of kGraphicsPageWalk QtRocket shows (its marks ""), with "Use Default Editor" after
/// "Show Prompt".
[[nodiscard]] std::vector<std::string> expectedWalk()
{
    std::vector<std::string> lines;
    for (std::size_t i = 0; i < Pins::kGraphicsPageWalk.size(); ++i)
    {
        if (Pins::kGraphicsPageWalkMarks.at(i).empty())
        {
            lines.emplace_back(Pins::kGraphicsPageWalk.at(i));
        }
        if (Pins::kGraphicsPageWalk.at(i) == "  RADIO Show Prompt selected=true")
        {
            lines.emplace_back("  RADIO Use Default Editor selected=false");
        }
    }
    return lines;
}

TEST_F(GraphicsPreferencesPanelTest, ShowsOpenRocketsEditorGroup)
{
    const GraphicsPage page;
    Gui::Test::expectSameLines(Gui::Test::dialogWalk(page.page()), expectedWalk());
    // Its title in bold (GUIUtil.changeFontStyle(border, Font.BOLD)), its content not.
    const GraphicsPreferencesPanel& panel = page.page();
    EXPECT_TRUE(panel.editorGroup().font().bold());
    EXPECT_FALSE(panel.showPromptRadio().font().bold());
    // Java's local names.
    EXPECT_EQ(panel.editorGroup().objectName(), QStringLiteral("editorPrefPanel"));
    EXPECT_EQ(panel.showPromptRadio().objectName(), QStringLiteral("showPrompt"));
    EXPECT_EQ(panel.systemRadio().objectName(), QStringLiteral("systemRadio"));
    EXPECT_EQ(panel.commandRadio().objectName(), QStringLiteral("commandRadio"));
    EXPECT_EQ(panel.commandText().objectName(), QStringLiteral("commandText"));
    EXPECT_EQ(panel.chooserButton().objectName(), QStringLiteral("chooser"));
}

/// The probe's decalEditorState(): each radio button ("[<text>]", " selected" when chosen), the
/// field and the chooser, and the stored preference ("null" when absent).
[[nodiscard]] std::string editorState(const GraphicsPreferencesPanel& page,
                                      const Preferences&              preferences)
{
    std::string line;
    for (const QRadioButton* radio :
         {&page.showPromptRadio(), &page.systemRadio(), &page.commandRadio()})
    {
        line +=
            "[" + QtStrings::toUtf8(radio->text()) + (radio->isChecked() ? " selected" : "") + "] ";
    }
    return line + "field=[" + QtStrings::toUtf8(page.commandText().text()) + "]" +
           (page.commandText().isEnabled() ? "" : " disabled") + " chooser" +
           (page.chooserButton().isEnabled() ? "" : " disabled") + " | " +
           Gui::Test::storedText(preferences, Keys::kDecalEditorPreference, "null");
}

/// The probe's step @p step with QtRocket's "Use Default Editor" after "Show Prompt", chosen when
/// the step stores "<SYSTEM>".
[[nodiscard]] std::string expectedStep(std::string_view step)
{
    std::string       line(step);
    const bool        system = line.ends_with("decalEditorPreference=<SYSTEM>");
    const std::size_t at     = line.find("[Command Line");
    EXPECT_NE(at, std::string::npos) << line;
    if (at != std::string::npos)
    {
        line.insert(at, system ? "[Use Default Editor selected] " : "[Use Default Editor] ");
    }
    return line;
}

TEST_F(GraphicsPreferencesPanelTest, DoesWhatOpenRocketsPageDoes)
{
    // The probe's steps: made, "Command Line" clicked, three commands typed (each replacing the
    // field's text), "Show Prompt" clicked, then the page made over a stored command line and over
    // the system editor.
    GraphicsPage                    page;
    std::vector<std::string>        lines;
    const GraphicsPreferencesPanel& panel = page.page();
    lines.push_back("made | " + editorState(panel, page.preferences()));
    panel.commandRadio().click();
    lines.push_back("click 'Command Line' | " + editorState(panel, page.preferences()));
    for (const std::string_view command : {"gimp %%", "", "open -a Preview %%"})
    {
        panel.commandText().setText(QtStrings::fromUtf8(command));
        lines.push_back("command typed=[" + std::string(command) + "] | " +
                        editorState(panel, page.preferences()));
    }
    panel.showPromptRadio().click();
    lines.push_back("click 'Show Prompt' | " + editorState(panel, page.preferences()));
    DecalEditorPreferences::set(page.preferences(), false, QStringLiteral("gimp %%"));
    page.remake();
    lines.push_back("page made with the command stored | " +
                    editorState(page.page(), page.preferences()));
    DecalEditorPreferences::set(page.preferences(), true, std::nullopt);
    page.remake();
    lines.push_back("page made with the system editor stored | " +
                    editorState(page.page(), page.preferences()));

    std::vector<std::string> expected;
    expected.reserve(Pins::kGraphicsPageSteps.size());
    for (const std::string_view step : Pins::kGraphicsPageSteps)
    {
        expected.push_back(expectedStep(step));
    }
    Gui::Test::expectSameLines(lines, expected);
}

TEST_F(GraphicsPreferencesPanelTest, UseDefaultEditorStoresTheSystemEditor)
{
    // QtRocket's addition on every platform: "<SYSTEM>", as Java's radio stores where it has one.
    GraphicsPage page;
    page.page().systemRadio().click();
    EXPECT_EQ(page.preferences().get(Keys::kDecalEditorPreference), "<SYSTEM>");
    EXPECT_FALSE(page.page().commandText().isEnabled());
    // Making the page stores nothing.
    page.preferences().putString(Keys::kDecalEditorPreference, std::nullopt);
    page.remake();
    EXPECT_FALSE(page.preferences().get(Keys::kDecalEditorPreference).has_value());
}

TEST_F(GraphicsPreferencesPanelTest, TheChooserPutsTheProgramIntoTheFieldAndStoresIt)
{
    // GraphicsEditorChooser.chooseEditor(): starting in determineInitialDirectory(), no filter;
    // the absolute path, quoted when it has a blank, put into the field and stored.
    const QtRocket::Test::TempDir directory;
    GraphicsPage                  page;
    page.preferences().setDefaultDirectory(directory.path());
    page.page().commandRadio().click();
    const std::filesystem::path program = directory.resolve("gimp");
    page.prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {program}, .directory = directory.path()});
    page.page().chooserButton().click();
    ASSERT_EQ(page.prompts().openFileRequests().size(), 1U);
    EXPECT_EQ(page.prompts().openFileRequests().front().directory,
              EditorCommandLine::chooserDirectory(directory.path()));
    EXPECT_TRUE(page.prompts().openFileRequests().front().nameFilters.isEmpty());
    const QString chosen =
        EditorCommandLine::quoted(QtStrings::fromPath(FileNames::absoluteFile(program)));
    EXPECT_EQ(page.page().commandText().text(), chosen);
    EXPECT_EQ(DecalEditorPreferences::commandLine(page.preferences()), chosen);
    EXPECT_FALSE(DecalEditorPreferences::isSystem(page.preferences()));
    // The chooser's directory is not stored.
    EXPECT_EQ(page.preferences().getDefaultDirectory(), directory.path());

    page.prompts().answerOpenFiles(std::nullopt);
    page.page().chooserButton().click();
    EXPECT_EQ(page.page().commandText().text(), chosen);
}

}  // namespace

}  // namespace QtRocket::Gui
