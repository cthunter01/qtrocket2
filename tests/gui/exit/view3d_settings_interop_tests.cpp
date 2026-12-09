// The interop check's input of the 3D document preferences (Milestone 6, plan section 13.6 E6; the
// README of tools/openrocket-goldens, "Interop check"): a DISABLED_ test, which neither ctest nor
// CI runs, writes QtRocket's save of a design whose eleven 3D document preferences its GUI set, and
// InteropCheck (interop.sh, its input "gui-3d-docprefs", InteropCheck.GUI_DOCPREFS_INPUT) has
// OpenRocket read it: the save loads without a warning; its <pref> lines are those of OpenRocket's
// own save of the example with the eleven of the table kGuiDocprefs
// (tests/core/goldens/GuiInteropInputs.h, InteropCheck.GUI_DOCPREFS) put; its document preferences
// are those OpenRocket's load of that own save has (the table's but the level of detail, which
// OpenRocket's loader drops from any file), each read back through OpenRocket's typed getters as
// the table has it; and OpenRocket's re-save of it is its re-save of its own save of the example
// but for exactly the table's <pref> lines that it keeps. The rest is checked as for the
// example's own saves (the flight data stored, the decal images, the archive's entries with
// QtRocket's preview, the dumps against the example's goldens).
//
// The design window is one of the application's windows without its start-up (OpenDesignWindows),
// over services whose designs load as the core's interop saves of the examples load them
// (DesignFileEnvironment: the bundled motors, the six presets of the examples, OpenRocket's test
// preferences and materials, with OpenRocket's materials as the application's too), the tests'
// doubles of the other services (TestGuiServices': the scripted questions, an executor that runs
// nothing, the design view's estimate off), and the tests' 3D backend (HeadlessView3DBackend: the
// 3D views offered and available, its surfaces headless, no OpenGL). Worked on through the GUI:
// 1. File > Open of data/examples/A simple model rocket.ork (kGuiDocprefsExample) from a New
//    design's window, the file chooser answered by the script;
// 2. "3D Finished" chosen in the design view's view combo box (brought into view first, the item
//    chosen as an offscreen test chooses one), which makes the window's 3D view live;
// 3. View settings (the footer's "View settings"), whose 3D settings are then live: the two 3D
//    colours chosen with their colour buttons (the colour chooser answered by the script), the
//    level of detail chosen in its combo box, each 3D check box that does not show the table's
//    value clicked, then OK;
// 4. "Side view" chosen in the view combo box (the 3D view stays live, without rendering): the
//    save's preview is then the 2D figure's, as in the other GUI saves;
// 5. File > Save as: the design information left as it is by the script (when the preferences
//    ask for it), the file chooser answered with a file of the test's directory and the storage
//    option it offers (the example's default: its simulation data).
// The document holds the table's eleven values after step 3 and QtRocket's load of the save holds
// them too. The save is then copied into the directory of the interop check's saves as
// "gui-3d-docprefs.<form>.ork" (InteropSaves.h). By hand, from the source tree, one command per
// line (the core's writer first: it removes the saves of an earlier run, this one among them):
//
// clang-format off
//   build/<preset>/bin/QtRocket_core_tests --gtest_also_run_disabled_tests --gtest_filter='OrkInteropSaves.*'
//   build/<preset>/bin/QtRocket_gui_tests --gtest_also_run_disabled_tests --gtest_filter='*InteropSave*'
//   tools/openrocket-goldens/interop.sh build/<preset>/interop-saves
// clang-format on

#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "InteropSaves.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "exit/OpenDesignWindows.h"
#include "exit/ScenarioInput.h"
#include "figure3d/Figure3DMaterialSupport.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GuiInteropInputs.h"
#include "motor/TestMotorDatabase.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::ScenarioInput::bringIntoView;
using Gui::Test::ScenarioInput::click;
using Gui::Test::ScenarioInput::settle;
using Gui::Test::ScenarioInput::settleAndDelete;
using Gui::Test::ScenarioInput::triggerAction;
using QtRocket::Test::GuiDocpref;
using QtRocket::Test::GuiDocprefKind;
using QtRocket::Test::kGuiDocprefs;

