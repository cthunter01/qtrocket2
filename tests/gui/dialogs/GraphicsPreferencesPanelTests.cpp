// The Graphics page of the preferences dialog (OpenRocket's GraphicsPreferencesPanel): its groups
// "Graphics Editor" and "3D Graphics" (Milestone 6), against what the preferences family's probe
// shows and does on OpenRocket's (PreferencesProbe.java, PreferencesPagePins.h: kGraphicsPage*).
// QtRocket offers "Use Default Editor" on every platform (the user's decision U-M5-1), where the
// headless probe's OpenRocket offers it nowhere: the pins gain its line, chosen while "<SYSTEM>" is
// stored. The 3D group's steps (kGraphicsPage3DSteps) are QtRocket's lines, OpenRocket's but where
// QtRocket fixes OpenRocket bug 124 (a stored drag sensitivity above 5, shown at 5, where Java's
// page throws). The drag sensitivity reaching the open 3D views and OpenRocket bug 123 are the
// preferences dialog's (PreferencesDialogTests.cpp).

#include "QtRocket/gui/dialogs/GraphicsPreferencesPanel.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalSpy>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/gui/settings/DecalEditorPreferences.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/EditorCommandLine.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/NumberSpinBox.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/Strings.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "dialogs/PreferencesPagePins.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "dialogs/PreferencesPageWalks.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using GraphicsPreferencesPanelTest = Gui::Test::GuiTest;
namespace Pins                     = Gui::Test::PreferencesPagePins;
namespace Keys                     = GuiPreferenceKeys;
namespace AppKeys                  = PreferenceKeys;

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