/// The services of the window (see the head of the file): a DesignFileEnvironment's loads,
/// OpenRocket's materials as the application's, the bundled motors, the six presets of the
/// examples, TestGuiServices' doubles of the other services (its executor runs nothing) and a
/// headless 3D backend over the environment's preferences (whose "Enable 3D Graphics" is on).
class DocprefsServices
{
public:
    DocprefsServices()
      : m_view3DBackend(m_environment.preferences()),
        m_services(m_environment.preferences(), m_materials, QtRocket::Test::bundledMotorDatabase(),
                   m_environment.presets(), m_environment.context(), m_doubles.prompts())
    {
        addBuiltinMaterials(m_materials);
        // No window runs a simulation on its own and no new component asks for a preset
        // (GuiTestSupport.h): the save holds the example's stored flights.
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kAutoOpenPartsLibrary, false);
        m_doubles.executor().setMode(Gui::Test::ManualSimulationExecutor::Mode::NEVER);
        m_services.setStartupData(m_doubles.startupData());
        m_services.setSimulationExecutor(&m_doubles.executor());
        m_services.setPlotDefaults(&m_doubles.plotDefaults());
        m_services.setSimulationDialogs(&m_doubles.simulationDialogs());
        m_services.setExternalLauncher(&m_doubles.externalLauncher());
        m_services.setDecalFileWatcher(&m_doubles.decalFileWatcher());
        m_services.setThemeController(&m_doubles.themeController());
        m_services.setPreferencesOpener(&m_doubles.preferencesOpener());
        m_services.setTemporaryFiles(&m_doubles.temporaryFiles());
        m_services.setView3DBackend(&m_view3DBackend);
    }

    [[nodiscard]] const GuiServices&              services() const noexcept { return m_services; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return m_doubles.prompts(); }
    [[nodiscard]] const Preferences&              preferences() const noexcept
    {
        return m_environment.preferences();
    }
    [[nodiscard]] const DocumentLoadingContext& loadingContext() const noexcept
    {
        return m_environment.context();
    }

private:
    QtRocket::Test::DesignFileEnvironment m_environment;
    MaterialStorage                       m_materials;
    Gui::Test::TestGuiServices            m_doubles;
    Gui::Test::HeadlessView3DBackend      m_view3DBackend;
    GuiServices                           m_services;
};

/// The colour item of View settings whose document key is @p key, or nullopt.
[[nodiscard]] std::optional<DesignViewColors::Item> colorItemOf(std::string_view key)
{
    for (const DesignViewColors::Item item : DesignViewColors::kAllItems)
    {
        if (DesignViewColors::documentKey(item) == key)
        {
            return item;
        }
    }
    return std::nullopt;
}

/// The index of @p key among View settings' nine 3D keys (DisplaySettingsDialog::kDocument3DKeys:
/// the level of detail, then the eight check boxes in their order), or nullopt.
[[nodiscard]] std::optional<std::size_t> threeDKeyIndexOf(std::string_view key)
{
    for (std::size_t index = 0; index < DisplaySettingsDialog::kDocument3DKeys.size(); ++index)
    {
        if (DisplaySettingsDialog::kDocument3DKeys.at(index) == key)
        {
            return index;
        }
    }
    return std::nullopt;
}

/// The colour of @p docpref chosen with its colour button in @p dialog (brought into view first),
/// the chooser answered by @p prompts with it; what went wrong, or "".
[[nodiscard]] std::string chooseColor(const DisplaySettingsDialog&    dialog,
                                      const GuiDocpref&               docpref,
                                      Gui::Test::ScriptedUserPrompts& prompts)
{
    const std::optional<DesignViewColors::Item> item = colorItemOf(docpref.key);
    const std::optional<Color> color = DocumentPreferences::parseColor(docpref.value);
    if (!item.has_value() || !color.has_value())
    {
        return std::format("{}: no colour row of View settings, or no colour {}", docpref.key,
                           docpref.value);
    }
    ColorChooserButton& button = dialog.colorButton(*item);
    if (std::string problem = bringIntoView(button); !problem.empty())
    {
        return problem;
    }
    prompts.answerColor(ColorConversion::toQColor(*color));
    return click(button, QtStrings::toUtf8(button.objectName()));
}

/// The level of detail of @p docpref chosen in @p dialog's combo box (brought into view first, as a
/// user does; the item chosen as an offscreen test chooses one, CLAUDE.md's traps); what went
/// wrong, or "".
[[nodiscard]] std::string chooseQuality(const DisplaySettingsDialog& dialog,
                                        const GuiDocpref&            docpref)
{
    const std::optional<RenderQuality> quality = QtRocket::Test::renderQualityNamed(docpref.value);
    if (!quality.has_value())
    {
        return std::format("{}: no level of detail {}", docpref.key, docpref.value);
    }
    QComboBox& combo = dialog.renderQualityCombo();
    if (std::string problem = bringIntoView(combo); !problem.empty())
    {
        return problem;
    }
    for (std::size_t index = 0; index < DisplaySettingsDialog::kRenderQualities.size(); ++index)
    {
        if (DisplaySettingsDialog::kRenderQualities.at(index) == *quality)
        {
            Gui::Test::chooseItem(combo, static_cast<int>(index));
        }
    }
    settle();
    return dialog.selectedRenderQuality() == *quality
               ? std::string()
               : std::format("the level of detail {} is not shown after its choice", docpref.value);
}

/// The check box of @p docpref clicked in @p dialog (brought into view first: the Advanced tab's
/// are on a page of their own) unless it shows the table's value already; what went wrong, or "".
[[nodiscard]] std::string setCheck(const DisplaySettingsDialog& dialog, const GuiDocpref& docpref)
{
    const std::optional<std::size_t> index = threeDKeyIndexOf(docpref.key);
    if (!index.has_value() || *index == 0)
    {
        return std::format("{}: no 3D check box of View settings", docpref.key);
    }
    const DisplaySettingsDialog::Check check  = DisplaySettingsDialog::kChecks.at(*index - 1);
    const bool                         wanted = docpref.value == "true";
    if (dialog.isChecked(check) != wanted)
    {
        QCheckBox& box = dialog.checkBox(check);
        if (std::string problem = bringIntoView(box); !problem.empty())
        {
            return problem;
        }
        if (std::string problem = click(box, QtStrings::toUtf8(box.text())); !problem.empty())
        {
            return problem;
        }
        settle();
    }
    return dialog.isChecked(check) == wanted
               ? std::string()
               : std::format("{}: the check box does not show {}", docpref.key, docpref.value);
}

/// The eleven preferences of kGuiDocprefs set in the open View settings @p shown (step 3 of the
/// head of the file), then OK; what went wrong, or "" (the dialog is cancelled on a problem).
[[nodiscard]] std::string setTheDocprefs(QWidget& shown, Gui::Test::ScriptedUserPrompts& prompts)
{
    auto* const dialog = qobject_cast<DisplaySettingsDialog*>(&shown);
    if (dialog == nullptr)
    {
        shown.close();
        return "View settings opened another dialog";
    }
    const QPointer<DisplaySettingsDialog> alive(dialog);
    std::string                           problem =
        dialog->isLive() ? std::string() : "the 3D settings of View settings are not live";
    for (const GuiDocpref& docpref : kGuiDocprefs)
    {
        if (!problem.empty())
        {
            break;
        }
        switch (docpref.kind)
        {
            case GuiDocprefKind::COLOR:
                problem = chooseColor(*dialog, docpref, prompts);
                break;
            case GuiDocprefKind::QUALITY:
                problem = chooseQuality(*dialog, docpref);
                break;
            case GuiDocprefKind::BOOLEAN:
                problem = setCheck(*dialog, docpref);
                break;
        }
        settle();
    }
    if (problem.empty())
    {
        QPushButton& ok = dialog->okButton();
        problem         = click(ok, "OK");
    }
    if (DisplaySettingsDialog* const open = alive.data(); open != nullptr && open->isVisible())
    {
        open->reject();
    }
    return problem;
}