TEST_F(GraphicsPreferencesPanelTest, ShowsOpenRocketsEditorGroup)
{
    const GraphicsPage page;
    Gui::Test::expectSameLines(Gui::Test::dialogWalk(page.page()),
                               Gui::Test::qtRocketGraphicsPageWalk());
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

// ================================================================== the group "3D Graphics"

/// The probe's glState() of a check box: "[x] <text>" or "[ ] <text>", " disabled" when it is.
[[nodiscard]] std::string checkState(const QCheckBox& box)
{
    return std::string(box.isChecked() ? "[x] " : "[ ] ") + QtStrings::toUtf8(box.text()) +
           (box.isEnabled() ? "" : " disabled");
}

/// The probe's glState(): the 3D group's controls as a user sees them, in the page's order.
[[nodiscard]] std::string openGlState(const GraphicsPreferencesPanel& page)
{
    const auto disabled = [](const QWidget& widget) {
        return widget.isEnabled() ? "" : " disabled";
    };
    std::string line = checkState(page.enableGlBox()) + "; " +
                       QtStrings::toUtf8(page.renderQualityLabel().text()) + " [" +
                       QtStrings::toUtf8(page.renderQualityCombo().currentText()) + "]" +
                       disabled(page.renderQualityCombo());
    for (const QCheckBox* const box :
         {&page.enableMsaaBox(), &page.enableFxaaBox(), &page.enableShadowsBox(),
          &page.enableAmbientOcclusionBox(), &page.reduceEffectsBox(), &page.enableRoughnessBox()})
    {
        line += "; " + checkState(*box);
    }
    return line + "; " + QtStrings::toUtf8(page.dragSensitivityLabel().text()) + " [" +
           QtStrings::toUtf8(page.dragSensitivitySpinner().text()) + "]" +
           disabled(page.dragSensitivitySpinner());
}

/// "<key>=<value>" of the drag sensitivity as the probe prints the store's double
/// (Double.toString).
[[nodiscard]] std::string storedDrag(const Preferences& preferences)
{
    return Gui::Test::storedDouble(preferences, AppKeys::kOpenglDragRotationSensitivity, 1.0);
}

/// The probe's typeDrag(): @p typed set as the spinner's text and committed; "committed" or
/// "rejected" (the text put back).
[[nodiscard]] std::string_view typeDrag(NumberSpinBox& spinner, std::string_view typed)
{
    return Gui::Test::commitText(spinner, typed) ? "committed" : "rejected";
}

/// A value of the model as the probe prints it (Double.toString), "none" for none.
[[nodiscard]] std::string javaValue(std::optional<double> value)
{
    return value.has_value() ? Strings::javaDoubleToString(*value) : "none";
}

/// The 3D group's check boxes but "Enable 3D Graphics", in the page's order, with the key each
/// stores (the probe's GL_CHECK_KEYS and GL_STORED_KEYS).
using GlCheck = QCheckBox& (GraphicsPreferencesPanel::*)() const noexcept;
constexpr std::array<std::pair<GlCheck, std::string_view>, 6> kGlChecks{{
    {&GraphicsPreferencesPanel::enableMsaaBox, AppKeys::kOpenglEnableMsaa},
    {&GraphicsPreferencesPanel::enableFxaaBox, AppKeys::kOpenglEnableAa},
    {&GraphicsPreferencesPanel::enableShadowsBox, AppKeys::kOpenglEnableShadows},
    {&GraphicsPreferencesPanel::enableAmbientOcclusionBox, AppKeys::kOpenglEnableAmbientOcclusion},
    {&GraphicsPreferencesPanel::reduceEffectsBox, AppKeys::kOpenglReduceEffectsDuringInteraction},
    {&GraphicsPreferencesPanel::enableRoughnessBox, AppKeys::kOpenglEnableRoughnessBump},
}};

/// The probe's steps of the check boxes and the level of detail on @p page, into @p lines.
void clickTheBoxes(GraphicsPage& page, std::vector<std::string>& lines)
{
    const GraphicsPreferencesPanel& panel = page.page();
    for (int round = 0; round < 2; ++round)
    {
        panel.enableGlBox().click();
        lines.push_back("click '" + QtStrings::toUtf8(panel.enableGlBox().text()) + "' | " +
                        openGlState(panel) + " | " +
                        Gui::Test::storedText(page.preferences(), AppKeys::kOpenglEnabled, "null"));
    }
    for (int index = 0; index < 3; ++index)
    {
        Gui::Test::chooseItem(panel.renderQualityCombo(), index);
        lines.push_back(
            "choose the level of detail " +
            QtStrings::toUtf8(panel.renderQualityCombo().itemText(index)) + " | " +
            openGlState(panel) + " | " +
            Gui::Test::storedText(page.preferences(), AppKeys::kOpenglRenderQuality, "null"));
    }
    for (const auto& [box, key] : kGlChecks)
    {
        for (int round = 0; round < 2; ++round)
        {
            (panel.*box)().click();
            lines.push_back("click '" + QtStrings::toUtf8((panel.*box)().text()) + "' | " +
                            openGlState(panel) + " | " +
                            Gui::Test::storedText(page.preferences(), key, "null"));
        }
    }
}

/// The probe's steps of the drag sensitivity's spinner on @p page, into @p lines.
void spinTheDragSensitivity(GraphicsPage& page, std::vector<std::string>& lines)
{
    const GraphicsPreferencesPanel& panel   = page.page();
    NumberSpinBox&                  spinner = panel.dragSensitivitySpinner();
    lines.push_back(
        "the drag sensitivity's model | minimum=" + Strings::javaDoubleToString(spinner.minimum()) +
        " maximum=" + Strings::javaDoubleToString(spinner.maximum()) +
        " step=" + Strings::javaDoubleToString(spinner.stepSize()));
    for (const bool next : {true, true, false, false, false})
    {
        const std::optional<double> value = next ? spinner.nextValue() : spinner.previousValue();
        spinner.stepBy(next ? 1 : -1);
        lines.push_back(std::string("the drag sensitivity's ") + (next ? "next" : "previous") +
                        " value " + javaValue(value) + " | " + openGlState(panel) + " | " +
                        storedDrag(page.preferences()));
    }
    for (const std::string_view typed : {"2.5", "5", "5.1", "0.05", "0.01", "abc", "4.95"})
    {
        const std::string result(typeDrag(spinner, typed));
        lines.push_back("the drag sensitivity typed=[" + std::string(typed) + "] " + result +
                        " | " + openGlState(panel) + " | " + storedDrag(page.preferences()));
    }
    lines.push_back("the drag sensitivity's next value at " +
                    Strings::javaDoubleToString(spinner.value()) + " " +
                    javaValue(spinner.nextValue()));
    static_cast<void>(typeDrag(spinner, "0.05"));
    lines.push_back("the drag sensitivity's previous value at " +
                    Strings::javaDoubleToString(spinner.value()) + " " +
                    javaValue(spinner.previousValue()));
    static_cast<void>(typeDrag(spinner, "1"));
    lines.push_back("the drag sensitivity typed=[1] | " + openGlState(panel) + " | " +
                    storedDrag(page.preferences()));
}

/// The probe's madeOverSteps(): the page made over each stored value, on a store just cleared,
/// into @p lines.
void makeOverStoredValues(GraphicsPage& page, std::vector<std::string>& lines)
{
    const std::array<std::pair<std::string_view, std::string_view>, 11> stored{{
        {AppKeys::kOpenglEnabled, "false"},
        {AppKeys::kOpenglRenderQuality, "0"},
        {AppKeys::kOpenglRenderQuality, "7"},
        {AppKeys::kOpenglRenderQuality, "-1"},
        {AppKeys::kOpenglEnableMsaa, "false"},
        {AppKeys::kOpenglEnableShadows, "true"},
        {AppKeys::kOpenglDragRotationSensitivity, "2.5"},
        {AppKeys::kOpenglDragRotationSensitivity, "5.0"},
        {AppKeys::kOpenglDragRotationSensitivity, "0.01"},
        {AppKeys::kOpenglDragRotationSensitivity, "NaN"},
        {AppKeys::kOpenglDragRotationSensitivity, "9.0"},
    }};
    for (const auto& [key, value] : stored)
    {
        page.preferences().clear();
        page.preferences().put(key, value);
        page.remake();
        lines.push_back("page made with " + std::string(key) + "=" + std::string(value) +
                        " stored | " + openGlState(page.page()) + " | " +
                        Gui::Test::storedText(page.preferences(), key, "null"));
    }
}

/// The indices of the steps of kGraphicsPage3DSteps that kGraphicsPage3DStepMarks marks
/// (QtRocket's fixes of OpenRocket's bugs), in order.
[[nodiscard]] std::vector<std::size_t> markedSteps()
{
    std::vector<std::size_t> marked;
    for (std::size_t index = 0; index < Pins::kGraphicsPage3DStepMarks.size(); ++index)
    {
        if (!Pins::kGraphicsPage3DStepMarks.at(index).empty())
        {
            marked.push_back(index);
        }
    }
    return marked;
}

/// Expects the step @p index, QtRocket's @p line, to be marked as its fix of bug 124 and Java's
/// line @p java (its page throws) not to be it.
void expectJavasLineRefused(std::size_t index, std::string_view line, std::string_view java)
{
    EXPECT_EQ(Pins::kGraphicsPage3DStepMarks.at(index), "bug 124") << "step " << index;
    EXPECT_NE(java.find("EXCEPTION java.lang.IllegalArgumentException"), std::string_view::npos);
    EXPECT_NE(line, java);
}

/// Expects the marked steps of kGraphicsPage3DSteps (QtRocket's fix of bug 124) to have Java's
/// lines beside them (kGraphicsPage3DJavaSteps, in order), which QtRocket's page, whose @p lines
/// these are, does not show: Java's page throws, and the preferences dialog does not open.
void expectJavasLinesRefused(const std::vector<std::string>& lines)
{
    const std::vector<std::size_t> marked = markedSteps();
    ASSERT_EQ(marked.size(), Pins::kGraphicsPage3DJavaSteps.size());
    ASSERT_EQ(lines.size(), Pins::kGraphicsPage3DSteps.size());
    for (std::size_t javaLine = 0; javaLine < marked.size(); ++javaLine)
    {
        const std::size_t index = marked.at(javaLine);
        expectJavasLineRefused(index, lines.at(index), Pins::kGraphicsPage3DJavaSteps.at(javaLine));
    }
}

TEST_F(GraphicsPreferencesPanelTest, TheThreeDGroupDoesWhatOpenRocketsDoes)
{
    // The probe's graphics3DSteps() on a store just cleared: "Enable 3D Graphics" twice, the
    // levels of detail, every other box twice, the drag sensitivity's model, arrows and typed
    // numbers, then the page made over stored values.
    GraphicsPage             page;
    std::vector<std::string> lines;
    lines.push_back("made | " + openGlState(page.page()));
    clickTheBoxes(page, lines);
    spinTheDragSensitivity(page, lines);
    makeOverStoredValues(page, lines);
    Gui::Test::expectSameLines(lines, Gui::Test::transcriptOf(Pins::kGraphicsPage3DSteps));
    expectJavasLinesRefused(lines);
}

TEST_F(GraphicsPreferencesPanelTest, TheThreeDGroupHasOpenRocketsNamesAndLayout)
{
    const GraphicsPage              page;
    const GraphicsPreferencesPanel& panel = page.page();
    // Below the editor group, as wide as the page; the title in bold, its content not.
    EXPECT_EQ(panel.openGlGroup().title(), QStringLiteral("3D Graphics"));
    EXPECT_EQ(panel.openGlGroup().objectName(), QStringLiteral("glPrefPanel"));
    EXPECT_TRUE(panel.openGlGroup().font().bold());
    EXPECT_FALSE(panel.enableGlBox().font().bold());
    // The note: two points smaller than the group's content, italic.
    EXPECT_TRUE(panel.effectNote().font().italic());
    EXPECT_FALSE(panel.effectNote().font().bold());
    EXPECT_EQ(panel.effectNote().font().pointSizeF(),
              panel.enableGlBox().font().pointSizeF() + GraphicsPreferencesPanel::kNoteSizeChange);
    // Java's local names.
    EXPECT_EQ(panel.enableGlBox().objectName(), QStringLiteral("enableGL"));
    EXPECT_EQ(panel.renderQualityCombo().objectName(), QStringLiteral("renderQualityCombo"));
    EXPECT_EQ(panel.enableMsaaBox().objectName(), QStringLiteral("enableMSAA"));
    EXPECT_EQ(panel.enableFxaaBox().objectName(), QStringLiteral("enableFXAA"));
    EXPECT_EQ(panel.enableShadowsBox().objectName(), QStringLiteral("enableShadows"));
    EXPECT_EQ(panel.enableAmbientOcclusionBox().objectName(),
              QStringLiteral("enableAmbientOcclusion"));
    EXPECT_EQ(panel.reduceEffectsBox().objectName(),
              QStringLiteral("reduceEffectsDuringInteraction"));
    EXPECT_EQ(panel.enableRoughnessBox().objectName(), QStringLiteral("enableRoughness"));
    EXPECT_EQ(panel.dragSensitivitySpinner().objectName(),
              QStringLiteral("dragSensitivitySpinner"));
    // The labels name their fields, and stay enabled without 3D (not enable components).
    EXPECT_EQ(panel.renderQualityLabel().buddy(), &panel.renderQualityCombo());
    EXPECT_EQ(panel.dragSensitivityLabel().buddy(), &panel.dragSensitivitySpinner());
    panel.enableGlBox().click();
    EXPECT_TRUE(panel.renderQualityLabel().isEnabled());
    EXPECT_TRUE(panel.dragSensitivityLabel().isEnabled());
    EXPECT_TRUE(panel.effectNote().isEnabled());
    // The spinner's model (SpinnerNumberModel(value, 0.05, 5.0, 0.1)).
    EXPECT_EQ(panel.dragSensitivitySpinner().minimum(),
              GraphicsPreferencesPanel::kMinimumDragSensitivity);
    EXPECT_EQ(panel.dragSensitivitySpinner().maximum(),
              GraphicsPreferencesPanel::kMaximumDragSensitivity);
    EXPECT_EQ(panel.dragSensitivitySpinner().stepSize(),
              GraphicsPreferencesPanel::kDragSensitivityStep);
}

TEST_F(GraphicsPreferencesPanelTest, TheLevelsOfDetailHaveJavasTexts)
{
    // getRenderQualityLabel(): LevelOfDetail.LOW_QUALITY, NORMAL_QUALITY, HIGH_QUALITY, in
    // RenderQuality's order.
    EXPECT_EQ(GraphicsPreferencesPanel::renderQualityText(RenderQuality::LOW),
              QStringLiteral("Low quality"));
    EXPECT_EQ(GraphicsPreferencesPanel::renderQualityText(RenderQuality::MEDIUM),
              QStringLiteral("Normal quality"));
    EXPECT_EQ(GraphicsPreferencesPanel::renderQualityText(RenderQuality::HIGH),
              QStringLiteral("High quality"));
    const GraphicsPage page;
    ASSERT_EQ(page.page().renderQualityCombo().count(), 3);
    EXPECT_EQ(page.page().renderQualityCombo().itemText(1), QStringLiteral("Normal quality"));
}

TEST_F(GraphicsPreferencesPanelTest, MakingThePageStoresNothing)
{
    // Java's listeners come after the initial state (and QtRocket's getters store no default).
    GraphicsPage page;
    EXPECT_TRUE(page.preferences().keys().empty());
    page.preferences().put(AppKeys::kOpenglDragRotationSensitivity, "0.01");
    page.remake();
    EXPECT_EQ(page.preferences().keys(),
              std::vector<std::string>{std::string(AppKeys::kOpenglDragRotationSensitivity)});
    EXPECT_EQ(page.preferences().get(AppKeys::kOpenglDragRotationSensitivity), "0.01");
}

TEST_F(GraphicsPreferencesPanelTest, EveryNewDragSensitivityIsStoredAndToldAsAFloat)
{
    // The spinner's stateChanged(): Number.floatValue() stored (as (double) of the float) and
    // given to the open 3D views (dragSensitivityChanged(), which the dialog passes on).
    GraphicsPage     page;
    NumberSpinBox&   spinner = page.page().dragSensitivitySpinner();
    const QSignalSpy told(&page.page(), &GraphicsPreferencesPanel::dragSensitivityChanged);
    spinner.stepBy(1);
    ASSERT_EQ(told.count(), 1);
    EXPECT_EQ(told.at(0).at(0).toFloat(), 1.1F);
    EXPECT_EQ(View3DPreferences::getDragRotationSensitivity(page.preferences()), 1.1F);
    EXPECT_EQ(page.preferences().getDouble(AppKeys::kOpenglDragRotationSensitivity, 0.0),
              static_cast<double>(1.1F));
    // The value typed again: no change, nothing told.
    static_cast<void>(typeDrag(spinner, "1.1"));
    EXPECT_EQ(told.count(), 1);
    // A refused text: nothing either.
    static_cast<void>(typeDrag(spinner, "9"));
    EXPECT_EQ(told.count(), 1);
    static_cast<void>(typeDrag(spinner, "4.95"));
    ASSERT_EQ(told.count(), 2);
    EXPECT_EQ(told.at(1).at(0).toFloat(), 4.95F);
}

TEST_F(GraphicsPreferencesPanelTest, CommitEditsTakesThePendingDragSensitivityUntilReleased)
{
    // The preferences dialog's commit before Apply and OK (a typed text a button that takes no
    // focus leaves pending) and its release when the session ends: a late commit then stores and
    // tells nothing.
    GraphicsPage     page;
    NumberSpinBox&   spinner = page.page().dragSensitivitySpinner();
    const QSignalSpy told(&page.page(), &GraphicsPreferencesPanel::dragSensitivityChanged);
    EXPECT_FALSE(page.page().commitEdits());
    QLineEdit& editor = *Gui::Test::editorOf(spinner);
    editor.setText(QStringLiteral("2.5"));
    editor.setModified(true);
    EXPECT_TRUE(page.page().commitEdits());
    ASSERT_EQ(told.count(), 1);
    EXPECT_EQ(told.at(0).at(0).toFloat(), 2.5F);
    EXPECT_EQ(View3DPreferences::getDragRotationSensitivity(page.preferences()), 2.5F);

    EXPECT_FALSE(page.page().isReleased());
    page.page().release();
    EXPECT_TRUE(page.page().isReleased());
    editor.setText(QStringLiteral("3"));
    editor.setModified(true);
    EXPECT_FALSE(page.page().commitEdits());
    // The spinner's own commit (its focus leaving it) still takes the text, which the page drops.
    EXPECT_TRUE(spinner.commitEdit());
    EXPECT_EQ(spinner.value(), 3.0);
    EXPECT_EQ(told.count(), 1);
    EXPECT_EQ(View3DPreferences::getDragRotationSensitivity(page.preferences()), 2.5F);
}

/// Expects the page made over a stored drag sensitivity of @p stored (above 5) to show 5 and to
/// leave @p stored as it is.
void expectShownAtTheMaximum(GraphicsPage& page, std::string_view stored)
{
    SCOPED_TRACE(stored);
    page.preferences().put(AppKeys::kOpenglDragRotationSensitivity, stored);
    page.remake();
    const NumberSpinBox& spinner = page.page().dragSensitivitySpinner();
    EXPECT_EQ(spinner.value(), GraphicsPreferencesPanel::kMaximumDragSensitivity);
    EXPECT_EQ(spinner.text(), QStringLiteral("5"));
    EXPECT_EQ(page.preferences().get(AppKeys::kOpenglDragRotationSensitivity), stored);
}

TEST_F(GraphicsPreferencesPanelTest, AStoredDragSensitivityAboveFiveIsShownAtFive)
{
    // OpenRocket bug 124: Java's SpinnerNumberModel throws for it, and the preferences dialog does
    // not open. QtRocket shows the nearest bound and stores nothing until the user changes it.
    GraphicsPage page;
    expectShownAtTheMaximum(page, "9.0");
    expectShownAtTheMaximum(page, "Infinity");
    expectShownAtTheMaximum(page, "5.000001");
    // The user's change is stored as usual.
    page.page().dragSensitivitySpinner().stepBy(-1);
    EXPECT_EQ(View3DPreferences::getDragRotationSensitivity(page.preferences()), 4.9F);
}

}  // namespace

}  // namespace QtRocket::Gui