/// What differs between the eleven preferences of kGuiDocprefs and those @p preferences holds
/// (QtRocket's DocumentPreferences, as View settings stores them: guiDocprefStoredValue()), one
/// line per key, "" when they are all the table's.
[[nodiscard]] std::string differencesFromTheTable(const DocumentPreferences& preferences)
{
    std::string differences;
    for (const GuiDocpref& docpref : kGuiDocprefs)
    {
        const std::optional<DocumentPreferences::Value> value =
            QtRocket::Test::guiDocprefStoredValue(docpref);
        const DocumentPreferences::DocumentPreference* const stored = preferences.find(docpref.key);
        if (!value.has_value() || stored == nullptr ||
            !(*stored == DocumentPreferences::DocumentPreference(*value)))
        {
            differences += std::format("{}: not stored as {}\n", docpref.key, docpref.value);
        }
    }
    return differences;
}

/// The keys of @p preferences, one per line.
[[nodiscard]] std::string keysOf(const DocumentPreferences& preferences)
{
    std::string keys;
    for (const auto& entry : preferences.preferences())
    {
        keys += entry.first + "\n";
    }
    return keys;
}

/// The design window and its services (see the head of the file); the windows go before the
/// services.
class View3DSettingsInteropSave : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        m_windows = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    /// File > Open of @p file from a New design's window (step 1): the window of the design, or
    /// null with a test failure.
    [[nodiscard]] MainWindow* openThroughFileOpen(const std::filesystem::path& file)
    {
        m_windows = std::make_unique<Gui::Test::OpenDesignWindows>(m_services.services());
        return m_windows->openThroughFileOpen(file, m_services.prompts());
    }

    /// Steps 2 and 4: @p type chosen in @p panel's view combo box as a user chooses it (the combo
    /// box brought into view first; the item chosen as an offscreen test chooses one, CLAUDE.md's
    /// traps); what went wrong, or "".
    [[nodiscard]] static std::string chooseView(const RocketPanel& panel, DesignViewType type)
    {
        QComboBox& views = panel.viewSelector();
        if (std::string problem = bringIntoView(views); !problem.empty())
        {
            return problem;
        }
        const int index = views.findText(RocketPanel::viewTypeText(type));
        if (index < 0)
        {
            return "the view combo box does not list " +
                   QtStrings::toUtf8(RocketPanel::viewTypeText(type));
        }
        Gui::Test::chooseItem(views, index);
        settle();
        return panel.designViewType() == type
                   ? std::string()
                   : "the design view does not show " +
                         QtStrings::toUtf8(RocketPanel::viewTypeText(type));
    }

    /// Step 2: "3D Finished" chosen, the window's 3D view then live and rendering in its mode; what
    /// went wrong, or "".
    [[nodiscard]] static std::string switchTo3D(const RocketPanel& panel)
    {
        if (!panel.views3DOffered())
        {
            return "the design view offers no 3D view";
        }
        if (std::string problem = chooseView(panel, DesignViewType::FINISHED); !problem.empty())
        {
            return problem;
        }
        const View3D* const view = panel.view3D();
        if (view == nullptr || !view->isLive() || !view->isRendering() ||
            view->renderMode() != RenderMode::FINISHED)
        {
            return "the window's 3D view is not live";
        }
        return {};
    }

    /// Step 3: View settings over @p panel, the table's preferences set and OK; what went wrong,
    /// or "".
    [[nodiscard]] std::string setInViewSettings(const RocketPanel& panel)
    {
        std::string problem = "View settings opened no dialog";
        {
            const Gui::Test::NextModalDialog answer([this, &problem](QWidget& shown) {
                problem = setTheDocprefs(shown, m_services.prompts());
            });
            QPushButton&                     viewSettings = panel.configureDisplayButton();
            if (std::string clicked = click(viewSettings, "View settings"); !clicked.empty())
            {
                return clicked;
            }
        }
        settleAndDelete();
        return problem;
    }

    /// Step 5: File > Save as of @p window into @p file; what went wrong, or "".
    [[nodiscard]] std::string saveAs(const MainWindow& window, const std::filesystem::path& file)
    {
        if (m_services.preferences().isShowSaveRocketInfo())
        {
            m_services.prompts().answerDesignInformation();
        }
        m_services.prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = file, .directory = file.parent_path(), .saveSimulationData = std::nullopt});
        if (std::string problem = triggerAction(window.menus().saveAsAction(), "File > Save as");
            !problem.empty())
        {
            return problem;
        }
        settleAndDelete();
        return {};
    }

    /// differencesFromTheTable() of QtRocket's load of the save @p file, or why it does not load.
    [[nodiscard]] std::string savedDifferences(const std::filesystem::path& file) const
    {
        const Result<LoadedDocument> saved =
            GeneralRocketLoader(m_services.loadingContext()).load(file);
        if (!saved.has_value())
        {
            return "the save does not load: " + saved.error().toString();
        }
        return differencesFromTheTable(saved->document->getDocumentPreferences());
    }

    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

private:
    QtRocket::Test::TempDir                       m_directory;
    DocprefsServices                              m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
};

// The save of the design whose 3D document preferences QtRocket's View settings set, for the
// interop check's input "gui-3d-docprefs" (see the head of the file): a DISABLED_ test, which
// neither ctest nor CI runs. It writes build/<preset>/interop-saves/gui-3d-docprefs.<form>.ork (an
// archive, with the simulation data as the example's default storage options have it), or into
// the directory of --interop-saves=<directory>, replacing the one an earlier run wrote, and
// touches no other file. InteropCheck (tools/openrocket-goldens) checks it against OpenRocket's
// load of the example, in the harness's environment as the example's own saves.
TEST_F(View3DSettingsInteropSave, DISABLED_WritesTheSaveForTheInteropCheck)
{
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample(QtRocket::Test::kGuiDocprefsExample);
    ASSERT_NE(example, nullptr) << QtRocket::Test::kGuiDocprefsExample;
    const MainWindow* const window = openThroughFileOpen(example->original);
    ASSERT_NE(window, nullptr);
    const RocketPanel* const panel = window->componentRocketPanel();
    ASSERT_NE(panel, nullptr);
    const DocumentPreferences& preferences = window->document().getDocumentPreferences();
    // The example holds no document preference of its own: the save's are the table's alone.
    ASSERT_EQ(keysOf(preferences), "");

    ASSERT_EQ(switchTo3D(*panel), "");
    ASSERT_EQ(setInViewSettings(*panel), "");
    EXPECT_EQ(differencesFromTheTable(preferences), "");
    EXPECT_EQ(preferences.size(), kGuiDocprefs.size()) << keysOf(preferences);
    ASSERT_EQ(chooseView(*panel, DesignViewType::SIDE_VIEW), "");
    const View3D* const view = panel->view3D();
    ASSERT_NE(view, nullptr);
    EXPECT_TRUE(view->isLive());
    EXPECT_FALSE(view->isRendering());

    const std::filesystem::path file =
        directory().resolve(std::format("{}.ork", QtRocket::Test::kGuiDocprefsInput));
    ASSERT_EQ(saveAs(*window, file), "");
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_EQ(savedDifferences(file), "");

    const bool withData = window->document().getDefaultStorageOptions().getSaveSimulationData();
    const Result<std::filesystem::path> written = Gui::Test::writeInteropSave(
        file, Gui::Test::interopArchiveName(QtRocket::Test::kGuiDocprefsInput, withData));
    ASSERT_TRUE(written.has_value()) << written.error().message;
    std::println("{}", pathToUtf8(written.value_or(std::filesystem::path())));
}

}  // namespace

}  // namespace QtRocket::Gui
